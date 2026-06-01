# Win10 QEMU-Wasm64 I/O 根本対策計画書

*FS_createLazyFile 依存を外し、ブラウザ向け block backend で巨大 Win10 disk を扱うための実装計画*

作成日: 2026-05-17 / 対象: `/home/kokoa/src/qemu-upstream-wasm64-step1` および `E:\win` artifacts

> **決定事項**
> 現行の `FS_createLazyFile` + 同期 HTTP Range は暫定計測経路として残すが、これ以上の主改善対象にはしない。
> 根本対策は QEMU の browser 専用 block protocol / block driver を追加し、Win10 disk I/O を Emscripten JS FS から外すことに置く。
> 2026-05-18 追加で、external migration stream も `file:browser-http:...` 経由の wasm 専用 `QIOChannel` に移し、`FS_createLazyFile` 経路から外した。
> 永続化は raw base image + OPFS/IndexedDB overlay を本線とし、qcow2 internal snapshot `loadvm` 依存は実用経路から段階的に外す。

## 1. 背景

Win10 browser VM はデスクトップ表示と入力到達まで進んでいるが、Start menu やタスクバー操作で長時間応答が止まる。調査の結果、クリック未到達ではなく、クリック後に Windows 側 disk I/O が発生し、その I/O が browser main thread 上の同期 Range 読みに落ちていることが主因だった。

現行経路:

```text
QEMU block layer
  -> raw format
  -> QEMU file protocol
  -> Emscripten POSIX/JS FS
  -> FS_createLazyFile
  -> synchronous HTTP Range
```

関連する現行ファイル:

| 領域 | ファイル | 状態 |
| --- | --- | --- |
| Win10 loader | `contrib/wasm64-browser/module-win10-installed.js` | `Module.lazyFiles` へ disk を登録し、`-drive file=...` で QEMU へ渡す |
| LazyFile patch | `contrib/wasm64-browser/publish.sh` | 16MiB chunk、runtime 統計、read-ahead/prefetch opt-in を追加済み |
| 設計メモ | `contrib/wasm64-browser/win10-storage-overlay.md` | 最終形として browser block driver / OPFS overlay を記載済み |
| QEMU raw | `block/raw-format.c` | `raw_co_preadv()` が child `bs->file` へ委譲 |
| QEMU file | `block/file-posix.c` | `file` protocol が POSIX read/write を thread pool 経由で実行 |

## 2. 現状の測定事実

| 観点 | 事実 |
| --- | --- |
| stable default | `artifacts-win10-browser-io-stable-default-20260517-r1` は desktop 復帰時点で 149 sync requests / 約2369MiB |
| Start prewarm | `artifacts-win10-browser-io16-idle0-click10-start-real-prewarm-20260517-r6` は 194 sync requests / 約3104MiB、Start open 未確認 |
| stderr | `warning: using synchronous lazy file XHR on main browser thread` が出ている |
| chunk比較 | 16MiB が現状最良。8MiB は細かすぎ、32/64MiB は過剰取得で悪化 |
| prefetch | 現行 `loadvm` trace では prefetch hit が出ず、foreground I/O と競合して悪化 |
| qcow2 | 現在の image は約35.8GiB、internal snapshot の VM state が各約2.1GiB |

結論として、HTTP server や WSL file read 単体は主ボトルネックではない。問題は「同期 miss が UI thread を止めること」と「`loadvm` が数GiB級の読み戻しを要求すること」の組み合わせ。

## 3. 根本原因

### 3.1 同期 I/O 境界

Emscripten の従来 JS FS は pthread build で filesystem 操作を main thread に proxy する性質がある。現行 build は `-pthread -sPROXY_TO_PTHREAD=1 -sFORCE_FILESYSTEM` を使っているため、QEMU main が worker/pthread 側にあっても、JS FS 経由の file I/O が browser main thread 側の同期処理になり得る。

`FS_createLazyFile` は巨大 file を初回 access 時に遅延取得できるが、miss を満たすには同期的に bytes を返す必要がある。read-ahead/prefetch は miss 確率を下げるだけで、この同期境界自体は消せない。

### 3.2 qcow2 internal snapshot の読み戻し量

`loadvm=m1-desktop-start-ready` は desktop 近辺へ高速に到達できる一方、qcow2 内部に保存された RAM state と metadata を大量に読む。現状の snapshot は VM state だけで約2.1GiBあり、さらに qcow2 metadata と guest disk read が続く。

block backend を改善しても、読み戻す総量が大きい限り初期待ち時間は残る。したがって、I/O backend 改修と並行して `loadvm` 依存を減らす必要がある。

## 4. 目標アーキテクチャ

browser 専用 block protocol を QEMU に追加し、Emscripten FS を disk 経路から外す。

```text
QEMU block layer
  -> raw format
  -> browser-overlay protocol
      -> RAM chunk cache
      -> OPFS / IndexedDB dirty overlay
      -> HTTP Range base image
```

QEMU 起動例:

```text
-drive file=browser-overlay:manifest=win10-overlay.json,format=raw,if=ide,cache=unsafe
```

read-only PoC の起動例:

```text
-drive file=browser-http:url=win10.raw,size=34359738368,chunk=4194304,format=raw,if=ide,cache=unsafe
```

設計方針:

| 方針 | 内容 |
| --- | --- |
| FS 迂回 | Win10 disk は `FS_createLazyFile` / `file` protocol を通さない |
| raw 優先 | base image は raw を本線にし、qcow2 は開発用または変換元に限定 |
| sparse read | 必要 Range だけ fetch し、数十GiBの一括 `.data` 配信を避ける |
| local writes | guest write は base に書かず、OPFS/IndexedDB overlay へ保存 |
| worker first | OPFS SyncAccessHandle は dedicated worker 前提で使う |
| 統計常設 | sync/async read、cache hit、dirty chunks、flush latency を runtime で確認可能にする |

## 5. 実装フェーズ

### P0: read-only browser-http block protocol

目的: Emscripten JS FS を迂回しただけで main-thread stall が消えるかを最小確認する。

作業:

1. `block/browser-http.c` を追加する。
2. protocol name を `browser-http` とする。
3. filename parser で `url=`, `size=`, `chunk=` を受ける。
4. `.bdrv_co_getlength` は `size` を返す。
5. `.bdrv_co_preadv` は request を chunk に分割し、HTTP Range で base image を読む。
6. `.bdrv_co_pwritev` は read-only として `-EROFS` を返す。
7. Emscripten build に Fetch API が必要なら `-sFETCH=1` を追加する。
8. `module-win10-installed.js` に `disk_backend=browser-http` option を追加する。

完了ゲート:

| Gate | 条件 |
| --- | --- |
| G0 build | `qemu-system-x86_64.{js,wasm,data}` が再生成できる |
| G1 boot | raw base image で Win10 desktop または同等地点まで到達 |
| G2 UI | stderr に main-thread LazyFile warning が出ない |
| G3 I/O stats | Range count、bytes、p50/p90 latency が runtime summary に出る |
| G4 fallback | 既存 LazyFile 経路も option で起動可能 |

成果物:

| 種別 | パス |
| --- | --- |
| 実装 | `block/browser-http.c` |
| build glue | `block/meson.build` など |
| loader | `contrib/wasm64-browser/module-win10-installed.js` |
| 検証 | `E:\win\artifacts-win10-browser-http-p0-*` |

### 2026-05-21 現状

`browser-http` / `browser-overlay` / external migration stream は worker-runtime の標準測定経路として稼働している。OK/idle の代表 run では storage error は 0 で、OK 後遷移の支配要因ではない。

| run | block reads | block writes | migration ranges | storage errors |
| --- | ---: | ---: | ---: | ---: |
| `system-prep-ok-stable3-profile-r41.json` | 4 / 53760 bytes | 2 / 12288 bytes | 93 / 1556085910 bytes | 0 |
| `system-prep-idle-stable3-profile-r42.json` | 1 / 512 bytes | 0 | 93 / 1556085910 bytes | 0 |

残作業は G6 の warm restore byte 削減、overlay persistence reload、crash recovery soak である。OK 後 20 秒級遅延の主因調査は P1/P2/P3 の TCG/scheduler/input 側へ移す。

### P1: raw base image へ移行

目的: qcow2 metadata と internal snapshot 読み戻しを切り離し、browser block backend の計測を単純化する。

作業:

1. 現在の qcow2 から desktop-ready raw base を作成する。
2. raw base は immutable とし、browser 側からは write しない。
3. `loadvm` を使わない通常 boot path と、必要なら軽量な preconfigured boot path を比較する。
4. `win10-storage-overlay.md` に raw base 作成手順を追記する。

完了ゲート:

| Gate | 条件 |
| --- | --- |
| G1 raw boot | raw base で Windows boot が進む |
| G2 read profile | qcow2 internal snapshot 由来の 28-30GiB 台連続 read が消える |
| G3 操作 | desktop 後 idle なし、または短い idle で Start menu が反応する |

### P2: browser-overlay write path

目的: guest write を永続化し、reload 後も Windows 変更が残るようにする。

作業:

1. protocol name を `browser-overlay` とする。
2. manifest format を定義する。
3. dirty chunk map を実装する。
4. `.bdrv_co_preadv` は dirty chunk を優先し、未dirty部分は base HTTP Range から読む。
5. `.bdrv_co_pwritev` は chunk を read-modify-write して dirty state に入れる。
6. `.bdrv_co_flush_to_disk` で OPFS/IndexedDB へ commit する。
7. crash recovery 用 journal を実装する。

manifest 案:

```json
{
  "version": 1,
  "base": {
    "url": "win10.raw",
    "size": 34359738368,
    "chunkSize": 4194304,
    "sha256": "optional"
  },
  "overlay": {
    "generation": 1,
    "dirtyChunks": {
      "00000007": {
        "path": "chunks/00000007.bin",
        "size": 4194304,
        "sha256": "optional"
      }
    }
  }
}
```

flush 手順:

1. dirty chunk を `chunks/<id>.bin.tmp` に書く。
2. 書いた chunk を flush する。
3. tmp を final path へ rename する。
4. `journal/current.json` に pending generation を書く。
5. `manifest.json.tmp` を書く。
6. `manifest.json` へ rename する。
7. `journal/current.json` を削除する。

完了ゲート:

| Gate | 条件 |
| --- | --- |
| G1 write | Windows 上で小変更を行い、dirty chunk が増える |
| G2 reload | browser reload 後に変更が残る |
| G3 recovery | flush 中断を模擬しても previous manifest へ戻れる |
| G4 integrity | Windows 側 disk check 相当で明確な破損がない |

### P3: async I/O worker 化

目的: block request を同期待ちではなく worker queue で処理し、read-ahead と coalescing を backend 側で制御する。

作業:

1. JS worker に I/O queue を置く。
2. C 側 block driver と JS worker の bridge API を固定する。
3. request id、offset、length、operation を渡す。
4. 完了時に QEMU coroutine を resume する。
5. sequential read を検知し、worker 側で read-ahead を行う。
6. in-flight limit と cancellation を入れる。

完了ゲート:

| Gate | 条件 |
| --- | --- |
| G1 UI | 大量 read 中も canvas/input の main thread が固まらない |
| G2 throughput | 16MiB LazyFile stable より同等以上の desktop 到達時間 |
| G3 fairness | background prefetch が foreground read を悪化させない |

### P4: loadvm 代替

目的: qcow2 internal snapshot の巨大 RAM state 読み戻しを実用経路から外す。

候補:

| 案 | 内容 | 判定 |
| --- | --- | --- |
| 通常 boot | raw base から通常 boot し、Windows Fast Startup 等に寄せる | 最初に検証 |
| desktop-ready raw | browser 外で desktop-ready 状態を作り、disk state だけ固定 | 本線候補 |
| browser RAM checkpoint | RAM state を独自 chunk manifest で圧縮保存する | 後段 |
| qcow2 internal snapshot 継続 | 現状の `loadvm` を続ける | 開発用に限定 |

完了ゲート:

| Gate | 条件 |
| --- | --- |
| G1 read volume | desktop 到達までの network read が現状 2-3GiB 級から明確に減る |
| G2 UX | Start menu 初回操作が長時間停止しない |
| G3 再現性 | cache cold/warm の両方で summary を保存する |

## 6. browser bridge API 案

P0/P2 では C から JS helper を呼ぶ。最初は同期 API でよいが、P3 で async queue へ置き換えられる形にする。

```c
int qemu_wasm_browser_block_read(
    const char *url,
    uint64_t offset,
    uint32_t length,
    uint8_t *dst);

int qemu_wasm_browser_block_write_overlay(
    const char *manifest,
    uint64_t offset,
    uint32_t length,
    const uint8_t *src);

int qemu_wasm_browser_block_flush_overlay(const char *manifest);
```

runtime stats:

```javascript
globalThis.__qemuWasm64BlockStats = {
  backends: {
    "win10.raw": {
      reads: 0,
      readBytes: 0,
      writes: 0,
      writeBytes: 0,
      cacheHits: 0,
      overlayHits: 0,
      rangeFetches: 0,
      rangeBytes: 0,
      inflight: 0,
      p50Ms: 0,
      p90Ms: 0,
      errors: []
    }
  }
};
```

## 7. 検証方法

共通 URL parameter:

| parameter | 意味 |
| --- | --- |
| `disk_backend=lazyfile` | 既存経路 |
| `disk_backend=browser-http` | P0 read-only backend |
| `disk_backend=browser-overlay` | P2 overlay backend |
| `disk_url=win10.raw` | base raw URL |
| `overlay_manifest=win10-overlay.json` | overlay manifest |
| `block_chunk_mb=4` | block backend chunk size |

最低限の比較 matrix:

| Case | Backend | Image | Cache | 目的 |
| --- | --- | --- | --- | --- |
| A | lazyfile | qcow2 + loadvm | cold | 現状 baseline |
| B | lazyfile | qcow2 + loadvm | warm | browser/OS cache 効果 |
| C | browser-http | raw | cold | FS 迂回の効果 |
| D | browser-http | raw | warm | raw + cache 効果 |
| E | browser-overlay | raw + overlay | warm | 永続化込み |

収集する指標:

| 指標 | 目標 |
| --- | --- |
| desktop 到達時間 | baseline 以下 |
| Start 初回 open | クリック後 5秒以内を暫定目標 |
| main-thread stall | LazyFile warning なし、CDP timeout なし |
| network read bytes | desktop 到達で現状より削減 |
| p50/p90 Range latency | 現行 16MiB p50 約115ms を基準に比較 |
| dirty chunk count | write 後に増える |
| reload persistence | 変更が残る |

## 8. リスクと対策

| リスク | 影響 | 対策 |
| --- | --- | --- |
| QEMU block driver の coroutine 統合が重い | P0が長引く | P0は read-only、同期 fetch で最小化する |
| Emscripten Fetch sync 制約 | worker/pthread 条件に依存 | build flag と実行 context を先に小PoCで確認する |
| OPFS quota | overlay 保存に失敗 | `navigator.storage.estimate()` を表示し、IndexedDB fallback を残す |
| OPFS browser差 | Chromium以外で不安定 | 初期対象は Chromium 系に限定 |
| raw image 作成が大きい | storage と配布が重い | user-owned local image 前提を維持し、配布対象にしない |
| Windows write burst | dirty chunk が急増 | chunk size 4MiB から開始し、必要なら sub-chunk extent を後段で追加 |
| flush 中断 | overlay 破損 | journal + atomic manifest rename で復旧する |

## 9. 直近チケット

| 優先 | チケット | 成果物 |
| --- | --- | --- |
| P0 | `browser-http` block protocol skeleton | `block/browser-http.c`、Meson glue、read-only open |
| P0 | JS Range bridge PoC | C から `Range` 読み、QEMU buffer へ copy |
| P0 | loader option | `disk_backend=browser-http` を追加 |
| P0 | raw image smoke | raw base で desktop 近辺まで起動 |
| P1 | qcow2 to raw 手順 | local 手順書、sha256、サイズ記録 |
| P1 | I/O stats 更新 | `__qemuWasm64BlockStats` を watch/input smoke に追加 |
| P2 | overlay manifest | OPFS/IndexedDB manifest と dirty map |
| P2 | reload persistence smoke | Windows 上の小変更が reload 後に残る artifact |

## 10. 参考資料

公式資料:

- Emscripten File System API: https://emscripten.org/docs/api_reference/Filesystem-API.html
- Emscripten Fetch API: https://emscripten.org/docs/api_reference/fetch.html
- MDN Origin private file system: https://developer.mozilla.org/en-US/docs/Web/API/File_System_API/Origin_private_file_system
- MDN FileSystemSyncAccessHandle: https://developer.mozilla.org/en-US/docs/Web/API/FileSystemSyncAccessHandle

ローカル資料:

- `E:\win\win10-qemu-wasm64-migration-plan.md`
- `/home/kokoa/src/qemu-upstream-wasm64-step1/contrib/wasm64-browser/win10-storage-overlay.md`
- `E:\win\artifacts-win10-browser-io-stable-default-20260517-r1`
- `E:\win\artifacts-win10-browser-io16-idle0-click10-start-real-prewarm-20260517-r6`

## 11. 実装・検証実績 2026-05-18

この計画の I/O 実装対象は `/home/kokoa/src/qemu-upstream-wasm64-step1` に反映済み。P4 は raw base + external migration checkpoint + QMP `cont` で Windows desktop/Start UX gate を通過。

### 未コミット差分の分類

| 分類 | ファイル | 内容 |
| --- | --- | --- |
| P0/P2 block backend | `block/browser-http.c`, `block/browser-overlay.c`, `block/meson.build` | `browser-http` read-only Range backend と `browser-overlay` writable overlay backend。 |
| P3 build/runtime | `configs/meson/emscripten-memory64-gt4g.txt`, `contrib/wasm64-browser/index.html`, `contrib/wasm64-browser/module-win10-installed.js` | Asyncify stack、browser block JS bridge、loader option。 |
| 検証 harness | `contrib/wasm64-browser/win10-boot-watch.js`, `win10-input-smoke.js`, `win10-overlay-smoke.js`, `win10-start-smoke.js` | block stats / overlay stats / Start UX smoke 収集。 |
| 文書 | `contrib/wasm64-browser/win10-storage-overlay.md`, `win10-browser-vm.md`, 本書 | 実装手順、標準 URL、artifact 記録。 |
| 既存調査差分 | `contrib/wasm64-browser/publish.sh`, `serve-coop.py`, `ui/wasm-canvas.c`, `E:\win\probe-browser-io.mjs` | LazyFile 計測、threaded Range server、Canvas/input debug、headful Chrome probe。P0/P2 と合わせて整理対象。 |

### 実装

| Phase | 実績 |
| --- | --- |
| P0 | `block/browser-http.c` を追加。`browser-http:url=...;size=...;chunk=...;async=on/off` を実装。read-only、HTTP Range、p50/p90 latency stats 対応。 |
| P1 | raw base のサイズと sha256 を記録し、`win10-storage-overlay.md` に raw 作成手順を追記。 |
| P2 | `block/browser-overlay.c` を追加。IndexedDB manifest/chunk dirty map、journal row、reload preload、dirty chunk 優先 read、write/flush queue を実装。 |
| P3 | `browser-http` と `browser-overlay` の base read を Asyncify-backed `fetch()` に対応。gt4g build は `-sASYNCIFY_STACK_SIZE=4194304` を使用。 |
| P4 | `loadvm` を使わず、native QEMU で作成した external migration checkpoint を復元する経路を追加。初期実装は `-incoming file:/...` + LazyFile だったが、追加実装で `file:browser-http:url=...;size=...;chunk=...;async=on` の wasm 専用 `QIOChannel` に置換した。stopped-state checkpoint は QMP stdio `cont` で復帰する。 |

### raw base 記録

| Image | Size | SHA-256 |
| --- | ---: | --- |
| `/home/kokoa/src/win10-m1-native-install-20260515/win10.raw` | 34359738368 bytes | `588ac5d8b3b954d465085f620eb4f7146f4b388e98acefa42bb1808ac1c36952` |
| `/home/kokoa/src/win10-m1-browser-repair-20260515/win10-bootcat.raw` | 34359738368 bytes | `1013ec02f718439585c77f039179e3684a76f02af851b5c3e4b9b943016de378` |
| `/home/kokoa/src/win10-m1-browser-repair-20260515/win10-m1-desktop-start-ready.raw` | 34359738368 bytes | `f1a4f10c119be0512f01b1f0267ffe6bcb5f4629ee29ec2bd4b1539f1d9e7dc1` |
| `/home/kokoa/src/win10-m1-browser-repair-20260515/win10-m1-desktop-clean-shutdown.raw` | 34359738368 bytes | `deb54a1fbbee3f86d2f60deadf76c2b62d6d951ff1b245ba9616536ddc8851b5` |
| `/home/kokoa/src/win10-m1-browser-repair-20260515/win10-m1-desktop-full-hibernate.raw` | 34359738368 bytes | `916c753d12ae991d51336ef5e25a8b00cec4a15c5c37a9f9afb42ab0dce753ba` |
| `/home/kokoa/src/win10-m1-browser-repair-20260515/win10-m1-desktop-external-checkpoint.raw` | 34359738368 bytes | `fe49d37c43dd5010abd211386b42dc6b0e46d5076b83e6f555acfe08926bde5d` |

### 検証 artifacts

| Gate | Artifact | 結果 |
| --- | --- | --- |
| P0/P3 async read | `E:\win\artifacts-win10-browser-http-async-p3-raw-20260518-r4` | pass。`lazyFetchStats=null`、`browser-http`、`async=true`、p50/p90 latency あり。 |
| P2 write | `E:\win\artifacts-win10-browser-overlay-p2-raw-20260518-r2` | pass。24 writes、2 dirty chunks、4 stored chunks、43 overlay hits。 |
| P2 reload persistence | `E:\win\artifacts-win10-browser-overlay-reload-p2-20260518-r1` | pass。reload 後に 2 chunks preload、902 overlay hits。 |
| P4 no-loadvm raw | `E:\win\artifacts-win10-browser-http-async-p4-noloadvm-raw-20260518-r1` | pass。300秒で `lazyFetchStats=null`、Range read 約52.15 MiB。 |
| P4 desktop-ready raw | `E:\win\artifacts-win10-browser-http-p4-desktop-ready-raw-20260518-r1` | pass。180秒で runtime error なし、Range read 約31.1 MiB。ただし Start UX は未検証。 |
| P4 Start prewarm | `E:\win\artifacts-win10-browser-http-p4-start-prewarm-desktop-ready-raw-20260518-r2` | fail扱い。I/Oは軽いが画面 baseline が黒く、`opened=false` / `no-start-transition`。 |
| Native clean-shutdown raw 作成 | `E:\win\artifacts-win10-native-clean-shutdown-desktop-ready-raw-20260518-r1` | pass。native QEMU で desktop-like まで到達し、ACPI shutdown 済み raw を作成。 |
| P4 raw Start smoke | `E:\win\artifacts-win10-browser-http-p4-start-smoke-desktop-ready-raw-20260518-r1` | fail。900秒でも desktop-like 判定に届かず、spinner/black のまま。 |
| P4 clean-shutdown raw Start smoke | `E:\win\artifacts-win10-browser-http-p4-start-smoke-clean-shutdown-raw-20260518-r1` | fail。clean shutdown raw でも 900秒で desktop-like 判定に届かず。 |
| P4 clean-shutdown raw writable overlay | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-clean-shutdown-raw-20260518-r1` | fail。20分でも desktop-like 判定に届かず、Windows logo + spinner のまま。I/O は継続し、read 約607.9 MiB、write 約163.8 MiB、Range 約1206.5 MiB、dirty 150 chunks。 |
| P4 native full hibernate raw 作成 | `E:\win\artifacts-win10-native-hibernate-full-20260518-r1` | pass。`powercfg /h /type full` 後に `shutdown /h` が成立し、host quit なしで QEMU が終了。full hiberfile raw を作成。 |
| P4 full hibernate raw Start smoke | `E:\win\artifacts-win10-browser-http-p4-start-smoke-full-hibernate-raw-20260518-r2` | fail。20分でも desktop-like 判定に届かず、Windows logo + spinner のまま。Range read 約636.7 MiB、p50/p90 約2.05/2.44 ms。 |
| P4 full hibernate raw writable overlay | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-full-hibernate-raw-20260518-r1` | fail。20分でも desktop-like 判定に届かず、Windows logo + spinner のまま。read 約605.7 MiB、write 約165.6 MiB、Range 約967.3 MiB、dirty 91 chunks、p50/p90 約2.47/14.82 ms。 |
| P4 native external checkpoint 作成 | `E:\win\artifacts-win10-native-external-checkpoint-clean-shutdown-20260518-r1` | pass。clean-shutdown raw から native desktop-like へ 241.1秒で到達し、停止状態の external migration stream 約1.28GB と対応 raw を作成。 |
| P4 external checkpoint stopped + HMP cont | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-20260518-r1` | partial。`-incoming file` で desktop-like は 26.6秒で復元したが、HMP 端末経由の `cont` では guest が進まず Start open なし。 |
| P4 external checkpoint running | `E:\win\artifacts-win10-native-external-checkpoint-running-clean-shutdown-20260518-r1`, `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-running-20260518-r1` | fail。running-state migration file は browser incoming 側で `Unknown combination of migration flags: 0xf35` となり、file incoming に使えない。 |
| P4 external checkpoint + QMP cont | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qmp-cont-20260518-r2` | pass。`loadvm` なし、desktop-like 26.4秒、Start open 33.2秒。migration stream は 77 sync Range / 約1221.6 MiB、disk backend は `browser-http` async で 512 bytes のみ。QMP `RESUME` を確認。 |
| P4 external checkpoint + browser-http migration channel | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qio-channel-20260518-r4` | migration I/O pass。`lazyFetchStats=null`、migration stream は `browser-http` async channel、77 Range / 1280953060 bytes、desktop-like 11.1秒、disk backend は `browser-http` async で 512 bytes。Start smoke は Sysprep modal が前面に残り UX gate としては未採用。 |
| P4 browser-overlay qcow2+loadvm | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-20260518-r2` | partial。desktop-like は約161秒で到達、Start click は未open。 |
| P4 browser-overlay qcow2+loadvm idle120 | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-idle120-20260518-r1` | partial。120秒 idle 後も mouse events は届くが Start は未open。 |
| P4 input method split | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-cdp-click-20260518-r1`, `...\win-key-20260518-r1`, `...\hmp-meta-20260518-r1` | fail。CDP click は wasm mouse counter まで届かず、Win-key/HMP meta も Start open なし。 |
| P4 UI smoke Edge | `E:\win\artifacts-win10-browser-overlay-p4-ui-smoke-qcow2-loadvm-edge-doubleclick-20260518-r1` | partial。Edge icon double-click で大きな画面遷移が発生し、desktop 復帰後の入力/UI は生きていることを確認。 |
| P4 Start center click | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-center-click-20260518-r1` | partial。Start 座標を `(25,760)` にすると Start パネルは開く。ただし qcow2+loadvm 経路で、クリック開始から約155秒後。 |

### 現在の標準 URL

Read-only async:

```text
http://127.0.0.1:8910/?memory=2048M&disk_backend=browser-http&disk_url=win10.raw&disk_size=34359738368&drive_format=raw&snapshot=on&block_chunk_mb=4&block_async=1&monitor=none&serial=none&start_menu_prewarm=0
```

Writable overlay:

```text
http://127.0.0.1:8910/?memory=2048M&disk_backend=browser-overlay&overlay_manifest=win10-overlay.json&disk_url=win10.raw&disk_size=34359738368&drive_format=raw&block_chunk_mb=4&monitor=none&serial=none&start_menu_prewarm=0
```

External checkpoint P4:

```text
http://127.0.0.1:8910/?memory=2048M&disk_backend=browser-http&disk_url=win10-m1-desktop-external-checkpoint.raw&disk_size=34359738368&drive_format=raw&snapshot=on&block_chunk_mb=4&block_async=1&incoming_backend=browser-http&incoming_url=m1-desktop-external-checkpoint.mig&incoming_size=1280953060&incoming_chunk_mb=16&monitor=none&serial=vc&qmp_cont=1&arg=-qmp&arg=stdio&start_menu_prewarm=0
```

### 既知の制約

- P2 の永続化 provider は IndexedDB fallback。OPFS SyncAccessHandle は同じ manifest/protocol の後続 provider 差し替え対象。
- P2 reload smoke は Windows boot 中の guest write が reload 後に overlay hit することを確認している。Windows UI 上で人間が行った設定変更の意味検証は別 artifact として追加可能。
- P4 の raw/no-loadvm browser cold boot は引き続き desktop まで未達。native QEMU で clean shutdown 済み raw、writable overlay raw、full hibernate raw を作っても browser-http/browser-overlay いずれも 20分で Windows logo + spinner から進まない。
- P4 の合格経路は cold boot ではなく external migration checkpoint。旧 `incoming=file:/...&incoming_url=...` は MEMFS LazyFile 経由なので互換 fallback とする。標準経路は `incoming_backend=browser-http&incoming_url=...&incoming_size=...` で、QEMU には `-incoming file:browser-http:...` を渡す。これにより disk と migration stream の両方が Emscripten JS FS から外れる。
- running-state migration file は browser `-incoming file:` で vmstate flags エラーになるため採用しない。stopped-state checkpoint を QMP stdio `cont` で再開する。
- qcow2+loadvm は開発用 fallback。`browser-overlay` でも desktop-like まで戻せるが、`loadvm` 依存が残るため実用経路では使わない。
