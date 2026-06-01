# Win10 QEMU-Wasm64 Dedicated Worker Runtime 再設計案

*`-pthread -sPROXY_TO_PTHREAD` 依存を外し、QEMU を通常 wasm として専用 Web Worker 内で動かすための調査・設計メモ*

作成日: 2026-05-18 / 対象: `/home/kokoa/src/qemu-upstream-wasm64-step1`、`E:\win` artifacts

> **決定事項**
> 現行の `-pthread -sPROXY_TO_PTHREAD` runtime は互換・比較用に残す。
> 新 runtime は最小差分を狙わず、`contrib/wasm64-browser2` 相当の別系統として作る。
> QEMU は Emscripten pthread ではなく、1つの dedicated Web Worker の通常 wasm instance として起動する。
> DOM、HTML event、main-thread proxy、`FS_createLazyFile`、xterm-pty 依存は hot path から外す。
> 入出力は OffscreenCanvas、main/worker `postMessage`、worker 内 `fetch`、OPFS/IndexedDB overlay で再構成する。

## 1. 現行 runtime の依存点

現行の Win10 browser pack はすでに I/O の根本対策をかなり進めているが、実行基盤そのものは Emscripten pthread runtime に強く依存している。

| 領域 | 現行ファイル | 依存内容 |
| --- | --- | --- |
| build flags | `configs/meson/emscripten-memory64-gt4g.txt` | `-pthread`, `-sPROXY_TO_PTHREAD=1`, `-sFORCE_FILESYSTEM`, `-sASYNCIFY=1`, Memory64 固定 heap |
| launcher | `contrib/wasm64-browser/index.html` | main page が Emscripten module を import し、pthread worker 用 `out.js` を patch 済み |
| module args | `contrib/wasm64-browser/module-win10-installed.js` | `-display wasm-canvas`、lazy file、browser block、incoming、QMP cont の URL option を構築 |
| display/input | `ui/wasm-canvas.c` | `MAIN_THREAD_EM_ASM` で DOM canvas に描画し、`emscripten_set_*_callback_on_thread()` で HTML event を登録 |
| disk | `block/browser-http.c`, `block/browser-overlay.c` | disk path は JS FS から外れたが、C から `EM_ASYNC_JS` / `EM_ASM` で Emscripten runtime global に直接触る |
| migration | `io/channel-browser-http.c` | external migration stream は `file:browser-http:...` で FS を外せたが、同じく Emscripten JS glue 依存 |
| main loop | `util/qemu-timer.c` | pthread build の `g_poll()` busy return を `QEMU_WASM64_POLL_YIELD_US` で緩和 |
| TCG | `accel/tcg/tcg-accel-ops-rr.c` | single TCG でも `qemu_thread_create()` で `ALL CPUs/TCG` thread を作る |

重要なのは最後の TCG 行で、`-pthread` を単純に消すだけでは QEMU が起動しない可能性が高い。通常 wasm worker 化では、QEMU の host thread model も単一 worker 内の協調スケジューリングへ畳む必要がある。

## 2. 一次情報からの制約

Emscripten pthread は `SharedArrayBuffer` と Web Worker を使って POSIX pthread を実装する。公式 docs は `-pthread` を compile/link の両方に渡す必要があり、`-sPROXY_TO_PTHREAD` は元の `main()` を pthread 上で動かす mode だと説明している。

ブラウザ main thread では待機や proxy が deadlock/応答停止を起こし得るため、Emscripten は `PROXY_TO_PTHREAD` を推奨している。ただし、今回の目的はこの仕組み自体を外すことなので、Emscripten pthread の「main を worker に逃がす」設計には乗らない。

通常の dedicated worker では DOM を直接操作できない。一方で worker は `fetch()` / `XMLHttpRequest` を使える。`postMessage()` は structured clone と transfer list で main/worker 間のデータを渡せる。`OffscreenCanvas` は main の `<canvas>` から `transferControlToOffscreen()` で worker へ渡せる。

OPFS の `FileSystemSyncAccessHandle` は dedicated worker 内だけで使える同期 file handle で、大きなランダム更新に向く。これは QEMU overlay write path と相性がよい。

参照:

- Emscripten pthreads: https://emscripten.org/docs/porting/pthreads.html
- Emscripten Modularized Output: https://emscripten.org/docs/compiling/Modularized-Output.html
- Emscripten settings `ENVIRONMENT`: https://emscripten.org/docs/tools_reference/settings_reference.html
- Emscripten Asyncify: https://emscripten.org/docs/porting/asyncify.html
- Emscripten Fetch API: https://emscripten.org/docs/api_reference/fetch.html
- MDN Web Workers: https://developer.mozilla.org/en-US/docs/Web/API/Web_Workers_API/Using_web_workers
- MDN Worker `postMessage`: https://developer.mozilla.org/en-US/docs/Web/API/Worker/postMessage
- MDN OffscreenCanvas: https://developer.mozilla.org/en-US/docs/Web/API/OffscreenCanvas
- MDN `transferControlToOffscreen`: https://developer.mozilla.org/en-US/docs/Web/API/HTMLCanvasElement/transferControlToOffscreen
- MDN `FileSystemSyncAccessHandle`: https://developer.mozilla.org/docs/Web/API/FileSystemSyncAccessHandle

## 3. 目標アーキテクチャ

```text
Main browser thread
  - DOM shell / status UI
  - HTMLCanvasElement ownership before transfer
  - keyboard / pointer / wheel event collection
  - Playwright-observable stats mirror
  - creates Dedicated Worker
  - transfers OffscreenCanvas
          |
          | postMessage(control, input, qmp, stats)
          v
Dedicated VM Worker
  - imports Emscripten ES module built without pthreads
  - owns QEMU wasm instance and linear memory
  - owns OffscreenCanvas 2D context
  - owns HTTP Range fetch cache
  - owns OPFS/IndexedDB overlay
  - runs QEMU main loop cooperatively
          |
          v
QEMU normal wasm
  - browser display backend calls worker JS canvas bridge
  - browser input backend drains worker input queue
  - browser block backend calls worker JS storage bridge
  - browser QIOChannel calls worker JS migration bridge
  - no Emscripten pthread workers
```

主眼は「QEMU を UI thread から逃がす」ではなく、「Emscripten pthread runtime と main-thread proxy を runtime の前提から外す」こと。DOM 操作は main thread に閉じ、QEMU は worker 内で通常 wasm として走らせる。

## 4. Build 方針

新しい Meson cross file を追加する。

```text
configs/meson/emscripten-worker-memory64.txt
```

初期 linker 方針:

```text
-sENVIRONMENT=worker
-sMODULARIZE=1
-sEXPORT_ES6=1
-sWASM_BIGINT
-sALLOW_TABLE_GROWTH
-sINITIAL_MEMORY=4295032832
-sMAXIMUM_MEMORY=4295032832
-sASYNCIFY=1
-sASYNCIFY_STACK_SIZE=4194304
-sASYNCIFY_IMPORTS=qemu_js_sleep,qemu_js_fetch_range,qemu_js_overlay_flush,qemu_js_migration_read
```

明示的に外すもの:

```text
-pthread
-sPROXY_TO_PTHREAD=1
-sPTHREAD_POOL_SIZE=...
```

`-sFORCE_FILESYSTEM` は初期方針では外す。BIOS/firmware など小さい read-only asset のために MEMFS が必要なら、disk/migration とは別の「small asset FS」として限定的に戻す。Win10 disk、migration stream、overlay は Emscripten JS FS を通さない。

`--proxy-to-worker` は使わない。これは Emscripten が生成する proxy runtime であり、今回作りたい明示的な host protocol / worker protocol とは別物。

## 5. QEMU host thread model

### 5.1 問題

QEMU は POSIX host では main loop thread と vCPU thread を分ける。`accel/tcg/tcg-accel-ops-rr.c` の `rr_start_vcpu_thread()` は single TCG でも `qemu_thread_create()` を呼び、`rr_cpu_thread_fn()` の無限 loop で TCG を実行する。

通常 wasm worker では pthread がないため、この構造をそのまま使えない。worker を複数作っても、通常 wasm memory は pthread build のように共有されないため、QEMU の C heap と CPU state を別 worker から触れない。

### 5.2 方針

新 runtime では QEMU host thread を1本に畳む。

候補実装:

| 案 | 内容 | 判定 |
| --- | --- | --- |
| A: pthread stub | `qemu_thread_create()` を no-op/stub にする | 不可。TCG CPU loop が動かない |
| B: rr_cpu_thread_fn を main loop へ直結 | CPU loop を main loop iteration から直接呼ぶ | 採用候補。最初に調査 |
| C: 新 `tcg-accel-ops-browser.c` | vCPU thread 関数を browser cooperative task に移植 | 本線 |
| D: 手動 Web Worker threads | pthread ではない複数 worker を自前実装 | 通常 wasm memory を共有できないため不採用 |

本線は C。`rr_cpu_thread_fn()` の中身を参考に、無限 thread ではなく「一定予算だけ CPU を進めて戻る」関数へ分解する。

```c
void browser_tcg_start_vcpu(CPUState *cpu);
bool browser_tcg_step(int64_t budget_ns_or_tb);
void browser_tcg_kick(void);
```

`browser_tcg_step()` は以下を行う。

1. pending CPU event を処理する。
2. runnable CPU を選ぶ。
3. `tcg_cpu_exec(cpu)` を呼ぶ。
4. 一定条件で worker event loop へ戻る。
5. 続きが必要なら QEMU BH/timer または JS host scheduler で再実行する。

この変更により `qemu_thread_create()` は browser worker build では原則禁止できる。残った call site は build 時または runtime assert で潰す。

## 6. Worker event loop と Asyncify

worker は QEMU wasm を動かすが、JS の `fetch()`、`postMessage`、timer callback を処理するには worker event loop へ制御を返す必要がある。

初期実装は Asyncify を残す。

```text
qemu_poll_ns(timeout)
  -> runnable work がない
  -> qemu_js_sleep(min(timeout, maxYieldMs))
  -> Asyncify で worker event loop に戻る
  -> fetch/input/timer が進む
  -> QEMU C stack を resume
```

`qemu_js_sleep()` は worker 内の Promise wrapper とする。

```javascript
export async function qemu_js_sleep(ms) {
  await new Promise(resolve => setTimeout(resolve, ms));
}
```

この時点では「Asyncify なし」は狙わない。`fetch()` と QEMU の同期的 block/migration API をつなぐには、初期段階では Asyncify が最も安い。後段で main loop を完全 step 化できたら、Asyncify を減らす。

## 7. Display: OffscreenCanvas backend

現行 `ui/wasm-canvas.c` は DOM を直接触るため、新 runtime では別 backend にする。

```text
ui/browser-canvas.c
```

QEMU 側:

- `DisplayChangeListenerOps` は既存 `wasm-canvas` と同じ発火点を使う。
- `dpy_gfx_update` で dirty rectangle を worker JS bridge へ渡す。
- DOM lookup、HTML event registration、`MAIN_THREAD_EM_ASM` は使わない。

Worker JS 側:

- main thread から transferred `OffscreenCanvas` を受け取る。
- `canvas.getContext('2d', { alpha: false })` を保持する。
- wasm `HEAPU8` から BGRA/XRGB を RGBA `ImageData` に変換する。
- `putImageData()` で dirty rectangle を描画する。

初期 API:

```c
void qemu_browser_canvas_init(int width, int height);
void qemu_browser_canvas_update(
    uint8_t *surface,
    int width,
    int height,
    int stride,
    int format,
    int x,
    int y,
    int w,
    int h);
```

JS 実装は wasm worker 内に置く。main thread に pixel buffer を戻さない。これにより postMessage の大容量転送を避ける。

fallback:

- OffscreenCanvas がない場合は unsupported とする。
- 将来の fallback として worker が `ImageBitmap` または transferable RGBA buffer を main へ送る経路は設計可能だが、初期対象は Chromium 系に限定する。

## 8. Input: main DOM events から worker queue へ

DOM event は main thread で収集する。worker は DOM を持たないため、Emscripten `html5.h` callback は使わない。

Main thread:

```javascript
canvas.addEventListener('pointermove', e => postInput(...));
canvas.addEventListener('pointerdown', e => postInput(...));
canvas.addEventListener('pointerup', e => postInput(...));
document.addEventListener('keydown', e => postInput(...));
document.addEventListener('keyup', e => postInput(...));
canvas.addEventListener('wheel', e => postInput(...));
```

Message shape:

```json
{ "type": "input.pointer", "seq": 12, "x": 25, "y": 760, "buttons": 1, "button": 0, "kind": "down" }
{ "type": "input.key", "seq": 13, "code": "Enter", "key": "Enter", "down": true, "ctrl": false, "alt": false, "shift": false, "meta": false }
{ "type": "input.wheel", "seq": 14, "deltaX": 0, "deltaY": -120 }
```

Worker:

- message handler は直接 QEMU input API を呼ばず、まず ring/queue に積む。
- QEMU 側の browser input backend が main loop / display refresh / timer で queue を drain する。
- reentrancy を避けるため、worker JS callback 中に wasm C へ割り込まない。

初期 C API:

```c
void qemu_browser_input_drain(void);
```

高頻度入力で postMessage 遅延が問題になった場合だけ、SAB ring buffer を optional にする。これは pthread 用 wasm memory ではなく、main/worker 間の独立した input queue として使う。初期設計の必須条件にはしない。

## 9. Storage: worker fetch と overlay

### 9.1 read-only base

現行 `browser-http` の考え方は維持するが、Emscripten runtime global への `EM_ASM` 依存を整理する。

```text
block/browser-http.c
  -> qemu_browser_block_read(url, offset, len, dst)
  -> worker JS RangeStore.read()
```

Worker JS:

```javascript
class RangeStore {
  async read(url, offset, length) {
    const response = await fetch(url, {
      headers: { Range: `bytes=${offset}-${offset + length - 1}` },
      cache: 'force-cache',
    });
    return new Uint8Array(await response.arrayBuffer());
  }
}
```

C からは同期関数に見せる。初期は Asyncify import で `await fetch()` を bridge する。

### 9.2 migration stream

external checkpoint は本線として残す。ただし `file:browser-http:...` の QIOChannel は worker JS store を使うよう再実装する。

```text
QIOChannel browser-migration
  - sequential read
  - known size optional
  - EOF explicit
  - async fetch via Asyncify
```

現行で通った stopped-state checkpoint + QMP `cont` は、新 runtime の最初の Win10 desktop gate にする。

### 9.3 writable overlay

初期 provider:

| Provider | 用途 | 備考 |
| --- | --- | --- |
| in-memory dirty chunks | smoke | reload persistence なし |
| IndexedDB | compatibility | async API なので Asyncify または write-back queue が必要 |
| OPFS SyncAccessHandle | 本線 | dedicated worker で同期 read/write/flush できる |

本線は OPFS chunk store。

```text
browser-overlay:
  read:
    dirty chunk in memory/OPFS -> base Range fallback
  write:
    read-modify-write dirty chunk
    keep dirty in memory
    schedule flush
  flush:
    write chunk tmp
    flush handle
    update manifest generation
```

OPFS handle の作成は async なので、QEMU 起動前の worker init phase で manifest と handles を準備する。QEMU 実行中の read/write hot path では sync handle を使う。

## 10. Serial / monitor / QMP

現行は xterm-pty と Emscripten stdio/TTY を main page 側に寄せている。新 runtime では専用 chardev を作る。

```text
chardev/browser.c
```

方向:

- QEMU stdout/stderr/serial/QMP output は worker から main へ `postMessage({type:"serial.out", bytes/text})`
- main は必要なら terminal UI に表示する。
- QMP command は main から worker へ `postMessage({type:"qmp.in", text})`
- worker queue を QEMU chardev backend が drain する。

QMP `cont` は runtime feature として残すが、xterm input hack ではなく chardev queue から送る。

## 11. Main/Worker protocol

Main -> worker:

```json
{ "type": "init", "canvas": "<OffscreenCanvas>", "config": { "memory": "2048M", "args": [] } }
{ "type": "input.pointer", "seq": 1, "x": 25, "y": 760, "buttons": 1, "kind": "down" }
{ "type": "input.key", "seq": 2, "code": "Enter", "down": true }
{ "type": "qmp.in", "text": "{\"execute\":\"cont\"}\n" }
{ "type": "control.stop" }
{ "type": "control.reset" }
{ "type": "stats.request" }
```

Worker -> main:

```json
{ "type": "ready" }
{ "type": "status", "state": "loading-wasm" }
{ "type": "display.resize", "width": 1024, "height": 768 }
{ "type": "serial.out", "text": "..." }
{ "type": "qmp.out", "text": "..." }
{ "type": "stats", "block": {}, "migration": {}, "canvas": {}, "input": {} }
{ "type": "error", "message": "...", "stack": "..." }
```

Stats は main thread 側に mirror し、既存 Playwright smoke が `window.__qemuWasm64...` で読めるようにする。

## 12. 実装フェーズ

| Phase | 目的 | 作業 | Gate |
| --- | --- | --- | --- |
| P0 worker shell | pthread なし wasm を dedicated worker で instantiate | 新 htdocs、worker launcher、no-pthread cross file、small dummy main | worker が起動し status/stats を返す |
| P1 QEMU thread collapse | QEMU が pthread なしで初期化し main loop へ入る | browser thread backend、browser TCG ops、`qemu_thread_create` 残存検出 | BIOS/No boot device まで到達 |
| P2 OffscreenCanvas display | DOM proxy なしで描画 | `ui/browser-canvas.c`、worker canvas bridge | firmware または Win10 checkpoint frame を描画 |
| P3 input/chardev | main event と QMP を postMessage 化 | browser input backend、browser chardev、QMP cont | checkpoint 復帰後に `cont`、キー/クリック counter |
| P4 storage read | worker fetch disk/migration | browser-http v2、migration channel v2、Asyncify fetch | external checkpoint desktop-like 到達、LazyFile stats なし |
| P5 overlay | reload persistence | OPFS/IndexedDB provider、manifest/journal | guest write、reload overlay hit |
| P6 performance | CPU/I/O/UX | cooperative yield tuning、TCG budget、canvas batching | Start UX、STOP idle CPU、running CPU profile |

## 13. 最初に作るべき spike

1. `configs/meson/emscripten-worker-memory64.txt` を追加し、`-pthread` なしで configure がどこまで進むか確認する。
2. `qemu_thread_create()` が必要になる call path を build/runtime で列挙する。
3. `tcg-accel-ops-browser.c` の最小 skeleton を作り、`rr_start_vcpu_thread()` を置き換える。
4. `system/runstate.c:qemu_main_loop()` は維持し、`qemu_poll_ns()` だけ worker Asyncify sleep 対応にする。
5. disk なし、`-display browser-canvas`、SeaBIOS 画面または No bootable device を OffscreenCanvas に出す。

この順番にする理由は、worker shell や canvas よりも QEMU host thread collapse が最大リスクだから。ここが通らなければ storage や Win10 checkpoint には進めない。

## 14. リスク

| リスク | 影響 | 対策 |
| --- | --- | --- |
| QEMU が pthread 前提を深く持つ | build 不能または起動不能 | browser 専用 thread backend と TCG ops を別実装。残存 `qemu_thread_create` は fail-fast |
| TCG が worker event loop を長時間占有 | input/fetch が遅れる | TCG step budget、`emscripten_sleep(0)` yield、main loop step 化 |
| Asyncify の overhead | wasm size/速度悪化 | 初期のみ採用。後段で step-driven main loop と QEMU coroutine callback へ移行 |
| OffscreenCanvas 2D 変換 cost | desktop 更新でCPU増 | dirty rect batching、ImageData cache、将来 WebGL texture upload |
| OPFS browser差 | 永続化が不安定 | 初期対象 Chromium。IndexedDB fallback を維持 |
| Memory64 support | Chromium 以外で動かない | 初期対象 Chromium。unsupported を明示 |
| no-pthread で SAB 不要化しても optional SAB input を使う場合 | COOP/COEP が再び必要 | SAB ring は optional。標準は postMessage queue |

## 15. 検証 matrix

| Gate | URL/構成 | 合格条件 |
| --- | --- | --- |
| G0 worker boot | browser2 dummy | worker 起動、wasm instantiate、status ready |
| G1 firmware | disk none | OffscreenCanvas に firmware/no boot frame |
| G2 checkpoint restore | external checkpoint + read-only raw | desktop-like frame、QMP RESUME |
| G3 input | checkpoint desktop | mouse/key counter、Start 座標クリックの canvas transition |
| G4 storage | browser-http v2 | LazyFile warning なし、worker fetch stats あり |
| G5 overlay | browser-overlay v2 | reload 後 overlay hit |
| G6 CPU | QMP stop after desktop | STOP idle CPU が現行 pthread path 以下 |

## 16. 現行計画からの扱い変更

現行 `browser-http` / `browser-overlay` / QIOChannel migration の設計は捨てない。ただし実装は「Emscripten pthread 内で main thread proxy を避ける」ためのものなので、新 runtime では API 境界を整理して移植する。

残す概念:

- raw base + external migration checkpoint
- `browser-http` read-only Range backend
- writable overlay manifest
- `__qemuWasm64BlockStats` 相当の runtime stats
- QMP `cont`
- Win10 desktop checkpoint artifact

捨てる/置き換えるもの:

- `-sPROXY_TO_PTHREAD`
- Emscripten pthread worker pool
- `MAIN_THREAD_EM_ASM` DOM drawing
- `emscripten_set_*_callback_on_thread` input
- `FS_createLazyFile` disk/migration path
- xterm-pty を QEMU stdio の中核にする構成
- generated `out.js` への pthread loader patch

## 17. 推奨する次アクション

次に実装へ入るなら、最初のチケットは「no-pthread configure/build spike」ではなく、以下の2点を同時に見るのがよい。

1. no-pthread build がどの symbol / thread API で落ちるかの一覧化。
2. `rr_cpu_thread_fn()` を browser cooperative TCG loop に分解できるかの最小 patch。

理由は、build flag の整理だけ通っても TCG vCPU thread を畳めなければ Win10 には到達しないため。設計上の最大不確実性は storage ではなく QEMU host thread model にある。
