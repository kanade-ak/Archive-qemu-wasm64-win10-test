# win10-qemu-wasm64 軽量化/高速化と再設計計画

作成日: 2026-05-21 JST

## 目的

この文書は、Windows 10 / QEMU wasm64 版を「起動できる」段階から「実用操作できる」段階へ進めるための、効果優先の軽量化/高速化計画である。

優先順位は作業量で決めない。実装が大きくても、実用化への効果が大きいものを上位に置く。単なる delay 値の微調整や retry 回数の追加は、補助策として扱う。

調査対象は以下。

- `E:\win\docs\qemu-wasm64\plans\*.md`
- `E:\win\measurements\qemu-wasm64\2026-05-20\*.json`
- `E:\win\artifacts\qemu-wasm64\2026-05-20\*`
- WSL 側 `/home/kokoa/src/qemu-upstream-wasm64-step1`
- WSL 側 `/home/kokoa/src/build-qemu-upstream-wasm64-step1-worker-runtime`

## 現在地

WSL 側の本線は `qemu-upstream-wasm64-step1-win10`。現在の dedicated worker runtime は、古い pthread/proxy runtime ではなく、通常 wasm instance を 1 つの dedicated worker 内で動かす構造になっている。

確認済みの重要点。

| 領域 | 現状 |
| --- | --- |
| build | `configs/meson/emscripten-worker-memory64.txt` は `-sENVIRONMENT=worker`, `-sMODULARIZE=1`, `-sASYNCIFY=1`。`-pthread` / `PROXY_TO_PTHREAD` は使わない。 |
| runtime | `contrib/wasm64-browser2/index.html` と `vm-worker.js` が worker 起動、OffscreenCanvas、input queue、QMP/chardev、stats mirror を持つ。 |
| storage | `browser-http` / `browser-overlay` により disk と migration stream は Emscripten JS FS hot path から外れている。 |
| vCPU | `accel/tcg/tcg-accel-ops-browser.c` が vCPU thread を browser cooperative BH/timer に畳んでいる。 |
| TB runtime | `tcg/wasm64.c` は TB 実行 loop、module instantiate/cache、runtime TB budget、host event exit を持つ。 |
| device/input | `ui/browser-canvas.c`、`hw/usb/dev-hid.c`、`hw/usb/hcd-xhci.c`、`hw/timer/hpet.c` に browser 専用の計測・retry・notify 調整が入っている。 |

つまり、現在の主問題は「I/O root cause」や「pthread proxy root cause」ではない。主問題は、browser worker 上で QEMU TCG と virtual timer と input/device をどう実行するかという、qemu-wasm64 の実行モデルそのものに移っている。

## 計測からの結論

主な計測ファイルは `measurements/qemu-wasm64/2026-05-20/` 配下。

| 計測 | 結果 | 判断 |
| --- | ---: | --- |
| `system-prep-ok-profile-stable2-nohist-90s-20260520-r1.json` | desktop 復元 7425 ms | checkpoint 復元は実用圏に近い |
| 同上 | OK 後画面遷移 22309 ms | 入力後の guest 実行密度が足りない |
| 同上 | renderer CPU 67.786% | 遷移中は CPU/TCG が支配的 |
| 同上 | HPET callbacks 54 | timer wake は残るが単独主因ではない |
| 同上 | HID changed/polls 3/3 | 入力配送自体は成立している |
| 同上 | disk reads 2 / 33280 bytes | OK 後遷移の支配要因ではない |
| 同上 | migration restore read 1.556 GB / 93 ranges | 初期復元は大きいが OK 後遷移とは別 |
| `system-prep-idle-profile-stable2-30s-20260520-r1.json` | renderer CPU 24.434% | idle でも TCG/timer が残る |
| 同上 | HPET callbacks 199 | idle 中の周期 timer wake が多い |
| 同上 | TCG entries 約 2033-2080 | 30 秒 idle でも TCG loop に入り続ける |
| 同上 | active schedules 約 127-130 | slice 再スケジュールが残る |
| 同上 | disk reads 6 / 17920 bytes | idle I/O は主因ではない |
| `system-prep-idle-old-active0-hpet1000-60s-20260520-r1.json` | renderer CPU 79.2% | 旧 active=0 系は重すぎる |
| 同上 | TCG entries 6967 | 即時再スケジュールが CPU を燃やす |
| 同上 | wasmTb instantiateCalls 156477 | instantiate churn も増幅要因 |
| `artifacts/qemu-wasm64/2026-05-20/native-ok-returntrace-20260520-r1/summary.json` | native OK 遷移 2747 ms | guest 側だけなら数秒で反応できる |

重要なのは native QEMU で同じ OK 遷移が約 2.75 秒で進む点である。Windows guest や checkpoint 自体が 22 秒必要としているのではなく、wasm64/browser 実行モデルが native の約 8 倍まで遅くしている。

## 主原因

### 1. TB 実行密度が低い

`tcg/wasm64.c` の `tcg_qemu_tb_exec()` は TB ごとに以下を繰り返す。

1. host event / runtime TB budget を確認する。
2. TB instance を探す。
3. 必要なら instantiate する。
4. Wasm TB または TCI を呼ぶ。
5. `ctx.tb_ptr` に次 TB が入っていれば loop 継続、なければ QEMU 側へ戻る。

現行の worker profile は安定性優先で以下の制約を入れている。

- `QEMU_WASM64_TCG_NO_GOTO=1`
- `QEMU_WASM64_TCG_MAX_INSNS=64`
- `QEMU_WASM64_TCG_RUNTIME_TB_BUDGET=4096`
- `QEMU_WASM64_TCG_YIELD_INTERVAL=0`
- `QEMU_WASM64_TCG_ACTIVE_DELAY_MS=2000` in stable3
- `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=300000`
- post-input 中だけ active delay 0

これは入力や timer を取りこぼさないためには有効だが、TB を細かく刻み、C/QEMU dispatcher と Wasm TB の境界往復を増やす。ブラウザではこの固定費が大きい。

`tcg/wasm64/tcg-target.c.inc` では browser non-pthread で same-TB in-Wasm loop が無効化されており、`goto_tb` も基本的に `ctx.tb_ptr` を返して caller 側へ制御を戻す。したがって、現行は「短い TB をたくさん実行する」構造になっている。

### 2. Timer が idle を起こし続ける

`hw/timer/hpet.c` には HPET min period clamp、late delay、stats が入っているが、これは callback 頻度を抑える調整であり、browser 向けの idle scheduler ではない。

`accel/tcg/tcg-accel-ops-browser.c` は BH 内で `qemu_clock_run_all_timers()` を CPU 実行前後に呼び、その後 `browser_tcg_schedule_next_slice(idle)` で次 slice を予約する。guest が実質 idle でも、HPET や virtual timer が worker を起こす限り、renderer CPU は下がりきらない。

### 3. 入力は届くが、guest が処理するまでが遅い

`vm-worker.js` の input queue、`ui/browser-canvas.c` の drain、`dev-hid.c` の HID changed/poll、`hcd-xhci.c` の event notify/defer は成立している。計測でも HID changed/polls は出ている。

問題は、クリック後に guest 側の UI thread が十分な密度で進まないこと。現行の post-input boost は active delay を 0 にするが、TB fragmentation と timer/device 境界の固定費は残る。入力 fast lane は「worker を急いで起こす」だけでなく、「HID report 消費、xHCI event、interrupt ack、guest の最初の画面更新」までを進捗条件にした bounded burst である必要がある。

### 4. I/O は現在の OK 後遷移では主因ではない

`browser-http` / `browser-overlay` によって、post-desktop disk I/O は大幅に軽くなっている。OK 後遷移では disk read が 2 回 / 33280 bytes 程度しかない。

ただし実用化全体では、初期 migration stream 1.5 GB 級の復元、OPFS provider、checkpoint サイズ削減は引き続き重要である。I/O は「OK 後 22 秒」の主因ではないが、「ロード開始から操作可能まで」の UX には効く。

## 効果優先の再設計方針

実用化のための中心方針は、delay 調整ではなく以下の 3 つである。

1. Wasm 内で多くの TB を連続実行し、C/JS/QEMU dispatcher 境界を減らす。
2. guest idle と browser idle を対応させ、timer による無駄な wake を減らす。
3. 入力から guest-visible change までを通常 active delay から切り離す。

この 3 つを qemu-wasm64 の設計単位として分離する。

```text
browser worker
  -> browser scheduler
      - active / post-input / quiet / guest-idle / stopped
      - host wake deadline
      - input and device urgency
  -> wasm64 trace runtime
      - TB chain / superblock / trace cache
      - bounded interrupt/timer/host-event checks
      - invalidation and helper-call policy
  -> device fast lane
      - canvas input queue
      - HID report progress
      - xHCI event/interrupt progress
      - APIC/guest-visible progress markers
  -> storage/runtime services
      - browser-http / browser-overlay
      - migration stream
      - OPFS/IndexedDB provider
      - stats timeline
```

## 実用化目標

現時点の暫定合格ライン。

| 項目 | 現状 | 実用化目標 |
| --- | ---: | ---: |
| checkpoint desktop 復元 | 約 7.4 秒 | 10 秒以下を維持 |
| System Preparation Tool OK 後遷移 | 約 22.3 秒 | 5 秒以下、最終 3 秒台 |
| native 同条件 OK 後遷移 | 約 2.75 秒 | wasm/browser overhead を 2 倍以内へ |
| post-desktop idle renderer CPU | 約 24% | 5% 以下、最終 1-3% |
| idle TCG entries | 約 2000 / 30 秒 | 10 分の 1 以下 |
| input enqueue -> HID report | 未分解 | 50 ms 以下 |
| HID report -> first guest screen diff | 未分解 | 3 秒以下 |
| OK 後 disk read | 32 KiB 程度 | 現状維持 |

## P0: 計測基盤を先に固定する

目的は最適化そのものではなく、再設計の効果を誤判定しないための timeline を作ること。

追加すべき timeline。

| Marker | 取得場所 |
| --- | --- |
| host input enqueue seq/time | `contrib/wasm64-browser2/vm-worker.js` |
| canvas input pop/drain | `ui/browser-canvas.c` |
| QEMU input event sent | `ui/input.c` |
| HID changed / HID poll / NAK | `hw/usb/dev-hid.c` |
| xHCI transfer complete / event ring enqueue | `hw/usb/hcd-xhci.c` |
| xHCI interrupt raise / guest ack | `hw/usb/hcd-xhci.c`, `hw/usb/hcd-xhci-pci.c` |
| APIC interrupt accept / EOI | `hw/intc/apic.c` |
| TCG entry/exit reason | `accel/tcg/cpu-exec.c`, `tcg/wasm64.c` |
| TB chain length / trace length / helper-call ratio | `tcg/wasm64.c`, `tcg/wasm64/tcg-target.c.inc` |
| display dirty / first visible diff | `ui/browser-canvas.c`, Playwright harness |
| HPET arm/callback/coalesce | `hw/timer/hpet.c` |
| virtual clock drift | `system/cpu-timers.c`, `util/qemu-timer.c` |

合格条件。

- OK click の 22 秒を、input latency、device latency、interrupt latency、guest execution latency、display latency に分解できる。
- native QEMU の同じ marker と比較できる。
- TB exit reason を `budget`, `host-event`, `timer`, `interrupt`, `helper`, `goto`, `exception` 程度に分類できる。
- 1 秒ごとの TB/s、Wasm TB/s、TCI fallback/s、instantiate/s、avg chain length を取得できる。

P0 は地味だが、以降の大きな再設計の当たり外れを即座に判断するために必須。

## P1: Wasm TB trace / superblock dispatcher

最優先。OK 後 22 秒を直接短縮する可能性が最も高い。

### 現行の問題

現行は TB 間の遷移が頻繁に C/QEMU dispatcher へ戻る。さらに安定 profile の `NO_GOTO=1` と `MAX_INSNS=64` により、TB が短くなっている。

この設計では、guest が UI 処理を進めるために必要な大量の小 TB が、ブラウザ worker / Wasm / C runtime の固定費に潰される。

### 方針

`tcg/wasm64.c` に、単体 TB cache とは別に trace/superblock cache を作る。

```text
start TB
  -> direct goto_tb target
  -> next TB
  -> next TB
  -> ...
  -> bounded check
  -> continue or exit
```

設計方針。

- hot な direct branch / `goto_tb` を Wasm trace 内で解決する。
- helper-call を含む TB は最初から trace 境界にするか、call-safe trace として短く扱う。
- indirect jump、exception、interrupt pending、self-modifying code、TB invalidation は必ず exit する。
- N TB、N guest instruction、N microseconds のいずれかで bounded check を入れる。
- host input seq、timer deadline、interrupt pending、display/device urgent が来たら trace を止める。
- browser non-pthread で無効化している same-TB loop は、無制限 loop として戻すのではなく、bounded loop として復活させる。
- `QEMU_WASM64_TCG_NO_GOTO=1` を恒久前提にしない。event check と invalidation で安全性を担保してから、hot path では goto を許可する。

実装単位。

| 領域 | 変更候補 |
| --- | --- |
| trace metadata | `tcg/wasm64.h` に trace header、exit reason、generation を追加 |
| trace build | `tcg/wasm64.c` で TB chain を観測し、hot chain を trace 化 |
| Wasm codegen | `tcg/wasm64/tcg-target.c.inc` で bounded same-TB loop と direct goto を出せるようにする |
| invalidation | TB/page invalidation 時に trace generation を落とす |
| scheduler連携 | `tcg_runtime_tb_budget_reached()` を trace budget と host event check に統合 |
| stats | trace hits/misses、avg trace TBs、exit reason、helper boundary を記録 |

合格条件。

- OK 後遷移が 22.3 秒から 8 秒以下へ落ちる。
- その後、timer/input fast lane と合わせて 5 秒以下を狙える。
- idle 30 秒の TCG entries が少なくとも 3 分の 1 以下になる。
- trace 無効化時に現行 single-TB path へ戻せる。
- helper-call TB を無理につながず correctness risk を抑える。

## 2026-05-21 追記: 実装後の再判定

P0 schema と stable3 tuning を実装・計測した結果、根本原因の判断は変わらない。I/O ではなく、guest 実行密度と scheduler state が主因である。

追加で分かったこと。

| 試行 | 結果 | 判断 |
| --- | ---: | --- |
| low-idle + post-input burst | OK 22517 ms、idle renderer CPU 7.71% | idle TCG entries は 29 / 30s まで下がるが CPU 5% 未達 |
| `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=200000` | OK 23182 ms | 0.2x scale でも timer/interrupt work が増え、短縮しない |
| `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO=0` | OK 39264 ms、instantiate 約89682 | broad goto 許可は instantiate storm を起こす |
| `QEMU_WASM64_INSTANTIATE_NUM=0` | OK 45498 ms、instantiate 約139934 | immediate instantiate は悪化 |
| `QEMU_WASM64_INSTANTIATE_NUM=1000` | OK 20804 ms | compile churn は減るが、まだ 5-8 秒目標には遠い |
| bounded same-TB loop 64 | OK 24164 ms | この checkpoint の hot path は same-TB loop 支配ではない |
| stable3 profile + host-event/cache | OK 21868 ms、idle renderer CPU 7.89% | JS polling overhead は抑えたが、G2/G3/G5 の不足は残る |

したがって、次の本線は以下。

- P1: same-TB loop だけではなく、direct `goto_tb` chain を複数 TB の trace/superblock としてまとめる。helper-call TB は初期実装では trace boundary に固定する。
- P2: 現状 idle run は `idleSchedules=0` のまま active path を使っている。CPU interrupt/work queue/display/block/input/deadline を見る state machine が必要。
- P3: input は HID poll まで 300 ms 前後で到達する。残りは HID poll 後の guest execution/display diff であり、fast lane は guest-visible progress までを終了条件にする必要がある。

## P1: browser scheduler / timer idle policy

idle CPU を下げるための本線。HPET min period を広げるだけでは不十分で、worker scheduler の状態機械が必要。

### 現行の問題

`hpet_arm()` の min period clamp は callback 間隔を延ばせるが、guest idle と host sleep を対応させない。`browser_tcg_bh_fn()` は timer run、input drain、CPU exec、timer run、schedule を繰り返すため、idle でも周期的に起きる。

### 方針

browser runtime に state machine を導入する。

| State | 条件 | 動作 |
| --- | --- | --- |
| `active` | boot、guest work、display dirty、block requestあり | trace/TB を高密度で実行 |
| `post-input` | input seq 増加後、device/guest progress 未完了 | input fast lane budget を優先 |
| `quiet-running` | guest は running だが画面/input/block が静か | timer deadline まで coalesce |
| `guest-idle` | CPU halted、no interrupt、no display dirty、no input、近い deadline なし | host timer 1 本だけで sleep |
| `stopped` | QMP stop / paused | QMP と explicit wake 以外では起こさない |

必要な変更。

- `accel/tcg/tcg-accel-ops-browser.c` の `idle` 判定を `ret == EXCP_HALTED` だけでなく、interrupt pending、work queue、display dirty、block in-flight、timer deadline で判定する。
- `qemu_clock_deadline_ns_all(QEMU_CLOCK_VIRTUAL, ...)` を使い、次に必要な guest timer deadline を host wake deadline に変換する。
- HPET periodic timer は idle 中に callback を毎回走らせず、coalesced deadline として扱う。
- guest-visible time は drift 上限を持つ。起床時に virtual clock をまとめて進め、必要な timer callback を batch 実行する。
- input pending、xHCI event pending、QMP command、block completion は即座に `post-input` または `active` へ戻す。

合格条件。

- idle 30 秒の renderer CPU が 24% から 5% 以下へ落ちる。
- HPET callbacks 199 / 30 秒を 20 以下へ落とす。
- idle 中の TCG entries を 10 分の 1 以下へ落とす。
- input wake 後の first HID report が遅れない。
- Windows clock/timer が明確に破綻しない。

## P1: input/device fast lane

クリック後の体感遅延を短縮するため、通常の active delay と別の進捗駆動 burst を作る。

### 現行の問題

現行の post-input boost は `QEMU_WASM64_TCG_POST_INPUT_ACTIVE_DELAY_MS=0` で worker を起こすが、boost 終了条件が「guest が入力を処理したか」ではない。結果として、空回りするか、逆に必要な区間で十分に進まない。

### 方針

host input seq ごとに `BrowserInputTxn` を作る。

```text
host input enqueue
  -> canvas drain
  -> qemu_input_event_send
  -> HID changed
  -> HID poll success
  -> xHCI event complete
  -> interrupt raised
  -> guest ack/EOI
  -> first display dirty or timeout
```

この transaction が完了するまで、短い bounded burst を優先する。

設計方針。

- pointer down/up を 1 slice に潰さない方針は維持する。ただし transaction として down/up の関係を追跡する。
- HID pending wakeup retry と xHCI notify/defer は「進捗 signal」として扱い、policy は browser scheduler に集約する。
- xHCI event ring が pending のままなら、同じ intr-in endpoint を無制限に回さず、event ack を待つ。
- guest ack/EOI が観測できたら通常 mode へ戻す。
- first display dirty が出たら fast lane を終了する。
- timeout は短く、段階的に落とす。例: 500 ms 強 boost、次に 2 秒 medium、以後通常 policy。

合格条件。

- input enqueue -> HID poll success が 50 ms 以下。
- HID poll success -> first display diff が 3 秒以下。
- OK 後遷移が trace dispatcher と合わせて 5 秒以下。
- idle CPU が post-input boost で長時間上がりっぱなしにならない。

## P1.5: Asyncify と main loop の封じ込め

現行 worker build は Asyncify を残している。storage/migration bridge には有効だが、TCG hot path で Asyncify 境界や JS promise 境界を増やすべきではない。

方針。

- TCG hot path は同期的な bounded step として保つ。
- Asyncify は block/migration/chardev の待ちに限定する。
- `browser_tcg_js_yield()` は固定間隔ではなく scheduler state と deadline に基づいて呼ぶ。
- 将来的には QEMU main loop を step-driven に寄せ、`qemu_js_sleep()` 依存を減らす。

合格条件。

- TCG 中の host yield が input/timer deadline 以外では増えない。
- block/migration async read 中も canvas/input/QMP が固まらない。
- Asyncify stack overflow や unexpected unwind が出ない。

## P2: TB instantiate / compile cache

旧設定では instantiateCalls が 156477 まで増えており、burst 時の増幅要因になっている。ただし現行 stable2 の OK 後遷移では、I/O 同様に第一主因ではない。trace dispatcher の次に効かせる。

方針。

- hot TB と cold TB を分ける。
- helper-call TB は trace 境界にする一方で、単体 module cache は残す。
- instantiate budget は「毎 slice 何個」ではなく、post-input / active / idle の state 別に制御する。
- LRU eviction は trace invalidation と同じ generation 管理に乗せる。
- 可能なら `WebAssembly.Module` の再利用や IndexedDB code cache の効果を測る。ただしブラウザ依存なので本線にはしない。

合格条件。

- OK 後 burst の instantiate count と total ms が現状より半減。
- trace dispatcher 有効時に instantiate が新しい bottleneck にならない。
- memory 使用量が runaway しない。

## P2: display path の軽量化

現時点の OK 後 22 秒の主因ではないが、実用操作では display update cost も効く。

方針。

- dirty rect を 1 frame に batch する。
- `putImageData()` を過剰に呼ばない。
- 30/60 Hz の frame pacing を browser scheduler と共有する。
- 1024x768 の全画面変換が多い場合は WebGL texture upload を検討する。
- stats に convertMs、putMs、pixels、maxMs は既にあるため、P1 後に bottleneck 化したら優先度を上げる。

合格条件。

- UI 操作中の display convert/put が CPU の主因にならない。
- 画面更新を間引いても guest input progress を妨げない。

## P2: storage / migration UX

OK 後遷移では主因ではないが、実用化には必要。

方針。

- 標準経路は `browser-http` disk + `file:browser-http:...` migration + QMP `cont` のまま維持する。
- OPFS SyncAccessHandle provider を `browser-overlay` の本線 provider にする。IndexedDB は fallback。
- checkpoint migration stream は chunk manifest 化し、必要なら圧縮または zstd dictionary を検討する。
- restore 済み checkpoint を user local cache に保存し、2 回目以降の 1.5 GB Range read を減らす。
- cold boot は別目標として扱う。まず実用操作可能な checkpoint UX を完成させる。

合格条件。

- 初回 desktop 復元 10 秒以下を維持。
- warm restore で migration network/read bytes を大きく減らす。
- overlay write/reload persistence が UI 操作後にも壊れない。

## P3: qemu-wasm64 の構造再設計

上記 P1/P2 を場当たり patch にしないため、qemu-wasm64 を以下の境界で再設計する。

### 1. `wasm64 trace runtime`

責務。

- TB module cache
- trace/superblock cache
- helper-call boundary
- TB/page invalidation
- trace exit reason
- host event / timer / interrupt checks

対象ファイル。

- `tcg/wasm64.c`
- `tcg/wasm64.h`
- `tcg/wasm64/tcg-target.c.inc`
- `accel/tcg/cpu-exec.c`

### 2. `browser scheduler`

責務。

- active / post-input / quiet / guest-idle / stopped state
- host wake deadline
- virtual clock drift control
- timer batch/coalesce
- TCG slice/trace budget

対象ファイル。

- `accel/tcg/tcg-accel-ops-browser.c`
- `util/qemu-timer.c`
- `system/cpu-timers.c`
- `include/qemu/timer.h`
- `hw/timer/hpet.c`
- `hw/timer/i8254.c`

### 3. `browser device fast lane`

責務。

- input transaction
- HID report progress
- xHCI event progress
- interrupt raise/ack progress
- post-input burst stop condition

対象ファイル。

- `contrib/wasm64-browser2/vm-worker.js`
- `ui/browser-canvas.c`
- `ui/input.c`
- `hw/usb/dev-hid.c`
- `hw/usb/hcd-xhci.c`
- `hw/usb/hcd-xhci-pci.c`
- `hw/intc/apic.c`

### 4. `browser storage services`

責務。

- HTTP Range base read
- OPFS/IndexedDB overlay
- migration stream
- restore cache
- runtime stats

対象ファイル。

- `block/browser-http.c`
- `block/browser-overlay.c`
- `contrib/wasm64-browser2/vm-worker.js`
- `contrib/wasm64-browser2/index.html`

### 5. `measurement schema`

責務。

- stable JSON schema
- per-phase timeline
- native/wasm comparable event names
- regression gates

対象。

- `contrib/wasm64-browser/win10-post-desktop-profile.js`
- 既存 Playwright measurement scripts
- `measurements/qemu-wasm64/` の summary schema

## 推奨実装順

作業量を無視して、効果で並べる。

1. P0 timeline instrumentation を入れる。
2. P1 Wasm trace/superblock dispatcher を最小実装する。
3. P1 browser scheduler / timer idle policy を入れる。
4. P1 input/device fast lane を transaction 化する。
5. P1.5 Asyncify と yield を scheduler 管理に寄せる。
6. P2 instantiate/cache を trace runtime に統合する。
7. P2 display batching / WebGL 候補を計測に応じて入れる。
8. P2 OPFS provider と migration restore cache を実用 UX に組み込む。

最初にやらないもの。

- active delay のさらなる手調整。
- HID retry count だけの増減。
- xHCI notify flag だけの組み合わせ探索。
- OK 後遷移の主因としての disk prefetch。
- pthread/proxy runtime への回帰。
- cold boot の完走を最優先にすること。

## 検証 matrix

| Gate | 目的 | 合格条件 |
| --- | --- | --- |
| G0 baseline | stable2 現状再現 | OK 22 秒級、idle 24% 級を再現し、比較対象を固定 |
| G1 timeline | 遅延分解 | input/device/TCG/display のどこで待つかを 1 run で説明可能 |
| G2 trace dispatcher | 実行密度改善 | OK 後遷移 8 秒以下、TB chain length 増加、correctness 破綻なし |
| G3 timer idle | idle CPU 改善 | idle renderer CPU 5% 以下、HPET callback 20/30s 以下 |
| G4 input fast lane | 体感応答改善 | input enqueue -> first display diff 3 秒以下 |
| G5 combined | 実用操作 | OK 後 5 秒以下、idle 5% 以下、disk read 微小、入力欠落なし |
| G6 soak | 安定性 | 30 分 idle + 5 分操作 + reload persistence pass |
| G7 warm UX | 実用ロード | warm restore 10 秒以下、migration/cache/overlay stats が説明可能 |

## 成功判定の注意

1. OK 後の disk read が少ない run でだけ CPU/TCG 改善を判定する。
2. renderer CPU は desktop restore 中、post-click 中、idle 中を分ける。
3. post-input boost は平均 CPU を悪化させやすいので、boost duration ではなく transaction completion で評価する。
4. native QEMU の 2.75 秒を下限目安にし、wasm/browser 固定費をどこまで詰めたかを見る。
5. Windows guest の見た目だけでなく、HID/xHCI/APIC の進捗 marker で入力処理を確認する。

## 低優先または主因ではないもの

- post-desktop disk I/O
  - OK 後遷移では 32 KiB 程度であり主因ではない。
- pthread / `PROXY_TO_PTHREAD`
  - 現行 worker runtime では既に外れている。
- `loadvm` / qcow2 internal snapshot
  - 実用標準経路ではなく、external migration checkpoint が本線。
- active delay 単体 tuning
  - 旧設定より改善はするが、22 秒級の遅さを根本解決しない。
- retry/notify flag の網羅探索
  - fast lane の transaction 化なしでは効果が頭打ちになる。

## まとめ

現在の qemu-wasm64 は、I/O と pthread/proxy の大きな問題を越えた結果、TCG 実行密度、timer idle、input/device progress が主ボトルネックになっている。

実用化に最も効くのは、Wasm TB trace/superblock dispatcher、browser scheduler、input/device fast lane の 3 点である。これらは「軽量化のための小調整」ではなく、qemu-wasm64 をブラウザ実行基盤として再設計する作業になる。

次の実装検討は「delay を何 ms にするか」ではなく、「どの状態で worker が眠り、どの状態で bounded trace として大量の TB を進め、どの guest/device 進捗で burst を止めるか」を中心に置くべきである。

## 2026-05-21 実装後の更新

`win10-qemu-wasm64-practical-redesign-implementation-plan.md` の実装で、以下を確認した。

- xHCI 診断用の `QEMU_WASM64_XHCI_NOTIFY_PENDING_EVENTS=1` / `QEMU_WASM64_XHCI_DEFER_INTR_IN_WHILE_EVENT_PENDING=1` は OK click を regression させるため、標準 profile から外した。これにより OK close は 20-22 秒級へ戻った。
- G4 input fast lane は pass。`system-prep-ok-stable3-default-xhci-safe-r106.json` で HID down/up は 0/184 ms、firstLowDiff は 503 ms。
- G6 storage は pass。`system-prep-ok-stable3-g6-migration-r124.json` で cold desktop 8204 ms、warm desktop 9461 ms、run2 migration rangeBytes 0 / cacheHits 93、overlayHits 2、pendingWrites 0、cacheErrors 0。
- G2/G5 は fail のまま。`system-prep-ok-stable3-default-smoke-r125.json` は desktop 7429 ms、OK transition 22249 ms。
- G3 は pass。`system-prep-idle-stable3-statstimer-initial1s-r171.json` は desktop 7372 ms、idle renderer 4.27%、TCG entry 1/30s、HPET callback 1/30s。guest-timer-aware CPU skip と post-cont stats slowdown を stable3 へ昇格した。

結論は変わらない。I/O と input delivery は pass に近づいたが、実用操作条件を満たすには P1 trace/superblock dispatcher と P2 scheduler state machine の本線実装がまだ必要である。

## 2026-05-22 追加更新 r462-r607

current rebuild で再発した G3 idle 残差を thread profiler で切り分けた。idle 中の CPU は QEMU の post-action TCG ではなく Chromium renderer の `DedicatedWorker` に集中しており、`QEMU_WASM64_POLL_YIELD_US=15000` を stable3 に追加した。

- `system-prep-idle-stable3-pollyield15k-patched-nosample-r475.json`: desktop 7377 ms、renderer 4.80%、browser/node/gpu ほぼ 0、TCG entries 0。
- `system-prep-ok-stable3-pollyield15k-patched-r478.json`: desktop 7391 ms、OK transition 12423 ms。HID poll success 56 ms、xHCI event 365 ms、firstLowDiff 1005 ms、firstDiff 12423 ms。
- final standard `system-prep-ok-stable3-final-standard-r519.json`: desktop 7372 ms、OK transition 12372 ms、inputToHid 51 ms、HID-to-firstDiff 12321 ms。
- final no-sample idle `system-prep-idle-stable3-final-standard-nosample-r520.json`: desktop 7370 ms、renderer 4.37%、TCG entries 0、schedules 15。

G3 は no-sample CPU 測定では current pass に戻った。ただし OK 遷移の支配区間は変わらず、input/HID/xHCI 後の guest/TCG 実行である。r491-r518 で post-input virtual clock、display refresh、`goto_ptr`、trace runtime、same-TB loop、instantiate threshold、hold click、compile/link `-O2`、link `-O3/-Oz` を再確認したが、最終標準の 12.4 秒級を 5 秒 gate へ近づける再現可能な source/profile win は得られなかった。

r521-r533 で、過去に 9-10 秒級まで近づいた `goto_tb` tail-dispatch を current standard 上で再構成した。`goto_tb` helper import は nested no-op helper が 655万回規模に増えて 15.9-17.0 秒級へ悪化し、outer runtime だけの existing-instance continuation も stats-off 14.6 秒級、stats-on は 12.4-15.8 秒級で再現性がなかった。再入 guard で nested は消えたが no-instance/exit/max-tbs が支配し、OK は 14.6 秒級へ悪化した。tail-dispatch 系 patch はすべて戻し、served artifact は no-link-opt 標準 JS 442814 bytes / Wasm 43814438 bytes へ復旧した。

r534-r539 で、superblock/cache の入口を選ぶため一時的に candidate stats probe を入れた。標準実行 path は変えず、trace stats 有効時だけ `trace_last_next_tb` を最大 32 TB まで歩いて stop reason / instance 有無を集計した。minHits16 の `r534` は candidate samples 816099、cold 738612、helper-boundary 70860、cycle 6601、max-tbs 26、missing TB 745543 / 1015251 TB。minHits4 の `r535` でも missing TB 1051113 / 1476615 TB、helper-boundary 96131、max-tbs 192 で、長い候補はほぼ未 instantiate の cold chain だった。既存 instance のみで走れる候補は最大 8 TB、典型は 3-5 TB。default-off でも artifact サイズが増え、idle `r537/r538` は 5.60/5.96% へ悪化したため C 側 probe は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes へ復旧した。復旧後 `r539` も no-sample idle 5.60%、TCG delta 0 で、r520 の G3 pass は実績として残るが current repeat は 5% をまたぐ。

r540-r544 では G3 の現行不安定化を poll yield だけで戻せるか再確認した。`POLL_YIELD_US=10000` は no-sample idle 5.53%、`30000` は idle 4.93% まで下げるが OK `r542` は input->QEMU/HID が 1900 ms へ伸び、OK 14658 ms へ悪化した。一時 `POLL_YIELD_POST_INPUT_US` を追加した dynamic 30ms idle / 15ms post-input も、idle `r543` 5.30%、OK `r544` input->QEMU/HID 2028 ms / OK 15781 ms で不採用。dynamic poll patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes へ復旧した。

r545-r546 では、30ms poll sleep を host event で解除する wakeable sleep opt-in を一時実装した。`POLL_WAKE_ON_HOST_EVENT=1` + 30ms は idle 5.63%、OK input->QEMU/HID 1916 ms、OK 15811 ms で、固定 30ms より良くなかった。worker host-event waiter と C 側 wakeable sleep patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes、`vm-worker.js` 30835 bytes へ復旧した。

r547-r549 では、current standard artifact 上で cold successor continuation を再確認した。default-off `r547` は OK 10142 ms の単発良値だったが、測定 schema に追加した `stats.timeline.transitionValidation` で再正規化すると `transitionBeforeInterrupt=true` で、表示差分が TCG interrupt handled より前に出た proxy-risk run だった。`QEMU_WASM64_TRACE_ALLOW_COLD_CHAIN=1` は minHits4 で OK 15776 ms、minHits64 で OK 15909 msへ悪化し、entries は 512 から 832/896、post-action instantiates は 7294 から 8901/8966 へ増えた。cold-but-instantiated successor を単に走らせるだけでは G2/G5 を閉じられないため patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytesへ復旧した。

r550-r554 では、cold-chain patch revert 後の標準 repeat と、TB module の `__indirect_function_table` import による direct `call_indirect` successor を確認した。標準 repeat `r550` は OK 12421 ms、idle `r551` は no-sample renderer 5.53% で、r550 の再正規化 validation は `transitionAfterInterrupt=true`。r547 の 10.1s は単発外れ値かつ割り込み前 diff のため、安全な G2 証跡から外す。direct table call は default-off `r552` が OK 12377 ms、budget16 `r553` が OK 13609 ms、budget32 `r554` が OK 14673 ms で、entries は 928 から 672/704 へ減ったが、wall time と instantiates が悪化した。direct-call patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes、`vm-worker.js` 30835 bytesへ復旧した。

r555 では、current poll-yield artifact 上で `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=16` を URL override で再確認した。OK は 12375 ms、inputToHid は 54 ms、HID->firstDiff は 12321 ms、entries は 1007、hostYields は 63 で、過去の posthostyield16 単発改善は現行 artifact では再現しない。source/artifact は変更していない。

r556-r558 では、hot entry ごとの TB chain selection をキャッシュする C 側 trace cache を一時実装した。default-off `r556` は OK 12400 ms、cache minHits16 `r557` は OK 15803 ms、allow-cold `r558` は OK 15775 ms で、entries は多少減っても instantiates と wall time が悪化した。C 側に TB ptr chain を保存するだけでは C/Wasm 境界コストも cold/missing TB selection も解けないため patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytesへ復旧した。

r559-r563 では、通常の `call_indirect` による recursive TB call の代わりに Wasm tail-call opcode `return_call_indirect` を使う successor 実験を行った。Chromium は tail-call module を受け付け、budget32/64 では entries 479、schedules 18、OK 11289/11307 ms まで改善した。一方、budget4/16 は 13573/14769 ms へ悪化し、best でも G2 8 秒 / G5 5 秒には届かない。tail-call は C entry と call stack cost を減らせるが、cold/missing TB selection と guest timer cadence は変えられないため patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytesへ復旧した。

r564/r565 では、return-call patch revert 後の標準 artifact を no-sample idle repeat し、renderer 4.80% / 4.67%、TCG entries 0、schedules 15、instantiates 0 を確認した。過去の 5% 超え repeat は TCG delta 0 の renderer/proc sampling edge と扱い、G3 は現行標準 artifact で pass と判定する。

r566-r568 では、既存 C hook の post-input TCI-only path を worker env から一時的に起動した。全 CPL 30s は instantiates を 6975 へ下げたが OK 13510 ms、CPL3-only 30s は OK 12371 ms で標準同等、全 CPL 3s は inputToHid 1951 ms / OK 15793 ms へ悪化した。Wasm instantiation を避けるだけでは G2/G5 残差は閉じず、worker hook は戻して served artifact も標準 worker 30835 bytes へ復旧した。

r569-r572 では、trace/superblock 設計用に trace stats へ guest PC を一時追加した。lookup 方式の r569/r570 は PC が 0 だったため、r571/r572 では実行時 i386 PC を TB header に保存した。r572 の top chains は `0x2e1d60d0 -> 0x2e1d60d9 -> 0x2e1d60e4`、`0x2e20db40 -> 0x2e20db50 -> 0x2e20db71 -> 0x2e20dbae`、`0x2e04bb40 -> 0x2e04bb5f` など、r406/r407 で見えた kernel hot-loop 群と一致する。一方で trace runtime dispatch は cold-chain 458223、no-instance 31204、max-tbs 109114 で止まり、runtime probes も helper-boundary 1554658 / no-instance-entry 821235 / cold-entry 257810 が支配した。hot PC は特定できたが、単一 hot loop fusion だけでは G2/G5 残差を閉じられない。PC diagnostic patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytesへ復旧した。

r573 では、r572 の上位 hot PC 群を `QEMU_WASM64_TCG_SHORT_PC_RANGES` にまとめて入れ、max-insns 64 / goto allowed で current artifact を再測した。OK は 13561 ms、entries 1183、schedules 40、instantiates 8205 / 1089 ms で標準より悪化した。hot PC を短 TB 化するだけでは、cold/missing/helper-boundary 支配を解けない。

r574 では、現行標準 artifact に input-recent trace を再適用した。desktop 7380 ms、OK 14688 ms、firstLowDiff 1004 ms、inputToHid 57 ms、xHCI event 382 ms、x86 interrupt delivered/handled 574/575 ms で、入力から x86 IRQ handling までは現行標準でも速い。一方、HID poll success から final display diff まで 14631 ms を要し、8635 instantiates / 1209 ms も残った。trace overhead で OK は標準 repeat より伸びるが、G5 残差が browser input/HID/xHCI/interrupt delivery ではなく、その後の guest/TCG execution にあるという r406 の結論を現行 artifact でも再確認した。

r575 では、Memory64=2 / `--wasm64-32bit-address-limit` と exact 4GiB memory cap の候補を別 build dir で測った。`PKG_CONFIG_PATH=/builddeps/target/lib/pkgconfig` 付きで configure/build し、生成済み link rsp/build.ninja の memory size を 4294967296 bytes へ補正して JS 430589 bytes / Wasm 40386614 bytes の artifact は作れた。しかし測定は desktop wait timeout >90s で JSON を出せず、Windows 10 checkpoint restore に失敗した。標準 served artifact は JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ戻したため、この方向は G2/G5 の構造候補から外す。

r576-r578 では、既存 TB instance の exported `start(ctx)` 関数群を import する小さな動的 Wasm runner module を opt-in 実装した。狙いは、C 側 trace runtime loop を挟まず runner module 内で `ctx.tb_ptr` を確認しながら複数 TB を連続呼び出すことだった。r576 は OK 15822 ms。測定 script に runner stats を追加した後の r577 は minHits16 / maxTBS8 で runner builds 756、maxCount 8、OK 15854 ms。r578 は minHits64 でも runner builds 1205、maxCount 8、OK 15807 ms だった。dynamic runner module の build churn が大きく、entries 927 / instantiates 8.7-8.8k も標準を改善しない。runner patch は戻し、build/served artifact は標準 JS 442814 bytes / Wasm 43814438 bytesへ復旧した。

r579 では、runner より一段深く、import-free TB の既存 Wasm 関数本体を抽出して同じ動的 Wasm module 内の複数関数へ入れ直し、小さな Wasm dispatcher から `ctx.tb_ptr` を比較しながら内部 call で連続実行する fused module を試した。実装は `QEMU_WASM64_TRACE_FUSED=1` の opt-in で、対象は import を持たない TB に限定した。fused run は builds 197、cache hits 163515、calls 163712、max 8 TB と実際に動いたが、OK は 15834 ms。対照の同一 artifact / trace runtime control は OK 14678 ms だったため、internal fused module も改善ではなく悪化である。fused patch は戻し、served/build artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r580 では、r579 の C->JS lookup/stats overhead を切り分けるため、entry TB header に fused function pointer/hash/count を持つ C-side cache 版を試した。JS lookup を build 時だけに減らしても OK は 15830 ms、builds 218、entries 992、instantiates 8865 / 1195 ms で r579 と同じ 15.8 秒級だった。したがって悪化要因は per-dispatch JS stats ではなく、import-free TB body fusion そのものが post-click の支配区間を動かしていない点にある。r580 patch も戻し、served/build artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r581-r586 では、r579/r580 の no-helper 限定を広げ、helper import を持つTBも「同一 helper import vector」または no-helper body なら同一 module にコピーする superset-import fused module を試した。r581/r582 は OK 14635/13505 ms だったが fused stats が空で、候補生成自体が発火していない。r583 で probe を追加すると builds/calls は 0、post-input中の成立直前候補は cold-entry/too-short 4094 回のみで、5.22M probe は post-input-disabled だった。minHits を 4 に下げた r584 でも builds/calls は 0 のまま、OK は 16961 ms へ悪化した。さらに r585/r586 では pre-dispatch だけでなく post-transition にも候補probeを入れたが、sample は pre-dispatch cold-entry 4094 のみで post-transition sample は 0、candidate も 0 だった。したがって helper-inclusive same-import fusion は、少なくともこの post-click path では runnable candidate を形成しない。patch は戻し、served/build artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r587-r590 では、post-input だけ `INSTANTIATE_NUM` を切り替える opt-in を試した。0 は desktop 7365 ms 後に 120113 instantiates / 13578.7 ms instantiate time の storm となり、30秒内に final diff が出なかった。100 は OK 14660 ms、10000 は OK 14669 ms で、復旧後の標準 r590 は OK 12390 ms / desktop 7364 ms。即時 Wasm 化は compile storm、強い抑制は 14秒級で、単純な post-input instantiate threshold 変更は G2/G5 path ではない。patch は戻し、served/build artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r591-r592 では、post-pointer-up HPET min period を 10ms / 250ms に振った。10ms は guestTimerProgress 186 まで増やす一方で entries 1759 / schedules 58 へ膨らみ OK 15793 ms、250ms は guestTimerProgress 15 へ減ったが OK 14638 ms。標準 r590 の 12390 ms より悪く、単純な timer cadence 増減も G2/G5 path ではない。URL-only のため source/artifact は標準のまま維持した。

r593-r598 では、post-input の実遷移先 TB を budget 内で事前 instantiate する successor prewarm を一時実装した。初回 r593 budget256 は noBudget stats を 6.2M 回出して OK 15820 ms に悪化したため、stats を 1024 回ごとにサンプルへ落とした。サンプリング後は r594 budget64 が OK 12381 ms と標準 r590 同等だが desktop 7891 ms、r595 budget256 が OK 14634 ms、r596 budget16 が OK 13532 ms。少量 prewarm は HID poll を 52-57 ms へ戻すが、final display diff は 12.4-14.6s から縮まない。patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。計測 schema は prewarm stats が存在しない標準 run で `prewarmNext=null` になるよう修正し、r598 標準 smoke は desktop 7391 ms、OK 13581 ms、`prewarmNext=null` だった。

r599-r607 では、general helper-import remap fusion の実装前診断として、post-input hot transition の chain 長と union helper import 数を probe した。r599 は OK 13522 ms で runtime win ではないが、samples 85168、max 8 TB、max union imports 15、helper TB samples 13981、missing-instance samples 22301 を示し、候補自体は存在する。一方、r600 helper stats は上位が `gvec_mul16` 2.03M、`punpcklbw_xmm` 1.98M、`pshuflw_xmm` 1.71M、`pshufhw_xmm` 1.70M、`punpckhbw_xmm` 1.65M、`gvec_usadd8` 1.64M に集中したため、既存 opt-in direct-lowering を現行 profile で再測した。XMM+gvec r601 は OK 14732 ms、gvec-only r602 は単発 11255 msだが inputToHid 1969 ms / `transitionBeforeInterrupt=true`、XMM-only r603 は 12368 ms、gvec+HPET50 r604 は 13522 ms、gvec+posthostyield16 r605 は 12370 ms、gvec repeat r606 は 12388 ms だった。gvec-only の単発は再現せず、direct-lowering だけでは G2/G5 に届かない。union probe source patch は戻し、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。r607 標準 smoke は desktop 7367 ms、OK 12367 ms、`traceUnionProbe=null`、`prewarmNext=null`。

runtime 実装前のローカル検証として `scripts/qemu-wasm64/wasm-fuse-prototype.mjs` を追加した。これは synthetic TB module 2 本を helper import 複製つきで fuse し、2 本目 body の `call` index を複製後 import index へ書き換える最小 prototype である。2026-05-22 には fused dispatcher を拡張し、各 TB 呼び出し後に合成 memory 上の `ctx.tb_ptr` を読み、期待 next TB と一致した場合だけ次 TB へ進み、不一致なら最初の TB 結果で return する分岐も検証した。`node scripts/qemu-wasm64/wasm-fuse-prototype.mjs` は `{"ok":true,"fusedBytes":128,"transitionFusedBytes":144,"result":17,"transitionResult":18,"stoppedResult":9}` を返し、`WebAssembly.validate` と実行結果の両方で call-index rewrite と conditional dispatcher の基本形を確認した。まだ QEMU runtime の実行 path には入っていない。

この prototype を受け、r608-r613 では一時的に C/EM_JS runtime path へ helper-import-remap fused module を実装した。C 側で hot chain を集め、JS 側で既存 TB module の helper import を複製し、`call` index を書き換え、dispatcher が `ctx.do_init=1` を各 TB 前に設定してから `ctx.tb_ptr` 一致時だけ次 TB へ進む形である。r609 max8/min64 は fused calls 552117、builds 18063、cache clears 70 で 30秒内に final diff が出なかった。r610 max4/min1024/cache4096 は builds 281 まで下がったが timeout、r611 max2/min4096 も calls 284867 / builds 72 で timeout、r612 budget512 も entries 2976 / schedules 103 へ exit cadence は増えたが timeout し、interrupt handling は約30秒級のままだった。fused module は build/call 可能で errors 0 だったが、内部 dispatch が timer/device progress を壊して G2/G5 を悪化させるため runtime patch は戻した。計測 schema は optional `traceFuse` capture を残し、r613 標準復旧 smoke は desktop 7363 ms、OK 12370 ms、`traceFuse=null`、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

続く r614-r616 では、post-input 中に trace runtime を全面解禁せず、入力後に TCG/x86 interrupt progress が出た後だけ trace runtime を許可する小さい opt-in gate を試した。control の r614 は post-input 中 trace runtime 無効のまま OK 12428 ms と標準級。after-interrupt gate の r615 は inputToHid 51 ms を保ったが OK 14640 ms、interrupt handled 14795 ms へ悪化した。したがって「割り込み delivery 後だけ trace runtime を入れる」方針でも G2/G5 は縮まらない。patch は戻し、r616 標準復旧 smoke は desktop 7362 ms、OK 12404 ms、`transitionAfterInterrupt=true`、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r617-r623 では、runtime patch に戻る前に current standard artifact 上の低コスト候補を再確認した。global `INSTANTIATE_NUM=10000` は OK 12388 ms、posthostyield16 併用でも 12406 ms で、compile 数を下げても wall time は変わらない。minHits1024/maxTbs4/maxUs200 の capped trace runtime は stats 有りで OK 16940 ms、stats 無しでも 12376 ms で、entries は減るが G2/G5 は縮まらない。最後に worker-only の delayed virtual clock boost を一時実装し、base 300k から 600ms 後に 500k または 350k へ上げたが、500k は OK 15853 ms、350k も 14686 ms へ悪化した。timerProgress、guestTimerProgress、instantiates が増えたため、post-input 後半だけ clock を上げる案も timer/compile work を増やすだけだった。worker patch は戻し、r623 標準復旧 smoke は desktop 7389 ms、OK 12429 ms、`traceFuse=null` / `traceUnionProbe=null` / `prewarmNext=null`、served artifact は標準 JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ復旧した。

r624-r631 では、生成済み served Wasm に対する post-link `/emsdk/upstream/bin/wasm-opt` も確認した。system の Binaryen 108 は Memory64 table を parse できなかったが、emsdk 側 Binaryen 123 は `-O2` で Wasm を 43814438 bytes から 20272317 bytes へ縮められた。r624 O2 は OK 11293 ms まで改善したが、G2 8s / G5 5s には届かず、`transitionBeforeInterrupt=true` の proxy-risk run でもある。r625 O4 は 13593 ms、O2 + HPET50/postyield16 r626 は 13604 ms、O2 + postyield16 r627 は 12418 ms、O2 + inst10000 r628 は 13596 ms へ戻った。r630 Oz は 19259155 bytes まで縮んだが OK 12391 ms で標準級だった。post-link optimizer は link-O2 系と同じく部分改善止まりで、timer/TB selection 問題は閉じない。標準 Wasm を戻した r631 は desktop 7381 ms、OK 12397 ms、`traceFuse=null` / `traceUnionProbe=null` / `prewarmNext=null` だった。

r632-r634 では、JS の `TRACE_RUNTIME_STATS` overhead を避けるため一時的な C-side light trace counters を入れ、minHits1024/maxTbs4/maxUs200 の bounded trace runtime で probe/dispatch 理由だけを整数カウントした。r632 は OK 14670 ms へ悪化したが、post-action delta は runtime probe 6102651 件のうち cold-entry 2385551、helper-boundary-entry 1998495、no-next-entry 960896、start 757709、dispatch 757707 件のうち cold-chain 651761 / max-tbs 105639 / exit 304 / max-us 3 だった。r633 は同じ一時 artifact で light counters off にしても OK 14694 ms のため、この artifact 形状は performance control に使えない。一方、理由分布は r619 の JS stats と同じ結論を低い JS overhead で裏付けた。C patch は戻し、r634 標準復旧は desktop 7363 ms、OK 12371 ms、`transitionAfterInterrupt=true`、7827 instantiates / 1016.5 ms、served artifact は JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ戻った。

r635-r638 では、post-input で successor を記録するのではなく、desktop restore / idle 中の hot successor を事前に記録し、OK click 直前に `_qemu_wasm64_prewarm_hot_successors(512)` を呼ぶ pre-click hot prewarm を一時実装した。minHits16 の r635 は OK 12451 ms、`QEMU_WASM64_TCG_NO_GOTO=0` を加えた r636 は OK 12373 ms だったが、どちらも samples/candidates/instantiates が 0 で、標準 desktop path は pre-click に使える hot candidates を作らなかった。minHits1 の r637 は samples/candidates 21、pre-instantiates 10 を出したが、OK は 14644 ms へ悪化し、entries/schedules/timerProgress と instantiates も増えた。C patch は戻し、r638 標準復旧は desktop 7363 ms、OK 12427 ms、`preActionPrewarm=null`、7906 instantiates / 1037 ms、served artifact は JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes へ戻った。

r639-r641 では、bounded trace runtime が helper-boundary TB で止まる箇所だけを TCI で1TB分ブリッジし、その先の hot chain へ戻れるかを試した。`QEMU_WASM64_TRACE_TCI_BRIDGE=1`、minHits1024/maxTbs4/maxUs200 の r639 は entries を 928 へ下げたが、OK は 14664 ms へ悪化し、timerProgress 604、instantiates 8424 / 1133 ms へ増えた。bridge patch は戻し、r640 標準復旧は desktop 8393 ms / OK 13530 ms の単発ノイズ、r641 repeat は desktop 7382 ms、OK 12414 ms、`traceFuse=null` / `traceUnionProbe=null` / `prewarmNext=null` で標準 12.4 秒級へ戻った。served artifact は JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes である。

r642-r643 では、post-link `wasm-opt -O2` の部分改善と bounded trace runtime no-stats を組み合わせた。単体 O2 は以前 r624 で 11293 ms まで縮んだが、O2+trace runtime の r642 は OK 14685 ms、instantiates 8435 / 1183 ms へ悪化した。保存していた標準 Wasm を戻した r643 は desktop 7368 ms、OK 12401 ms、7787 instantiates / 1037 ms で、served artifact は JS 442814 bytes / Wasm 43814438 bytes / worker 30835 bytes に復旧した。

r644-r652 では、QEMU artifact を変えずに post-click 中の worker 進行を時系列で見るため、測定 script に opt-in `MEASURE_WORKER_TIMELINE_MS` と worker 内部 `MEASURE_WORKER_SELF_TIMELINE_MS` を追加した。r645 の標準 self-timeline は OK 12372 ms で、250ms interval が平均 647ms / 最大 1846ms 間隔でしか発火せず、post-input CPU chunk が worker event loop を長く占有していることを示した。そこで `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL` を再確認し、hostyield8 は input-recent trace 付き r646/r651 で 11240/11331 ms、hostyield4 は r647 で 11238 ms まで一時改善した。しかし hostyield4 repeat r649/r650 は 13553/13511 ms、hostyield2 r648 は 14705 ms、input-recent を外した hostyield8 normal r652 は 14683 ms へ悪化した。cadence 診断は有用だが、host-yield retuning は通常 profile の再現性を満たさず G2/G5 には届かないため標準 profile へ昇格しない。

r653-r660 では、dynamic Wasm TB instantiation 側の JS bookkeeping overhead を切り分けた。一時的に `QEMU_WASM64_WASM_TB_STATS=0`、`QEMU_WASM64_WASM_TB_GC_REGISTRY=0`、`QEMU_WASM64_HELPER_IMPORT_CACHE=1` を追加したが、default r653 は OK 12405 ms、stats-off r655 は 12373 ms、GC-off r656 は 12369 ms、helper-cache r657 は 12389 ms、stats-off+helper-cache r658 は 12374 ms、all-off repeat r659 は 12368 ms だった。all-off r654 だけは 10104 ms を出したが再現しなかったため、bookkeeping toggle patch は戻した。r660 の一時 artifact idle も renderer 5.52% で G3 証跡には使えない。

r661-r663 では、通常 profile の `transitionValidation` を安定させるため、TCG interrupt と x86 interrupt stats に 512 件の default recent ring を追加した。`QEMU_WASM64_INPUT_RECENT_TRACE=1` の 4096 件 ring は維持したまま、通常 run でも `transitionAfterInterrupt` / `transitionAfterX86Interrupt` を判定できる。r662 は OK 12385 ms、r663 は 14647 ms で、validation は改善したが G2/G5 の wall-time 改善ではない。served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes。

r664/r665 では、URL override だけで input drain を 2 event/slice にして click up delivery が残差かを確認した。r664 は `QEMU_WASM64_INPUT_DRAIN_LIMIT=2` と `QEMU_WASM64_INPUT_MIN_BUTTON_HOLD_MS=120` で `hostToQemuButtonUpMs` を 361 ms まで短縮したが、OK は 12376 ms。r665 は minimum hold なしで OK 12392 ms。入力保持時間や drain limit は G2/G5 の残差ではなく、source/artifact は変更しない。

r666-r675 では、recent512 current artifact で G3 を再監査した。標準 no-sample idle r666/r667 は renderer 5.22% / 5.10% で、TCG delta は 0、schedules は 15、instantiates 0 だった。`QEMU_WASM64_TCG_ACTIVE_DELAY_MS=10000` は r668 で 4.80% / schedules 3 まで下がったが、repeat r670 は 5.17%。active30000 r671 は schedules 1 でも 5.09%。display refresh 10000 r672 は refresh calls を 2 まで減らしても 5.14%、active10000+display10000 r673 は 5.03%。一方、desktop 後 settle を 10 秒へ伸ばした r674/r675 は 4.68% / 4.84% で steady idle pass だった。OK smoke r669 は 12376 ms で、active delay は G2/G5 にも効かない。current artifact の G3 は steady idle pass だが、default immediate post-desktop 30s window は weak と扱う。

r676-r680 では、測定 script に `MEASURE_CHROME_ARGS` を追加し、Chrome/V8 の Wasm tiering/wrapper/lazy flags を opt-in で渡せるようにした。低 tiering budget (`--wasm-tiering-budget=1000 --wasm-wrapper-tiering-budget=10`) は OK 13507 ms へ悪化し、`--no-wasm-dynamic-tiering` は 12394 ms、`--no-wasm-generic-wrapper` は 12407 ms、`--turbo-optimize-inlined-js-wasm-wrappers` は 13600 ms、`--no-wasm-lazy-compilation` は 12395 ms だった。ブラウザ側の Wasm tiering/wrapper/lazy flag だけでも G2/G5 は閉じない。

r681 では、QEMU の `-icount shift=auto,sleep=off` を URL-only で確認した。desktop restore と input/x86 IRQ は進むが、30秒内に final display diff が出ず、entries 218111 / schedules 6819、guestTimerProgress 1 へ膨らんだ。icount で guest time を外から変えるだけでは、この checkpoint の post-click display progress は改善しない。r682 の既存 `QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH=1` も OK 12421 ms で標準同等だった。

r683-r687 では、helper-call を持つ TB を trace runtime に opt-in で許可する一時 patch を入れた。default-off r683 は OK 13531 ms。`QEMU_WASM64_TRACE_ALLOW_HELPER_BOUNDARY=1` の r684 は entries を 767 まで下げたが OK は 12388 ms で標準級、maxTbs32 の r685 は 15789 ms、minHits4/maxTbs32 の r686 は 13524 ms へ悪化した。helper-boundary を単に連続 dispatch へ含めるだけでは wall-time が縮まらず、長い chain は timer/instantiate work を増やす。patch は戻し、r687 の復旧 smoke は OK 12391 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に戻った。

r688 では current artifact の `QEMU_WASM64_POLL_YIELD_US=1` を URL-only で再確認した。OK は 14699 ms へ悪化し、entries 1183、schedules 40、instantiates 8875 / 1201 ms に増えた。poll sleep を極小化しても post-click progress は改善しない。

r689-r691 では、guest-visible timer progress と worker yield cadence を結び付けるため、non-realtime guest timer が進んだ直後だけ host yield へ回す一時 opt-in を入れた。default-off r689 は OK 12437 ms、opt-in r690 は OK 12488 msで、host yields は 33 から 57 へ増えたが final display diff は縮まらなかった。patch は戻し、r691 復旧 smoke は OK 14665 ms の遅い標準ばらつき run、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ戻した。

r692-r695 では、worker self-timeline が示した長い CPU chunk を直接切るため、post-input 中だけ TCG runtime continuation に host wall-time cap をかける一時 opt-in を入れた。default-off r692 は OK 12430 ms。64ms cap r693 は timer exits 63、OK 17032 ms、250ms cap r694 は timer exit 1 でも OK 15868 ms へ悪化した。patch は戻し、r695 復旧 smoke は OK 14688 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ戻した。worker chunk を wall-time で切るだけでは final display diff は縮まらず、timer/instantiate work が増える。

r696-r699 では、guest timer deadline が近いときだけ TCG runtime continuation から戻る一時 opt-in を入れた。default-off r696 は OK 12376 ms、due-only r697 は timer exits 28 でも OK 12372 ms で標準同等、10ms threshold r698 は timer exits 3349 / schedules 147 へ膨らみ OK 13522 ms へ悪化した。patch は戻し、r699 復旧 smoke は OK 12422 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ戻した。timer deadline で単純に runtime chunk を切っても final display diff は縮まらない。

r700-r704 では source/artifact を変えず、既存 profile/scheduler knob の見落としを再確認した。r700 は `QEMU_WASM64_TCG_MAX_INSTANCES=500000` を URL override したが、stable3 profile が既に同値を設定しているため実質 no-op で、OK 12369 ms / entries 928 / instantiates 8053 の標準同等だった。r701 は `QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER=0` を URL override したが、input HID 到達が 1893 ms まで遅れ、OK 13558 ms、entries 1120、instantiates 8125 へ悪化した。r702 の `QEMU_WASM64_TCG_ZERO_DELAY_TIMER=1` は OK 12406 ms で標準同等。r703 の `QEMU_WASM64_TCG_MAIN_LOOP_POLL_INTERVAL=1` は HID 到達が 1867 ms へ遅れ、OK 12379 ms で改善なし。r704 の `QEMU_WASM64_TCG_KICK_COALESCE_MS=0` は OK 12372 ms で、schedules 572 / kicks 539 / coalescedKicks 535 へ大幅増しただけだった。instance limit、no-guest-timer CPU skip、zero-delay timer、main-loop poll、kick coalesce の単純変更も G2/G5 には効かない。

r705 では既存 `QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH=1` を URL-only で再確認し、desktop 7375 ms、OK 12372 ms、instantiates 7954 / 1003.6 ms の標準同等だった。r706-r713 では 2-TB helper-import-remap fusion を一時実装した。既存 TB Wasm body を2本コピーし、helper import を複製して `call` index を書き換え、global section をコピーし、dispatcher が `ctx.do_init=1` を各 TB 前に設定して `ctx.tb_ptr` 一致時だけ2本目へ進む形である。r708 は validate error、r709 は `ctx.do_init` 未設定で停止、修正後の r710/r711/r712 は build/call/cache hit まで進んだが OK は 26136 / 22700 / 14710 ms へ悪化した。2-TB fused path は correctness の最小前提を満たせるが、粒度が小さすぎて build/call/cache churn が支配し、timer/device progress も縮まらない。patch は戻し、r713 復旧 smoke は desktop 7366 ms、OK 12385 ms、`traceFuse=null`、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r714 では separate build dir で `--enable-lto` を試した。Meson は `b_lto=true`、`optimization=2`、`debug=true`、`b_ndebug=false`、`qom_cast_debug=true` で、artifact は JS 443623 bytes / Wasm 49270075 bytes になった。served artifact を一時差し替えた `system-prep-ok-stable3-lto-o2-r714` は desktop 前に Wasm `RuntimeError: unreachable` で停止し、測定 JSON は残らなかった。LTO+O2 は correctness baseline を満たさないため不採用とし、served artifact は標準 JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ復旧した。

r715-r726 では、現行 artifact 上で runtime budget、display cadence、helper TB selection、hot helper direct-lowering を再確認した。`QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=65536` r715 は entries 256 / schedules 18 まで減ったが OK 13536 ms へ悪化し、2048 r716 は OK 12411 ms の標準同等だった。`QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB=1` r717 は OK 16998 ms、`QEMU_WASM64_DISPLAY_REFRESH_INTERVAL_MS=0` r718 は refreshCalls 103 へ増えたが OK 14671 ms、`QEMU_WASM64_FORCE_HELPER_WASM=0` r719 は final diff が出なかった。r720 helper stats では `gvec_mul16` 2030278、`punpcklbw_xmm` 1973936、`pshuflw_xmm` 1710854、`pshufhw_xmm` 1698581、`punpckhbw_xmm` 1646650、`gvec_usadd8` 1637305 calls が残ることを確認した。current `QEMU_WASM64_INLINE_XMM_SIMD=1` r721 は単発 OK 10126 ms まで出たが repeat r722 は 12423 ms、gvec 併用 r723 は 12373 ms、instantiate 10000 併用 r724 は 12383 ms に戻った。r725 では top4 XMM helper だけを direct-lowering する `QEMU_WASM64_INLINE_XMM_TOP4` を一時追加したが OK 12424 ms で、patch は戻した。r726 復旧 smoke は desktop 7377 ms、OK 12424 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r727-r728 では、post-link `wasm-opt -O2` と current XMM direct-lowering の組み合わせを artifact-only で切り分けた。r727 は標準 Wasm を 20272379 bytes へ縮めたうえで `QEMU_WASM64_INLINE_XMM_SIMD=1` を有効にしたが、desktop 7381 ms、OK 12464 ms、entries 960、instantiates 7714 / 1070.9 ms で標準同等だった。r728 復旧 smoke は desktop 7385 ms、OK 12387 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に戻った。post-link optimizer と XMM direct-lowering を重ねても G2/G5 は縮まらない。

r729-r731 では、既存 HPET IRQ shape knob を URL-only で確認した。`QEMU_WASM64_HPET_SUPPRESS_IRQ=1` r729 は desktop 7372 ms だが final diff が出ず、guestTimerProgress 2、entries 3584、instantiates 12645 / 1735.4 ms へ悪化した。`QEMU_WASM64_HPET_FORCE_PULSE_IRQ=1` r730 は desktop 7365 ms、OK 12388 ms で標準同等だった。`QEMU_WASM64_HPET_DROP_INITIAL_IRQS=16` r731 も final diff が出ず、guestTimerProgress 2、entries 3520、instantiates 12416 / 1754.9 ms で進行停止した。HPET IRQ を suppress/drop すると guest progress が止まり、pulse 化だけでは G2/G5 は動かない。

r732-r736 では、post-input host yield と timer-run cadence の組み合わせを確認した。`QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=8` と `QEMU_WASM64_INLINE_XMM_SIMD=1` を重ねた r732 は OK 14754 ms へ悪化した。r733-r735 では `QEMU_WASM64_TCG_POST_INPUT_TIMER_RUN_INTERVAL` を一時追加し、post-input 中の due timer run を間引いた。default-off r733 は OK 12374 ms、interval4 r734 は timerRuns を 1984 から 497 へ減らしても OK 12370 ms、interval16 r735 は timerRuns 113 / guestTimerProgress 14 で OK 12452 ms だった。timer callback run 回数を大きく減らしても wall time が縮まらないため patch は戻し、r736 復旧 smoke は desktop 7367 ms、OK 13524 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r737-r748 では helper-call の残差をさらに切り分けた。r737 helper stats は current XMM/GVEC direct-lowering 後の上位が `cc_compute_all` / `cc_compute_c` / `helper_ldq_mmu` / `write_crN` / `comiss` / `gvec_usadd16` へ移ることを示した。CC helper boundaryless r738-r740 は entries/schedules を減らしても OK 12.4s 級のままで、pure helper boundaryless r741 は OK 14655 ms へ悪化した。r743 の一時 opBins 診断では `punpckldq_xmm` 306995 calls と LOGIC 系 CC op の偏りを確認したが、r744/r745 の `punpckldq/h dq` direct-lowering は helper top から対象を消しても OK を縮めなかった。r746 の LOGIC CC direct-Wasm も OK 12440 ms に留まり、patch は戻した。r748 restored repeat は desktop 7370 ms、OK 12385 ms、served artifact は標準 JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。従って helper call 数や一部 helper body の直接化は、現行 TB/module 粒度では支配因子ではない。

r749-r756 では post-input runtime budget の未測定中間値と、r737 で残った `gvec_usadd16` を確認した。r749/r750 は `env_` prefix なしの malformed URL だったため override 証跡として扱わない。正しい `env_QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET` で取り直した r751 16384 は OK 15820 ms、r752 4096 は OK 14688 ms で、budget 軸はむしろ entries/instantiate/input delay を悪化させた。r753-r756 では `gvec_usadd16` を existing `INLINE_GVEC_OPS` direct SIMD lowering に一時追加したが、default-off r753 は OK 12396 ms、gvec r754 は 12386 ms、XMM+gvec r755 は 12392 ms に留まった。patch は戻し、r756 restored smoke は desktop 7363 ms、OK 12398 ms、served artifact は標準 JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r757-r759 では、既存だが未記録だった HPET late-delay/input-boost と Wasm module cache を current artifact で URL-only 再確認した。`QEMU_WASM64_HPET_LATE_DELAY_MS=1` r757 は OK 13607 ms、`QEMU_WASM64_HPET_INPUT_BOOST_MS=60000` + `QEMU_WASM64_HPET_INPUT_MIN_PERIOD_MS=50` r758 は OK 14657 ms で、timer/instantiate work を増やして悪化した。`QEMU_WASM64_WASM_MODULE_CACHE=1` r759 は OK 12372 ms の標準級だが cache misses 7561 / hits 0 相当で、current TB stream では module reuse が成立しない。

r760-r762 では、r737 helper stats で見えていた `write_crN`/CR8 周辺を絞り、CR8/TPR が no-op の場合に `cpu_set_apic_tpr()` だけを省く `QEMU_WASM64_CR8_SKIP_NOOP` を一時 source patch として試した。default-off r760 は OK 12399 ms、opt-in r761 は OK 12437 ms で、entries/timerRuns はむしろ増えた。patch は戻し、r762 restored smoke は desktop 7379 ms、OK 12398 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。CR8 no-op TPR skip も現行 TB/module 粒度の支配因子ではない。

r763-r766 では、direct-inlined XMM helper まで trace helper-boundary 扱いする過大判定を切り分けた。`WASM_TB_FLAG_HAS_CALL` は維持して helper TB の Wasm 強制は崩さず、`WASM_TB_FLAG_TRACE_HELPER_BOUNDARY` だけを実 helper call emit に限定する一時 source patch である。default-off r763 は OK 12507 ms、XMM opt-in r764 は OK 12425 ms、XMM+post-input trace runtime r765 は entries を 832 まで下げたが OK 13572 ms、instantiates 8332 / 1143.4 ms へ悪化した。patch は戻し、r766 restored smoke は desktop 7372 ms、OK 12423 ms、served artifact は標準サイズへ復旧した。boundary model の精度を上げても、現行 trace runtime は instantiate/timer work を増やして G2/G5 を閉じない。

r767 では、URL-only で `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=64` を確認した。hostYields は 31 から 18、schedules は 42 から 28 へ減ったが、OK は 13572 ms、timerRuns 2304、timerProgress 609、instantiates 8362 / 1150.9 ms へ悪化した。post-input host-yield を 32 より粗くしても、timer/instantiate work が増えて G2/G5 から遠ざかる。

r768-r771 では、post-input clock shaping の残りを確認した。r768 は既存 `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS=500` と 500k scale を URL-only で組み合わせたが、期限後は stable3 の 300k ではなく global 100k へ戻るため observed scale 0.117、OK 19209 ms へ悪化した。r769-r770 は一時 source patch で `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_BURST_PPM/MS` を追加し、入力直後だけ 500k/500ms、その後は通常 300k post-input scale に戻す2段階 clock を試した。default-off r769 は OK 15872 ms、opt-in r770 は OK 14668 ms、timerProgress 616、guestTimerProgress 36、instantiates 8587 / 1182.4 ms で、clock を短く上げても timer/instantiate work が増える。patch は戻し、r771 restored smoke は desktop 7369 ms、OK 13523 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ復旧した。

r772 では、r766/r771 の `x86Return.recent` に出ていた user-mode `sysret` 復帰先 `0x7ff88b7d0000-0x7ff88b7dffff` / `0x7ff88db80000-0x7ff88db8ffff` だけを `QEMU_WASM64_TCG_SHORT_PC_RANGES` に指定し、max-insns 64 / goto allowed で URL-only 確認した。shortPc は 4405 hits したが、desktop 7391 ms、OK 12433 ms、entries 980、instantiates 8016 / 1070.2 ms で標準同等に留まった。kernel hot PC だけでなく user-mode return PC の局所 TB sizing/goto 調整も G2/G5 の実効改善にならない。

r773-r779 では、過去の tail-dispatch 部分改善を別形で再検証した。一時 source patch は TB header に live function-table index を持たせ、`QEMU_WASM64_TCG_RETURN_CALL_BUDGET` opt-in 時だけ `goto_tb` successor へ `return_call_indirect` を生成した。default-off r773 は OK 13551 ms の標準クラスだったが、budget32 r774/r775/r776 は desktop 後に CPU/input 登録が進まず、final diff なし、TCG entries 1、instantiates 0 で停止した。`goto_ptr` への注入を外して `goto_tb` のみにしても同じで、`return_call_indirect` を通常 `call_indirect` + `return` に置き換えた r778 も同じ停止だった。r777 budget0 は OK 12415 ms で通常進行したため、env key ではなく table-tail-dispatch path 自体が unsafe と判定した。patch は戻し、r779 restored smoke は desktop 7388 ms、OK 13617 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes へ復旧した。

r780-r785 では、guest-visible timer cadence ではなく Windows 側の時刻読みだけを動かせるかを確認した。r780 は source 変更なしで `QEMU_WASM64_HOST_TICK_HZ=3000000000` を URL-only 指定し、`cpu_get_tsc()` の元になる host ticks を 3GHz 相当にしたが、OK は 14690 ms へ悪化した。続いて `hw/i386/x86-cpu.c` に post-input TSC read scale を一時追加し、`contrib/wasm64-browser2/vm-worker.js` / `hw/usb/dev-hid.c` から `QEMU_WASM64_POST_INPUT_TSC_SCALE_PPM` を有効化できるようにした。default-off r781 は OK 14691 ms、TSC 3x r782 は 15842 ms、JS 有効期限 check を 1ms cache した r783 も 14671 ms、virtual clock を 100k に戻して TSC 3x だけにした r784 は 19193 ms へ悪化した。TSC/QPC 読みだけを速めても final display diff は早まらず、むしろ timer/instantiate work が増えるため patch は戻した。r785 restored smoke は desktop 7385 ms、OK 13502 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r786-r789 では、TSC ではなく HPET/QPC counter read を timer scheduling から分離できるかを確認した。一時 source patch は `hw/timer/hpet.c` の `HPET_COUNTER` guest read path だけに `QEMU_WASM64_POST_INPUT_HPET_READ_SCALE_PPM` を追加し、timer arm/callback 側の `hpet_get_ticks()` は通常通りにした。default-off r786 は OK 12374 ms で通常進行したが、HPET read 3x r787 は final diff なし、maxDiff 0.006、entries 7168、timerRuns 14336、guestTimerProgress 5 で進行が崩れた。1.5x r788 も final diff なし、entries 4736、instantiates 13884 / 1834.3 ms へ悪化した。HPET counter read だけを速めると Windows 側の clocksource/timer 整合が崩れるため patch は戻した。r789 restored smoke は desktop 7379 ms、OK 12406 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

r790-r792 は source/served artifact 変更なしの clocksource/timer 追加確認である。r790 は `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=500000` と `QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=500` を組み合わせ、high virtual clock の timer work を HPET clamp で抑えられるかを見たが、OK 20382 ms、timerProgress 919、instantiates 11360 / 1565.1 ms へ悪化した。r791 は `machine=pc-i440fx-8.2,hpet=off` を試したが、checkpoint/migration 互換を満たさず runtime failed で JSON なし。r792 は `cpu=qemu64,+sse2,+nx,+lahf-lm,+cx16,+invtsc` で invariant TSC を露出したが OK 12369 ms の標準同等だった。clocksource を URL-only で逃がす、または high-clock を粗い HPET clamp と組み合わせる方向も G2/G5 を閉じない。

この時点の gate 判定は、G0/G1/G4/G6 pass、G2/G5 fail、G3 partial、G7 blocked/not run。G2/G5 の次の実装は flag tuning ではなく、helper boundary をまたぐ trace/superblock cache、または TB module/instance 粒度そのものの再設計が必要である。ただし r534/r535 と r547-r792 は「既存 single-TB instance をただ連結する」「compile/instantiate を避けて TCI に寄せる」「既知 hot PC だけを追う」「Memory64/4GiB lowering で artifact を小さくする」「既存 TB 関数を外側の runner module から呼ぶ」「import-free TB body だけを内部 fused module にまとめる」「同一 helper import 形状のTBだけを内部 fused module にまとめる」「helper import を複製して call index を書き換える fused runtime にまとめる」「2-TB helper-import-remap fusion にする」「割り込み後だけ trace runtime を許可する」「time cap 付き trace runtime にする」「post-input の instantiate threshold だけを増減する」「post-input runtime TB budget だけを増減する」「post-input HPET cadence だけを増減する」「post-input 後半だけ virtual clock を上げる」「post-input 入力直後だけ virtual clock を上げる」「post-link Wasm optimizer へ寄せる」「whole-build LTO+O2 へ寄せる」「post-link optimizer と trace runtime を重ねる」「post-input successor を事前 instantiate する」「pre-click に hot successor を事前 instantiate する」「trace runtime 中に helper-boundary を TCI bridge する」「支配的 gvec/XMM helper を既存 direct-lowering へ逃がす」「current XMM/gvec direct-lowering を再有効化する」「top4 XMM helper だけを direct-lowering する」「CC/pure helper boundaryless にする」「`punpckldq/h dq` だけを direct-lowering する」「LOGIC CC だけを direct-Wasm 化する」「`gvec_usadd16` だけを direct-lowering する」「HPET late-delay/input-boost だけを変える」「Wasm module cache だけを入れる」「CR8 no-op TPR skip だけを入れる」「direct-inline helper boundary exact split だけを入れる」「post-input host-yield interval 64 だけを入れる」「trace runtime の理由集計だけを軽くする」「post-input host-yield cadence だけを変える」「Wasm TB JS bookkeeping を切る」「interrupt recent ring だけを増やす」「input drain / button hold だけを変える」「idle active delay だけを延ばす」「display refresh cadence だけを延ばす」「display refresh を即時化する」「Chrome/V8 Wasm tiering/wrapper/lazy flag だけを変える」「icount だけを変える」「後方 branch exit だけを入れる」「helper-boundary を既存 trace runtime へ許可する」「poll yield だけを短くする」「guest timer progress 後だけ worker yield へ回す」「post-input runtime chunk を host wall-time で切る」「post-input runtime chunk を timer deadline で切る」「instance limit だけを変える」「no-guest-timer CPU skip だけを無効化する」「zero-delay timer / main-loop poll / kick coalesce だけを変える」「helper-call TB の Wasm 強制を外す」「targeted user-mode return PC を short-PC 化する」「TB header の table index から `goto_tb` successor を直接 dispatch する」「TSC/QPC 読みだけを速める」「HPET counter read だけを速める」「HPET を machine から外す」「invariant TSC flag を追加する」「500k clock と粗い HPET clamp を組み合わせる」方向では前進しないことを示している。missing/cold TB と helper boundary をまとめて扱える trace/superblock 生成、または guest timer cadence と TB selection を同時に変える設計でないと G2/G5 は閉じない。G3 についても、poll wait 固定値、単純な wakeable sleep、単純な active/display cadence 延長では immediate window を安定 pass に戻せない。

## 2026-05-21 追加実装メモ r136-r218

P1 trace 側は、`QEMU_WASM64_EXEC_TRACE=all` で TB entry PC histogram を取り、hot PC を targeted short-PC 実験に使った。

- `system-prep-ok-stable3-exec-trace-all-r138.json`: trace overhead で OK transition は timeout したが、`0x7ff88db7c8c0` 系、`0xfffff8002e0493c0` 系、`0xfffff8002e20db40` 系が hot entry として出た。
- `system-prep-ok-stable3-shortpc-hotkernel-r140.json`: `0xfffff8002e049000-0xfffff8002e04cfff`, max insns 64, targeted `NO_GOTO=0` で OK transition 20172 ms。短 PC 系のベストだが G2 の 8 秒には遠い。
- `system-prep-ok-stable3-shortpc-hotkernel256-r144.json`: max insns 256 は 22250 ms へ悪化。
- `system-prep-ok-stable3-shortpc-hotkernel-bc-r145.json`: `2e04b000-2e04cfff` へ狭めても 20981 ms で r140 より悪い。
- trace runtime は production path と JS diagnostics を分離した。`QEMU_WASM64_TRACE_RUNTIME=1` 単独では sample/probe stats を出さず、`QEMU_WASM64_TRACE_STATS=1` または `QEMU_WASM64_TRACE_RUNTIME_STATS=1` の時だけ重い JS stats を出す。
- `system-prep-ok-stable3-shortpc-hotkernel-trace-nostats-r148.json`: stats off trace runtime でも 20799 ms。
- `system-prep-ok-stable3-shortpc-hotkernel-trace64-nostats-r149.json`: minHits 64 でも 20867 ms。
- `system-prep-ok-stable3-default-aftertracefix-r151.json` / `r152`: default path は 19743-20214 ms。20 秒級には戻るが G2/G5 は未達。
- `system-prep-ok-stable3-postgoto-budget512-r157.json`: post-input direct goto の runtime budget を 512 に下げても timeout。instantiateCalls 71342、renderer 109.95% で、direct goto は host event starvation だけでなく cold/unique TB instantiate storm を起こす。

P2 idle 側は、scheduler wake の重複と wasm module cache を切り分けた。

- `system-prep-idle-stable3-default-sample5000-r153.json`: renderer 9.16%、TCG entries 31/30s、timer progress 27/30s。
- `system-prep-idle-stable3-coalesce1000-sample5000-r154.json`: duplicate schedule は 569->37 に減ったが renderer 8.93%、timer progress 28/30s。schedule 重複は主因ではない。
- `system-prep-idle-stable3-modulecache-sample5000-r155.json`: module cache は 1168 miss / 0 hit で、idle TB はほぼ unique。renderer 9.39%。
- `system-prep-idle-stable3-skipnoguesttimer-active2000-r160.json` / `r163`: due timer を先に走らせ、guest-visible timer progress と CPU wake/work が無い時だけ CPU 実行を省くと renderer 4.95% / 4.24%、TCG entry 1、HPET callback 1 まで下がった。
- `system-prep-idle-stable3-default-after-skipflag-r164.json`: skip default-off path は renderer 10.42%、TCG entries 31、timer progress 26 で従来挙動を維持。
- `system-prep-idle-stable3-promoted-skip-r165.json` / `r168`: stable3 昇格直後は renderer 5.15% / 5.31% で境界。TCG entry は 1 のため、残差は QEMU CPU ではなく periodic stats / page structured clone 側に寄っていた。
- `system-prep-idle-stable3-statstimer-initial1s-r171.json`: periodic stats を compact payload にし、初期 1 秒 stats を QMP continue 用に維持したまま `cont` 後を 60 秒へ落とすと desktop 7372 ms、renderer 4.27%、TCG entry 1、HPET callback 1。G3 pass。
- `system-prep-ok-stable3-statstimer-initial1s-r172.json`: 同じ promoted stable3 profile の OK smoke は desktop 7366 ms、OK transition 20330 ms。idle は解決したが G2/G5 は 20 秒級のまま。
- `system-prep-ok-stable3-inputtrace-r173.json`: input recent trace では x86 interrupt delivery が 532 ms。G5 の残差は input/HID/xHCI/CPU interrupt delivery ではない。
- `system-prep-ok-stable3-sametb16-r174.json`: post-input same-TB loop budget 16 は 22622 ms へ悪化し、sameTbLoop stats も発火しない。
- `system-prep-ok-stable3-hpet1-r175.json`: HPET min 1 ms は HPET callbacks 189、OK transition 29448 ms へ悪化。timer flood は解ではない。
- `system-prep-ok-stable3-postdense128-r176.json`: post-input 128 slices / host yield 128 は 34073 ms へ悪化。256 slices の既知 regression と同じ方向。
- `system-prep-ok-stable3-helperwasm-off-r177.json`: helper Wasm off は TCG entry 1 で timeout。helper-call TB の Wasm 化は現 profile では必須。
- `system-prep-ok-stable3-exectrace-light-r178.json`: light exec trace は diagnostic-only。top PC は `0xfffff80030dd19c0` だが overhead で 35031 ms。
- `system-prep-ok-stable3-shortpc-30dd-r179.json`: new hot `30dd` range の targeted short-PC goto は 20334 ms で material change なし。
- `system-prep-ok-stable3-postvclock-hpet1000-r180.json`: post-input virtual clock 100% を HPET min 1000 us と組み合わせても timeout。instantiateCalls は 79231、instantiate total は 10.5s で、virtual clock boost は HPET flood を抑えても instantiate storm を避けられない。
- `system-prep-ok-stable3-execnext-traceruntime-r181.json`: C-side exec-next transition probe は stats off でも 23774 ms、chainCount 0。OK 改善にはならない。
- `system-prep-ok-stable3-execnext-traceruntime-stats-r182.json`: runtime stats では no-next/helper-boundary probe だけで、last-TB transition model は chain を作れないことを確認した。
- `system-prep-ok-stable3-execseq-traceruntime-stats-r183.json`: sequential exec-loop transition probe は 256 chain を作ったが、dispatch は 1,217,731 回すべて max 1 TB / exit で、OK transition は 24866 ms に悪化。診断として不採用にし、既定実行ループへの無条件記録呼び出しは削除した。
- `system-prep-ok-stable3-inst100-r184.json`: instantiate threshold 100 は 14934 instantiates / 1.82s compile+instantiate で OK transition 21497 ms。Wasm 化を早めても改善しない。
- `system-prep-ok-stable3-postbudget65536-r185.json`: post-input runtime TB budget 65536 は budget exits を 96 まで減らしたが OK transition 21607 ms。budget yield 頻度は主因ではない。
- `system-prep-ok-stable3-postgoto-inst100k-r186.json`: post-input direct-goto に instantiate threshold 100k を組み合わせても 78028 instantiates / 9.34s、OK transition 36239 ms。storm は helper-call TB の force-Wasm 側に寄っている。
- `system-prep-ok-stable3-hostcheck1024-r187.json`: host-event check interval 1024 は OK transition 21439 ms。JS host-event poll 頻度は主因ではない。
- `system-prep-ok-stable3-helperoff-tciyield-r188.json`: helper Wasm off + TCI yield 4096 は TCG entry 1 のまま timeout。helper-call TB を TCI fallback へ落とすだけでは進行しない。
- `system-prep-ok-stable3-helperoff-tcitrace-r189.json`: TCI trace all では停止時の最後が `cc_compute_all` helper call 手前だった。TCI helper-call path はこの workload の fallback にできない。
- `system-prep-ok-stable3-outerchain-r190.json` / `r191`: 実際に QEMU が確認した `tb_exit` slot ごとの hot transition だけを使う conservative outer-chain prediction は 20324/20323 ms で横ばい。診断実装は昇格せず、既定 header/dispatch から削除した。
- `system-prep-ok-stable3-vclock1s-boost3s-r192.json` / `r193`: 100% virtual clock boost を 3s/10s に制限し HPET min 1000 us と組み合わせても OK は timeout。長時間 boost は instantiate storm、短時間 boost は進行不足になる。
- `system-prep-ok-stable3-modulecache-ok-r194.json`: OK 遷移中の Wasm module cache は 8462 miss / 0 hit で、module byte reuse は無い。
- `system-prep-ok-stable3-vclock1s-boost10s-hpet50-r195.json`: 10s 100% virtual clock boost に標準 HPET 50 ms を戻しても timeout。HPET callbacks 138 / guestTimerProgress 135 でも low diff のみで OK は閉じない。
- `system-prep-ok-stable3-vclock-ms5s-r196.json`: worker 側で `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS` を TCG boost duration から分離した。TCG boost 120s / virtual clock 100% 5s / HPET min 1000 us は observed scale 0.20 まで上がったが OK は timeout。clock duration split は opt-in 機能として残すが、safe clock policy ではない。
- `system-prep-ok-stable3-instbudget0-r197.json`: stable3 は既に `QEMU_WASM64_TCG_INSTANTIATE_BUDGET=0` のため実質 no-op。OK transition は 23828 ms。
- `system-prep-ok-stable3-boost3s-r198.json` / `r199`: post-input boost 3s は renderer 12% 前後まで下げるが OK は timeout。heartbeat 1 でも進行しない。G3 の no-guest-timer CPU skip は idle には有効だが、OK 遷移には transaction-aware stop condition が必要。
- `system-prep-ok-stable3-postyield0-r200.json` / `r201`: r200 は fallback 解釈で host yield が止まらず、r201 は hostYields 0 でも 21441 ms。Asyncify host yield 回数は 20s 残差の主因ではない。
- `system-prep-ok-stable3-inst0-r202.json`: `QEMU_WASM64_INSTANTIATE_NUM=0` は 137k instantiate / 15.5s compile+instantiate で timeout。cold TB の即時 Wasm 化は compile storm になる。
- `system-prep-ok-stable3-purehelper-r203.json`: `TCG_CALL_NO_READ_GLOBALS` helper の unwind boundary 回避は 22602 ms へ悪化した。trace boundary semantics も変えるため該当 C 側パッチは戻した。
- `system-prep-ok-stable3-helperstats-r204.json`: helper import を名前付きで count した診断 run。OK transition は 23800 ms へ伸びたが、16.6M helper calls の上位は `gvec_mul16` 2.81M、`punpcklbw_xmm` 2.56M、`pshuflw_xmm` 2.26M、`pshufhw_xmm` 2.25M、`gvec_usadd8` 2.12M。残差は `cc_compute_all` 単体ではなく SSE/vector helper traffic が支配的。
- `system-prep-ok-stable3-simd-r205.json`: `/builddeps/target` と `emcc/em++ -msimd128` wrapper で whole-program SIMD build を作り、`serve-coop.py` の別ポートで測定した。desktop 7374 ms、OK transition 20354 ms、instantiate 8420 / 1.15s で r172 と同等。C helper の自動 SIMD 化だけでは G2/G5 は動かない。
- `system-prep-ok-stable3-inlinehot-r206.json`: hot XMM helper (`PADDUSB`/`PMULLW`/`PUNPCK*`/`PACKUSWB`/`PSHUF*`) を scalar TCG inline へ展開したが、desktop 7627 ms、OK transition 21434 ms へ悪化。helper traffic の対象は正しいが、scalar expansion はコードサイズと命令数を増やすため不採用。
- `system-prep-ok-stable3-inlinehot-helperstats-r207.json`: 同じ scalar inline に helper stats を重ねると helper calls は 16.6M から 0.52M まで減ったが、OK transition は 21441 ms。上位は `cc_compute_all`、`cc_compute_c`、`helper_ldq_mmu` へ移った。helper import 回数だけではなく、compact な lowering か superblock 粒度が必要。
- `system-prep-ok-stable3-simd-intrinsics-r208.json`: helper 境界を保ち、SIMD wrapper build 上で `gvec_mul16`/`gvec_usadd8` と XMM unpack/pack helper へ Wasm SIMD intrinsics を入れた。desktop 7372 ms、OK transition 21514 ms。helper 本体の SIMD 化だけでは r205/r172 を超えないため不採用。
- `system-prep-ok-stable3-simd-gvecintrin-r209.json`: `gvec_mul16`/`gvec_usadd8` intrinsic だけに絞って再測定したが、desktop 7624 ms、OK transition 22695 ms、instantiate 9000 / 1.25s へ悪化。gvec helper SIMD fast path も戻した。
- `system-prep-ok-stable3-inst5000-r210.json`: `QEMU_WASM64_INSTANTIATE_NUM=5000` は desktop 7368 ms、OK transition 22597 ms。instantiate は 8177 / 1.09s へ少し減ったが OK は悪化。
- `system-prep-ok-stable3-inst10000-r211.json`: `QEMU_WASM64_INSTANTIATE_NUM=10000` は desktop 7367 ms、OK transition 21441 ms、instantiate 7954 / 1.08s。compile/instantiate 削減だけでは residual を消せない。
- `system-prep-ok-stable3-simd-tcgvec-r212.json`: TCG backend に v128 regs V0-V15 と最小 Wasm SIMD lowering (`ld/st/mov/dup`, arithmetic/logical, `cmp_vec`, 8/16bit saturating add/sub) を入れた実験。TCI encoding は register field が 4-bit のため vector TB は Wasm-only 実行にする必要があった。build は通ったが desktop 8385 ms、OK transition 21527 ms、instantiate 11870 / 1.67s へ悪化したため、該当 backend patch は戻した。
- `system-prep-ok-stable3-helpertrace-r213.json`: trace runtime/post-input 有効時に helper-boundary TB も dispatch へ含める opt-in を試したが、desktop 8389 ms、OK transition 21466 ms で改善なし。該当 opt-in は不採用。
- `system-prep-ok-stable3-helpertrace-stats-r214.json`: 同じ opt-in に runtime stats を重ねると desktop 7373 ms、OK transition 22616 ms。`runtimeProbeTotal` 6.27M はすべて `no-next-entry`、dispatches 0 で、helper-boundary allow は有効な chain 形成まで進まなかった。該当 patch は戻した。
- `system-prep-ok-stable3-postnogoto-trace-r215.json`: stable3 の post-input no-goto を解除し、trace runtime stats を有効にすると desktop 7368 ms、OK transition は timeout。trace samples 893759、dispatches 482482、dispatchedTbs 1309524 まで進むため、r214 の `no-next-entry` は stable3 no-goto による transition metadata 欠落が主因と確認できた。一方で instantiateCalls は 73889 / instantiate total 9.06s へ膨らみ、この path は不採用。
- `system-prep-ok-stable3-postnogoto-r216.json`: trace stats を切っても desktop 7380 ms、OK transition timeout、instantiateCalls 74448 / instantiate total 9.11s。regression は trace overhead ではなく post-input no-goto 解除そのもの。
- `system-prep-ok-stable3-sharedv128-r217.json`: 16 TCG reg のまま v128 shadow locals を共有する backend 実験。TCI 4-bit reg field の Wasm-only TB 増加を避ける狙いだったが、desktop 7373 ms 後の OK transition は timeout、post-action TCG delta は 0、worker は 1 回の TCG entry に留まった。cooperative return/progress を壊すため該当 patch は戻した。
- `system-prep-ok-stable3-after-sharedv128-revert-r218.json`: r217 revert 後の標準 build/served dir smoke。desktop 7375 ms、OK transition 21442 ms、instantiateCalls 8416 / instantiate total 1.11s。標準 profile は復旧したが G2/G5 は fail のまま。

追加結論: idle 残差は、I/O、HPET callback、duplicate schedule、module compile cache のどれでもなく、guest idle 中にも schedule ごとに CPU/TB へ入ることと、periodic stats の structured clone overhead だった。G3 は stable3 で pass になった。一方、OK transition は trace/short-PC/post-input direct-goto/virtual clock boost/C-side transition probe/threshold-budget tuning/outer-chain prediction/module cache/post-input boost 短縮/host yield 抑制/pure helper boundary 回避/whole-program SIMD build/scalar helper inline/helper-body SIMD intrinsics/high instantiate threshold/TCG v128 backend subset/helper-boundary trace opt-in/no-goto 解除/shared-reg v128 backend のどれも 20 秒級を抜けられない。r204-r218 で hot path が SSE/vector helper traffic に寄ること、helper call 数を scalar 展開で減らしても悪化すること、helper 関数本体だけを SIMD 化しても改善しないこと、compile/instantiate 数を少し下げても改善しないこと、stable3 no-goto は trace metadata 欠落の主因だが解除すると instantiate storm になること、単体 TB 粒度の vector backend は TCI 4-bit register encoding を避けても cooperative return/progress を壊すことを確認した。G2/G5 には helper-call TB の Wasm module/instance reuse 粒度を変える、vector op 直接化を単体 TB ではなく superblock/cache 粒度へ組み込む、または next transition を確実に記録できる trace/superblock 生成へ設計を戻す、より大きな構造変更がまだ必要である。

## 2026-05-21 追加実装メモ r219-r228

`QEMU_WASM64_INLINE_GVEC_SIMD=1` を追加し、hot vector helper を TB 内の direct Wasm lowering に置き換える opt-in を試した。

- `system-prep-ok-stable3-inlinegvec-r219.json`: `gvec_mul16`/`gvec_usadd8` の direct Wasm SIMD lowering は desktop 7383 ms、OK transition 21551 ms。gvec-only では改善しない。
- `system-prep-ok-stable3-inlinegvec-helperstats-r220.json`: helper stats 付きでは OK 23809 ms、helper calls は r204 の 16.6M から 12.3M へ下がった。削減はあるが、残差は残る。
- `system-prep-ok-stable3-inlinehot-simd-r221.json`: XMM unpack/pack まで compact direct Wasm SIMD lowering へ広げると OK transition 20318 ms。今回の opt-in ベストだが、G2 8 秒 / G5 5 秒には遠い。
- `system-prep-ok-stable3-inlinehot-simd-pshuf-r223.json`: `pshuflw/hw` を compact scalar Wasm lowering にしても OK 20320 ms で r221 から動かない。
- `system-prep-ok-stable3-inlinehot-simd-pshuf-helperstats-r224.json`: helper stats 付きは 22606 ms。diagnostic overhead が大きく、標準性能判断には使わない。
- `system-prep-ok-stable3-inlinehot-simd-callflag-r225.json`: direct-inline した TB を helper-boundary から外す callflag 分離は timeout。87958 instantiates / 10.25s instantiate で、`HAS_CALL`/helper-boundary semantics は compile storm 抑制にも効いている。該当 patch は戻した。
- `system-prep-ok-stable3-after-inlinehot-revertcallflag-r226.json`: r225 revert 後の default-off smoke は 23856 ms の slow outlier だったが、instantiate は 8691 / 1.27s に戻った。
- `system-prep-ok-stable3-inlinehot-postnogoto-r227.json`: direct SIMD と post-input no-goto 解除を組み合わせても timeout。69729 instantiates / 9.14s instantiate で、no-goto storm は残る。
- `system-prep-ok-stable3-default-repeat-r228.json`: default-off repeat は desktop 7363 ms、OK transition 21440 ms、instantiate 8478 / 1.13s。served standard profile は r218 相当へ戻った。

r219-r228 の結論は、hot vector helper の compact direct lowering は正しい方向だが、単体 TB 粒度では 1 秒級の小改善に留まり、標準 profile の合格条件を満たせない、というもの。`QEMU_WASM64_INLINE_GVEC_SIMD=1` は opt-in 実験 flag として残すが、標準 path では無効のままにする。G2/G5 を閉じるには、helper/vector op を単体 TB 内で少し置換するのではなく、helper 境界をまたぐ superblock/cache 粒度での module reuse または trace 生成が必要である。

## 2026-05-21 追加実装メモ r229-r242

r219-r228 の direct SIMD 実験を掘り下げ、flag/env と gvec desc の誤判定を切り分けた。

- `system-prep-ok-stable3-inlinehot-jsenv-r229.json`: inline flag が JS env を読むように修正した後の legacy opt-in。desktop 7370 ms、OK transition 20321 ms。小改善はあるが 20 秒級。
- `system-prep-ok-stable3-inlinehot-jsenv-helperstats-r230.json`: helper stats では total 4.94M calls。XMM helper は減るが `gvec_mul16` / `gvec_usadd8` がまだ支配的。
- `system-prep-ok-stable3-inlinehot-descstats-r231.json`: gvec desc histogram を追加。hot `gvec_mul16` / `gvec_usadd8` はすべて desc `0x201` で、従来の `0x101` check は誤りだった。
- `system-prep-ok-stable3-inlinehot-desc201-r232.json` / `system-prep-ok-stable3-inlinehot-desc201-repeat-r234.json`: desc `0x201` を direct Wasm SIMD lowering へ落とすと no-stats OK は 21437 / 21485 ms。helper call 削減は性能改善にならなかった。
- `system-prep-ok-stable3-inlinehot-desc201-helperstats-r233.json`: true gvec direct SIMD + helper stats では total helper calls は 0.51M まで下がり、`gvec_mul16` / `gvec_usadd8` は消えた。それでも OK は 20321 ms で、helper import 数は支配因子ではない。
- `system-prep-ok-stable3-inlinexmm-r235.json` / `r236` / `r237`: XMM と gvec の flag 分離を試したが、XMM flag path は安定して有効化できず、helper stats でも XMM helper が残った。診断として不採用。
- `system-prep-ok-stable3-inlinelegacy-moduleenv-helperstats-r240.json`: `env_...` を Emscripten `Module.ENV` へも入れる案は、`ENV` が exported runtime method ではなく abort したため即時に戻した。
- `system-prep-ok-stable3-default-after-inlineflag-r241.json`: false を cache しない env probe は default-off でも 23875 ms へ寄ったため戻した。
- `system-prep-ok-stable3-default-after-cache-restore-r242.json`: false cache restore 後の standard smoke は desktop 7399 ms、OK transition 21499 ms、instantiate 8387 / 1.14s。標準 profile は 21 秒級に戻った。

追加結論: helper call 数を 16.6M から 0.51M まで落としても G2/G5 は閉じない。直接 SIMD lowering は単体 TB の Wasm code size / instruction mix / compile granularity の問題にぶつかっており、残る本線は helper 境界をまたぐ superblock/cache 粒度、または translator 側で module 数と code size を制御する構造変更である。

## 2026-05-21 追加実装メモ r243-r249

post-input の no-goto を `goto_tb` と `goto_ptr` に分離した。目的は、r215/r216 で確認した transition metadata 欠落を一部だけ解消しつつ、broad no-goto 解除の instantiate storm を避けること。

- `system-prep-ok-stable3-inlinehot-helperwasmoff-r243.json`: helper Wasm off と direct SIMD opt-in の組み合わせは desktop 7379 ms 後に timeout。maxDiff 0.0034、TCG delta entries/exits 0 で、helper-call TB の Wasm path は引き続き必須。
- `system-prep-ok-stable3-post-gototb-only-r244.json`: post-input で `goto_tb` だけ許可し、`goto_ptr` は無効のままにすると desktop 7383 ms、OK transition 18104 ms、instantiate 8486 / 1.12s。storm なしで 18 秒級まで改善した。
- `system-prep-ok-stable3-post-gotoptr-only-r245.json`: 逆に `goto_ptr` だけ許可すると OK は timeout。instantiate 35802 / 4.61s で、`goto_ptr` が storm の主因と確認した。
- `system-prep-ok-stable3-post-gototb-only-repeat-r246.json`: `goto_tb` only repeat は OK transition 20374 ms、instantiate 9065 / 1.27s。r244 ほど速くないが storm は再現しない。
- `system-prep-ok-stable3-post-gototb-trace-runtime-r247.json`: `goto_tb` only に trace runtime を足すと OK transition 23719 ms、instantiate 10017 / 1.38s へ悪化。trace runtime 併用は不採用。
- `system-prep-ok-stable3-gototb-profile-r248.json`: stable3 profile へ `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB=0` / `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_PTR=1` を昇格。明示 env なしで desktop 7364 ms、OK transition 18048 ms、instantiate 8380 / 1.12s を再現した。
- `system-prep-idle-stable3-gototb-profile-r249.json`: profile 昇格後の idle smoke は desktop 7366 ms、renderer 4.05%、TCG delta 0 / total 1、HPET 1、`noGuestTimerCpuSkips=15`。G3 は維持できている。

追加結論: broad no-goto 解除は引き続き不採用だが、`goto_tb` と `goto_ptr` の分離により、storm を起こす `goto_ptr` を止めたまま `goto_tb` の固定遷移だけを使える。これは standard stable3 の実測を r242 の 21.5 秒から r248 の 18.0 秒へ改善するが、G2 の 8 秒 / G5 の 5 秒にはまだ届かない。残る主因は、fixed successor だけでは helper 境界や indirect transition をまたぐ実行密度を十分に上げられず、`goto_ptr` を解禁すると cold/unique TB の Wasm instantiate が急増する点にある。

## 2026-05-21 追加実装メモ r250-r273

r248 の `goto_tb` only profile を土台に、direct lowering、TB sizing、runtime budget、timer/clock、display refresh、short-PC 併用を切り分けた。

- `system-prep-ok-stable3-gototb-inlinexmm-r250.json` / `system-prep-ok-stable3-gototb-inlinegvecops-r251.json`: direct XMM / true gvec lowering を `goto_tb` profile に重ねると OK は 24.9-25.0 秒へ悪化。単体 TB の direct lowering はここでも足し算にならない。
- `system-prep-ok-stable3-gototb-postmax128-r252.json`: post-input max insns 128 は OK 24889 ms。TB を大きくすると module/code size と timer pacing が悪化する。
- `system-prep-ok-stable3-gototb-budget32768-r253.json` / `system-prep-ok-stable3-gototb-budget4096-r254.json`: runtime TB budget を上げても下げても 24.9-28.2 秒へ悪化。budget exit 頻度だけではない。
- `system-prep-ok-stable3-gototb-hpet25-r255.json`: HPET after-pointer clamp 25ms は timer/interrupt flood で 27118 ms。
- `system-prep-ok-stable3-gototb-hpet100-r256.json` / `r257`: HPET100 単独は 16919 ms と 24933 ms で再現せず、単独昇格しない。
- `system-prep-ok-stable3-gototb-hpet200-r258.json`: HPET200 は 21483 ms。timer が疎すぎる。
- `system-prep-ok-stable3-gototb-vclock200k-r259.json`: post-input virtual clock 20% 単独は 19292 ms、interrupt 102 で悪化。
- `system-prep-ok-stable3-gototb-vclock50k-r260.json`: post-input virtual clock 5% は 30674 ms。guest time が進まず逆効果。
- `system-prep-ok-stable3-gototb-slices32-r261.json` / `r262`: post-input slices 32 単独は 17002 ms と 27186 ms で再現せず、単独昇格しない。
- `system-prep-ok-stable3-gototb-profile-repeat2-r263.json`: no-env promoted `goto_tb` profile repeat は 18229 ms。r248 の 18 秒級は再現。
- `system-prep-ok-stable3-gototb-slices32-hpet100-r264.json`: slices32 + HPET100 は 24872 ms で悪化。
- `system-prep-ok-stable3-gototb-vclock200k-hpet100-r265.json` / `r266`: 20% virtual clock + HPET100 は 16905 / 16911 ms で再現。instantiate は 7.9-8.2k、instantiate total は約1.04-1.06s。
- `system-prep-ok-stable3-gototb-vclock300k-hpet100-r267.json`: 30% virtual clock + HPET100 は 20334 ms。interrupt 92 で増えすぎる。
- `system-prep-ok-stable3-vclock200k-hpet100-profile-r268.json`: stable3 profile に 20% virtual clock + HPET100 を昇格し、明示 env なしで OK 16922 ms を再現。
- `system-prep-idle-stable3-vclock200k-hpet100-profile-r269.json`: 昇格後 idle は renderer 4.21%、TCG delta 0 / total 1、HPET 1、`noGuestTimerCpuSkips=15`。G3 は維持。
- `system-prep-ok-stable3-vclock200k-hpet150-r270.json`: HPET150 は 17008 ms で同等だが HPET100 より良くない。
- `system-prep-ok-stable3-vclock250k-hpet100-r271.json`: 25% virtual clock + HPET100 は 18121 ms。20% が最小点。
- `system-prep-ok-stable3-display250-r272.json`: display refresh 250ms は 17003 ms。描画待ちは支配因子ではない。
- `system-prep-ok-stable3-vclock200k-shortpc-hotkernel-r273.json`: 旧 hot-kernel short-PC targeted goto 併用は 16965 ms。material gain はない。

追加結論: stable3 の現実的な標準 profile は、`goto_tb` only、20% post-input virtual clock、HPET100ms clamp、idle skip/post-cont stats slowdown の組み合わせになった。r242 の 21.5 秒級から r268 の 16.9 秒級までは改善したが、OK 8 秒 / 5 秒 gate にはまだ届かない。残る差分は timer/clock/display tuning ではなく、`goto_ptr` を安全に使えないまま helper/indirect transition をまたぐ実行密度が不足している点にある。

## 2026-05-21 追加実装メモ r274-r283

promoted stable3 profile 上で、残る hot path と trace runtime の実効性を再確認した。

- `system-prep-ok-stable3-current-helperstats-r274.json`: helper stats 付きでは OK 18132 ms。total helper calls は 12.35M で、上位は `gvec_mul16` 2.03M、`punpcklbw_xmm` 1.98M、`pshuflw_xmm` 1.71M、`pshufhw_xmm` 1.70M、`punpckhbw_xmm` 1.65M、`gvec_usadd8` 1.64M。promoted profile 後も SSE/vector helper traffic が支配的。
- `system-prep-ok-stable3-current-traceruntime-stats-r275.json`: trace runtime stats 付きは OK 20413 ms。`dispatches` 757424、`dispatchedTbs` 2247165、`maxDispatchTbs` 8 まで動くが、`cold-chain` 625944、`no-instance` 10847、runtime probe は `helper-boundary-entry` / `cold-entry` / `no-next-entry` が多く、stats overhead と cold-chain churn で悪化。
- `system-prep-ok-stable3-current-traceruntime-nostats-r276.json`: trace runtime stats off は OK 16996 ms。entries は 715 まで減るが wall time は r268 と横ばい。
- `system-prep-ok-stable3-current-traceruntime-maxtbs16-r277.json` / `r278` / `r280`: maxTBS16 は 13579 / 16975 / 18108 ms。13.6 秒の単発は出たが再現しないため標準昇格しない。
- `system-prep-ok-stable3-current-traceruntime-maxtbs32-r279.json`: maxTBS32 は 16953 ms。maxTBS16 repeat と同じく横ばい。
- `system-prep-ok-stable3-traceruntime-min16-max16-r281.json` / `r282`: minHits16/maxTBS16 は 15830 / 18065 ms。こちらも再現しない。
- `system-prep-ok-stable3-traceruntime-min32-max16-r283.json`: minHits32/maxTBS16 は 18085 ms で悪化。

追加結論: trace runtime は `goto_tb` metadata が戻ったことで dispatch できるようになったが、cold-chain 判定と helper-boundary/no-instance が多く、wall time の再現性ある改善にはなっていない。G2/G5 を閉じるには、runtime dispatch の閾値 tuning ではなく、helper-boundary を含む superblock/cache 粒度や `goto_ptr` の storm を抑える selection が必要である。

## 2026-05-21 追加実装メモ r284-r289

direct-lowering opt-in の flag semantics が逆になっていたため修正した。修正後は `QEMU_WASM64_INLINE_XMM_SIMD` が XMM helper、`QEMU_WASM64_INLINE_GVEC_OPS` が true gvec helper を制御する。

- `system-prep-ok-stable3-after-inlineflag-swapfix-r284.json` / `r285` / `r286`: default-off smoke は 21505 / 18186 / 17020 ms。r284 は遅い外れ値、r286 で 17 秒級に戻り、flag-off path の恒常 regression はない。
- `system-prep-ok-stable3-after-swapfix-inlinexmm-r287.json`: actual XMM direct lowering は 18183 ms。標準 profile より悪いため不採用。
- `system-prep-ok-stable3-after-swapfix-inlinegvecops-r288.json`: actual gvec direct lowering は 17016 ms。ほぼ横ばいで gate win ではない。
- `system-prep-idle-stable3-after-swapfix-r289.json`: idle は renderer 3.92%、TCG delta 0 / total 1、`noGuestTimerCpuSkips=15`。G3 は維持。

追加結論: flag 名の意味は直したが、性能判断は変わらない。hot XMM direct lowering は現 profile でも悪化し、gvec-only direct lowering は中立に留まる。helper call 数を減らすだけではなく、helper/indirect transition を含む実行粒度を変える必要がある。

## 2026-05-21 追加実装メモ r290

trace runtime の `no-instance` 停止を避けるため、minHits16/maxTBS16 に `QEMU_WASM64_TRACE_COMPILE_MISSING=1` を重ねた。

- `system-prep-ok-stable3-traceruntime-min16-max16-compilemissing-r290.json`: OK 21557 ms、instantiate 27726 / 3.31s。chain 継続ではなく compile-missing storm になったため不採用。

追加結論: trace runtime の残り詰まりを missing TB の即時 instantiate で解く方向は、post-input direct goto と同じ compile storm に寄る。missing を埋めるなら、単発 TB instantiate ではなく、compile quota と helper/indirect boundary を含めた superblock/cache selection が必要。

## 2026-05-21 追加実装メモ r291-r304

`goto_tb` metadata 復旧後に helper-boundary TB を trace runtime へ含める opt-in を再確認した。`QEMU_WASM64_TRACE_ALLOW_HELPER_BOUNDARY=1` を C 側に入れ、明示 env と一時 profile 昇格の両方で測ったが、標準採用できる再現性はなかったため該当 opt-in と profile 昇格は戻した。

- `system-prep-ok-stable3-traceruntime-min16-max16-allowhelper-r291.json` / `r292` / `r301`: 明示 env の helper-boundary allow + minHits16/maxTBS16 は 15830 / 15784 / 15789 ms。entry は 599-637 まで下がるが、G2/G5 の 8s/5s には遠い。
- `system-prep-ok-stable3-traceruntime-min16-max16-control-r293.json`: allow なし control は 16924 ms。allow 差分はあるが、profile 昇格の根拠としては不足。
- `system-prep-ok-stable3-traceruntime-min16-max32-allowhelper-r294.json` / `system-prep-ok-stable3-traceruntime-min8-max16-allowhelper-r295.json`: maxTBS32 と minHits8 は 15832 / 15847 ms。entry や instantiate の配分は変わるが wall time は動かない。
- `system-prep-idle-stable3-traceruntime-min16-max16-allowhelper-r296.json`: explicit allow の idle は renderer 4.69%、TCG delta 0、`noGuestTimerCpuSkips=15` で G3 は維持。
- `system-prep-ok-stable3-promoted-traceruntime-allowhelper-r297.json` / `r298` / `r302`: profile 昇格では worker env が正しく入っていることを確認しても OK は 16925 / 16920 / 17055 ms。明示 env の 15.8 秒級を profile として再現できなかった。
- `system-prep-ok-stable3-default-after-allowhelper-optin-r299.json` / `r300`: opt-in 実装を入れたまま profile を戻した default smoke は 21472 / 21447 ms。default-off path の regression risk と判断して C 側 opt-in も revert。
- `system-prep-ok-stable3-default-after-allowhelper-revert-r303.json`: revert 後の final served default は desktop 7368 ms、OK 17013 ms。標準 path は r268/r286 系へ戻った。
- `system-prep-idle-stable3-after-allowhelper-revert-r304.json`: final served idle は desktop 7376 ms、renderer 4.89%、TCG delta 0 / total 1。G3 は維持。

追加結論: helper-boundary を単純に trace dispatch 対象へ戻しても、明示 env の小改善止まりで、profile としての安定した壁時計改善にはならない。trace runtime の残差は boundary allow ではなく、chain selection、compile quota、helper/indirect boundary を含む superblock/cache 粒度の問題として残る。

## 2026-05-21 追加実装メモ r305-r321

r303 の timeline では browser/QEMU/HID/xHCI の input path は 0.5 秒以内、低差分は 1.0 秒、大きな表示差分は 17.0 秒だった。残差が clock 待ち、budget exit、入力種別、TB サイズ、または `goto_ptr` の全面禁止に寄っているかを追加で確認した。

- `system-prep-ok-stable3-vclock300k-hpet200-r305.json`: post-input virtual clock 30% と HPET200 は OK 16920 ms。observed scale は 0.285 まで上がったが wall time は current 17s-classから動かない。
- `system-prep-ok-stable3-postbudget16384-r306.json`: post-input runtime TB budget 16384 は OK 21599 ms。entry は減るが instantiate 9025 / 1.41s へ増え、進行は悪化。
- `system-prep-ok-stable3-enter-r307.json`: mouse click の代わりに Enter を送ると maxDiff 0 のまま timeout。keyboard HID poll も 10.7 秒まで遅れ、この画面の G5 代替にはならない。
- `system-prep-ok-stable3-postmax32-r308.json`: post-input max insns 32 は OK 21514 ms。小さい TB は entries/timer exits を増やして悪化。
- `system-prep-ok-stable3-gotoptr-existingonly-r309.json`: `goto_ptr` を生成しつつ、target に既存 Wasm instance がない場合は TCI に留める opt-in を試したが、maxDiff 0.006 のまま timeout、instantiate 73563 / 8.9s、renderer 110.94%。storm は残ったため該当 opt-in は戻した。
- `system-prep-ok-stable3-gotoptr-tracestats-r310.json`: `POST_INPUT_NO_GOTO_PTR=0` に trace stats を重ねると maxDiff 0.006 のまま timeout、instantiate 67351 / 8.66s、renderer 113.7%。trace bySource は `wasm-next` 454708、`tci-goto-tb` 339185 で、`tci-goto-ptr` は出なかった。
- `system-prep-ok-stable3-gotoptr-wasmnext-tcichain64-r311.json` / `system-prep-ok-stable3-gotoptr-wasmnext-tcichain1-r312.json`: Wasm-next が missing instance へ抜けた後に no-compile TCI chain を強制した。chain64 は instantiate 19 / entries 2、chain1 は instantiate 147 / entries 3 まで storm を止めたが、どちらも maxDiff 0.0034 のまま進行停止。該当 opt-in は戻した。
- `system-prep-ok-stable3-gotoptr-wasmnext-nocounter64-r313.json`: helper TB は Wasm compile を許可し、non-helper counter compile だけを抑制した。desktop は 7364 ms まで戻ったが、maxDiff 0.006 のまま timeout、instantiate 77842 / 9.42s、renderer 103.94%。helper-side の storm は残ったため該当 opt-in は戻した。
- `system-prep-ok-stable3-gotoptr-helperdelay8-r314.json` / `system-prep-ok-stable3-gotoptr-helperdelay1-r315.json`: helper-call TB の即時 Wasm 化を 8/1 hits 遅延したが、どちらも TCG entry 1 のまま timeout。helper-call TB の TCI fallback はこの経路の進行を担えないため該当 opt-in は戻した。
- `system-prep-ok-stable3-gotoptr-instbudget1-r316.json`: `goto_ptr` 有効化に instantiate budget 1 を組み合わせたが、maxDiff 0.006 のまま timeout、instantiate 53015 / 6.75s、entries 53503。協調 yield を増やしても storm は G5 へ繋がらない。
- `system-prep-ok-stable3-vclock1000k-r317.json`: 100% post-input virtual clock は observed scale 0.95 まで上がったが timeout、maxDiff 0.0037、instantiate 32730 / 4.25s、interrupt handled 30.5s。guest clock 単独では進行しない。
- `system-prep-ok-stable3-xhci-forcevec0-r318.json`: xHCI MSI-X notify vector0 強制は timeout、maxDiff 0.0034、interrupt handled 30.5s。vector routing workaround は悪化。
- `system-prep-ok-stable3-hostyield0-r319.json`: post-input host yield を無効化しても OK 16972 ms。host yield 境界は 17s-class の主因ではない。
- `system-prep-ok-stable3-holdclick2s-r320.json`: 2s hold click は OK 17806 ms、firstLowDiff 7590 ms。button release timing は残差ではない。
- `system-prep-ok-stable3-default-after-helperdelay-revert-r321.json`: helper-delay opt-in revert 後の final served default は desktop 7382 ms、OK 18050 ms、instantiate 8564 / 1.13s。標準 path は 17-18s class へ戻った。

追加結論: G5 残差は単純な guest clock 加速、runtime budget 拡大、入力方法変更、TB 小型化、または既存-instance限定 `goto_ptr` では閉じない。`goto_ptr` storm は TCI の `goto_ptr` handler ではなく、Wasm TB からの next と後続 TCI `goto_tb` chain で増幅している。target 単体の existing-instance 判定では止まらない一方、missing instance 後続を TCI no-compile に寄せるだけでは helper/TCI path で進行停止する。helper TB の Wasm compile を残すと進行は戻るが instantiate storm も戻り、helper TB の compile を遅延すると進行が止まる。Wasm lowering 側の direct exit policy と、helper TB を含む chain compile selection を同時に扱う必要があるが、今回の最小 opt-in 群では G2/G5 は閉じない。

## 2026-05-21 追加実装メモ r322-r334

標準 stable3 の residual が TCG global register get/set の多さ、または Emscripten link-time optimizer 不使用に寄っている可能性を切り分けた。lazy local-reg opt-in と link `-O1/-O2/-O3` はいずれも標準採用しない結論になった。

- `system-prep-ok-stable3-localregs-default-r322.json` / `system-prep-ok-stable3-localregs-r323.json`: lazy TCG reg locals の default-off / opt-in は OK 16999 / 16969 ms。desktop は 7381 / 8385 ms、instantiate は 8074 / 7969、renderer は約86%。明確な wall-time 改善がないため local-reg patch は戻した。
- `system-prep-ok-stable3-localregs-inline-r324.json`: local-reg と direct XMM/gvec lowering を併用すると OK 20357 ms、instantiate 8633 / 1.23s へ悪化。register local 化は direct lowering の code shape 問題も解かない。
- `system-prep-ok-stable3-link-o3-r325.json`: hand-patched link `-O3` は Wasm を 15.4 MB へ縮め、OK 15852 ms まで短縮した。
- `system-prep-idle-stable3-link-o3-r327.json` / `r328`: `-O3` idle は renderer 6.30 / 6.35%、TCG delta 0、HPET delta 0。標準 G3 の 5% 未満を外すため採用しない。
- `system-prep-ok-stable3-link-o2-r329.json` / `system-prep-idle-stable3-link-o2-r330.json`: `-O2` は OK 15769 ms だが idle renderer 6.69%。`-O3` と同じく G3/G5 統合条件を満たさない。
- `system-prep-ok-stable3-link-o1-r331.json`: `-O1` は OK 16904 ms、Wasm 43 MB class のままで標準との差が小さい。
- `system-prep-ok-stable3-link-o3-trace16-r332.json`: `-O3` に trace minHits16/maxTBS16 を併用しても OK 15844 ms、renderer 87.92%。`-O3` 単体を超える標準化理由はない。
- `system-prep-ok-stable3-standard-restored-r333.json`: source/build/served を no-link-opt artifact へ戻した後の OK smoke は desktop 7384 ms、OK 16934 ms、firstLow 1005 ms、instantiate 8474 / 1.15s。served Wasm は 43764180 bytes。
- `system-prep-idle-stable3-standard-restored-r334.json`: restored standard idle は desktop 7363 ms、renderer 4.91%、TCG delta 0 / total 1、HPET delta 0、`noGuestTimerCpuSkips=15`。G3 は復旧確認済み。

追加結論: link `-O2/-O3` は OK wall time だけを見ると 15.7-15.9s まで改善するが、idle renderer CPU が 6% 台に上がるため実用標準 profile には入れない。現在の標準は no-link-opt artifact のまま維持し、G2/G5 の未達は compiler/linker optimization ではなく、helper/indirect transition をまたぐ実行粒度と chain compile selection の問題として残す。

## 2026-05-21 追加実装メモ r335-r343

Emscripten Asyncify は設定コメント上も code size / speed cost が大きい。そこで link-time の一時設定だけで、Asyncify の間接呼び出し保守性と TCG 実行関数の instrument を外せるか切り分けた。いずれも標準採用しない。

- `system-prep-ok-stable3-async-ignore-indirect-r335.json`: `-sASYNCIFY_IGNORE_INDIRECT=1` は Wasm を 35.55 MB まで縮めたが、restore 中に `RuntimeError: unreachable` で失敗。migration/disk/ffi の async unwind は indirect call を跨ぐ可能性を前提にする必要がある。
- `system-prep-ok-stable3-standard-restored-after-async-r336.json` / `system-prep-idle-stable3-standard-restored-after-async-r337.json`: r335 後に標準 link へ戻し、OK 18108 ms、idle renderer 4.86% で復旧確認。
- `system-prep-ok-stable3-async-remove-tci-r338.json`: `-sASYNCIFY_REMOVE=tcg_qemu_tb_exec_tci` は restore と OK が通り、OK 16915 ms。サイズは 43.72 MB で小差、wall-time も標準と同等のため採用しない。
- `system-prep-ok-stable3-async-remove-tcgexec-wild-r339.json`: `-sASYNCIFY_REMOVE=tcg_qemu_tb_exec*` は interrupt handled 100 ms まで進むが、maxDiff 0.0034 のまま timeout。TCG entries は 2、instantiate 201 / 31 ms で、上位 TCG 実行境界を Asyncify から外すと guest progress が止まる。
- `system-prep-ok-stable3-standard-restored-after-async-remove-r340.json`: 標準 link へ戻した OK smoke は 15820 ms。単発では良いが 5s gate には遠い。
- `system-prep-idle-stable3-standard-restored-after-async-remove-r341.json` / `r342`: idle は 5.26% / 4.92%。境界外れ値はあるが repeat では G3 pass に戻る。
- `/tmp/qemu-wasm64-asyncify-advise-r343.log`: `-sASYNCIFY_ADVISE=1` は 67650 行の adviser log を出し、async imports として browser fetch/overlay/migration/ffi/sleep 系を、instrument 対象として `cpu_exec`、`cpu_tb_exec`、`helper_lookup_tb_ptr`、`translator_loop`、MMU helper 群を含む広い初期 scan を示した。これは測定用成果物ではなく診断のみ。

追加結論: Asyncify は overhead の候補ではあるが、TCG/migration/disk の再開正しさに深く関わっている。間接呼び出し全体や TCG entry を remove-list へ入れる方向は、速度改善ではなく restore 破綻または guest progress 停止になる。ADVISE log も Asyncify の初期 scan が TCG hot path と async I/O path の両方を広く含むことを示すため、最適化するなら関数境界の remove-list ではなく、async I/O path と TCG execution path をアーキテクチャ上分離する必要がある。

## 2026-05-21 追加実装メモ r344-r355

標準 stable3 には `QEMU_WASM64_TCG_YIELD_INTERVAL=4096` が残っており、これは TB 実行ループ内から `emscripten_sleep(0)` に入る。r200/r201/r319 の host yield 抑制は scheduler 側 yield の確認であり、この inner TCG yield を直接止めた測定ではなかったため、URL override で切り分けた。

- `system-prep-ok-stable3-tcgyield0-r344.json` / `system-prep-ok-stable3-tcgyield0-repeat-r346.json`: `QEMU_WASM64_TCG_YIELD_INTERVAL=0` は OK 14691/13538 ms。TCG entries は 1119/1055、hostYields は 35/33、instantiates は 8719/8462。inner yield removal は実測上の OK 改善になる。
- `system-prep-idle-stable3-tcgyield0-r345.json`: 同 override の idle は renderer 4.82%、TCG delta 0。G3 を壊さない。
- `system-prep-ok-stable3-yield0-profile-r347.json` / `system-prep-idle-stable3-yield0-profile-r348.json`: stable3 profile の既定 `QEMU_WASM64_TCG_YIELD_INTERVAL` を `0` へ昇格後、OK 13519 ms、idle renderer 4.47%、idle TCG delta 0。標準 profile は 13.5 秒級へ改善した。
- `system-prep-ok-stable3-yield0-hostyield0-r349.json`: scheduler host yield も 0 にすると OK 19217 ms、TCG entries 2778、instantiates 11744 へ悪化。適度に host へ戻って timer/input/main-loop を処理する必要がある。
- `system-prep-ok-stable3-yield0-budget16384-r350.json` / `system-prep-ok-stable3-yield0-budget4096-r351.json`: post-input runtime TB budget 16384 は 14735 ms、4096 は 13560 ms。entry/yield 数の単純な増減では r347 を明確に超えない。
- `system-prep-ok-stable3-yield0-trace16-r352.json`: yield0 + trace runtime minHits16/maxTBS16 は 14696 ms。TCG entries は減るが instantiates が増え、標準 yield0 profile を超えない。
- `system-prep-ok-stable3-yield0-postyield64-r353.json`: post-input host yield interval 64 は hostYields を 16 まで減らすが OK 14652 ms。戻り頻度を下げるだけでは改善しない。
- `system-prep-ok-stable3-no-inner-async-yield-r354.json` / `system-prep-idle-stable3-no-inner-async-yield-r355.json`: C 側から inner `emscripten_sleep(0)` 呼び出しを一時的に外すと Wasm は 43764046 bytes へわずかに縮むが、OK は 13527 ms で横ばい、idle は 5.38% へ悪化。機能削除の価値がないため patch を戻し、標準 artifact は 43764180 bytes へ戻した。

追加結論: inner TCG yield は Asyncify 境界として実害があり、標準 profile では止める。ただし scheduler host yield、budget、trace runtime をさらに動かしても 13.5 秒級から G2 8秒 / G5 5秒へは届かない。残る主因は引き続き helper/indirect transition をまたぐ実行粒度と chain compile selection であり、yield 調整だけでは閉じない。

## 2026-05-21 追加実装メモ r356-r366

yield0 後は post-input virtual clock の効き方が変わったため、以前に棄却した 30% 以上の clock scale を再確認した。

- `system-prep-ok-stable3-yield0-vclock300k-r356.json` / `system-prep-ok-stable3-yield0-vclock300k-repeat-r357.json`: yield0 + 300k clock は OK 12435/12419 ms。TCG entries は 959/1055、hostYields は 30/33、guestTimerProgress は 24/25。yield0 標準の 13.5s からさらに改善する。
- `system-prep-idle-stable3-yield0-vclock300k-r358.json`: 同 override の idle は renderer 4.60%、TCG delta 0。G3 を壊さない。
- `system-prep-ok-stable3-yield0-vclock300k-profile-r359.json` / `system-prep-idle-stable3-yield0-vclock300k-profile-r360.json`: stable3 profile の既定 `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM` を `300000` へ昇格後、OK 12373 ms、idle renderer 4.62%、idle TCG delta 0。標準 profile は 12.4 秒級へ改善した。
- `system-prep-ok-stable3-yield0-vclock400k-r361.json`: 400k は OK 16932 ms。guestTimerProgress 54、instantiates 10181 まで増え、timer/compile work が増えすぎる。
- `system-prep-ok-stable3-yield0-vclock325k-r362.json`: 325k は OK 14674 ms。300k を超えると悪化方向に入る。
- `system-prep-ok-stable3-yield0-vclock275k-r363.json` / `system-prep-ok-stable3-yield0-vclock310k-r364.json`: 275k は 13540 ms、310k は 12445 ms。300k の 12373 ms を超えない。
- `system-prep-ok-stable3-yield0-vclock300k-hpet200-r365.json` / `system-prep-ok-stable3-yield0-vclock300k-hpet150-r366.json`: HPET after-pointer clamp を 200/150 ms へ上げると callbacks は 25 から 14/18 へ下がるが、OK は 12397/12431 ms で標準の 100 ms clamp を超えない。

追加結論: yield0 後の最良 safe clock scale は現時点で 300k、HPET after-pointer clamp は 100 ms 維持。idle は維持したまま OK を 12.4 秒級へ押し下げるが、G2 8秒 / G5 5秒にはまだ届かない。400k/325k/275k/310k と HPET150/200 の悪化から、残差は guest clock や timer clamp の単純調整ではなく、helper/indirect transition と instantiate/dispatch 粒度に残っている。

## 2026-05-21 追加実装メモ r367-r461

yield0+300k profile の残差が host-event polling、post-input runtime budget、bounded same-TB loop、CPL3-only same-TB loop、trace dispatcher、post-input TB サイズ、link-time size optimization、強い virtual clock boost、post-input host yield interval、trace cold-chain/helper-boundary policy、exec-trace で見えた final loop の targeted short-PC、post-desktop settling、assertions/link optimizer、Wasm `goto_tb` からの既存 instance tail dispatch、bounded missing-TB tail compile、current rebuild idle の Meson/build knobs で動くかを確認した。いずれも標準 profile へ採用しない。

- `system-prep-ok-stable3-yield0-vclock300k-hostevent512-r367.json`: host-event check interval 512 は OK 12442 ms。標準 64 と同等で、host-event JS check 頻度は主因ではない。
- `system-prep-ok-stable3-yield0-vclock300k-budget4096-r368.json`: post-input runtime TB budget 4096 は OK 12455 ms。entries は 2058 へ増え、wall time は改善しない。
- `system-prep-ok-stable3-yield0-vclock300k-budget16384-r369.json`: budget 16384 は OK 15902 ms。entries は減るが guestTimerProgress と instantiate が増え、悪化する。
- `system-prep-ok-stable3-yield0-vclock300k-sametb16-r370.json`: same-TB loop budget 16 は単発で OK 10151 ms。entries 512、same-TB iterations 442606 まで下がったが再現性確認が必要になった。
- `system-prep-ok-stable3-yield0-vclock300k-sametb32-r371.json` / `sametb8-r372.json` / `sametb16-repeat-r373.json` / `sametb4-r374.json`: budget 32/8/16 repeat/4 は OK 13609/12418/12402/12391 ms。same-TB loop は dispatcher 境界を減らすが、timer/guest path の揺れが大きく標準を安定して超えない。
- `system-prep-ok-stable3-yield0-vclock275k-sametb16-r375.json`: same-TB 16 と 275k clock は OK 12406 ms。clock を下げても再現性は改善しない。
- `system-prep-ok-stable3-yield0-vclock300k-sametb1-r376.json` / `sametb1-repeat-r377.json`: budget 1 は 11294 ms の単発改善を出したが、repeat は 12371 ms。最小 loop でも安定した profile win にはならない。
- `system-prep-ok-stable3-yield0-vclock300k-trace16-r378.json`: trace runtime minHits16/maxTBS16 は OK 13524 ms。現行 300k profile でも trace dispatcher は wall-time 改善にならない。
- `system-prep-ok-stable3-yield0-vclock300k-sametb1-profile-r379.json`: same-TB budget 1 を一時的に stable3 profile へ昇格して測ると OK 12417 ms。採用価値がないため source/served profile patch は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-postmax128-r380.json`: post-input max insns 128 は OK 13607 ms。大きい TB は compile/guest timer work を増やして悪化する。
- `system-prep-ok-stable3-yield0-vclock300k-cpl3-sametb1-r381.json`: same-TB budget 1 を CPL3 の user-mode TB だけに限定する C-side opt-in を試したが OK 12372 ms。改善を安定化できないため patch は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-link-oz-r382.json` / `system-prep-idle-stable3-yield0-vclock300k-link-oz-r383.json`: hand-patched link `-Oz` は Wasm を 15172457 bytes へ縮め、OK は 10108 ms まで改善したが、idle renderer 6.63% / browser 5.30% で G3/G5 を外す。
- `system-prep-ok-stable3-yield0-vclock300k-link-os-r384.json` / `system-prep-idle-stable3-yield0-vclock300k-link-os-r385.json`: hand-patched link `-Os` は Wasm を 15401973 bytes へ縮め、OK は 10190 ms。idle renderer 6.16% / browser 5.25% で、`-Oz` と同じく標準採用しない。
- `system-prep-ok-stable3-yield0-vclock300k-link-oz-sametb16-r386.json` / `sametb1-r387.json`: `-Oz` に same-TB loop budget 16/1 を重ねても OK は 10124/10122 ms。entries は減るが wall time は `-Oz` 単独から動かない。
- `system-prep-idle-stable3-yield0-vclock300k-link-oz-active4000-r388.json`: `-Oz` idle で active delay を 4000 ms へ伸ばすと idle schedules delta は 8 へ減るが、renderer は 6.23% のまま。link-opt idle regression は schedule 数だけではない。
- `system-prep-ok-stable3-yield0-vclock300k-link-o3-r389.json`: hand-patched link `-O3` は Wasm 15418780 bytes、OK 10118 ms。`-Oz/-Os` と同じ 10.1 秒級で頭打ち。
- `system-prep-ok-stable3-yield0-vclock1000k-link-o3-r390.json`: `-O3` に 100% post-input virtual clock を重ねると OK 23819 ms、159450 instantiates / 19.67s instantiate total。強い clock boost は link-opt 下でも instantiate storm を戻す。
- `system-prep-ok-stable3-yield0-vclock300k-posthostyield0-r391.json` / `repeat-r392.json`: `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=0` は実装上 fallback 16 として扱われ、OK 10102/11271 ms。interval 32 より改善するが、まだ G2/G5 には届かない。
- `system-prep-idle-stable3-yield0-vclock300k-posthostyield0-r393.json`: 同条件 idle は renderer 5.14% で G3/G5 を外す。
- `system-prep-ok-stable3-yield0-vclock300k-posthostyield16-r394.json` / `posthostyield8-r395.json`: 明示 interval 16/8 は OK 11246/11262 ms。8 は hostYields を増やすだけで wall time は改善しない。
- `system-prep-ok-stable3-yield0-vclock300k-posthostyield16-profile-r396.json`: 一時 profile 昇格後 OK 11254 ms。r359 より改善するが 8s/5s gate には届かない。
- `system-prep-idle-stable3-yield0-vclock300k-posthostyield16-profile-r397.json` / `repeat-r399.json`: profile16 idle は renderer 6.04/6.05%。URL override 32 の `r398` も 5.63% でこの測定帯は揺れたが、profile16 の採用証拠にはならない。
- `system-prep-idle-stable3-yield0-vclock300k-posthostyield16-active4000-r400.json`: active delay 4000 を重ねても idle renderer 5.99%。idle gate を戻せないため profile16 は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-tracepost-stats-r401.json`: trace runtime を post-input でも明示許可し、runtime stats を有効化した。OK 16952 ms へ悪化し、dispatch reason は cold-chain 613095、no-instance 19052、max-tbs 51974、runtime probe は helper-boundary-entry 2085003、no-next-entry 1164356、no-instance-entry 758969。現行 trace は helper boundary / cold chain / no-instance に阻まれる。
- `system-prep-ok-stable3-yield0-vclock300k-tracepost-r402.json`: 同じ tracepost を stats off で測っても OK 14656 ms。悪化は stats overhead だけではない。
- `system-prep-ok-stable3-yield0-vclock300k-allowcold-flagoff-r403.json`: `QEMU_WASM64_TRACE_ALLOW_COLD_CHAIN` opt-in を一時実装した後の flag-off smoke は OK 13594 ms。機能破綻はないがサイズ増が残る。
- `system-prep-ok-stable3-yield0-vclock300k-tracepost-allowcold-r404.json`: allow-cold-chain を有効化しても OK 15851 ms。cold successor を既存 instance のまま走らせても wall time は改善しないため patch は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-tracepost-compilemissing-budget1-r405.json`: tracepost + `TRACE_COMPILE_MISSING=1` を instantiate budget 1 に制限しても OK 16970 ms、26819 instantiates / 2.90s instantiate total。budgeted compile-missing でも no-instance 詰まりは解消しない。
- `system-prep-ok-stable3-exectrace-inputrecent-r406.json`: standard artifact の light exec trace + input recent trace。OK は trace overhead で 16909 ms へ伸びたが、xHCI event は 383 ms、x86 interrupt delivery は 574 ms。execTrace は 1721638 entry / unique cap 8192 / dropped 1270614 で、hot PC は `0xfffff8002e0493c0`, `0xfffff8002e20db40`, `0xfffff8002e1d60d0` など既出 kernel PC 群。最後の 256 event は `0xfffff8002dabae80`, `0xfffff8002dabaec7`, `0xfffff8002e1d817c`, `0xfffff8002e4347e0` 付近の tight loop を示した。G5 残差は browser input/HID/xHCI/interrupt delivery ではなく、その後の guest/TCG 実行である。
- `system-prep-ok-stable3-yield0-vclock300k-shortpc-finalloop-r407.json`: r406 の末尾 loop 範囲だけを short-PC targeted goto (`max_insns=64`, `NO_GOTO=0`) にした。shortPc は 1428 hits したが OK 12387 ms で r359 の 12373 ms と同等。局所 loop の TB sizing/goto 変更だけでは wall time は縮まない。
- `system-prep-ok-stable3-yield0-vclock300k-link-assertions0-r408.json` / `system-prep-idle-stable3-yield0-vclock300k-link-assertions0-r409.json`: link `-sASSERTIONS=0` だけでは JS 393836 bytes / Wasm 43668875 bytes へ少し縮み、OK 11250 ms へ改善したが、idle renderer 5.64% で G3/G5 を外す。
- `system-prep-ok-stable3-yield0-vclock300k-link-o2-r410.json` / `system-prep-idle-stable3-yield0-vclock300k-link-o2-r411.json`: hand-patched link `-O2` は JS 251016 bytes / Wasm 15708744 bytes へ大きく縮み、desktop restore は 6866 ms、OK は 10237 ms。ただし idle renderer 6.06% で不採用。link optimizer は OK を 10 秒級へ押すが、G2 8 秒 / G5 5 秒にも idle 5% にも届かない。
- `system-prep-ok-stable3-yield0-vclock300k-link-o2-vclock400k-r412.json`: `-O2` に 400k post-input virtual clock を重ねると OK 12456 ms、TCG entries 1503、9054 instantiates / 1.18s へ悪化。link optimizer と clock increase は相乗しない。実験後、build.ninja と served artifact は no-link-opt 標準の JS 442814 bytes / Wasm 43764180 bytes へ戻した。
- `system-prep-ok-stable3-yield0-vclock300k-tracepost-allowhelper-r413.json`: 現在の yield0+300k 上で helper-boundary を trace runtime に含める opt-in を再試行したが、OK は 14753 ms、trace `chainCount=0`、8463 instantiates / 1.21s で悪化。helper-boundary を許可しても現行 selection では有効 chain が形成されないため patch は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-vclock500k1500-r414.json`: base 300k clock に 1500 ms だけ 500k post-input scale を重ねたが OK は 14638 ms。TCG entries 1216、timerProgress 650、guestTimerProgress 38、9261 instantiates / 1.26s へ増え、短時間 high-clock ramp でも timer/compile work が増える。
- `system-prep-ok-stable3-yield0-vclock300k-link-o2-posthostyield16-r415.json`: link `-O2` に post-input host-yield interval 16 を重ねても OK は 10158 ms。link `-O2` 単体の 10237 ms と同じ 10 秒級で、G2/G5 には届かない。
- `system-prep-ok-stable3-yield0-vclock300k-postdesktop10s-r416.json`: 標準 artifact のまま desktop 検出後の待機を 10 秒へ伸ばしてから OK click しても OK は 12417 ms。復元直後の settling が主因ではなく、残差は click 後の guest/TCG 実行密度にある。
- `system-prep-ok-stable3-yield0-vclock300k-sametb1-posthostyield16-r417.json`: same-TB loop budget 1 と post-input host-yield interval 16 を重ねても OK は 11258 ms。same-TB loop の単発改善は posthostyield16 と重ならない。
- `system-prep-idle-stable3-yield0-vclock300k-posthostyield16-url-r418.json` / `repeat2-r419`: posthostyield16 を URL override だけで idle 再測すると 4.95%、repeat 平均 5.01% で、run2 は 5.18%。idle TCG delta は 0 だが renderer CPU は閾値をまたぐため profile 昇格の根拠にはならない。
- `system-prep-ok-stable3-yield0-vclock300k-posthostyield24-r420.json`: 中間値 posthostyield24 は単発 OK 11284 ms。標準 12.4s より良いが、G2/G5 には遠い。
- `system-prep-idle-stable3-yield0-vclock300k-standard-current-r421.json`: 同じ測定帯での標準 idle control は renderer 4.89%、TCG delta 0。posthostyield 系の idle fail は profile 固有というより閾値近辺の測定揺れだが、昇格判断では安全側に倒す。
- `system-prep-ok-stable3-yield0-vclock300k-posthostyield24-repeat2-r422.json`: posthostyield24 repeat は 12459/14717 ms、平均 13588 ms へ崩れた。中間 host-yield interval は標準化できる再現性がない。
- `system-prep-ok-stable3-yield0-vclock300k-existingchain16-r423.json`: Wasm-next 後に既存 instance の後続 TB だけを budget 16 で連続実行する一時 opt-in を試した。stats-on では 484335 dispatch / 2559042 TB を記録したが OK は 13534 ms へ悪化し、JS stats overhead が大きいことも分かった。
- `system-prep-ok-stable3-yield0-vclock300k-existingchain16-nostats-r424.json`: 同じ existing-instance continuation を stats off で測ると OK は 12407 ms。entries は 791 まで下がるが、wall time は標準 12.4s 級と同等で G2/G5 には届かない。
- `system-prep-ok-stable3-yield0-vclock300k-existingchain64-nostats-r425.json`: budget 64 まで広げると OK は 14689 ms、entries 895、8890 instantiates / 1.30s へ悪化。既存 instance だけでも長い continuation は timer/guest path の揺れと compile work を増やすため、patch は戻した。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall16-r426.json` / `tailcall32-r427.json` / `tailcall64-r428.json`: `goto_tb` 生成から C helper `wasm64_tail_call_existing_tb` を呼び、既存 Wasm instance だけを budget 内で連続実行する opt-in を試した。budget32 は OK 10139 ms、entries 416、7146 instantiates / 0.96s で最良だが、budget16/64 は 11251/11271 ms。G2/G5 には届かない。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall32-posthostyield16-r429.json`: tailcall32 に post-input host-yield16 を重ねると OK 11293 ms。host yields は増えるが wall time は悪化する。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall32-linkO2-r430.json`: tailcall32 と link `-O2` を組み合わせると JS 251473 bytes / Wasm 15712579 bytes、desktop 6860 ms、OK 10105 ms。link-O2 単体と同じ 10 秒級で頭打ち。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall32-linkO2-postbudget32768-r431.json` / `postbudget4096-r432.json`: runtime TB budget を 32768 に上げると entries は 384 へ減るが timer progress 低下で OK 12430 ms、4096 は entries 1120 へ増えて OK 10169 ms。budget 境界だけでは解けない。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall32-linkO2-hpet50-r433.json`: link-O2 + tailcall32 + HPET after-pointer 50ms は単発最良 OK 9064 ms。ただし renderer 111.62%、link-O2 idle fail の既知リスクが残り、G2 8s / G5 5s には届かない。
- `system-prep-ok-stable3-yield0-vclock300k-tailcall32-linkO2-hpet25-r434.json` / `hpet50-vclock350k-r435.json` / `tailcall16-linkO2-hpet50-r436.json` / `tailcall32-linkO2-hpet40-r437.json`: HPET25/40、350k clock、tailcall16 は 11.2-12.5s へ悪化。timer を細かくするほど良いわけではない。
- `system-prep-ok-stable3-tailcall32-hpet50-nolink-r438.json`: no-link artifact で tailcall32 + HPET50 を測ると OK 11298 ms。9.1s の単発改善は link-O2 依存で、標準 no-link profile へ移植できない。
- `system-prep-ok-stable3-tailcall32-linkO2-hpet60-r439.json` / `hpet50-postbudget4096-r440.json`: HPET60 は OK 10126 ms、HPET50 + postbudget4096 は 11272 ms。r433 を超えない。tail-call patch、link-O2 build.ninja 変更、served artifact はすべて no-link-opt 標準へ戻した。
- `system-prep-ok-stable3-linkO2-hpet50-notail-r441.json`: link-O2 + HPET50 だけでは OK 12372 ms。r433 の 9064 ms は tail-call 依存で、O2/HPET50 単体では標準 r359 と同等に戻る。
- `system-prep-ok-stable3-tailcompile8-linkO2-hpet50-r442.json` / `tailcompile0-r443.json` / `tailcompile-default-linkO2-hpet50-r444.json`: tail-call helper に bounded missing-TB compile quota を足しても OK は 12491/12436/11304 ms。entries は下がるが instantiate と guest timer cadence は改善せず、r433 も超えないため patch は戻した。
- `system-prep-ok-stable3-standard-rebuild-r447.json` / `r448`: source から tail-call/tail-compile 識別子を除去し、標準 artifact を再構成した。served artifact は JS 442814 bytes / Wasm 43814438 bytes。r447 は OK 14693 ms の外れ値、r448 は OK 12380 ms、TCG entries 1056、7812 instantiates / 1.01s で r359 と同等。current restored Meson config は `optimization=1/debug=true/b_ndebug=false/qom_cast_debug=true`。
- `system-prep-idle-stable3-standard-rebuild-r449.json` / `r450` / `r452` / `r456`: current rebuilt artifact の idle repeat は renderer 6.65/5.63/5.22/5.77%。post-action TCG delta 0、instantiate delta 0、total instantiates 3 で guest 側の idle skip は効いているが、r360 の 4.62% は現 artifact で再現できない。
- `system-prep-idle-stable3-active4000-current-r453.json` / `active10000-r454` / `active60000-r460`: active delay を 4000/10000/60000 ms へ伸ばすと schedules は 14/9/7 へ下がるが、renderer は 5.74/5.29/5.61% で 5% を切らない。長い cadence は timer progress 停止リスクもあるため標準化しない。
- `system-prep-idle-stable3-qomcastoff-r455.json`: `qom_cast_debug=false` は renderer 6.52% へ悪化し、サイズ差も小さいため戻した。
- `system-prep-idle-stable3-nosample-r458.json` / `active10000-nosample-r459`: `MEASURE_SAMPLE_MS=-1` で post-action canvas sampling を止めても renderer 5.70%、active10000 併用でも 5.53%。測定 harness の screenshot/diff sampling は current G3 residual の主因ではない。
- `b_ndebug=true` build check: QEMU は `NDEBUG` build を `include/qemu/osdep.h` で禁止しており compile fail した。`b_ndebug=false` へ戻して JS 442814 bytes / Wasm 43814438 bytes の標準 artifact を再生成した。
- `system-prep-ok-stable3-standard-rebuild-r461.json`: `b_ndebug=false` 復旧後の current served OK smoke は desktop 7361 ms、OK 12388 ms、TCG entries 992、7723 instantiates / 0.99s。r448 と同等で、OK 側は 12.4s-class control へ戻っている。

追加結論: bounded same-TB loop は単発では 10-11 秒級を出せるが、profile、repeat、CPL3-only filter では r359 の 12.4 秒級に戻る。link `-Oz/-Os/-O3/-O2` や `-sASSERTIONS=0` は OK を 10.1-11.3 秒級へ縮めるが、same-TB/host-yield 併用でも G2/G5 の 8 秒 / 5 秒には届かず idle 5% 未満も壊す。post-input host yield interval 16/24 は standard artifact のまま単発 11.25 秒級へ縮める場合があるが、idle repeat または OK repeat が安定しないため標準採用しない。trace runtime は post-input で有効化しても cold-chain / no-instance / helper-boundary が支配し、allow-cold-chain、allow-helper-boundary、budgeted compile-missing のいずれでも悪化する。既存 instance continuation と tail-call helper は entries を下げるが、cold/missing TB selection と guest timer cadence を変えられないため、最良でも link-O2+HPET50 の 9064 ms で止まる。missing successor を helper 内で bounded compile しても 11.3-12.5s 級に戻る。r406/r407 で見えた final loop は実在するが、局所 short-PC では動かない。100%/400k/短時間500k/350k clock boost は instantiate/entry/timer progress 増へ戻る。desktop 後に長く待っても OK 遷移は短縮しない。current rebuilt artifact は OK 12.38s 級に戻り、r461 でも 12388 ms を確認したが、idle repeat は renderer 5.22-6.65% で G3 pass を再現できず、active delay、`qom_cast_debug=false`、sampling off、`b_ndebug` では戻せない。採用済み標準は引き続き `QEMU_WASM64_TCG_YIELD_INTERVAL=0` と `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=300000` までに留め、served artifact は no-link-opt の JS 442814 bytes / Wasm 43814438 bytes、`optimization=1/debug=true/b_ndebug=false/qom_cast_debug=true` へ戻す。G2/G5 を閉じるには、自己ループや既存 trace continuation だけでなく helper boundary / indirect transition / cold TB instantiate selection / guest timer cadence を同時に扱う構造変更が必要。G3 も current rebuild では再監査が必要で、現時点では G0-G7 完遂条件を満たさない。

## 2026-05-22 追加実装メモ r793-r795

大きめの構造変更候補を触る前に、元 repo から fork を切って current dirty diff を適用した。fork は `/home/kokoa/src/qemu-upstream-wasm64-step1-win10-redesign-fork-20260522`、branch は `redesign-validation-20260522`。build dir は `/home/kokoa/src/build-qemu-upstream-wasm64-step1-win10-redesign-fork-20260522-worker-runtime` とし、既存 build dir は source path が元 repo 固定のため再利用しない。configure は `PKG_CONFIG_PATH=/builddeps/target/lib/pkgconfig` を付け、`--wasm64-worker-runtime -Dzstd=disabled -Doptimization=1 -Ddebug=true -Dqom_cast_debug=true -Db_ndebug=false` で r793 control と Meson options が一致することを確認した。現在の configure では `--disable-zstd` は無効で、`PKG_CONFIG_PATH` を落とすと zlib header が見えず build fail する。

fork artifact は JS 444629 bytes / Wasm 43842061 bytes。`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r794-tu-stats` に配置し、`contrib/wasm64-browser/serve-coop.py` で `127.0.0.1:8950` から配信した。plain `python3 -m http.server` は Range request に `200 OK` を返すため、checkpoint restore が `magic: 0 != 5145564d` で失敗する。Win10 checkpoint 測定では Range と COOP/COEP/CORP を返す `serve-coop.py` を使う。

- `system-prep-ok-stable3-redesign-control-r793.json`: desktop 8394 ms、OK transition 12431 ms、firstLow 1005 ms、inputToHid 60 ms、inputToX86IRQ 552 ms、entries 960、instantiates 7696 / 1082 ms、renderer 109.37%。
- `system-prep-ok-stable3-redesign-fork-r794-default.json`: desktop 8399 ms、OK transition 12403 ms、firstLow 1004 ms、inputToHid 56 ms、inputToX86IRQ 549 ms、entries 928、instantiates 7523 / 1058 ms、renderer 109.63%。default-off の translation-unit stats 追加は regression なし。ただし G2/G5 は 12.4s class のまま fail。
- `system-prep-ok-stable3-redesign-fork-r795-tu-stats.json`: `env_QEMU_WASM64_TRANSLATION_UNIT_STATS=1` で translation unit 集計を取得。OK transition 12465 ms、instantiates 7885 / 1071 ms。`inputToHid` はこの run だけ 1921 ms へ揺れたが、final transition は同じ 12.4s class。

r795 の `translationUnits` は、7885 unit、helper あり 7684、helper なし 201、wasm bytes 9617111、import bytes 160952、moduleMs 887.67、instanceMs 123.60。TB size は 0KiB bucket 4234、1KiB bucket 2883 が支配し、helper count は 1-5 imports の小 TB が大半。top helper は `helper_ldul_mmu` 3077、`helper_ldq_mmu` 2689、`helper_stq_mmu` 2164、`helper_stl_mmu` 2161、`cc_compute_c` 1992、`cc_compute_all` 1816。

追加結論: r793/r794 では input、HID、xHCI、x86 IRQ は 50-550 ms に収まる一方、display transition は x86 IRQ 後も約 12 秒かかる。translation unit 診断は「小さい TB を大量に instantiate している」ことを定量化したが、instantiate total は約 1.07 秒であり、12.4 秒残差の第一主因ではない。小 TB batching は必要条件に近いが、単独では G2/G5 を閉じない。次の本線は helper/MMU/cc-heavy TB をまたぐ superblock/cache 粒度、または translator/runtime の構造変更で、単体 TB の direct lowering や単純な module cache tuning ではない。

## 2026-05-22 追加実装メモ r796-r800

fork 側に default-off の superblock candidate probe を追加した。実行 path は変えず、`QEMU_WASM64_SUPERBLOCK_CANDIDATE_STATS=1` の時だけ hot transition から `trace_last_next_tb` chain を最大 `QEMU_WASM64_SUPERBLOCK_CANDIDATE_MAX_TBS` まで歩き、`wasmTb.superblockCandidates` に chain length、stop reason、import TB 数、unique helper 数、live instance / missing instance 数を集計する。r796 は短い測定 URL を使って QEMU が即 exit したため無効。r797 は probe 呼び出し前に残っていた `TRACE_STATS` 専用 return を直した後の初回だが、`hits<=4` の初期 transition まで拾って 699834 samples になったため、診断 overhead 込みの broad probe として扱う。その後、candidate probe は `hits >= minHits` の hot transition のみへ絞った。

- `system-prep-ok-stable3-redesign-fork-r798-superblock-hot-candidates.json`: minHits16 / maxTbs16 の hot-only probe。OK transition 12432 ms、inputToHid 61 ms、inputToX86IRQ 538 ms、entries 960、instantiates 7899 / 1061 ms。default path と同じ 12.4s class で、probe overhead は小さい。superblock samples は 72884、avg 3.12 TB、avg imports 4.35、avg unique helpers 2.69、maxTbs 16、maxUniqueHelpers 16。
- r798 の length 分布は 1 TB 44.4%、2 TB 16.0%、3 TB 14.2%、4 TB 6.4%、5 TB 以上 19.1%。55.6% は 2 TB 以上に伸びる一方、長い stable chain は少数。
- r798 の unique helper 分布は 0-4 unique helpers が 81.1%、5-8 が 13.8%、9-16 が 5.2%。import-free は 16.5% のみで、hot candidate の大半は helper import を持つが、unique helper set は小さい。
- `system-prep-ok-stable3-redesign-fork-r800-superblock-hot-candidates-totals.json`: totals 追加後の同 probe。samples 80032、totalTbs 246310、avg 3.08 TB、avg imports 4.19、avg unique helpers 2.66。candidate TB の 68.2% が import あり、65.5% が missing instance、34.5% が live instance。`WASM_TB_FLAG_TRACE_HELPER_BOUNDARY` は TB 数では 10.4%。
- r800 の stop reason は cold-chain 85.7%、cycle 12.9%、max-tbs 1.4%。maxTbs 到達は少ないため、固定長を大きくするだけの superblock cache ではなく、cold/missing successor をどう扱うかが中心になる。
- `system-prep-ok-stable3-redesign-fork-r799-default-after-superblock-probe.json`: current probe code default-off の smoke。OK transition 12372 ms、inputToHid 21 ms、inputToX86IRQ 496 ms、entries 960、instantiates 7798 / 1049 ms。`superblockCandidates` は null で、default-off regression は見えない。

追加結論: hot transition chain は平均 3 TB 程度で、2 TB 以上に伸びる候補は過半数ある。候補の 8 割以上は unique helper 4 以下なので、helper import union/remap を前提にした small superblock module は構成可能性がある。一方で candidate TB の約 65% は未 instantiate で、stop reason の 86% は cold-chain であるため、既存 instance だけを連続実行する設計はこれまで通り頭打ちになる。次の実装候補は、hot entry ごとに small unique-helper set の chain を選び、missing successor を bounded に含めて一つの fused/superblock module として作る方向。ただし cycle が 13% あるため、loop-aware な cut point と invalidation/correctness model が必要。

## 2026-05-22 追加実装メモ r801-r803

r800 の分布だけでは「候補として存在する chain」と「初回 fused/superblock module として実装しやすい chain」を分けられないため、fork 側に default-off の `QEMU_WASM64_SUPERBLOCK_PLAN_STATS` を追加した。これは candidate probe と同じ hot transition を入口にしつつ、`QEMU_WASM64_SUPERBLOCK_PLAN_MAX_TBS`、`MAX_UNIQUE_HELPERS`、`MAX_MISSING_TBS`、`MAX_IMPORTS`、`MAX_WASM_BYTES` を超える手前で cut し、`wasmTb.superblockPlans` に accepted length と stop reason を集計する。`length=0` は entry TB 自体が制約外、`length>=2` が fused module として意味のある候補。

- `system-prep-ok-stable3-redesign-fork-r801-default-after-plan-probe.json`: plan probe code default-off smoke。OK transition 12444 ms、inputToHid 62 ms、inputToX86IRQ 577 ms、entries 832、instantiates 7924 / 1092 ms。`superblockPlans` は null。r799 と同じ 12.4s class で default-off regression は見えない。
- `system-prep-ok-stable3-redesign-fork-r802-superblock-plan-conservative.json`: minHits16、maxTbs8、maxUnique4、maxMissing4、maxImports16、maxWasmBytes65536。OK transition 12396 ms。samples 70667、multi-TB 48.7%、single 46.3%、empty 5.0%、avg 2.08 TB、avg imports 2.11、avg unique helpers 1.68。stop reason は cold-chain 67.0%、unique-limit 15.6%、missing-limit 9.0%、cycle 7.4%、max-tbs 0.9%、import-limit 0.1%。length 2/3/4 がそれぞれ 16.0/13.6/13.5% で、5 TB 以上は合計 6.7%。
- `system-prep-ok-stable3-redesign-fork-r803-superblock-plan-loose.json`: minHits16、maxTbs8、maxUnique8、maxMissing8、maxImports32、maxWasmBytes65536。OK transition 12418 ms。samples 65863、multi-TB 51.3%、single 47.3%、empty 1.4%、avg 2.67 TB、avg imports 3.22、avg unique helpers 2.32。stop reason は cold-chain 78.1%、max-tbs 8.4%、cycle 8.0%、unique-limit 5.4%。length 8 が 10.4% まで増えるが、multi-TB 比率の増分は conservative から 2.6 points に留まる。

追加結論: 制約を緩めても multi-TB 候補率は大きく増えず、module complexity と max-tbs 到達が増える。初回の実装線は conservative 条件、つまり maxTbs8 / unique helpers 4 / missing TB 4 / imports 16 程度から始めるのが妥当。ここで 2-4 TB の short superblock を作れるかを検証し、効果がある場合だけ unique/missing 上限を広げる。最初から long chain / unique8+ を狙うと、cold-chain と cycle cut の処理、helper import remap、missing TB compile policy の複雑さが先に増える。

## 2026-05-22 追加実装メモ r804

runtime 実装前の `scripts/qemu-wasm64/wasm-fuse-prototype.mjs` を、helper import union/remap まで拡張した。従来は TB ごとの helper import を複製して call index を張り替えるだけだったが、`dedupeHelpers` mode では同じ helper/signature を 1 つの import slot に畳み、各 TB 本体の `call` index を共有 slot へ remap する。実 runtime では key を Wasm import 名ではなく helper pointer + signature にする必要があるが、binary rewrite の形は同じである。

`node scripts/qemu-wasm64/wasm-fuse-prototype.mjs` は `{"ok":true,"fusedBytes":128,"transitionFusedBytes":144,"unionFusedBytes":132,"unionHelperImports":2,"unionDedupedHelperImports":2,"result":17,"transitionResult":18,"stoppedResult":9,"unionResult":12}` を返した。2 TB x 2 helper の synthetic module で、helper imports 4 本を 2 本へ畳み、両 TB から共有 helper が呼ばれることを実行結果で確認した。

`WASM_FUSE_BENCH=100` の synthetic benchmark では、count2/8/32 の fused module が compile/instantiate と call の両方で many small modules より小さい。これは実 workload の勝利証明ではないが、r802 conservative plan の `totalImports=148874`、`totalUniqueHelpers=118775` から見える約 20% の import slot 削減を、実際の module rewrite で使えることを示す。

追加結論: 次の runtime 実装で必要な binary rewrite 部品は、少なくとも synthetic helper-call module では成立した。残る実装上の未解決点は、実 TB module の type section / body local decl / helper signature を壊さずに複数 body を取り込むこと、expected next TB pointer を wasm64 memory64 の pointer 幅で比較すること、fused module の lifetime を TB invalidation と instance GC に結びつけること。したがって次は fork 側で default-off の build-only superblock cache、つまり conservative plan で選んだ 2-4 TB chain から fused module bytes を生成して `WebAssembly.validate` / compile まで行い、まだ実行には使わず validation rate と build cost を測る。

## 2026-05-22 追加実装メモ r805-r814

fork 側に default-off の build-only superblock cache probe を追加した。実行 path にはまだ接続せず、hot transition から conservative 条件で選んだ chain を JS 側へ渡し、実 TB の Wasm module を 1 module に結合して `WebAssembly.validate` と `new WebAssembly.Module` まで行う。入口 flag は `QEMU_WASM64_SUPERBLOCK_BUILD_STATS=1`、build 対象上限は `QEMU_WASM64_SUPERBLOCK_BUILD_MAX_TBS`、attempt 上限は `QEMU_WASM64_SUPERBLOCK_BUILD_MAX_ATTEMPTS`。通常 path への影響を抑えるため、trace/candidate/plan/build の transition metadata 有効判定は cached predicate にまとめた。

初回 r809/r811 では parse は成功したが全 attempt が validate fail になった。失敗理由は `Invalid global index` で、実 TB module が global section を使う一方、最初の fused module builder が globals を落としていたためだった。r812 で global section を module ごとにコピーし、body 内の `global.get` / `global.set` index を module offset で remap したところ、build-only validate/compile は通るようになった。

- `system-prep-ok-stable3-redesign-fork-r808-default-build-probe-cached-predicate.json`: default-off smoke。desktop 7369 ms、OK transition 12403 ms、firstLow 1004 ms、inputToHid 56 ms、inputToX86IRQ 553 ms、entries 863、instantiates 7945 / 1101.84 ms、`superblockBuilds=null`。
- `system-prep-ok-stable3-redesign-fork-r811-superblock-build4-error-retained.json`: maxAttempts4。4/4 validate fail、代表 error は `Invalid global index: 14`。この結果で global section/remap が必須と確定した。
- `system-prep-ok-stable3-redesign-fork-r812-superblock-build4-globals.json`: global remap 後の maxAttempts4。4/4 validate OK、4/4 compile OK、cache hit 25、validate 合計 0.41 ms、compile 合計 0.42 ms。
- `system-prep-ok-stable3-redesign-fork-r813-superblock-build64-globals.json`: maxAttempts64。64/64 validate OK、64/64 compile OK、parse/validate/compile fail 0、cache hit 632、validate 合計 7.78 ms、compile 合計 8.94 ms、fusedBytes 合計 160521、maxFusedBytes 5434。length 別 compile OK は 2 TB 22、3 TB 16、4 TB 26。
- `system-prep-ok-stable3-redesign-fork-r814-default-after-build-globals.json`: 最終 default-off smoke。desktop 7364 ms、OK transition 12370 ms、firstLow 1004 ms、inputToHid 57 ms、inputToX86IRQ 523 ms、entries 927、instantiates 7931 / 1042.08 ms、`superblockBuilds=null`。

追加結論: conservative short superblock の実 TB binary rewrite は、少なくとも 2-4 TB / unique helpers 4 / missing 4 / imports 16 / bytes 65536 の範囲では validate/compile 可能になった。build-only probe 有効時の OK transition は 18s 級まで伸びるが、これは全候補の stats 記録と build diagnostics を同時に走らせているためで、実行 path の改善値ではない。次の実装焦点は、build 済み module を invalidation と lifetime に結び、entry TB から lookup できる形で保持したうえで、dispatcher 実行を少数 candidate に限定して試すこと。

## 2026-05-22 追加実装メモ r815-r817

r814 までは複数 TB の body を同じ module に同梱しつつ export は先頭 TB の `start` のままだったため、「結合 module が validate/compile できる」ことは確認できたが、superblock 実行形状そのものはまだ検証していなかった。r815-r817 では build-only fused module の export を dispatcher に変更した。dispatcher は `start(ctx)` として export され、各 TB の内部関数を順に call し、各 call 後に `ctx.tb_ptr` を offset 0 から `i64.load` して期待 next TB pointer と比較する。一致しない場合は直前 TB の戻り値を返し、一致した場合だけ次 TB へ進む。まだ実行 path には接続していない。

- `system-prep-ok-stable3-redesign-fork-r815-default-dispatcher-build-probe.json`: dispatcher build code の default-off smoke。`superblockBuilds=null`。この run は OK transition 15916 ms へ揺れたが、inputToHid 56 ms / inputToX86IRQ 591 ms で入力配送は速く、default-off 判定には repeat が必要な値。
- `system-prep-ok-stable3-redesign-fork-r816-superblock-dispatcher-build64.json`: dispatcher 形状の build-only probe。maxAttempts64、64/64 validate OK、64/64 compile OK、parse/validate/compile fail 0、cache hit 604、validate 合計 9.57 ms、compile 合計 10.12 ms、fusedBytes 合計 164453、maxFusedBytes 5517。length 別 compile OK は 2 TB 22、3 TB 16、4 TB 26。
- `system-prep-ok-stable3-redesign-fork-r817-default-after-dispatcher-build-repeat.json`: default-off repeat。desktop 7361 ms、OK transition 12386 ms、firstLow 1003 ms、inputToHid 58 ms、inputToX86IRQ 533 ms、entries 959、instantiates 7932 / 1093.69 ms、`superblockBuilds=null`。

追加結論: 実行予定に近い dispatcher module 形状でも、conservative 2-4 TB chain は validate/compile 可能だった。次の危険点は module 生成ではなく実行接続に移った。実行接続時には、helper import object を fused import order に合わせて作ること、dispatcher function pointer を entry TB に紐づけること、TB invalidation / instance GC で superblock cache を破棄すること、まず maxAttempts ではなく少数 hot candidate だけに限定して wall time を見ることが必要。

## 2026-05-22 追加実装メモ r818-r825

r818-r820 では dispatcher 形状の fused module を instantiate まで進めた。JS 側で fused import order に合わせた helper import object を作り、`WebAssembly.Instance` の `exports.start` を Emscripten function table へ `addFunction(..., 'ii')` で登録する。入口 flag は `QEMU_WASM64_SUPERBLOCK_BUILD_INSTANTIATE=1`。r818 は helper import key の生成中に block scope 外の `helperPtr` を参照していたため、31/32 attempt が parse fail になった。`helperPtr` を外側へ出した r819 では 32/32 compile OK、32/32 instantiate OK、cache hit 233 まで通った。r820 の default-off smoke は `superblockBuilds=null` で OK transition 12487 ms、inputToHid 62 ms、inputToX86IRQ 586 ms だった。

r821-r825 では opt-in の最小 superblock execution path を追加した。`QEMU_WASM64_SUPERBLOCK_EXEC=1` の時だけ C 側 main loop が entry TB の superblock cache を lookup/build し、取得した dispatcher function pointer を呼ぶ。実行上限は `QEMU_WASM64_SUPERBLOCK_EXEC_MAX_CALLS`、default 64。実行 stats は `wasmTb.superblockExec` へ分離した。r822 は 8 calls / 21 TB まで進んだが、transition が x86 interrupt 前の 1004 ms で検出される危険な結果になった。原因は dispatcher が 2 TB 目以降の呼び出し前に `ctx.do_init=1` を立てていなかったことで、single-TB 実行時の初期化契約を壊していた。あわせて call-limit stats が 634k samples まで増える診断 spam も見えたため、後続で `do_init` store と call-limit の sparse reporting を入れた。

- `system-prep-ok-stable3-redesign-fork-r818-superblock-dispatcher-instantiate32.json`: instantiate 初回。OK transition 20350 ms、32 attempt 中 compile/instantiate OK は 1、parse fail 31。代表 error は `helperPtr is not defined`。
- `system-prep-ok-stable3-redesign-fork-r819-superblock-dispatcher-instantiate32-fix.json`: scoping fix 後。32/32 compile OK、32/32 instantiate OK、instantiate fail 0、cache hit 233。OK transition は 19273 ms で、これは build/diagnostic 有効時の値として扱う。
- `system-prep-ok-stable3-redesign-fork-r820-default-after-dispatcher-instantiate.json`: instantiate code 後の default-off smoke。desktop 7373 ms、OK transition 12487 ms、inputToHid 62 ms、inputToX86IRQ 586 ms、entries 959、instantiates 7702 / 1060.47 ms、superblock stats は null。
- `system-prep-ok-stable3-redesign-fork-r821-default-after-superblock-exec-code.json`: exec 接続 code 後の default-off smoke。desktop 7359 ms、OK transition 12393 ms、inputToHid 57 ms、inputToX86IRQ 534 ms、entries 863、instantiates 7934 / 1060.45 ms、superblock stats は null。
- `system-prep-ok-stable3-redesign-fork-r822-superblock-exec8.json`: `SUPERBLOCK_EXEC=1` / maxCalls8 の初回。32/32 compile+instantiate OK、exec は 8 calls / 21 TB。ただし transition 1004 ms、hostToX86IRQ null、`transitionAfterX86Interrupt=false` で unsafe。`do_init` 未設定の実行バグとして無効扱い。
- `system-prep-ok-stable3-redesign-fork-r823-superblock-dispatcher-instantiate16-doinit.json`: dispatcher の `ctx.do_init` store 追加後の instantiate probe。16/16 compile OK、16/16 instantiate OK、fail 0、cache hit 78。
- `system-prep-ok-stable3-redesign-fork-r824-superblock-exec8-doinit.json`: `do_init` 修正後の exec8。32/32 compile+instantiate OK、exec は 8 calls / 25 TB、長さ 3 が 7 回、長さ 4 が 1 回。transition は 19219 ms、inputToHid 24 ms、inputToX86IRQ 524 ms、`transitionAfterX86Interrupt=true` / `transitionBeforeX86Interrupt=false` で ordering は安全になったが、wall time は default 12.4s から悪化した。
- `system-prep-ok-stable3-redesign-fork-r825-default-after-doinit.json`: `do_init` 修正後の default-off repeat。desktop 7376 ms、OK transition 12397 ms、firstLow 1004 ms、inputToHid 60 ms、inputToX86IRQ 562 ms、entries 959、instantiates 7614 / 1029.99 ms、`superblockBuilds=null`、`superblockExec=null`。

追加結論: fused dispatcher は実 TB module から validate/compile/instantiate でき、少数回なら実行 path に接続して 2-4 TB を連続実行できるところまで来た。ただし現状の opt-in 実行は性能改善ではなく、build/lookup/diagnostic と candidate selection の粗さで 19s 級へ悪化する。r822 の `do_init` バグは修正済みで、r824/r825 により correctness ordering と default-off safety は最低限確認できた。次の焦点は、実行そのものよりも「いつ build するか」「cache hit 済み entry だけをどう少数実行するか」「not-hot/no-func 診断をどこまで削るか」である。性能判定へ進むには、dispatch 中の build を避ける cache-only/prewarm phase、post-x86 または post-input 以降の gating、invalidation/GC 連動の cache 破棄を入れたうえで、default-off と opt-in を repeat する必要がある。

## 2026-05-22 追加実装メモ r826-r832

r824 の 19s 級悪化を分解するため、fork 側に `QEMU_WASM64_SUPERBLOCK_EXEC_CACHE_ONLY=1` を追加した。通常の transition sampling 側はこれまで通り superblock module を build/instantiate して prewarm し、dispatch 側は cache hit 済みの fused dispatcher だけを lookup して呼ぶ。lookup-only 時は cache key を TB pointer / wasm size から作るだけにし、cache miss では Wasm parse/compile を行わない。あわせて `not-hot` / `no-func` / `too-short` の exec stats を sparse reporting にし、`QEMU_WASM64_SUPERBLOCK_EXEC_MIN_TBS` で実行する chain length の下限を指定できるようにした。最初の minTbs filter は JS lookup 後に判定していたため r829 で lookup/cache hit が膨らみ、r830 では C 側 chain scan 後、JS へ渡す前に短い chain を落とす prefilter へ直した。

- `system-prep-ok-stable3-redesign-fork-r826-default-after-exec-cacheonly-code.json`: cache-only code 後の default-off smoke。desktop 7358 ms、OK transition 12404 ms、firstLow 1004 ms、entries 927、instantiates 7868 / 1027.70 ms、`superblockBuilds=null`、`superblockExec=null`。inputToHid/inputToX86 は 1872 ms へ揺れたが、final transition は 12.4s class。
- `system-prep-ok-stable3-redesign-fork-r827-superblock-exec8-cacheonly.json`: exec8 cache-only。OK transition 12376 ms、inputToHid 21 ms、inputToX86IRQ 449 ms。32/32 compile+instantiate OK、cacheHits 119、lookupMisses 268。exec は 8 calls / 17 TB、stats samples 59。r824 の 19.2s 悪化は消え、ordering も x86 IRQ 後。
- `system-prep-ok-stable3-redesign-fork-r828-superblock-exec64-cacheonly.json`: exec64 cache-only。64 calls / 152 TB まで増えたが、OK transition は 13504 ms へ悪化。length 2 が 44 calls と支配的で、短い chain の call/lookup overhead が勝っていない。
- `system-prep-ok-stable3-redesign-fork-r829-superblock-exec64-cacheonly-min3.json`: minTbs3 初回。64 calls / 216 TB だが、filter が JS lookup 後だったため cacheHits 10649、lookupMisses 29489 へ膨らみ、OK transition 14709 ms へ悪化。
- `system-prep-ok-stable3-redesign-fork-r830-superblock-exec64-cacheonly-min3-cprefilter.json`: C prefilter 後の minTbs3。64 calls / 209 TB、OK transition 12408 ms、inputToHid 26 ms、inputToX86IRQ 501 ms。悪化は消えたが、G2/G5 を縮める効果も出ていない。
- `system-prep-ok-stable3-redesign-fork-r831-superblock-exec64-cacheonly-min4-cprefilter.json`: minTbs4。64 calls / 256 TB、length 4 のみ called 64 だが OK transition 14675 ms へ悪化。長い候補だけに絞っても現 selector では改善しない。
- `system-prep-ok-stable3-redesign-fork-r832-default-after-cacheonly-minfilter.json`: final default-off repeat。desktop 7377 ms、OK transition 12423 ms、firstLow 1004 ms、inputToHid 59 ms、inputToX86IRQ 560 ms、entries 959、instantiates 7686 / 1046.26 ms、`superblockBuilds=null`、`superblockExec=null`。

追加結論: cache-only dispatch と C-side min-length prefilter により、superblock execution の「build を dispatch hot path で行う」問題と診断 spam は分離できた。これは r824 の大幅悪化を r827/r830 で 12.4s class へ戻す改善で、実行 path の安全な評価土台にはなる。一方、現 chain selector は length 2-4 の短い dispatcher call を増やすだけで、64 calls / 200 TB 前後まで実行しても OK transition を縮めない。minTbs4 はむしろ悪化するため、次の本線は length 閾値ではなく、lookup miss の多い entry を避ける admission、prewarm 済み hot entry のみの dispatch、または TB 境界を超えるだけでなく helper/MMU/cc-heavy path の実行密度そのものを上げる selector である。現時点では superblock dispatcher の実行基盤は成立したが、性能改善候補としては未達で、G2/G5 は引き続き fail。

## 2026-05-22 追加実装メモ r833-r836

r830 でも dispatch 側が JS cache lookup を行っていたため、prewarm 時に `wasm64_superblock_build_probe` が返す fused dispatcher function pointer を `WasmTBHeader` に保持するようにした。`QEMU_WASM64_SUPERBLOCK_EXEC_CACHE_ONLY=1` の dispatch は `header->superblock_func` と `header->superblock_chain_len` だけを見て呼び出し、cache miss 時の JS 呼び出しを完全に避ける。`trace_last_next_tb` が別の TB へ変わった時は header cache を破棄する。これは opt-in superblock 実験用の metadata で、default-off では呼ばれない。

- `system-prep-ok-stable3-redesign-fork-r833-default-after-header-superblock-cache.json`: header cache code 後の default-off smoke。desktop 7372 ms、OK transition 12411 ms、firstLow 1005 ms、inputToHid 61 ms、inputToX86IRQ 550 ms、entries 927、instantiates 7886 / 1069.35 ms、`superblockBuilds=null`、`superblockExec=null`。
- `system-prep-ok-stable3-redesign-fork-r834-superblock-exec64-cacheonly-min3-headercache.json`: header cache 版 exec64/min3。OK transition 12387 ms、inputToHid 25 ms、inputToX86IRQ 473 ms、entries 895。build は 32/32 compile+instantiate OK、cacheHits 159。exec は 64 calls / 209 TB、length 3 が 47、length 4 が 17。r830 と同じ実行量で JS lookup は消え、12.4s class に収まったが短縮はない。
- `system-prep-ok-stable3-redesign-fork-r835-superblock-exec256-cacheonly-min3-headercache.json`: calls 上限 256、attempts64。256 calls / 874 TB まで増えたが、OK transition 14720 ms、entries 1151 へ悪化。length 3 が 150、length 4 が 106。
- `system-prep-ok-stable3-redesign-fork-r836-superblock-exec64-cacheonly-min4-headercache.json`: header cache 版 min4。64 calls / 256 TB、全 called length 4 だが OK transition 14766 ms へ悪化。min4 悪化は JS lookup 由来ではなく、現 selector / dispatcher 実行形状そのものの問題。

追加結論: header cache により、cache-only dispatch は JS lookup なしの C-side admission まで薄くできた。これで 64 calls / 209 TB の範囲では default 12.4s class へ戻せるが、calls を 256 へ増やす、または length 4 だけに絞ると 14.7s 級へ悪化する。したがって「短い TB を 3-4 本まとめる」だけでは G2/G5 を閉じない。次の候補は、同じ dispatcher 基盤のまま call 数を増やすことではなく、entry admission を prewarm 成功 TB に限定しつつ、どの helper/MMU/cc-heavy chain が実際に post-click residual を支配しているかを特定する stats を追加し、selector を length ではなく cost/semantic weight で選ぶ方向である。

## 2026-05-22 追加実装メモ r837-r841

length selector が効かないため、`QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS=1` を追加して build/prewarm 候補を helper class / helper name / helper chain key で集計した。これは opt-in の JS-side stats だけで、default-off path では動かない。集計は `wasmTb.superblockBuilds.helperWeights` に入り、class は `mmu` / `cc` / `simd` / mixed で分類する。さらに selector の最小実験として C-side admission に `QEMU_WASM64_SUPERBLOCK_REQUIRE_MMU=1` と `QEMU_WASM64_SUPERBLOCK_REQUIRE_LDQ_MMU=1` を追加した。これは chain 内の import helper 名を C 側で見て、MMU helper または `helper_ldq_mmu` を含まない chain を JS build/dispatch へ渡さない opt-in filter である。

- `system-prep-ok-stable3-redesign-fork-r837-default-after-helper-weight-stats.json`: helper-weight code 後の default-off smoke。`superblockBuilds=null` / `superblockExec=null` だが OK transition は 14632 ms の外れ値。inputToHid 60 ms、inputToX86IRQ 561 ms。
- `system-prep-ok-stable3-redesign-fork-r838-superblock-helper-weight-build64.json`: helper-weight build64 診断。64/64 compile OK、parse/validate/compile fail 0、cacheHits 216。OK transition は 13550 ms。class 分布は `mmu` 9422 samples が支配的で、`mmu+cc` 991、`none` 588、`cc` 67。top helper は `helper_ldq_mmu` 6406、`helper_ldul_mmu` 5198、`helper_stq_mmu` 4484、`helper_ldub_mmu` 3148、`helper_stl_mmu` 2600。top chain は `helper_ldul_mmu|helper_stl_mmu` 1111、`helper_ldq_mmu` 1105、`helper_ldq_mmu|helper_ldul_mmu` 833、`helper_ldul_mmu` 654、`helper_ldq_mmu|helper_stq_mmu` 636。
- `system-prep-ok-stable3-redesign-fork-r839-default-after-helper-weight-repeat.json`: default-off repeat。desktop 7364 ms、OK transition 12370 ms、inputToHid 57 ms、inputToX86IRQ 539 ms、entries 954、instantiates 7993 / 1050.11 ms、superblock stats null。r837 は外れ値として扱う。
- `system-prep-ok-stable3-redesign-fork-r840-superblock-exec64-cacheonly-min3-ldqfilter.json`: `REQUIRE_LDQ_MMU=1`、exec64 cache-only min3。64 calls / 217 TB、length 3 が 39、length 4 が 25。build は 64/64 compile+instantiate OK、cacheHits 364。OK transition は 15771 ms へ悪化。
- `system-prep-ok-stable3-redesign-fork-r841-default-after-helper-filter.json`: final default-off repeat。desktop 7362 ms、OK transition 12392 ms、inputToHid 57 ms、inputToX86IRQ 535 ms、entries 1055、instantiates 7817 / 1031.00 ms、`superblockBuilds=null`、`superblockExec=null`。

追加結論: post-click 候補は MMU load/store helper が圧倒的に支配しており、cc/simd は主因ではない。ただし `helper_ldq_mmu` を含む chain だけを呼んでも 15.8s へ悪化したため、単純な helper-name filter も G2/G5 の解ではない。MMU helper が多いこと自体は selector の方向性を示すが、3-4 TB dispatcher で MMU helper 呼び出しを連結するだけでは境界/host-call コストを消せない。次の再設計候補は、MMU helper を跨ぐ superblock ではなく、MMU helper 呼び出しそのものを減らす/融合する方向、つまり hot MMU access path の inline fast path、page/TLB lookup の Wasm-side fast path、または helper boundary を残さない larger translation unit である。
## 2026-05-22 追加実測メモ r842

r837-r841 の helper-weight は superblock build/prewarm 候補の import 分布であり、実行時に slow helper が呼ばれた回数そのものではない。コード側も確認したところ、`tcg/wasm64/tcg-target.c.inc` の qemu_ld/st は既に `prepare_host_addr_wasm()` による TLB hit fast path を持ち、`helper_ld*_mmu` / `helper_st*_mmu` import は主に miss/slow path 用である。したがって r838 の「候補 import は MMU-heavy」という結果だけで、MMU helper 実呼び出しが支配的だとは読めない。

- `system-prep-ok-stable3-redesign-fork-r842-helperstats-current.json`: 現行 fork / default path に `QEMU_WASM64_HELPER_STATS=1` を付けた実 helper-call 測定。desktop 7371 ms、OK transition 15794 ms、inputToHid 64 ms、inputToX86IRQ 618 ms、entries 1119、instantiates 8427 / 1233.91 ms。helper stats の overhead はあるが ordering は正常。total helper calls は 12,411,070。分類は simd 11,888,406 (95.79%)、cc 375,404 (3.02%)、mmu 58,356 (0.47%)、control 58,413 (0.47%)、other 30,491 (0.25%)。top は `gvec_mul16` 2,029,134、`punpcklbw_xmm` 1,972,769、`pshuflw_xmm` 1,709,710、`pshufhw_xmm` 1,697,437、`punpckhbw_xmm` 1,645,506、`gvec_usadd8` 1,636,161、`packuswb_xmm` 842,587。MMU は `helper_ldq_mmu` 34,238、`helper_ldul_mmu` 11,816、`helper_stq_mmu` 4,942 程度に留まる。

追加結論: r838 の helperWeights は「候補 chain に slow-path MMU import が含まれやすい」ことを示すが、r842 の実 call 数では current default path の helper traffic は依然として XMM/GVEC が支配的で、MMU slow helper call は 0.5% 未満である。次の再設計は、MMU helper だけを削る方向へ即進むのではなく、(1) import-weight と call-weight を分けた selector、(2) qemu_ld/st fast path の TLB hit/miss 計測、(3) XMM/GVEC helper を単体 TB で膨らませずに扱う compact lowering または semantic superblock、の順で絞るべきである。

## 2026-05-22 追加実装メモ r843-r844

fork 側に default-off の `QEMU_WASM64_QEMU_LDST_STATS=1` 診断を追加した。`tcg/wasm64/tcg-target.c.inc` の qemu_ld/st fast path に、生成 Wasm 内で `ldHit` / `ldMiss` / `stHit` / `stMiss` の C メモリカウンタを増やす命令を opt-in 時だけ埋め込む。`tcg/wasm64.c` は Wasm TB 実行後に `wasmTb.qemuLdst` へ同期する。default-off では codegen も runtime stats sync も動かない。

- `system-prep-ok-stable3-redesign-fork-r843-default-after-ldststats-code.json`: ldst stats code 後の default-off smoke。desktop 8388 ms、OK transition 12418 ms、inputToHid 69 ms、inputToX86IRQ 586 ms、entries 927、schedules 32、instantiates 7653 / 1051.74 ms、`qemuLdst=null`、superblock stats null。default-off regression は見えない。
- `system-prep-ok-stable3-redesign-fork-r844-qemu-ldst-stats.json`: `QEMU_WASM64_QEMU_LDST_STATS=1`。desktop 7362 ms、OK transition 14710 ms、entries 1151、schedules 39、instantiates 8224 / 1138.17 ms。diagnostic overhead と input delivery の揺れはあるが、`qemuLdst` は ldHit 12,951,670、ldMiss 58,558、stHit 6,613,292、stMiss 8,668、total 19,632,188、ld hit 99.55%、st hit 99.87%、overall hit 99.66% を示した。

追加結論: qemu_ld/st の Wasm-side TLB fast path は post-click workload でほぼ効いている。r842 の MMU helper 実 call が少なかった理由とも一致する。したがって G2/G5 の次の主戦場は MMU slow helper の削減ではなく、依然として実 helper call volume の大半を占める XMM/GVEC 系を、単体 TB を膨張させずに扱う compact lowering / semantic superblock / vector helper boundary fusion へ戻すことである。MMU 方向は fast path hit/miss stats を持ったまま、miss が多い局所 workload が出た場合の二次候補として残す。

## 2026-05-22 追加測定メモ r845-r848

r842-r844 の結論を受け、最新 fork artifact 上で既存の XMM/GVEC direct-lowering opt-in を再測した。現行実装では `QEMU_WASM64_INLINE_GVEC_OPS=1` が `gvec_mul16` / `gvec_usadd8` を、`QEMU_WASM64_INLINE_XMM_SIMD=1` が `packuswb_xmm` / `punpck*` / `pshuf*` 系を生成 Wasm 内の SIMD/compact lowering へ置き換える。

- `system-prep-ok-stable3-redesign-fork-r845-inline-gvec-current.json`: `INLINE_GVEC_OPS=1`。desktop 8380 ms、OK transition 12399 ms、inputToHid 62 ms、inputToX86IRQ 558 ms、entries 981、instantiates 7764 / 1105.16 ms。標準 r843 と同等で短縮なし。
- `system-prep-ok-stable3-redesign-fork-r846-inline-xmm-current.json`: `INLINE_XMM_SIMD=1`。desktop 7365 ms、OK transition 12418 ms、inputToHid 59 ms、inputToX86IRQ 546 ms、entries 987、instantiates 8163 / 1094.26 ms。標準同等。
- `system-prep-ok-stable3-redesign-fork-r847-inline-xmm-gvec-current.json`: XMM+GVEC 併用。desktop 7361 ms、OK transition 12404 ms、inputToHid 56 ms、inputToX86IRQ 553 ms、entries 959、instantiates 7890 / 1068.16 ms。標準同等。
- `system-prep-ok-stable3-redesign-fork-r848-inline-xmm-gvec-helperstats-current.json`: XMM+GVEC 併用に `QEMU_WASM64_HELPER_STATS=1`。desktop 7362 ms、OK transition 12388 ms、entries 927、instantiates 7894 / 1061.43 ms。total helper calls は r842 の 12,411,070 から 575,397 へ減り、top は `cc_compute_all` 164,565、`cc_compute_c` 141,822、`helper_ldq_mmu` 30,734、`write_crN` 25,966、`cc_compute_nz` 23,395、`gvec_usadd16` 22,964、`comiss` 22,350、`mulss` 18,625 へ移った。

追加結論: 現行の compact XMM/GVEC direct-lowering は実際に helper call 数を約 95% 削減できるが、wall time は 12.4s 級から動かない。したがって「helper call を消す」だけでは G2/G5 の残差を説明できない。次の再設計は、vector helper の個別 direct-lowering を増やすのではなく、helper call 削減後も残る TB entry/schedule/translation-unit 粒度と、post-click の guest progress cadence を同時に変える semantic superblock または larger translation unit へ寄せる必要がある。

## 2026-05-22 追加測定メモ r849-r851

r848 の結果を受け、XMM/GVEC direct-lowering を有効にした状態で superblock build/prewarm 候補と cache-only 実行を再測した。目的は、vector helper traffic を約 95% 消した後なら既存の short superblock dispatcher が効くかを確認すること。

- `system-prep-ok-stable3-redesign-fork-r849-inline-xmm-gvec-superblock-build-helperweights.json`: XMM+GVEC + `SUPERBLOCK_BUILD_STATS=1` / `BUILD_INSTANTIATE=1` / `BUILD_HELPER_STATS=1` / attempts64。desktop 7363 ms、OK transition 12384 ms、inputToHid 59 ms、inputToX86IRQ 582 ms、entries 895、schedules 31、instantiates 7622 / 1056.35 ms。superblock build は candidates 19860、attempted 64、cacheHits 210、64/64 compile+instantiate OK、compile 8.92 ms、instantiate 1.87 ms。helper class は `mmu` 7639 samples、`mmu+cc` 820、`none` 517、`cc` 57。top helper は `helper_ldq_mmu` 4864、`helper_ldul_mmu` 4555、`helper_stq_mmu` 3513、`helper_ldub_mmu` 2488、`helper_stl_mmu` 2286。
- `system-prep-ok-stable3-redesign-fork-r850-inline-xmm-gvec-superblock-exec64-min3.json`: XMM+GVEC + cache-only exec64/min3。64 calls / 224 TB、length 3 が 32、length 4 が 32。build は 64/64 compile+instantiate OK、cacheHits 303。OK transition は 13577 ms だが、inputToHid/inputToX86IRQ が 1874 ms の入力配送外れ値。
- `system-prep-ok-stable3-redesign-fork-r851-inline-xmm-gvec-superblock-exec64-min3-repeat.json`: r850 repeat。desktop 7358 ms、OK transition 12372 ms、inputToHid 23 ms、inputToX86IRQ 449 ms、entries 1055、schedules 36。build は candidates 22972、attempted 64、cacheHits 275、64/64 compile+instantiate OK。exec は 64 calls / 226 TB、length 3 が 30、length 4 が 34、`not-hot` 252、`no-func` 64。

追加結論: XMM/GVEC helper call を大幅に消しても、superblock build/prewarm 候補の import 分布は MMU-heavy のまま残る。一方で r851 の cache-only exec64/min3 は 64 calls / 226 TB を安全に実行しても 12.37s 級で、r847 の XMM+GVEC 単体 12.40s から短縮しない。これで「helper call 削減後に short TB dispatcher を足せば効く」という仮説も弱い。次は現 dispatcher に selector を足し続けるより、TB 境界をまたぐだけでなく helper/ldst/cc の意味を保った semantic superblock、または larger translation unit で guest progress cadence 自体を変える実装へ移るべきである。

## 2026-05-22 追加実装メモ r852-r856

r850-r851 の `superblockExec.totalTbs` は予定 chain 長の合計であり、dispatcher 内の guard で途中 return した場合でも実到達TB数を直接示さない。そのため fork 側に default-off 診断として `WasmContext.superblock_run_tbs` を追加し、動的 superblock dispatcher が各 TB body の呼び出し完了後に i32 counter を増やすようにした。`wasmTb.superblockExec` には従来の planned `totalTbs` に加えて `totalActualTbs`、sample ごとの `actualTbs`、`byActualLength` を記録する。通常 single-TB path と superblock flag off ではこのカウンタは使わない。build は `qemu-system-x86_64.js` まで通り、served Wasm は 43,914,391 bytes になった。

- `system-prep-ok-stable3-redesign-fork-r852-default-after-superblock-actualtbs-code.json`: actualTbs code 後の default-off smoke。desktop 8380 ms、OK transition 13602 ms、inputToHid 59 ms、inputToX86IRQ 583 ms、entries 1023、schedules 35、instantiates 7997 / 1175.05 ms、superblock stats null。
- `system-prep-ok-stable3-redesign-fork-r854-default-after-superblock-actualtbs-code-repeat.json`: default-off repeat。desktop 7363 ms、OK transition 10135 ms、inputToHid/inputToX86IRQ 1888 ms、entries 511、schedules 19、instantiates 7170 / 938.07 ms、superblock stats null。入力配送が遅い外れ値を含むため性能改善とは扱わない。
- `system-prep-ok-stable3-redesign-fork-r856-default-after-superblock-actualtbs-code-repeat2.json`: default-off repeat2。desktop 7360 ms、OK transition 15795 ms、inputToHid 57 ms、inputToX86IRQ 552 ms、entries 1343、schedules 45、instantiates 8883 / 1304.54 ms、superblock stats null。r852/r854/r856 は 10.1-15.8s に散り、default-off の実行pathは動くがこの3本だけでは性能判定に使わない。
- `system-prep-ok-stable3-redesign-fork-r853-inline-xmm-gvec-superblock-exec64-min3-actualtbs.json`: XMM+GVEC + cache-only exec64/min3。desktop 7368 ms、OK transition 14660 ms、inputToHid 22 ms、inputToX86IRQ 515 ms。build は 64/64 compile+instantiate OK、cacheHits 308。exec は 64 calls、planned 225 TB、actual 223 TB。actual length は 4 が 32 calls、3 が 31 calls、2 が 1 call。
- `system-prep-ok-stable3-redesign-fork-r855-inline-xmm-gvec-superblock-exec64-min3-actualtbs-repeat.json`: r853 repeat。desktop 7356 ms、OK transition 12370 ms、inputToHid 24 ms、inputToX86IRQ 461 ms、entries 959、schedules 33。build は 64/64 compile+instantiate OK、cacheHits 270。exec は 64 calls、planned 225 TB、actual 223 TB。actual length は 4 が 32 calls、3 が 31 calls、2 が 1 call。

追加結論: r851 までの `64 calls / 約225 TB` はほぼ実到達TB数でも正しかった。つまり short superblock が効かない理由は、dispatcher guard の途中 return で実際にはほとんど進んでいないことではない。3-4 TB body を個別 `start(ctx)` 関数として順に呼び、TBごとに ctx/do_init/global state 境界を踏む形が、guest progress cadence を変えるだけの効果を持っていない。次の根本変更は「もっと正確に短いchainを選ぶ」ではなく、TB body 間の関数境界と do_init 再初期化を消せる semantic superblock、または translator からより大きい単位を生成する larger translation unit に置く。

## 2026-05-22 追加実装メモ r857-r862

r852-r856 の結論を受け、現 dispatcher 形状で残っている per-TB `ctx.do_init` 再初期化を一段だけ削る prototype を入れた。新しい opt-in は `QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT=1`。有効時は superblock dispatcher が入口で `ctx.do_init = 0` にし、各 TB body 呼び出し前に fused module 内の対象 TB module の `BLOCK_IDX` global を直接 0 に戻す。guard mismatch や最後の return 前には `ctx.do_init = 1` を復元する。cache key と stats sample には `directBlockInit` を含め、通常 single-TB path と flag off では動かない。build は `qemu-system-x86_64.js` まで通り、served Wasm は 43,915,670 bytes になった。

- `system-prep-ok-stable3-redesign-fork-r857-default-after-direct-block-init-code.json`: direct-block-init code 後の default-off smoke。desktop 7394 ms、OK transition 14721 ms、inputToHid 61 ms、inputToX86IRQ 554 ms、entries 1215、schedules 41、instantiates 8736 / 1208.82 ms、superblock stats null。default-off の機能確認として扱う。
- `system-prep-ok-stable3-redesign-fork-r858-inline-xmm-gvec-superblock-exec64-min3-actualtbs-control.json`: direct flag なしの control。desktop 7366 ms、OK transition 14660 ms、inputToHid 24 ms、inputToX86IRQ 510 ms、entries 1183、schedules 40。build は 64/64 compile+instantiate OK、cacheHits 320。exec は 64 calls、planned 226 TB、actual 224 TB、`directBlockInit=false`。
- `system-prep-ok-stable3-redesign-fork-r859-inline-xmm-gvec-superblock-exec64-min3-direct-block-init.json`: direct-block-init 有効。desktop 7371 ms、OK transition 10177 ms、inputToHid/inputToX86IRQ 1827/1828 ms、entries 511、schedules 19。build は 64/64 compile+instantiate OK、cacheHits 288。exec は 64 calls、planned 224 TB、actual 224 TB、`directBlockInit=true`。入力配送が遅い run なので単独では勝ち判定しない。
- `system-prep-ok-stable3-redesign-fork-r860-inline-xmm-gvec-superblock-exec64-min3-direct-block-init-repeat.json`: r859 repeat。desktop 7361 ms、OK transition 10102 ms、inputToHid 30 ms、inputToX86IRQ 487 ms、entries 447、schedules 17。build は 64/64 compile+instantiate OK、cacheHits 246。exec は 64 calls、planned 227 TB、actual 225 TB、actual length は 4 が 34、3 が 29、2 が 1。ordering は x86 IRQ 後で安全。
- `system-prep-ok-stable3-redesign-fork-r861-inline-xmm-gvec-superblock-exec64-min3-direct-block-init-repeat2.json`: direct-block-init 再 repeat。desktop 7359 ms、OK transition 12370 ms、inputToHid 21 ms、inputToX86IRQ 462 ms、entries 1023、schedules 35。build は 64/64 compile+instantiate OK、cacheHits 265。exec は 64 calls、planned 224 TB、actual 222 TB。r860 の 10.1s は再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r862-inline-xmm-gvec-superblock-exec64-min3-direct-block-init-control2.json`: 同じ測定窓の direct flag なし control。desktop 7360 ms、OK transition 12412 ms、inputToHid 23 ms、inputToX86IRQ 475 ms、entries 927、schedules 32。build は 64/64 compile+instantiate OK、cacheHits 253。exec は 64 calls、planned 227 TB、actual 225 TB、`directBlockInit=false`。

追加結論: direct-block-init は validate/compile/instantiate と実行 ordering の面では安全に見えるが、性能効果は安定しない。r859/r860 の 10.1s 級は r861 で消え、同じ測定窓の r862 control と同じ 12.4s 級へ戻った。したがって「per-TB do_init store を dispatcher 側で短絡する」だけでは根本解決にならない。残る境界は個別 TB module の `start(ctx)` 呼び出し、module/global state、C/JS/Wasm 間の dispatcher 形状そのものなので、次の変更は TB body を本当に単一 body へ結合する semantic superblock か、translator から larger translation unit を直接生成する方向で検証する。

## 2026-05-22 追加実装メモ r863-r868

direct-block-init より一段深い試作として、`QEMU_WASM64_SUPERBLOCK_INLINE_BODY=1` を追加した。これは既存 fused dispatcher が `start(ctx)` を複数回 call する代わりに、各 TB module の start body を同じ exported body へ直列化する prototype。各 body の `return` は一時 result local へ保存して wrapper block を抜ける `br` に書き換え、TB 間では `ctx.tb_ptr` guard と `superblock_run_tbs` increment を挟む。`QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT=1` と併用すると body 前に対象 module の `BLOCK_IDX` global を直接 0 に戻し、`ctx.do_init` は fused body 全体の入口/出口で制御する。通常 path と flag off では動かない。build は通り、現 served Wasm は 43,925,017 bytes になった。

- `system-prep-ok-stable3-redesign-fork-r863-inline-xmm-gvec-superblock-inlinebody-build64-direct.json`: inline-body build64/direct 初回。desktop 8381 ms、OK transition 13538 ms、inputToHid/inputToX86IRQ 2079/2081 ms。attempted 64 のうち parseFail 50、validate/compile/instantiate OK 14、validate/compile/instantiate fail 0。成功した fused body は最大 2435 bytes。代表 failure は `unbalanced inline body`。
- `system-prep-ok-stable3-redesign-fork-r864-inline-xmm-gvec-superblock-inlinebody-build16-direct-diag.json`: parser 診断追加後の attempts16。OK transition 14652 ms、inputToHid 59 ms、inputToX86IRQ 552 ms。parseFail 15、compile/instantiate OK 1。failure は `unbalanced inline body depth 1/5/9` などで、return rewrite 後の validation 問題ではなく inliner の instruction immediate/depth tracking 不足と判定。
- `system-prep-ok-stable3-redesign-fork-r865-inline-xmm-gvec-superblock-inlinebody-exec64-min3-direct.json`: inline-body exec64/min3/direct。desktop 7352 ms、OK transition 13532 ms、inputToHid/inputToX86IRQ 1871/1873 ms。build は parseFail 47、compile/instantiate OK 17。exec は 64 calls、planned 235 TB、actual 235 TB、length 4 が 43、length 3 が 21。成功サブセットは実行 ordering を壊さず呼べたが、入力配送外れ値で性能判定不可。
- `system-prep-ok-stable3-redesign-fork-r866-inline-xmm-gvec-superblock-inlinebody-exec64-min3-direct-repeat.json`: r865 repeat。desktop 7365 ms、OK transition 12399 ms、inputToHid 21 ms、inputToX86IRQ 472 ms。build は parseFail 61、compile/instantiate OK 3、cacheHits 4。min3 で usable cache が作れず exec calls は 0。汎用性不足が再現。
- `system-prep-ok-stable3-redesign-fork-r867-inline-xmm-gvec-superblock-inlinebody-build64-direct-simdimm.json`: SIMD lane load/store immediate 対応後の build64。desktop 7364 ms、OK transition 12376 ms、inputToHid 57 ms、inputToX86IRQ 542 ms。parseFail 61、compile/instantiate OK 3、validate/compile/instantiate fail 0。今回の hot set では成功率は改善せず、failure は `unbalanced inline body depth 1/2/3/6`。
- `system-prep-ok-stable3-redesign-fork-r868-default-after-inlinebody-code.json`: inline-body code 後の default-off smoke。desktop 7383 ms、OK transition 14765 ms、inputToHid 59 ms、inputToX86IRQ 556 ms、entries 1151、schedules 39、instantiates 8793 / 1235.65 ms、superblock stats null。14.8s は通常の測定揺れとして扱い、flag off の stats/ordering は正常。

追加結論: inline-body 方向は、少数の chain では validate/compile/instantiate し、r865 では 64 calls / 235 actual TB まで実行できた。これは「同一 Wasm body へ TB body を寄せる」方向自体は成立可能であることを示す。一方で現 inliner は Wasm instruction stream の depth tracking が不足しており、hot candidate の大半を parse-fail で落とす。成功サブセットだけでは 12.4s class を破れず、実用検証にはまず full Wasm instruction parser または translator 側で最初から larger TU を生成する実装が必要である。

## 2026-05-22 追加実装メモ r869-r877

r869-r873 では `unbalanced inline body` の根本原因を切り分けた。tail/control trace と body hex 診断により、生成 body の実命令列ではなく immediate 内の byte が `loop` / `if` opcode と誤読されて depth が増えていることを確認した。原因は `parseModule(bytes)` が `HEAP8.subarray` を `Array.from(bytes)` で signed byte のまま配列化していたことで、`0xfd` SIMD prefix や 128 以上の immediate を負値として読んでいた点だった。`Array.from(bytes, byte => byte & 0xff)` へ直し、SIMD immediate handling も現 hot set に出た subop へ合わせた。

- `system-prep-ok-stable3-redesign-fork-r874-inlinebody-build64-unsigned-bytes.json`: unsigned byte fix 後の inline-body build64。desktop 7357 ms、OK transition 12539 ms、inputToHid 61 ms、inputToX86IRQ 620 ms。attempted 64、parseFail 0、validate/compile/instantiate OK 64、validate/compile/instantiate fail 0、cacheHits 204、maxFusedBytes 5192。length 2 は compileOk 31/cacheHit 90、length 3 は 13/42、length 4 は 20/72。build/instantiate path の parser 起因 failure は解消。
- `system-prep-ok-stable3-redesign-fork-r875-inlinebody-exec64-min3-direct-unsigned.json`: 同 fix 後の inline-body exec64/min3/direct。build は attempted 50、parseFail 0、compile/instantiate OK 50、cacheHits 10。exec は calls 12、planned/actual 45 TB、actual length 3 が 3、length 4 が 9 まで進んだが、transition は 31094 ms timeout。入力 interrupt 自体は 3/5 ms で入っている一方、display transition に到達せず、実行 semantics は未解決。
- `system-prep-ok-stable3-redesign-fork-r876-inlinebody-build64-clean.json`: 診断コード削除後の build64 再確認。desktop 7366 ms、OK transition 12394 ms、inputToHid 55 ms、inputToX86IRQ 549 ms、entries 1055、schedules 36、instantiates 7685 / 1007.70 ms。attempted 64、parseFail 0、validate/compile/instantiate OK 64、cacheHits 212、maxFusedBytes 5192。clean build でも r874 と同じく build/instantiate は安定。
- `system-prep-ok-stable3-redesign-fork-r877-default-after-inlinebody-unsigned-clean.json`: cleanup 後の default-off smoke。desktop 7364 ms、OK transition 12395 ms、inputToHid 60 ms、inputToX86IRQ 537 ms、entries 927、schedules 32、instantiates 7967 / 1060.78 ms、superblock build/exec stats null。flag off の通常 path は正常。

追加結論: r863-r868 の「parser/depth tracking 不足」は、少なくとも主因としては signed byte 取り扱いバグだった。unsigned 化後は 64/64 candidates が parse/validate/compile/instantiate でき、inline-body semantic-superblock の build feasibility は強く確認できた。一方で r875 は transition timeout になっており、exec semantics はまだ安全ではない。次は `return` rewrite の `br` depth、`ctx.do_init` 制御、target module global reset、result local、`ctx.tb_ptr` mismatch のどこで CPU state が詰まるかを、inline-body execution 側の outcome trace で切り分ける。

## 2026-05-22 追加実装メモ r878-r886

r878-r883 では inline-body exec の timeout が direct-block-init 由来か、累積実行由来かを切り分けた。`QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT=1` を外しても r878 は 33 calls / 112 actual TB 後に 31176 ms timeout したため、direct reset は主因ではない。`EXEC_MAX_CALLS` を絞ると、r879 の max1 は OK transition 13616 ms、r880 の max4 は OK transition 14706 ms だが入力配送 1949 ms の外れ値、r881 max8 は 7 calls / 21 actual TB 後に 31064 ms timeout、r882 max6 は 6 calls / 18 actual TB 後に 31173 ms timeout、r883 max5 は 5 calls / 15 actual TB 後に 31272 ms timeout。各 call の planned/actual は一致しているため、「1 call が即座に戻らない」問題ではなく、数回の inline-body chain 実行後に guest/display state が壊れる問題として扱う。

- `system-prep-ok-stable3-redesign-fork-r884-inlinebody-exec5-min3-nodirect-execmeta.json`: exec stats に funcPtr/buildKey/resLow/stateFlags を追加した後の max5。served Wasm は 43,925,464 bytes。結果は r883 と同じく 31197 ms timeout、calls 5、planned/actual 15 TB。called sample はすべて `resLow=0`、`state=changed-tb`、actualTbs=3。`inRun=false` なので worker が run loop 内で固着したのではなく、入力 interrupt 後の display transition が出ない状態になっている。
- `system-prep-ok-stable3-redesign-fork-r885-inlinebody-exec5-min3-nodirect-execmeta-helperstats.json`: helper stats 付き max5。31282 ms timeout、calls 5、planned/actual 15 TB。実行された chain はすべて `helperClass=mmu`。代表 buildKey は `inline-body|do-init|323c2c0:1659|323cc40:841|323d1c0:969` で、`helper_ldq_mmu` と `helper_stq_mmu` を含む。同じ funcPtr が複数回呼ばれており、MMU helper を含む inline-body chain の再実行で状態破壊が出ている可能性が高い。
- `system-prep-ok-stable3-redesign-fork-r886-default-after-execmeta.json`: exec metadata 追加後の default-off smoke。desktop 7369 ms、OK transition 12456 ms、inputToHid 58 ms、inputToX86IRQ 554 ms、entries 927、schedules 32、instantiates 7767 / 1089.49 ms、superblock build/exec stats null。通常 path への影響は見えない。

追加結論: inline-body の build/instantiate は解決済みだが、exec は MMU helper を含む chain の累積実行で guest state を壊す。`return` rewrite や `ctx.tb_ptr` guard は表面上は planned/actual 一致で戻っているため、次は inline-body exec を helper/import なし chain に限定して対照測定するか、dispatcher 版 superblock exec に同じ exec metadata を当て、helper call と `ctx.do_init`/module global reset のどちらが差分を作るかを比較する。

## 2026-05-22 追加実装メモ r887-r894

r887 では helper-free control として `QEMU_WASM64_SUPERBLOCK_PLAN_MAX_IMPORTS=0` を指定したが、実際には MMU helper chain が build/exec され、6 calls / 18 actual TB 後に 31011 ms timeout した。原因は `wasm64_superblock_plan_config_u32()` が JS/env の 0 を fallback 扱いしていたためで、明示指定された 0 を有効値として返すよう修正した。この変更で `PLAN_MAX_IMPORTS=0` や `PLAN_MAX_UNIQUE_HELPERS=0` を実験 selector として使える。default は env 未指定なので変わらない。修正後の served Wasm は 43,925,017 bytes。

- `system-prep-ok-stable3-redesign-fork-r888-inlinebody-exec64-min3-helperfree-zero-fix.json`: zero config fix 後の inline-body helper-free exec。`PLAN_MAX_IMPORTS=0` が効き、helperWeights は `none` のみ。desktop 7366 ms、OK transition 14708 ms、inputToHid 12 ms、inputToX86IRQ 489 ms。build は attempted 64、parseFail 0、compile/instantiate OK 64、cacheHits 215、maxFusedBytes 2405。exec は 64 calls、planned 232 TB、actual 231 TB、state は called 全て `changed-tb`。安全だが 12.4s class を超えない。
- `system-prep-ok-stable3-redesign-fork-r889-dispatcher-exec64-min3-execmeta-helperstats.json`: dispatcher 版で helper を許可した exec64。6 calls / 18 actual TB 後に 31124 ms timeout。実行 chain は inline-body timeout と同じく `helper_ldq_mmu` / `helper_stq_mmu` を含む MMU helper chain。inline-body 固有ではなく helper-bearing fused superblock exec 全般の危険として扱う。
- `system-prep-ok-stable3-redesign-fork-r892-default-after-zero-config-fix-seq.json`: zero config fix 後の sequential default-off smoke。desktop 7376 ms、OK transition 14716 ms、inputToHid 61 ms、inputToX86IRQ 597 ms、entries 1119、schedules 38、instantiates 8496 / 1279.60 ms、superblock stats null。14.7s は通常揺れの範囲で、flag off path は維持。
- `system-prep-ok-stable3-redesign-fork-r893-dispatcher-exec4-min3-execmeta-helperstats-seq.json`: dispatcher helper-bearing max4 を sequential に再測。4 calls / 12 actual TB、call-limit 到達後でも 31141 ms timeout。代表 chain は `dispatcher|do-init|323d900:1659|323e280:841|323e800:969` で `helper_ldq_mmu` / `helper_stq_mmu` を含む。
- `system-prep-ok-stable3-redesign-fork-r894-dispatcher-exec64-min3-helperfree-zero-fix.json`: dispatcher helper-free exec64。desktop 8138 ms、OK transition 12404 ms、inputToHid 22 ms、inputToX86IRQ 478 ms。build は attempted 64、parseFail 0、compile/instantiate OK 64、cacheHits 170、helperWeights は `none` のみ。exec は 64 calls、planned/actual 220 TB。helper-free dispatcher は安全で標準同等。

追加結論: unsafe 条件は inline-body ではなく「helper import を含む fused superblock を実行すること」に寄っている。helper-free に制限すれば inline-body/dispatcher ともに安全に 64 calls / 220 TB 級まで走るが、inline-body は 14.7s、dispatcher は 12.4s で、性能改善にはならない。したがって現実的な次段は、helper-bearing chain を wrapper で束ねることではなく、helper semantics を fused body 内へ安全に取り込む、または translator 側で helper/ldst/cc 境界を含めた larger translation unit を生成する方向である。現 experimental exec を使う場合は、当面 `QEMU_WASM64_SUPERBLOCK_PLAN_MAX_IMPORTS=0` を safety selector として併用する。

## 2026-05-22 追加実装メモ r895-r897

helper-bearing fused superblock の危険条件を通常の opt-in 実験で踏まないように、`QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS=1` を追加した。`QEMU_WASM64_SUPERBLOCK_EXEC=1` かつ allow flag 未指定の場合、C 側 `wasm64_superblock_build_probe()` は chain の `proposed_total_imports > 0` を `import-limit` として落とす。`SUPERBLOCK_EXEC` 無効の build-only stats は従来どおり helper-bearing candidate を観測できる。build は通り、現 served Wasm は 43,926,082 bytes。

- `system-prep-ok-stable3-redesign-fork-r895-superblock-exec64-min3-helperguard.json`: guard ありの exec64/min3。desktop 8416 ms、OK transition 12455 ms、inputToHid 20 ms、inputToX86IRQ 465 ms。build は attempted 64、compile/instantiate OK 64、cacheHits 233、helperWeights は `none` のみ。exec は 64 calls、planned/actual 227 TB。helper-bearing chain は `import-limit` で落ち、実行されていない。
- `system-prep-ok-stable3-redesign-fork-r896-superblock-exec4-min3-allowhelpers.json`: `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS=1` で従来の危険条件を再現。desktop 7372 ms 後、2 calls / 6 actual TB だけで 31084 ms timeout。called chain は `helper_ldq_mmu` / `helper_stq_mmu`、次の chain は `helper_ldq_mmu` / `helper_ldub_mmu` / `helper_ldul_mmu` / `helper_stq_mmu` を含む MMU helper-bearing dispatcher。入力 interrupt は 7 ms で入っているが display transition しない。
- `system-prep-ok-stable3-redesign-fork-r897-default-after-helperguard.json`: default-off smoke。desktop 8413 ms、OK transition 14710 ms、inputToHid 63 ms、inputToX86IRQ 554 ms、superblockBuilds/Exec は null。通常 path は維持。

追加結論: experimental superblock exec は helper-free 実行を既定の安全側にした。helper-bearing fused 実行は `EXEC_ALLOW_HELPERS=1` を付けた再現実験だけに限定する。これは安全ガードであって性能解決ではないため、次の本命は helper semantics を fused body 内で安全化する設計、または translator/larger-TU 側へ fusion point を移す設計で変わらない。

## 2026-05-22 追加実装メモ r898-r902

helper-bearing fused 実行の timeout 条件をさらに切るため、`QEMU_WASM64_SUPERBLOCK_HELPER_TRACE=1` を追加した。fused instance の helper imports を wrapper 化し、実 helper call 数、throw 数、Asyncify `u()` の状態、helper 名別 count、直近 helper call を `wasmTb.superblockExec` sample に記録する。さらに診断 prototype として `QEMU_WASM64_SUPERBLOCK_STOP_AFTER_HELPER=1` も追加した。これは fused dispatcher/inline-body の各 TB body 後に内部 helper import `helper.h` を呼び、直前 TB body 内で実 helper call があった場合はその時点で chain を止める。default-off と guard-on の挙動は変えない。build は `qemu-system-x86_64.js` まで通り、現 served Wasm は 43,931,314 bytes。

- `system-prep-ok-stable3-redesign-fork-r898-allowhelpers-helpertrace.json`: `EXEC_ALLOW_HELPERS=1` + helper trace。desktop 7368 ms、OK transition 14703 ms。ただし inputToHid/inputToX86IRQ が 2054 ms の外れ値。exec は 4 calls、planned/actual 13 TB。called chain は helper import を持つが、全 sample で `helperTrace.calls=0`、`uChecks=0`。MMU helper import を持つ TB でも TLB fast path だけで戻る場合は timeout しないことを確認した。
- `system-prep-ok-stable3-redesign-fork-r899-allowhelpers-helpertrace-repeat.json`: 同条件 repeat。desktop 7375 ms 後、31078 ms 級 timeout。HID は 23 ms で入ったが X86 interrupt delivery は観測されず、worker は `inRun=true`。exec は 2 calls / 6 actual TB。1本目の called chain は helper import ありだが実 call なし。2本目で `helper_stq_mmu` が 1 回だけ実行され、`helperTrace.calls=1`、`uChecks=1`、`uZero=0`、`uNonZero=1`、Asyncify before/after はどちらも `normal`、`retaddrLow=37609532`。つまり timeout は Asyncify unwind ではなく、通常復帰した MMU store helper call の直後に再現している。
- `system-prep-ok-stable3-redesign-fork-r900-helperguard-after-helpertrace.json`: helper trace 実装後の guard-on exec64/min3。desktop 8416 ms、OK transition 13562 ms。64 calls、planned/actual 228 TB、`totalHelperTraceCalls=0`。`EXEC_ALLOW_HELPERS` なしでは helper-bearing chain が実行されない安全側が維持されている。
- `system-prep-ok-stable3-redesign-fork-r901-default-after-helpertrace.json`: default-off smoke。desktop 7368 ms、OK transition 15806 ms、superblock build/exec stats null。時間は揺れが大きいが、flag off の実行 path は維持。
- `system-prep-ok-stable3-redesign-fork-r902-allowhelpers-stopafter-helpertrace.json`: `EXEC_ALLOW_HELPERS=1` + `STOP_AFTER_HELPER=1` + helper trace。desktop 7366 ms 後、31010 ms timeout。exec は 2 calls / 6 actual TB。2本目の called chain で `helper_stq_mmu` が 1 回実行され、`helperStopChecks=3`、`helperStopHits=1`。内部 check は helper call を検出し、その TB 後に chain 継続を止めているが、それでも timeout した。

追加結論: helper import を含むこと自体ではなく、実際に fused dynamic module 内から MMU helper、特に今回の再現では `helper_stq_mmu`、を呼ぶことが危険条件に近い。`STOP_AFTER_HELPER` でも timeout するため、問題は「helper call 後に後続 TB へ進む」ことだけではない。より深い差分は、helper が fused module 由来の retaddr/context で呼ばれること、または qemu_ld/st helper boundary の state/retaddr 前提が元 TB module と fused module で崩れることにある。現安全策として `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS` guard は維持し、次の根本検証は helper retaddr mapping、`helper-retaddr.h`/`cpu_restore_state_from_tb` 相当の前提、または helper/ldst を translator 側 larger-TU に取り込む設計へ移す。

## 2026-05-22 追加実装メモ r903-r906

r898-r902 の仮説を受け、helper trace に MMU helper retaddr mapping を追加した。実 helper call の最後の retaddr 引数を chain 内の TB ヘッダ範囲と Wasm blob 範囲へ照合し、`tbIndex`、`offsetFromTb`、`wasmTbIndex`、`offsetFromWasm`、`retaddrMapped` を sample に出す。non-MMU helper では最後の引数が retaddr ではないため、最終形では `retaddrKind=not-applicable` として集計対象外にした。さらに MMU helper については guest address low32、`oi`、store value low/high も記録する。build は通り、現 served artifact は JS 501,581 bytes / Wasm 43,934,035 bytes。

- `system-prep-ok-stable3-redesign-fork-r903-allowhelpers-helpertrace-retaddr.json`: retaddr mapping 初版。desktop 8394 ms 後、30969 ms timeout。HID は 20 ms で入ったが X86 interrupt delivery は観測されず、`inRun=true`。exec は 3 calls / 8 actual TB。再現 chain の `helper_stq_mmu` は 1 回だけ通常復帰し、retaddr `0x23de03c` は chain 3番目 TB の `offsetFromTb=188` に map された。未知/fused module 由来 retaddr で `tcg_tb_lookup` が失敗している、という単純仮説は弱くなった。
- `system-prep-ok-stable3-redesign-fork-r904-allowhelpers-helpertrace-retaddr2.json`: aggregate fields 補完後の同条件。OK transition 19192 ms だが inputToHid/inputToX86IRQ が 1968 ms の外れ値。実 helper call は `cc_compute_all` のみで、MMU helper は実行されなかった。non-MMU helper の最後の引数を retaddr とみなすと誤集計になることを確認した。
- `system-prep-ok-stable3-redesign-fork-r905-allowhelpers-helpertrace-retaddr-mmuonly.json`: non-MMU helper を retaddr mapping 対象外にした最終形の smoke。OK transition 16930 ms、inputToHid 27 ms、inputToX86IRQ 514 ms。実 call は `cc_compute_all` のみで `retaddrKind=not-applicable`、MMU retaddr 集計は 0 のまま。
- `system-prep-ok-stable3-redesign-fork-r906-allowhelpers-helpertrace-retaddr-args.json`: MMU helper args 付きの再現 run。desktop 8141 ms 後、31017 ms timeout。HID は 10 ms で入ったが X86 interrupt delivery は null、`inRun=true`。exec は 2 calls / 5 actual TB。最初の called chain で `helper_stq_mmu` が 1 回だけ通常復帰し、Asyncify before/after は `normal`、`uChecks=1`、`uNonZero=1`、`retaddrMapped=1`、`byRetaddrTb={"2":1}`。引数は `addrLow=0x308a5dc0`、`oi=0x14064`、store value `0x0000000000000030`、retaddr `0x23de13c`、chain 3番目 TB `offsetFromTb=188`。

追加結論: r906 により、危険な `helper_stq_mmu` call の retaddr は chain 内の元 TB 領域へ正しく map されている。したがって主因は「fused module の retaddr が QEMU の TB lookup から見えない」ことではない。helper は通常復帰し、`u()` も normal を返すため、Asyncify unwind でもない。次の焦点は、qemu_st_mmu slow path が TLB miss/通常 RAM store であっても、fused dispatcher 内で実行されると TB 境界後の guest progress/input delivery を壊す点にある。`do_st8_mmu()` は `mmu_lookup()` と store path を通り、MMIO なら `io_prepare()` で `cpu->mem_io_pc=retaddr` を設定しうるが、今回の address は少なくとも典型的な APIC/MMIO high address ではない。次は store helper の slow path 種別、`ctx.tb_ptr`/`do_init`/BLOCK_IDX の helper 前後 snapshot、または qemu_st helper を含む TB を fused 実行から完全に外す対照実験で切る。

## 2026-05-23 追加実装メモ r907-r911

r906 の次段として、helper trace に `ctx` 前後 snapshot を追加した。最初の実装では `inst.exports.start` を JS wrapper で包んで `ctx` pointer を捕まえたが、r907/r908 は helper-bearing candidate を build する一方で `superblockExec.calls=0` のまま timeout し、wrapper 自体が call/Asyncify 境界を変える副作用を持つと判断して撤回した。代替として fused module に診断専用 import `helper.c(ctx)` を追加し、dispatcher/inline body の入口で一度だけ呼ぶ方式へ変更した。初回 r910 は `helper.c` の引数型を i32 にしていたため 512/512 validate-fail になったが、wasm64 pointer に合わせて i64 に直した。現 served artifact は JS 505,132 bytes / Wasm 43,937,586 bytes。

- `system-prep-ok-stable3-redesign-fork-r907-allowhelpers-helpertrace-ctxsnapshot.json`: wrapper 版。desktop 7365 ms 後、31004 ms timeout。build は helper-bearing 3-TB chain を compile/instantiate したが、exec は `calls=0`。helper snapshot の証拠としては不採用。
- `system-prep-ok-stable3-redesign-fork-r908-allowhelpers-helpertrace-ctxsnapshot-repeat.json`: wrapper 版 repeat。desktop 8417 ms 後、31142 ms timeout。r907 と同じく build は compile/instantiate するが exec `calls=0`。wrapper 方式を撤回。
- `system-prep-ok-stable3-redesign-fork-r909-allowhelpers-helpertrace-ctxsnapshot-minhits4.json`: `QEMU_WASM64_TRACE_MIN_HITS=4` でも wrapper 版は exec `calls=0`。hot threshold ではなく wrapper の call boundary 問題と判断。
- `system-prep-ok-stable3-redesign-fork-r910-allowhelpers-helpertrace-ctxcapture.json`: fused import `helper.c(ctx)` 方式の初回。OK transition 23804 ms だが trace-ctx module は 512 件すべて validate-fail。原因は `helper.c` を `(i32)->void` として追加したこと。既存 wasm64 module の ctx param は i64 なので validation が落ちていた。
- `system-prep-ok-stable3-redesign-fork-r911-allowhelpers-helpertrace-ctxcapture-i64.json`: `helper.c(i64)->void` 修正後の再現 run。desktop 7363 ms 後、31019 ms timeout。exec は 3 calls / 8 actual TB。2本目の called chain で `helper_stq_mmu` が 1 回だけ通常復帰し、retaddr/args は r906 と同じ型。`ctx-capture` では dispatcher 入口が `ctx.tb_ptr=TB0`、`doInit=1`、`runTbs=0`。helper 直前/直後は `ctx.tb_ptr=TB2`、`doInit=0`、`runTbs=2` で、`ctxTbPtrChanged=0`、`ctxDoInitChanged=0`、`ctxRunTbsChanged=0`。helper 呼び出し自体は `ctx` のこれらの field を直接変えていない。

追加結論: helper-bearing fused 実行の失敗は、少なくとも r911 の再現では `helper_stq_mmu` が `ctx.tb_ptr`、`ctx.do_init`、`superblock_run_tbs` を破壊することではない。helper 呼び出しは chain 3番目 TB の途中、既に 2 TB body が完了した状態で発生し、通常復帰後も `ctx` snapshot は同一だった。それでも run は X86 interrupt delivery/display transition へ到達しないため、次は helper 前後の `ctx` ではなく、qemu_st_mmu slow path が CPU/TLB/IO 側へ残す状態、または helper を含む TB body を dispatcher で呼ぶこと自体の境界に絞る。実用面では helper-bearing exec guard は維持し、次の低侵襲実験は qemu_st helper を含む chain だけを拒否する対照、または `helper_st*_mmu` C wrapper 側の path 分類を opt-in stats として取る。

## 2026-05-23 追加実装メモ r912

r911 の対照として、helper-bearing chain 全体ではなく qemu_st 系 MMU helper を含む chain だけを拒否する opt-in selector `QEMU_WASM64_SUPERBLOCK_EXEC_REJECT_STORE_HELPERS=1` を追加した。`wasm64_superblock_build_probe()` で candidate TB の `import_name_ptr` を commit 前に走査し、`helper_st*` かつ `_mmu` を含む import が見つかった場合は `import-limit` として chain を切る。`QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS=1` と併用すると、load/cc/read 系 helper chain は実行対象に残しつつ、store MMU helper chain だけを外せる。build は通り、現 served artifact は JS 505,132 bytes / Wasm 43,938,329 bytes。

- `system-prep-ok-stable3-redesign-fork-r912-allowhelpers-reject-storehelpers.json`: `EXEC_ALLOW_HELPERS=1` + `EXEC_REJECT_STORE_HELPERS=1` + helper trace。desktop 7366 ms、OK transition 14705 ms、inputToHid 20 ms、inputToX86IRQ 477 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。build は attempted 512、compile/instantiate OK 512、cacheHits 999。reject により `import-limit` は 9333 件まで増えたが、実行は正常完了した。
- 同 r912 の exec は 64 calls、planned 138 TB、actual 137 TB。called sample 上の helper import は `helper_ldq_mmu`、`helper_ldub_mmu`、`helper_ldul_mmu`、`cc_compute_all`、`read_cr8` のみで、`helper_st*_mmu` は含まれない。実 helper call 集計は `cc_compute_all=106`、`helper_ldq_mmu=8`、`helper_ldub_mmu=1`、`read_cr8=1`。`hasStoreHelperInCalled=false`、`actualStoreHelperCalled=false`、`ctxChanged=0`、MMU helper retaddr mapping は 9 件。

追加結論: helper import を持つ fused superblock が一般に危険なのではなく、少なくともこの時点の再現条件では qemu_st 系 MMU store helper を実際に呼ぶ chain が危険クラスとして強く絞られた。store helper chain だけを拒否すると、load MMU helper、`cc_compute_all`、`read_cr8` を含む helper-bearing superblock を 64 calls / 137 actual TB まで、この helper trace 付き計測では実行できた。ただし r912 は安全 selector と根本原因の切り分けであり、性能改善策ではない。後続 r945 では helper trace なしの allow-helper + store split が timeout するため、この結果を production safety とは扱わない。次の根本検証は `helper_st*_mmu` / `do_st*_mmu` 側の path 分類、TLB/IO/CPU state side effect、または store helper semantics を fused/larger-TU 側へ安全に取り込む設計に進める。

## 2026-05-23 追加実装メモ r913-r916

`helper_st*_mmu` の実 path 分類を取るため、`QEMU_WASM64_STORE_MMU_TRACE=1` を追加した。`accel/tcg/cputlb.c` の `do_st*_mmu()` で `mmu_lookup()` 後の `lookupFlags`、最終 `flags`、MMIO/notdirty/discard/watchpoint/RAM、cross-page、TLB fill、`mem_io_pc`、`can_do_io`、interrupt request、exception index の前後を JS stats `wasmTb.storeMmuTrace` に記録する。初版 r913 は全 store を拾って noisy だったため、`ldst_common.c.inc` の `helper_st*_mmu` 呼び出し中だけ trace する scope を追加した。さらに r915 では `byRaLow` を追加し、helper trace が出す `retaddrLow` から該当 store path を直接引けるようにした。build は通り、現 served artifact は JS 509,027 bytes / Wasm 43,945,020 bytes。

- `system-prep-ok-stable3-redesign-fork-r913-allowhelpers-storetrace.json`: 初版 store trace。desktop 8392 ms 後、31080 ms timeout。exec は 3 calls / 8 actual TB、実 helper call は `helper_stq_mmu=1`。ただし `storeMmuTrace` は通常 store も含めて 18000 calls になり、recent から該当 fused helper を直接読むには noisy すぎた。
- `system-prep-ok-stable3-redesign-fork-r914-allowhelpers-storetrace-helperonly.json`: helper scope 版。desktop 8377 ms 後、30973 ms timeout、exec は 3 calls / 8 actual TB、実 helper call は `helper_stq_mmu=1`。ただし通常 TCG からの store helper も `helper_st*_mmu` を通るため、`storeMmuTrace` は 17995 calls のままだった。全体集計では `ram=17964`、`ram+tlb-fill=24`、`mmio=7`。
- `system-prep-ok-stable3-redesign-fork-r915-allowhelpers-storetrace-byra.json`: `byRaLow` 追加後の再現 run。desktop 8390 ms 後、31947 ms timeout。HID は 21 ms で入ったが X86 interrupt delivery は null、`inRun=true`。exec は 2 calls / 5 actual TB、実 helper call は `helper_stq_mmu=1`。helper trace の該当 call は `retaddrLow=37609788`、`addrLow=0x308a5dc0`、`oi=0x14064`、value `0x30`、chain TB index 2 offset 188。
- r915 の `storeMmuTrace.byRaLow["37609788"].last` は `op=helper_stq_mmu`、size 8、同じ `addrLow=0x308a5dc0`、value `0x30`、`mmuIdx=4`、`memop=2563`、`path=ram`、`flags0=0`、`lookupFlags0=0`、`tlbFill0=false`、`phys0Low=105533440`、`memIoPcBeforeLow == memIoPcAfterLow`、`canDoIoBefore=false`、`canDoIoAfter=false`、`irqBefore=irqAfter=0`、`excBefore=excAfter=-1`。同 retaddr の 66 samples はすべて `ram`。
- `system-prep-ok-stable3-redesign-fork-r916-default-after-storetrace.json`: store trace 実装後の default-off smoke。desktop 8408 ms、OK transition 12419 ms、inputToHid 58 ms、inputToX86IRQ 562 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。superblock stats と `storeMmuTrace` は null で、flag off の通常 path は維持。

追加結論: r915 により、再現している `helper_stq_mmu` は MMIO、notdirty、discard、watchpoint、TLB fill、interrupt/exception 変化ではなく、通常 RAM store path だったことが確定した。`mem_io_pc` と `can_do_io` も該当 call では変化していない。つまり危険条件は qemu_st_mmu slow path の特殊分岐ではなく、「fused dynamic module から通常 RAM store helper を呼び、その helper が正常復帰した後でも guest progress が止まる」点にある。次の検証は store helper 内部の branch ではなく、helper 復帰後の TB/module 境界と fused dispatcher の CPU state 同期、または qemu_st を helper import として呼ばない larger-TU/translator 側設計へ寄せる。

## 2026-05-23 追加実装メモ r917-r918

r915 の次段として、helper trace 有効時の `helper.c(ctx)` import を dispatcher/inline-body の entry だけでなく、各 TB body 完了後、`superblock_run_tbs` increment 直後にも呼ぶようにした。これで helper 復帰直後に TB body が完了したか、完了後の `ctx.tb_ptr` が chain 内 successor か chain 外 successor か、`runTbs` がどこまで進んだかを sample の `helperTrace.recent` に残せる。build は通り、現 served artifact は JS 509,203 bytes / Wasm 43,945,196 bytes。

- `system-prep-ok-stable3-redesign-fork-r917-allowhelpers-boundary-storetrace.json`: boundary snapshot + store trace 付き再現 run。desktop 8409 ms 後、35006 ms timeout。HID は 6 ms、X86 interrupt delivery は 9 ms で入ったが display transition なし、`inRun=true`。exec は 30 calls / 85 actual TB まで進み、実 helper call は `helper_stq_mmu=1` と `cc_compute_all=17`。
- r917 の `helper_stq_mmu` call は call 27 の 2-TB chain で発生。helper 直前/直後は `ctx.tb_ptr=TB1`、`doInit=0`、`runTbs=1` で変化なし。store path は `byRaLow["44987708"]` で `path=ram`、`flags0=0`、`lookupFlags0=0`、`tlbFill0=false`、`mem_io_pc`/`can_do_io`/IRQ/exception 変化なし。
- 同 call の helper 後 boundary snapshot は `ctx.tb_ptr=44988864`、`doInit=0`、`runTbs=2`。`tbIndex` が付かないため chain 内 TB ではなく chain 外 successor を指しており、2-TB chain としては TB body 完了後に通常の `changed-tb` return 条件まで到達している。少なくともこの run では、store helper 直後に TB body が未完了で止まったわけではない。
- `system-prep-ok-stable3-redesign-fork-r918-default-after-boundarytrace.json`: boundary snapshot 実装後の default-off smoke。desktop 7363 ms、OK transition 14679 ms、inputToHid 56 ms、inputToX86IRQ 601 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。superblock/store trace stats は null。

追加結論: r917 により、通常 RAM `helper_stq_mmu` は helper 内部で特殊 path を踏まず、さらに helper 復帰後の TB body も完了し、chain 外 successor へ進んで dispatcher が通常 return できていることが分かった。それでも累積実行後に display transition が失われるため、危険点は「store helper そのものが戻らない」「helper 直後の TB body が止まる」ではなく、store helper を含む fused chain が正常 return した後に CPU/TCG state のどこかが標準 TB 実行とずれることに寄った。次は同じ chain を store helper 直後で return させる selector、または qemu_st helper を import ではなく fused/larger-TU 内部 semantics として扱う設計へ進める。

## 2026-05-23 追加実装メモ r919-r921

r917 の次段として、`QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_STORE_HELPER=1` を追加した。fused helper wrapper が `helper_st*_mmu` の正常復帰直後に JS stats 上の `disableAfterStoreHelperTriggered` を立て、C 側 dispatcher は以後の superblock exec を sparse `disabled` stats として記録して通常 TCG に戻す。これは「store helper を含む chain が一度でも実行された後、後続の fused chain 実行が累積して壊しているのか」を切る診断 selector で、default-off である。build は通り、現 served artifact は JS 510,230 bytes / Wasm 43,946,911 bytes。

- `system-prep-ok-stable3-redesign-fork-r919-allowhelpers-disable-after-storehelper.json`: `EXEC_ALLOW_HELPERS=1` + helper trace + store trace + disable-after-store-helper。desktop 7365 ms、display transition は 2149 ms で timeout はしなかったが、interrupt/X86 delivery は観測されず、`transitionAfterX86Interrupt=false`。exec は 1 call / 3 actual TB のみで、その後 `disabled=3645`。trigger は `helper_stq_mmu`、`addrLow=0x308a5dc0`、`oi=0x14064`、value `0x30`、chain TB index 2 offset 188。対応する `storeMmuTrace.byRaLow["37609788"]` は r915 と同じく全 sample `ram`、`flags0=0`、`lookupFlags0=0`、`tlbFill0=false`、`mem_io_pc`/`can_do_io`/IRQ/exception 変化なし。
- `system-prep-ok-stable3-redesign-fork-r920-allowhelpers-disable-after-storehelper-notrace.json`: store trace を外し、helper trace と disable-after-store-helper だけで再測定。desktop 7359 ms、display transition 1004 ms、timeout なし。ただし r919 と同じく interrupt/X86 delivery は null、`transitionAfterX86Interrupt=false`。exec は 1 call / 3 actual TB、その後 `disabled=1371`。trigger は同じ `helper_stq_mmu`、`addrLow=0x308a5dc0`、`oi=0x14064`、value `0x30`、chain TB index 2 offset 188。
- `system-prep-ok-stable3-redesign-fork-r921-default-after-disableafterstorehelper.json`: default-off smoke。desktop 7359 ms、OK transition 15768 ms、inputToHid 55 ms、inputToX86IRQ 554 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、`superblockExec=null`。今回の selector 実装は flag off の通常 path を壊していない。

追加結論: store helper 後の後続 superblock exec を止めると 31-35s 級 timeout/stuck は避けられるが、入力が X86 interrupt delivery 後の display transition として成立するところまでは回復しない。したがって「後続 fused chain の累積実行だけ」が主因ではなく、最初に `helper_stq_mmu` を含む fused chain を実行した時点で標準 TB 実行との差分が入っている可能性が高い。現実的な安全策は r912 の store-helper rejection を維持すること。根本設計としては qemu_st 系 helper import を fused superblock から外し、store semantics を translator/larger-TU 側で明示的に扱う、または store helper を呼ぶ TB 境界で標準 TB と同じ state synchronization/exit checks を再現する方向が本線。

## 2026-05-23 追加実装メモ r922-r923

r919-r921 の結果を受け、さらに `QEMU_WASM64_SUPERBLOCK_EXIT_AFTER_STORE_HELPER=1` を追加した。これは `helper_st*_mmu` が正常復帰した同じ superblock call の返却時に、`ctx.tb_ptr` の TB を使って `TB_EXIT_REQUESTED` を返し、`cpu->exit_request` を立てる診断 selector である。つまり「store helper 後の次回以降 superblock を止める」だけでなく、「store helper を含んだ fused call 直後に標準 CPU loop へ戻す」と ordering が回復するかを切る。build は通り、現 served artifact は JS 510,935 bytes / Wasm 43,949,096 bytes。

- `system-prep-ok-stable3-redesign-fork-r922-allowhelpers-exit-disable-after-storehelper.json`: `EXEC_ALLOW_HELPERS=1` + helper trace + `DISABLE_AFTER_STORE_HELPER=1` + `EXIT_AFTER_STORE_HELPER=1`。desktop 8386 ms、display transition 1005 ms、timeout なし。ただし HID は 21 ms で入った一方、interrupt/X86 delivery は null、`transitionAfterX86Interrupt=false`。exec は 2 calls / 6 actual TB、その後 `disabled=1363`。`byState` は `changed-tb=1` と `changed-tb+store-helper-exit=1` で、exit 差し替えは実際に発火している。trigger は `helper_stq_mmu`、`addrLow=0x308a5dc0`、`oi=0x14064`、value `0x30`、chain TB index 2 offset 188。
- `system-prep-ok-stable3-redesign-fork-r923-default-after-exitafterstorehelper.json`: default-off smoke。desktop 7895 ms、OK transition 14703 ms、inputToHid 62 ms、inputToX86IRQ 595 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、`superblockExec=null`。今回の exit selector 実装も flag off の通常 path を壊していない。

追加結論: store helper を含む superblock call の直後に `TB_EXIT_REQUESTED` で CPU loop へ戻しても、valid ordering は回復しなかった。したがって不足しているのは単純な「store helper 後に CPU loop exit/check を入れる」だけではない。r915/r917/r922 を合わせると、危険点は通常 RAM `helper_stq_mmu` を fused dynamic module から helper import として呼ぶこと自体、またはその TB body 内で標準 TB module と同一でない状態同期/restore 前提が発生することにさらに寄った。この時点の暫定安全策は store-helper rejection だったが、後続 r945 により helper-bearing exec 全体を診断用に戻す。根本再設計では qemu_st 系 helper import を superblock 実行対象に戻すより、store を larger-TU/translator 内部 semantics として扱える形に移す方が妥当。

## 2026-05-23 追加実装メモ r924-r925

r912 以降の `QEMU_WASM64_SUPERBLOCK_EXEC_REJECT_STORE_HELPERS=1` は、実装上は store-helper TB が見つかった時点で即座に「全 chain を捨てる」のではなく、既に commit 済みの prefix が `min_chain_len` を満たしていれば、その prefix を fused chain として使い、store-helper TB 自体は通常 TB path に戻す形になっていた。ただしこれまでは reason が `import-limit` に潰れており、store-helper split と本当の import limit を区別できなかった。今回 `store-helper-split` reason を追加し、build stats で明示的に見えるようにした。build は通り、現 served artifact は JS 510,979 bytes / Wasm 43,949,208 bytes。

- `system-prep-ok-stable3-redesign-fork-r924-allowhelpers-storehelpersplit-reason.json`: `EXEC_ALLOW_HELPERS=1` + `EXEC_REJECT_STORE_HELPERS=1` + helper trace。desktop 8382 ms、OK transition 18089 ms、inputToHid 7 ms、inputToX86IRQ 8 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。build stats は `candidates=28221`、`byReason.store-helper-split=11367`、`cold-chain=12864`、`unique-limit=1886`、`max-tbs=1405`、`cycle=699`。outcome は `compile-ok=512`、`cache-hit=1183`、`skipped-too-short=21330`、`skipped-attempt-limit=5196`。
- r924 の exec は 64 calls / 137 planned TB / 136 actual TB。called length は 2 TB が 57 回、3 TB が 5 回、4 TB が 2 回。直近 helper trace 集計では `cc_compute_all=106`、`helper_ldq_mmu=8`、`helper_ldub_mmu=1` で、`helper_st*_mmu` 実 call は 0。つまり store-helper TB を chain から外しつつ、load/cc helper を含む prefix chain は実行できている。
- `system-prep-ok-stable3-redesign-fork-r925-default-after-storehelpersplit-reason.json`: default-off smoke。desktop 7358 ms、OK transition 14656 ms、inputToHid 58 ms、inputToX86IRQ 543 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、`superblockBuilds=null`、`superblockExec=null`。

追加結論: store-helper rejection は、単なる全捨てではなく「prefix を fused 実行し、store-helper TB で標準 path へ戻す」split として既に働いていることが定量化できた。`store-helper-split=11367` と大きく、store helper は hot chain の頻出境界でもある。この時点では qemu_st 系 helper を fused import として許すより store-helper TB を split boundary として扱う方が明確に見えたが、後続 r945 により helper-bearing prefix 自体も実用安全境界には置けないと分かった。性能改善を狙う根本再設計では、この境界を減らすために store semantics を larger-TU/translator 内部に下ろす必要がある。

## 2026-05-23 追加実装メモ r926-r930

store helper import と実 helper call をさらに分けるため、診断 selector を追加した。`QEMU_WASM64_SUPERBLOCK_REQUIRE_STORE_MMU=1` は store MMU helper import を持つ candidate だけを採用し、`QEMU_WASM64_SUPERBLOCK_REQUIRE_STQ_MMU=1` は今回の再現で問題になった `helper_stq_mmu` import へさらに絞る。加えて、JS build 側の hardcoded `len < 2` skip を `QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_SINGLETON=1` で解除できるようにし、`MAX_TBS=1` / `MIN_TBS=1` の singleton fused dispatcher を診断できるようにした。build は通り、現 served artifact は JS 511,103 bytes / Wasm 43,950,881 bytes。

- `system-prep-ok-stable3-redesign-fork-r926-allowhelpers-store-singleton.json`: `REQUIRE_STORE_MMU=1` + singleton 条件だが、`BUILD_ALLOW_SINGLETON` なし。build は全 1-TB candidate を `skipped-too-short` とし、exec は 0 calls。既存 JS build skip が singleton 診断を塞いでいることを確認した。
- `system-prep-ok-stable3-redesign-fork-r927-allowhelpers-store-singleton-enabled.json`: `BUILD_ALLOW_SINGLETON=1` + `REQUIRE_STORE_MMU=1`。desktop 8150 ms、OK transition 15865 ms、inputToX86IRQ 518 ms、`transitionAfterX86Interrupt=true`。build は 1-TB candidate 6588 件、`compile-ok=512`、`cache-hit=1771`。exec は 64 singleton calls / 64 actual TB。ただし直近 helper trace の実 call は `cc_compute_c=2079` のみで、`helper_st*_mmu` 実 call は 0。store helper import はあるが、その path は実行されなかった。
- `system-prep-ok-stable3-redesign-fork-r928-allowhelpers-stq-singleton.json`: `REQUIRE_STQ_MMU=1` に絞った singleton。desktop 7366 ms、OK transition 14709 ms、inputToX86IRQ 524 ms、`transitionAfterX86Interrupt=true`。exec は 64 singleton calls。called samples は `helper_stq_mmu` import を持つが、実 helper call は `read_cr8=117` と `cc_compute_all=117` で、`helper_stq_mmu` 実 call は 0。
- `system-prep-ok-stable3-redesign-fork-r929-allowhelpers-stq-singleton-max512-stop.json`: `REQUIRE_STQ_MMU=1` singleton を maxCalls 512 に広げ、`DISABLE_AFTER_STORE_HELPER=1` + `EXIT_AFTER_STORE_HELPER=1` も併用。desktop 7357 ms、OK transition 14652 ms、inputToX86IRQ 8 ms、`transitionAfterX86Interrupt=true`。exec は 512 singleton calls / 512 actual TB。実 helper call は直近集計では 0 で、store helper trigger も発火しなかった。
- `system-prep-ok-stable3-redesign-fork-r930-default-after-singleton-selectors.json`: default-off smoke。desktop 7360 ms、OK transition 15768 ms、inputToHid 55 ms、inputToX86IRQ 538 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、`superblockBuilds=null`、`superblockExec=null`。

追加結論: `helper_stq_mmu` import を持つ singleton fused dispatcher 自体は、少なくとも 512 calls の範囲では ordering を壊さなかった。ただし実 `helper_stq_mmu` call は一度も発生していないため、これは「singleton store helper 実 call が安全」とは言えない。むしろ r898/r927-r929 が同じ方向を示しており、危険条件は import presence ではなく実際に qemu_st helper branch に入ること。次の根本設計では、store import を持つ TB を機械的に全排除するより、実 qemu_st helper branch を larger-TU 内で正しく扱うか、現実的には store-helper import TB を split boundary として残す方が妥当。

## 2026-05-23 追加実装メモ r931-r934

通常 path 側の store helper 発生状況と fused store helper 失敗条件を比較するため、`QEMU_WASM64_STORE_MMU_TRACE=1` を default path へ適用した。ただし全 store MMU trace は量が大きすぎ、r931 は measurement JSON の最終 stringify で `RangeError: Invalid string length` となり、スクリーンショットのみが残った。そこで `QEMU_WASM64_STORE_MMU_TRACE_MAX_RA`、`QEMU_WASM64_STORE_MMU_TRACE_RECENT_LIMIT`、`QEMU_WASM64_STORE_MMU_TRACE_STQ_ONLY=1` を追加し、`byRaLow` と `recent` を bounded にしたうえで `helper_stq_mmu` のみに絞れるようにした。build は通り、現 served artifact は JS 512,079 bytes / Wasm 43,951,946 bytes。

- r932 bounded all-store trace は desktop wait timeout で終了し、JSON 成果物は残らなかった。bounded 化だけでは通常 path に十分軽い trace になっていない。
- `system-prep-ok-stable3-redesign-fork-r933-default-storetrace-stq-only.json`: `STORE_MMU_TRACE=1` + `STORE_MMU_TRACE_STQ_ONLY=1` + `MAX_RA=512` + `RECENT_LIMIT=16`。desktop 7360 ms、transition は 45817 ms timeout、first low diff 1005 ms、HID poll / x86 interrupt / display transition は未到達。timeout 時の `workerAfter.tcg.inRun=true`。`wasmTb.storeMmuTrace` は `calls=0`、`byOp={}`、`byPath={}`、`recent=[]` で、`helper_stq_mmu` は記録されなかった。
- `system-prep-ok-stable3-redesign-fork-r934-default-after-stqtrace-filter.json`: trace-off default smoke。desktop 7367 ms、OK transition 14672 ms、inputToHidPollSuccess 58 ms、inputToX86InterruptDelivered 547 ms、`transitionAfterX86Interrupt=true`、`workerAfter.tcg.inRun=false`。trace 機能追加後も flag off では既存 default path は正常。

追加結論: 現行の store MMU trace は、STQ-only かつ実記録 0 件でも通常 path の timing / run loop を壊し得るため、default 通常 path と fused store helper call の直接比較には使えない。これは `helper_stq_mmu` が通常 path で安全/危険という証拠ではなく、計測手段の perturbation として扱う。次に通常 path の qemu_st helper 発生頻度を測るなら、store helper 毎に JS callback する trace ではなく、C 側の低オーバーヘッド counter を集計して stats 同期時にまとめて読む方式が必要。

## 2026-05-23 追加実装メモ r935-r936

r931-r934 の反省を受けて、`QEMU_WASM64_STORE_MMU_COUNTER=1` を追加した。これは store helper ごとに JS callback せず、C 側で `helper_st*_mmu` の op/size/path class/effect counter だけを加算し、`qemu_wasm64_trace_light_stats_flush()` または worker の periodic stats snapshot 時に `wasmTb.storeMmuCounter` へまとめて反映する。`vm-worker.js` 側にも `flushLightStats()` を追加し、`collectStats()` / `collectPeriodicStats()` の直前に optional export を呼ぶようにした。build は warning なしで通り、現 served artifact は JS 515,536 bytes / Wasm 43,957,079 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r935-default-store-counter.json`: default path + `STORE_MMU_COUNTER=1`。desktop 8411 ms、OK transition 15807 ms、first low diff 1006 ms、inputToHidPollSuccess 2051 ms、inputToX86InterruptDelivered 2051 ms、`transitionAfterX86Interrupt=true`、`workerAfter.tcg.inRun=false`。counter は `calls=3,875,874`、`helper_stq_mmu=3,075,119`、`helper_stl_mmu=550,360`、`helper_stb_mmu=172,578`、`helper_stw_mmu=77,812`。path は `singlePlainRam=3,865,621`、`singleSpecial=10,144`、`crossPlainRam=108`、`crossSpecial=1`、`crosspage=109`。`stq.plainRam=3,068,412`、`stq.special=6,707`、`stq.crosspage=109`。effect は `tlbFill=9,865`、`ioStateChanged=248`、`irqChanged=0`、`exceptionChanged=0`。
- `system-prep-ok-stable3-redesign-fork-r936-default-after-store-counter.json`: counter flag off smoke。desktop 7360 ms、OK transition 15789 ms、first low diff 1006 ms、inputToHidPollSuccess 59 ms、inputToX86InterruptDelivered 568 ms、`transitionAfterX86Interrupt=true`、`workerAfter.tcg.inRun=false`、`storeMmuCounter=null`、`superblockExec=null`。

追加結論: 通常 TB path では `helper_stq_mmu` が数百万回、ほぼ plain RAM path として実行されても valid ordering は保たれる。したがって r913-r923 の fused 失敗は、`helper_stq_mmu` の plain RAM store 処理そのものが一般に壊れているというより、fused dynamic module から qemu_st helper を opaque import として呼ぶときの TB 状態同期、restore、または dispatcher/CPU loop 境界の前提違いに寄った。この時点では store-helper split を暫定実用策と見ていたが、後続 r945 により helper-bearing exec 全体を診断用に戻す。根本再設計では「store helper 関数をそのまま fused import に戻す」ではなく、通常 TB path と同じ状態/restore 契約を larger-TU 内へ明示的に取り込む必要がある。

## 2026-05-23 追加実装メモ r937

同じ低オーバーヘッド counter を unsafe fused helper-bearing 条件にも載せ、counter が失敗を隠さないかを確認した。

- `system-prep-ok-stable3-redesign-fork-r937-allowhelpers-store-counter.json`: `SUPERBLOCK_EXEC=1` + `EXEC_ALLOW_HELPERS=1` + `EXEC_MAX_CALLS=4` + `EXEC_MIN_TBS=3` + `STORE_MMU_COUNTER=1`。desktop 7371 ms、transition は 45847 ms timeout、first low diff 1003 ms、inputToHidPollSuccess 20 ms、inputToX86InterruptDelivered は null、`transitionAfterX86Interrupt=false`、`workerAfter.tcg.inRun=true`。superblock exec は `calls=2`、`totalTbs=6`、`totalActualTbs=6`、called chain はどちらも `helper_stq_mmu` import を含む MMU helper-bearing dispatcher。
- r937 の counter は `calls=18,000`、`helper_stq_mmu=15,048`、`helper_stl_mmu=1,671`、`helper_stb_mmu=767`、`helper_stw_mmu=509`。path は `singlePlainRam=17,969`、`singleSpecial=31`、`crosspage=0`。`stq.plainRam=15,031`、`stq.special=17`。effect は `tlbFill=24`、`ioStateChanged=7`、`irqChanged=0`、`exceptionChanged=0`。

追加結論: counter は unsafe fused failure を隠さず、r913-r917 と同じく store helper traffic はほぼ plain RAM だった。一方 r935 では通常 TB path が 300 万回超の plain RAM `helper_stq_mmu` を安全に処理しているため、失敗の差分は store helper path の内容ではなく、2 回だけ実行された fused helper-bearing dispatcher が標準 TB execution と同じ状態同期契約を満たしていない点にさらに絞られる。

## 2026-05-23 追加実装メモ r938-r944

store helper failure が `ctx.do_init` / `BLOCK_IDX` 初期化粒度で説明できるかを切るため、既存の `QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT=1` を unsafe helper-bearing 条件に再適用した。そのうえで store-helper 境界をコードへ反映し、`QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS=1` だけでは store MMU helper TB を既定で split するようにした。従来の危険条件を再現したい場合だけ `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_STORE_HELPERS=1` を追加する。build は warning なしで通り、現 served artifact は JS 515,536 bytes / Wasm 43,958,581 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r938-allowhelpers-direct-store-counter.json`: direct-block-init + store counter。desktop 7368 ms、OK transition 16901 ms、inputToHid/inputToX86 1911 ms、`transitionAfterX86Interrupt=true`。exec は 4 calls / 13 actual TB。2本目の called chain は `helper_ldq_mmu` + `helper_stq_mmu` import を含んだが、run 全体は正常完了した。
- `system-prep-ok-stable3-redesign-fork-r939-allowhelpers-direct-store-counter-repeat.json`: 同条件 repeat。desktop 7366 ms 後、45754 ms timeout。exec は 1 call / 3 actual TB。called chain は `helper_ldq_mmu` / `helper_ldub_mmu` / `helper_ldul_mmu` / `helper_stq_mmu` を含む direct-block-init dispatcher。`helper_stq_mmu=15049`、`stq.plainRam=15032`。direct-block-init は失敗を安定して防ぐものではない。
- `system-prep-ok-stable3-redesign-fork-r940-direct-helpertrace-store-counter.json`: direct-block-init + helper trace + maxCalls 1。OK transition 14651 ms。called chain は `helper_ldq_mmu` + `helper_stq_mmu` import ありだが `helperTrace.calls=0`。import presence だけでは壊れないことを再確認した。
- `system-prep-ok-stable3-redesign-fork-r941-direct-helpertrace-store-counter-max4.json`: direct-block-init + helper trace + maxCalls 4。45976 ms timeout。exec は 2 calls / 6 actual TB。2本目の 3-TB chain で `helper_stq_mmu` が 1 回だけ実行され、`before=normal` / `after=normal`、`retaddrLow=37609532`、`addrLow=814374336`、`oi=82020`、`valueLow=48`、TB index 2 offset 188。ctx は helper 前後で `tbPtr/doInit/runTbs` 変化なし、helper 後に TB body は完了して `runTbs=3` まで進んだ。それでも timeout した。
- `system-prep-ok-stable3-redesign-fork-r942-allowhelpers-default-store-split.json`: 新 gate 後、`EXEC_ALLOW_HELPERS=1` だけで store-helper split が既定化されることを helper trace 付きで確認。desktop 7363 ms、OK transition 15889 ms、inputToHid 22 ms、inputToX86 555 ms、`transitionAfterX86Interrupt=true`、exec 64 calls / 137 actual TB。build reason は `store-helper-split=9718`、`compileOk=512`。store helper を明示許可しない allow-helper 実験が、この計測条件では安全側に戻った。
- `system-prep-ok-stable3-redesign-fork-r943-allow-storehelpers-repro.json`: `EXEC_ALLOW_STORE_HELPERS=1` を明示すると従来の危険条件が再現。desktop 7389 ms 後、45906 ms timeout、inputToHid 21 ms、X86 interrupt delivery null、`inRun=true`。exec は 2 calls / 6 actual TB、2本目は r941 と同じ 4-helper + `helper_stq_mmu` chain。`store-helper-split` は null。
- `system-prep-ok-stable3-redesign-fork-r944-default-after-allowstore-gate.json`: default-off smoke。desktop 7371 ms、OK transition 15819 ms、inputToHid 63 ms、inputToX86 607 ms、`transitionAfterX86Interrupt=true`、`superblockExec=null`、`storeMmuCounter=null`。

追加結論: direct-block-init は一部 chain では安全に見えるが、実 `helper_stq_mmu` call を含む 4-helper mixed MMU chain では失敗を防げない。したがって主因は単純な `ctx.do_init` 初期化不足ではない。現実的な設計変更として、helper-bearing superblock exec は store helper TB を既定で split し、store helper import を fused 実行へ戻す場合は `EXEC_ALLOW_STORE_HELPERS=1` で明示的な危険実験として扱うことにした。ただし r942 は helper trace 付きの単発 OK であり、helper-bearing exec 全体を production-safe とみなす根拠にはしない。根本再設計の焦点は、mixed MMU helper chain の fused dispatcher が helper 正常復帰後も標準 TB execution と同じ状態同期契約を満たすようにすること、または qemu_st を helper import ではなく larger-TU semantics へ下ろすこと。

## 2026-05-23 追加実装メモ r945-r946

r942 の store-helper split gate を、helper trace / store counter なしの実用寄り条件で再測した。あわせて `EXEC_ALLOW_HELPERS` を付けない helper-free superblock exec も同じ artifact で smoke し、安全境界を引き直した。

- `system-prep-ok-stable3-redesign-fork-r945-allowhelpers-store-split-no-helpertrace.json`: `SUPERBLOCK_EXEC=1` + `EXEC_ALLOW_HELPERS=1` + store-helper split、helper trace なし。desktop 7360 ms 後、transition は 45764 ms timeout。first low diff は 1003 ms、HID は 3 ms、x86 interrupt delivery は 5 ms、interrupt handled は 17 ms で到達したが、display transition は閾値に届かず `transitionAfterX86Interrupt=false`。timeout 時は `workerAfter.tcg.inRun=true`。superblock exec は 28 calls / 81 actual TB、build は `compileOk=35`、`store-helper-split=85`。called chain は store helper import を含まないが、`helper_ldq_mmu` + `cc_compute_all`、`helper_ldq_mmu` 単独、`helper_ldq_mmu` / `helper_ldub_mmu` / `helper_ldul_mmu` などの load/cc MMU helper-bearing chain と helper-free chain が混在した。
- `system-prep-ok-stable3-redesign-fork-r946-helperfree-exec64-min2-no-helpertrace.json`: 同じ artifact で `EXEC_ALLOW_HELPERS` なしの helper-free superblock exec を確認。desktop 7378 ms、OK transition 15799 ms、inputToHid 22 ms、inputToX86 489 ms、`transitionAfterX86Interrupt=true`、`workerAfter.tcg.inRun=false`。exec は 64 calls / 178 actual TB。build は `compileOk=427`、`cacheHits=998`、`import-limit=20921` で helper-bearing chain を既定拒否し、called recent の helper class は `none` のみ。

追加結論: store-helper split は必要だが十分ではない。r945 により、`EXEC_ALLOW_HELPERS=1` は store helper を split しても helper trace なしの実用条件では timeout し得ることが分かった。r942 の OK は helper trace の perturbation、または単発の良い run として扱い、load/cc/read helper-bearing superblock exec も production-safe とは扱わない。短期の実用安全境界は `EXEC_ALLOW_HELPERS` なしの helper-free superblock exec、または default-off である。`EXEC_ALLOW_HELPERS=1` と `EXEC_ALLOW_STORE_HELPERS=1` はどちらも根本原因再現・診断用の opt-in として残し、性能改善の本線は helper/ldst/cc semantics を標準 TB execution と同じ契約で larger-TU / translator 側へ取り込む redesign に戻す。

## 2026-05-23 追加実装メモ r947-r953

r945 の失敗を、helper class と call-limit の両面から追加で切り分けた。

- `system-prep-ok-stable3-redesign-fork-r947-allowhelpers-store-split-require-ldq-no-helpertrace.json`: `EXEC_ALLOW_HELPERS=1` + store-helper split + `REQUIRE_LDQ_MMU=1`。desktop 7362 ms、OK transition 14648 ms、inputToHid 21 ms、inputToX86 477 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 141 actual TB。called recent は `mmu+cc=13`、`mmu=17` で、`helper_ldq_mmu`、`helper_ldul_mmu`、`helper_ldub_mmu`、`cc_compute_all` などを含むが、run は正常完了した。したがって `helper_ldq_mmu` を含む load-helper chain 一般だけでは r945 の timeout を説明できない。
- `system-prep-ok-stable3-redesign-fork-r948-allowhelpers-store-split-no-helpertrace-repeat.json`: r945 と同条件 repeat。desktop 7372 ms 後、45703 ms timeout。inputToHid 6 ms、inputToX86 8 ms、interrupt handled 21 ms まで到達したが display transition は null、`inRun=true`。exec は r945 と同じ 28 calls / 81 actual TB、build は `compileOk=35`、`cacheHits=33`、`store-helper-split=85`。called sequence も同型で、前半は `helper_ldq_mmu` / `cc_compute_all`、中盤は helper-free 4-TB chain、後半は `helper_ldq_mmu` / `helper_ldub_mmu` / `helper_ldul_mmu` 系の mixed MMU chain。
- `system-prep-ok-stable3-redesign-fork-r949-allowhelpers-store-split-no-helpertrace-max11.json`: 同条件で `EXEC_MAX_CALLS=11`。OK transition 15783 ms、exec 11 calls / 24 actual TB、`call-limit=1`、`inRun=false`。初期 helper-bearing calls だけでは timeout しなかった。
- `system-prep-ok-stable3-redesign-fork-r950-allowhelpers-store-split-no-helpertrace-max21.json`: `EXEC_MAX_CALLS=21`。OK transition 16945 ms、exec 21 calls / 44 actual TB、`call-limit=1`。r945/r948 の helper-free 連続部分まで含めても timeout しなかった。
- `system-prep-ok-stable3-redesign-fork-r951-allowhelpers-store-split-no-helpertrace-max22.json`: `EXEC_MAX_CALLS=22`。OK transition 14668 ms、exec 22 calls / 46 actual TB、`call-limit=1`。
- `system-prep-ok-stable3-redesign-fork-r952-allowhelpers-store-split-no-helpertrace-max23.json`: `EXEC_MAX_CALLS=23`。OK transition 15766 ms、exec 23 calls / 48 actual TB、`call-limit=1`。
- `system-prep-ok-stable3-redesign-fork-r953-allowhelpers-store-split-no-helpertrace-max28.json`: `EXEC_MAX_CALLS=28`。OK transition 18097 ms、exec 28 calls / 58 actual TB、`call-limit=1`、`inRun=false`。同じ 28 calls 近辺でも、call-limit に到達して通常 path へ戻る条件では timeout しなかった。

追加結論: r945/r948 の failure は再現性があるが、単一の `helper_ldq_mmu` chain、初期 11 calls、helper-free 連続部分、または 28 calls という回数だけでは説明できない。`MAX_CALLS=28` で call-limit に到達すると回復する一方、`MAX_CALLS=64` では 28 calls 後に `inRun=true` のまま display progress を失うため、危険点は「特定 helper call 1 回」よりも、helper-bearing fused exec を継続可能な状態にしたまま dispatcher/probe/liveness 契約が崩れることに寄った。これは helper-bearing exec を production path に戻さない判断をさらに強める。次の実装候補は、診断用に helper-bearing chain 実行後の targeted circuit-breaker を追加し、call-limit と同じ回復効果を chain class 単位で再現できるかを測ること。ただし性能改善の本線は変わらず、helper/ldst/cc semantics を fused import ではなく larger-TU / translator 側の明示契約へ移すこと。

## 2026-05-23 追加実装メモ r954-r955

r947-r953 の結果を受け、診断用 circuit-breaker `QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN=1` を追加した。これは helper import を持つ fused chain が `called` された時点で `wasmTb.superblockExec.disableAfterHelperChainTriggered` を立て、以後の superblock exec を `disabled` として通常 path へ戻す。store helper の実 call を待つ既存 `DISABLE_AFTER_STORE_HELPER` より手前で、chain metadata の helper class だけを使って止める。

実装は `tcg/wasm64.c` のみ。`wasm64_superblock_exec_js_stats()` が called sample の `helperClass != none` を見て `disableAfterHelperChainLast` を記録し、C 側 `wasm64_try_superblock_exec()` が次回 entry で flag を見て superblock exec を sparse report 付きで拒否する。build は通り、served artifact は JS 516,493 bytes / Wasm 43,960,286 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r954-allowhelpers-disable-after-helper-chain.json`: r948 型の条件に `DISABLE_AFTER_HELPER_CHAIN=1` を追加。desktop 7370 ms、OK transition 16990 ms、inputToHid 25 ms、inputToX86 508 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 1 call / 2 actual TB のみで、その後 `disabled=5999`。trigger は `helperClass=mmu`、imports は `helper_ldul_mmu` / `helper_ldub_mmu`、build key は `dispatcher|do-init|continue-helper|no-trace-ctx|23de940:708|23dee00:709`。
- `system-prep-ok-stable3-redesign-fork-r955-default-after-helper-chain-disable-flag.json`: flag off default smoke。desktop 7368 ms、OK transition 15794 ms、inputToHid 65 ms、inputToX86 592 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、superblock stats は null。

追加結論: targeted circuit-breaker は r948 型 timeout を回避した。これにより、失敗は helper-bearing chain の metadata/dispatch 後に superblock exec を続ける liveness contract の問題としてさらに絞られる。一方、r954 は 1 call 後に 5999 回 disabled へ落ちており、性能改善ではない。根本再設計では「helper-bearing prefix を少しだけ許す」方向ではなく、helper/ldst/cc を含む larger-TU が通常 TB path と同じ exit/check/restore 契約を持つようにする必要がある。

## 2026-05-23 追加実装メモ r956-r957

r954 の永続 disable は強すぎるため、より実用に近い診断として `QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN=1` を追加した。helper-bearing fused chain が `called` されたら `skipAfterHelperChainPending` を立て、次回の superblock dispatch だけを `disabled` として通常 single-TB path に戻す。その後は再び superblock exec を許可する。これは「helper chain 後に通常 TB boundary を 1 回挟む」だけで liveness が回復するかを見るための one-shot skip である。

build は通り、served artifact は JS 517,646 bytes / Wasm 43,962,122 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r956-allowhelpers-skip-after-helper-chain.json`: r948 型の条件に `SKIP_AFTER_HELPER_CHAIN=1` を追加。desktop 7360 ms 級、OK transition 15772 ms、inputToHid 23 ms、inputToX86 490 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 138 actual TB まで継続し、`skipAfterHelperChainTriggers=54`、`skipAfterHelperChainSkips=54`、`call-limit=1`。called recent は `mmu=17`、`mmu+cc=12` で、helper-bearing exec を続けながら timeout を避けた。
- `system-prep-ok-stable3-redesign-fork-r957-default-after-helper-chain-skip-flag.json`: flag off default smoke。OK transition 12367 ms、inputToHid 57 ms、inputToX86 565 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、superblock stats は null。

追加結論: one-shot skip は r954 の永続 disable と違い、helper-bearing superblock exec を 64 calls まで続けつつ r948 型 timeout を回避した。これにより、根本問題は helper import の存在や load-helper 実行そのものではなく、helper-bearing chain 後に通常 TB path と同等の boundary/check を挟まずに fused exec admission を続けることへさらに絞られる。短期診断としては「helper-bearing chain の後は少なくとも 1 TB を通常 path で実行する」契約を検証対象にする価値がある。ただしこれは 15-16 秒級で性能改善にはなっていないため、最終 redesign は helper/ldst/cc を含む larger-TU 内に同等の exit/check/restore point を明示的に持たせる方向である。

## 2026-05-23 追加実装メモ r958-r960

r956 の one-shot skip を repeat し、さらに store helper を明示許可する旧危険条件にも適用した。

- `system-prep-ok-stable3-redesign-fork-r958-allowhelpers-skip-after-helper-chain-repeat.json`: r956 repeat。desktop 8144 ms、OK transition 19290 ms、inputToHid 19 ms、inputToX86 550 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 137 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=51`、`call-limit=1`。r956 より遅いが valid ordering は維持したため、one-shot boundary は単発外れ値ではない。
- `system-prep-ok-stable3-redesign-fork-r959-allow-storehelpers-skip-after-helper-chain.json`: 旧 danger flag `EXEC_ALLOW_STORE_HELPERS=1` を戻し、one-shot skip も有効化。desktop 7374 ms 後、45934 ms timeout。inputToHid 9 ms、inputToX86 229 ms、interrupt handled 229 ms まで到達したが display transition は null、`inRun=true`。exec は 24 calls / 53 actual TB、`skipAfterHelperChainTriggers=22`、`skipAfterHelperChainSkips=22`。called chain には `helper_stq_mmu` / `helper_stl_mmu` / `helper_stb_mmu` を含むものが混在した。
- `system-prep-ok-stable3-redesign-fork-r960-allow-storehelpers-skip-after-helper-chain-store-counter.json`: r959 に `STORE_MMU_COUNTER=1` を追加。desktop 7372 ms 後、45875 ms timeout。HID は 21 ms で入ったが x86 interrupt delivery は null、`inRun=true`。exec は 3 calls / 8 actual TB、`skipAfterHelperChainTriggers=2`、`skipAfterHelperChainSkips=2`。counter は `calls=18,000`、`helper_stq_mmu=15,048`、`stq.plainRam=15,031`、`tlbFill=24`、`ioStateChanged=7`、`irqChanged=0`、`exceptionChanged=0` で、r937 と同じくほぼ plain RAM store helper traffic だった。

追加結論: one-shot normal-TB boundary は store-helper split 後の load/cc helper-bearing exec には再現性を持って効くが、qemu_st helper TB を fused import に戻す旧危険条件には不十分である。store helper 実行が入ると、1 回通常 path を挟んでも 31-45 秒級 timeout は残る。したがって redesign 契約は二層に分けるべきである。load/cc helper-bearing chain については「helper chain 後に normal TB boundary/check を挟む」ことで liveness を保てる可能性がある。一方 qemu_st helper については、opaque import として fused 実行へ戻すのではなく、store semantics を larger-TU/translator 内に下ろすか、通常 TB path と同じ store-side state/restore 契約を明示実装するまで split boundary のまま残す必要がある。

## 2026-05-23 追加実装メモ r961-r968

r956/r958 の one-shot skip が診断用 stats に依存していないかを確認した。最初に `TRACE_STATS` と `SUPERBLOCK_BUILD_HELPER_STATS` を外した r961 を測ったところ OK だったが、コード確認で `summarizeHelpers(modules)` が helper-weight 集計の中に入っており、`helperClass` が作られず `SKIP_AFTER_HELPER_CHAIN` 自体が発火していないことが分かった。そのため `helperClass` / `helperNames` の分類 metadata は常時作り、`helperWeights` 集計だけを `SUPERBLOCK_BUILD_HELPER_STATS` に残すように分離した。

- `system-prep-ok-stable3-redesign-fork-r961-practical-skip-no-helperstats.json`: 修正前の軽量条件。OK transition 14657 ms、exec 64 calls / 138 actual TB だが、`skipAfterHelperChainTriggers=null`、called recent の `helperClass=null`、`helperWeights=null`。これは skip の成功ではなく、分類 metadata が無効化されていた false-positive と扱う。
- `system-prep-ok-stable3-redesign-fork-r962-practical-skip-no-helperstats-after-metadata-split.json`: metadata 分離後、同じ軽量条件を再測定。`helperWeights=null` のまま `skipAfterHelperChainTriggers=18`、`skipAfterHelperChainSkips=18` は出たが、45739 ms timeout、`inRun=true`、exec は 28 calls / 81 actual TB で停止した。one-shot skip は診断 perturbation なしの実用条件ではまだ弱い。
- `system-prep-ok-stable3-redesign-fork-r963-tracestats-skip-no-helperweights.json`: `TRACE_STATS=1` だけ戻し、helper-weight 集計は off。OK transition 14775 ms、64 calls / 137 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=51`、`helperWeights=false`。
- `system-prep-ok-stable3-redesign-fork-r964-helperweights-skip-no-tracestats.json`: `SUPERBLOCK_BUILD_HELPER_STATS=1` だけ戻し、`TRACE_STATS` は off。OK transition 14768 ms、64 calls / 136 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=51`。r963/r964 から、診断による JS-side overhead/perturbation が one-shot skip を成功側へ寄せていた可能性が高い。
- `QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN_COUNT=N` を追加した。`SKIP_AFTER_HELPER_CHAIN=1` のとき、helper-bearing called chain 後に次の superblock dispatch を N 回 skip し、通常 path の cooldown を明示的に挟む。この時点では既定を 1 のままにしていた。
- `system-prep-ok-stable3-redesign-fork-r965-light-skip-helper-chain-count4.json`: 軽量条件 + count=4。OK transition 16958 ms、64 calls / 139 actual TB、`skipAfterHelperChainTriggers=54`、`skipAfterHelperChainSkips=216`、`helperWeights=false`。
- `system-prep-ok-stable3-redesign-fork-r966-light-skip-helper-chain-count2.json`: 軽量条件 + count=2。OK transition 18134 ms、64 calls / 137 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`、`helperWeights=false`。
- `system-prep-ok-stable3-redesign-fork-r967-light-skip-helper-chain-count2-repeat.json`: count=2 repeat。OK transition 14671 ms、64 calls / 136 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`、`helperWeights=false`。
- `system-prep-ok-stable3-redesign-fork-r968-default-after-helper-chain-count-flag.json`: default smoke。OK transition 12368 ms、`inRun=false`、superblock exec stats は null。

追加結論: r956/r958 の「one-shot で十分」という結論は診断 perturbation 込みの暫定結果だった。軽量実行では count=1 は r962 で再び timeout し、count=2 の明示 cooldown が r966/r967 で反復成功した。短期契約は「helper-bearing load/cc fused chain の後は 1 TB ではなく少なくとも 2 回の superblock admission を通常 path に戻す」と修正する。ただし qemu_st helper import は r959/r960 の通り別問題として危険なままで、store helper TB は larger-TU 側に store semantics を移すまで split boundary を維持する。

## 2026-05-23 追加実装メモ r969-r971

r966/r967 の結果に合わせ、`SKIP_AFTER_HELPER_CHAIN=1` の既定 cooldown を 1 から 2 に変更した。`QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN_COUNT` を明示した場合はその値を使うが、未指定の実用既定を短期契約と一致させるためである。build は通り、served artifact は JS 517,954 bytes / Wasm 43,962,430 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r969-light-skip-helper-chain-default-count2.json`: count を明示せず、軽量条件 + `SKIP_AFTER_HELPER_CHAIN=1` のみ。OK transition 14641 ms、inputToHid 20 ms、inputToX86 465 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 137 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`、`skipAfterHelperChainConfiguredSkips=2`、`call-limit=1`。`helperWeights=false` のままなので、診断集計なしで既定 count=2 が効いた。
- `system-prep-ok-stable3-redesign-fork-r970-default-after-skip-default-count2.json`: default-off smoke。OK transition 13517 ms、`transitionAfterX86Interrupt=true`、`inRun=false`、superblock exec stats は null。
- `system-prep-ok-stable3-redesign-fork-r971-allow-storehelpers-skip-default-count2.json`: `EXEC_ALLOW_STORE_HELPERS=1` を戻し、既定 count=2 の skip を適用。45932 ms timeout、inputToHid 9 ms、inputToX86 10 ms、interrupt handled 23 ms まで到達したが display transition は null、`inRun=true`。exec は 3 calls / 8 actual TB、`skipAfterHelperChainTriggers=2`、`skipAfterHelperChainSkips=4`、`skipAfterHelperChainConfiguredSkips=2`。called chain には `helper_ldq_mmu` + `helper_stq_mmu`、および `helper_ldul_mmu` / `helper_ldub_mmu` / `helper_stq_mmu` / `helper_ldq_mmu` を含むものがあり、store helper import を戻す危険性は count=2 でも残った。

追加結論: helper-bearing load/cc superblock exec の短期診断 flag は、`SKIP_AFTER_HELPER_CHAIN=1` 単体で 2-admission cooldown を持つようになった。これで r966/r967 の明示 count=2 と同じ契約を通常の opt-in flag に反映できた。一方、r971 により store helper split の制約は変わらないことも確認した。

## 2026-05-23 追加実装メモ r972-r973

`TRACE_RUNTIME` と `SUPERBLOCK_STATS` を外した最小 opt-in でも superblock 実行が成立するかを確認した。コード上は `QEMU_WASM64_SUPERBLOCK_EXEC=1` が build gate を開き、transition metadata も有効にするため、`QEMU_WASM64_SUPERBLOCK_STATS` はこの branch の C 側では必須ではない。実測でも、trace stats なし、helper-weight なしで動作した。

- `system-prep-ok-stable3-redesign-fork-r972-minimal-skip-default-count2-no-traceruntime.json`: `SUPERBLOCK_EXEC=1` + `EXEC_ALLOW_HELPERS=1` + `SKIP_AFTER_HELPER_CHAIN=1`、ただし `TRACE_RUNTIME` / `SUPERBLOCK_STATS` / helper-weight stats は指定しない。OK transition 16983 ms、inputToHid 20 ms、inputToX86 503 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 135 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`、`skipAfterHelperChainConfiguredSkips=2`、`call-limit=1`。`helperWeights=false`、`trace=null`。
- `system-prep-ok-stable3-redesign-fork-r973-minimal-helperfree-exec-default-count2-artifact.json`: `SUPERBLOCK_EXEC=1` のみの helper-free 最小 opt-in。OK transition 14669 ms、`transitionAfterX86Interrupt=true`、`inRun=false`。exec は 64 calls / 177 actual TB、called class は `none` のみ、build reason は `import-limit=20447` で helper-bearing chains を拒否した。`helperWeights=false`、`trace=null`。

追加結論: superblock exec の現在の opt-in path は trace runtime/stats に依存せずに起動できる。ただし build/exec の lightweight stats object は `SUPERBLOCK_EXEC` 自体で作られるため、これは「診断サンプルなし」の確認であって「全 stats object なし」の確認ではない。性能面では r972/r973 も 14-17 秒級で、G2 改善ではなく liveness/契約確認に留まる。

## 2026-05-23 追加実装メモ r974-r981

現行 artifact で inline-body / semantic-superblock 方向を再測定した。過去の r874-r888 で inline-body parser は成立し、helper-free は安全だが速くないこと、helper-bearing は store helper を含む chain で unsafe になることが分かっていた。今回は store-helper split と helper-chain cooldown が入った後の envelope を確認した。

- `system-prep-ok-stable3-redesign-fork-r974-minimal-inlinebody-helperfree.json`: `SUPERBLOCK_EXEC=1` + `SUPERBLOCK_INLINE_BODY=1`、helper-free 最小 opt-in。OK transition 15811 ms、`inRun=false`。exec は 64 calls / 181 actual TB、called class は `none` のみ、called sample は `inlineBody=true`。build は attempted/compileOk 443、parseFail 0、cacheHits 1024。安全だが dispatcher/helper-free より速くない。
- `system-prep-ok-stable3-redesign-fork-r975-minimal-inlinebody-allowhelpers-skip-count2.json`: inline-body + `EXEC_ALLOW_HELPERS=1` + `SKIP_AFTER_HELPER_CHAIN=1`。OK transition 12368 ms、`inRun=false`。exec は 64 calls / 137 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`、called class は `mmu=18`、`mmu+cc=7`、`none=10`。called sample はすべて `inlineBody=true`。build は 512/512 compile OK、parseFail 0。
- `system-prep-ok-stable3-redesign-fork-r976-minimal-inlinebody-allowhelpers-skip-count2-repeat.json`: r975 repeat。OK transition 14662 ms、`inRun=false`、64 calls / 135 actual TB、`skipAfterHelperChainTriggers=51`、`skipAfterHelperChainSkips=102`。r975 の 12.4s 級は性能改善としては再現不足だが、安全 ordering は再現した。
- `system-prep-ok-stable3-redesign-fork-r977-minimal-inlinebody-allowhelpers-no-skip.json`: inline-body + helper allowed、cooldown なし。OK transition 14639 ms、`inRun=false`、64 calls / 137 actual TB。called class は `mmu=18`、`mmu+cc=7`、`none=10`、すべて inline body。dispatcher 版の r945/r948 と違い、64-call 上限では cooldown なしでも timeout しなかった。
- `system-prep-ok-stable3-redesign-fork-r978-minimal-inlinebody-allowhelpers-no-skip-repeat.json`: r977 repeat。OK transition 12483 ms だが `workerAfter.tcg.inRun=true`、64 calls / 136 actual TB。display ordering は valid だが、最終 run state には揺れが残る。
- `system-prep-ok-stable3-redesign-fork-r979-minimal-inlinebody-allowhelpers-no-skip-max256.json`: r977 の maxCalls を 256 へ拡大。45890 ms timeout、`inRun=true`。exec は 139 calls / 314 actual TB まで進んだが display transition に到達せず、call-limit にも届かなかった。
- `system-prep-ok-stable3-redesign-fork-r980-minimal-inlinebody-allowhelpers-skip-count2-max256.json`: max256 に count=2 cooldown を追加。45808 ms timeout、`inRun=true`。exec は 153 calls / 349 actual TB、`skipAfterHelperChainTriggers=129`、`skipAfterHelperChainSkips=258`。cooldown だけでは長時間の helper-bearing inline-body exec を安全にしない。
- `system-prep-ok-stable3-redesign-fork-r981-minimal-inlinebody-allowhelpers-no-skip-max128.json`: r977 の maxCalls を 128 へ拡大。OK transition 14700 ms、`inRun=false`、128 calls / 288 actual TB、`call-limit=1`。called class は `mmu=26`、`mmu+cc=6`、`none=3`、`cc=1`。

追加結論: inline-body は現行 dispatcher より helper-bearing store-split chain の安全域が広い。dispatcher は r945/r948 で 28 calls / 81 TB 付近から timeout したが、inline-body は 64 calls、さらに max128 で 128 calls / 288 TB まで valid ordering を維持した。一方 max256 は 139-153 calls 付近で timeout し、cooldown でも防げなかった。したがって semantic-superblock 方向は有望だが、現状の ad hoc inline-body は「短い bounded execution なら安全」な診断 prototype に留まる。次の根本実装では、単純に call cap を上げるのではなく、長時間 helper-bearing inline-body 実行で失われる display progress の boundary、または translator-level larger TU に通常 TB と同等の periodic exit/check/restore point を設計する必要がある。

## 2026-05-23 追加実装メモ r982-r985

r981/r979 の境界を狭めたうえで、inline-body helper-bearing chain だけを budget 化する診断 gate `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_CALL_BUDGET=N` を追加した。これは global call cap ではなく、inline-body の helper-bearing called chain を N 回実行した後、同じ inline helper-bearing build/cache entry を `inline-helper-budget` outcome で拒否する。helper-free inline-body と通常 path は残るため、長時間実行の危険が helper-bearing semantic body の累積にあるかを分けられる。build は通り、served artifact は JS 519,220 bytes / Wasm 43,963,696 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r982-minimal-inlinebody-allowhelpers-no-skip-max160.json`: r977 の maxCalls を 160 へ拡大。45727 ms timeout、`inRun=true`。exec は 141 calls / 319 actual TB で、r979 max256 と同じく call-limit に届かず display transition を失った。境界は max128 OK と 139-141 calls timeout の間にある。
- `system-prep-ok-stable3-redesign-fork-r983-inlinebody-helper-budget96-max256.json`: inline-body + helper allowed + max256 に `INLINE_HELPER_CALL_BUDGET=96` を追加。OK transition 12370 ms、`inRun=false`、256 calls / 627 actual TB、`call-limit=1`。`inlineHelperChainCalls=96`、`inlineHelperBudgetExhausted=true`、build は `inline-helper-budget=56659` rejects を記録しつつ、helper-free/通常 path で valid ordering を維持した。
- `system-prep-ok-stable3-redesign-fork-r984-inlinebody-helper-budget96-max256-repeat.json`: r983 repeat。OK transition 13557 ms、`inRun=false`、256 calls / 626 actual TB、`inlineHelperChainCalls=96`、`inlineHelperBudgetExhausted=true`、`inline-helper-budget=55254`。r983 の結果は単発ではない。
- `system-prep-ok-stable3-redesign-fork-r985-default-after-inline-helper-budget-gate.json`: default-off smoke。OK transition 13554 ms、inputToHid/inputToX86 1940/1941 ms の入力配送外れ値はあるが、`transitionAfterX86Interrupt=true`、`inRun=false`、superblock exec stats は null。

追加結論: r982 で max160 も timeout したため、inline-body helper-bearing の危険域は 128 calls を少し越えたところにある。一方 r983/r984 で helper-bearing inline-body だけを 96 calls で止めると、max256 でも 626-627 TB まで進み valid ordering を維持した。これは「semantic body 自体が無条件に unsafe」ではなく、helper-bearing semantic body を長時間連続 admission し続けることが危険で、helper-free semantic body と通常 path へ戻す設計なら広い実行窓を取れることを示す。次の redesign は、この診断 budget を固定 cap として残すのではなく、helper/ldst/cc semantic region に周期的な exit/check/restore point または revalidation boundary を設け、budget 到達時に helper-bearing region を再武装できる形へ進めるべきである。

## 2026-05-23 追加実装メモ r986-r992

`QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_REJECTS=N` と `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET=N` を追加した。helper-bearing inline-body budget が exhausted した後、N 回の `inline-helper-budget` reject を挟むと `inlineHelperBudgetExhausted` を解除し、再武装後は `REARM_BUDGET` が指定されていれば元の budget ではなく小さい budget で helper-bearing inline-body を再許可する。build は通り、served artifact は JS 520,736 bytes / Wasm 43,965,212 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r986-inlinebody-helper-budget96-rearm4096-max256.json`: `budget=96`、`rearmRejects=4096`、rearm 後も budget 96。45999 ms timeout、`inRun=true`。1 回 rearm した後に 173 calls / 430 actual TB で display progress を失った。4096 rejects は rearm が早すぎる。
- `system-prep-ok-stable3-redesign-fork-r987-inlinebody-helper-budget96-rearm32768-max256.json`: `rearmRejects=32768`。OK transition 7879 ms、`inRun=false`、256 calls / 644 actual TB、`inlineHelperBudgetRearms=1`。G2 閾値級の単発結果だが、次の r988 で再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r988-inlinebody-helper-budget96-rearm32768-max256-repeat.json`: r987 repeat。45718 ms timeout、`inRun=true`、199 calls / 494 actual TB。1 回 rearm 後に display progress を失った。full budget 96 を再武装するモデルは不安定。
- `system-prep-ok-stable3-redesign-fork-r989-inlinebody-helper-budget96-rearm32768-rebudget8-max256.json`: rearm 後 budget を 8 に制限したが、budget 到達前の 61 calls / 129 actual TB で timeout。rearm モデル自体の評価には使いにくい外れ値。
- `system-prep-ok-stable3-redesign-fork-r990-inlinebody-helper-budget96-max256-after-rearmcode.json`: rearm code 後の budget-only control。OK transition 15814 ms、`inRun=false`、256 calls / 627 actual TB、`inlineHelperBudgetExhausted=true`。rearm code 追加だけでは budget-only の安全性は壊していない。
- `system-prep-ok-stable3-redesign-fork-r991-inlinebody-helper-budget96-rearm32768-rebudget8-max256-repeat.json`: r989 同条件 repeat。OK transition 15786 ms、`inRun=false`、256 calls / 628 actual TB、`inlineHelperBudgetRearms=1`、rearm 後 `inlineHelperBudgetCurrentLimit=8` で再び exhausted。小さい rearm budget は成立し得るが、r989 のような揺れが残る。
- `system-prep-ok-stable3-redesign-fork-r992-default-after-inline-helper-rearm-budget.json`: default-off smoke。OK transition 14652 ms、inputToHid/inputToX86 1978 ms の入力配送外れ値はあるが、`transitionAfterX86Interrupt=true`、`inRun=false`、superblock exec stats は null。

追加結論: re-arm の方向は可能性があるが、現行の reject-count だけを boundary とみなすモデルはまだ弱い。早い rearm は明確に unsafe、遅い rearm でも full budget を戻すと不安定で、小さい rearm budget なら r991 で max256 を完走できたが r989 のような timeout が残る。したがって redesign で必要なのは「一定回数 reject したら再許可」ではなく、通常 TB と同等の状態同期・timer/device progress・host-event check を実際に通過したことを証明できる revalidation boundary である。

## 2026-05-23 追加実装メモ r993-r1000

reject-count より強い boundary を試すため、`tcg_qemu_tb_exec()` の通常 TCI/Wasm 実行分岐だけに revalidation hook を追加した。superblock dispatch / trace dispatch では呼ばず、通常 path を実際に通ったときだけ `wasm64_superblock_inline_helper_revalidation_boundary(kind, state_flags)` へ通知する。追加した診断 flag は次の通り。

- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_TBS=N`: helper-bearing inline budget exhaustion 後、通常 path 実行 boundary を N 回見たら re-arm する。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_EXITS=N`: そのうち `ctx.tb_ptr == NULL` で通常実行から外へ戻った exit だけを N 回見たら re-arm する。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET=N`: re-arm 後の小さい helper-bearing inline budget。今回の revalidation 測定では 8 を使った。

build は通り、served artifact は JS 523,246 bytes / Wasm 43,968,993 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r993-inlinebody-helper-budget96-normaltb128-rebudget8-max256.json`: `NORMAL_TBS=128`。45802 ms timeout、140 calls / 316 actual TB、`inlineHelperBudgetRearms=4`。last rearm は `stateFlags=17` (`tb-null` + `do-init`)。
- `system-prep-ok-stable3-redesign-fork-r994-inlinebody-helper-budget96-normaltb512-rebudget8-max256.json`: `NORMAL_TBS=512`。45780 ms timeout、140 calls / 318 actual TB、`inlineHelperBudgetRearms=4`。通常 path boundary 回数を 512 へ増やしても re-arm は十分速く複数回発火し、unsafe のまま。
- `system-prep-ok-stable3-redesign-fork-r995-inlinebody-helper-budget96-normalexit1-rebudget8-max256.json`: `NORMAL_EXITS=1`。45848 ms timeout、28 calls / 81 actual TB、budget 到達前に止まったため re-arm 評価には使いにくい外れ値。
- `system-prep-ok-stable3-redesign-fork-r996-inlinebody-helper-budget96-max256-after-normalexitcode.json`: normal-boundary code 後の budget-only control。OK transition 15893 ms、256 calls / 623 actual TB、`inlineHelperBudgetExhausted=true`。新しい hook は feature off / budget-only 安全性を壊していない。
- `system-prep-ok-stable3-redesign-fork-r997-inlinebody-helper-budget96-normalexit1-rebudget8-max256-repeat.json`: `NORMAL_EXITS=1` repeat。46007 ms timeout、142 calls / 321 actual TB、`inlineHelperBudgetRearms=4`、last rearm は `reason=normal-exit` / `stateFlags=17`。
- `system-prep-ok-stable3-redesign-fork-r998-inlinebody-helper-budget96-normalexit4-rebudget8-max256.json`: `NORMAL_EXITS=4`。45949 ms timeout、141 calls / 319 actual TB、`inlineHelperBudgetRearms=4`。
- `system-prep-ok-stable3-redesign-fork-r999-inlinebody-helper-budget96-normalexit32-rebudget8-max256.json`: `NORMAL_EXITS=32`。45805 ms timeout、139 calls / 314 actual TB、`inlineHelperBudgetRearms=4`。
- `system-prep-ok-stable3-redesign-fork-r1000-default-after-normal-boundary-rearm-code.json`: default-off smoke。OK transition 12366 ms、superblock exec stats は null。

追加結論: `tcg_qemu_tb_exec()` 内で観測できる「通常 TB を通った」「通常実行から `tb-null` で外へ戻った」だけでは、helper-bearing inline-body re-arm の十分条件にならない。`NORMAL_TBS=128/512` でも `NORMAL_EXITS=1/4/32` でも 4 回 re-arm した後に 139-142 calls / 314-321 actual TB 付近で timeout しており、budget-only の r996 だけが安定している。したがって次の revalidation は、単なる通常 path 通過回数ではなく、main loop / device timer / host-event epoch などの進行を明示的に観測する二相 checkpoint、または semantic body 内へ通常 TB と同等の exit/check/restore point を埋め込む設計が必要である。

## 2026-05-23 追加実装メモ r1001-r1010

r993-r1000 の否定結果を受けて、`util/main-loop.c` に opt-in の main-loop/timer epoch 記録を追加した。`main_loop_wait()` の最後で `qemu_clock_run_all_timers()` の戻り値を保持し、`QEMU_WASM64_MAIN_LOOP_EPOCH_STATS=1` または epoch re-arm flag がある場合だけ `globalThis.__qemuWasm64MainLoopEpoch.seq` と `timerSeq` を更新する。`tcg/wasm64.c` 側では helper-bearing inline budget exhaustion 時に `mainLoopSeq` / `timerSeq` / `hostEventSeq` の baseline を保存し、通常 path hook が再度呼ばれた時点で差分が target を満たす場合だけ re-arm するようにした。

追加した診断 flag は次の通り。

- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_MAINLOOP_EPOCHS=N`: budget exhaustion 後、main-loop epoch が N 回以上進んだことを re-arm 条件にする。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_TIMER_EPOCHS=N`: budget exhaustion 後、timer-progress epoch が N 回以上進んだことを re-arm 条件にする。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_HOST_EVENT_EPOCHS=N`: budget exhaustion 後、host-event seq が N 回以上進んだことを re-arm 条件にする。

build は通り、served artifact は JS 526,941 bytes / Wasm 43,974,098 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1001-inlinebody-helper-budget96-mainloop1-timer1-rebudget8-max256.json`: `MAINLOOP_EPOCHS=1` + `TIMER_EPOCHS=1` + rearmBudget8。OK transition 17018 ms、256 calls / 632 actual TB、`inlineHelperBudgetRearms=2`。last epoch delta は mainLoop 3 / timer 1。
- `system-prep-ok-stable3-redesign-fork-r1002-inlinebody-helper-budget96-mainloop1-timer1-rebudget8-max256-repeat.json`: r1001 repeat。OK transition 18148 ms、256 calls / 628 actual TB、`inlineHelperBudgetRearms=3`。小さい rearm slice は安全だが遅い。
- `system-prep-ok-stable3-redesign-fork-r1003-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max256.json`: rearmBudget を指定せず full budget 96 を戻す。OK transition 9038 ms、256 calls / 627 actual TB、`inlineHelperBudgetRearms=1`、last epoch delta は mainLoop 5 / timer 1。
- `system-prep-ok-stable3-redesign-fork-r1004-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max256-repeat.json`: r1003 repeat。OK transition 14678 ms、256 calls / 625 actual TB、`inlineHelperBudgetRearms=1`。9s 級は単発寄りだが、full re-arm の valid ordering は repeat した。
- `system-prep-ok-stable3-redesign-fork-r1005-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512.json`: maxCalls を 512 に拡大。OK transition 8970 ms、512 calls / 1282 actual TB、`inlineHelperBudgetRearms=2`、`call-limit=1`。
- `system-prep-ok-stable3-redesign-fork-r1006-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-repeat.json`: r1005 repeat。45888 ms timeout だが 28 calls / 81 actual TB で budget 到達前に止まったため、re-arm 評価には使いにくい既知型の外れ値。
- `system-prep-ok-stable3-redesign-fork-r1007-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-repeat2.json`: r1005 repeat2。OK transition 16904 ms、512 calls / 1199 actual TB、`inlineHelperBudgetRearms=1`。
- `system-prep-ok-stable3-redesign-fork-r1008-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max1024.json`: maxCalls 1024。45726 ms timeout だが 28 calls / 81 actual TB で budget 到達前に止まり、max1024/re-arm 自体は評価できなかった。
- `system-prep-ok-stable3-redesign-fork-r1009-inlinebody-helper-budget96-mainloop1-fullrearm-max512.json`: `MAINLOOP_EPOCHS=1` のみで timer 条件なし。45782 ms timeout、163 calls / 406 actual TB、`inlineHelperBudgetRearms=1`。last epoch delta は mainLoop 1 / timer 0 で、timer progress なしの re-arm は unsafe。
- `system-prep-ok-stable3-redesign-fork-r1010-default-after-mainloop-timer-epoch-rearm-code.json`: default-off smoke。OK transition 15798 ms、superblock exec stats は null。

追加結論: r993-r1000 の normal path count より、main-loop + timer の二相 epoch は明確に強い revalidation 証拠になった。`MAINLOOP_EPOCHS=1` だけでは r1009 が timeout し、`timerSeq=0` のまま re-arm することが危険だと分かった。一方、`MAINLOOP_EPOCHS=1` + `TIMER_EPOCHS=1` では full budget re-arm でも r1003/r1004/r1005/r1007 が valid ordering を維持し、max512 で 8.97s の G2 閾値級結果も出た。ただし r1006/r1008 のような budget 到達前 timeout 外れ値は残り、r1005/r1007 の repeat は 8.97s と 16.90s で性能揺れも大きい。したがってこの二相 epoch は redesign の有力な安全契約候補だが、完成条件ではない。次は budget 到達前 timeout 型の原因を分離しつつ、main-loop/timer epoch revalidation を semantic body 内の明示的な exit/check/restore point へ近づける必要がある。

## 2026-05-23 追加実装メモ r1011-r1019

r1006/r1008 の budget 到達前 timeout を切り分けた。失敗 run は 28 calls / 81 actual TB で止まり、`inlineHelperBudgetCurrentLimit=96` のまま budget exhaustion へ到達していなかった。recent called sample は `buildSource=unknown` に偏り、helper-bearing sample は `helper_ldq_mmu` / `helper_ldul_mmu` / `helper_ldub_mmu` / `cc_compute_all` を含む `unknown` source の inline body だった。一方 r1005/r1007 の OK run 末尾は `tci-goto-tb` helper-free が中心で、recent helper-bearing unknown chain は見えなかった。

この仮説を確認するため、追加の診断 gate を入れた。

- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_SOURCE=1`: `source=unknown` の helper-bearing inline-body candidate を `inline-helper-unknown-source` として拒否する。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE=1`: そのうち `missingInstanceTbs > 0` の candidate だけを `inline-helper-unknown-missing-source` として拒否する。
- `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE_UNTIL_BUDGET=1`: 初回 helper budget 到達前だけ `unknown + missingInstanceTbs > 0` を `inline-helper-unknown-missing-prebudget` として拒否する。

build は通り、最終 served artifact は JS 528,631 bytes / Wasm 43,975,788 bytes / worker 31,158 bytes。`git diff --check -- tcg/wasm64.c util/main-loop.c` は pass。

- `system-prep-ok-stable3-redesign-fork-r1011-inlinebody-helper-budget16-mainloop1-timer1-fullrearm-max512.json`: 初期 helper budget を 16 に下げ、mainLoop1 + timer1 + full re-arm。46022 ms timeout、403 calls / 943 actual TB、`inlineHelperChainCalls=6`、`inlineHelperBudgetRearms=1`、`inline-helper-budget=136521`。28-call 型は避けたが進行は遅く、停止した。
- `system-prep-ok-stable3-redesign-fork-r1012-inlinebody-helper-budget16-mainloop1-timer1-rebudget96-max512.json`: 初期 budget16、re-arm 後 96。45938 ms timeout、92 calls / 211 actual TB、`inlineHelperChainCalls=57`、`inlineHelperBudgetRearms=1`。早い full slice 復帰は unsafe。
- `system-prep-ok-stable3-redesign-fork-r1013-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-unique1.json`: `PLAN_MAX_UNIQUE_HELPERS=1` で multi-helper chain を避けたが 45785 ms timeout、31 calls / 65 actual TB、`inlineHelperChainCalls=17`。単一 `helper_ldq_mmu` でも再現するため unique helper 数が根本ではない。
- `system-prep-ok-stable3-redesign-fork-r1014-inlinebody-helper-budget16-mainloop1-timer1-rebudget32-max512.json`: 初期 budget16、re-arm 後 32。45801 ms timeout、95 calls / 253 actual TB、`inlineHelperChainCalls=1`、`inlineHelperBudgetRearms=2`。小さめの re-arm でも十分ではない。
- `system-prep-ok-stable3-redesign-fork-r1015-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-reject-unknown-source.json`: `unknown` source helper を全面拒否。OK transition 21527 ms、512 calls / 1370 actual TB、`inline-helper-unknown-source=642816`。timeout 型は消えるが reject が多すぎ、helper-bearing inline path を実質殺すため採用不可。
- `system-prep-ok-stable3-redesign-fork-r1016-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-reject-unknown-missing-source.json`: `unknown + missingInstanceTbs>0` だけ拒否。OK transition 18155 ms、512 calls / 1175 actual TB、`inlineHelperBudgetRearms=1`、`inline-helper-unknown-missing-source=52629`。
- `system-prep-ok-stable3-redesign-fork-r1017-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-reject-unknown-missing-source-repeat.json`: r1016 repeat。OK transition 18186 ms、512 calls / 1177 actual TB、`inline-helper-unknown-missing-source=54274`。安全寄りだが 18 秒級で、G2 改善にはならない。
- `system-prep-ok-stable3-redesign-fork-r1018-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-reject-unknown-missing-prebudget.json`: 初回 budget 到達前だけ拒否。459xx ms timeout、10 calls / 39 actual TB、`inline-helper-unknown-missing-prebudget=929`。初回 budget 到達に必要な helper-bearing progress まで削ってしまうため失敗。
- `system-prep-ok-stable3-redesign-fork-r1019-default-after-unknown-source-gates.json`: default-off smoke。OK transition 13518 ms、`inRun=false`、superblock exec stats は null。追加 gate は未指定時の通常 path を壊していない。

追加結論: budget 到達前 timeout は `unknown` source の helper-bearing inline-body、特に missing instance を含む cold-chain に強く相関する。ただし単純な拒否は性能を大きく落とす。全面拒否の r1015 は 21.5 秒、missing 限定の r1016/r1017 も 18.2 秒で、r1005 の 8.97 秒級を再現できない。prebudget 限定の r1018 は budget 到達自体を妨げて停止した。したがって unknown-source helper gate は原因切り分けとしては有効だが、完成設計ではない。次の redesign は「unknown source を名前で拒否」ではなく、source が不確かな helper-bearing semantic region でも短い exit/check/restore point を持たせ、main-loop + timer epoch の revalidation と組み合わせて early chain を安全に刻む必要がある。

## 2026-05-23 追加実装メモ r1020-r1031

r1011-r1019 の結果を受け、既存 checkpoint と class-specific budget を確認した。まず既存 `QEMU_WASM64_SUPERBLOCK_STOP_AFTER_HELPER=1` を、store-helper split / inline-body budget / main-loop+timer epoch re-arm 後の現行条件で再測した。これは fused inline-body 内の各 TB body 後に `helper.h()` を呼び、直前 TB で helper が呼ばれていれば chain を止める仕組みである。

- `system-prep-ok-stable3-redesign-fork-r1020-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-stopafterhelper.json`: `STOP_AFTER_HELPER=1` を r1005 条件へ追加。timeout、179 calls / 337 actual TB、`inlineHelperChainCalls=28`、`inlineHelperBudgetRearms=1`。直近 helper-bearing はほぼ `buildSource=unknown`。helper TB 後に止めても re-arm 後の unknown helper slice は unsafe。
- `system-prep-ok-stable3-redesign-fork-r1021-inlinebody-helper-budget96-mainloop1-timer1-rebudget8-max512.json`: re-arm 後 budget を 8 に下げた max512。timeout、231 calls / 572 actual TB、`inlineHelperChainCalls=6`、`inlineHelperBudgetRearms=1`。max256 では小さい re-arm slice が安全だったが、max512 の長い窓では不十分。
- `system-prep-ok-stable3-redesign-fork-r1022-inlinebody-helper-budget96-max512-no-rearm.json`: re-arm を完全に外した budget-only max512。OK transition 16951 ms、512 calls / 1208 actual TB、`inlineHelperChainCalls=96`、`inlineHelperBudgetExhausted=true`。堅いが 17 秒級。
- `system-prep-ok-stable3-redesign-fork-r1023-inlinebody-helper-budget96-mainloop1-timer2-fullrearm-max512.json`: timer epoch 条件を 2 に上げた full re-arm。timeout、28 calls / 81 actual TB、budget 到達前の既知 outlier。re-arm 条件強化では prebudget 型を防げない。
- `system-prep-ok-stable3-redesign-fork-r1024-inlinebody-helper-budget16-max512-no-rearm.json`: 初期 budget 16、re-arm なし。OK transition 16956 ms、512 calls / 1163 actual TB、`inlineHelperChainCalls=16`、budget exhausted。budget 96 permanent と同じ 17 秒級で、早く止めても速度は改善しない。
- `system-prep-ok-stable3-redesign-fork-r1025-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-runtimebudget16.json`: outer `QEMU_WASM64_TCG_RUNTIME_TB_BUDGET=16` を重ねた。timeout、140 calls / 319 actual TB、TCG entries 6831。host/main-loop へ戻る頻度を増やしても semantic unsafe は解けない。
- `system-prep-ok-stable3-redesign-fork-r1026-inlinebody-helper-budget96-mainloop1-timer1-fullrearm-max512-reject-unknown-allmissing-ldq.json`: 失敗形に出ていた `unknown + all missing + helper_ldq_mmu` だけ拒否する狭い gate。timeout、165 calls / 409 actual TB、`inline-helper-unknown-all-missing-ldq=4426`。危険形が `missing=2` の `ldub/ldul/cc` chain へ移るだけだった。

この後、`QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET=N` を追加した。これは `buildSource=unknown` かつ `missingInstanceTbs>0` の helper-bearing inline-body 実行を別 budget として数え、budget exhaustion 後に同 class の新規 build/cache lookup を `inline-helper-unknown-missing-budget` で拒否する診断 gate である。default-off で、既存 global helper budget とは別に記録する。最終 served artifact は JS 531,345 bytes / Wasm 43,978,502 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1027-inlinebody-helper-budget96-unknownmissing8-mainloop1-timer1-fullrearm-max512.json`: unknown+missing budget 8。OK transition 18093 ms、512 calls / 1167 actual TB、`inline-helper-unknown-missing-budget=40830`、`inlineHelperBudgetRearms=3`。安全寄りだが遅い。
- `system-prep-ok-stable3-redesign-fork-r1028-inlinebody-helper-budget96-unknownmissing16-mainloop1-timer1-fullrearm-max512.json`: budget 16。OK transition 17010 ms、512 calls / 1195 actual TB、`inline-helper-unknown-missing-budget=45274`、`inlineHelperBudgetRearms=2`。
- `system-prep-ok-stable3-redesign-fork-r1029-inlinebody-helper-budget96-unknownmissing32-mainloop1-timer1-fullrearm-max512.json`: budget 32。timeout、408 calls / 941 actual TB、`inlineHelperChainCalls=36`、`inlineHelperBudgetRearms=2`。32 は unsafe 側へ戻る。
- `system-prep-ok-stable3-redesign-fork-r1030-inlinebody-helper-budget96-unknownmissing16-mainloop1-timer1-fullrearm-max512-repeat.json`: budget 16 repeat。OK transition 18134 ms、512 calls / 1168 actual TB、`inline-helper-unknown-missing-budget=46340`。budget16 は安全寄りだが 17-18 秒級。
- `system-prep-ok-stable3-redesign-fork-r1031-default-after-unknown-missing-budget-code.json`: default-off smoke。OK transition 13552 ms、`inRun=false`、superblock exec stats は null。

追加結論: 既存 `STOP_AFTER_HELPER`、小さい re-arm budget、timer epoch 条件強化、outer runtime TB budget はいずれも G2 方向の解にならない。permanent helper budget 16/96 と unknown+missing class budget 16 は valid ordering を維持するが 17-18 秒級で、r1005 の 8.97 秒級は戻らない。一方、unknown+missing budget 32 は unsafe へ戻るため、この class は bounded にする必要がある。次の設計は JS build gate ではなく C/header cache も含む execution admission で class budget を enforce するか、より根本的には unknown/missing helper-bearing semantic region を生成時に短い normal-TB-equivalent checkpoint へ分割する必要がある。source/helper 名の拒否や outer yield ではなく、semantic body の内部に状態復元可能な boundary を持たせるのが次の実装対象である。

## 2026-05-23 追加実装メモ r1032-r1033

r1029 の budget32 timeout は、class budget exhaustion 後も C 側の cached `entry_header->superblock_func` がそのまま呼ばれるため、JS build/cache gate だけでは既存 fused function の実行を止められないことが原因候補だった。そこで `tcg/wasm64.c` に C execution admission を追加した。`wasm64_superblock_dispatch()` は `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET` が有効なとき、`call_wasm_tb()` 直前に JS 側 `_funcMeta` を照会し、`source=unknown`、`missingInstanceTbs>0`、`helperClass != none` の cached function を budget exhaustion 後に通常 TB へ fallback する。これは default-off で、既存ヘッダ構造や TB 生成 ABI は変更していない。served artifact は JS 532,475 bytes / Wasm 43,980,131 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1032-unknownmissing32-c-admission-max512.json`: r1029 と同じ unknown+missing budget32 / mainLoop1+timer1 / max512。OK transition 18217 ms、512 calls / 1170 actual TB。`inlineHelperUnknownMissingChainCalls=32` で budget に止まり、`inlineHelperUnknownMissingBudgetExecSkips=15012`、`inline-helper-unknown-missing-budget=52778`。以前 timeout した budget32 が C admission で安全側へ倒れた。
- `system-prep-ok-stable3-redesign-fork-r1033-default-after-c-admission.json`: default-off smoke。OK transition 14704 ms、superblock exec/build stats は null。追加 admission は未指定時の通常 path を壊していない。

追加結論: r1029 の unsafe 化は class budget 値そのものだけでなく、budget exhaustion 後の cached fused function 漏れが主要因だった。C admission で cached 実行を止めると budget32 でも valid ordering に戻るため、`unknown + missing + helper-bearing` class を execution admission で enforce する設計判断は正しい。ただし結果は 18 秒級で、G2 目標にはまだ遠い。完成設計はこの C admission を安全柵として残しつつ、JS reject 大量発生ではなく、unknown/missing helper-bearing fused body の内部に normal-TB-equivalent checkpoint を置いて、短い安全な slice で re-arm できる形へ進める必要がある。

## 2026-05-23 追加実装メモ r1034-r1038

C admission 後の次段として、budget exhaustion 後に C planner が unsafe candidate を JS build gate へ投げ続けないよう、`QEMU_WASM64_SUPERBLOCK_SPLIT_UNKNOWN_MISSING_HELPER_AFTER_BUDGET=1` を追加した。これは unknown/missing helper-bearing TB を chain に含める直前で `WASM64_SUPERBLOCK_PLAN_UNKNOWN_MISSING_HELPER_SPLIT` により chain を切る実験である。最初の r1034 では helper-bearing prefix も fused してしまったため、r1035 以降は prefix に helper import がある場合は chain_len を 0 に戻し、helper-free prefix だけを許可する形へ絞った。

- `system-prep-ok-stable3-redesign-fork-r1034-unknownmissing32-csplit-max512.json`: 初期 split 実装。timeout、transition null、353 calls / 846 actual TB。`inline-helper-unknown-missing-budget` は 498 まで減ったが、helper-bearing prefix が新たに実行され `inlineHelperChainCalls=46`、maxDiff は 0.006 未満。reject 削減だけでは安全ではない。
- `system-prep-ok-stable3-redesign-fork-r1035-unknownmissing32-csplit-helperfree-max512.json`: helper-free prefix のみに絞った split。timeout、324 calls / 770 actual TB。helper calls は 7 まで減ったが、最後は `source=tci-goto-tb`、`missingInstanceTbs=2`、`helper_ldul_mmu` の helper-bearing chain で止まった。危険 class は `unknown` source 名だけではなく、budget exhaustion 後の missing helper-bearing へ広がる。

このため、`QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET=1` を追加した。`unknown+missing` class budget が exhausted した後は、source を問わず `missingInstanceTbs>0` かつ helper-bearing inline body を build gate と C admission の両方で拒否する。これは default-off で、`unknown` class budget が尽きるまでは従来どおり初期 progress 用の helper-bearing execution を許す。

- `system-prep-ok-stable3-redesign-fork-r1036-missinghelper-anysource-block-csplit-max512.json`: split + any-source missing block。OK transition 17084 ms、512 calls / 1203 actual TB。`inlineHelperUnknownMissingChainCalls=32`、unknown budget exec skips 18106、any-source missing exec skips 1778。`inline-helper-unknown-missing-budget` は 2446、`inline-helper-missing-after-unknown-budget` は 135 で、r1032 の 52778 rejects から大きく減った。
- `system-prep-ok-stable3-redesign-fork-r1037-default-after-anysource-missing-helper-code.json`: default-off smoke。OK transition 12409 ms、superblock exec/build stats は null。
- `system-prep-ok-stable3-redesign-fork-r1038-missinghelper-anysource-block-csplit-max512-repeat.json`: r1036 repeat。OK transition 15919 ms、512 calls / 1218 actual TB。unknown budget exec skips 17573、any-source missing exec skips 1763、unknown budget rejects 2434、any-source missing rejects 115。repeat でも valid ordering を保った。

追加結論: planner split は JS reject storm を抑えるが、helper-bearing prefix を許すと別の missing helper chain へ危険が移る。source 名ではなく `missingInstanceTbs>0 && helperClass!=none` を budget exhaustion 後の semantic hazard として扱う必要がある。r1036/r1038 は r1032 より rejects を大きく減らしつつ 16-17 秒級で安定したが、G2 にはまだ届かない。次の根本実装は「missing helper-bearing TB を通常 path に逃がす」だけではなく、helper-bearing body 内に状態復元可能な checkpoint を置き、safe helper slice を再武装できるようにすること。

## 2026-05-23 追加調査メモ r1039-r1040

helper call 直後 checkpoint の実装可能性も確認した。`rewriteInlineBodyCode()` は helper import call を remap できるため、機械的には call 後へ check を挿入できる。しかし、単に `WASM64_TB_RESUME_CURRENT` を返すだけでは TB 内の再開位置を保存しない。既存 `WASM64_TB_RESUME_CURRENT` は backward branch 時に `BLOCK_IDX` を設定済みの basic block 境界へ戻る前提で成立している。helper call 直後に戻すには、helper 後の continuation を表す synthetic block / resume point を作る必要があり、単純挿入では同じ helper を再実行する危険がある。そのため unsafe な直挿しは保留した。

代わりに、r1036/r1038 の any-source missing guard で unknown/missing budget を広げられるか測った。

- `system-prep-ok-stable3-redesign-fork-r1039-missinghelper-anysource-block-csplit-budget64-max512.json`: unknown/missing budget 64。timeout、471 calls / 1117 actual TB、`inlineHelperUnknownMissingChainCalls=64`、rearms 2。last は `source=unknown`、`missingInstanceTbs=0`、`helper_ldul_mmu` の helper-bearing chain。missing guard 後は non-missing helper slice へ危険が移る。
- `system-prep-ok-stable3-redesign-fork-r1040-missinghelper-anysource-block-csplit-budget48-max512.json`: unknown/missing budget 48。timeout、311 calls / 747 actual TB、rearms 1。last は `source=unknown`、`missingInstanceTbs=0`、`helper_ldsb_mmu`。budget48 でも unsafe。

追加結論: any-source missing guard の安全な実測点は budget32 近辺で、budget48/64 は re-arm 後の non-missing helper-bearing slice で timeout する。missing helper を排除しても、helper-bearing body 自体の内部 checkpoint がない限り、re-arm で戻した helper execution が再び長く走れる。次の実装は planner/budget の追加 gate ではなく、helper-bearing inline body を continuation-aware に分割し、helper call 後へ再開可能な block boundary を作る必要がある。

## 2026-05-23 追加実装メモ r1041-r1046

前節の懸念を受け、元 TB 生成側で helper 完了後 checkpoint を試した。既存生成器には helper call 前の `tcg_wasm_out_qemu_helper_call_boundary()` があり、Asyncify rewind 用に `BLOCK_IDX` を進めてから helper を呼ぶ。今回は opt-in `QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL=1` を追加し、helper 戻り値を local/global へ保存して `tcg_wasm_out_handle_unwinding()` した後、`BLOCK_IDX=next`、`return WASM64_TB_RESUME_CURRENT`、次 block open の順に continuation boundary を置く実験を入れた。inline fused dispatcher 側にも `QEMU_WASM64_SUPERBLOCK_RETURN_ON_RESUME_CURRENT` 相当の即 return を追加し、helper checkpoint が返した `RESUME_CURRENT` を TB 完了扱いしないようにした。

- `system-prep-ok-stable3-redesign-fork-r1041-default-after-helper-return-checkpoint-code.json`: 初期 helper checkpoint code 後の default-off smoke。OK transition 13554 ms、superblock stats null。
- `system-prep-ok-stable3-redesign-fork-r1042-helper-return-checkpoint-budget64-max512.json`: generic helper も含めて checkpoint。測定上は 1005 ms transition だが、screenshot は Sysprep dialog が残ったまま上部表示が大きく崩れており false positive。512 calls / 1181 actual TB、`same-tb+resume-current=160`、`changed-tb+resume-current=12`、last は `inw` helper。
- `system-prep-ok-stable3-redesign-fork-r1043-helper-return-checkpoint-budget64-highthreshold.json`: diff threshold を 0.9 に上げて早期終了を避けた再測。30 秒後も transition null、screenshot は dialog 残存で同じ表示崩れ。r1042 は OK close ではない。
- `system-prep-ok-stable3-redesign-fork-r1044-helper-return-checkpoint-budget64-returnfast.json`: inline dispatcher が `RESUME_CURRENT` を即 return するよう修正。仍然 false positive 1004 ms。`returnOnResumeCurrent=true` で actual TB は 1009 に下がったが、表示崩れと dialog 残存は解消しない。
- `system-prep-ok-stable3-redesign-fork-r1045-mmu-helper-return-checkpoint-budget64.json`: generic helper checkpoint を外し、MMU ld/st helper 限定へ縮小。仍然 false positive 1005 ms。last は `missingInstanceTbs=0` の `helper_ldul_mmu` chain。I/O helper だけが原因ではない。
- `system-prep-ok-stable3-redesign-fork-r1046-default-after-mmu-helper-checkpoint-final.json`: final code default-off smoke。OK transition 12382 ms、superblock stats null。

追加結論: helper 完了後に単純な `BLOCK_IDX=next` / `RESUME_CURRENT` boundary を置くだけでは不十分。単体 TB の resume としては成立しても、inline fused body 内では `ctx.tb_ptr`、dispatcher の next-TB 検査、superblock call-limit、表示更新 cadence の組み合わせで、dialog が残ったまま display diff だけが跳ねる false positive になる。必要なのは「helper 後に return する」だけではなく、fused dispatcher が partial-TB resume を first-class に扱い、entry TB ではなく実際の continuation TB を正しく再投入し、superblock call-limit へ逃げず normal path と同じ progress accounting を保つ設計である。現行 opt-in は default-off の negative experiment として残すが、採用候補ではない。

## 2026-05-23 追加診断メモ r1047-r1049

r1042-r1045 の false positive を切り分けるため、`QEMU_WASM64_PARTIAL_RESUME_STATS=1` を追加した。これは default-off の診断で、`RESUME_CURRENT` を返した地点だけ `wasmTb.partialResume` に記録する。記録内容は route、from/to TB、same/changed/null 遷移、state flags、superblock func metadata である。制御フローは変更していない。artifact は JS 537,932 bytes / Wasm 43,993,575 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1047-partialresume-mmu-helper-checkpoint-budget64-highthreshold.json`: r1045 と同じ MMU helper checkpoint + budget64 条件に partial resume stats と `MEASURE_DIFF_THRESHOLD=0.9` を追加。transition null、desktop 7364 ms、maxDiff 0.2028、screenshot は Sysprep dialog が残存。partial resume は 490 件で、route は normal-wasm-instance 473、normal-instantiate 15、superblock 2。全件 `same-tb` で、superblock exec は 512 calls / 1271 actual TB、`same-tb+resume-current=2`。
- `system-prep-ok-stable3-redesign-fork-r1048-partialresume-helper-checkpoint-nosuperblock-highthreshold.json`: superblock を完全に外し、`QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL=1` + partial stats のみで測定。transition null、desktop 7401 ms、maxDiff 0.2028、screenshot は Sysprep dialog が残存。partial resume は 481 件で、route は normal-wasm-instance 471、normal-instantiate 10、全件 `same-tb+resume-current+called-wasm`。
- `system-prep-ok-stable3-redesign-fork-r1049-default-after-partialresume-diagnostics.json`: default-off smoke。OK transition 13620 ms、desktop 7385 ms、partialResume / superblock stats は null。追加診断は未指定時の通常 path を壊していない。

追加結論更新: r1047/r1048 により、helper-return checkpoint の失敗は fused dispatcher だけの問題ではない。superblock を外した normal Wasm TB 単独でも `BLOCK_IDX=next` / `RESUME_CURRENT` は Sysprep OK close に進まない。つまり現 checkpoint は「helper 後に同じ TB へ戻る」ことは観測できるが、その再投入が guest-visible progress と等価ではない。次の設計対象は fused dispatcher の partial-TB 契約だけでなく、元 TB 生成側の continuation state そのもの、特に `BLOCK_IDX` resume と helper 後 block の副作用完了条件を検証できる first-class continuation model である。

## 2026-05-23 追加実装メモ r1050-r1053

r1048 の結果を受け、helper-return checkpoint の unsafe 要因が load helper の戻り値 local lifetime にあるかを切り分けた。`QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1` を追加し、store helper のみ helper 後 checkpoint を有効化できるようにした。既存 `QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL=1` は全 helper checkpoint の negative experiment として残し、store 側では互換のため従来フラグも効く。さらに `QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL=1` を追加し、load helper の戻り値を TCG global へ保存した後で checkpoint する実験も入れた。最終 artifact は JS 538,067 bytes / Wasm 44,002,174 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1050-store-helper-checkpoint-nosuperblock-highthreshold.json`: superblock なし、store helper checkpoint + partial stats。OK transition 21523 ms、desktop 8397 ms、maxDiff 0.9615。partial resume は 12260 件で、route は normal-wasm-instance 12172 / normal-instantiate 88、全件 `same-tb+resume-current+called-wasm`。store helper checkpoint は normal path で大量に発火しても Sysprep OK close まで進んだ。
- `system-prep-ok-stable3-redesign-fork-r1051-store-helper-checkpoint-force-ldst-nosuperblock-highthreshold.json`: `QEMU_WASM64_QEMU_LDST_HELPER=1` で全 ld/st を helper 化し、store checkpoint を強制的に高頻度化。transition null、maxDiff 0.00369、screenshot は Sysprep dialog 残存。qemuLdst は ldMiss 232539 / stMiss 258499、partial resume 258367 件。これは forced-all-helper による極端な低速化で、store checkpoint normal path の semantic failure とは扱わない。
- `system-prep-ok-stable3-redesign-fork-r1052-load-global-checkpoint-nosuperblock-highthreshold.json`: superblock なし、load helper の戻り値を global へ保存した後に checkpoint。transition null、maxDiff 0.7883、screenshot は Windows の「デバイスに問題が発生したため、再起動する必要があります」画面。partial resume は 15257 件、qemuLdst は ldHit 45600903 / ldMiss 16435 / stMiss 2816。load helper は local 結果を global 化しても resume-safe にならない。
- `system-prep-ok-stable3-redesign-fork-r1053-default-after-load-global-checkpoint-code.json`: default-off smoke。OK transition 20354 ms、partialResume / qemuLdst / superblock stats は null。追加フラグ群は未指定時の通常 path を壊していない。

追加結論更新: helper-return checkpoint の hazard は load と store で分離できる。store helper 後 checkpoint は normal path で valid ordering を保てる一方、load helper 後 checkpoint は戻り値を TCG global へ保存した後でも Windows 側を破壊する。したがって原因は単純な Wasm local lifetime だけではなく、load helper の後続 continuation が依存する追加状態、例外/PC 同期、または生成 TB 内の load-side block contract にある。次の設計では store checkpoint を safe point 候補として扱えるが、load helper は first-class continuation model ができるまで checkpoint 対象から外す必要がある。

## 2026-05-23 追加実装メモ r1054-r1059

r1050-r1053 の load/store 分離を superblock 側へ接続する実験を行った。既存 C planner は `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS=1` だけでは store helper を拒否し、`QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_STORE_HELPERS=1` を明示した場合だけ store helper を fused chain に入れる。このためまず既存 guard へ store checkpoint だけを重ねて測り、その後、混在 load/store chain を避けるため `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_STORE_ONLY_HELPERS=1` を追加した。これは store helper を含む chain でも、helper 名がすべて `helper_st*_mmu` の場合だけ planner split を回避する。JS metadata には `helperAccessClass`、`loadMmuHelpers`、`storeMmuHelpers`、`nonStoreHelpers` を追加した。artifact は JS 539,030 bytes / Wasm 44,004,050 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1054-store-checkpoint-missinghelper-anysource-block-csplit-budget32-max512-highthreshold.json`: r1036/r1038 系 guard に store checkpoint だけを追加。transition null、screenshot は Sysprep dialog 残存。partial resume は 1280 件だがすべて normal path、superblock 側では `RESUME_CURRENT` は出ていない。store helper は planner で拒否されたままで、checkpoint は fallback normal TB を遅くするだけだった。
- `system-prep-ok-stable3-redesign-fork-r1055-allow-store-helper-checkpoint-csplit-budget32-max512-highthreshold.json`: `EXEC_ALLOW_STORE_HELPERS=1` で store helper を丸ごと許可。transition null、screenshot は dialog 残存。最初の fused call が `helper_ldul_mmu|helper_ldub_mmu|helper_stq_mmu|helper_ldq_mmu` の mixed load/store chain になり、`changed-tb+resume-current` で停止。store を無条件に許可すると load unsafe を同じ fused body に巻き込む。
- `system-prep-ok-stable3-redesign-fork-r1056-allow-store-only-helper-checkpoint-csplit-budget32-max512-highthreshold.json`: 新規 `EXEC_ALLOW_STORE_ONLY_HELPERS=1`、partial stats あり。transition 19232 ms、screenshot は再起動中の black/spinner。partial resume は 8277 件、うち superblock 15 件が `changed-tb+resume-current`。mixed chain は避けられ、Sysprep OK close は成立した。
- `system-prep-ok-stable3-redesign-fork-r1057-allow-store-only-helper-checkpoint-csplit-budget32-max512-nopartial-highthreshold.json`: r1056 から partial stats を外した repeat。transition 20380 ms、superblock 512 calls / 1166 actual TB、`changed-tb+resume-current=12`。速度は default smoke とほぼ同等で、G2 改善には届かない。
- `system-prep-ok-stable3-redesign-fork-r1058-missinghelper-anysource-block-csplit-budget32-max512-highthreshold-baseline.json`: 同じ r1036/r1038 系 guard を高しきい値で再測。transition null、screenshot は dialog 残存。過去の低しきい値判定だけでは valid OK を証明できないため、以後は screenshot/dialog 状態も必ず見る。
- `system-prep-ok-stable3-redesign-fork-r1059-default-after-store-only-helper-code.json`: default-off smoke。JSON の high-threshold transition は null だが、screenshot は Sysprep dialog が消えた通常 desktop。高しきい値 0.9 は黒い再起動画面を捕捉する一方、dialog close のみの valid OK を取り逃がすため、この run は screenshot 判定で OK と扱う。

追加結論更新: store-only helper chain は fused path でも safe point として扱えるが、store を無条件に許可すると mixed load/store helper chain が即 unsafe になる。`EXEC_ALLOW_STORE_ONLY_HELPERS=1` は安全な分類 gate として有効だが、単体では 19-20 秒級で、default から明確な速度改善は出ていない。また測定 harness の diff threshold は valid OK と false positive の両方を完全には分離できない。今後の比較では JSON transition だけでなく screenshot の Sysprep dialog 有無を証拠に含める。

## 2026-05-23 追加診断メモ r1060-r1062

load-side continuation の unsafe class を通常 TB path で直接見るため、`QEMU_WASM64_PARTIAL_RESUME_STATS=1` に helper access 分類を追加した。C 側で `WasmTBHeader.import_name_ptr` を読み、`helper_ld*_mmu`、`helper_st*_mmu`、その他 helper を bit flag 化し、JS stats へ `helperAccessFlags`、`tbHelperAccessClass`、`helperAccessClass`、`byHelperAccessClass` として記録する。制御フローは変更しない診断である。artifact は JS 539,928 bytes / Wasm 44,005,420 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1060-load-global-checkpoint-helperclass-nosuperblock-highthreshold.json`: r1052 と同じ load-global checkpoint 条件を helper class 診断付きで再測。transition null、screenshot は Windows の device-problem restart 画面。partial resume は 88079 件で、`byHelperAccessClass` は `load+store-mmu=43771`、`load-mixed=3308`、`load-mmu-only=41000`。直近サンプルは `load-mmu-only` の同一 TB 反復を含む。load-only TB も unsafe 側にいる。
- `system-prep-ok-stable3-redesign-fork-r1061-store-helper-checkpoint-helperclass-nosuperblock-highthreshold.json`: r1050 と同じ store checkpoint 条件を helper class 診断付きで再測。JSON transition は high-threshold では null だが、screenshot は Sysprep dialog が消えた通常 desktop。partial resume は 16850 件で、`load+store-mmu=13597`、`store-mixed=511`、`store-mmu-only=2742`。store checkpoint は mixed load+store TB でも OK close へ進むが、load checkpoint とは意味が異なる。checkpoint 発火点は store helper 後であり、load helper 後ではない。
- `system-prep-ok-stable3-redesign-fork-r1062-default-after-partial-helperclass-diagnostics.json`: default-off smoke。JSON transition は high-threshold では null だが、screenshot は通常 desktop、partialResume / qemuLdst stats は null。追加診断は未指定時の通常 path を壊していない。

追加結論更新: load helper return checkpoint の危険は mixed load/store chain だけでは説明できない。r1060 の `load-mmu-only` 41000 件と直近反復により、単独 load-mmu TB でも helper 後 continuation は unsafe とみなすべきである。一方 r1061 は、同じ mixed load/store TB でも checkpoint が store helper 後なら OK close へ進むことを示す。したがって安全分類は TB 全体の helper access class だけでなく、「どの helper 種別の直後を checkpoint するか」を含める必要がある。次の redesign は load helper 後 continuation を first-class に作り直すか、load helper 後 checkpoint を完全に禁止して store/helper-free boundary だけで re-arm する構造に寄せる。

## 2026-05-23 追加実装メモ r1063-r1064

r1060 の load-global checkpoint 失敗について、checkpoint 条件が `hit_var` Wasm local に依存していることを切り分けた。従来の `QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL=1` は load helper 結果を TCG global へ保存した後、miss 判定のために helper block 外で `hit_var` local を読む。resume 後に local が初期化される可能性を排除するため、`QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS=1` を追加した。この実験は通常 `qemu_ld` の miss block 内で helper 結果を TCG global へ保存し、その同じ miss block 内で checkpoint してから block を閉じる。hit path では checkpoint しない。artifact は JS 540,004 bytes / Wasm 44,014,674 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1063-load-global-inmiss-checkpoint-nosuperblock-highthreshold.json`: in-miss load checkpoint、superblock なし、partial stats あり。transition null、screenshot は Windows device-problem restart 画面。partial resume は 25438 件で、`load+store-mmu=11746`、`load-mixed=1168`、`load-mmu-only=12524`。r1060 より件数は減ったが、BSOD 型 failure は消えなかった。
- `system-prep-ok-stable3-redesign-fork-r1064-default-after-load-inmiss-checkpoint-code.json`: default-off smoke。JSON transition は high-threshold では null だが、screenshot は通常 desktop。partialResume / qemuLdst は null。追加フラグは未指定時の通常 path を壊していない。

追加結論更新: load helper return checkpoint の unsafe 原因は、単なる `hit_var` local 条件の resume 破壊ではない。miss block 内で result global 化と checkpoint を完結させても Windows は device-problem restart に落ちる。load helper 後 checkpoint は、現在の生成 TB continuation contract では採用不可であり、次の設計は load helper 後に戻るのではなく、load helper を含む TB は helper-free/store-safe boundary まで通常実行するか、load helper 専用に PC/例外/副作用状態を含む explicit continuation を別途設計する必要がある。

## 2026-05-23 追加実装メモ 測定 harness display-state 分類

`scripts/qemu-wasm64/measure-system-prep-ok.mjs` に final screenshot の状態分類を追加した。これまでの `MEASURE_DIFF_THRESHOLD=0.9` は低しきい値 false positive の排除には有効だったが、dialog close のみで通常 desktop に戻る valid OK を取り逃がす。今後は各 run に `displayClassification` を記録し、`stats.display.classification` にも同じ情報を入れる。`MEASURE_NORMALIZE_INPUT` でも既存 JSON の `screenshotPath` から分類を再計算できるため、過去測定を QEMU rerun なしで補正できる。

分類は以下の通り。

- `sysprep-dialog-open`: 中央の Sysprep dialog が残っている。`okSignal=false`。
- `windows-device-problem-restart`: Windows の device-problem restart 青画面。`okSignal=false`。
- `windows-blank-blue`: 無文字の青い遷移画面。`okSignal=null`。追加待機なしでは OK/NG 判定に使わない。
- `windows-rebooting`: OK 後の black/spinner 再起動画面。`okSignal=true`。
- `desktop-visible`: taskbar が見え、中央 dialog が消えた通常 desktop。`okSignal=true`。
- `unknown` / `unavailable`: 判定材料不足。`okSignal=null`。

既存 artifact で検証した分類結果は、`r1057=windows-rebooting/true`、`r1058=sysprep-dialog-open/false`、`r1061=desktop-visible/true`、`r1063=windows-device-problem-restart/false`、`r1064=desktop-visible/true`。これで high-threshold transition null でも valid OK である r1061/r1064 と、transition null かつ semantic failure である r1063 を機械的に分離できる。

追加結論更新: 今後の OK/NG 判定は JSON transition 単独ではなく、`displayClassification.okSignal`、screenshot state、TCG/partialResume stats を合わせて扱う。特に load checkpoint 系は `windows-device-problem-restart` を failure として明示でき、store/helper-free 系は `desktop-visible` または `windows-rebooting` を valid OK signal として扱える。

## 2026-05-23 追加測定メモ r1065-r1066

store-only helper admission が単独で安全なのか、store helper return checkpoint が必須なのかを切り分けた。条件は `SUPERBLOCK_EXEC=1`、`SUPERBLOCK_INLINE_BODY=1`、`EXEC_ALLOW_HELPERS=1`、`EXEC_ALLOW_STORE_ONLY_HELPERS=1`、unknown/missing budget 32、split + any-source missing guard、max calls 512。r1057 と違い、`QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1` は入れない。

- `system-prep-ok-stable3-redesign-fork-r1065-storeonly-no-store-checkpoint-csplit-budget32-max512-classified.json`: transition 2167 ms、maxDiff 0.7798、input/x86 ordering は成立。final screenshot は無文字の青一色で、初期分類では `unknown`。追加待機なしでは OK/NG として扱わない。
- `system-prep-ok-stable3-redesign-fork-r1066-storeonly-no-store-checkpoint-postwait20s-classified.json`: 同条件に `MEASURE_POST_TRANSITION_WAIT_MS=20000` を追加。transition 2177 ms、20 秒後 screenshot は Windows device-problem restart。`displayClassification=windows-device-problem-restart`、`okSignal=false`。superblock は 512 calls / 1111 actual TB、`byState={none:147, changed-tb:511, tb-null:1}`。

追加結論更新: r1066 の recent called chain には `store-mmu-only` だけでなく `load-mmu-only` も含まれていた。つまり `EXEC_ALLOW_HELPERS=1` + `EXEC_ALLOW_STORE_ONLY_HELPERS=1` は「store helper chain を store-only に狭める」が、「load helper chain を拒否する」ものではない。このため r1066 は純粋な store-only 単独の失敗とは扱わない。ただし実用 redesign では、load helper return checkpoint は r1063 までの結果により引き続き採用不可であり、store helper を許す場合も store helper return checkpoint か同等の明示 boundary が必須である。

## 2026-05-23 追加実装メモ r1067-r1069

r1066 の解釈を受け、実用側の安全境界を default-off gate としてコード化した。`QEMU_WASM64_SUPERBLOCK_EXEC_STORE_SAFE_ONLY=1` を追加し、helper-free fused body と `store-mmu-only` fused body だけを admission 対象にする。non-store helper body は `non-store-helper-split` で split し、store helper body は `QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1` または全 helper checkpoint 実験が有効でない限り `store-helper-needs-checkpoint` で拒否する。JS build gate 側にも同じ分類を入れ、cached/build path でも non-store helper と checkpoint なし store helper を拒否する。artifact は JS 540,880 bytes / Wasm 44,017,364 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1067-storesafeonly-no-store-checkpoint-classified.json`: `STORE_SAFE_ONLY=1`、store checkpoint なし。transition 13528 ms、`displayClassification=desktop-visible`、`okSignal=true`。superblock は 512 calls / 1192 actual TB。recent called chain は helper-free のみで、build reason は `non-store-helper-split=45980`、`store-helper-needs-checkpoint=4619`。checkpoint なしでは store helper body が admission されないことを確認した。
- `system-prep-ok-stable3-redesign-fork-r1068-storesafeonly-store-checkpoint-classified.json`: `STORE_SAFE_ONLY=1` + `QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1`。transition 13563 ms、`displayClassification=desktop-visible`、`okSignal=true`。called chain は `store-mmu-only=44` と `none=4` のみで、load helper fused call は出ていない。superblock は 512 calls / 805 actual TB、`changed-tb+resume-current=308`。
- `system-prep-ok-stable3-redesign-fork-r1069-default-after-storesafeonly-code.json`: default-off smoke。transition 12391 ms、`displayClassification=desktop-visible`、`okSignal=true`、`partialResume=false`、`superblockExec=false`。新 gate は未指定時の通常 path を壊していない。
- `system-prep-ok-stable3-redesign-fork-r1070-storesafeonly-store-checkpoint-max2048-classified.json`: r1068 から `QEMU_WASM64_SUPERBLOCK_EXEC_MAX_CALLS=2048` へ拡大。`displayClassification=desktop-visible`、`okSignal=true` で安全性は維持したが、transition は 14743 ms へ悪化。superblock は 2048 calls / 3063 actual TB、recent called は `store-mmu-only=61`、`none=1`。call 上限拡大は速度改善ではなかった。
- `system-prep-ok-stable3-redesign-fork-r1071-storesafeonly-store-checkpoint-min3-max512-classified.json`: r1068 に `QEMU_WASM64_SUPERBLOCK_EXEC_MIN_TBS=3` を追加。transition null、timeout 61197 ms、`displayClassification=sysprep-dialog-open`、`okSignal=false`。superblock は 83 calls / 282 actual TB に留まり、短い chain を拒否すると必要な progress が失われる。
- `system-prep-ok-stable3-redesign-fork-r1072-storesafeonly-store-checkpoint-build2048-classified.json`: r1068 から `QEMU_WASM64_SUPERBLOCK_BUILD_MAX_ATTEMPTS=2048` へ拡大。`displayClassification=desktop-visible`、`okSignal=true` で安全性は維持したが、transition は 15773 ms へ悪化。build attempt limit は外れ、`attempted=684`、`compileOk=684`、`skippedAttemptLimit=0`、`cacheHits=3032` になった。追加 compile/cache coverage は wall time 改善ではなく overhead になった。

追加結論更新: 実用安全境界は `helper-free` と「store helper return checkpoint 付きの `store-mmu-only`」に絞れる。load/non-store helper fused body は admission から外し、load helper continuation は別設計まで触らない。この gate はまだ明確な速度改善ではない。call 上限拡大は安全だが遅くなり、minTbs を上げると Sysprep OK close 自体が失敗し、build attempt を広げても compile/cache overhead が増えるだけだった。したがって次の速度改善は selector tuning ではなく、store-safe continuation の低オーバーヘッド化、または helper/ldst/cc を通常 TB contract と同等に扱える larger-TU/translator-level redesign が必要である。

## 2026-05-23 追加診断メモ r1073-r1074

r1068-r1072 の次段として、`superblockExec` に helper access class 別の集計を追加した。従来は recent sample を見れば called chain の helper class は分かったが、`changed-tb+resume-current` が helper-free と store-helper のどちらに偏るかを run 全体では確認しにくかった。今回追加したのは `byHelperAccessClass` と `byStateAndHelperAccessClass` で、class ごとの samples/calls/totalTbs/totalActualTbs、outcome、state、length、actualLength を記録する。制御フローは変更しない default-off 診断である。artifact は JS 542,119 bytes / Wasm 44,018,603 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1073-storesafeonly-store-checkpoint-helperclassagg.json`: r1068 と同じ `STORE_SAFE_ONLY=1` + `QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1` 条件。transition 15804 ms、`displayClassification=desktop-visible`、`okSignal=true`。superblock は 512 calls / 798 actual TB。新集計では `store-mmu-only` が 314 calls / 629 planned TB / 317 actual TB、`none` が 198 calls / 482 planned TB / 481 actual TB。`changed-tb+resume-current=312` はすべて `store-mmu-only` で、helper-free 側は `changed-tb=197` と `tb-null=1` のみだった。
- `system-prep-ok-stable3-redesign-fork-r1074-default-after-helperclassagg-code.json`: default-off smoke。transition 15809 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`、`partialResume=false`。今回の集計追加は未指定時の通常 path を壊していない。

追加結論更新: store-safe gate の速度が伸びない主因は、helper-free fused body ではなく `store-mmu-only` body の store-helper-return checkpoint にある。r1073 では helper-free は 482 planned TB に対して 481 actual TB まで進めており、ほぼ予定通り実行できている。一方 `store-mmu-only` は 629 planned TB に対して 317 actual TB で、312 件が `changed-tb+resume-current` により 2-TB chain の 1 TB 目で戻っている。したがって次の速度改善候補は、store helper を含む 2-TB chain を毎回外側 dispatch に戻さない低オーバーヘッド continuation、または helper/ldst を translator-level larger-TU に取り込んで checkpoint を TB 境界相当に再定義する設計である。

## 2026-05-23 追加実験メモ r1075-r1078

r1073 の結論を受け、fused inline body 内で `RESUME_CURRENT` を同一 TB body の再実行として消費する opt-in 実験を追加した。`QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT=1` を指定すると、inline body の `return` rewrite 後に result が `WASM64_TB_RESUME_CURRENT` の場合、同じ inlined TB body を最大 `QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_MAX` 回、既定 8 回まで再実行する。これにより fused module 内の `BLOCK_IDX` global を保持したまま checkpoint 後の block へ進める。上限に達した場合は従来通り外側へ返す。default-off の実験コードである。artifact は JS 544,344 bytes / Wasm 44,020,828 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1075-storesafeonly-store-checkpoint-consume-resume.json`: r1073 と同じ store-safe 条件に `INLINE_CONSUME_RESUME_CURRENT=1` を追加。transition は 2160 ms で、final screenshot は `windows-blank-blue`、`okSignal=null`。superblock は 512 calls / 1149 actual TB。`changed-tb+resume-current` は消え、`store-mmu-only` は 122 calls / 255 planned TB / 222 actual TB まで進んだ。統計上は外側 dispatch 戻りを大きく減らせたが、この時点では OK/NG 判定不能。
- `system-prep-ok-stable3-redesign-fork-r1076-storesafeonly-store-checkpoint-consume-resume-postwait20s.json`: r1075 と同条件に `MEASURE_POST_TRANSITION_WAIT_MS=20000` を追加。20 秒後 screenshot は `windows-device-problem-restart`、`okSignal=false`。superblock は 512 calls / 1142 actual TB、`store-mmu-only` は 124 calls / 255 planned TB / 220 actual TB。`changed-tb+resume-current` は消えたが、semantic safety が壊れた。
- `system-prep-ok-stable3-redesign-fork-r1077-default-after-consume-resume-code.json`: default-off smoke。transition 14688 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`、`partialResume=false`。opt-in 未指定時の通常 path は維持されている。
- `system-prep-ok-stable3-redesign-fork-r1078-storesafeonly-store-checkpoint-after-consume-code.json`: consume 無効の store-safe baseline を新 artifact で再測。transition 14652 ms、`displayClassification=desktop-visible`、`okSignal=true`。superblock は 512 calls / 803 actual TB、`changed-tb+resume-current=310` で、r1073 と同じ安全側挙動を保った。

追加結論更新: fused module 内で store helper checkpoint を単純に消費する案は採用不可である。これは planned/actual TB と transition diff を大きく改善するが、20 秒後に Windows device-problem restart へ落ちるため、store helper 後に一度外側 dispatch へ戻ることが単なる性能コストではなく safety boundary でもある可能性が高い。次の redesign は「同じ fused body 内で continuation を隠蔽する」方向ではなく、外側へ戻る時に必要な同期を保ったまま re-dispatch を軽くする、または translator-level larger-TU で helper/ldst continuation の state contract を明示する必要がある。

## 2026-05-23 追加測定メモ r1079-r1082

r1075-r1078 の negative 結果を受け、checkpoint を隠蔽せず外側 boundary を維持する既存機構を store-safe 条件で測った。`QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN=1` は helper-bearing fused chain 実行後に指定回数だけ superblock dispatch をスキップし、通常 TB path に戻す。今回の条件は r1078 と同じ `STORE_SAFE_ONLY=1` + store checkpoint + max calls 512 で、`SKIP_AFTER_HELPER_CHAIN_COUNT` だけを変えた。

- `system-prep-ok-stable3-redesign-fork-r1079-storesafeonly-store-checkpoint-skipafterhelper1.json`: count 1。transition 14666 ms、`displayClassification=desktop-visible`、`okSignal=true`。`skipAfterHelperChainTriggers=299`、`skipAfterHelperChainSkips=299`。superblock は 512 calls / 822 actual TB、`store-mmu-only` は 299 calls / 599 planned TB / 302 actual TB、`changed-tb+resume-current=297`。
- `system-prep-ok-stable3-redesign-fork-r1080-storesafeonly-store-checkpoint-skipafterhelper4.json`: count 4。transition 12374 ms、`displayClassification=desktop-visible`、`okSignal=true`。`skipAfterHelperChainTriggers=315`、`skipAfterHelperChainSkips=1260`。superblock は 512 calls / 801 actual TB、`changed-tb+resume-current=313`。一見改善したが、次の repeat で再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r1081-storesafeonly-store-checkpoint-skipafterhelper4-repeat.json`: count 4 repeat。transition 14638 ms、`displayClassification=desktop-visible`、`okSignal=true`。`skipAfterHelperChainTriggers=299`、`skipAfterHelperChainSkips=1196`。superblock は 512 calls / 821 actual TB、`changed-tb+resume-current=297`。
- `system-prep-ok-stable3-redesign-fork-r1082-storesafeonly-store-checkpoint-skipafterhelper16.json`: count 16。transition 14636 ms、`displayClassification=desktop-visible`、`okSignal=true`。`skipAfterHelperChainTriggers=302`、`skipAfterHelperChainSkips=4832`。superblock は 512 calls / 819 actual TB、`changed-tb+resume-current=300`。

追加結論更新: skip-after-helper-chain は safety boundary を維持し、device-problem restart には落ちない。しかし count 1/4/16 の範囲では安定した速度改善にならない。skip を増やしても `changed-tb+resume-current` の構造は残り、通常 TB fallback を挟むだけでは store checkpoint 後の再開コストを十分に下げられない。r1080 の 12374 ms は単発の揺れとして扱う。次の有望方向は、外側 boundary で必要な同期を明示的に分解し、どの同期だけが semantic safety に必要なのかを測ること、または larger-TU で helper boundary を TB 境界相当に作り直すこと。

## 2026-05-23 追加実装・測定メモ r1083-r1086

外側 boundary の強さを切るため、既存 `QEMU_WASM64_SUPERBLOCK_EXIT_AFTER_STORE_HELPER=1` を store-safe 条件で測った。この selector は store helper が実際に呼ばれた superblock call の返りを `TB_EXIT_REQUESTED` に差し替え、CPU loop まで戻す想定である。最初の r1083 では URL env は入っていたが、fused helper wrapper が `helperTrace` / `stopAfterHelper` 無効時に direct target を入れていたため、`EXIT_AFTER_STORE_HELPER` / `DISABLE_AFTER_STORE_HELPER` の trigger もバイパスされていたことが分かった。そこで store trigger selector が有効な場合も wrapper を通すように修正した。さらに r1084 で trigger が sticky になり helper-free chain まで `store-helper-exit` 扱いになることを確認したため、`exitAfterStoreHelperPending` を導入し、exit 判定を one-shot consume にした。artifact は JS 544,497 bytes / Wasm 44,020,981 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1083-storesafeonly-store-checkpoint-exitafterstore.json`: 修正前の inert run。transition 14730 ms、`displayClassification=desktop-visible`、`okSignal=true`。`EXIT_AFTER_STORE_HELPER=1` は URL にあるが `exitAfterStoreHelperTriggered` は出ず、`byState` は r1078 と同じ `changed-tb+resume-current=309` だった。
- `system-prep-ok-stable3-redesign-fork-r1084-storesafeonly-store-checkpoint-exitafterstore-triggered.json`: helper wrapper バイパス修正後。transition 16935 ms、`displayClassification=desktop-visible`、`okSignal=true`。trigger は発火し、`exitAfterStoreHelperTriggered=true`。ただし sticky だったため `store-mmu-only` だけでなく helper-free 側にも `changed-tb+store-helper-exit=202` が付いた。これは診断として粗すぎる。
- `system-prep-ok-stable3-redesign-fork-r1085-storesafeonly-store-checkpoint-exitafterstore-oneshot.json`: one-shot pending 化後。transition 14739 ms、`displayClassification=desktop-visible`、`okSignal=true`。`store-mmu-only` は 281 calls / 563 planned TB / 284 actual TB、`changed-tb+resume-current+store-helper-exit=279`。helper-free 側は通常の `changed-tb=230` に戻り、CPU loop exit は実 store helper call の直後だけに絞れた。
- `system-prep-ok-stable3-redesign-fork-r1086-default-after-exitafterstore-oneshot-code.json`: default-off smoke。transition 14714 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`、`partialResume=false`。

追加結論更新: store helper 後に CPU loop まで戻す one-shot boundary は安全だが、安定した速度改善にはならない。r1085 は r1078/r1079/r1081/r1082 と同じ 14.6-14.8 秒帯で、r1084 の sticky exit はむしろ 16.9 秒に悪化した。これにより「より強い外側 boundary」自体は correctness に十分だが性能改善ではないことが分かった。次に分解すべきは、CPU loop exit の有無ではなく、store checkpoint 後に必要な最小同期、具体的には host-event/timer/main-loop epoch、`ctx.do_init`/`BLOCK_IDX` handoff、または TB lookup/exit_request のどれが semantic safety を担っているかである。

## 2026-05-23 追加実験メモ r1087-r1090

r1075-r1078 の negative 結果をさらに切り分けるため、inline resume consume に `ctx.tb_ptr` 同一性ガードを追加した。新しい opt-in は `QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_REQUIRE_SAME_TB=1` で、`RESUME_CURRENT` を consume する前に `ctx.tb_ptr` が現在の inlined TB pointer と一致することを要求する。一致しない場合は従来通り外側 dispatcher へ返す。目的は、r1076 の失敗が `changed-tb+resume-current` を同じ inline body 内で隠したことに起因するのか、それとも store-helper checkpoint の consume 自体が危険なのかを分けることだった。artifact は JS 545,908 bytes / Wasm 44,022,392 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1087-storesafeonly-store-checkpoint-consume-resume-sametb.json`: r1078 と同じ store-safe 条件に `INLINE_CONSUME_RESUME_CURRENT=1` と `INLINE_CONSUME_RESUME_CURRENT_REQUIRE_SAME_TB=1` を追加。transition は 2164 ms、final screenshot は `windows-blank-blue`、`okSignal=null`。superblock は 512 calls / 1147 actual TB。`consumeResumeCurrentRequireSameTb=true` は sample に記録され、`store-mmu-only` は 126 calls / 262 planned TB / 227 actual TB、`byState` は `changed-tb=476`、`same-tb=35`。短時間判定では OK/NG 不明。
- `system-prep-ok-stable3-redesign-fork-r1088-storesafeonly-store-checkpoint-consume-resume-sametb-postwait20s.json`: r1087 と同条件に `MEASURE_POST_TRANSITION_WAIT_MS=20000` を追加。20 秒後 screenshot は `windows-device-problem-restart`、`okSignal=false`。superblock は 512 calls / 1145 actual TB。`store-mmu-only` は 125 calls / 258 planned TB / 223 actual TB で、`same-tb=35` を含む。r1076 とほぼ同じ失敗形である。
- `system-prep-ok-stable3-redesign-fork-r1089-default-after-sametb-consume-code.json`: default-off smoke。transition 14740 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`、`partialResume=false`。新 opt-in は未指定時の通常 path を壊していない。
- `system-prep-ok-stable3-redesign-fork-r1090-storesafeonly-store-checkpoint-after-sametb-consume-code.json`: consume 無効の store-safe baseline を新 artifact で再測。transition 13500 ms、`displayClassification=desktop-visible`、`okSignal=true`。superblock は 512 calls / 798 actual TB、`changed-tb+resume-current=314`。`store-mmu-only` は 316 calls / 633 planned TB / 319 actual TB で、r1078 と同じ安全側挙動を保った。

追加結論更新: r1076 の失敗原因は `changed-tb+resume-current` の handoff だけではない。同一 TB の `RESUME_CURRENT` だけを consume するように絞っても、20 秒後に Windows device-problem restart へ落ちた。つまり store-helper checkpoint は、`ctx.tb_ptr` が同じであっても inline fused module 内で隠蔽してはいけない。現行 continuation model では store helper return checkpoint 後に外側 boundary へ戻ること自体が safety contract の一部であり、`BLOCK_IDX` 維持や same-TB 再実行だけでは代替できない。次の redesign では、inline consume 系は negative control として残し、store-helper 後の外側 boundary 内で何を同期しているかを分解するか、translator-level larger-TU で helper/ldst continuation state を明示的にモデル化する必要がある。

## 2026-05-23 追加実験メモ r1091-r1093

r1088 の失敗を受け、inline consume で外側 boundary を省くときに抜ける C 側同期のうち、`ctx.do_init = 1` を opt-in で復元した。新しい flag は `QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_RESET_DO_INIT=1` で、`RESUME_CURRENT` を inline dispatcher 内で再実行する直前に `WasmContext.do_init` を 1 に戻す。目的は、r1088 の failure が host-event/timer ではなく TB block init state の欠落で説明できるか、また reset だけで store-helper continuation を安全に高速化できるかを確認することだった。artifact は JS 546,925 bytes / Wasm 44,023,409 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1091-storesafeonly-store-checkpoint-consume-sametb-resetdoinit-postwait20s.json`: r1088 条件に `INLINE_CONSUME_RESUME_CURRENT_RESET_DO_INIT=1` を追加。20 秒待機込みで `displayClassification=desktop-visible`、`okSignal=true`、transition 14676 ms。superblock は 512 calls / 806 actual TB。`byState` は安全側 baseline に戻り、`changed-tb+resume-current=310`、`store-mmu-only` は 312 calls / 625 planned TB / 315 actual TB。same-TB consume の unsafe restart は消えたが、r1075/r1088 のような actual TB 増加も消えた。
- `system-prep-ok-stable3-redesign-fork-r1092-storesafeonly-store-checkpoint-consume-resetdoinit-postwait20s.json`: same-TB guard を外し、`INLINE_CONSUME_RESUME_CURRENT=1` + `RESET_DO_INIT=1` のみで測定。20 秒待機込みで `displayClassification=desktop-visible`、`okSignal=true`、transition 14672 ms。superblock は 512 calls / 804 actual TB。`changed-tb+resume-current=311`、`store-mmu-only` は 313 calls / 627 planned TB / 316 actual TB。changed-TB 側も unsafe restart には落ちないが、実行形は consume-off baseline と同等で、速度改善はない。
- `system-prep-ok-stable3-redesign-fork-r1093-default-after-resetdoinit-consume-code.json`: default-off smoke。transition 13571 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`。新 flag は未指定時の通常 path を壊していない。

追加結論更新: `ctx.do_init` reset は inline consume failure の重要な構成要素である。reset なしでは r1076/r1088 が 20 秒後に device-problem restart へ落ちたが、reset ありの r1091/r1092 は安全側に戻った。一方で、reset ありでは `changed-tb+resume-current` が baseline と同じ形で残り、actual TB も 804-806 程度に戻るため、外側 dispatch 戻りのコストは削れない。つまり、単に `do_init` を復元して inline 内で再実行するだけでは store-helper checkpoint の continuation を前進させられない。必要なのは `do_init`/block-init semantics を保ちつつ、次 TB へ進む状態遷移を明示的に表現する設計であり、現行 inline body の再実行ループではそれを満たせない。

## 2026-05-23 追加実験メモ r1094-r1096

r1091-r1093 の結果を受け、「同じ TB body の再実行」ではなく「`RESUME_CURRENT` 後に `ctx.tb_ptr` が計画上の次 TB と一致しているなら、inline dispatcher の次 body へ進む」opt-in を追加した。flag は `QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_NEXT_TB=1`。`returnOnResumeCurrent` が有効な inline dispatcher で、result が `WASM64_TB_RESUME_CURRENT` かつ `ctx.tb_ptr == expectedNextPtrs[i]` の場合だけ外へ返さず fallthrough し、既存の expected-next 経路で `do_init` を 1 に戻して次の inlined body へ入る。さらに診断として、superblock return 時の `ctx.tb_ptr` が entry TB の `trace_last_next_tb` と一致する場合に `resume-next-match`、不一致の場合に `resume-next-miss` を state に付ける bit を追加した。最終 artifact は JS 548,338 bytes / Wasm 44,025,028 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1094-storesafeonly-store-checkpoint-advance-next-postwait20s.json`: r1090 baseline に `INLINE_RESUME_CURRENT_ADVANCE_NEXT_TB=1` を追加し、20 秒待機込みで測定。`displayClassification=desktop-visible`、`okSignal=true`、transition 13518 ms。superblock は 512 calls / 804 actual TB。`store-mmu-only` は 314 calls / 629 planned TB / 317 actual TB、`changed-tb+resume-current=312`。安全だが baseline と同じ実行形で、速度改善はない。
- `system-prep-ok-stable3-redesign-fork-r1095-storesafeonly-store-checkpoint-advance-next-nextmatchdiag.json`: `resume-next-match/miss` 診断追加後に同条件を再測。`displayClassification=desktop-visible`、`okSignal=true`、transition 15769 ms。superblock は 512 calls / 826 actual TB。state は `changed-tb+resume-current+resume-next-match=293` で、`store-mmu-only` は 295 calls / 298 actual TB、`byActualLength` は 1 TB が 293 件。つまり checkpoint 後の `ctx.tb_ptr` は計画上の next TB と一致しているが、それでも store-helper chain は 2-TB actual execution へ変換されていない。
- `system-prep-ok-stable3-redesign-fork-r1096-default-after-advance-next-code.json`: default-off smoke。transition 13540 ms、`displayClassification=desktop-visible`、`okSignal=true`。`superblockExec=false`。

追加結論更新: pointer selection は主因ではない。r1095 で `resume-next-match` が大量に出ており、store-helper checkpoint 後の `ctx.tb_ptr` は少なくとも entry TB の計画 next と一致している。しかし result は `RESUME_CURRENT` のまま残り、actual length も 1 TB に留まる。したがって次の redesign 課題は、「次 TB pointer を選ぶ」ことではなく、checkpoint result を消費して次 inlined TB の実行完了 result へ置き換える continuation/result contract である。`do_init`/block-init を保ったまま result local と dispatcher fallthrough を正しく再定義する必要があり、現行の return bypass だけでは不十分である。

### r1097 build/plan max TB widening check

`ADVANCE_NEXT_TB` の効果が chain length に制限されている可能性を確認するため、r1095 条件に `QEMU_WASM64_SUPERBLOCK_BUILD_MAX_TBS=8` と `QEMU_WASM64_SUPERBLOCK_PLAN_MAX_TBS=8` を追加して測った。

- `system-prep-ok-stable3-redesign-fork-r1097-storesafeonly-store-checkpoint-advance-next-build8-plan8.json`: `displayClassification=desktop-visible`、`okSignal=true`、transition 14655 ms。superblock は 512 calls / 823 actual TB / 1120 planned TB。`store-mmu-only` は 298 calls / 597 planned TB / 301 actual TB で、`changed-tb+resume-current+resume-next-match=296`、`byActualLength[1]=296`。build 側は length 5-8 の candidate も出たが、実行される store-helper chain はほぼ length 2 のままだった。build reason は `unknown-missing-helper-split=11987`、`non-store-helper-split=7278`、`cold-chain=4832` が支配し、`max-tbs` は 7 まで減った。

追加結論更新: store-helper path の詰まりは build/plan max TB 上限ではない。上限を 8 に広げても、実行中の `store-mmu-only` は 2-TB chain と 1 actual TB に張り付く。長い chain は主に helper-free 側や限られた candidate に出るだけで、store-helper checkpoint の continuation/result 問題を解かない。次は selector/length tuning ではなく、`RESUME_CURRENT` を中間 checkpoint として扱い、次 inlined TB の result で上書きできる dispatcher-level state machine、または translator-level で checkpoint を TB 境界と同等に再定義する larger-TU へ進む必要がある。

## 2026-05-23 追加実験メモ r1098-r1101

r1095/r1097 の `actualTbs=1` が stale `resultLocalIndex` による見かけの可能性を切るため、`ADVANCE_NEXT_TB` で next TB へ進む直前に result local を 0 にクリアする opt-in を追加した。flag は `QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_CLEAR_RESULT=1`。もし次 inlined body が正常 result を返しているのに古い `RESUME_CURRENT` が残っているだけなら、actual length が 2 以上へ伸びるはずだった。artifact は JS 549,361 bytes / Wasm 44,026,051 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1098-storesafeonly-store-checkpoint-advance-next-clearresult.json`: `ADVANCE_NEXT_TB=1` + `ADVANCE_CLEAR_RESULT=1`。20 秒待機込みでも final screenshot は `windows-blank-blue`、`okSignal=null`。superblock は 512 calls / 836 actual TB。`store-mmu-only` は 292 calls / 585 planned TB / 295 actual TB、`changed-tb+resume-current+resume-next-match=290`、`byActualLength[1]=290`。actual length は伸びない。
- `system-prep-ok-stable3-redesign-fork-r1099-storesafeonly-store-checkpoint-advance-next-clearresult-postwait40s.json`: 同条件を 40 秒待機で再測。`displayClassification=windows-device-problem-restart`、`okSignal=false`。superblock は 512 calls / 799 actual TB。`store-mmu-only` は 317 calls / 635 planned TB / 320 actual TB、`changed-tb+resume-current+resume-next-match=315`、`byActualLength[1]=315`。clear result は安全性を壊し、性能形も改善しない。
- `system-prep-ok-stable3-redesign-fork-r1100-default-after-advance-clearresult-code.json`: default-off smoke は transition 11270 ms だが screenshot 分類が `unknown`、`okSignal=null` だったため、単独では safety 証跡として弱い。
- `system-prep-ok-stable3-redesign-fork-r1101-default-after-advance-clearresult-code-postwait20s.json`: default-off を 20 秒待機で再測。`displayClassification=desktop-visible`、`okSignal=true`、transition 13500 ms。`superblockExec=false`。

追加結論更新: stale result local は主因ではない。result local を clear しても store-helper chain の actual length は伸びず、40 秒待機では device-problem restart へ落ちた。これは `RESUME_CURRENT` result 自体が安全 boundary のシグナルであり、単に消したり 0 で上書きしたりしてはいけないことを示す。次の redesign で必要なのは、result local を雑に消すことではなく、checkpoint を中間状態として明示し、次 TB 実行後の正しい result だけで外へ返す state machine である。その state machine は `do_init`/`BLOCK_IDX`/`ctx.tb_ptr` の整合性と、checkpoint を起こした helper の side effect 完了を同時に扱う必要がある。

## 2026-05-23 追加実験メモ r1102-r1107

r1095/r1097 の `store-mmu-only` が本当に「2 TB 目へ進めていない」のか、または「2 TB 目の store-helper checkpoint で戻っているが `actualTbs` に数えられていない」のかを切るため、superblock build metadata に chain 内各 TB の `tbPtr`、wasm size、helper class、helper access class、helper 名を追加した。さらに `wasm64_superblock_exec_js_stats()` に return 時の `ctx.tb_ptr` を渡し、`finalTbIndex` / `finalTbModuleHelperAccessClass` / `byFinalTbIndex` / `byStateAndFinalTbIndex` を記録するようにした。artifact は JS 553,379 bytes / Wasm 44,030,112 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1102-storesafeonly-store-checkpoint-advance-next-finaltbdiag-postwait20s.json`: r1095 条件に final-TB 診断を追加し、20 秒待機で測定。`displayClassification=desktop-visible`、`okSignal=true`、transition 14649 ms。superblock は 512 calls / 1116 planned TB / 802 actual TB。`store-mmu-only` は 315 calls / 631 planned TB / 318 actual TB。dominant state は `changed-tb+resume-current+resume-next-match=313` で、全件 `finalTbIndex=1`、`finalTbModuleHelperAccessClass=store-mmu-only`。recent sample の代表 chain は module 0 が helper-free、module 1 が `helper_stq_mmu` の `store-mmu-only` だった。
- `system-prep-ok-stable3-redesign-fork-r1103-storesafeonly-store-checkpoint-finaltbdiag-noadvance-postwait20s.json`: `ADVANCE_NEXT_TB` を外した同診断。`displayClassification=desktop-visible`、`okSignal=true`、transition 14693 ms。superblock は 512 calls / 1122 planned TB / 831 actual TB。`store-mmu-only` は 292 calls / 585 planned TB / 296 actual TB。こちらも dominant state は `changed-tb+resume-current+resume-next-match=289`、`finalTbIndex=1`、`finalTbModuleHelperAccessClass=store-mmu-only`。したがって final pointer だけでは advance の有無は切れない。
- `system-prep-ok-stable3-redesign-fork-r1104-storesafeonly-store-checkpoint-advance-next-helpertrace-max128.json` と `r1105 ... helpertrace-noadvance-max128.json`: helper trace を有効にして短く測ったが、`superblockExec.recent` が call-limit 後の `unknown` samples で流れ、store-helper sample の trace snapshot は残らなかった。両方とも safe desktop で、128 calls、`store-mmu-only` は 32 calls 程度。helper trace はこの測り方では判定材料にならない。
- `system-prep-ok-stable3-redesign-fork-r1106-storesafeonly-store-checkpoint-advance-next-exitafterstore-max128.json`: `ADVANCE_NEXT_TB=1` + `EXIT_AFTER_STORE_HELPER=1` + max128。`displayClassification=desktop-visible`、`okSignal=true`、transition 15791 ms。`store-mmu-only` は 32 calls / 65 planned TB / 35 actual TB、`changed-tb+resume-current+store-helper-exit+resume-next-match=30`。`exitAfterStoreHelperLast.name=helper_stq_mmu`。
- `system-prep-ok-stable3-redesign-fork-r1107-storesafeonly-store-checkpoint-exitafterstore-noadvance-max128.json`: `ADVANCE_NEXT_TB` なしで同じ `EXIT_AFTER_STORE_HELPER=1` 診断。`displayClassification=desktop-visible`、`okSignal=true`、transition 14743 ms。`store-mmu-only` は r1106 と同じ 32 calls / 65 planned TB / 35 actual TB、`changed-tb+resume-current+store-helper-exit+resume-next-match=30`。`exitAfterStoreHelperLast.name=helper_stq_mmu` も同じ。

追加結論更新: r1095/r1097 の `actualTbs=1` は「2 TB 目へ一切入れていない」という意味ではなく、dominant chain が TB0 を完走して TB1 の `helper_stq_mmu` checkpoint で戻っているため、TB1 が `ctx.superblock_run_tbs` の increment 位置まで到達していないことを示す。`ADVANCE_NEXT_TB` 有無で r1106/r1107 が同じ store-helper-exit を出すため、現行の詰まりは pointer advance ではない。問題は「checkpointed TB を部分実行した後、外側 boundary へ戻らずに同じ TB の helper 後 continuation へ安全に進む契約」がないことである。次の redesign は chain selector ではなく、TB 内 store-helper checkpoint を中間 continuation として扱う state machine、または translator-level larger-TU で helper 後 continuation point を明示する方向に絞る。

## 2026-05-23 追加実験メモ r1108-r1111

r1102-r1107 の結果から、`actualTbs=1` は TB1 の store-helper checkpoint で止まっていることを示すと分かった。そこで「内部 consume を 1 回だけに絞れば安全か」を既存 flag で確認した。`INLINE_CONSUME_RESUME_CURRENT_MAX=2` は実装上、最初の checkpoint を 1 回だけ consume して同一 TB body を再実行する条件に相当する。さらに helper-free only の実用 path と、store-helper trigger 診断の改善を確認した。診断改善後の artifact は JS 553,679 bytes / Wasm 44,030,412 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1108-storesafeonly-store-checkpoint-consume-sametb-max2-postwait20s.json`: `INLINE_CONSUME_RESUME_CURRENT=1` + `REQUIRE_SAME_TB=1` + `MAX=2`。20 秒待機後に `windows-device-problem-restart`、`okSignal=false`。transition は 3303 ms。superblock は 512 calls / 1195 planned TB / 1160 actual TB。`store-mmu-only` は 123 calls / 252 planned TB / 217 actual TB、`byActualLength` は 2 が 82 件、3 が 6 件まで伸びたが unsafe。
- `system-prep-ok-stable3-redesign-fork-r1109-storesafeonly-store-checkpoint-consume-sametb-max3-postwait20s.json`: `MAX=3`。20 秒待機後に `windows-device-problem-restart`、`okSignal=false`。transition は 2164 ms。superblock は 512 calls / 1345 planned TB / 1337 actual TB。`store-mmu-only` は 93 calls / 244 planned TB / 237 actual TB、`byActualLength` は 3 が 56 件まで伸びたが unsafe。
- `system-prep-ok-stable3-redesign-fork-r1110-helperfree-inlinebody-finaldiag-postwait20s.json`: store-safe / store checkpoint / consume / advance 系を外し、helper-free inline superblock のみを 20 秒待機で測定。`displayClassification=desktop-visible`、`okSignal=true`、transition 14711 ms。superblock は 512 calls / 1198 planned TB / 1194 actual TB。helper-free は 512 calls すべてを占め、actual length は 2 が 375 件、3 が 92 件、4 が 41 件。安全だが速度は store-safe baseline と同じ 14 秒台で、単独では性能改善にならない。
- `system-prep-ok-stable3-redesign-fork-r1111-storecheckpoint-exitafterstore-modulelastdiag-max128.json`: store-helper trigger 診断に module 情報を追加した後の max128 smoke。`displayClassification=desktop-visible`、`okSignal=true`、transition 14670 ms。`storeHelperLast` / `exitAfterStoreHelperLast` に `tbIndex=1`、`moduleHelperAccessClasses=[store-mmu-only, store-mmu-only]`、`moduleHelperNames=[[helper_stq_mmu],[helper_stq_mmu]]` が残り、chain 内どの TB で store helper checkpoint が発火したかを直接確認できるようになった。

追加結論更新: 同一 TB checkpoint の内部 consume は、1 回だけでも unsafe である。`MAX=2` は actual TB を大きく伸ばすが、20 秒後に device-problem restart へ落ちる。したがって「checkpoint-aware state machine」を作るとしても、単に fused module 内で `BLOCK_IDX` continuation を進めるだけでは不十分で、外側 boundary が提供している scheduler/timer/device 側の同期を明示的に扱う必要がある。一方、helper-free superblock は安全で actual TB は伸びるが、現状では壁時計改善が出ない。次の redesign 判断は、store-helper を内部 consume するのではなく、外側 boundary を維持したまま compile/build/cache overhead を下げる方向、または translator-level larger-TU で helper 後 continuation と scheduler 同期を同じ契約に含める方向に寄せる。

## 2026-05-23 追加実験メモ r1112-r1118

外側 boundary を維持する方向の低リスク案として、superblock build/probe の negative cache を試した。最初の実装では `QEMU_WASM64_SUPERBLOCK_NEGATIVE_CACHE_HOT_DELTA=N` が有効な場合、build 失敗後に同じ hot edge の trace/background probe と実行 dispatch probe の両方を N hits 分 skip した。これは build candidate 数を大きく減らしたが、実行される superblock mix も変わるため r1115 で unsafe になった。そこで実装を修正し、negative cache は trace/background build probe だけを抑制し、実行 dispatch では従来通り build probe を許す形にした。現行コードはこの background-only 版である。

- `system-prep-ok-stable3-redesign-fork-r1112-helperfree-inlinebody-negcache-code-baseline-postwait20s.json`: negative-cache code 追加後、delta 未指定の helper-free baseline。`displayClassification=desktop-visible`、`okSignal=true`、transition 15787 ms。superblock は 512 calls / 1196 planned TB / 1182 actual TB。build candidates は 76371、`skipped-too-short=71593`、`skipped-attempt-limit=1344`。
- `system-prep-ok-stable3-redesign-fork-r1113-helperfree-inlinebody-negcache256-postwait20s.json`: 初期実装の `NEGATIVE_CACHE_HOT_DELTA=256`。`displayClassification=desktop-visible`、`okSignal=true`、transition 14663 ms。build candidates は 42877、`skipped-too-short=39138`、`skipped-attempt-limit=109` まで減った。ただしこの時点では dispatch probe も skip しており、実行 mix が変わりうる。
- `system-prep-ok-stable3-redesign-fork-r1114-storesafe-storecheckpoint-negcache256-postwait20s.json`: 初期実装の store-safe + delta256。`displayClassification=desktop-visible`、`okSignal=true`、transition 12456 ms。build candidates は 40576 まで減り、単発では速く見えた。
- `system-prep-ok-stable3-redesign-fork-r1115-storesafe-storecheckpoint-negcache256-repeat-postwait20s.json`: r1114 repeat。`windows-device-problem-restart`、`okSignal=false`、transition 10130 ms。初期実装の dispatch skip は候補 mix を変えすぎ、safe design として扱えない。
- `system-prep-ok-stable3-redesign-fork-r1116-storesafe-storecheckpoint-negcache-code-baseline-postwait20s.json`: 現 artifact で delta 未指定の store-safe baseline。`displayClassification=desktop-visible`、`okSignal=true`、transition 15803 ms。superblock は 512 calls / 1118 planned TB / 808 actual TB。build candidates は 73167、`skipped-too-short=67091`、`skipped-attempt-limit=1518`。
- `system-prep-ok-stable3-redesign-fork-r1117-storesafe-storecheckpoint-bg-negcache256-postwait20s.json`: 修正後 background-only negative cache、delta256。`displayClassification=desktop-visible`、`okSignal=true`、transition 14689 ms。superblock は 512 calls / 1121 planned TB / 818 actual TB。build candidates は 42504、`skipped-too-short=37505`、`skipped-attempt-limit=205`。
- `system-prep-ok-stable3-redesign-fork-r1118-storesafe-storecheckpoint-bg-negcache256-repeat-postwait20s.json`: r1117 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 15875 ms。build candidates は 42779、`skipped-too-short=38386`、`skipped-attempt-limit=251`。安全性は再現したが、壁時計は 14.7-15.9 秒帯で安定改善とは言えない。

追加結論更新: build/probe negative cache は、background-only に限れば safety を壊さず candidate 数と `skipped-attempt-limit` を大きく減らせる。一方、実行 dispatch probe まで skip すると r1115 のように unsafe になりうるため採用不可である。background-only 版は overhead 削減の補助として有効だが、単独では G2 transition を安定して短縮しない。現時点の実用的な安全 path は「store-helper checkpoint は外へ返す」「helper-free superblock は許可」「background build/probe は backoff で抑制」までで、性能改善には dispatch/cache のより直接的な削減、または translator-level larger-TU の再設計が必要である。

## 2026-05-23 追加実験メモ r1119-r1124

dispatch/cache の直接削減として `QEMU_WASM64_SUPERBLOCK_EXEC_USE_HEADER_CACHE=1` を追加した。これは `QEMU_WASM64_SUPERBLOCK_EXEC_CACHE_ONLY=1` と違い、miss 時は従来通り `wasm64_superblock_build_probe()` を許し、`WasmTBHeader.superblock_func` と `superblock_chain_len` が既に有効な hot edge だけ C 側 header cache から直接実行する。さらに r1122 以降の現行実装では、同じ opt-in が有効で `header->superblock_func` が存在する場合、trace/background build probe の JS cache-hit 記録も省く。edge が変わると既存通り `superblock_func` / `superblock_chain_len` / negative cache を clear するため、実行 semantics は store-helper outer boundary を維持したままである。最新 artifact は JS 553,679 bytes / Wasm 44,032,576 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1119-storesafe-storecheckpoint-headercache-postwait20s.json`: header cache のみ、negative cache なし。`displayClassification=desktop-visible`、`okSignal=true`、transition 14647 ms。superblock は 512 calls / 1117 planned TB / 824 actual TB。`store-mmu-only` は 294 calls / 589 planned TB / 297 actual TB、helper-free は 218 calls / 528 planned TB / 527 actual TB。build candidates は 69597、`cache-hit=2470`、`skipped-attempt-limit=1496`。dispatch 側の JS cache-hit は減ったが、background probe はまだ多い。
- `system-prep-ok-stable3-redesign-fork-r1120-storesafe-storecheckpoint-headercache-bg-negcache256-postwait20s.json`: header cache + background-only negative cache delta256。`displayClassification=desktop-visible`、`okSignal=true`、transition 12388 ms。superblock は 512 calls / 1122 planned TB / 807 actual TB。build candidates は 37809、`cache-hit=2430`、`skipped-attempt-limit=137`。単発では 12 秒台まで改善した。
- `system-prep-ok-stable3-redesign-fork-r1121-storesafe-storecheckpoint-headercache-bg-negcache256-repeat-postwait20s.json`: r1120 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 16950 ms。superblock は 512 calls / 1124 planned TB / 815 actual TB。build candidates は 43910、`cache-hit=3103`、`skipped-attempt-limit=272`。安全性は維持したが、壁時計は大きく揺れた。
- `system-prep-ok-stable3-redesign-fork-r1122-storesafe-storecheckpoint-headercache-bgskip-bg-negcache256-postwait20s.json`: background probe も header cache hit 時に省く現行実装。`displayClassification=desktop-visible`、`okSignal=true`、transition 15835 ms。superblock は 512 calls / 1126 planned TB / 821 actual TB。build candidates は 42985、`cache-hit=1305`、`skipped-attempt-limit=227`。JS cache-hit は半減したが、壁時計は 15 秒台。
- `system-prep-ok-stable3-redesign-fork-r1123-storesafe-storecheckpoint-headercache-bgskip-bg-negcache256-repeat-postwait20s.json`: r1122 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 14645 ms。superblock は 512 calls / 1122 planned TB / 814 actual TB。build candidates は 39645、`cache-hit=1010`、`skipped-attempt-limit=188`。安全性は再現し、JS cache-hit 削減も再現した。
- `system-prep-ok-stable3-redesign-fork-r1124-storesafe-headercache-bgneg256-traceruntime-postinput-postwait20s.json`: r1123 条件に `QEMU_WASM64_TRACE_RUNTIME=1` と `QEMU_WASM64_TRACE_POST_INPUT=1` を URL-only で追加。20 秒待機後も `sysprep-dialog-open`、`okSignal=false`。transition は 13513 ms。superblock は 512 calls / 1122 planned TB / 795 actual TB。build candidates は 4991、`cache-hit=166`、`skipped-attempt-limit=0` まで落ちたが、OK close が成立しなかった。既存 trace runtime を post-input に重ねるだけでは safe path にならない。

追加結論更新: positive header cache と background-only negative cache は、store-helper boundary を変えずに JS build/probe churn を減らせる。特に現行 r1122/r1123 実装では `cache-hit` が r1117/r1118 の 3614-4274 から 1010-1305 まで落ちた。一方、transition は 12.4-17.0 秒の範囲で揺れ、安定した速度改善とは言えない。したがって root cause は単純な build/probe cache-hit overhead だけではない。r1124 により、既存 trace runtime dispatcher を post-input に重ねるだけでも OK close を壊すことが分かった。現行の安全な実用 path は「store-helper checkpoint は外側 boundary へ返す」「helper-free/store-mmu-only admission を維持」「dispatch は positive header cache、background は negative/backoff + header-hit skip」までで確定できるが、G2 transition を安定して短縮するには、外側 boundary の per-TB 再入コストそのものを scheduler/timer/device 同期込みで再設計するか、translator-level larger-TU へ進む必要がある。

## 2026-05-23 追加実験メモ r1125-r1126

r1123 の safe path では `tcgExitReasons.byReason.budget=3262` と budget exit が支配的だったため、外側 boundary 頻度を既存 URL flag だけで広げられるか確認した。条件は r1123 の `store-safe + store checkpoint + header cache + background negative cache` を維持し、`QEMU_WASM64_TCG_RUNTIME_TB_BUDGET` と `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET` だけを上書きした。

- `system-prep-ok-stable3-redesign-fork-r1125-storesafe-headercache-bgneg256-runtimebudget262144-postwait20s.json`: runtime budget 262144。20 秒待機後も `sysprep-dialog-open`、`okSignal=false`、transition は null。`maxDiff=0.0079` で画面遷移もほぼ進まず、TCG entries は 96、budget exits は 94、host yields は 3 まで減った。superblock は 512 calls / 896 actual TB。budget exit を大きく減らすと OK close が成立しない。
- `system-prep-ok-stable3-redesign-fork-r1126-storesafe-headercache-bgneg256-runtimebudget131072-postwait20s.json`: runtime budget 131072。`displayClassification=desktop-visible`、`okSignal=true` まで戻ったが、transition は 27258 ms へ悪化。TCG entries は 288、budget exits は 285、host yields は 9。superblock は 512 calls / 813 actual TB で r1123 と同等だが、build candidates は 53683、`skipped-attempt-limit=883` まで増えた。

追加結論更新: budget exit は単なる JS/C overhead ではなく、Windows 側の timer/scheduler/device progress を保つ同期 boundary として働いている。budget を広げれば外側 re-entry 回数は減るが、262144 では semantic progress が止まり、131072 でも安全性は戻る一方で大幅に遅くなる。したがって次の設計は「budget boundary を間引く」ではなく、boundary ごとの timer/device 同期を保ったまま TB dispatch/selection の無駄を減らすか、larger-TU 内に同等の同期点を明示的に持ち込む必要がある。

## 2026-05-23 追加実験メモ r1127-r1128

budget boundary 自体を広げるのは r1125-r1126 で否定的だったため、同じ boundary/timer 同期を保ったまま browser worker の post-input host yield cadence だけを URL-only で確認した。base は r1123 と同じ `store-safe + store checkpoint + header cache + background negative cache` である。worker BH は各 CPU slice の前後で due timers を回し、`QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL` で JS host yield をまとめる。

- `system-prep-ok-stable3-redesign-fork-r1127-storesafe-headercache-bgneg256-postinput-hostyield64-postwait20s.json`: post-input host yield interval 64。`displayClassification=desktop-visible`、`okSignal=true` だが、transition は 15817 ms へ悪化。TCG entries は 3520、schedules は 65、host yields は 55。superblock は 512 calls / 813 actual TB。host yield を減らしても速度改善にはならない。
- `system-prep-ok-stable3-redesign-fork-r1128-storesafe-headercache-bgneg256-postinput-hostyield8-postwait20s.json`: post-input host yield interval 8。`displayClassification=desktop-visible`、`okSignal=true`、transition 14656 ms。TCG entries は 3280、schedules は 420、host yields は 410。superblock は 512 calls / 832 actual TB。host yield を増やしても r1123 とほぼ同等で、明確な改善はない。

追加結論更新: post-input host yield cadence はこの safe superblock path の主要レバーではない。64 へ減らすと悪化し、8 へ増やしても r1123 と同等に留まる。budget/timer boundary と host yield cadence の単純 tuning では G2 transition の安定短縮に届かない。次の redesign は、既存 BH/timer 同期 cadence を保ちながら、どの TB を実行するか、どの TB を事前に安全な larger unit へまとめるかを変える必要がある。

## 2026-05-23 追加実験メモ r1129-r1130

r1123/r1128 の `superblockExec` は `call-limit=1` を記録し、512 calls で安全な superblock 実行を止めていた。そこで current artifact のまま、`QEMU_WASM64_SUPERBLOCK_EXEC_MAX_CALLS` だけを広げ、call 上限が G2 の律速かを確認した。base は r1123 の `store-safe + store checkpoint + header cache + background negative cache`。

- `system-prep-ok-stable3-redesign-fork-r1129-storesafe-headercache-bgneg256-maxcalls1024-postwait20s.json`: max calls 1024。`displayClassification=desktop-visible`、`okSignal=true`、transition 14634 ms。superblock は 1024 calls / 2215 planned TB / 1655 actual TB。r1123 の 512 calls / 814 actual TB から実行量はほぼ倍増したが、transition は同等。`store-mmu-only` は 554 calls / 558 actual TB、helper-free は 470 calls / 1097 actual TB。
- `system-prep-ok-stable3-redesign-fork-r1130-storesafe-headercache-bgneg256-maxcalls2048-postwait20s.json`: max calls 2048。20 秒待機後に `windows-device-problem-restart`、`okSignal=false`。transition は 10108 ms。superblock は 2048 calls / 5021 planned TB / 3571 actual TB。helper-free は 1082 calls / 2596 actual TB まで伸びたが、safe path ではなくなった。build candidates も 175837、`cache-hit=18779` と大きく増えた。

追加結論更新: `SUPERBLOCK_EXEC_MAX_CALLS` は 512 が早すぎるわけではない。1024 にしても安全だが速度は変わらず、2048 では device-problem restart へ落ちる。したがって「より長く同じ safe superblock policy を走らせる」だけでは G2 は閉じない。次の larger-unit redesign は、実行回数を増やすのではなく、どの TB 群をまとめるか、store-helper checkpoint 後にどこで外側同期へ戻すかを再設計する必要がある。

## 2026-05-23 追加実験メモ r1131-r1133

r1130 の unsafe 化が store-helper 側の長時間実行によるものか、単に helper-free 実行量を増やした副作用かを切り分けた。まず store-safe と store-helper checkpoint を外し、helper-free superblock だけで `SUPERBLOCK_EXEC_MAX_CALLS=2048` を走らせた。続いて、既存の `QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_CALL_BUDGET` は build/cache gate だけでは header cache hit 済みの helper-bearing fused function 実行を止められないため、C dispatch 側にも `wasm64_superblock_inline_helper_budget_admission_blocked()` を追加した。この admission は JS 側 `_funcMeta` を参照し、helper budget exhaustion 後に `helperClass != none` の cached inline body を通常 TB fallback へ戻す。最新 artifact はこの guard を含み、feature-off では従来 path を変えない。

- `system-prep-ok-stable3-redesign-fork-r1131-helperfree-headercache-bgneg256-maxcalls2048-postwait20s.json`: helper-free のみ、max calls 2048。`displayClassification=desktop-visible`、`okSignal=true`、transition 17010 ms。superblock は 2048 calls / 4529 planned TB / 4512 actual TB、すべて helper-free。安全だが r1123/r1129 より速くならず、helper-free 実行量を増やすだけでは G2 改善にならない。
- `system-prep-ok-stable3-redesign-fork-r1132-storesafe-headercache-bgneg256-helperbudget512-maxcalls2048-postwait20s.json`: store-safe + store checkpoint を維持し、max calls 2048 と `INLINE_HELPER_CALL_BUDGET=512` を併用。`displayClassification=desktop-visible`、`okSignal=true`、transition 16930 ms。superblock は 2048 calls / 4459 planned TB / 3937 actual TB。`inlineHelperChainCalls=512`、`inlineHelperBudgetExhausted=true`、`inlineHelperBudgetExecSkips=1561`。store-mmu-only は 512 calls / 516 actual TB で止まり、その後は helper-free 1536 calls / 3421 actual TB へ移った。新しい dispatch guard は header cache hit 漏れを止められている。
- `system-prep-ok-stable3-redesign-fork-r1133-storesafe-headercache-bgneg256-current-control-postwait20s.json`: guard 追加後の current-control。`displayClassification=desktop-visible`、`okSignal=true`、transition 14647 ms。superblock は 512 calls / 1124 planned TB / 820 actual TB。store-mmu-only は 304 calls / 307 actual TB、helper-free は 208 calls / 513 actual TB。feature-off で新 guard は通常 path を壊していない。

追加結論更新: store-helper-heavy な max2048 は r1130 で unsafe だったが、helper-free の max2048 は r1131 で安全だった。したがって store-helper 実行量は unsafe 化の主要因である。一方、r1132 の hybrid は store-helper を 512 calls に抑え、残りを helper-free に回して安全化できたが、transition は 16.9 秒で遅い。helper budget + dispatch admission は安全性制御としては有効だが、性能改善策ではない。次の redesign は store-helper を予算で抑えて helper-free を延長する方向ではなく、どの TB 群を larger unit 化するか、外側 scheduler/timer/device 同期をどこに保持するかを変える必要がある。

## 2026-05-23 追加実験メモ r1134-r1136

r1131 の helper-free max2048 が安全だが 17.0 秒と遅かったため、helper-free unit の幅不足かを URL-only で確認した。r1131 条件に `QEMU_WASM64_SUPERBLOCK_BUILD_MAX_TBS=8` と `QEMU_WASM64_SUPERBLOCK_PLAN_MAX_TBS=8` を追加し、さらに r1132 の store-helper budget hybrid にも同じ maxTBS8 を重ねた。

- `system-prep-ok-stable3-redesign-fork-r1134-helperfree-headercache-bgneg256-maxcalls2048-maxtbs8-postwait20s.json`: helper-free のみ、max calls 2048、maxTBS8。`displayClassification=desktop-visible`、`okSignal=true`、transition 14660 ms。superblock は 2048 calls / 4552 planned TB / 4527 actual TB。build 側では length 5-8 candidate が少数 compile されたが、実行側は length 2-4 だけで、5-8 TB chain は実行されなかった。
- `system-prep-ok-stable3-redesign-fork-r1135-helperfree-headercache-bgneg256-maxcalls2048-maxtbs8-repeat-postwait20s.json`: r1134 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 14684 ms。superblock は 2048 calls / 4543 planned TB / 4516 actual TB。実行側 length 5 は 1 sample だけで、ほぼ length 2-4 のまま。r1134 の 14.66 秒帯は再現したが、r1123/r1133 の current-control と同等であり、明確な高速化ではない。
- `system-prep-ok-stable3-redesign-fork-r1136-storesafe-headercache-bgneg256-helperbudget512-maxcalls2048-maxtbs8-postwait20s.json`: r1132 hybrid に maxTBS8 を追加。`displayClassification=desktop-visible`、`okSignal=true`、transition 17022 ms。superblock は 2048 calls / 4450 planned TB / 3926 actual TB。`inlineHelperChainCalls=512`、`inlineHelperBudgetExhausted=true`、`inlineHelperBudgetExecSkips=1774`。store-mmu-only は 512 calls / 515 actual TB、helper-free は 1536 calls / 3411 actual TB。build 側では length 5-8 candidate が増えたが、多くは helper budget で reject され、実行側の改善にはならなかった。

追加結論更新: maxTBS8 は helper-free-only path を安全に保ち、r1134/r1135 では r1131 の 17 秒 outlier を 14.7 秒帯へ戻した。しかし実行された helper-free chain はほぼ 2-4 TB のままで、current-control より速いわけではない。r1136 では store-helper budget hybrid の遅さも解消しなかった。したがって「helper-free の TB 上限を 8 に広げる」だけでは larger-unit redesign になっていない。次は planner が生成する TB 群そのもの、特に store-helper を含む chain の構成制限、または外側同期を保った translator-level unit の契約へ進む必要がある。

## 2026-05-23 追加実験メモ r1137-r1140

store-helper を含む chain の構成制限として、`QEMU_WASM64_SUPERBLOCK_STORE_HELPER_MAX_CHAIN_TBS=N` を `tcg/wasm64.c` に追加した。これは store-mmu helper を含む fused chain が N TB を超える直前で planner が `store-helper-chain-limit` として切る opt-in で、未指定時は従来挙動を変えない。r1130 では `store-mmu-only` が length 2/3/4 の混在で 966 calls まで伸びて unsafe だったため、まず N=2 で「helper-free prefix + store-helper TB」程度に固定した。build 後 artifact は JS 554,848 bytes / Wasm 44,033,903 bytes / worker 31,158 bytes。

- `system-prep-ok-stable3-redesign-fork-r1137-storesafe-headercache-bgneg256-current-control-after-chainlimit-code-postwait20s.json`: feature-off control。`displayClassification=desktop-visible`、`okSignal=true`、transition 14635 ms。superblock は 512 calls / 1124 planned TB / 813 actual TB。store-mmu-only は 312 calls / 315 actual TB、helper-free は 200 calls / 498 actual TB。未指定時の通常 path は壊れていない。
- `system-prep-ok-stable3-redesign-fork-r1138-storesafe-headercache-bgneg256-storehelper-chainmax2-maxcalls2048-postwait20s.json`: r1130 条件に `STORE_HELPER_MAX_CHAIN_TBS=2` を追加。`displayClassification=desktop-visible`、`okSignal=true`、transition 14699 ms。superblock は 2048 calls / 4318 planned TB / 3067 actual TB。store-mmu-only は 1261 calls / 1284 actual TB まで伸びたが、`byLength` は length 2 のみ。build reason は `store-helper-chain-limit=44`。r1130 の device-problem restart は再現せず、安全側へ戻った。
- `system-prep-ok-stable3-redesign-fork-r1139-storesafe-headercache-bgneg256-storehelper-chainmax2-maxcalls2048-repeat-postwait20s.json`: r1138 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 14655 ms。superblock は 2048 calls / 4295 planned TB / 2828 actual TB。store-mmu-only は 1472 calls / 1483 actual TB、全て length 2。`store-helper-chain-limit=39`。安全性と 14.7 秒帯は再現した。
- `system-prep-ok-stable3-redesign-fork-r1140-storesafe-headercache-bgneg256-storehelper-chainmax2-maxcalls4096-postwait20s.json`: chainmax2 のまま max calls 4096。`displayClassification=desktop-visible`、`okSignal=true` で安全だが、transition は 17013 ms へ悪化。superblock は 4096 calls / 8347 planned TB / 4718 actual TB。store-mmu-only は 3631 calls / 3637 actual TB、全て length 2。call volume をさらに増やしても速度改善にはならない。

追加結論更新: r1138/r1139 により、r1130 の unsafe 化は store-helper の単純な call 数だけではなく、store-helper を含む fused chain の長さ・構成が大きく関与していると判断できる。`STORE_HELPER_MAX_CHAIN_TBS=2` は max2048 でも safe path を再現し、r1130 の length 3/4 store-helper chain を排除できた。一方、transition は current-control と同等の 14.7 秒帯であり、max4096 では遅くなる。したがってこの制限は安全な構成ルールとして有望だが、単独の性能 fix ではない。次の redesign はこの chainmax2 を土台に、store-helper TB 後の外側同期を保ったまま dispatch/build churn をさらに減らすか、translator-level unit で同等の同期点を持つ方向へ進める。

## 2026-05-23 追加実験メモ r1141-r1145

chainmax2 の次に、background/trace 側の superblock build churn を削れるか確認した。`wasm64_trace_record_transition()` の background build probe を止め、dispatch 側の on-demand build だけにする `QEMU_WASM64_SUPERBLOCK_DISABLE_BACKGROUND_BUILD=1` を一時実装して測定した。しかし opt-in 有効時は unsafe で、さらにこのコードを含む artifact では feature-off の chainmax2 max2048 repeat も不安定になったため、この background-disable 実装は最終 artifact から外した。最終 artifact は再び `STORE_HELPER_MAX_CHAIN_TBS` のみを含む状態で、JS 554,848 bytes / Wasm 44,033,903 bytes。

- `system-prep-ok-stable3-redesign-fork-r1141-storesafe-headercache-bgneg256-chainmax2-current-control-after-bgdisable-code-postwait20s.json`: background-disable code を含む artifact で feature-off、chainmax2 max2048。`windows-device-problem-restart`、`okSignal=false`、transition 11256 ms。superblock は 2048 calls / 3467 actual TB。build candidates が 181163、`cache-hit=19276`、`skipped-too-short=156317` と大きく増え、r1138/r1139 の safe pattern を再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r1142-storesafe-headercache-bgneg256-chainmax2-disablebgbuild-maxcalls2048-postwait20s.json`: `DISABLE_BACKGROUND_BUILD=1` 有効。`windows-device-problem-restart`、`okSignal=false`、transition 12375 ms。build candidates は 7766 まで激減し、`skipped-too-short=0` になったが、helper-free が 1379 calls / 3244 actual TB まで増え、safe path ではなかった。background build を止めると churn は下がるが実行 mix が変わりすぎる。
- `system-prep-ok-stable3-redesign-fork-r1143-storesafe-headercache-bgneg256-chainmax2-maxcalls2048-after-bgdisable-code-repeat-postwait20s.json`: background-disable code を含む artifact の feature-off repeat。`windows-device-problem-restart`、`okSignal=false`、transition 15802 ms。superblock は 2048 calls / 2681 actual TB。store-mmu-only は全て length 2 だが unsafe で、chainmax2 だけではこの artifact の max2048 を安定化できなかった。
- `system-prep-ok-stable3-redesign-fork-r1144-storesafe-headercache-bgneg256-current-control-after-bgdisable-code-max512-postwait20s.json`: 同 artifact の max512 current-control。`displayClassification=desktop-visible`、`okSignal=true`、transition 13571 ms。max512 の基本安全 path は壊れていない。
- `system-prep-ok-stable3-redesign-fork-r1145-storesafe-headercache-bgneg256-chainmax2-maxcalls2048-after-bgdisable-revert-postwait20s.json`: background-disable code を削除して rebuild/copy 後、chainmax2 max2048 を再測定。`displayClassification=desktop-visible`、`okSignal=true`、transition 15798 ms。superblock は 2048 calls / 2684 actual TB。store-mmu-only は 1592 calls / 1604 actual TB、全て length 2。安全側へ戻ったが、速度は 15.8 秒で current-control より速くない。

追加結論更新: background build を完全に止める案は不採用である。候補数は大幅に下がるが、dispatch on-demand build だけでは実行 mix が変わり、device-problem restart へ落ちる。chainmax2 は length 3/4 store-helper chain を排除する安全ルールとして残す価値があるが、max2048 では artifact や実行 mix によってまだ揺れるため「十分条件」ではない。次の redesign は background build を単純に無効化するのではなく、safe mix を保つ prebuild/cache policy、または store-helper checkpoint 後の外側同期を明示的に扱う larger-unit contract を設計する必要がある。

## 2026-05-23 追加実験メモ r1146-r1148

background build を完全に止めるのではなく、C planner で chain_len が 0/1 と分かった時点で JS builder に渡さず NULL を返す `QEMU_WASM64_SUPERBLOCK_BUILD_C_REJECT_TOO_SHORT=1` を一時実装して確認した。これは JS 側の `skipped-too-short` と同じ最終結果を C 側で早める意図だったが、repeat で unsafe になったため最終 artifact から削除した。最終 source/artifact は `STORE_HELPER_MAX_CHAIN_TBS` のみを保持し、`BUILD_C_REJECT_TOO_SHORT` は含まない。

- `system-prep-ok-stable3-redesign-fork-r1146-chainmax2-featureoff-after-creject-code-postwait20s.json`: C reject code を含むが feature-off。`displayClassification=desktop-visible`、`okSignal=true`、transition 15865 ms。superblock は 2048 calls / 2673 actual TB。build candidates は 41671、`skipped-too-short=39387`。feature-off は r1145 と同等で、通常 path は壊していない。
- `system-prep-ok-stable3-redesign-fork-r1147-chainmax2-crejecttooshort-maxcalls2048-postwait20s.json`: `BUILD_C_REJECT_TOO_SHORT=1` 有効。`displayClassification=desktop-visible`、`okSignal=true`、transition 14651 ms。build candidates は 2527、`skipped-too-short=0` まで下がり、単発では有望に見えた。superblock は 2048 calls / 3096 actual TB、store-mmu-only は全て length 2。
- `system-prep-ok-stable3-redesign-fork-r1148-chainmax2-crejecttooshort-maxcalls2048-repeat-postwait20s.json`: r1147 repeat。`windows-device-problem-restart`、`okSignal=false`、transition 12402 ms。build candidates は 26552、`cache-hit=20171`、helper-free は 1368 calls / 3233 actual TB まで増え、safe mix を保てなかった。

追加結論更新: C-side too-short reject は JS builder churn を大きく削るが、background-disable と同じく safe mix を安定して保てない。単発 r1147 の 14.65 秒は再現せず、r1148 で device-problem restart へ落ちたため不採用である。削るべき対象は `skipped-too-short` の JS 呼び出しそのものではなく、その呼び出しが作っている prebuild/cache mix を壊さずに軽量化する契約である。次は単純な probe 削減ではなく、cache key 生成や lookup の低コスト化、または store-helper checkpoint の外側同期を含む larger-unit 設計へ進める。

## 2026-05-23 追加実験メモ r1149-r1151

r1148 の失敗を受け、C で too-short を無音で捨てるのではなく、JS builder と同等の `skipped-too-short` counters を軽量 recorder で残す `QEMU_WASM64_SUPERBLOCK_BUILD_LIGHTWEIGHT_TOO_SHORT=1` を一時実装して確認した。これは stats/candidate 記録を保ちつつ JS builder 本体の env 解析・sample 構築を避ける狙いだったが、feature-off artifact 自体が max2048 chainmax2 で unsafe になったため、この実装も最終 artifact から削除した。最終 artifact は再び `STORE_HELPER_MAX_CHAIN_TBS` のみを含む状態である。

- `system-prep-ok-stable3-redesign-fork-r1149-chainmax2-featureoff-after-lighttooshort-code-postwait20s.json`: lightweight code を含む artifact で feature-off、chainmax2 max2048。`windows-device-problem-restart`、`okSignal=false`、transition 12411 ms。superblock は 2048 calls / 4009 actual TB。helper-free は 1325 calls、store-mmu-only は 723 calls。feature-off でも safe mix を再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r1150-chainmax2-lighttooshort-maxcalls2048-postwait20s.json`: `LIGHTWEIGHT_TOO_SHORT=1` 有効。`windows-device-problem-restart`、`okSignal=false`、transition 12402 ms。`cTooShortFastPath=157319` と recorder は動いたが、build candidates は 182991、cache-hit は 19613、helper-free は 1333 calls / 3151 actual TB まで増え、safe path ではなかった。
- `system-prep-ok-stable3-redesign-fork-r1151-current-control-after-lighttooshort-revert-max512-postwait20s.json`: lightweight code を削除して rebuild/copy 後の max512 current-control。`displayClassification=desktop-visible`、`okSignal=true`、transition 15834 ms。superblock は 512 calls / 805 actual TB。最終 artifact の基本安全 path は維持されている。

追加結論更新: lightweight too-short recorder も不採用である。stats を保っても、max2048 chainmax2 の safe mix は artifact 変更に敏感であり、probe/recording 経路の単純な軽量化では安定しない。ここまでの negative check から、build/probe churn を減らすには「呼び出しを減らす」のではなく、現在の prebuild/cache/timer 同期が作る実行 mix を保存したまま内部コストを下げる必要がある。より根本的には、store-helper checkpoint 後に外側同期へ戻す契約を持つ larger-unit / translator-level 設計が次の主対象である。

## 2026-05-23 追加実験メモ r1152-r1156

一時実装を削除した最終 artifact で、chainmax2 の実用的な call 上限を再確認した。最終 source/artifact は `QEMU_WASM64_SUPERBLOCK_STORE_HELPER_MAX_CHAIN_TBS` のみを追加で保持し、`DISABLE_BACKGROUND_BUILD` / `BUILD_C_REJECT_TOO_SHORT` / `LIGHTWEIGHT_TOO_SHORT` は含まない。

- `system-prep-ok-stable3-redesign-fork-r1152-chainmax2-finalartifact-maxcalls2048-postwait20s.json`: final artifact の chainmax2 max2048。`windows-device-problem-restart`、`okSignal=false`、transition 12366 ms。superblock は 2048 calls / 3991 actual TB。helper-free が 1311 calls / 3099 actual TB まで増え、store-mmu-only は 737 calls / 892 actual TB。store-helper chain は全て length 2 だが、max2048 は安全条件ではなかった。
- `system-prep-ok-stable3-redesign-fork-r1153-current-control-finalartifact-max512-postwait20s.json`: final artifact の current-control max512 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 15764 ms。superblock は 512 calls / 815 actual TB。基本安全 path は維持。
- `system-prep-ok-stable3-redesign-fork-r1154-chainmax2-finalartifact-maxcalls1024-postwait20s.json`: chainmax2 max1024。`displayClassification=desktop-visible`、`okSignal=true`、transition 14652 ms。superblock は 1024 calls / 1651 actual TB。helper-free は 457 calls / 1080 actual TB、store-mmu-only は 567 calls / 571 actual TB、全て length 2。
- `system-prep-ok-stable3-redesign-fork-r1155-chainmax2-finalartifact-maxcalls1024-repeat-postwait20s.json`: r1154 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 14642 ms。superblock は 1024 calls / 1659 actual TB。helper-free 466 calls、store-mmu-only 558 calls で mix も近い。max1024 は現 artifact で再現性がある。
- `system-prep-ok-stable3-redesign-fork-r1156-chainmax2-finalartifact-maxcalls1536-postwait20s.json`: chainmax2 max1536。`windows-device-problem-restart`、`okSignal=false`、transition 10155 ms。superblock は 1536 calls / 2817 actual TB。helper-free が 914 calls / 2192 actual TB まで増え、max1536 でも unsafe 側へ落ちた。

追加結論更新: chainmax2 は store-helper length 3/4 を排除するが、call 上限を大きく広げる十分条件ではない。final artifact では max1024 が 2 回安全で 14.64-14.65 秒、max1536 と max2048 は helper-free-heavy に寄って device-problem restart になる。実用上の安全候補は `STORE_HELPER_MAX_CHAIN_TBS=2 + EXEC_MAX_CALLS=1024` だが、これは current-control と同程度の速度帯であり、根本的な G2 短縮ではない。次の redesign は call 上限 tuning から離れ、safe mix の内部コスト削減または外側同期を含む larger-unit contract に進める。

## 2026-05-23 追加実験メモ r1157-r1159

safe mix を壊さずに内部コストを見える化するため、`QEMU_WASM64_SUPERBLOCK_BUILD_TIMING_DETAIL=1` を opt-in で追加した。これは `wasm64_superblock_build_js()` 内の setup / read-modules / summarize-helpers / cache-lookup / parse-modules / fuse / validate / compile / instantiate などの累計を `superblockBuilds.timingDetail` に記録するだけで、未指定時は timing collection を行わない。build は通過し、served artifact は JS 557,481 bytes / Wasm 44,036,536 bytes になった。

- `system-prep-ok-stable3-redesign-fork-r1157-current-control-after-buildtiming-code-max512-postwait20s.json`: timing code 追加後の feature-off current-control。`displayClassification=desktop-visible`、`okSignal=true`、transition 14632 ms。superblock は 512 calls / 811 actual TB。`timingDetail` は null で、未指定時に詳細計測は出ない。基本安全 path は維持。
- `system-prep-ok-stable3-redesign-fork-r1158-current-control-buildtimingdetail-max512-postwait20s.json`: r1157 条件に `BUILD_TIMING_DETAIL=1` を追加。`displayClassification=desktop-visible`、`okSignal=true`、transition 14737 ms。superblock は 512 calls / 818 actual TB。build candidates は 41241、attempted 512、cacheHits 1051、skippedTooShort 39465。`timingDetail.totalMs` は約 368.13 ms、上位 phase は setup 74.69 ms、fuse 73.57 ms、validate 44.58 ms、compile 44.49 ms、parse-modules 32.52 ms。outcome 別では compile-ok 512 件が約 222.73 ms、skipped-too-short 39465 件が約 123.08 ms、cache-hit 1051 件が約 17.18 ms。
- `system-prep-ok-stable3-redesign-fork-r1159-chainmax2-buildtimingdetail-max1024-postwait20s.json`: chainmax2 max1024 に `BUILD_TIMING_DETAIL=1` を追加。`displayClassification=desktop-visible`、`okSignal=true`、transition 14761 ms。superblock は 1024 calls / 1660 actual TB、helper-free 472 calls、store-mmu-only 552 calls。build candidates は 39993、attempted 512、cacheHits 2014、skippedTooShort 37241、store-helper-chain-limit 31。`timingDetail.totalMs` は約 379.18 ms、上位 phase は setup 80.60 ms、fuse 67.51 ms、compile 46.49 ms、validate 45.42 ms、parse-modules 30.83 ms。outcome 別では compile-ok 512 件が約 219.32 ms、skipped-too-short 37241 件が約 122.69 ms、cache-hit 2014 件が約 31.94 ms。

追加結論更新: `BUILD_TIMING_DETAIL` は opt-in 計測として使える。current-control と chainmax2 max1024 はどちらも安全を維持し、timing 有効時の wall time は 14.7 秒帯に収まった。一方、superblock builder 内部で見える累計は約 0.37-0.38 秒で、too-short 呼び出し全体も約 0.12 秒、cache-hit 全体も約 0.02-0.03 秒に留まる。したがって、次の redesign で単純に key/lookup/too-short の JS 内処理を削っても G2 を数秒縮める余地は小さい。主対象は引き続き、safe mix を保った larger-unit contract、特に store-helper checkpoint 後に外側同期へ戻す境界の明示化である。

## 2026-05-23 追加実験メモ r1160-r1168

store-helper checkpoint 後に「外側同期」として何が進んでいるかを切り分けるため、`QEMU_WASM64_SUPERBLOCK_BOUNDARY_EPOCH_STATS=1` を opt-in で追加した。`util/main-loop.c` 側の main-loop/timer epoch と、既存 host-event seq を superblock entry/exit で観測し、`superblockBoundaryEpochs` に entry/exit、store checkpoint exit、checkpoint 後 entry の delta を記録する。さらに max1024 の perturbation を避けるため、後続で `QEMU_WASM64_SUPERBLOCK_BOUNDARY_EPOCH_SAMPLE_INTERVAL=N` も追加した。未指定時は既存 path を変えない。served artifact は sample interval 追加後 JS 563,399 bytes / Wasm 44,043,906 bytes。

- `system-prep-ok-stable3-redesign-fork-r1160-current-control-after-boundaryepoch-code-max512-postwait20s.json`: boundary epoch code 追加後の feature-off current-control。`displayClassification=desktop-visible`、`okSignal=true`、transition 13530 ms。superblock は 512 calls / 805 actual TB。`superblockBoundaryEpochs` は出ず、未指定時の基本安全 path は維持。
- `system-prep-ok-stable3-redesign-fork-r1161-current-control-boundaryepoch-max512-postwait20s.json`: max512 current-control に `BOUNDARY_EPOCH_STATS=1`。`displayClassification=desktop-visible`、`okSignal=true`、transition 13517 ms。boundary samples は entry 512 / exit 512。store checkpoint exit は 312、checkpoint 後 entry も 312。entry delta は mainLoopSeq 8 / timerSeq 2 / hostEventSeq 0 で、504/512 は zero。重要なのは、store checkpoint exit delta が 312/312 zero、checkpoint 後 entry delta も 312/312 zero だったこと。現在の safe path では、store-helper checkpoint 直後の次 superblock entry までに main-loop/timer/host-event epoch が進むことは通常ない。
- `system-prep-ok-stable3-redesign-fork-r1162-chainmax2-boundaryepoch-max1024-postwait20s.json`: chainmax2 max1024 に全量 boundary stats。transition 14688 ms で screenshot は `windows-blank-blue`、`okSignal=null`。boundary samples は entry 1043 / exit 1024、store checkpoint exit 732。checkpoint 後 entry delta は 730/731 zero、1 件だけ mainLoopSeq +1。全量 JS 計測は max1024 path を perturb する可能性が高い。
- `system-prep-ok-stable3-redesign-fork-r1163-chainmax2-after-boundaryepoch-code-max1024-postwait20s.json`: 同 artifact の feature-off chainmax2 max1024。`displayClassification=desktop-visible`、`okSignal=true`、transition 14695 ms。superblock は 1024 calls / 1445 actual TB、boundary samples は 0。コード追加自体ではなく、境界 JS サンプル取得が max1024 を揺らしている。
- `system-prep-ok-stable3-redesign-fork-r1164-chainmax2-boundaryepoch-sample8-max1024-postwait20s.json`: sample interval 8。`windows-device-problem-restart`、`okSignal=false`、transition 11330 ms。boundary samples は 258 まで減ったが、build candidates は 171494、cache hits 18246、skipped-too-short 152206 へ跳ね、実行 mix が unsafe 側へ崩れた。
- `system-prep-ok-stable3-redesign-fork-r1165-chainmax2-boundaryepoch-sample64-max1024-postwait20s.json`: sample interval 64。`windows-device-problem-restart`、`okSignal=false`、transition 10120 ms。boundary samples は 34 だけだが同じ失敗。checkpoint 後 entry delta は 9/11 zero、2 件 mainLoopSeq +1。
- `system-prep-ok-stable3-redesign-fork-r1166-chainmax2-mainloopepoch-only-max1024-postwait20s.json`: `QEMU_WASM64_MAIN_LOOP_EPOCH_STATS=1` のみ。`displayClassification=desktop-visible`、`okSignal=true`、transition 14662 ms。superblock は 1024 calls / 1653 actual TB。main-loop epoch 収集単体は max1024 を壊していない。
- `system-prep-ok-stable3-redesign-fork-r1167-chainmax2-boundaryepoch-sample1000000-max1024-postwait20s.json`: boundary stats 有効だが実質サンプルなし。`displayClassification=desktop-visible`、`okSignal=true`、transition 12368 ms。boundary samples は 0。boundary flag と main-loop epoch 有効化だけでは安全で、entry/exit の JS サンプル呼び出しが perturbation の主因。
- `system-prep-ok-stable3-redesign-fork-r1168-chainmax2-boundaryepoch-sample256-max1024-postwait20s.json`: sample interval 256。`windows-device-problem-restart`、`okSignal=false`、transition 10134 ms。boundary samples は entry 5 / exit 5 だけでも unsafe 側へ落ちた。

追加結論更新: boundary epoch 計測の安全な主証拠は r1161 の max512 all-call run である。そこで store-helper checkpoint exit と次 entry の間に main-loop/timer/host-event epoch は進んでおらず、safe path が必要としている「外側 boundary」は full main-loop wait や timer progress そのものではない可能性が高い。より有力なのは、C dispatch/CPU loop に戻ることで復元される `ctx.do_init`、`BLOCK_IDX`/TB handoff、exit request/lookup、device 状態確認などの局所的な契約である。max1024 では boundary JS サンプルが数件でも実行 mix を壊すため、境界 epoch stats は max1024 の定量判断には使わない。次の redesign は「checkpoint 後に main-loop を必ず回す」ではなく、store-helper TB 後の C dispatch 契約を明文化し、その契約を保ったまま larger unit 化または translator-level unit 化する方向で進める。

## 2026-05-23 追加実験メモ r1169-r1183

boundary epoch の次に、superblock dispatch の成功 call 自体にどれだけ時間があるかを低侵襲で見るため、`QEMU_WASM64_SUPERBLOCK_EXEC_TIMING_DETAIL=1` を一時実装した。最初は既存 `superblockExec` JS stats に timing 集計を piggyback したが、timing off でも hot JS stats 関数の形が変わり、max1024 の safe envelope を揺らした。次に timing を opt-in 専用の別 JS stats call へ分離したが、最終的に artifact 形状の敏感さを増やす診断と判断し、source から削除した。最終 served artifact は exec timing 実装を含まず、JS 563,399 bytes / Wasm 44,043,906 bytes。

- `system-prep-ok-stable3-redesign-fork-r1169-current-control-after-exectiming-code-max512-postwait20s.json`: piggyback 版 code の feature-off max512。`windows-blank-blue`、`okSignal=null`、transition 14659 ms。timing は null。単発で不安定。
- `system-prep-ok-stable3-redesign-fork-r1170-current-control-exectiming-max512-postwait20s.json`: piggyback 版 timing 有効 max512。`displayClassification=desktop-visible`、`okSignal=true`、transition 15790 ms。timing は 512 samples、dispatch total 35.0 ms、buildProbe 28.1 ms、call 5.2 ms、post 0.18 ms。
- `system-prep-ok-stable3-redesign-fork-r1171-chainmax2-exectiming-max1024-postwait20s.json`: piggyback 版 timing 有効 chainmax2 max1024。safe だが transition 19182 ms。timing は 1024 samples、dispatch total 48.8 ms、buildProbe 38.3 ms、call 7.5 ms。
- `system-prep-ok-stable3-redesign-fork-r1172-current-control-after-exectiming-code-repeat-max512-postwait20s.json`: piggyback 版 feature-off max512 repeat。safe、transition 12399 ms。r1169 は単発不安定だが、診断 code が揺れを増やしている疑いは残った。
- `system-prep-ok-stable3-redesign-fork-r1173-chainmax2-after-exectiming-code-featureoff-max1024-postwait20s.json`: piggyback 版 feature-off max1024。`windows-device-problem-restart`、`okSignal=false`、transition 14683 ms。build candidates 132674、cacheHits 13140、skippedTooShort 119088 へ跳ねたため、piggyback 実装は不採用。
- `system-prep-ok-stable3-redesign-fork-r1174-current-control-after-exectiming-split-code-max512-postwait20s.json`: split 版 code の feature-off max512。safe、transition 14679 ms。timing null。
- `system-prep-ok-stable3-redesign-fork-r1175-chainmax2-after-exectiming-split-code-featureoff-max1024-postwait20s.json`: split 版 code の feature-off max1024。safe、transition 14684 ms。superblock は 1024 calls / 1656 actual TB。
- `system-prep-ok-stable3-redesign-fork-r1176-current-control-exectiming-split-max512-postwait20s.json`: split 版 timing 有効 max512。safe だが transition 18085 ms。timing は 512 samples、dispatch total 37.6 ms、buildProbe 30.0 ms、call 5.7 ms。
- `system-prep-ok-stable3-redesign-fork-r1177-chainmax2-exectiming-split-max1024-postwait20s.json`: split 版 timing 有効 max1024。safe、transition 16953 ms。timing は 1024 samples、dispatch total 45.6 ms、buildProbe 35.3 ms、call 6.9 ms。ただし別 JS call のため timing 自体が wall time を perturb する。
- `system-prep-ok-stable3-redesign-fork-r1178-chainmax2-after-exectiming-lastfix-featureoff-max1024-postwait20s.json`: timing helper class 修正後の feature-off max1024。`windows-device-problem-restart`、transition 10121 ms。unused opt-in JS 関数の形だけでも max1024 が揺れることを再確認した。
- `system-prep-ok-stable3-redesign-fork-r1179-current-control-exectiming-lastfix-max512-postwait20s.json`: helper class 修正後の timing 有効 max512。safe、transition 16958 ms。dispatch total 38.6 ms、buildProbe 31.2 ms、call 5.6 ms。分類は `store-mmu-only` 300 samples / 9.6 ms、`none` 212 samples / 29.0 ms。
- `system-prep-ok-stable3-redesign-fork-r1180-chainmax2-exectiming-lastfix-max1024-postwait20s.json`: helper class 修正後の timing 有効 max1024。`windows-device-problem-restart`、transition 10105 ms。helper-free-heavy へ寄ったため max1024 timing は信頼しない。
- `system-prep-ok-stable3-redesign-fork-r1181-current-control-after-exectiming-revert-max512-postwait20s.json`: exec timing code 削除後の final max512。safe、transition 15769 ms。timing null。
- `system-prep-ok-stable3-redesign-fork-r1182-chainmax2-after-exectiming-revert-max1024-postwait20s.json`: exec timing code 削除後の final max1024 単発。`windows-device-problem-restart`、transition 10104 ms。max1024 の揺れは残った。
- `system-prep-ok-stable3-redesign-fork-r1183-chainmax2-after-exectiming-revert-repeat-max1024-postwait20s.json`: r1182 repeat。safe、transition 14653 ms。superblock は 1024 calls / 1741 actual TB。max1024 は安全候補ではあるが、単発 pass を前提にできるほど強くない。

追加結論更新: exec timing の一時診断から、成功した superblock dispatch/call の C 側で見える合計は max512 で約 35-39 ms、chainmax2 max1024 でも約 45-49 ms しかない。`call_wasm_tb` 本体は max512 で約 5-6 ms、max1024 で約 7 ms 程度で、成功 call の固定費だけを削っても G2 を数秒縮める説明にはならない。一方、診断 code は opt-in でも artifact 形状を揺らし、max1024 を unsafe mix に押しやすい。したがって `EXEC_TIMING_DETAIL` は source から外し、結論だけを採用する。次の redesign は successful dispatch の micro-cost ではなく、safe/unsafe mix を決める build/cache/admission と、store-helper checkpoint 後の C dispatch 契約を保つ larger-unit model に集中する。

## 2026-05-23 追加実験メモ r1184-r1188

max1024 の unsafe run は build candidates/cache hits/skipped-too-short が 13-17 万級へ跳ねるため、background build を完全停止する r1142 ではなく、初期 prebuild/cache mix は残して storm だけ止める opt-in guard を追加した。新しい env は `QEMU_WASM64_SUPERBLOCK_BACKGROUND_BUILD_MAX_PROBES=N`。`wasm64_trace_record_transition()` の background build probe だけを数え、N 回を超えた後は build probe を skip する。dispatch 側の on-demand build は止めない。発火状況は `superblockBackgroundBuildGuard` に probes/skips/maxProbes として記録する。未指定時は従来挙動である。guard 追加後 artifact は JS 564,062 bytes / Wasm 44,045,127 bytes。

- `system-prep-ok-stable3-redesign-fork-r1184-current-control-after-bgbuildguard-code-max512-postwait20s.json`: guard code 追加後の feature-off max512。`displayClassification=desktop-visible`、`okSignal=true`、transition 12370 ms。superblock は 512 calls / 816 actual TB。guard stats は null。未指定時の基本安全 path は維持。
- `system-prep-ok-stable3-redesign-fork-r1185-chainmax2-after-bgbuildguard-code-featureoff-max1024-postwait20s.json`: guard code 追加後の feature-off chainmax2 max1024。`displayClassification=desktop-visible`、`okSignal=true`、transition 14669 ms。superblock は 1024 calls / 1433 actual TB。build candidates 41598、cacheHits 1389、skippedTooShort 39343。guard stats は null。未指定時の max1024 safe run も確認。
- `system-prep-ok-stable3-redesign-fork-r1186-chainmax2-bgbuildguard30000-max1024-postwait20s.json`: chainmax2 max1024 に `BACKGROUND_BUILD_MAX_PROBES=30000`。`displayClassification=desktop-visible`、`okSignal=true`、transition 12379 ms。build candidates は 30218 へ下がり、guard は probes 30000 / skips 9216。superblock は 1024 calls / 1660 actual TB。単発では 12.4 秒帯へ改善。
- `system-prep-ok-stable3-redesign-fork-r1187-chainmax2-bgbuildguard30000-repeat-max1024-postwait20s.json`: r1186 repeat。`displayClassification=desktop-visible`、`okSignal=true`、transition 14667 ms。build candidates は 30217、guard は probes 30000 / skips 13312。safe と storm 抑制は再現したが、12.4 秒帯の速度改善は再現せず、14.7 秒帯へ戻った。
- `system-prep-ok-stable3-redesign-fork-r1188-chainmax2-bgbuildguard30000-max1536-postwait20s.json`: 従来 unsafe だった max1536 に同じ guard。build candidates は 30242 まで抑え、guard は skips 63488 まで発火したが、`windows-device-problem-restart`、`okSignal=false`、transition 13502 ms。superblock は 1536 calls / 2423 actual TB、helper-free 697 calls、store-mmu-only 839 calls。max1536 の unsafe は build storm だけではなく実行量/mix 自体にもある。

追加結論更新: `BACKGROUND_BUILD_MAX_PROBES` は、完全 background-disable と違って初期 prebuild/cache mix を残しつつ storm だけ抑えられるため、opt-in 診断兼安全 guard として保持する価値がある。max1024 では candidates を 30k 級に抑えて 2 回とも safe だった。一方、速度改善は repeat で消え、max1536 は guard ありでも unsafe だった。したがって次の redesign は「background build storm を抑える」だけでは足りず、call volume と helper-free/store-helper mix の admission、または store-helper checkpoint 後の C dispatch 契約を保持した larger-unit model へ進む必要がある。

## 2026-05-23 追加実験メモ r1189-r1196

r1188 で build storm を抑えても max1536 が unsafe だったため、call 数ではなく実際に superblock 内で走った TB 数を admission できる opt-in guard を追加した。新しい env は `QEMU_WASM64_SUPERBLOCK_EXEC_MAX_ACTUAL_TBS=N`。`wasm64_superblock_dispatch()` の累積 `ctx.superblock_run_tbs` が N 以上になった後は superblock dispatch を止め、`superblockExec.byOutcome["actual-tb-limit"]` に 1 回だけ記録する。未指定または 0 のときは従来挙動である。guard 追加後 artifact は JS 564,081 bytes / Wasm 44,045,762 bytes。

- `system-prep-ok-stable3-redesign-fork-r1189-current-control-after-maxactual-code-max512-postwait20s.json`: actual-TB guard code 追加後の feature-off max512。`displayClassification=desktop-visible`、`okSignal=true`、transition 14637 ms。superblock は 512 calls / 815 actual TB。`actual-tb-limit` は出ず、default-off path は維持。
- `system-prep-ok-stable3-redesign-fork-r1190-chainmax2-after-maxactual-code-featureoff-max1024-postwait20s.json`: feature-off chainmax2 max1024。`displayClassification=desktop-visible`、`okSignal=true`、transition 14655 ms。superblock は 1024 calls / 1659 actual TB、helper-free 470 calls / 1102 actual TB、store-mmu-only 554 calls / 557 actual TB。default-off の max1024 safe envelope は維持。
- `system-prep-ok-stable3-redesign-fork-r1191-chainmax2-bgbuildguard30000-maxactual1700-max1536-postwait20s.json`: r1188 条件に `BACKGROUND_BUILD_MAX_PROBES=30000` と `EXEC_MAX_ACTUAL_TBS=1700`。`displayClassification=desktop-visible`、`okSignal=true`、transition 14641 ms。superblock は 1052 calls / 1700 actual TB、`actual-tb-limit=1`。helper-free は 482 calls / 1126 actual TB、store-mmu-only は 570 calls / 574 actual TB。build candidates は 30215、guard skips 13312。
- `system-prep-ok-stable3-redesign-fork-r1192-chainmax2-bgbuildguard30000-maxactual1900-max1536-postwait20s.json`: maxactual1900。safe、transition 14648 ms。superblock は 1127 calls / 1900 actual TB、`actual-tb-limit=1`。helper-free 583 calls / 1344 actual TB、store-mmu-only 544 calls / 556 actual TB。
- `system-prep-ok-stable3-redesign-fork-r1193-chainmax2-bgbuildguard30000-maxactual2100-max1536-postwait20s.json`: maxactual2100。safe、transition 15801 ms。superblock は 1355 calls / 2100 actual TB、`actual-tb-limit=1`。helper-free 557 calls / 1290 actual TB、store-mmu-only 798 calls / 810 actual TB。
- `system-prep-ok-stable3-redesign-fork-r1196-chainmax2-bgbuildguard30000-maxactual2100-repeat-max1536-postwait20s.json`: r1193 repeat。safe、transition 14709 ms。superblock は 1323 calls / 2100 actual TB、`actual-tb-limit=1`。helper-free 1338 actual TB、store-mmu-only 762 actual TB。maxactual2100 は 2 回安全。
- `system-prep-ok-stable3-redesign-fork-r1195-chainmax2-bgbuildguard30000-maxactual2200-max1536-postwait20s.json`: maxactual2200。`windows-device-problem-restart`、`okSignal=false`、transition 12416 ms。superblock は 1250 calls / 2200 actual TB、`actual-tb-limit=1`。helper-free 1594 actual TB、store-mmu-only 606 actual TB。limit は発火したが間に合わず unsafe。
- `system-prep-ok-stable3-redesign-fork-r1194-chainmax2-bgbuildguard30000-maxactual2300-max1536-postwait20s.json`: maxactual2300。`windows-device-problem-restart`、transition 10213 ms。superblock は 1314 calls / 2301 actual TB、`actual-tb-limit=1`。helper-free 1686 actual TB、store-mmu-only 615 actual TB。r1195 と同じく、actual-TB limit が高すぎると unsafe 側へ入る。

追加結論更新: `EXEC_MAX_ACTUAL_TBS` は、max1536 の unsafe を build storm からさらに切り分ける opt-in admission guard として有効である。`BACKGROUND_BUILD_MAX_PROBES=30000` 併用時、1700/1900/2100 actual TB は safe、2200/2300 actual TB は unsafe になった。これは「call 数」だけでは説明できない。r1195 は 1250 calls で r1193 の 1355 calls より少ないのに失敗しており、実行量と helper-free/store-helper mix の組み合わせが境界を決めている。特に unsafe run は helper-free actual TB が 1594-1686 まで伸び、safe repeat の 1290-1338 より高い。したがって次の redesign では、単なる `EXEC_MAX_CALLS` ではなく actual-TB/mix admission を使って安全 envelope を保ちつつ、その envelope 内の内部コストを下げるか、store-helper checkpoint 後の C dispatch contract を保持する larger-unit model に進める必要がある。なお 2100 guard は安全性診断としては有用だが、transition は 14.7-15.8 秒帯であり、G2 を破る性能改善ではない。

## 2026-05-23 追加実験メモ r1197-r1204

r1195/r1196 の比較から helper-free と store-mmu-only の mix が境界を決めている可能性が高くなったため、chain 全体の helper access flags を C 側の `WasmTBHeader` superblock cache に保存し、class 別の opt-in admission を追加した。新しい env は `QEMU_WASM64_SUPERBLOCK_EXEC_MAX_HELPER_FREE_ACTUAL_TBS=N` と `QEMU_WASM64_SUPERBLOCK_EXEC_MAX_STORE_MMU_ACTUAL_TBS=N`。helper-free chain と store-mmu-only chain だけをそれぞれ累積 actual TB で止め、`helper-free-actual-tb-limit` / `store-mmu-actual-tb-limit` に記録する。最終 artifact は JS 564,141 bytes / Wasm 44,048,595 bytes。

- `system-prep-ok-stable3-redesign-fork-r1197-current-control-after-helperfreecap-code-max512-postwait20s.json`: helper-free cap code 追加後の feature-off max512。safe、transition 14697 ms。superblock は 512 calls / 827 actual TB。default-off max512 は維持。
- `system-prep-ok-stable3-redesign-fork-r1198-chainmax2-after-helperfreecap-code-featureoff-max1024-postwait20s.json`: helper-free cap code 追加後の feature-off max1024。`sysprep-dialog-open`、`okSignal=false`。superblock は 1024 calls / 1654 actual TB。単発 outlier として扱い、store cap 追加後の r1201 で再確認した。
- `system-prep-ok-stable3-redesign-fork-r1199-chainmax2-bgbuildguard30000-helperfreecap1400-max1536-postwait20s.json`: total cap なし、background guard あり、helper-free cap 1400。`helper-free-actual-tb-limit=1` は発火し、helper-free は 1401 actual TB で止まったが、store-mmu-only が 955 calls / 961 actual TB まで増え、`windows-device-problem-restart`。helper-free だけを抑えると store 側へ実行量が逃げる。
- `system-prep-ok-stable3-redesign-fork-r1200-current-control-after-storecap-code-max512-postwait20s.json`: store cap code 追加後の feature-off max512。safe、transition 14637 ms。superblock は 512 calls / 802 actual TB。default-off max512 は維持。
- `system-prep-ok-stable3-redesign-fork-r1201-chainmax2-after-storecap-code-featureoff-max1024-postwait20s.json`: store cap code 追加後の feature-off max1024。safe、transition 14632 ms。superblock は 1024 calls / 1654 actual TB、helper-free 1082 actual TB、store-mmu-only 572 actual TB。r1198 は再現せず、max1024 は引き続き repeat-required だが default-off は壊れていない。
- `system-prep-ok-stable3-redesign-fork-r1202-chainmax2-bgbuildguard30000-helperfreecap1400-storecap800-max1536-postwait20s.json`: helper-free cap 1400 + store cap 800。単発では safe、transition 15769 ms。superblock は 1383 calls / 2200 actual TB、helper-free 1400 actual TB、store-mmu-only 800 actual TB。r1195 と同じ total actual 2200 でも、mix を変えると単発 safe になった。
- `system-prep-ok-stable3-redesign-fork-r1203-chainmax2-bgbuildguard30000-helperfreecap1400-storecap800-repeat-max1536-postwait20s.json`: r1202 repeat。`windows-device-problem-restart`、transition 10164 ms。superblock は 1376 calls / 2201 actual TB、helper-free 1401 actual TB、store-mmu-only 800 actual TB。1400/800 mix cap は安定しなかった。
- `system-prep-ok-stable3-redesign-fork-r1204-chainmax2-bgbuildguard30000-helperfreecap1300-storecap750-max1536-postwait20s.json`: cap を 1300/750 へ下げたが、`windows-device-problem-restart`、transition 12385 ms。superblock は 1208 calls / 2051 actual TB、helper-free 1301 actual TB、store-mmu-only 750 actual TB。total actual は r1196 の safe 2100 より低いが unsafe になった。

追加結論更新: mix は確かに境界要素である。r1202 は r1195 と同じ 2200 actual TB でも、helper-free/store-mmu-only の配分を変えると単発 safe になった。一方、class cap は安全策としては未成熟である。class ごとに superblock を部分停止すると `not-hot` / `no-func` / `too-short` が数千から数万へ増え、build candidates/cache hits/guard skips も大きく揺れる。r1204 は 2051 actual TB でも unsafe で、単純な「helper-free N + store M」上限だけでは、total cap のように実行 shape を安定保存できない。次の redesign は class 別 cap を production 方針にするのではなく、admission 失敗後にその class の build/cache/probe も抑える、または最初から safe mix を作る build policy に進める必要がある。現時点で一番安定した安全 envelope は total actual cap 2100 だが、これは性能改善ではない。

## 2026-05-23 追加実験メモ r1205-r1209

r1202/r1203/r1204 の失敗原因が「class budget 到達後も同 class の build/probe/cache が継続し、fallback shape が暴れること」かを確認するため、class budget exhaustion を `wasm64_superblock_build_probe()` からも参照できる thread-local state に移し、budget 到達後は該当 class の JS builder 呼び出しを避けるようにした。dispatch 側でも build_probe が class budget で NULL を返した場合は `helper-free-actual-tb-limit` / `store-mmu-actual-tb-limit` として報告する。未指定時は budget が 0 なので抑制は無効である。最終 artifact は JS 564,141 bytes / Wasm 44,050,215 bytes。

- `system-prep-ok-stable3-redesign-fork-r1205-current-control-after-classbuildblock-code-max512-postwait20s.json`: build-block code 追加後の feature-off max512。`windows-device-problem-restart`、transition 7858 ms。superblock は 512 calls / 1207 actual TB、helper-free 1172 actual TB。build candidates 178459、cacheHits 18970、skippedTooShort 156269。default-off でも artifact shape が unsafe mix へ揺れた単発 outlier。
- `system-prep-ok-stable3-redesign-fork-r1208-current-control-after-classbuildblock-code-repeat-max512-postwait20s.json`: r1205 repeat。safe、transition 14639 ms。superblock は 512 calls / 814 actual TB、helper-free 503 actual TB、store-mmu-only 311 actual TB。build candidates 41098、cacheHits 1218、skippedTooShort 39067。r1205 は再現しなかったが、max512 も repeat-required な敏感さは残る。
- `system-prep-ok-stable3-redesign-fork-r1206-chainmax2-after-classbuildblock-code-featureoff-max1024-postwait20s.json`: feature-off max1024。safe、transition 15769 ms。superblock は 1024 calls / 1652 actual TB、helper-free 1083 actual TB、store-mmu-only 569 actual TB。default-off max1024 は維持。
- `system-prep-ok-stable3-redesign-fork-r1207-chainmax2-bgbuildguard30000-classbuildblock-helperfree1400-store800-max1536-postwait20s.json`: r1202/r1203 条件に build-block を追加。safe、transition 15781 ms。superblock は 1392 calls / 2200 actual TB、helper-free 1400 actual TB、store-mmu-only 800 actual TB。build candidates は r1202 の 138467 / r1203 の 64123 から 7735 まで下がり、cacheHits 501、skippedTooShort 7034、chainLimit 5、guardSkips 2048。
- `system-prep-ok-stable3-redesign-fork-r1209-chainmax2-bgbuildguard30000-classbuildblock-helperfree1400-store800-repeat-max1536-postwait20s.json`: r1207 repeat。safe、transition 14654 ms。superblock は 1385 calls / 2200 actual TB、helper-free 1400 actual TB、store-mmu-only 800 actual TB。build candidates 7834、cacheHits 507、skippedTooShort 7127、guardSkips 1024。r1203 の repeat unsafe は再現せず、class cap + build/probe suppression はこの条件で安全性と churn 抑制を再現した。

追加結論更新: class budget 到達後に同 class の build/probe を止める設計は、class cap 単独より明確に良い。r1207/r1209 は 1400/800 mix cap で 2 回 safe になり、r1203 の unsafe repeat と比べて candidates/cacheHits/skippedTooShort/guardSkips を大幅に抑えた。ただし wall time は 14.65-15.78 秒で、G2 を破る性能改善ではない。また r1205 の feature-off max512 outlier は、hot path のわずかな構造変更でも safe mix が揺れる現状を再確認している。次の redesign はこの「budget と build/probe policy を一体化する」方向を保持しつつ、単なる停止ではなく、safe mix を planner/cache policy で直接作り、停止後の通常 TCG fallback 依存を減らす必要がある。

## 2026-05-23 追加実験メモ r1210-r1212

r1207/r1209 の class budget + build/probe suppression が性能改善につながらない理由を切り分けるため、worker timeline 付きの再計測を行った。`MEASURE_WORKER_TIMELINE_MS=500` / `MEASURE_WORKER_SELF_TIMELINE_MS=500` の r1210 と、`MEASURE_WORKER_SELF_TIMELINE_MS=2000` の r1211 は、どちらも timeline 取得自体が scheduling を perturb したため、最終的な safe/unsafe 判定には使わない。非 timeline の r1212 で同条件を再実行し、r1209 と同じ safe path を再確認した。

- `system-prep-ok-stable3-redesign-fork-r1210-classbuildblock-hf1400-store800-timeline-max1536-postwait20s.json`: r1209 条件に 500 ms timeline を追加。`windows-blank-blue`、transition 17538 ms。superblock は 1404 calls / 2200 actual TB。timeline 上は入力 3 件が 2205 ms 時点で worker/qemuInput/usbHid/xHCI に到達し、hard IRQ も同時点で 4 件配送済みだった。以後も TCG entry/timer/IRQ は進むが、表示遷移は 17.5 秒まで遅れた。
- `system-prep-ok-stable3-redesign-fork-r1211-classbuildblock-hf1400-store800-selftimeline2s-max1536-postwait20s.json`: 2 秒間隔 self timeline のみ。`windows-device-problem-restart`、transition 12370 ms。superblock は 1286 calls / 2201 actual TB、class limit は発火したが、guest timer progress は 24、hard IRQ は 49 に留まり、timeline 取得で実行 shape が unsafe 側へ倒れた。
- `system-prep-ok-stable3-redesign-fork-r1212-classbuildblock-hf1400-store800-repeat2-max1536-postwait20s.json`: timeline なし repeat。`displayClassification=desktop-visible`、transition 14667 ms。superblock は 1387 calls / 2200 actual TB、helper-free 1400 actual TB、store-mmu-only 800 actual TB。build candidates 7803、cacheHits 519、skippedTooShort 7086、guardSkips 2048。r1209 の safe/churn 低減を再現した。

追加結論更新: timeline 取得は低頻度でもこの workload では perturbation が大きく、max1536 class-budget path の pass/fail 判定に使えない。一方、r1210 の時系列から、ブラウザ入力、QEMU input handler、USB HID report、xHCI doorbell/IRQ までは action 後約 2.2 秒で到達している。残りの 12-15 秒は「入力が worker に届かない」問題ではなく、入力後に Windows 側が timer/IRQ/CPU loop を進めて desktop-visible へ戻るまでの処理である。r1209/r1212 は superblock candidates を 7-8k に抑え、successful call の内部コストも過去計測で数十 ms 規模だったため、builder/dispatch micro-cost 削減では数秒短縮を説明できない。次の redesign は cap を増やすのではなく、safe mix を planner/cache policy で作ること、または store-helper checkpoint 後に C dispatch 契約を保ちながら IRQ/timer/exit 確認をより大きな単位で進める設計に絞る。

## 2026-05-23 追加実験メモ r1213-r1216

class budget を「消費後に止める」だけでなく、実行前に projected actual TB で budget 超過を避ければ safe mix がより安定するかを確認するため、`QEMU_WASM64_SUPERBLOCK_EXEC_PROJECT_CLASS_BUDGET=1` を opt-in で追加した。helper-free chain は chain length、store-mmu-only chain は 1 actual TB と見積もり、build/probe と cached dispatch の両方で class limit outcome へ落とす。未指定時は従来通りである。artifact は JS 564,141 bytes / Wasm 44,054,134 bytes。

- `system-prep-ok-stable3-redesign-fork-r1213-after-projectbudget-code-current-control-max512-postwait20s.json`: projected budget code 追加後の default-off max512。safe、transition 15785 ms。superblock は 512 calls / 816 actual TB、helper-free 505、store-mmu-only 311。default-off max512 は維持。
- `system-prep-ok-stable3-redesign-fork-r1216-after-projectbudget-code-featureoff-max1024-postwait20s.json`: default-off max1024。safe、transition 14721 ms。superblock は 1024 calls / 1645 actual TB、helper-free 1079、store-mmu-only 566。default-off max1024 も維持。
- `system-prep-ok-stable3-redesign-fork-r1214-projectclassbudget-hf1400-store800-max1536-postwait20s.json`: r1209 条件に projected budget を追加。`windows-device-problem-restart`、transition 10123 ms。superblock の最終 mix は 2200 actual TB、helper-free 1400、store-mmu-only 800 で cap には収まったが、guest timer progress は 17、hard IRQ は 41 まで落ち、guardSkips は 73728 へ増えた。
- `system-prep-ok-stable3-redesign-fork-r1215-projectclassbudget-repeat-hf1400-store800-max1536-postwait20s.json`: r1214 repeat。`windows-blank-blue`、transition 14651 ms。superblock は 2199 actual TB、helper-free 1399、store-mmu-only 800。device-problem ではないが desktop-visible へ戻らず、candidates 28542、skippedTooShort 27835、guardSkips 24576 と churn が増えた。

追加結論更新: projected class budget は採用しない。actual TB overshoot をさらに厳密に抑えても、safe 判定は改善せず、むしろ fallback/probe shape を変えて Windows 側の timer/IRQ 進行を悪化させた。重要なのは最終的な helper-free/store-mmu-only 合計だけではなく、どのタイミングで superblock を止め、通常 TCG fallback と background probe がどの順序で走るかである。したがって「budget をより賢く切る」方向はここで打ち切り、次は admission 後の fallback shape を減らす planner/cache policy、または post-store-helper C dispatch contract を明示した larger-unit execution に進む。

## 2026-05-23 追加実験メモ r1217-r1221

r1214/r1215 の悪化が、class budget 周辺で background probe が続くことにあるかを確認するため、`QEMU_WASM64_SUPERBLOCK_STOP_BACKGROUND_AFTER_CLASS_BUDGET=1` を opt-in で追加した。class budget block を一度観測した後は、background build/probe だけを止める。dispatch 側の on-demand build と通常 TCG fallback は維持する。未指定時は従来通りである。artifact は JS 564,141 bytes / Wasm 44,054,904 bytes。

- `system-prep-ok-stable3-redesign-fork-r1217-after-stopbg-code-featureoff-max1024-postwait20s.json`: stop-background code 追加後の default-off max1024。`windows-device-problem-restart`、transition 10162 ms。build candidates 171017、cacheHits 18240、skippedTooShort 151407 へ跳ねた。max1024 は既に repeat-required な envelope なので単発 outlier として扱う。
- `system-prep-ok-stable3-redesign-fork-r1220-after-stopbg-code-featureoff-max1024-repeat-postwait20s.json`: r1217 repeat。safe、transition 14684 ms。superblock は 1024 calls / 1657 actual TB、helper-free 1102、store-mmu-only 555。build candidates 38669、cacheHits 1268、skippedTooShort 36677。default-off max1024 は再び safe 側へ戻った。
- `system-prep-ok-stable3-redesign-fork-r1218-stopbg-after-classbudget-hf1400-store800-max1536-postwait20s.json`: r1209 条件に stop-background を追加し、projected budget は無効。safe、transition 15771 ms。superblock は 1395 calls / 2201 actual TB、helper-free 1401、store-mmu-only 800。build candidates 7930、cacheHits 495、skippedTooShort 7225。r1209 と同程度の churn で、安全性は維持したが速度改善はない。
- `system-prep-ok-stable3-redesign-fork-r1219-projectclassbudget-stopbg-hf1400-store800-max1536-postwait20s.json`: r1214 の projected budget に stop-background を追加。safe、transition 14665 ms。superblock は 1395 calls / 2200 actual TB、helper-free 1400、store-mmu-only 800。build candidates は r1214 の 10161 / r1215 の 28542 から 7776 へ戻り、skippedTooShort も 7067 まで下がった。
- `system-prep-ok-stable3-redesign-fork-r1221-projectclassbudget-stopbg-repeat-hf1400-store800-max1536-postwait20s.json`: r1219 repeat。safe、transition 14651 ms。superblock は 1402 calls / 2200 actual TB、helper-free 1400、store-mmu-only 800。build candidates 7736、cacheHits 500、skippedTooShort 7041。r1219 の safe/churn 低減を再現した。

追加結論更新: stop-background-after-class-budget は、projected budget の negative を打ち消し、r1209 と同じ 14.65 秒帯の safe/churn 水準へ戻せた。これは「class admission は background build/probe policy と一体で設計する必要がある」という強い証拠である。ただし、r1218/r1219/r1221 はいずれも wall time を改善しないため、これ自体は G2 短縮策ではない。採用候補は「budget 精度」ではなく「budget が発火した後に不要な background probe を止める安全柵」として扱う。次の性能 redesign は、fallback/probe を止めるだけではなく、通常 TCG fallback に戻った後の timer/IRQ/exit 進行をより効率よく進める larger-unit/C-dispatch 契約、または safe mix を事前に作る planner/cache 方針に進む必要がある。

## 2026-05-23 追加実験メモ r1222-r1224

background probe 停止の次に、configured class budgets が全て尽きた後の superblock dispatch 自体を止める `QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_CLASS_BUDGETS=1` を opt-in で追加した。helper-free budget と store-mmu budget の両方が設定されている場合は両方の累積 actual TB が上限に到達した後だけ early disable する。片方だけ設定されている場合は、その budget 到達後に disable する。未指定時は従来通りである。artifact は JS 564,141 bytes / Wasm 44,056,436 bytes。

- `system-prep-ok-stable3-redesign-fork-r1222-after-disableclassbudgets-code-featureoff-max1024-postwait20s.json`: disable-after-budgets code 追加後の default-off max1024。`windows-device-problem-restart`、transition 10106 ms。build candidates 166407、cacheHits 17739、skippedTooShort 147623。r1217 と同種の max1024 単発 outlier。
- `system-prep-ok-stable3-redesign-fork-r1224-after-disableclassbudgets-code-featureoff-max1024-repeat-postwait20s.json`: r1222 repeat。safe、transition 15775 ms。superblock は 1024 calls / 1442 actual TB、helper-free 710、store-mmu-only 732。build candidates 40453、cacheHits 1236、skippedTooShort 38411。default-off max1024 は repeat で安全側へ戻ったが、artifact shape の敏感さは残る。
- `system-prep-ok-stable3-redesign-fork-r1223-project-stopbg-disableclassbudgets-hf1400-store800-max1536-postwait20s.json`: r1221 条件に disable-after-budgets を追加。safe、transition 14700 ms。superblock は 1391 calls / 2199 actual TB、helper-free 1399、store-mmu-only 800。TCG entries 2880、guestTimerProgress 88、hard IRQ 256 は r1221 と同程度。ただし build candidates は 8176、skippedTooShort 7470 で微増し、exec `too-short` outcome は 1486 へ増えた。

追加結論更新: disable-after-class-budgets は採用優先度が低い。安全性は保てるが、r1223 は r1221 より速くならず、むしろ too-short outcome が増えた。class budgets が尽きた後に dispatch を止めるだけでは、残り 14.6 秒帯の主因である Windows 側 timer/IRQ/CPU progress は改善しない。ここまでで、cap 精度、background probe 抑制、budget 後 dispatch 抑制はいずれも安全 envelope の整形には役立つが、性能改善の本線ではないことがはっきりした。次は、budget boundary を単純に間引かず、同等の timer/device 同期を持つ larger execution contract を作る設計へ進む。

## 2026-05-23 追加測定メモ r1225-r1226

r1221 の次段階として、superblock 側ではなく browser TCG scheduler 側の実行境界を動かした。現行 `win10-worker-runtime-stable3` profile は post-input boost 中に `QEMU_WASM64_TCG_POST_INPUT_SLICES_PER_BH=64`、`QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=32`、`QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=8192` を既に使っている。このため r1225 は larger execution ではなく同期境界を細かくする実験、r1226 は host yield 境界を 32 から 64 へ広げる実験として扱う。

- `system-prep-ok-stable3-redesign-fork-r1225-project-stopbg-postslices2-hf1400-store800-max1536-postwait20s.json`: r1221 条件に `QEMU_WASM64_TCG_POST_INPUT_SLICES_PER_BH=2` を追加。`windows-device-problem-restart`、transition 11243 ms。TCG entries/exits は 6912、schedules 3466、hostYields 216 まで増えた一方、guestTimerProgress は 21、hard IRQ は 45 まで落ちた。superblock の最終 mix は 1400/801 actual TB で cap 近傍だが、scheduler 境界を細かくしたことで Windows 側 timer/IRQ progress が崩れた。
- `system-prep-ok-stable3-redesign-fork-r1226-project-stopbg-posthostyield64-hf1400-store800-max1536-postwait20s.json`: r1221 条件に `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=64` を追加。最終 screenshot は Windows device-problem restart、transition 10470 ms。TCG entries 6720、schedules 114、hostYields 105、guestTimerProgress 20、hard IRQ 39。helper-free/store-mmu mix は 1400/800 actual TB で維持されたが、host yield 境界を広げても safe desktop-visible には戻らなかった。

追加結論更新: current stable3 の browser TCG 境界は既に「post-input 64 slices / host-yield 32 / runtime TB budget 8192」という実行契約で安全側に寄せられている。これを細かくしても、広げても、r1221 の safe envelope は壊れる。単純な scheduler knob で larger execution を作る方向は不採用。次に試すなら C dispatch/budget boundary を削るのではなく、timer run、main-loop poll、host-event wake、store-helper checkpoint 後の再入条件を明示した新しい contract を実装単位として設計する必要がある。

## 2026-05-23 追加測定メモ r1227

r1225-r1226 で browser scheduler knob が否定されたため、store-helper checkpoint 後の局所 C dispatch 契約を直接検証した。実装は default-off の `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB=1` で、store-mmu-only superblock が `WASM64_TB_RESUME_CURRENT` を返し、かつ通常 Wasm instance が既に存在する場合だけ、fused JS 内ではなく C 側から通常 TB を 1 回だけ再入する。checkpoint が同じ TB の `BLOCK_IDX` を進めるケースでは `ctx.do_init` をリセットせず、次 TB へ移っているケースだけ `ctx.do_init=1` に戻す。artifact は JS 564,196 bytes / Wasm 44,058,813 bytes。

- `system-prep-ok-stable3-redesign-fork-r1227-project-stopbg-resumetb1-hf1400-store800-max1536-postwait20s.json`: r1221 条件に `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB=1` を追加。最終 screenshot は Windows device-problem restart。transition は 13225 ms。TCG entries/exits は 6813、schedules 225、hostYields 213、guestTimerProgress 26。superblock は 1043 calls / 2200 actual TBs。helper-free は 617 calls / 1400 actual TBs、store-mmu-only は 426 calls / 800 actual TBs。`resume-run-tb` state は 148 件で、store-mmu-only の actual length 2 が 374 samples まで増えた。build candidates は 14737、cacheHits 841、skippedTooShort 7191。

追加結論更新: C 側で checkpoint 後に通常 Wasm TB を 1 回だけ再入すると、store-mmu call 境界は 788 calls から 426 calls へ減り、store actual TB は 800 まで進む。しかし r1221 の safe path に比べて guestTimerProgress は 87 から 26 へ落ち、device-problem restart になった。したがって必要な契約は `BLOCK_IDX`/`ctx.do_init` を保った通常 Wasm 再入だけでは足りない。`tcg_qemu_tb_exec` loop top の `trysleep`、runtime budget check、dispatch/probe/fallback の順序、host-event gate を含む外側境界までが安全性に寄与している可能性が高い。この flag は性能 path として不採用で、default-off 診断としてのみ扱う。次は「checkpoint 後に 1 TB だけ隠す」方向ではなく、outer loop の同期点を明示的に持つ larger execution contract、または translator-level unit に同期点を埋め込む設計へ進む。

## 2026-05-23 追加測定メモ r1228

r1227 が `trysleep` / runtime budget / host-event gate を通さずに失敗したため、同じ C-side resume-current TB 再入に `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB_OUTER_SYNC=1` を追加した。再入前に `trysleep()`、`tcg_runtime_tb_budget_reached()`、`tcg_host_event_pending()` を通し、outer loop top の同期点を局所的に再現する実験である。artifact は JS 564,321 bytes / Wasm 44,060,347 bytes。

- `system-prep-ok-stable3-redesign-fork-r1228-project-stopbg-resumetb1-outersync-hf1400-store800-max1536-postwait20s.json`: r1221 条件に `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB=1` と `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB_OUTER_SYNC=1` を追加。最終 screenshot は taskbar が見える一方で画面上部が青く破損した `windows-corrupt-blue-desktop` で、safe desktop-visible ではない。transition は 10616 ms。TCG entries/exits は 493、schedules 33、hostYields 16、guestTimerProgress 113。superblock は 819 calls / 1695 actual TBs。helper-free は 582 calls / 1400 actual TBs で cap 到達、store-mmu-only は 237 calls / 295 actual TBs に留まった。`resume-outer-sync` state は 61 件、`resume-run-tb+resume-outer-sync` は 30 件。build candidates は 10165、cacheHits 554、skippedTooShort 4102。

追加結論更新: outer-loop top の `trysleep` / runtime budget / host-event gate を checkpoint 後再入の前に足しても安全にはならなかった。r1227 で落ちた guestTimerProgress は 26 から 113 へ回復したが、store-mmu progress が 800 actual TB まで届かず、画面は破損した blue/desktop mix になった。したがって単純な「再入前に同期点を呼ぶ」だけでは outer loop の契約を再現できない。必要なのは、outer loop へ戻ること自体を保ちながら、その後の dispatch/probe/fallback を軽くする方向、または generated/translator-level unit の内部に安全な checkpoint/sync point を持つ方向である。

## 2026-05-23 追加測定メモ r1229

r1228 の結論を受け、checkpoint 後の outer loop return 自体は保ち、次の superblock dispatch/probe だけを 1 回スキップする `QEMU_WASM64_SUPERBLOCK_SKIP_ONCE_AFTER_RESUME_CURRENT=1` を default-off で追加した。store-mmu-only superblock が `WASM64_TB_RESUME_CURRENT` で返った場合に、その resume TB を thread-local に記録し、次の `wasm64_superblock_dispatch()` entry が同じ TB なら superblock dispatch を 1 回だけ `disabled` として通常 TB path に譲る。artifact は JS 564,450 bytes / Wasm 44,062,032 bytes。

- `system-prep-ok-stable3-redesign-fork-r1229-project-stopbg-skiponceafterresume-hf1400-store800-max1536-postwait20s.json`: r1221 条件に `QEMU_WASM64_SUPERBLOCK_SKIP_ONCE_AFTER_RESUME_CURRENT=1` を追加。最終 screenshot は `desktop-visible`。transition は 15877 ms。TCG entries/exits は 3261、schedules 114、hostYields 102、guestTimerProgress 90。superblock は 1386 calls / 2199 actual TBs。helper-free は 614 calls / 1399 actual TBs、store-mmu-only は 772 calls / 800 actual TBs。`resume-skip-next-dispatch` は 744 件、対応する `skip-once-dispatch` も 744 件。build candidates は 7920、cacheHits 500、skippedTooShort 7218。`disabled` outcome は 756 に増えた。

追加結論更新: outer loop boundary を実際に保ったまま checkpoint 後の次 superblock dispatch/probe を 1 回スキップする形は、少なくとも単発では安全だった。しかし transition は r1221 の 14651 ms から 15877 ms へ悪化し、candidates/tooShort も微増した。これは r1227/r1228 の否定と整合しており、安全性には outer loop return が必要だが、次 dispatch/probe 1 回を削っても G2 の主因は解けない。したがってこの flag は「outer loop を保つ redesign の安全な診断」として残せるが、性能 path としては優先しない。次の主対象は checkpoint 後の通常 TB path そのものを軽くするより、safe mix を壊さずにより大きい translator-level unit に checkpoint/sync point を埋め込む方向である。

## 2026-05-23 追加測定メモ r1230-r1233

r1229 は単発 safe だったが、artifact 形状の揺れが大きいため最新 artifact で control と repeat を確認した。まず r1227-r1229 の rejected flags を含む artifact で feature-off control を測り、その後 `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB` / `QEMU_WASM64_SUPERBLOCK_RESUME_CURRENT_RUN_TB_OUTER_SYNC` / `QEMU_WASM64_SUPERBLOCK_SKIP_ONCE_AFTER_RESUME_CURRENT` の実装を source から削除して artifact を元の JS 564,141 bytes / Wasm 44,056,436 bytes に戻した。

- `system-prep-ok-stable3-redesign-fork-r1230-after-skiponce-code-current-control-hf1400-store800-max1536-postwait20s.json`: rejected flags 実装入り artifact の feature-off control。最終 screenshot は `desktop-visible`。transition は 18585 ms。superblock は 1402 calls / 2200 actual TBs、helper-free 1400、store-mmu-only 800。safe だが r1221 より大きく遅い。
- `system-prep-ok-stable3-redesign-fork-r1231-skiponceafterresume-repeat-hf1400-store800-max1536-postwait20s.json`: r1229 repeat。最終 screenshot は Windows device-problem restart。transition は 13203 ms。superblock は 1267 calls / 2200 actual TBs、`resume-skip-next-dispatch` は 537 件、guestTimerProgress は 22。r1229 の safety は再現しなかった。
- `system-prep-ok-stable3-redesign-fork-r1232-after-remove-rejected-resume-code-control-hf1400-store800-max1536-postwait20s.json`: rejected flags 削除後の control 1 回目。最終 screenshot は Windows device-problem restart。transition は 13242 ms。superblock は 1273 calls / 2200 actual TBs、guestTimerProgress 22。
- `system-prep-ok-stable3-redesign-fork-r1233-after-remove-rejected-resume-code-control-repeat-hf1400-store800-max1536-postwait20s.json`: cleanup control repeat。最終 screenshot は `desktop-visible`。transition は 18450 ms。superblock は 1398 calls / 2199 actual TBs、helper-free 1399、store-mmu-only 800、guestTimerProgress 98。

追加結論更新: r1227-r1229 の checkpoint 後 C-side resume / outer-sync / skip-once-dispatch 実験はすべて性能 path として不採用であり、default-off 診断コードも artifact 形状を増やすだけなので source から削除した。cleanup 後も max1536 の projected-budget + stop-background 条件は r1232/r1233 のように unsafe/safe が揺れるため、これを最終安全設定とは扱わない。現時点で残すべき安定知見は、(1) checkpoint を fused/C 側で隠すと unsafe、(2) outer loop return は safety に必要、(3) その直後の dispatch/probe 削減は G2 短縮に効かない、である。次は r1221 系の cap tuning ではなく、より保守的な safe baseline から translator-level checkpoint/sync point の設計へ進む。

## 2026-05-23 追加測定メモ r1234-r1236

r1227-r1229 の rejected diagnostics を削除した cleanup artifact で、次の translator-level 実験に使う保守的 baseline を再選定した。比較対象は、class budget / projected budget / stop-background / disable-after-budgets / background probe guard を外した max512 current-control と、過去に safe 側へ戻ったことがある max1024 + store helper chainmax2 である。

- `system-prep-ok-stable3-redesign-fork-r1234-clean-current-control-max512-postwait20s.json`: cleanup artifact の max512 current-control。最終 screenshot は `desktop-visible` に目視補正。transition は 17249 ms。TCG entries/exits は 3933、schedules 135、hostYields 123、guestTimerProgress 93。superblock は 512 calls / 808 actual TBs。helper-free は 207 calls / 500 actual TBs、store-mmu-only は 305 calls / 308 actual TBs。
- `system-prep-ok-stable3-redesign-fork-r1235-clean-chainmax2-max1024-postwait20s.json`: 同じ cleanup artifact で max1024 + `QEMU_WASM64_SUPERBLOCK_STORE_HELPER_MAX_CHAIN_TBS=2`。最終 screenshot は Windows device-problem restart。transition は 10586 ms。TCG entries/exits は 11389、schedules 368、hostYields 356、guestTimerProgress 15。superblock は 1024 calls / 2190 actual TBs。helper-free は 752 calls / 1812 actual TBs、store-mmu-only は 272 calls / 378 actual TBs。最新 artifact では baseline として採用しない。
- `system-prep-ok-stable3-redesign-fork-r1236-clean-current-control-max512-repeat-postwait20s.json`: r1234 の max512 repeat。最終 screenshot は `desktop-visible` に目視補正。transition は 13144 ms。TCG entries/exits は 3389、schedules 118、hostYields 106、guestTimerProgress 84。superblock は 512 calls / 821 actual TBs。helper-free は 205 calls / 511 actual TBs、store-mmu-only は 307 calls / 310 actual TBs。

追加結論更新: cleanup 後 artifact では max512 current-control が r1234/r1236 の 2 回で desktop-visible を再現した一方、max1024 + chainmax2 は r1235 で device-problem restart に落ちた。したがって次の作業 baseline は max512 とし、max1024/max1536 の cap tuning は「性能改善候補」ではなく unsafe/safe 境界を揺らす stress 条件としてだけ扱う。次の実装は、runtime cap をさらに動かすのではなく、max512 safe mix を基準に、translator-level unit 内へ明示的な checkpoint/sync point を置けるかを default-off で検証する。

## 2026-05-23 追加測定メモ r1237-r1238

max512 current-control baseline 上で、inline fused dispatcher が `WASM64_TB_RESUME_CURRENT` を返す直前の translator-level checkpoint 状態を取る default-off 診断 `QEMU_WASM64_SUPERBLOCK_INLINE_CHECKPOINT_STATS=1` を追加した。off 時は helper import/call を生成しない。rebuild 後 artifact は JS 568135 bytes / Wasm 44060430 bytes。

- `system-prep-ok-stable3-redesign-fork-r1237-inlinecheckpoint-code-control-max512-postwait20s.json`: 初回 build は生成 JS 内で `inlineCheckpointStats` を同一スコープに二重宣言しており、worker は `qemu-system-x86_64.js` import 直後に `[worker-error] undefined` で停止した。Wasm request まで進んでいないため測定として無効。JSON は `worker-error` / `okSignal=false` へ補正した。
- `system-prep-ok-stable3-redesign-fork-r1237b-inlinecheckpoint-code-control-max512-postwait20s.json`: 変数衝突修正後の default-off control。最終 screenshot は `desktop-visible`、transition は 14269 ms。TCG entries/exits は 3040、schedules 105、hostYields 95、guestTimerProgress 84。superblock は 512 calls / 813 actual TBs。checkpoint stats は off なので出ない。
- `system-prep-ok-stable3-redesign-fork-r1238-inlinecheckpoint-stats-max512-postwait20s.json`: opt-in stats。最終 screenshot は `desktop-visible`、transition は 14266 ms。TCG entries/exits は 3232、schedules 111、hostYields 101、guestTimerProgress 86。superblock は 512 calls / 815 actual TBs。`superblockInlineCheckpoints` は 305 samples で、すべて `relation=current`、`moduleIndex=1`、`blockIndex=2`、`moduleHelperAccessClass=store-mmu-only`。最後の sample では `ctxTbPtrLow == currentTbPtrLow`、`expectedNextTbPtrLow=0`、`resultLow=0xffffffff`、`doInit=0`、`runTbs=1`。

追加結論更新: store-mmu-only inline fused path の checkpoint resume は、helper 後に next TB へ自然に進むのではなく、`ctx.tb_ptr` を current TB に戻した状態で `WASM64_TB_RESUME_CURRENT` を返している。従って r1227/r1228 のように checkpoint return を隠す方向は、単に sync 関数を追加しても contract を再現できない。次の translator-level redesign は「helper 後に同一 TB checkpoint continuation をどう明示的 boundary として扱うか」を表現する必要がある。具体的には、current TB resume point を fused body 内で実行継続するのではなく、`BLOCK_IDX`/`ctx.do_init`/outer-loop budget/host-event gate を含む explicit sync record として扱える unit から検討する。

## 2026-05-23 追加測定メモ r1239-r1243

r1238 の次段として、superblock が `WASM64_TB_RESUME_CURRENT` で外側へ出た直後の outer-loop follow-up route を記録する default-off 診断 `QEMU_WASM64_SUPERBLOCK_RESUME_FOLLOWUP_STATS=1` を追加した。記録対象は、前回 superblock の from/resume TB、次 iteration の entry/final TB、route、前回 chain length/actual TBs、前回 state、次 route の state、helper access class である。実行経路は変えない。final artifact は JS 572740 bytes / Wasm 44067651 bytes。

- `system-prep-ok-stable3-redesign-fork-r1239-resume-followup-code-control-max512-postwait20s.json`: 初回 default-off code control。worker は正常だが最終 screenshot は `windows-blank-blue`、transition 17160 ms、superblock 512 calls / 833 actual TBs。followup stats は off。max512 境界の揺れとして扱い、単独安全証跡には使わない。
- `system-prep-ok-stable3-redesign-fork-r1240-resume-followup-code-control-repeat-max512-postwait20s.json`: 同条件 repeat。最終 screenshot は `desktop-visible`、transition 14315 ms、superblock 512 calls / 818 actual TBs。followup stats は off。
- `system-prep-ok-stable3-redesign-fork-r1242-resume-followup-stats-fixed-max512-postwait20s.json`: opt-in followup stats。最終 screenshot は `desktop-visible`、transition 15683 ms、superblock 512 calls / 827 actual TBs。followup samples は 299。すべて `entryRelation=resume-entry`、前回 state は 299/299 `changed-tb+resume-current+resume-next-match`、前回/entry helper access は 299/299 `store-mmu-only`。次 route は `normal-wasm-instance` 267、`normal-tci-counter` 32。最終 relation は 299/299 `changed`。state は `changed-tb+called-wasm` 267、`changed-tb+do-init` 32。
- `system-prep-ok-stable3-redesign-fork-r1243-resume-followup-final-code-control-max512-postwait20s.json`: helper access 記録修正後の final default-off control。最終 screenshot は `desktop-visible`、transition 15714 ms、superblock 512 calls / 835 actual TBs。followup stats は off。

追加結論更新: inline fused superblock の store-mmu checkpoint は、外側へ戻った次 iteration で同じ resume TB を entry として処理されている。処理 route の大半は既存 Wasm instance の通常実行で、残りは TCI counter fallback である。従って explicit sync record に最低限必要なのは「resume TB を通常 TB continuation として outer-loop contract 下で再実行する」情報であり、次 TB へ進める shortcut ではない。性能 redesign は、current fused body 内の継続ではなく、resume-entry の通常 Wasm/TCI continuation を一つの計画単位として扱い、outer-loop の budget/host-event/fallback ordering を明示したうえで dispatch/build overhead を減らす方向に絞る。

## 2026-05-23 追加測定メモ r1244-r1250

r1242 の follow-up 結果を受け、resume TB が次 iteration の entry と一致した場合だけ、`wasm64_superblock_dispatch` / `wasm64_trace_runtime_dispatch` を再度通らずに通常 TB 実行へ入る opt-in fastpath `QEMU_WASM64_SUPERBLOCK_RESUME_FASTPATH=1` を一時実装した。これは resume-entry contract を変更しない範囲で、post-resume の dispatch/probe だけを削る試験である。fastpath artifact は JS 572960 bytes / Wasm 44069263 bytes。結論後、この fastpath 実装と `byFastpath` stats は source から削除し、cleanup artifact は JS 572740 bytes / Wasm 44068208 bytes。

- `system-prep-ok-stable3-redesign-fork-r1244-resume-fastpath-code-control-max512-postwait20s.json`: feature-off code control。最終 screenshot は Windows device-problem restart。transition は 15705 ms。superblock は 512 calls / 811 actual TBs、resume-current state は 305、TCG entries 10976、schedules 353、guestTimerProgress 36。
- `system-prep-ok-stable3-redesign-fork-r1245-resume-fastpath-code-control-repeat-max512-postwait20s.json`: feature-off repeat。最終 screenshot は `desktop-visible`、transition 15700 ms。superblock は 512 calls / 814 actual TBs、resume-current state は 306、TCG entries 3488、schedules 118、guestTimerProgress 89。
- `system-prep-ok-stable3-redesign-fork-r1246-resume-fastpath-max512-postwait20s.json`: fastpath opt-in。最終 screenshot は `desktop-visible`、transition 15695 ms。superblock は 512 calls / 814 actual TBs、resume-current state は 300、TCG entries 3616、schedules 123、guestTimerProgress 91。followup stats は off。
- `system-prep-ok-stable3-redesign-fork-r1247-resume-fastpath-followupstats-max512-postwait20s.json`: fastpath + followup stats。最終 screenshot は `desktop-visible`、transition 15700 ms。superblock は 512 calls / 804 actual TBs。followup samples は 309、`byFastpath={"fastpath":309}`。route は `normal-wasm-instance` 277、`normal-tci-counter` 32。すべて `entryRelation=resume-entry` かつ final relation は `changed`。
- `system-prep-ok-stable3-redesign-fork-r1248-resume-fastpath-repeat-max512-postwait20s.json`: fastpath repeat。最終 screenshot は Windows device-problem restart。transition は 14241 ms。superblock は 512 calls / 816 actual TBs、resume-current state は 307、TCG entries 5280、schedules 175、guestTimerProgress 72。
- `system-prep-ok-stable3-redesign-fork-r1249-after-remove-fastpath-code-control-max512-postwait20s.json`: fastpath 削除後の cleanup code control。最終 screenshot は `windows-blank-blue`、transition 17181 ms。superblock は 512 calls / 810 actual TBs、resume-current state は 305、TCG entries 4192、schedules 141、guestTimerProgress 90。単独安全証跡には使わない。
- `system-prep-ok-stable3-redesign-fork-r1250-cleanup-no-fastpath-code-control-repeat-max512-postwait20s.json`: cleanup repeat。最終 screenshot は `desktop-visible`、transition 15712 ms。superblock は 512 calls / 828 actual TBs、resume-current state は 296、TCG entries 4096、schedules 138、guestTimerProgress 90。followup stats は off。

追加結論更新: fastpath は r1247 で 309/309 follow-up に発火したが、transition は 15.7s 級のままで、r1248 repeat では device-problem restart に落ちた。post-resume の dispatch/probe を局所的に削っても G2/G5 は閉じず、r1229 の「outer-loop return 直後の小さな shortcut は性能 path にならない」という結論を強めた。fastpath は source から削除済みで、現在 source に残るのは default-off の `QEMU_WASM64_SUPERBLOCK_RESUME_FOLLOWUP_STATS` 診断だけである。r1249 の blank-blue は r1250 repeat で desktop-visible に戻ったため max512 artifact 境界の揺れとして扱う。次の実装候補は fastpath ではなく、resume-entry handoff を outer-loop contract ごと一つの explicit sync/continuation unit として扱い、その内部で build/dispatch コストを下げられるかに限定する。

## 2026-05-23 追加測定メモ r1251-r1256

resume-entry が通常 Wasm instance route に落ちる理由を切るため、既存 `QEMU_WASM64_SUPERBLOCK_RESUME_FOLLOWUP_STATS=1` に entry/next TB の詳細を追加した。記録項目は entry の `trace_hot_count`、counter、instance 有無、superblock cache 有無、negative-cache 状態、next TB 有無、next TB の hot/instance/helper access class である。実行経路は変えない。entry-next 集計追加後の artifact は JS 575924 bytes / Wasm 44074391 bytes。

- `system-prep-ok-stable3-redesign-fork-r1251-followup-entrydetail-code-control-max512-postwait20s.json`: entry detail 追加後の default-off control。最終 screenshot は `desktop-visible`、transition 17127 ms。superblock は 512 calls / 819 actual TBs、resume-current state は 302、TCG entries 3648、schedules 124、guestTimerProgress 93。
- `system-prep-ok-stable3-redesign-fork-r1252-followup-entrydetail-stats-max512-postwait20s.json`: entry detail opt-in。最終 screenshot は `desktop-visible`、transition 15746 ms。followup samples は 306。route は `normal-wasm-instance` 276、`normal-tci-counter` 30。すべて `resume-entry`、前回/entry helper access は `store-mmu-only`。直近 128 sample はすべて entry hot/next/instance あり、`entryHasSuperblockFunc=false`、`entrySuperblockChainLen=0`、counter 1000、negative cache active だった。
- `system-prep-ok-stable3-redesign-fork-r1253-followup-entrydetail-negcache0-max512-postwait20s.json`: 既存 env だけで `QEMU_WASM64_SUPERBLOCK_NEGATIVE_CACHE_HOT_DELTA=0` にした opt-in。最終 screenshot は `desktop-visible`、transition 15683 ms。followup samples は 301。route は `normal-wasm-instance` 271、`normal-tci-counter` 30 で、superblock route にはならない。build candidates は 40544 から 69495、skipped-too-short は 38643 から 66370 へ増えたが、transition は改善しない。
- `system-prep-ok-stable3-redesign-fork-r1254-followup-entrynext-code-control-max512-postwait20s.json`: entry-next 集計追加後の初回 default-off control。最終 screenshot は Windows device-problem restart、transition 11428 ms。superblock は 512 calls / 810 actual TBs、guestTimerProgress 20。単独安全証跡には使わない。
- `system-prep-ok-stable3-redesign-fork-r1255-followup-entrynext-code-control-repeat-max512-postwait20s.json`: 同条件 repeat。最終 screenshot は `desktop-visible`、transition 15710 ms。superblock は 512 calls / 816 actual TBs、resume-current state は 302、TCG entries 3392、schedules 116、guestTimerProgress 89。
- `system-prep-ok-stable3-redesign-fork-r1256-followup-entrynext-stats-max512-postwait20s.json`: entry-next stats opt-in。最終 screenshot は `desktop-visible`、transition 15756 ms。followup samples は 303。すべて `resume-entry`、前回/entry helper access は `store-mmu-only`、route は `normal-wasm-instance` 273、`normal-tci-counter` 30。entry は 303/303 next あり、303/303 hot enough、273/303 instance あり、303/303 `entryHasSuperblockFunc=false`、303/303 `entrySuperblockChainLen=0`、303/303 `entryNegativeCacheActive=true`。一方 entry の next TB は 303/303 `load+store-mmu` で、hot enough は 25/303 のみ、278/303 は cold。build stats は skipped-too-short 38643、主 reason は `unknown-missing-helper-split` 18513、`non-store-helper-split` 11617、`cold-chain` 9594。

追加結論更新: resume-entry が通常 TB route に落ちる直接要因は、entry 自体の hot/instance 不足ではない。entry は hot で next も持つが、その next TB がほぼ cold な `load+store-mmu` continuation であり、store-safe-only superblock builder はここを安全に計画できず negative cache に入る。negative cache を 0 にしても superblock route は増えず、skipped-too-short/build attempt だけが増えた。したがって次の redesign は negative-cache tuning や post-resume shortcut ではなく、`store-mmu-only resume-entry -> load+store-mmu next TB` の境界をどう安全な continuation unit にするか、または load/store mixed TB を避ける別 boundary を translator 側で作れるかに絞る。

## 2026-05-23 追加測定メモ r1257-r1260

r1256 で `load+store-mmu` next TB が見えたため、followup stats に next TB の helper import 初出順と helper count を追加した。記録は first/last helper kind、load/store/other helper import count、helper shape である。実行経路は変えない。helper-order artifact は JS 577332 bytes / Wasm 44077354 bytes。

- `system-prep-ok-stable3-redesign-fork-r1257-followup-next-helperorder-code-control-max512-postwait20s.json`: helper-order 追加後の default-off control。最終 screenshot は `desktop-visible`、transition 15738 ms。superblock は 512 calls / 820 actual TBs、resume-current state は 299、TCG entries 3712、schedules 126、guestTimerProgress 93。
- `system-prep-ok-stable3-redesign-fork-r1258-followup-next-helperorder-stats-max512-postwait20s.json`: helper-order opt-in。最終 screenshot は `desktop-visible`、transition 15748 ms。followup samples は 310、route は `normal-wasm-instance` 280、`normal-tci-counter` 30。next TB は 310/310 `load+store-mmu`。helper shape は `load-mmu->store-mmu|ld1|st1|oth0` が 280、`store-mmu->store-mmu|ld3|st3|oth1` が 25、`store-mmu->load-mmu|ld2|st1|oth0` が 5。つまり通常 Wasm route の主流は load helper が store helper より先に現れる TB である。
- `system-prep-ok-stable3-redesign-fork-r1259-followup-helperstats-max512-postwait20s.json`: r1258 条件に `QEMU_WASM64_HELPER_STATS=1` を併用。最終 screenshot は `desktop-visible`、transition 17157 ms。followup samples は 306、helper shape は `load-mmu->store-mmu|ld1|st1|oth0` が 276。実 helper call は `helper_ldq_mmu` 120846、`helper_ldul_mmu` 59046、`helper_ldub_mmu` 29581、`helper_lduw_mmu` 10107、`helper_ldsl_mmu` 2903、`helper_ldsb_mmu` 35。store helper call は `helper_stq_mmu` 16098、`helper_stw_mmu` 5759、`helper_stb_mmu` 1743、`helper_stl_mmu` 1454。load helper は import だけではなく実際に多く呼ばれている。
- `system-prep-ok-stable3-redesign-fork-r1260-load-helper-global-in-miss-checkpoint-max512-postwait20s.json`: 既存の load miss 後 global checkpoint candidate `QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS=1` を現在 artifact で再測。最終 screenshot は Windows device-problem restart、transition 19969 ms。superblock は 512 calls / 833 actual TBs、resume-current state は 295、TCG entries 12096、schedules 388、guestTimerProgress 46。followup samples は 295、主 helper shape は `load-mmu->store-mmu|ld1|st1|oth0` 266。現在条件でも load-helper checkpoint は safety path にならない。

追加結論更新: next TB の主流は `load-mmu` が先、`store-mmu` が後の mixed helper TB であり、実 helper stats でも load helper が大量に呼ばれている。したがって store checkpoint だけではこの continuation を安全に覆えない。既存の load miss checkpoint を足すと r1260 で device-problem restart になったため、「load helper 後に current TB resume すればよい」という単純な sync record も不採用である。次の設計候補は、load helper の直後を checkpoint するのではなく、translator が `load-mmu -> store-mmu` mixed TB を別 TB/別 unit に分ける、または load result を outer-loop return をまたいで復元できる first-class continuation state を持つ、のどちらかに限られる。

## 2026-05-23 追加測定メモ r1261-r1265

r1260 の load-helper checkpoint 失敗を受け、より狭い translator 側 default-off 実験 `QEMU_WASM64_TCG_SPLIT_STORE_AFTER_LOAD_HELPER=1` を追加した。これは TB 内で qemu load helper import を見た後、後続 qemu store 生成の直前に `BLOCK_IDX=cur_block_idx+1` をセットして `WASM64_TB_RESUME_CURRENT` を返す。load helper 直後ではなく store 直前で分割するため、再開ブロックは store address/value を global TCG register から再計算し、Wasm local を outer-loop return 越しに保存しない。実験 artifact は JS 577332 bytes / Wasm 44078860 bytes。

- `system-prep-ok-stable3-redesign-fork-r1261-store-split-code-control.json`: default-off code control。最終 screenshot は `desktop-visible`、transition 15676 ms。superblock は 512 calls / 818 actual TBs、resume-current state は 308、TCG entries 3392、schedules 116、guestTimerProgress 90。default-off artifact は既存 max512 baseline と同等に safe。
- `system-prep-ok-stable3-redesign-fork-r1262-store-split-optin-followup.json`: pre-store split + followup stats。最終 screenshot は `sysprep-dialog-open`、transition は未検出。superblock は 512 calls / 801 actual TBs、resume-current state は 314、TCG entries 599、schedules 34、guestTimerProgress 114。followup samples は 314、route は `normal-wasm-instance` 284 / `normal-tci-counter` 30、entry-next helper shape は引き続き `load-mmu->store-mmu|ld1|st1|oth0` が主流 284。route 改善はない。
- `system-prep-ok-stable3-redesign-fork-r1263-store-split-optin-no-followup.json`: pre-store split のみ。最終 screenshot は `sysprep-dialog-open`、約 39.6 s timeout。superblock は 512 calls / 1202 actual TBs、resume-current state は 29、TCG entries 262、schedules 24、guestTimerProgress 99、x86 hardDelivered 9。followup stats は主因ではない。
- `system-prep-ok-stable3-redesign-fork-r1264-store-split-optin-no-followup-timeout80s.json`: 同 opt-in を timeout 80 s で再測。分類上は `desktop-visible`、transition 8519 ms。superblock は 512 calls / 1200 actual TBs、resume-current state は 30、TCG entries 584、schedules 34、guestTimerProgress 77、x86 hardDelivered 32。ただし目視では dialog は消えたが通常の desktop-visible より blank-blue に近く、強い安全証跡にはしない。
- `system-prep-ok-stable3-redesign-fork-r1265-store-split-optin-no-followup-repeat.json`: 通常 timeout の repeat。transition は 8507 ms と検出したが、postwait 後の最終 screenshot は再び `sysprep-dialog-open`。superblock は 512 calls / 1202 actual TBs、resume-current state は 30、TCG entries 402、schedules 28、x86 hardDelivered 32。pixel transition だけでは成功判定にならない。

追加結論更新: store 直前で current TB resume を挟むだけでは practical redesign にならない。入力イベントは browser/QEMU input/USB HID/xHCI DMA まで届いているが、opt-in では x86 interrupt delivery と TCG scheduling が大きく減り、final display が `sysprep-dialog-open` に戻る揺れが出る。また r1262 の followup route/helper shape は r1258 と同じで、`load-mmu -> store-mmu` mixed next TB を superblock route に変えられていない。したがって「load-first mixed helper TB を store 手前の Wasm block return で切る」案は不採用。次は Wasm block 内 return ではなく実際の TB/translation-unit 境界を作るか、load result/local state を first-class continuation state として保持する設計に進む必要がある。

## 2026-05-23 additional measurement memo r1266-r1282

After rejecting the pre-store Wasm-block split, the next experiments focused on
making the real TB boundary visible and then admitting only safe load-only helper
units.

- `r1266`: default-off control before the full PC follow-up fix. Safe:
  `desktop-visible`, transition 14252 ms, superblock 512 calls / 814 actual
  TBs, resume-current state 308.
- `r1267-r1269`: follow-up PC stats initially used a truncated 32-bit PC, so
  short-PC targeting `0x2e04daa4` did not hit. The observed dominant entry/final
  pair was still the resume-entry TB at `0x2e04da96` followed by
  `0x2e04daa4`, but the short-PC range did not match the full kernel address.
- `r1270-r1272`: added 64-bit i386 PC reporting. With
  `QEMU_WASM64_TCG_SHORT_PC_RANGES=0xfffff8002e04daa4-0xfffff8002e04daa4`,
  `SHORT_PC_MAX_INSNS=1`, and `SHORT_PC_NO_GOTO=1`, the short-PC split hit 3
  translations and changed the dominant follow-up next helper shape from
  `load-mmu->store-mmu|ld1|st1|oth0` to
  `load-mmu->load-mmu|ld1|st0|oth0`. r1272 was safe (`desktop-visible`,
  transition 15686 ms). This proves a real TB/translation-unit split can turn
  the problematic mixed continuation into a load-only helper TB.
- `r1273`: using only existing broad helper admission
  (`STORE_SAFE_ONLY=0`, `ALLOW_HELPERS=1`, no store helpers) admitted
  load-only chains but also admitted other helper classes. The run stopped at
  `sysprep-dialog-open`, with only 265 TCG entries and 19 schedules. Reject
  broad `ALLOW_HELPERS` as the practical path.
- `r1274b`: default-off control after adding the narrow C-side
  `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_LOAD_MMU_ONLY_HELPERS` gate was safe:
  `desktop-visible`, transition 14239 ms.
- `r1275-r1278`: narrow load-only admission without JS singleton support was
  safe but did not execute load-only helper superblocks. Follow-up stats showed
  the entry TB was hot, but the next TB had `trace_hot_count=0`; the cached
  chain length stayed 0. `EXEC_MIN_TBS=1` and negative-cache 0 were still
  insufficient because JS `wasm64_superblock_build_js()` separately rejected
  singleton builds unless `QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_SINGLETON=1`.
- `r1279`: enabling singleton exposed a second gate: JS admission still rejected
  load-only as `inline-helper-non-store-safe`, even though the C-side planner
  allowed it.
- `r1280-r1282`: added the same default-off load-only exception to JS
  admission. Default-off r1280 was safe (`desktop-visible`, transition
  17207 ms). Opt-in r1281/r1282 used short-PC split + load-only gate +
  singleton + negative-cache 0 and both were safe. They executed exactly 512
  singleton superblock calls, including 436 `load-mmu-only` calls and 76
  helper-free calls. r1281 transition was 15750 ms; r1282 was 15692 ms.

Decision update: the practical narrow redesign now has a working proof point:
a real TB split at `0xfffff8002e04daa4` plus narrow load-only singleton
admission can execute the formerly mixed resume-entry continuation safely in
two repeats. This does not yet prove a performance win; it mainly changes the
execution mix from store-helper resume-current chains to singleton
`changed-tb` load-only chains and stays in the same 15-17 s transition band.
The next step should avoid broad helper admission and avoid the rejected
pre-store block split. If this direction is continued, implement a principled
translator-side split rule for load-first mixed helper TBs and a narrower
singleton policy that targets only the post-resume load-only continuation, then
measure repeated desktop-visible stability before increasing call budgets.

## 2026-05-23 additional measurement memo r1283-r1285

Implemented the narrower singleton policy proposed by r1281/r1282:
`QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_LOAD_MMU_ONLY_SINGLETON=1`. This differs
from `QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_SINGLETON=1`: the normal `len < 2`
early reject remains unchanged unless the new opt-in is set; with the opt-in,
the JS builder reads the singleton module summary and only allows it when
`helperAccessClass === "load-mmu-only"`. Helper-free singleton candidates are
still recorded as `skipped-too-short`. Artifact after this change: JS
578363 bytes / Wasm 44080572 bytes.

Measurements:

- `r1283`: default-off control after adding the targeted singleton gate. Safe:
  `desktop-visible`, transition 17164 ms, superblock 512 calls / 816 actual
  TBs, resume-current state 299, entries 3616, schedules 123,
  guestTimerProgress 94.
- `r1284`: short-PC split + narrow load-only helper gate +
  `BUILD_ALLOW_LOAD_MMU_ONLY_SINGLETON=1` + `EXEC_MIN_TBS=1` +
  negative-cache 0. Safe: `desktop-visible`, transition 15690 ms. Superblock
  executed 512 calls, all `load-mmu-only`; actual TBs were 514 because two
  calls ran length 2 and the rest length 1. TCG entries 3104, schedules 107,
  guestTimerProgress 88. Build stats: skipped-too-short 33983, compile-ok 512,
  cache-hit 756, skipped-attempt-limit 28758.
- `r1285`: same as r1284 repeat. Safe: `desktop-visible`, transition 15741 ms.
  The execution mix repeated: 512 calls, all `load-mmu-only`, 514 actual TBs.
  TCG entries 3392, schedules 116, guestTimerProgress 87.

Decision update: the targeted singleton policy is strictly cleaner than the
global singleton proof. It removes the helper-free singleton calls seen in
r1281/r1282 and makes the 512-call budget entirely load-only while preserving
the same desktop-visible safety in two repeats. It still does not create a
clear speed win; transition remains about 15.7 s. This makes the next practical
redesign step more concrete: generalize the short-PC split into a translator
rule for load-first mixed helper TBs, then keep the targeted singleton gate as
the admission policy for the resulting load-only units. Do not increase call
budgets until that split rule is no longer hard-coded to one PC and has
repeated safe desktop-visible measurements.

## 2026-05-23 additional measurement memo r1286-r1289

Follow-up checked whether r1284/r1285 depended on the hard-coded
`QEMU_WASM64_TCG_SHORT_PC_RANGES=0xfffff8002e04daa4-0xfffff8002e04daa4`.

Implemented a default-off auto-short prototype:

- `WasmTBHeader` now records `guest_pc`.
- `QEMU_WASM64_TCG_AUTO_SHORT_LOAD_FIRST_MIXED=1` can learn PCs of translated
  TBs whose helper imports are load-first mixed (`load-mmu` before `store-mmu`)
  and later apply `AUTO_SHORT_MAX_INSNS` / `AUTO_SHORT_NO_GOTO` before TB
  lookup.
- Build passed and the served artifact is JS 578363 bytes / Wasm 44084314
  bytes.

Measurements:

- `r1286`: default-off control after adding the auto-short code. Safe:
  `desktop-visible`, transition 15734 ms, superblock 512 calls / 796 actual
  TBs. Call mix stayed baseline-like: 194 helper-free calls and 318
  `store-mmu-only` calls. `shortPc` stats were null.
- `r1287`: auto-short opt-in, no `SHORT_PC_RANGES`, plus load-only exec gate,
  targeted load-only singleton gate, `EXEC_MIN_TBS=1`, and negative-cache 0.
  Safe: transition 17194 ms, 512 calls / 514 actual TBs, all 512 calls
  `load-mmu-only`. `shortPc` stats were null, so there was no observable
  auto-short hit.
- `r1288`: same as r1287 but auto-short disabled. Safe: transition 17205 ms,
  512 calls / 514 actual TBs, all 512 calls `load-mmu-only`, `shortPc=null`.
- `r1289`: r1288 repeat. Safe: transition 14324 ms, 512 calls / 514 actual
  TBs, all 512 calls `load-mmu-only`, entries 3104, schedules 107,
  guestTimerProgress 86, `shortPc=null`.

Decision update: r1287-r1289 revise the r1285 interpretation. The hard-coded
short-PC split is not required to spend the 512-call budget entirely on
load-only singleton units. The auto-short prototype also did not explain the
effect: r1288/r1289 removed auto-short and produced the same load-only call
mix. The simpler practical opt-in is therefore:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_LOAD_MMU_ONLY_HELPERS=1`
- `QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_LOAD_MMU_ONLY_SINGLETON=1`
- `QEMU_WASM64_SUPERBLOCK_EXEC_MIN_TBS=1`
- `QEMU_WASM64_SUPERBLOCK_NEGATIVE_CACHE_HOT_DELTA=0`

with no `QEMU_WASM64_TCG_SHORT_PC_RANGES` requirement.

This does not prove a performance win and it does not yet prove a generalized
translator split for the load-first mixed continuation. It proves a cleaner
safe admission rule: existing/naturally produced load-only singleton modules
can consume the budget without store-helper execution, and the result is stable
across repeated desktop-visible measurements. Next work should first identify
which PCs/modules are being selected by the no-short load-only singleton path
before increasing maxCalls or pursuing the unused auto-short path further.

## 2026-05-23 additional measurement memo r1290-r1293

Added superblock PC attribution for the no-short load-only singleton path.

Implementation details:

- `tcg_gen_code()` now stores the `pc_start` argument in `TCGContext` as
  `gen_pc_start`; the Wasm backend copies that into `WasmTBHeader.guest_pc`.
  This avoids relying on `TranslationBlock::pc`, which can be zero for
  `CF_PCREL` TBs.
- `wasm64_superblock_build_js()` now receives per-module guest PCs and records
  `moduleGuestPcs`, `finalTbModuleGuestPc`, and aggregate
  `superblockExec.byModuleGuestPc`.
- Build passed and the served artifact is JS 580470 bytes / Wasm 44086747
  bytes.

Measurements:

- `r1290`: first PC-stats attempt with `guest_pc = s->gen_tb->pc`. Safe and
  still all load-only (`desktop-visible`, 512 calls / 514 actual TBs), but all
  `moduleGuestPcs` were `0x0`, proving the PC source was wrong for this build.
- `r1291`: fixed PC source with the no-short load-only singleton opt-in. Safe:
  `desktop-visible`, transition 20144 ms, 512 calls / 514 actual TBs, all 512
  calls `load-mmu-only`. PC distribution:
  - `0x7ff88db7c8c0`: 318 calls, `helper_ldq_mmu`
  - `0xfffff8002e20db40`: 66 calls, `helper_ldq_mmu`
  - `0xfffff8002e048f7a`: 24 calls, `helper_ldul_mmu`
  - `0xfffff8002e048f88`: 24 calls, `helper_ldub_mmu`
  - `0xfffff80030dd9da1`: 23 calls, `helper_ldub_mmu`
  - `0xfffff736d8ecb130`: 18 calls, `helper_ldq_mmu`
  - `0xfffff8002e04b840`: 12 calls, `helper_ldq_mmu`
  - the remaining three PCs account for 9, 9, 7, 2, and 2 calls.
- `r1292`: default-off control after PC attribution. Ended as
  `windows-blank-blue`, so treat it as inconclusive, not a pass/fail proof.
  It had the normal baseline-like mix: 512 calls / 818 actual TBs, 210
  helper-free calls and 302 `store-mmu-only` calls.
- `r1293`: default-off control repeat. Safe: `desktop-visible`, transition
  17154 ms, 512 calls / 816 actual TBs, 212 helper-free calls and 300
  `store-mmu-only` calls, entries 3616, schedules 123, guestTimerProgress 93.

Decision update: the no-short targeted singleton path is mostly not exercising
the earlier resume-entry split PC `0xfffff8002e04daa4`. Its 512-call budget is
dominated by a user-mode load helper singleton at `0x7ff88db7c8c0`, with a
smaller set of kernel load helper PCs. Therefore the current opt-in is a safe
load-helper singleton admission experiment, not yet a principled split of the
specific load-first mixed resume continuation identified in r1258/r1272. Before
raising maxCalls, either cap/partition by PC class to avoid spending the whole
budget on the dominant user-mode PC, or add attribution for the candidate
source/entry chain so the resume-continuation case can be measured separately.

## 2026-05-23 additional measurement memo r1294-r1296

Tried the PC-class partition idea from r1291. Added a default-off
`QEMU_WASM64_SUPERBLOCK_EXEC_USER_LOAD_MMU_ONLY_CALL_LIMIT` gate. The first
attempt enforced it in JS build admission, but r1294 showed that was too late:
the C-side header `superblock_func` cache kept reusing the dominant user-mode
function. The gate was then moved to C-side superblock dispatch before
`call_wasm_tb()`. Served artifact after the C-side gate: JS 581408 bytes / Wasm
44088520 bytes.

Measurements:

- `r1294`: JS-build-side user PC limit 64. Safe (`desktop-visible`) but the
  limit did not take effect: `0x7ff88db7c8c0` still consumed 489 calls.
- `r1295`: C-dispatch-side user PC limit 64. The limit took effect, but the
  run failed safety: final classification `windows-device-problem-restart`,
  transition 15728 ms, 512 calls / 547 actual TBs, 457 `load-mmu-only` calls,
  30 `store-mmu-only` calls, entries 6624, schedules 217,
  guestTimerProgress 64. PC distribution shifted to kernel load helper PCs:
  `0xfffff736d8e71bc8` 112 calls, `0xfffff8002e20db40` 76 calls,
  `0x7ff88db7c8c0` capped at 64 calls, plus several smaller kernel PCs.
- `r1296`: default-off control after adding the C-side quota. Safe:
  `desktop-visible`, transition 17121 ms, 512 calls / 824 actual TBs, 213
  helper-free calls and 299 `store-mmu-only` calls, entries 3744, schedules
  127, guestTimerProgress 94.

Decision update: reject simple user-mode load-only call capping as the next
practical path. It does expose more kernel load-helper singleton execution, but
it also changes the surrounding execution mix enough that store-mmu-only calls
return and the run reaches the Windows device-problem restart state. The quota
code remains default-off and useful as a diagnostic, but the next redesign step
should be source/entry-chain attribution for the original resume-entry
continuation rather than trying to starve the dominant user-mode PC.

## 2026-05-23 additional measurement memo r1297-r1301

Used the existing resume follow-up stats plus new PC attribution to isolate the
original resume-entry chain.

Measurements:

- `r1297`: load-only singleton opt-in + follow-up stats. The run failed
  (`windows-device-problem-restart`) and produced no follow-up samples, because
  the load-only singleton path exits as `changed-tb` and does not create the
  `resume-current` follow-up being diagnosed. The superblock budget was again
  dominated by `0x7ff88db7c8c0`.
- `r1298`: default-off superblock mix + follow-up stats. The run failed
  (`windows-device-problem-restart`) but reproduced the original chain:
  294 follow-up samples, all `resume-entry`, all previous/entry helper access
  `store-mmu-only`. Of these, 262 samples were
  `entryPc=0xfffff8002e04da96`, `finalPc=0xfffff8002e04daa4`, next helper
  shape `load-mmu->store-mmu|ld1|st1|oth0`; the other 32 were the
  `0xfffff8002e04b38b -> 0xfffff8002e04b399` store-heavy shape. The actual
  superblock module chain for the main case was
  `0xfffff8002e04da8c -> 0xfffff8002e04da96`, a two-TB store-mmu-only chain
  that resumes into the mixed load/store next TB at `0xfffff8002e04daa4`.

Added a default-off C-side dispatch filter:

- `QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_ENTRY_PC_LOW/HIGH`
- `QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_NEXT_PC_LOW/HIGH`

This filters the dispatch entry TB and its current `trace_last_next_tb` before
using a cached or newly built superblock function.

Validated measurements:

- `r1299`: mistakenly filtered on the follow-up entry/next pair
  `0xfffff8002e04da96 -> 0xfffff8002e04daa4`. Safe (`desktop-visible`) but
  executed 0 superblock calls, proving the filter has to target the superblock
  module chain, not the post-resume follow-up pair.
- `r1300`: filtered on the actual store chain
  `0xfffff8002e04da8c -> 0xfffff8002e04da96`, with follow-up stats enabled.
  Safe: `desktop-visible`, transition 17152 ms, 512 calls / 512 actual TBs,
  all 512 calls `store-mmu-only`, entries 3712, schedules 126,
  guestTimerProgress 93. Follow-up samples were exactly 512, all
  `resume-entry`, all `entryPc=0xfffff8002e04da96`, and 511/512 final PCs were
  `0xfffff8002e04daa4`; every next helper shape was
  `load-mmu->store-mmu|ld1|st1|oth0`, and every next TB was cold
  (`entryNextTraceHotCount=0`).
- `r1301`: default-off control after adding the entry/next filter. Safe:
  `desktop-visible`, transition 17107 ms, 512 calls / 821 actual TBs, 215
  helper-free calls and 297 `store-mmu-only` calls.

Decision update: the original problematic continuation is now isolated. The
safe executable unit is not the post-resume mixed TB itself; it is the
pre-resume store chain `2e04da8c -> 2e04da96`, which always resumes into the
cold mixed TB `2e04daa4`. That explains why global load-only singleton work can
look safe while not addressing the original chain. The next redesign test
should target this isolated handoff: either make a principled split at the
post-resume `2e04daa4` continuation, or build a first-class continuation unit
that carries the outer-loop resume contract from the store chain into that
load-first mixed TB without broad helper admission.

## 2026-05-23 additional measurement memo r1302-r1310

Added PC-accurate load-first mixed auto-short support:

- `TCGContext` now records `gen_pc_start`, copied into `WasmTBHeader.guest_pc`
  during wasm64 TB start.
- wasm64 codegen detects load-first mixed helper TBs from helper import names
  and reports their guest PC to the TCG exec loop.
- `QEMU_WASM64_TCG_AUTO_SHORT_LOAD_FIRST_MIXED` remains default-off.
- Added default-off targeting controls:
  `QEMU_WASM64_TCG_AUTO_SHORT_LEARN_RANGES` and
  `QEMU_WASM64_TCG_AUTO_SHORT_RETRY_ON_LEARN`.

The final served artifact after the retry flag split was JS 581408 bytes /
Wasm 44092726 bytes, and `node --input-type=module --check` passed.

Measurements:

- `r1302`: broad auto-short + load-only singleton admission, without hard-coded
  `SHORT_PC_RANGES`. Safe (`desktop-visible`), 512 calls / 514 actual TBs, all
  `load-mmu-only`. Auto-short clearly fired (`shortPc.total=186681`) after the
  `guest_pc` fix, but `shortPc.byPage` had no `0xfffff8002e04d000` entry and
  the raw JSON had no `2e04daa4`/`2e04da96` matches in the short-PC stats.
  The budget was still dominated by the earlier user/kernel load-only PCs.
- `r1303`: broad auto-short on the isolated store chain
  `2e04da8c -> 2e04da96`, with follow-up stats. Safe, 512 calls / 512 actual
  TBs, all `store-mmu-only`, `shortPc.total=185636`, but still no
  `0xfffff8002e04d000` short page. Follow-up remained unchanged:
  512 `resume-entry` samples, all `entryPc=0xfffff8002e04da96`,
  all `finalPc=0xfffff8002e04daa4`, next shape
  `load-mmu->store-mmu|ld1|st1|oth0`.
- `r1304`: direct `QEMU_WASM64_TCG_SHORT_PC_RANGES` for
  `0xfffff8002e04daa4`, still on the isolated store chain. Safe, 512 calls /
  512 actual TBs, `shortPc.total=2` on page `0xfffff8002e04d000`. The
  follow-up next shape changed to `load-mmu->load-mmu|ld1|st0|oth0`, proving
  that a first-generation short split at `2e04daa4` turns the mixed
  continuation into a load-only first piece.
- `r1305`: auto-short with
  `QEMU_WASM64_TCG_AUTO_SHORT_LEARN_RANGES=0xfffff8002e04daa4..0xfffff8002e04daa4`,
  but without generation retry. Safe and learned the target (`source=102`,
  `shortPc.total=2`), but follow-up next shape stayed mixed. Post-hoc learning
  can affect later lookups, but it leaves the already generated long TB and
  existing next link visible to the store-chain handoff.
- `r1306`: same learn range plus immediate regeneration after learn. Safe,
  `shortPc.total=4`, and follow-up next shape changed to the same load-only
  first piece as r1304. This showed the needed mechanism: when codegen learns a
  target PC only after generating the long TB, the freshly generated TB must be
  invalidated and regenerated with short cflags.
- `r1307`/`r1308`: broad default-off controls after the first retry patch both
  reached `windows-device-problem-restart`. Since retry was not enabled, these
  are treated as stability warnings for the broad control path, not proof that
  the retry branch executed. The retry was then split behind the explicit
  `QEMU_WASM64_TCG_AUTO_SHORT_RETRY_ON_LEARN` opt-in.
- `r1309`: final opt-in test with learn range and retry flag. Safe:
  `desktop-visible`, 512 calls / 512 actual TBs, all `store-mmu-only`,
  `shortPc.total=3` on page `0xfffff8002e04d000`, and follow-up next shape
  `load-mmu->load-mmu|ld1|st0|oth0`.
- `r1310`: final default-off control after the retry flag split. Safe:
  `desktop-visible`, 512 calls / 810 actual TBs, 309 `store-mmu-only` calls,
  no short-PC activity.

Decision update: the isolated handoff now has a principled default-off split
mechanism. Broad auto-short is too noisy and can fill its learned-PC table
before reaching the original continuation. Narrow learn ranges plus
retry-on-learn reproduce the direct short split while keeping the behavior
explicitly opt-in. The next validation should not raise global budgets yet; it
should run an unfiltered or lightly filtered test with the same targeted
`2e04daa4` split, then decide whether to admit the resulting load-only first
piece as a continuation unit or keep it as a normal-TB boundary.

## 2026-05-23 additional measurement memo r1311-r1319

Validated the targeted `2e04daa4` split outside the strict store-chain filter,
then added a default-off continuation-admission path for the resulting cold
load-only first piece.

New default-off controls:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_COLD_ENTRY_PC`: bypasses the exec hotness
  gate only when `REQUIRE_ENTRY_PC` is set and matches the entry PC.
- `QEMU_WASM64_SUPERBLOCK_EXEC_COLD_ENTRY_PC_LOW/HIGH`: a 64-bit PC selector
  for cold-entry hotness bypass without globally filtering the superblock
  dispatch entry.
- `QEMU_WASM64_SUPERBLOCK_EXEC_LOAD_MMU_ONLY_ENTRY_PC_LOW/HIGH`: C-side
  execution gate for load-mmu-only superblocks, preventing broad load-only
  singleton admission from consuming the budget.

The final served artifact after these controls was JS 581408 bytes / Wasm
44094969 bytes, and `node --input-type=module --check` passed.

Measurements:

- `r1311`: targeted split with no store-chain filter and no load-only
  superblock admission. Safe: `desktop-visible`, 512 calls / 815 actual TBs,
  303 `store-mmu-only` calls. `shortPc.total=3` on page
  `0xfffff8002e04d000`. Follow-up stats showed 301 `resume-entry` samples; the
  main chain had `entryPc=0xfffff8002e04da96`, `finalPc=0xfffff8002e04daa4`,
  and 271 samples of next shape `load-mmu->load-mmu|ld1|st0|oth0`.
- `r1312`/`r1313`: attempted to admit `2e04daa4` as a load-only singleton with
  only existing entry filtering. Both were safe but produced 0 superblock
  calls for the target, even with `QEMU_WASM64_TRACE_MIN_HITS=1`. The short TB
  has no direct transition metadata, so the normal hotness gate cannot admit it.
- `r1314`: added cold-entry bypass under `REQUIRE_ENTRY_PC` and isolated the
  target. Safe: `desktop-visible`, 32 calls / 32 actual TBs, all
  `load-mmu-only` at `0xfffff8002e04daa4`.
- `r1315`: first default-off control after the cold-entry code reached
  `windows-device-problem-restart`, but the cold-entry path was disabled.
  `r1316` repeated the same final control and was safe:
  `desktop-visible`, 512 calls / 816 actual TBs, 302 `store-mmu-only` calls.
- `r1317`: integrated cold-entry admission without a load-only PC gate. Safe,
  but not useful: 512 calls / 514 actual TBs, all `load-mmu-only`, and the
  budget was again dominated by unrelated load-only PCs; the target
  `2e04daa4` received only 1 call.
- `r1318`: integrated cold-entry admission plus load-only entry PC gate. Safe:
  `desktop-visible`, 512 calls / 808 actual TBs, 309 `store-mmu-only` calls,
  1 `load-mmu-only` call at `0xfffff8002e04daa4`, and 307 follow-up samples.
  The main follow-up path stayed split as intended:
  `entryPc=0xfffff8002e04da96`, next shape
  `load-mmu->load-mmu|ld1|st0|oth0` for 278 samples.
- `r1319`: final default-off control after the load-only PC gate. Safe:
  `desktop-visible`, 512 calls / 814 actual TBs, 304 `store-mmu-only` calls,
  no short-PC activity.

Decision update: the target continuation can now be represented as a narrow
default-off continuation admission path: split the load-first mixed TB at
`2e04daa4`, cold-admit that entry despite missing hot transition metadata, and
gate load-mmu-only execution to that exact PC so unrelated load-only singletons
cannot consume the budget. This supports continuing toward a first-class
continuation unit, but should remain opt-in until repeated integrated runs and
higher-budget variants show it is stable.

## 2026-05-23 additional measurement memo r1320-r1330

Repeated the integrated gated continuation path and then increased
`QEMU_WASM64_SUPERBLOCK_EXEC_MAX_CALLS` while keeping the same targeted gates:

- target auto-short learn range/retry for `0xfffff8002e04daa4`
- cold-entry PC `0xfffff8002e04daa4`
- load-mmu-only entry PC gate `0xfffff8002e04daa4`
- load-only singleton admission enabled only under those gates

Measurements:

- `r1320`: max512 repeat of r1318. Safe: `desktop-visible`, 512 calls / 805
  actual TBs, 316 `store-mmu-only`, 217 `none`, 1 `load-mmu-only`. The main
  follow-up shape stayed `load-mmu->load-mmu|ld1|st0|oth0` for 285 samples.
- `r1321`: max1024 first run. Safe: `desktop-visible`, 1024 calls / 1417
  actual TBs, 754 `store-mmu-only`, 269 `none`, 1 `load-mmu-only`.
- `r1322`: max2048. Unsafe: `windows-device-problem-restart`, 2048 calls /
  3508 actual TBs, 1221 `store-mmu-only`, 826 `none`, 1 `load-mmu-only`.
  New dominant store/helper-free PCs appeared, including
  `0xfffff8002e2190*` and `0xfffff80030dd*`.
- `r1323`: max1536 first run. Safe: `desktop-visible`, 1536 calls / 2077
  actual TBs, 1152 `store-mmu-only`, 383 `none`, 1 `load-mmu-only`.
- `r1324`: max2048 with total actual-TB cap 2200. Unsafe:
  `windows-device-problem-restart`, stopped at 966 calls / 2200 actual TBs.
  This showed total actual-TB capping alone does not prevent the bad chain mix.
- `r1325`: max2048 with helper-free cap 400 and store-mmu cap 1200. Unsafe:
  `windows-device-problem-restart`, 1345 calls / 1601 actual TBs. Class caps
  did not prevent the `2e2190*` store path from entering.
- `r1326`: max2048 with helper-free cap 400 and store-mmu cap 800. Unsafe:
  `windows-device-problem-restart`, 951 calls / 1201 actual TBs. The bad
  `2e2190*` store path still appeared, even though the store count was below
  the previously safe max1024 first-run total.
- `r1327`: max1536 repeat. Unsafe:
  `windows-device-problem-restart`, 1536 calls / 2807 actual TBs, 818
  `store-mmu-only`, 717 `none`, 1 `load-mmu-only`.
- `r1328`: max1024 repeat. Unsafe:
  `windows-device-problem-restart`, 1024 calls / 1636 actual TBs, 640
  `store-mmu-only`, 383 `none`, 1 `load-mmu-only`.
- `r1329`: max768 first run. Safe: `desktop-visible`, 768 calls / 1092 actual
  TBs, 545 `store-mmu-only`, 222 `none`, 1 `load-mmu-only`.
- `r1330`: max768 repeat. Safe: `desktop-visible`, 768 calls / 1091 actual
  TBs, 550 `store-mmu-only`, 217 `none`, 1 `load-mmu-only`.

Decision update: the target continuation itself is not the source of the
restart at higher budgets; it stays at 1 `load-mmu-only` call in these runs.
The unsafe behavior appears when higher maxCalls admit additional store/helper-
free chains, especially `0xfffff8002e2190*` and `0xfffff80030dd*`. Simple
class caps and a total actual-TB cap are not precise enough. The repeat-safe
budget for the integrated gated continuation path is currently max768. Further
redesign should add PC/chain-sensitive admission or quarantine for the
non-target store/helper-free chains before raising the global budget again.

## 2026-05-23 additional measurement memo r1331-r1340

Added a default-off build-side module PC quarantine:

- `QEMU_WASM64_SUPERBLOCK_EXEC_DENY_MODULE_PC_RANGES`

The fused superblock builder now checks `moduleGuestPcs` before cache lookup or
compilation. If any module PC is inside one of the configured ranges, the build
is recorded as `denied-module-pc-range` and returns 0, leaving the path to
normal TB execution.

The served artifact after this change was JS 582726 bytes / Wasm 44096287
bytes, and `node --input-type=module --check` passed.

Measurements:

- `r1331`: max1024 with deny ranges for
  `0xfffff8002e219000..0xfffff8002e2190ff` and
  `0xfffff80030dd1800..0xfffff80030dd19ff`. Safe:
  `desktop-visible`, 1024 calls / 1417 actual TBs, 748 `store-mmu-only`,
  275 `none`, 1 `load-mmu-only`, and 2407 denied builds.
- `r1332`: same max1024 repeat. Unsafe:
  `windows-device-problem-restart`. The original denied ranges were blocked,
  but a new helper-free chain appeared around `0xfffff8002e1b3d*`.
- `r1333`: added `0xfffff8002e1b3d00..0xfffff8002e1b3eff` to the deny set.
  Safe: `desktop-visible`, 909 calls / 1313 actual TBs, 619
  `store-mmu-only`, 289 `none`, 1 `load-mmu-only`, and 285690 denied builds.
- `r1334`: expanded deny max1024 repeat. Safe: `desktop-visible`, 1024 calls /
  1512 actual TBs, 682 `store-mmu-only`, 341 `none`, 1 `load-mmu-only`, and
  2940 denied builds.
- `r1335`: expanded deny max1536. Unsafe:
  `windows-device-problem-restart`. A new dominant helper-free chain appeared
  at `0xfffff8002e1b41f0 -> 0xfffff8002e1b41fb`.
- `r1336`: added `0xfffff8002e1b4100..0xfffff8002e1b42ff`. Safe:
  `desktop-visible`, 1536 calls / 2090 actual TBs, 1138 `store-mmu-only`,
  397 `none`, 1 `load-mmu-only`, and 3169 denied builds.
- `r1337`: same max1536 repeat. Safe: `desktop-visible`, 1536 calls / 2100
  actual TBs, 1135 `store-mmu-only`, 400 `none`, 1 `load-mmu-only`, and 3169
  denied builds.
- `r1338`: max2048 with the expanded deny set. Safe: `desktop-visible`, 2048
  calls / 2562 actual TBs, 1675 `store-mmu-only`, 372 `none`, 1
  `load-mmu-only`, and 3157 denied builds.
- `r1339`: same max2048 repeat. Safe: `desktop-visible`, 2048 calls / 2607
  actual TBs, 1644 `store-mmu-only`, 403 `none`, 1 `load-mmu-only`, and 3105
  denied builds.
- `r1340`: final default-off control after adding deny ranges. Safe:
  `desktop-visible`, 512 calls / 826 actual TBs, 295 `store-mmu-only`, 217
  `none`, no denied builds and no short-PC activity.

Decision update: PC/chain-sensitive quarantine is the correct lever for higher
budgets. It recovered repeat safety at max1024, max1536, and max2048 while
preserving the targeted `2e04daa4` continuation split. The newly exposed bad
chains are not random helper classes; they are specific module-PC ranges.
However, the current deny list is still empirical and manual. The next
redesign step should turn this into a principled admission policy: learn or
classify chain signatures by observed safety, promote the stable target/store
chains, and quarantine newly unsafe helper-free/store chains without adding
hard-coded ranges one by one.

## 2026-05-23 additional measurement memo r1341-r1352

Added a default-off chain-signature admission probe:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_CHAIN_SIGNATURES`
- `superblockExec.byChainSignature`

The builder now forms a normalized `moduleGuestPcSignature` from
`moduleGuestPcs`. When the allowlist is non-empty, signatures not listed are
recorded as `chain-signature-not-allowed` and execution falls back to normal
TBs. The exec stats also aggregate called signatures in
`superblockExec.byChainSignature`.

Follow-up measurements:

- `r1341`/`r1343`: max2048 with the previous expanded deny ranges on the new
  chain-signature stats artifact ended `windows-blank-blue` twice, at 915-920
  calls / 1333-1341 actual TBs. The top called signature was still the target
  store chain `0xfffff8002e04da8c>0xfffff8002e04da96`, but this artifact did
  not reproduce the r1338/r1339 max2048 safe result.
- `r1342`: code-control after adding chain-signature stats was safe:
  `desktop-visible`, 512 calls / 843 actual TBs.
- `r1344`: allowlisting only observed store/target signatures rejected 303187
  non-allowlisted builds, but was unsafe: `windows-device-problem-restart`,
  2048 calls / 2048 actual TBs, with 2047 `store-mmu-only`. The dominant
  signature was `0xfffff8002e029a40>0xfffff8002e029a49` at 1334 calls.
- `r1345`/`r1346`: adding store-mmu actual caps at 1600/1800 prevented the
  restart but under-progressed: both ended `sysprep-dialog-open`.
- `r1347`: adding the observed safe-looking f736 helper-free signatures with
  store cap 1600 still ended `sysprep-dialog-open`: 1715 calls / 1889 actual
  TBs, 1600 `store-mmu-only`, 114 `none`.
- `r1348`: removing `2e029a40>2e029a49` under-progressed further:
  `sysprep-dialog-open`, 464 calls / 630 actual TBs.

Added a default-off C-side entry-PC limit that applies even when the header
superblock cache is used:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_PC_LOW/HIGH`
- `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT`

The first implementation counted per TB header, which was too weak because
the same guest PC can be represented by multiple headers. `r1349` therefore
still reached 1157 calls for `2e029a40>2e029a49`. The counter was then changed
to a thread-global counter for the configured entry PC. `r1350`/`r1351` proved
the cap works: `2e029a40>2e029a49` stopped exactly at 760 calls. However both
runs still ended `sysprep-dialog-open` because the remaining allowlisted
chains were insufficient to recreate the r1338/r1339 safe mix. Final
code-control `r1352` was safe: `desktop-visible`, 512 calls / 815 actual TBs.

Decision update: exact chain allowlisting is a better primitive than manual
deny ranges, and the new stats make the admission decision observable. But
allow/reject alone is not enough: allowing `2e029a40>2e029a49` without a quota
causes restart, while capping or removing it under-progresses unless other
continuation signatures are admitted. The next redesign step should be a
multi-signature quota/admission policy, not a single global store cap and not a
single entry-PC limit. The policy needs to preserve the observed safe mix
around target store, secondary store, f736 helper-free, and selected load-only
continuations while still quarantining the bad `2e2190*`, `30dd18*`,
`2e1b3d*`, and `2e1b41*` families.

## 2026-05-23 additional measurement memo r1353-r1356

Generalized the C-side entry-PC limiter to a default-off multi-entry quota
list:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMITS`

The value is parsed as `pc:limit;pc:limit` from the browser env and supports
up to 16 configured entry PCs. The older single-PC
`QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_PC_LOW/HIGH` +
`QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT` remains supported and is
folded into the same quota table. Counters are thread-local and keyed by guest
entry PC, so they apply even when multiple TB headers represent the same guest
PC and when the header superblock cache is used.

Measurements:

- `r1353`: same allowlist as r1351, but using
  `ENTRY_PC_CALL_LIMITS=0xfffff8002e029a40:760`. The list parser and quota
  worked: `2e029a40>2e029a49` stopped at exactly 760 calls. Final state still
  under-progressed (`sysprep-dialog-open`, 898 calls / 1062 actual TBs).
- `r1354`: list with two PCs,
  `2e029a40:760;2e04b370:5`. This run also under-progressed; `2e04b370` was
  not a useful cap target in that path.
- `r1355`: list with `2e029a40:760;2e04da8c:100`. Both quotas applied
  independently: `2e029a40>2e029a49` stopped at 760 calls and
  `2e04da8c>2e04da96` stopped at 100 calls. Final state was still
  `sysprep-dialog-open`, proving the mechanism but also showing that capping
  the target store chain too low removes necessary progress.
- `r1356`: final code-control after the multi-entry limiter. Safe:
  `desktop-visible`, 512 calls / 817 actual TBs, 301 `store-mmu-only`, 211
  `none`, no allowlist rejects and no short-PC activity.

Decision update: the quota mechanism is now general enough to express multiple
promoted entry-PC budgets, and default-off safety is preserved. The remaining
problem is policy selection, not mechanism. The next experiment should stop
guessing exact per-PC caps by hand and instead use `byChainSignature` from a
safe/reference run to generate a quota table for the promoted signatures or
families, then validate whether that table can recreate the r1338/r1339 safe
mix without the manual deny ranges.

## 2026-05-23 additional measurement memo r1357-r1364

Added an offline helper to derive candidate policy strings from
`superblockExec.byChainSignature`:

- `scripts/qemu-wasm64/derive-superblock-quota-table.mjs`

The script emits:

- `allowChainSignatures`, an exact chain-signature allowlist.
- `entryPcCallLimits`, a per-entry-PC quota table.
- Full rows for the source signatures and folded entry-PC limits.

The initial derived-policy tests showed that replaying one safe run exactly is
too strict:

- `r1357`: max768 with the previous deny ranges was safe:
  `desktop-visible`, 768 calls / 1109 actual TBs, 537 `store-mmu-only`, 230
  `none`, 1 `load-mmu-only`, and 2461 denied builds. The dominant signature
  was the target store chain `2e04da8c>2e04da96` at 504 calls.
- `quota-r1357-max768.json`: derived 90 signatures and 79 entry-PC limits from
  `r1357`.
- `r1358`: using the derived allowlist and entry-PC limits without deny ranges
  under-progressed: `sysprep-dialog-open`, 136 calls / 314 actual TBs, with
  407697 chain-signature rejects. The rejected work included load/helper-free
  continuations that were absent from the exact `r1357` reference.
- `r1359`: max768 without deny ranges and without a derived policy was safe on
  the current artifact: `desktop-visible`, 768 calls / 1108 actual TBs, 532
  `store-mmu-only`, 235 `none`, and 1 `load-mmu-only`. The top signatures were
  `2e04da8c>2e04da96` at 501 calls and `2e04b370>2e04b38b` at 31 calls.
- `quota-r1359-max768-scale150.json`: derived 86 signatures and 72 entry-PC
  limits from `r1359`, using a looser 1.5 scale and 12-call slack. The target
  `2e04da8c` entry received a 764-call limit.
- `r1360`: the looser derived policy at max1024 still under-progressed:
  `sysprep-dialog-open`, 154 calls / 352 actual TBs, with 411503
  chain-signature rejects. Exact allowlist replay remained too brittle.

Negative entry-PC quotas were then tested without any allowlist or deny ranges:

- `r1361`: max1024 with only `2e029a40:760` was unsafe:
  `windows-device-problem-restart`, 1024 calls / 2197 actual TBs. The dominant
  new bad families were `30dd18c0`, `30dd1971`, `30dd1980`, and `2e2190*`.
- `r1362`: capping `30dd18c0`, `30dd1971`, `30dd1980`, `2e219080`,
  `2e219089`, `2e2190a0`, and `2e2190b0` at 1 avoided the restart but
  under-progressed: `sysprep-dialog-open`, 1008 calls / 1509 actual TBs. The
  next exposed helper-free chains were `2e1b3dec>2e1b3df5` and
  `2e1b3e0f>2e1b3e14`.
- `r1363`: adding `2e1b3dec:1` and `2e1b3e0f:1` made one max1024 no-deny run
  safe: `desktop-visible`, 1024 calls / 1420 actual TBs, 750 `store-mmu-only`,
  273 `none`, and 1 `load-mmu-only`. The target store chain reached 716 calls.
- `r1364`: repeating the same condition avoided the restart but
  under-progressed: `sysprep-dialog-open`, 933 calls / 1356 actual TBs, 625
  `store-mmu-only`, 307 `none`, and 1 `load-mmu-only`.
- `r1365`: same condition as `r1363`/`r1364`, but with a longer measurement
  window (`MEASURE_TIMEOUT_MS=60000`,
  `MEASURE_POST_TRANSITION_WAIT_MS=30000`). This reached `desktop-visible`,
  964 calls / 1397 actual TBs, with 657 `store-mmu-only`, 306 `none`, and 1
  `load-mmu-only`.
- `r1366`: same long-window repeat under-progressed again:
  `sysprep-dialog-open`, 916 calls / 1331 actual TBs, with 615
  `store-mmu-only`, 300 `none`, and 1 `load-mmu-only`.

Decision update: exact positive allowlists are not robust because required
load/helper-free continuations vary with the budget and with previous
quarantine decisions. Negative entry-PC quotas are a better replacement for the
manual deny ranges: they prevented the known restart-causing families from
dominating and produced safe max1024 no-deny runs. However, both the normal and
long-window repeats still under-progressed, so the policy is not repeat-safe
yet. The next design step should combine a small negative quarantine table for
known bad entry-PC families with positive promotion for progress-critical
chains, especially `2e04da8c>2e04da96`, `2e04b370>2e04b38b`, the f736
helper-free chains, and selected load-only continuations. The admission model
should be family-aware and quota-bearing, rather than an exact replay of one
reference run.

## 2026-05-23 additional measurement memo r1367-r1372

Implemented default-off entry-PC range quotas:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES`

The value is parsed as `low..high:limit;low..high:limit`. Existing exact
entries from `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMITS` still work and
are represented internally as `low == high`. Range and exact entries share the
same thread-local counter table and the same `entry-pc-call-limit` outcome.

Measurements:

- `r1367`: replaced the r1363 exact bad-entry list with family-total ranges:
  `30dd1800..30dd19ff:3`, `2e219000..2e2190ff:4`, and
  `2e1b3d00..2e1b3eff:2`. This no-deny max1024 run reached
  `desktop-visible`, 1024 calls / 1568 actual TBs, 645 `store-mmu-only`, 378
  `none`, and 1 `load-mmu-only`.
- `r1368`: parser/proof run with
  `2e04da80..2e04daff:10`. The shared range quota applied across the target
  family: `2e04daa4` ran once as `load-mmu-only` and
  `2e04da8c>2e04da96` ran 9 times as `store-mmu-only`; the run then recorded
  9 `entry-pc-call-limit` outcomes.
- `r1369`: repeating the family-total range policy avoided restart but
  under-progressed: `sysprep-dialog-open`, 928 calls / 1359 actual TBs. The
  range quotas fired heavily: 201 `entry-pc-call-limit` outcomes.
- `r1370`/`r1371`/`r1372`: code-control with no range quota configured was
  mixed: one `windows-device-problem-restart` and two `desktop-visible` runs,
  all at 512 calls. No range-limit outcome appeared in these controls.

Decision update: range quotas are the right representation for the quarantine
side of the policy. They remove the need to enumerate every bad entry PC within
`30dd18*`, `2e2190*`, and `2e1b3d/e*`, and the proof run confirms that the
browser env path and shared counter work. But range quarantine alone still does
not make max1024 repeat-safe: it alternates between desktop and
`sysprep-dialog-open`, similar to the exact-entry policy. The code-control
split also means the current artifact's max512 baseline should be rechecked
when evaluating later policy changes; a single safe control is no longer strong
evidence.

## 2026-05-23 additional measurement memo r1373-r1374

Added a local quarantine-range derivation helper:

- `scripts/qemu-wasm64/derive-superblock-quarantine-ranges.mjs`

The script groups observed `superblockExec.byChainSignature` rows by entry-PC
range, then emits a candidate
`QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES` string. Important
controls:

- `DERIVE_MIN_CALLS`: minimum range/signature call count for selection.
- `DERIVE_ENTRY_MIN_CALLS`: minimum calls for an entry PC to count toward the
  range limit.
- `DERIVE_RANGE_BITS`: low-bit width used to form initial ranges.
- `DERIVE_MERGE_ADJACENT`: whether adjacent ranges are merged.
- `DERIVE_EXCLUDE_RANGES`: progress-critical or known-safe ranges to protect
  from quarantine selection.
- `DERIVE_MAX_RANGES`: number of highest-call ranges to emit.

Using `r1361` and `r1362` with:

```text
DERIVE_MIN_CALLS=20
DERIVE_ENTRY_MIN_CALLS=5
DERIVE_RANGE_BITS=8
DERIVE_MAX_RANGES=3
DERIVE_MERGE_ADJACENT=1
DERIVE_EXCLUDE_RANGES=0xfffff8002e04b000..0xfffff8002e04ffff;0xfffff736d8e00000..0xfffff736d8efffff
```

generated the same family-total quarantine string used by `r1367`/`r1373`:

```text
0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2
```

The generated JSON was saved as:

- `measurements/qemu-wasm64/2026-05-23/quarantine-r1361-r1362-min20-entry5-max3.json`

Follow-up measurements:

- `r1373`: same range policy as `r1367`, but with a longer measurement window
  (`MEASURE_TIMEOUT_MS=60000`,
  `MEASURE_POST_TRANSITION_WAIT_MS=30000`). This reached `desktop-visible`,
  1024 calls / 1414 actual TBs, with 755 `store-mmu-only`, 268 `none`, and 1
  `load-mmu-only`.
- `r1374`: an earlier auto-derived string before the entry-count fix used
  `2e219000..2e2190ff:2` instead of `:4`. It avoided restart but
  under-progressed: `sysprep-dialog-open`, 942 calls / 1356 actual TBs, with
  201 `entry-pc-call-limit` outcomes.

Decision update: the quarantine table can now be reproduced from measurement
data rather than hand-written PCs. The entry-count threshold matters: selecting
only signatures above the range threshold under-counts smaller entries in the
same bad family and can make the range quota too tight. This again points to a
mixed policy: quarantine ranges should be derived from unsafe/under-progressed
runs, while positive/protected ranges must be supplied from safe/progress runs
so that `2e04b*`, `2e04d*`, f736 helper-free, and other progress-critical work
is not accidentally quarantined.

## 2026-05-23 additional policy tooling memo protected ranges

Added a safe-run protected-range derivation helper:

- `scripts/qemu-wasm64/derive-superblock-protected-ranges.mjs`

It consumes `desktop-visible` measurement JSON files and emits an
`excludeRanges` string that can be passed directly to
`derive-superblock-quarantine-ranges.mjs` as `DERIVE_EXCLUDE_RANGES`.

Using `r1359` and `r1373` with:

```text
PROTECT_MIN_CALLS=10
PROTECT_RANGE_BITS=12
PROTECT_MAX_RANGES=16
PROTECT_MERGE_ADJACENT=1
```

produced:

```text
0xfffff8002e04d000..0xfffff8002e04dfff;0xfffff736d8e27000..0xfffff736d8e28fff;0xfffff8002e04b000..0xfffff8002e04bfff
```

This protects the observed progress-critical ranges:

- target store chain `2e04da8c>2e04da96`
- secondary store chain `2e04b370>2e04b38b`
- stable f736 helper-free continuations around `d8e27*`/`d8e28*`

Saved artifacts:

- `measurements/qemu-wasm64/2026-05-23/protected-r1359-r1373-range12-min10.json`
- `measurements/qemu-wasm64/2026-05-23/quarantine-r1361-r1362-with-protected-r1359-r1373.json`

Feeding the protected output into quarantine derivation for `r1361`/`r1362`
reproduced the family-total quarantine string without hand-written excludes:

```text
0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2
```

Decision update: both sides of the mixed policy can now be generated from
measurements: protected ranges from safe/progress runs, and quarantine ranges
from unsafe or under-progressed runs. This is still offline policy derivation,
not a final in-runtime learner. The next implementation step should either
combine these two scripts into a single policy bundle generator, or add a
runtime positive-promotion control so protected chains can be favored instead
of only excluded from quarantine.

## 2026-05-23 additional policy tooling memo bundle r1375-r1376

Added a policy bundle builder:

- `scripts/qemu-wasm64/build-superblock-policy-bundle.mjs`

It combines one protected-range artifact and one quarantine-range artifact into
a single JSON containing:

- `runtimeEnv`: env settings needed by the current runtime.
- `runtimeUrlQuery`: URL query fragment for measurement runs.
- `derivationEnv`: offline derivation inputs, especially
  `DERIVE_EXCLUDE_RANGES`.
- overlap validation between protected and quarantine ranges.

Generated bundle:

- `measurements/qemu-wasm64/2026-05-23/policy-bundle-r1375-protected-r1359-r1373-quarantine-r1361-r1362.json`

Validation:

- protected range count: 3
- quarantine range count: 3
- protected/quarantine overlaps: 0

Runtime env from the bundle:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES=0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2
```

Measurements:

- `r1375`: bundle-applied max1024, long-window repeat (`MEASURE_REPEAT=2`,
  `MEASURE_TIMEOUT_MS=60000`,
  `MEASURE_POST_TRANSITION_WAIT_MS=30000`). Both runs reached
  `desktop-visible`.
  - run 1: 1024 calls / 1534 actual TBs, 666 `store-mmu-only`, 357 `none`, 1
    `load-mmu-only`.
  - run 2: 1024 calls / 1429 actual TBs, 745 `store-mmu-only`, 278 `none`, 1
    `load-mmu-only`, 8 `entry-pc-call-limit` outcomes.
- `r1376`: same bundle with the standard measurement window
  (`MEASURE_TIMEOUT_MS=36000`,
  `MEASURE_POST_TRANSITION_WAIT_MS=20000`) avoided restart but
  under-progressed: `sysprep-dialog-open`, 958 calls / 1382 actual TBs, with
  201 `entry-pc-call-limit` outcomes.

Decision update: the mixed offline policy bundle is reproducible and can reach
desktop repeatedly under the longer measurement window. However, standard-window
progress is still not repeat-safe: quarantine fallback prevents the unsafe
families from dominating, but it can still consume enough opportunities that
the run stops in `sysprep-dialog-open`. The remaining redesign work is a
runtime positive-promotion or prioritization mechanism for protected chains,
not more hand-written quarantine ranges.

## 2026-05-23 additional runtime promotion memo r1377-r1380

Added two default-off runtime controls:

- `QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_COOLDOWN_HITS`
- `QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES`
- `QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS`

The cooldown control marks a quota-limited entry TB so repeated superblock
dispatch attempts return early until its trace hot count advances by the
configured amount. This reduced repeated `entry-pc-call-limit` checks but did
not solve progress:

- `r1377`: bundle + `ENTRY_PC_CALL_LIMIT_COOLDOWN_HITS=256`, standard window.
  Final state remained `sysprep-dialog-open`: 965 calls / 1391 actual TBs.
  Direct `entry-pc-call-limit` outcomes dropped from 201 to 8, but 201
  `entry-pc-call-limit-cooldown` outcomes replaced them.

The protected min-hit control is the useful promotion mechanism. It keeps the
global `QEMU_WASM64_TRACE_MIN_HITS` at 64, but lets only protected ranges enter
the superblock path at a lower hit count. A global min-hit reduction was unsafe:

- `r1378`: bundle + global `QEMU_WASM64_TRACE_MIN_HITS=16`, standard window.
  Unsafe: `windows-device-problem-restart`, 1024 calls / 2256 actual TBs.
  Newly exposed dominant chains included `2e1b41f0>2e1b41fb` and
  `30dd115b>30dd18c0>...`.

Protected-only promotion succeeded:

- `r1379`: bundle + protected ranges from `r1359`/`r1373` +
  `PROTECTED_MIN_HITS=16`, standard window. Safe: `desktop-visible`, 1024
  calls / 1667 actual TBs. No entry-PC limit outcomes were recorded.
- `r1380`: same condition, `MEASURE_REPEAT=2`, standard window. Both runs were
  safe:
  - run 1: `desktop-visible`, 1024 calls / 1649 actual TBs.
  - run 2: `desktop-visible`, 1024 calls / 1644 actual TBs.

Updated policy bundle generation so protected runtime controls can be emitted
with the quarantine env:

- `measurements/qemu-wasm64/2026-05-23/policy-bundle-r1381-protected-minhits16-quarantine-r1361-r1362.json`

Runtime env in that bundle:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES=0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES=0xfffff8002e04d000..0xfffff8002e04dfff;0xfffff736d8e27000..0xfffff736d8e28fff;0xfffff8002e04b000..0xfffff8002e04bfff
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS=16
```

Decision update: the redesign has moved from manual deny ranges to an
evidence-derived mixed policy with runtime positive promotion. The key is not
lowering the hot threshold globally; that reopens unsafe helper-free/store
families. Lowering it only for protected ranges preserves progress and kept the
standard-window max1024 test safe for three consecutive runs (`r1379`, `r1380`
run 1, `r1380` run 2). The next validation step should repeat this bundle more
times and then probe whether max1536 can be made safe with the same protected
promotion plus newly derived quarantine ranges.

## 2026-05-23 additional validation memo r1382-r1386

Repeated the r1381 policy bundle under the standard measurement window:

- `r1382`: max1024, `MEASURE_REPEAT=3`. All three runs reached
  `desktop-visible`.
  - run 1: 1024 calls / 1707 actual TBs.
  - run 2: 1024 calls / 1640 actual TBs.
  - run 3: 1024 calls / 1669 actual TBs.

Together with `r1379` and `r1380`, the r1381 bundle has now produced six
consecutive standard-window max1024 `desktop-visible` runs.

Then raised the same bundle to max1536:

- `r1383`: max1536, standard window. Safe: `desktop-visible`, 1536 calls /
  2392 actual TBs.
- `r1384`: max1536, `MEASURE_REPEAT=2`, standard window. Run 1 was safe
  (`desktop-visible`, 1536 calls / 2397 actual TBs). Run 2 under-progressed:
  `windows-blank-blue`, 1536 calls / 2379 actual TBs.
- `r1385`: max1536, long window. Under-progressed:
  `sysprep-dialog-open`, 1191 calls / 1926 actual TBs, with 201
  `entry-pc-call-limit` outcomes.
- `r1386`: max1536, standard window, protected promotion plus
  `ENTRY_PC_CALL_LIMIT_COOLDOWN_HITS=256`. Safe: `desktop-visible`, 1536 calls
  / 2399 actual TBs.

The max1536 failures did not expose a clear new restart-causing family like
`2e1b41*` did under global `TRACE_MIN_HITS=16`. The top chains remained the
protected target store and f736 helper-free continuations. The under-progressed
`r1385` shape looks more like scheduling/progress loss around repeated quota
fallback than a new unsafe module-PC family.

Decision update: max1024 is now the strongest validated point for the mixed
policy: six consecutive standard-window desktop runs. Max1536 is promising but
not repeat-safe. Cooldown may help some max1536 schedules, but it is not proven
as a general fix. The next max1536 step should focus on progress guarantees
after quota fallback, for example keeping protected promotion active while
reducing repeated quota probes, or increasing/adapting the budget only when the
protected chains are dominating and no unsafe family appears.

## 2026-05-23 additional validation memo r1387-r1392

First, repeated the max1536 cooldown condition from `r1386`:

- `r1387`: max1536, standard window, `MEASURE_REPEAT=3`,
  `ENTRY_PC_CALL_LIMIT_COOLDOWN_HITS=256`.
  - run 1 under-progressed: `sysprep-dialog-open`, 1177 calls / 1898 actual
    TBs, with 8 direct `entry-pc-call-limit` and 200
    `entry-pc-call-limit-cooldown` outcomes.
  - run 2 reached `desktop-visible`, 1536 calls / 2384 actual TBs.
  - run 3 reached `desktop-visible`, 1536 calls / 2411 actual TBs.

Decision: cooldown reduces repeated direct quota checks, but it still does not
make max1536 repeat-safe.

Next, lowered only the protected-range promotion threshold to 8 while keeping the
global trace hot threshold at 64:

- `r1388`: protected `min_hits=8`, max1536, standard window. Safe:
  `desktop-visible`, 1536 calls / 2703 actual TBs. Helper-free `none` dominated
  at 903 calls / 2062 actual TBs, with `store-mmu-only` at 632 calls / 640
  actual TBs.
- `r1389`: same condition, `MEASURE_REPEAT=3`. All three runs reached
  `desktop-visible`:
  - run 1: 1536 calls / 2715 actual TBs.
  - run 2: 1536 calls / 2683 actual TBs, with 8 `entry-pc-call-limit` outcomes.
  - run 3: 1536 calls / 2705 actual TBs.

This made protected `min_hits=8` safe for four consecutive standard-window
max1536 runs (`r1388` plus `r1389`).

Generated a corresponding policy bundle:

- `measurements/qemu-wasm64/2026-05-23/policy-bundle-r1390-protected-minhits8-quarantine-r1361-r1362.json`

Runtime env in that bundle:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES=0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES=0xfffff8002e04d000..0xfffff8002e04dfff;0xfffff736d8e27000..0xfffff736d8e28fff;0xfffff8002e04b000..0xfffff8002e04bfff
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS=8
```

Validation remained overlap-free: 3 protected ranges, 3 quarantine ranges, 0
protected/quarantine overlaps.

The r1390 bundle was then checked at max1024:

- `r1390`: max1024, standard window, `MEASURE_REPEAT=2`. Both runs reached
  `desktop-visible`.
  - run 1: 1024 calls / 2025 actual TBs.
  - run 2: 1024 calls / 2129 actual TBs.

This confirmed that the stronger protected promotion does not break the existing
max1024 safe envelope, although it shifts execution heavily toward f736
helper-free continuations.

Finally, raised the r1390 bundle to max2048:

- `r1391`: max2048, standard window. Safe: `desktop-visible`, 1589 calls /
  2834 actual TBs, with 201 `entry-pc-call-limit` outcomes.
- `r1392`: max2048, standard window, `MEASURE_REPEAT=3`. All three runs reached
  `desktop-visible`.
  - run 1: 2048 calls / 3475 actual TBs.
  - run 2: 2048 calls / 3614 actual TBs.
  - run 3: 1577 calls / 2794 actual TBs, with 201 `entry-pc-call-limit`
    outcomes.

The dominant executed chains at max2048 stayed in the protected progress set:
`0xfffff8002e04da8c>0xfffff8002e04da96` and f736 helper-free continuations
around `0xfffff736d8e28b*` / `0xfffff736d8e27d99`. No device-problem restart
family reappeared.

Decision update: the active candidate policy should move from r1381
(`PROTECTED_MIN_HITS=16`) to r1390 (`PROTECTED_MIN_HITS=8`). The cooldown path is
not a general progress fix. Protected `min_hits=8` is now the strongest measured
policy in this sequence: max1024 repeat-safe in two new runs, max1536 safe in
four consecutive standard-window runs, and max2048 safe in four standard-window
runs including a repeat3. This is still a candidate admission policy rather than
a final runtime learner because the f736 helper-free share rises sharply; further
stress should watch for newly exposed helper-free families before increasing the
budget again.

## 2026-05-23 additional stress memo r1393-r1398

Follow-up stress invalidated the optimistic r1390 interpretation above.

Longer and repeated max2048 checks with the r1390 bundle did not remain stable:

- `r1393`: r1390 bundle, max2048, long window, `MEASURE_REPEAT=2`.
  - run 1: `sysprep-dialog-open`, 1628 calls / 2874 actual TBs, 201 sparse
    `entry-pc-call-limit` reports.
  - run 2: `windows-blank-blue`, 1529 calls / 2677 actual TBs, 201 sparse
    `entry-pc-call-limit` reports.
- `r1394`: r1390 bundle, max2048, standard-window recheck,
  `MEASURE_REPEAT=2`.
  - run 1: `sysprep-dialog-open`, 1634 calls / 2877 actual TBs, 201 sparse
    `entry-pc-call-limit` reports.
  - run 2: `sysprep-dialog-open`, 1580 calls / 2803 actual TBs, 201 sparse
    `entry-pc-call-limit` reports.

Added range-level quota diagnostics to `wasm64_superblock_exec`:

- `superblockExec.byEntryPcCallLimitRange`
- `superblockExec.byEntryPcCallLimitPc`

The C side now maintains raw per-range skip counters and reports them only on
the existing sparse stats cadence. This changed the artifact to JS 588287 bytes
and Wasm 44111202 bytes.

With those diagnostics:

- `r1395`: r1390 bundle, max2048, standard-window repeat.
  - run 1: `windows-device-problem-restart`, 2048 calls / 3609 actual TBs,
    no quota stop. Dominant chains were the protected target store
    `2e04da8c>2e04da96` and f736 helper-free continuations.
  - run 2: `sysprep-dialog-open`, 1569 calls / 2791 actual TBs, 200 sparse
    `entry-pc-call-limit` reports. Raw range skips were about 168k for
    `30dd1800..30dd19ff`, 15k for `2e219000..2e2190ff`, and 13k for
    `2e1b3d00..2e1b3eff`.

Derived a high-budget f736 quarantine candidate from the r1395 restart while
excluding the target store protected ranges:

```text
0xfffff736d8e27000..0xfffff736d8e28fff:14
```

Generated r1396 with only target-store protected ranges and quarantine =
previous 3 ranges plus f736:

- protected:
  `0xfffff8002e04d000..0xfffff8002e04dfff;0xfffff8002e04b000..0xfffff8002e04bfff`
- quarantine:
  `30dd1800..30dd19ff:3;2e219000..2e2190ff:4;2e1b3d00..2e1b3eff:2;f736d8e27000..f736d8e28fff:14`

Results:

- `r1396b`: r1396 bundle, max2048, standard-window repeat.
  - run 1 reached `desktop-visible`, 2048 calls / 2376 actual TBs. The f736
    range hit about 16k raw skips.
  - run 2 regressed to `windows-device-problem-restart`, 2048 calls / 2256
    actual TBs. The exposed dominant family was
    `0xfffff8002e1b41f0>0xfffff8002e1b41fb`, 1856 calls / 1859 actual TBs.

Updated the derivation scripts so they can consume every entry in `results[]`
instead of only `results[0]`. `derive-superblock-quarantine-ranges.mjs` also
now accepts `DERIVE_DISPLAY_STATES`, which made it possible to derive only from
the r1396b restart run. That produced:

```text
0xfffff8002e1b4100..0xfffff8002e1b41ff:1
```

Generated r1397 by adding that range. It stopped the immediate restart family
but over-constrained progress:

- `r1397`: r1397 bundle, max2048, standard-window repeat.
  - run 1: `sysprep-dialog-open`, 809 calls / 1073 actual TBs, 211 sparse
    `entry-pc-call-limit` reports.
  - run 2: `unknown`, 829 calls / 1099 actual TBs, 211 sparse
    `entry-pc-call-limit` reports.

Finally, r1390 was rechecked at max1536 on the current diagnostics artifact:

- `r1398`: r1390 bundle, max1536, standard-window repeat. Both runs regressed to
  `windows-device-problem-restart`:
  - run 1: 1536 calls / 2706 actual TBs.
  - run 2: 1536 calls / 2711 actual TBs.

Decision update: do not treat r1390 as a stable policy. It was promising on the
previous artifact shape but is too sensitive to timing/artifact perturbation.
The failure mode is now clear: f736 protected promotion is progress-critical in
some runs but unsafe when admitted too freely; adding it to static quarantine can
avoid one restart path but then exposes `2e1b41*` or cuts progress to 800-call
class. The next redesign should stop adding static ranges as the primary tool.
It needs adaptive admission, for example a runtime controller that caps
helper-free protected ranges by observed mix/progress, or a planner that promotes
target-store progress separately from f736 helper-free loops and backs off before
the known restart families dominate.

## 2026-05-23 additional adaptive admission memo r1399-r1407

Added a default-off adaptive helper-free/store ratio gate to
`wasm64_superblock_exec`. It keeps existing protected promotion and quarantine
logic intact, but blocks helper-free superblock admission when projected
helper-free actual TBs run too far ahead of observed store-mmu actual TBs.

New env controls:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_NUM
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_DEN
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_HEADROOM_ACTUAL_TBS
```

New stats outcome:

```text
helper-free-store-ratio-limit
```

The rebuilt artifact after this change is JS 588320 bytes / Wasm 44112406
bytes.

Validation sequence:

- `r1399`: r1390 bundle, max1536, existing fixed helper-free budget
  (`MAX_HELPER_FREE_ACTUAL_TBS=1600` + projected class budget). Run 1 reached
  `desktop-visible`, but run 2 ended `windows-blank-blue`. This confirmed that
  a fixed helper-free cap can reduce restart risk but does not reliably preserve
  progress.
- `r1400`: r1390 bundle, max1536, adaptive ratio 2:1 with 256 actual-TB
  headroom. Both runs avoided restart but ended `sysprep-dialog-open`.
- `r1401`: same ratio 2:1/headroom256 at max2048. Both runs reached
  `desktop-visible`.
- `r1402`: same condition, max2048 repeat3. Run 2 reached `desktop-visible`, but
  run 1 regressed to `windows-device-problem-restart` with
  `2e1b41f0>2e1b41fb` and `30dd115b>30dd18c0>...`; run 3 under-progressed to
  `sysprep-dialog-open`.

Using the updated multi-result quarantine derivation on the r1402 restart run
produced two new targeted quarantine ranges:

```text
0xfffff8002e1b4100..0xfffff8002e1b41ff:2
0xfffff80030dd1100..0xfffff80030dd11ff:1
```

Generated r1403 by keeping the r1390 protected ranges and adding those two
restart-entry ranges to the quarantine table. With ratio 2:1/headroom256:

- `r1403`: max2048 repeat2. Run 1 reached `desktop-visible`; run 2 ended
  `windows-blank-blue`.
- `r1404`: same condition with long window repeat2. Run 1 ended
  `sysprep-dialog-open`; run 2 reached `desktop-visible`.

Relaxing the ratio to 3:1 while keeping 256 actual-TB headroom was the best
observed balance:

- `r1405`: r1403 bundle + ratio 3:1/headroom256, max2048 repeat2. Both runs
  reached `desktop-visible`.
- `r1406`: same condition, max2048 repeat3. All three runs reached
  `desktop-visible`.

Created the reproducible candidate bundle:

- `measurements/qemu-wasm64/2026-05-23/policy-bundle-r1406-r1403-plus-helperfree-store-ratio3-head256.json`

Its runtime env is:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES=0xfffff80030dd1800..0xfffff80030dd19ff:3;0xfffff8002e219000..0xfffff8002e2190ff:4;0xfffff8002e1b3d00..0xfffff8002e1b3eff:2;0xfffff8002e1b4100..0xfffff8002e1b41ff:2;0xfffff80030dd1100..0xfffff80030dd11ff:1
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES=0xfffff8002e04d000..0xfffff8002e04dfff;0xfffff736d8e27000..0xfffff736d8e28fff;0xfffff8002e04b000..0xfffff8002e04bfff
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS=8
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_NUM=3
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_DEN=1
QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_HEADROOM_ACTUAL_TBS=256
```

Stress beyond that envelope is not yet stable:

- `r1407`: r1406 candidate at max2560 repeat2. Run 2 reached
  `desktop-visible`, but run 1 under-progressed to `sysprep-dialog-open`.

Decision update: adaptive admission is the first redesign direction in this
sequence that recovers max2048 repeat safety after r1390 was invalidated. The
current strongest candidate is r1406: r1403 quarantine/protected policy plus
helper-free/store ratio 3:1 with 256 actual-TB headroom, validated for five
consecutive max2048 standard-window desktop runs (`r1405` + `r1406`). Do not
claim max2560 yet. Next work should either broaden the adaptive controller to
respond to quota-heavy under-progress, or add a second progress-aware allowance
for target-store paths before increasing max calls further.

## 2026-05-23 additional progress-range memo r1408-r1412

The r1407 max2560 miss was compared against successful r1405-r1407 desktop
runs. The repeatable difference was a store-mmu-only progress chain:

```text
0xfffff8002e029a40>0xfffff8002e029a49
```

This chain was strong in successful desktop runs and absent in the r1407
`sysprep-dialog-open` run. Generated a new protected range set from successful
desktop runs only:

- `protected-r1405-r1407-desktop-range12-min50-with-2e029.json`
- added protected range `0xfffff8002e029000..0xfffff8002e029fff`
- produced `policy-bundle-r1408-r1406-plus-2e029-protected.json`

The r1408 runtime policy keeps the r1403 quarantine ranges, keeps
`PROTECTED_MIN_HITS=8`, keeps helper-free/store ratio 3:1 with 256 actual-TB
headroom, and expands protected ranges to:

```text
0xfffff8002e04d000..0xfffff8002e04dfff
0xfffff736d8e27000..0xfffff736d8e28fff
0xfffff8002e029000..0xfffff8002e029fff
0xfffff8002e04b000..0xfffff8002e04bfff
```

Standard-window max2560 validation improved:

- `r1408`: max2560 repeat2. Both runs reached `desktop-visible`, 2560 / 3848
  and 2560 / 3743.
- `r1409`: max2560 repeat3. All three runs reached `desktop-visible`, 2560 /
  3839, 2560 / 3852, and 2560 / 3789.

Together, r1408+r1409 are five consecutive max2560 standard-window desktop
runs.

Stress above that envelope is still not stable:

- `r1410`: max3072 repeat2 reached `desktop-visible` twice, 3072 / 4461 and
  3072 / 4450.
- `r1411`: max3072 repeat3 failed repeat safety. Runs 1 and 2 ended
  `sysprep-dialog-open`, 1129 / 1804 and 1195 / 1901, each with 201
  `entry-pc-call-limit` sparse reports. Run 3 reached `desktop-visible`, 3072 /
  4155.
- `r1412`: max2560 long-window repeat2 also failed repeat safety. Run 1 ended
  `sysprep-dialog-open`, 1311 / 2055 with 201 `entry-pc-call-limit` sparse
  reports. Run 2 reached `desktop-visible`, 2560 / 3851.

Decision update: r1408 is the strongest standard-window candidate so far, but
only inside the validated envelope of max2560 standard-window boot attempts.
Do not claim max3072 or long-window stability. The remaining failures are now
quota-heavy under-progress runs, not immediate restart dominance. The next
redesign step should make the controller progress-aware: either release limited
target-store protected work when quota pressure stalls boot progress, or replace
static entry-PC quotas with an adaptive quota that backs off restart families
while still preserving the `2e029*` and `2e04d*` progress paths.

## 2026-05-24 additional range-minhits memo r1413-r1422

The r1411/r1412 failures were first tested as an entry-PC quota problem. A
simple quota relaxation changed the behavior but did not solve it:

- `r1413`: r1408, max2560 long-window repeat2, with
  `30dd18*:6`, `2e2190*:8`, `2e1b3d*:4`. Both runs reached
  `desktop-visible`.
- `r1414`: same quota relaxation at max3072 standard repeat3. Only 2/3 reached
  `desktop-visible`; the failed run stopped at `sysprep-dialog-open`, 893 /
  1396. Quota reports were still present.

This pointed away from static quota relaxation and toward earlier promotion of
the known progress ranges. Lowering global protected min hits from 8 to 4 was
effective for the previous failure envelope:

- `r1415`: r1408, max3072 standard repeat3,
  `PROTECTED_MIN_HITS=4`. All three runs reached `desktop-visible`.
- `r1416`: r1408, max2560 long-window repeat3,
  `PROTECTED_MIN_HITS=4`. All three runs reached `desktop-visible`.

However, making every protected range hot at 4 hits also promoted the f736
helper-free range earlier. At max3072 long-window this re-opened an unsafe
path:

- `r1417`: r1408, max3072 long-window repeat2,
  `PROTECTED_MIN_HITS=4`. Run 1 regressed to
  `windows-device-problem-restart`; run 2 reached `desktop-visible`.

Implemented a default-off range-specific protected min-hits override:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGE_MIN_HITS
```

It accepts `low..high:min_hits` tokens. `PROTECTED_ENTRY_PC_RANGES` remains the
protected allowlist, and `PROTECTED_MIN_HITS` remains the fallback for protected
ranges that do not have a per-range override.

The rebuilt artifact after this change is JS 588320 bytes / Wasm 44114519
bytes.

The tested range-specific policy keeps f736 at the fallback min_hits 8 and
lowers only the target-store progress ranges to 4:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS=8
QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGE_MIN_HITS=0xfffff8002e04d000..0xfffff8002e04dfff:4;0xfffff8002e029000..0xfffff8002e029fff:4;0xfffff8002e04b000..0xfffff8002e04bfff:4
```

Results:

- `r1418`: max3072 long-window repeat2. Both runs reached
  `desktop-visible`.
- `r1419`: same condition repeat3. Runs 1 and 3 reached `desktop-visible`; run
  2 ended `sysprep-dialog-open` at the 3072 call limit. No entry-PC quota reports
  were present.
- `r1420`: max4096 long-window repeat2. Both runs reached `desktop-visible`.
- `r1421`: same max4096 long-window condition repeat3. Runs 2 and 3 reached
  `desktop-visible`, but run 1 regressed to `windows-device-problem-restart`.

Generated the reproducible policy bundle:

- `measurements/qemu-wasm64/2026-05-24/policy-bundle-r1422-r1408-range-minhits-progress4-f7368-ratio3-head256.json`

Decision update: r1422 is a better controller shape than global min_hits4
because it separates progress ranges from f736 helper-free promotion. The
validated envelope is now stronger: max2560 long-window 3/3 and max3072
standard-window 3/3. Do not claim max3072 long-window or max4096 stability:
max3072 long is 4/5 desktop across r1418+r1419 with one call-limit
under-progress run, and max4096 long is 4/5 desktop across r1420+r1421 with one
restart. The next change should add an additional guard for high-call long
windows, likely a protected range actual-TB cap or ratio specifically for
`2e029*`/f736 interaction, instead of simply raising `MAX_CALLS`.

## 2026-05-24 additional quota/progress memo r1423-r1426

Follow-up tests checked whether the remaining max4096 long-window restart could
be solved by capping the `2e029*` progress range or by choosing an intermediate
call envelope.

Negative tests:

- `r1423`: r1422 plus an added `2e029000..2e029fff:1600` entry-PC quota,
  max4096 long-window repeat3. This was strongly negative: runs ended
  `windows-blank-blue`, `sysprep-dialog-open`, and `windows-blank-blue`.
  The cap reintroduced large quota pressure, including the old restart-family
  ranges, and should not be used.
- `r1424`: r1422 at max3584 long-window repeat3. Only one run reached
  `desktop-visible`; two runs under-progressed to `sysprep-dialog-open` with
  `entry-pc-call-limit` reports before the `2e029*` progress path took over.
  A simple intermediate max-call value is not enough.

The useful signal was that r1424's failing runs were quota-heavy and often did
not reach the `2e029*` progress path. Re-tested the earlier quota relaxation
with range-specific minhits enabled:

```text
30dd18*: 3 -> 6
2e2190*: 4 -> 8
2e1b3d*: 2 -> 4
2e1b41*: kept at 2
30dd11*: kept at 1
```

Result:

- `r1425`: r1422 plus the relaxed first three quota ranges, max4096 long-window
  repeat3. All three runs reached `desktop-visible`, 4096 calls / 6029, 6050,
  and 6160 actual TBs. No `entry-pc-call-limit` reports were present.

Generated reproducible artifacts:

- `measurements/qemu-wasm64/2026-05-24/quarantine-r1425-relaxed-30dd6-2e2198-2e1b3d4-keep-2e1b41-30dd11.json`
- `measurements/qemu-wasm64/2026-05-24/policy-bundle-r1426-r1408-range-minhits-progress4-f7368-relaxed-quota-ratio3-head256.json`

Decision update: do not cap the `2e029*` progress range directly. The current
best policy shape is r1426: r1422 range-specific minhits plus a limited
pre-progress quota relaxation for the first three older quarantine ranges. This
is closer to the desired progress-aware controller: it gives the boot enough
room to reach `2e029*`/`2e04d*`, while keeping the newer high-risk `2e1b41*`
and `30dd11*` ranges strict. Current strongest stress point is max4096
long-window repeat3 desktop (`r1425`), but this still needs more repeat and
possibly max5120 probing before calling the policy stable.

## 2026-05-24 additional ratio/quota memo r1427-r1434

Additional repeat invalidated r1426 as a stable max4096 long-window policy:

- `r1427`: r1426, max4096 long-window repeat5. Only runs 1 and 4 reached
  `desktop-visible`; runs 2 and 5 stopped at `sysprep-dialog-open`, and run 3
  ended `windows-blank-blue`. The failures were again quota-heavy before the
  `2e029*` progress path dominated.

Tried several quota-only follow-ups:

- `r1428`: doubled the relaxed first-three quotas again
  (`30dd18*:12`, `2e2190*:16`, `2e1b3d*:8`). Result: 2/3
  `desktop-visible`, one quota-heavy `sysprep-dialog-open`.
- `r1429`: removed the older three quota families and kept only `2e1b41*:2`
  plus `30dd11*:1`. Result: 2/3 `desktop-visible`; the failed run regressed to
  `windows-device-problem-restart` dominated by `2e219*` and `30dd18*`.
- `r1430`: used wider intermediate limits
  (`30dd18*:128`, `2e2190*:128`, `2e1b3d*:64`). Result: 1/3
  `desktop-visible`, with one restart and one under-progress run.

This confirms the older three quarantine families are still unsafe without a
cap, but too-small caps can prevent reaching the progress path.

Tightening the helper-free/store ratio from 3:1 to 2:1 was a better high-call
control:

- `r1431`: r1426 policy, but ratio 2:1/headroom256, max4096 long-window
  repeat3. All three runs reached `desktop-visible`.
- `r1432`: same ratio 2:1 at max5120 long-window repeat3. Runs 2 and 3 reached
  `desktop-visible`; run 1 stopped at `sysprep-dialog-open` before the progress
  path dominated.
- `r1433`: ratio 2:1 plus the wider 128/128/64 quotas at max5120. Result:
  0/3 `desktop-visible`; all runs under-progressed with entry-PC quota reports.

Generated a reproducible ratio2 candidate:

- `measurements/qemu-wasm64/2026-05-24/policy-bundle-r1434-r1408-range-minhits-progress4-f7368-relaxed-quota-ratio2-head256.json`

Decision update: r1434 is now the best candidate shape for max4096
long-window, but not for max5120. The important design signal is that
helper-free pressure, not just entry-PC quotas, controls whether high-call
windows restart. The remaining max5120 failure still happens before `2e029*`
dominates, so the next redesign should be a runtime pre-progress controller:
temporarily allow enough old-quarantine work to reach protected progress, then
tighten old-quarantine and helper-free admission once progress has appeared.
Static quota widening alone is not reliable.

## 2026-05-24 pre-progress controller memo r1435-r1440

First tested whether the max5120 miss could be solved with a static wider quota
only:

- `r1435`: r1434 plus `30dd18*:256`, `2e2190*:256`, and `2e1b3d*:128`,
  max5120 long-window repeat3. Only 1/3 reached `desktop-visible`. This
  rejected static quota widening as a stable solution.

Implemented a default-off runtime pre-progress controller. It temporarily
raises selected entry-PC call limits only until a configured progress range has
actually executed:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_RANGES
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES
```

The tested progress signal is first execution of:

```text
0xfffff8002e029000..0xfffff8002e029fff
```

The tested temporary pre-progress call limits are:

```text
0xfffff80030dd1800..0xfffff80030dd19ff:512;
0xfffff8002e219000..0xfffff8002e2190ff:512;
0xfffff8002e1b3d00..0xfffff8002e1b3eff:256
```

The rebuilt artifact after the controller change is JS 588320 bytes / Wasm
44119517 bytes.

Results:

- `r1436`: r1434 plus pre-progress 256/256/128, max4096 long-window repeat3.
  All three runs reached `desktop-visible`; no `entry-pc-call-limit` range
  reports were present.
- `r1437`: same 256/256/128 controller at max5120 long-window repeat3. Runs 2
  and 3 reached `desktop-visible`; run 1 stopped at `sysprep-dialog-open` after
  hitting the temporary `2e219*` and `30dd*` 256 limits before `2e029*`
  appeared.
- `r1438`: pre-progress 512/512/256 at max5120 long-window repeat3. All three
  runs reached `desktop-visible`; no range-limit reports were present.
- `r1439`: same 512/512/256 controller at max5120 long-window repeat5. Only
  2/5 reached `desktop-visible`. Runs 1, 3, and 5 hit the temporary `2e219*`
  or `30dd*` limits before `2e029*` appeared. Run 2 did execute `2e029*`, then
  switched back to the normal 6/8/4 limits and accumulated very large
  post-progress quota reports before ending `windows-blank-blue`.

Generated reproducible policy bundle:

- `measurements/qemu-wasm64/2026-05-24/policy-bundle-r1440-r1434-preprogress-2e029-limits512.json`

Decision update: the pre-progress controller is useful and preserves the
max4096 long-window envelope, but first-`2e029*` is too weak as the only phase
transition for max5120. The remaining failures split into two cases: the old
quarantine families consume the temporary allowance before any `2e029*`
progress appears, or `2e029*` appears once and the controller tightens too
early. The next redesign should be a two-stage or hysteresis controller: keep
temporary old-quarantine limits until the progress range reaches a call or
actual-TB threshold, and optionally use a moderated post-progress limit before
falling back to the strict 6/8/4 table.

## 2026-05-24 hysteresis/post-progress memo r1441-r1450

Implemented default-off hysteresis and post-progress quota controls:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_EXIT_CALLS
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_EXIT_ACTUAL_TBS
QEMU_WASM64_SUPERBLOCK_EXEC_POST_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES
```

The pre-progress phase now exits only after the configured progress ranges meet
the requested call and/or actual-TB threshold. With these envs unset, the old
first-progress-hit behavior is preserved. The rebuilt artifact after this
change was JS 588320 bytes / Wasm 44120617 bytes.

Results:

- `r1441`: `2e029*` progress only, pre-progress 1024/1024/512, exit after
  `2e029*` actual-TB 4096, max5120 long-window repeat3. Result: 2/3
  `desktop-visible`; the failing run hit the temporary `2e219*` 1024 limit
  before `2e029*`.
- `r1442`: same, but pre-progress 2048/2048/512. Result: 0/3
  `desktop-visible`; widening pre-progress old-quarantine allowance is unsafe.
- `r1443`: progress widened to `2e04d*`, `2e029*`, and `2e04b*`, exit after
  progress actual-TB 512, post-progress 128/128/64. Result: 2/3
  `desktop-visible`; the failing run stalled at `sysprep-dialog-open` with
  post-progress caps firing.
- `r1444`: same progress ranges, exit after actual-TB 1024, post-progress
  256/256/128. Result: 2/3 `desktop-visible`; the failing run stayed
  pre-progress and hit the temporary `2e219*` 1024 limit.
- `r1445`: same as r1444 but exit after actual-TB 512. Result: 1/3
  `desktop-visible`; earlier exit plus post-progress 256 reopened blank-blue.

Added a default-off progress-scaled pre-progress call-limit controller:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_NUM
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_DEN
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_HEADROOM
```

When configured, each temporary pre-progress limit is additionally capped by
`headroom + progressActualTbs * num / den`. The rebuilt artifact after this
change was JS 588320 bytes / Wasm 44124341 bytes.

- `r1446`: progress ranges `2e04d*`/`2e029*`/`2e04b*`, configured maximum
  1536/1536/768, dynamic headroom512 scale1, exit actual4096, post
  256/256/128. Result: 2/3 `desktop-visible`; the failing run dynamically
  allowed `2e219*` 1390 calls after progress actual 878 and ended
  `windows-blank-blue`.

Added a default-off pre-progress cap fallback:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_DISABLE_ON_ENTRY_PC_CALL_LIMIT
```

If enabled, hitting an entry-PC call cap while still pre-progress disables
further superblock execution for the thread and falls back to normal execution.
The rebuilt artifact after this hook was JS 588320 bytes / Wasm 44125774 bytes.

- `r1447`: r1444 policy plus disable-on-prelimit. Result: 2/3
  `desktop-visible`; the failing run reached substantial `2e029*` progress but
  still ended `windows-device-problem-restart`, with the strict `30dd11*` cap
  visible.
- `r1448`: dynamic pre-progress cap with a softer slope, maximum
  1536/1536/768 and effective cap `512 + progressActualTbs / 2`, exit
  actual4096, post 256/256/128. Result: 2/3 `desktop-visible`. The r1446
  blank-blue failure disappeared, and one desktop row reached 11383 ms, but the
  remaining miss stopped at `sysprep-dialog-open` after hitting a dynamic
  `2e219*` cap of 871.
- `r1449`: r1448 plus disable-on-prelimit. Result: 0/3 `desktop-visible`, all
  `windows-device-problem-restart`. The full fallback is unsafe for this policy
  shape.

Added a default-off per-family recent-progress cap:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_HEADROOM
```

For each entry-PC call-limit range, this caps pre-progress calls at the call
count recorded when protected progress last executed plus the configured
headroom.

- `r1450`: r1448 plus recent-progress headroom 256. Result: 1/3
  `desktop-visible`; `2e219*` and `30dd18*` were capped around 256-258 calls,
  and two runs stopped at `sysprep-dialog-open`.

Added a default-off range-specific dynamic pre-progress cap:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_RANGES
```

This lets one old-quarantine family use a different
`headroom + progressActualTbs * num / den` cap from the global dynamic cap.
The rebuilt artifact after this change was JS 588320 bytes / Wasm 44130091
bytes.

- `r1451`: global dynamic cap changed to `headroom768 + progressActualTbs / 2`
  with maximum 1536/1536/768, exit actual4096, post 256/256/128. Result: 1/3
  `desktop-visible`; both misses stopped at `sysprep-dialog-open` after the
  dynamic `2e219*` cap reached about 1142-1149.
- `r1452`: global dynamic cap returned to `headroom512 + progressActualTbs / 2`,
  but `2e219*` used `headroom896 + progressActualTbs / 2`. Result: 2/3
  `desktop-visible`; the failure reached max5120 with 7292 actual TBs and then
  restarted through strict `30dd11*` post-progress pressure.
- `r1453`: r1452 plus post-progress `30dd11*` cap 4. Result: 1/3
  `desktop-visible`, 1/3 `windows-device-problem-restart`, 1/3 `unknown`.
  The restart run hit `30dd18*` post cap 256 and `30dd11*` post cap 4, while
  the non-restart runs hit dynamic `2e219*` caps around 1250. Relaxing
  `30dd11*` directly is unsafe.
- `r1454`: r1452 but removed post-progress `30dd18*` relaxation, so
  `30dd18*` falls back to its normal cap 6 after progress. Result: 2/3
  `desktop-visible`, 1/3 `sysprep-dialog-open`. This removed the restart mode,
  but the miss stayed pre-progress and hit dynamic `2e219*` cap 1271 plus
  `30dd18*` cap 887 before any `2e029*` target-store progress.

Added a default-off selector for the progress counter that grows dynamic
pre-progress caps:

```text
QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_RANGES
```

If unset, dynamic caps keep using the aggregate pre-progress actual-TB counter.
If set, only matching progress ranges add to the cap-growth counter. The
rebuilt artifact after this change was JS 588320 bytes / Wasm 44132395 bytes.

- `r1455`: r1454 plus cap-growth restricted to `2e029*` only. Result: 1/3
  `desktop-visible`; the misses stopped at `sysprep-dialog-open`, with
  `30dd18*` capped at 512 and `2e219*` capped at 896. Pure `2e029*` cap
  growth is too strict; the boot needs a controlled `2e04d*` bootstrap before
  `2e029*` appears.
- `r1456`: kept cap growth restricted to `2e029*`, but raised fixed bootstrap
  headroom to 640 globally and 1050 for `2e219*`. Result: 1/3
  `desktop-visible`, 1/3 `windows-device-problem-restart`, 1/3
  `windows-blank-blue`. The wider bootstrap reintroduced unsafe old-family
  work.
- `r1457`: intermediate bootstrap headroom, 576 globally and 960 for
  `2e219*`. Result: 1/3 `desktop-visible`, 1/3
  `windows-device-problem-restart`, 1/3 `sysprep-dialog-open`. The desktop row
  reached 11385 ms, but the policy is still unstable.
- `r1458`: removed `2e04b*` from the pre-progress phase while keeping it
  protected. Result: 1/3 `desktop-visible`, 2/3 `windows-blank-blue`. This is
  a regression; `2e04b*` must remain part of the pre-progress/protected phase.
- `r1459`: repeated the r1454 shape at repeat5 with the current default-off
  cap-progress implementation present but unset. Result: 4/5
  `desktop-visible`, 1/5 `sysprep-dialog-open`. Desktop rows were 15681,
  17128, 12799, and 11365 ms, and the last two desktop rows were
  after-interrupt-safe. This is the best recent max5120 stability signal, but
  the remaining no-`2e029*` old-family path can still stop at sysprep.
- `r1460`: r1459 shape plus a range-specific dynamic cap for `30dd18..19` with
  headroom 480. Result: 4/5 `desktop-visible`, 1/5 `windows-blank-blue`, but
  no after-interrupt-safe desktop rows. This is not an improvement over r1459.
- `r1461`: same as r1460 with `30dd18..19` headroom 500. Result: 3/5
  `desktop-visible`, 2/5 `windows-blank-blue`, again with no
  after-interrupt-safe desktop rows. A separate lower `30dd18..19`
  pre-progress dynamic cap is harmful.
- Added stats-only `entryPcCallLimit` progress telemetry and a compact
  measurement summary for future runs. The rebuilt artifact was JS 590338
  bytes / Wasm 44135418 bytes.
- `r1462`: repeated the r1459/r1454 shape at max5120 repeat5 with the new
  telemetry. Result: 2/5 `desktop-visible`, 1/5 `sysprep-dialog-open`, 1/5
  `windows-blank-blue`, and 1/5 `unknown`; no desktop row was
  after-interrupt-safe. The new stats show the failed paths still capped
  `2e219*` in pre-progress at 1268-1338 calls while aggregate progress actual
  TBs were only 745-885 and `callsAtLastProgress` was 2-3. The `unknown` run
  also capped `30dd18..19` at 884 calls with `callsAtLastProgress=0`. This is
  not a candidate, but it confirms that the aggregate dynamic cap admits
  old-family work with weak protected-progress adjacency.
- Added a default-off range-specific recent-progress headroom override:
  `QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_HEADROOM_RANGES`.
  It applies the existing `callsAtLastProgress + headroom` cap only to matching
  ranges. The rebuilt artifact after this hook was JS 590338 bytes / Wasm
  44137604 bytes.
- `r1463`: r1459/r1454 shape plus `2e219*` recent-progress headroom 1248,
  max5120 repeat3. Result: 1/3 `desktop-visible`, 2/3
  `windows-device-problem-restart`, and no after-interrupt-safe desktop row.
  The failures shifted away from `2e219*` and instead hit the strict
  pre-progress `30dd11*` cap at one call with `callsAtLastProgress=0`, then
  restarted. This rejects a single-family stale-`2e219*` throttle.
- Added a default-off recent-progress minimum-call gate:
  `QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_MIN_CALLS_RANGES`.
  It blocks matching entry-PC superblocks during pre-progress until the range
  has at least the configured number of calls recorded at the most recent
  protected-progress point. The rebuilt artifact after this hook was JS 590338
  bytes / Wasm 44141283 bytes.
- `r1464`: r1463 plus `30dd11*` recent-progress minimum 1, max5120 repeat3.
  Result: 3/3 `desktop-visible`; run 3 was after-interrupt-safe at 11335 ms.
  This is the first recent max5120 policy to beat the previous non-weak fastest
  comparison row, r1392 at 11353 ms. The run 3 telemetry confirms the intended
  guard: stale `30dd11*` superblocks were blocked with effective limit 0 and
  23934 raw skips, while `2e219*` capped at 1250 and `30dd18..19` capped at
  890 without causing restart. Repeat3 is promising but not sufficient for
  promotion.
- `r1465`: repeated the r1464 policy at max5120 repeat5. Result: 2/5
  `desktop-visible`, 1/5 `windows-device-problem-restart`, and 2/5
  `windows-blank-blue`; no desktop row was after-interrupt-safe. This rejects
  r1464 as a stable promotion. The repeat5 failure telemetry shows the
  coordinated guard is incomplete: blank-blue rows still have large pre-progress
  skip storms on `2e219*` and `2e1b41*`, with `2e1b41*` allowed 2 calls while
  `callsAtLastProgress=0`.
- `r1466`: r1464 plus `2e1b41*` recent-progress minimum 1, max5120 repeat3.
  Result: 2/3 `desktop-visible`, 1/3 `sysprep-dialog-open`, with no restart or
  blank-blue. This confirms the `2e1b41*` stale guard addresses the r1465
  blank-blue shape, but the remaining miss is back on the `2e219*` pre-progress
  cap path: `2e219*` capped at 1207 with `callsAtLastProgress=2`.
- `r1467`: kept the r1466 stale gates but lowered the `2e219*` range dynamic
  headroom from 896 to 832. Result: 1/3 `desktop-visible`, 1/3
  `windows-device-problem-restart`, and 1/3 `windows-blank-blue`. The restart
  row reached post-progress and then hit strict `30dd18..19` cap 6; the
  blank-blue row failed much earlier with only 366 pre-progress actual TBs.
  Lowering `2e219*` directly is too sharp.
- `r1468`: kept the r1466 stale gates and the `2e219*` range dynamic headroom
  896, but limited cap-growth source ranges to `2e04d*` and `2e029*` while
  leaving `2e04b*` in the pre-progress phase. Result: 3/3
  `desktop-visible` at 15712, 15668, and 17167 ms. Only run 2 was
  after-interrupt-safe; runs 1 and 3 transitioned before the input interrupt.
  No `entryPcCallLimit` reports appeared. This removes the immediate
  restart/blank/sysprep failures in repeat3, but it is slower than r1459/r1464
  and does not improve the fastest safe row.
- Added a default-off weighted cap-growth source table:
  `QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_WEIGHT_RANGES`.
  When unset, cap-growth accounting keeps the previous behavior. When set, it
  replaces the boolean cap-growth source selector with `range:num:den`
  weighted accounting so a range such as `2e04b*` can count as partial progress
  instead of all-or-nothing progress. The rebuilt artifact after this hook was
  JS 590338 bytes / Wasm 44144590 bytes.
- `r1469`: r1466 shape plus weighted cap-growth sources with `2e04d*` and
  `2e029*` at 1:1 and `2e04b*` at 1:4. Result: 3/3 `desktop-visible` at
  15720, 15733, and 12796 ms, but all three transitions occurred before the
  input interrupt. No `entryPcCallLimit` reports appeared. This is stable by
  display classification but not after-interrupt-safe.
- `r1470`: same weighted-source shape but `2e04b*` at 1:2. Result: 3/3
  `desktop-visible` at 12833, 12766, and 12815 ms; again all three
  transitions occurred before the input interrupt and no `entryPcCallLimit`
  reports appeared. This is much faster than r1468/r1469 but still not a valid
  safe promotion because it does not prove the input-driven transition.
- Added a default-off post-input initial superblock block:
  `QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_BLOCK_MS`. When set, superblock
  dispatch is disabled only for the configured number of milliseconds after a
  post-input boost activation. This is a diagnostic causality gate intended to
  let HID/xHCI/interrupt work run before the superblock fast path resumes. The
  rebuilt artifact after this hook was JS 591038 bytes / Wasm 44145509 bytes.
- `r1471`: r1470 plus post-input superblock block 1000 ms. Result: 3/3
  `desktop-visible` at 12814, 14204, and 12767 ms, but still 0/3
  after-interrupt-safe. It partially moved x86 interrupt delivery earlier in
  one run (10964 ms), but `targetHandled` remained later than the display
  transition at 18441-29065 ms.
- `r1472`: same with post-input block 4000 ms. Result: 3/3
  `desktop-visible` at 15688, 15666, and 12780 ms, still 0/3
  after-interrupt-safe. Two runs delayed HID poll to about 2 s, and
  `targetHandled` remained 28203-32160 ms. A blunt initial post-input block is
  not the right causality repair.
- Added a default-off post-input pre-interrupt superblock actual-TB quota:
  `QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ACTUAL_TBS`, with
  optional `QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_MAX_MS`.
  It snapshots a post-input epoch and the JS interrupt `targetHandled` counter;
  until `targetHandled` advances, superblock dispatch is disabled once the
  configured actual-TB quota is consumed. The rebuilt artifact after this hook
  was JS 592410 bytes / Wasm 44148259 bytes.
- `r1473`: r1470 plus post-input pre-interrupt actual-TB quota 512 and max
  window 45000 ms, max5120 repeat3. Result: 3/3 `desktop-visible` at 15684,
  14220, and 15668 ms, still 0/3 after-interrupt-safe. HID poll stayed fast at
  53-59 ms, but x86 interrupt delivery remained 18218-22736 ms and
  `targetHandled` remained 29077-32563 ms. The quota preserves HID better than
  the 4000 ms wall-clock block, but it does not make interrupt handling precede
  the display transition and it slows the r1470 12.8 s band.
- `r1474`: same pre-interrupt quota shape lowered to 128 actual TBs, max5120
  repeat3. Result: 3/3 `desktop-visible` at 14290, 14257, and 12845 ms, again
  0/3 after-interrupt-safe. HID poll stayed 23-63 ms, but x86 interrupt
  delivery remained 18527-21899 ms and `targetHandled` remained 29292-31900 ms.
  Lowering the total quota can recover one 12.8 s row, but it does not repair
  the input/interrupt causality.
- Added a default-off post-input pre-interrupt entry-PC call-limit table:
  `QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ENTRY_PC_CALL_LIMIT_RANGES`.
  It resets per post-input epoch and applies only while the JS interrupt
  `targetHandled` counter has not advanced. The rebuilt artifact after this
  hook was JS 592438 bytes / Wasm 44152754 bytes.
- `r1475`: r1470 plus a pre-interrupt limit-0 block for the old quarantine
  families (`30dd18..19`, `2e219*`, `2e1b3d*`, `2e1b41*`, `30dd11*`),
  max5120 repeat3. Result: 3/3 `desktop-visible` at 14262, 14262, and
  14207 ms, still 0/3 after-interrupt-safe. One run delayed HID to 1933 ms,
  but the other two kept HID at 57-59 ms. `entryPcCallLimit` telemetry did not
  fire at all, including raw `superblockExec` stats, so these old-family ranges
  are not the post-input pre-interrupt superblock path behind the proxy-risk
  transition.
- `r1476`: same hook but blocking only `2e04b*` pre-interrupt, max5120
  repeat3. Result: 3/3 `desktop-visible` at 12817, 12796, and 14232 ms, still
  0/3 after-interrupt-safe. HID stayed 27-56 ms, interrupt handling stayed
  28876-31288 ms, and `entryPcCallLimit` telemetry again did not fire. The
  fast before-interrupt band is therefore not explained by `2e04b*`
  superblock entries being admitted after input.
- `r1477`: r1470-equivalent control with first-transition screenshot capture
  enabled. Result: 3/3 `desktop-visible` at 12821, 14257, and 14278 ms, still
  before the old `targetHandled` interrupt marker. The captured first-diff
  screenshots were all classified as `desktop-visible`, `okSignal=true`, with
  the taskbar visible and centered dialog absent. The fast first display diff is
  therefore the real OK close / desktop transition, not false pixel noise.
- Added measurement validation based on the first xHCI runtime event-ring
  write/ack after the xHCI input event. The script now reports
  `transitionAfterXhciAck`, `transitionBeforeXhciAck`, `inputToXhciAck`, and
  `xhciAckToFirstDisplayDiff`.
- `r1478`: r1470-equivalent control with transition screenshots and xHCI-ack
  validation. Result: 3/3 `desktop-visible` at 12854, 12785, and 15653 ms. All
  three rows remain before the old `targetHandled` / x86 markers, but all three
  are after xHCI ack. The first xHCI ack arrived at 421, 402, and 1946 ms after
  input; first display diff followed 12433, 12383, and 13707 ms later. The
  transition screenshots were again `desktop-visible`, `okSignal=true`.
  Therefore the r1470 12.8 s band is input-transaction-safe at the xHCI
  event/ack level, while the older after-interrupt-safe marker is stricter than
  the practical click-to-desktop causality requirement.
- `r1479`: r1464-equivalent retest with xHCI-ack validation and transition
  screenshots. Result: only 1/3 `desktop-visible`; the other rows ended
  `windows-blank-blue` and `sysprep-dialog-open`. All three transitions were
  after xHCI ack and after the old interrupt markers. This rejects the older
  r1464 11335 ms strict row as a current stable baseline.
- `r1480`: r1470 shape with `2e04b*` cap-growth weight changed from 1:2 to 1:1.
  Result: 3/3 `desktop-visible` at 14696, 13477, and 13485 ms. All three were
  after xHCI ack and after the old interrupt markers, with HID 57-78 ms and
  xHCI ack 414-453 ms. This improves the old causality label but slows wall
  time versus r1478.
- `r1481`: r1478/r1470 fast path with `MEASURE_WORKER_SELF_TIMELINE_MS=500`,
  repeat1. Result: `desktop-visible`, transition 13508 ms, after xHCI ack and
  after the old interrupt marker. The diagnostic timeline is perturbing, but it
  shows the post-ack residual composition: over 13323 ms, 959 TCG entries, 33
  schedules, 30 host yields, 1918 timer runs, 535 timer-progress ticks, 28
  guest-timer-progress ticks, 7971 Wasm TB instantiates, and 1110.5 ms total
  Wasm instantiate time. Sample gaps were 328-1901 ms.
- `r1482`: r1478 fast path plus
  `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=2048`, repeat3. Result: 3/3
  `desktop-visible` at 12375, 12358, and 12349 ms. All rows were after xHCI ack
  and after the old interrupt markers. HID stayed 57-58 ms, xHCI ack 409-417
  ms, ack-to-display was 11932-11958 ms, and transition screenshots were all
  `desktop-visible`, `okSignal=true`.
- `r1483`: same shape with budget1024. Result: 3/3 `desktop-visible` but
  slower at 14651, 14608, and 14617 ms. Entries/timer runs increased to about
  8.4k-8.6k / 16.7k-17.2k, so the run is over-sliced.
- `r1484`: same shape with budget3072. Result: 2/3 `desktop-visible` at 12361
  and 12411 ms, plus one `unknown` row at 11268 ms. This is close to r1482 in
  speed but less stable.
- `r1485`: current source with
  `QEMU_WASM64_TCG_POST_XHCI_ACK_RUNTIME_TB_BUDGET=2048`, leaving the profile
  default post-input budget in place. Result: 3/3 `desktop-visible` at 12382,
  12340, and 14649 ms, all after xHCI ack and after the old interrupt markers.
  The intended `postXhciAckRuntimeTbBudgetActive` TCG counter was absent, so
  this is diagnostic rather than proof that the post-ack phase took over.
- `r1486`: added a runtimeWrites host-event refresh and tested pre-ack budget
  8192 plus post-xHCI-ack budget 2048. Result: 3/3 `desktop-visible` but
  14636, 14708, and 14662 ms. The extra host-event path fires, but the post-ack
  TCG budget counter is still absent and the run regresses to the 14.6 s band.
- `r1487`: current served build reconfirmation with the known best global
  `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=2048` and no post-ack override.
  Result: 3/3 `desktop-visible` at 12396, 12342, and 12348 ms, all after xHCI
  ack and after the old interrupt markers. This is the current reproducible
  xHCI-ack-safe / old-interrupt-safe performance reference.
- `r1488`: explicit post-xHCI-ack active flag implementation with pre-ack
  budget8192 / post-ack budget2048. Result: 3/3 `desktop-visible` at 14649,
  14613, and 12345 ms. The TCG counter is now visible:
  `postXhciAckRuntimeTbBudgetActive=4036/4297/3783`, last budget 2048, active
  flag true. This proves the phase contract can be observed, but two repeats
  regress to 14.6 s.
- `r1489`: same active-flag build with the post-ack env default-off and global
  post-input budget2048. Result: 3/3 `desktop-visible`, but 12368, 14615, and
  14632 ms. The post-ack counter remains null as intended, yet this build is
  not the stable fastest reference.
- The rejected post-ack budget hook was removed from QEMU source after r1489;
  only the measurement summary fields were kept. Restored served artifacts:
  JS 592438 bytes, Wasm 44152754 bytes, worker 31214 bytes after removing the
  final unused worker-side snapshot from that rejected hook.
- `r1490`: restored build with global post-input budget2048 and no post-ack
  override. Result: 3/3 `desktop-visible` at 12409, 12365, and 12362 ms, all
  after xHCI ack and after the old interrupt markers. This is the current
  restored served-build reproducible reference.
- `r1491-r1494`: after the final clean-worker sync, post-input budget was
  swept around the current point. All rows were `desktop-visible`, after xHCI
  ack, and after the old interrupt markers. Budget2048 was 14694, 14647, 12331
  ms; budget2304 was 12366, 14647, 12352 ms; budget2560 was 14636, 12332,
  12331 ms; budget2816 was 12414, 14631, 14658 ms. At that checkpoint the
  fastest single row was 12331 ms, and budget2560 had the best median/entry
  count, but every
  clean-worker budget in this sweep still has a 14.6 s slow repeat.

Decision update: hysteresis, post-progress caps, progress-scaled pre-progress
limits, range-specific dynamic caps, cap-progress source selection, and
pre-limit fallback are useful controller tools, but none of the tested policies
solves max5120. The remaining failure is no longer one static quota value. The
controller needs per-family phase state or a recent-progress admission rule:
`2e219*` and `30dd18*` should receive extra allowance only while they are
actively leading from `2e04d*` toward protected `2e029*` target-store progress,
while `30dd11*` needs a stricter restart guard rather than a simple
post-progress quota relaxation. The headroom256 recent-progress variant is too
local in time, pure `2e029*` cap growth is too narrow, fixed bootstrap headroom
alone trades under-admission for restart/blank-blue, and removing `2e04b*`
from the pre-progress phase is harmful. Lowering `30dd18..19` separately also
trades sysprep for blank-blue. r1462 narrows the next control surface further:
the old-family cap growth must be tied to progress causality or staged decay,
not to the aggregate pre-progress actual-TB counter alone. The next controller
should start from r1459's broader phase shape, keep post-progress `30dd18*`
strict, and add coordinated per-family admission or decay for the remaining
no-`2e029*` path. r1463 shows this coordination must include the `30dd11*`
restart guard as well as `2e219*`/`30dd18*`; otherwise reducing one stale
family just exposes another failure mode. r1464 is the first positive
coordinated result: `2e219*` stale trimming plus a stale-`30dd11*` block can
avoid the r1463 restart path and preserve desktop progress in repeat3, but
r1465 fails repeat5. The next coordinated guard needs to include `2e1b41*`
stale blocking as well; otherwise the failure shifts from restart to blank-blue
skip storms. r1466 removes that blank/restart shape in repeat3 but leaves the
original `2e219*` sysprep path, so the next policy should keep stale
`30dd11*`/`2e1b41*` blocking and tune the `2e219*` dynamic headroom only.
r1467 rejects that simple lower-headroom version; the next useful variant
should keep r1466's `2e219*` headroom 896 and change cap growth/decay timing
instead of just reducing the fixed allowance. r1468 shows that source-limiting
cap growth can stabilize repeat3, but removing `2e04b*` from cap growth makes
the transition slower and often before the input interrupt. The remaining
controller gap is therefore not just "which progress ranges count"; it needs
per-family phase state or staged decay that preserves after-interrupt-safe
timing while preventing stale old-family storms. r1469/r1470 narrow that
further: weighted `2e04b*` cap growth removes the immediate cap-limit storm and
can restore a 12.8 s desktop band, but the transition still happens before the
input interrupt. The controller now needs an input/progress causality guard or
post-progress validation path, not only a better old-family cap-growth scalar.
r1471/r1472 reject the simplest causality guard: blocking all superblock
dispatch for 1-4 s after input does not make the interrupt land before display
and can delay HID. The next useful direction is more specific than wall-clock
post-input blocking: detect the actual xHCI/interrupt transaction or cap only
the pre-interrupt old-family paths while preserving HID/interrupt service.
r1473/r1474 reject a similarly coarse total-superblock quota before interrupt
handling. The causal gate must be tied to the specific old-family paths or the
actual device/interrupt transaction, not to all post-input superblock actual
TBs.
r1475/r1476 further show that entry-PC caps around post-input superblock
dispatch do not catch the offending path for either old-family ranges or
`2e04b*`. The next causality probe should observe the actual xHCI/interrupt
transaction or scheduler/display transaction state directly instead of trying
to infer it from superblock entry PCs.

r1477/r1478 resolve that immediate causality question: the display transition is
not a proxy artifact, and it occurs after the xHCI event-ring ack. The old
`targetHandled` / x86 marker remains useful as a strict interrupt-progress
diagnostic, but it is over-strict for validating this OK-close display
transition. The next redesign step should use xHCI event/ack as the primary
input transaction marker, then focus on shortening the 12.8-15.6 s
ack-to-desktop residual rather than adding broader pre-interrupt superblock
blocks.

r1479/r1480 add the performance conclusion: current r1464 is not stable, and
making all rows after the old interrupt marker does not make them faster. The
useful target is not "force `targetHandled` before display"; it is reducing the
xHCI-ack-to-desktop residual while preserving the r1478 3/3 desktop-safe mix.
r1481 further shows that raw instantiate time is only about 1.1 s inside a
13.5 s transition. The remaining residual is dominated by many small TCG/timer
progress steps and the selected post-ack work mix, so the redesign target should
be execution granularity / admission / scheduler contract, not compile-cost
tuning alone.

r1482-r1531 show that this is an actionable control surface: global post-input
runtime budget 2048 gives a reproducible xHCI-ack-safe and after-interrupt-safe
12.35 s reference before the final worker cleanup, while 1024 is too small and
3072 loses stability. The source-level post-ack active flag can surface the
intended TCG counter, but the measured policy is slower and was removed from
served QEMU artifacts. The clean-worker budget-only sweep leaves a persistent
14.6 s slow row around 2048-2816, so budget tuning alone is not a stable
redesign path. Adding `QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=150` to
budget2560 in r1495 removes that slow row for the current worker, giving 3/3
desktop-visible, xHCI-safe, old-interrupt-safe rows at 12378-12393 ms. However,
r1497 repeats the same condition five times and shows only 3/5 rows in the
12.3-12.4 s band, with two 13.5 s rows. Raising the clamp to 200 ms in r1496
regresses to 13467-14673 ms, lowering it to 125 ms in r1498 regresses to 13.5 s
in 4/5 rows, and 175 ms in r1499 produces one `unknown` row plus a 16.9 s
desktop row. The useful band is narrow: HPET 150 ms is the best tested point
and avoids the old 14.6 s band, but it is not a repeat5-stable 12.3 s solution.
The best current default-off repeat5 median still misses G2 by about 4.35 s and
G5 by about 7.35 s, even after r1524's favorable all-fast repeat5; the strongest
repeat10 stability reference still has a 13.5 s tail. A later URL audit
corrects the interpretation of r1480-r1510: those rows carried several
`QEMU_WASM64_SUPERBLOCK_EXEC_*` policy parameters, but lacked the bare
`QEMU_WASM64_SUPERBLOCK_EXEC=1` enable flag, and their `wasmTb.superblockExec`
stats are null. r1500/r1501 are therefore not proof about live superblock
admission; they are same-base diagnostics around the non-superblock
post-input budget/HPET path. r1502 finds a narrow local runtime-budget
improvement at 2304 with ratio3/HPET150:
4/5 rows are fast and the worst row improves to 13507 ms. r1503 lowers the
budget to 2176 and regresses to 3/5 fast, so this is a local optimum rather than
a monotonic budget answer. r1504/r1505 keep the r1502 base and change only
post-input host-yield cadence; interval16 doubles schedule/yield cadence and
regresses to median 13517 ms with one `sysprep-dialog-open`, while interval64
reduces schedules but leaves valid desktop rows at 13476-14661 ms and one
invalid 10093 ms `unknown` row. r1506-r1509 add a default-off source hook that
records the HPET callback count at pointer-up HPET override start and can switch
to a late min-period after an env-selected callback limit. The hook is safe
default-off: r1506 repeat3 is 12376/12331/12373 ms, and r1509 default-off
repeat5 becomes the current best local reference at 12334/12354/13475 ms
best/median/worst. The opt-in gates still do not close the tail: late18/min250
has only 3/5 fast rows, and late19/min250 keeps one 13502 ms row. r1510 enables
exec trace on the r1509 base and stays safe at 14683/14678/14616 ms, confirming
the same hot PC families but adding trace overhead. r1511/r1512 explicitly add
`QEMU_WASM64_SUPERBLOCK_EXEC=1`; r1511 is a non-promotable 12382 ms
`sysprep-dialog-open` row, while r1512 is 3/3 desktop/xHCI/interrupt-safe but
slower at 13524/13468/13477 ms with `superblockExec.enabled=true` and 77-78
calls. At the r1510-r1514 checkpoint, the fastest practical non-superblock
baseline was r1509: post-input budget2304 + HPET150 + xHCI-ack-safe timing.
r1513/r1514 re-enable the older r1479 store-safe/load-MMU-only active
shape to test whether r1509's budget/HPET controls can make it safe. With
budget2304+HPET150, r1513 is 3/3 desktop OK but slows to 15797/16922/15752 ms
because active superblock is clipped to only 85 calls. Without the post-input
budget, r1514 runs deeply again at 3208-5120 calls / 5595-8343 actual TBs, but
only 1/3 rows are desktop OK and the OK row is 14615 ms. HPET150 does not repair
the r1479 active-superblock safety problem. r1515/r1516 then make the late HPET
callback-count gate stronger at callback 19 -> 500 ms. r1515 is the best
favorable repeat5 sample at 12435/12363/12357/12394/12358 ms, but the late gate
never fires. r1516 repeat10 is 10/10 desktop/xHCI/interrupt-safe and 9/10 fast,
but the single slow row is 13621 ms and is the only row where the 500 ms late
gate fired. r1517 removes the late opt-in again and improves the repeat10
reference to 10/10 desktop/xHCI/interrupt-safe, 9/10 fast, and best/median/worst
12330/12338.5/13468 ms. r1518/r1519 add a default-off scheduler recent-event
ring and show that HPET 12-13 callback rows can produce early non-OK diffs,
HPET 18 is the normal 12.3 s OK path, and HPET 20 correlates with 13.5 s tails.
r1520 confirms the ring is default-off (`traceLen=0`) and preserves the same
safe shape. r1521 then tests the obvious callback18 -> 500 ms control and
rejects it: 10/10 safe, but only 4/10 fast, median 13494 ms, worst 15758 ms.
r1522 adds a lighter per-`tcg_cpu_exec` run-PC trace and captures the first
specific late-tail work-selection signature: the 14.695 s row reaches HPET
delta 22 and then self-loops at `0x7df4495a1120` for 338 entries. r1523 targets
that page with URL-only short-PC/goto; it stays safe and reduces the local loop
when it appears, but the repeat10 still has two 13.5 s rows and only improves
to 12330/12359/13532 ms. r1524-r1526 then add a default-off HPET-delta
runtime-budget hook and test budget4096 from delta18 or delta20. Default-off
stays safe and all-fast in repeat5 at 12336/12353/12384 ms, but delta18 opt-in
is only 8/10 fast at 12331/12380.5/13514 ms, and delta20-only opt-in still
leaves two 13.5 s tails at 12332/12347.5/13545 ms. r1527-r1528 test a more
structural scheduler admission branch: re-enable no-guest-timer CPU skipping
only after HPET delta20, with heartbeat interval 16. It fires exactly on the
slow row in r1528 and records 677 CPU skips plus 42 heartbeats, but that row
still takes 13527 ms. r1529-r1531 then test a late HPET delta20 guest-timer
host-yield boundary. The corrected opt-in in r1531 fires once on a delta20 row,
but that row still takes 13544 ms and the repeat has only 6/9 fast desktop rows
plus one 10113 ms `unknown`. r1532-r1538 add a default-off sampled
semantic-boundary trace for normal, trace, and superblock TB exits. Full tracing
is too perturbing, but sampled tracing is usable: r1537 is 10/10
desktop/xHCI/interrupt-safe at 12350/12394/13564 ms. Its fast rows and 13.5 s
tails have nearly identical route, helper-class, transition, top-PC, and
top-edge mixes; the visible difference is late HPET phase dwell, with slow rows
continuing into deltas 19-20. r1538 increases sampling resolution to interval512
and remains 10/10 desktop/xHCI/interrupt-safe at 12334/12372.5/14662 ms. It
separates the late residual into multiple modes: a 14.6 s run dominated by the
HPET delta22 `0x7df4495a1120>0x7df4495a1120` loop, a 13.5 s run dominated by
late `0x7df4495b1120` and `0xfffff80030dd19c0`, and another 13.5 s run with a
diffuse HPET delta19-20 PC mix. The late HPET callback signal and the
`0x7df4495a1120` loop are therefore useful phase/work-selection correlates, not
standalone causality fixes. r1539 then targets the visible late-loop PCs with
URL-only short-PC/goto ranges for `0x7df4495a1000..0x7df4495a1fff`,
`0x7df4495b1000..0x7df4495b1fff`, and
`0xfffff80030dd1900..0xfffff80030dd19ff`; it remains safe but only reaches
12359/12426.5/13564 ms with four 13.5 s rows. r1540-r1547 then test the
obvious late-phase controls around that diagnosis. Late HPET min100 after delta18
is safe but worsens the distribution to 12351/12983/13552 ms. Broad post-input
same-TB budget16 improves density and median to 12332/12350/13623 ms, but still
leaves two tails. The new late HPET delta same-TB hook is default-off safe at
12366/12418/13514 ms, but when enabled from delta19 it regresses to
12368/13528/14657 ms because it fires mainly on rows that are already in the
slow late phase. Lowering the same hook to delta18 improves the median to
12391.5 ms but still leaves four 13.5 s tails at 12358/12391.5/13552 ms, so the
late gate is still less useful than broad same-TB16 and does not change the
fastest environment. r1545-r1547 add default-off same-TB per-PC diagnostics and
show the hook is inert when disabled. With broad same-TB16 plus corrected
unsigned PC stats, r1547 is 5/5 safe and fast at 12331/12334/12371 ms, but it is
diagnostic rather than a repeat10 stability proof. r1548 removes PC stats again
on the same artifact and stays 10/10 safe, but only 6/10 fast at
12349/12434.5/13539 ms, confirming broad same-TB16 itself is not a stable
promotion. The loop-density winners are
`0x7df4495b1120`, `0xfffff80030dd19c0`, `0x7df4494711e0`, and
`0x7df4495510e0`; late recent samples end around `0xfffff8002e2190b0` /
`0xfffff8002e219150` and adjacent kernel PCs. These PCs appear in fast rows too,
so they are execution-density targets, not unique tail discriminators.
r1549-r1597 close the late guest-timer/runtime-budget/run-PC/short-PC/virtual-clock
diagnostic branch. r1549 threshold18 /
slices32 is a favorable 10/10 all-fast sample at 12329/12348.5/12400 ms, but
the hook never arms. r1550 threshold1 / slices32 proves the hook can arm and
regresses to 12400/13512/13525 ms; r1551 repeats threshold18 / slices32 and
regresses to 12349/13480.5/13540 ms when the hook arms on the slow rows. Late
guest-timer drain is therefore not the missing work-mode fix. r1552 adds a
default-off self-timeline diagnostic at 12344/12417.5/13551 ms: slow rows keep
doing late TCG/timer/instantiate work after 11 s, but instantiate time accounts
for only tens of ms of the residual. r1553/r1554 then test late HPET-delta
runtime-budget shrink; budget1024 from delta19 is 10/10 safe and 9/10 fast at
12329/12366/13481 ms, while budget512 from delta20 falls to 7/10 fast at
12342/12383/13523 ms. The budget hook fires on the slow rows and still does not
rescue them. r1555 combines run-PC trace with the self-timeline diagnostic and is
10/10 safe but only 5/10 fast at 12345/12951.5/13558 ms. It shows the slow rows
carry roughly 1.7x the 11s+ TCG entries of fast rows, and that the 13s+ residual
splits between a visible `0x7df4495b1120` / `0xfffff80030dd19c0` loop mode and
diffuse kernel/user late work at HPET delta 19-20. r1556 targets both modes with
broad URL-only `SHORT_PC_RANGES` plus goto for the visible and diffuse pages. It
is 5/5 safe but still 4/5 fast at 12330/12359/13484 ms, with one 13.5 s tail
remaining despite heavy hits on `0x7ff88db7c000`, `0xfffff8002e04b000`,
`0xfffff8002e049000`, `0xfffff8002e20d000`, `0xfffff8002e12e000`, and
`0xfffff8002e1d6000`. r1557/r1558 add a default-off HPET-delta virtual-clock
scale-down hook and test 200000 ppm from delta19 and delta18. r1557 is 10/10
safe but only 8/10 fast at 12328/12356/13609 ms; the hook fires only on the two
slow delta20 rows and does not rescue them. r1558 fires on all five rows from
delta18 and still leaves a 13.5 s tail at 12352/12408/13553 ms. r1559 then
adds a low-overhead late-PC bucket diagnostic. It is not a practical run
because it is 9/10 desktop-safe with one `unknown` row and 12330/12382/13524 ms
for valid desktop rows, but it confirms the mode split without full run-PC trace:
fast rows stay at HPET delta18 with only 36-92 late samples, while slow rows
reach delta20 and split between a dominant `0x7df4495a1000` self-loop
(`0x7df4495a1000->0x7df4495a1000` 340 samples) and a diffuse kernel/user mix
led by `0xfffff8002e04b000`, `0xfffff8002e049000`, and
`0xfffff80030dd1000`. r1560 then combines those buckets with the broad r1556
short-PC/goto late-mode URL controls. The short-PC hook is active on every row
(about 129k-151k hits), but the run is only 5/10 fast at 12340/13490/13596 ms.
The slow rows still reach HPET delta20-21 and retain late self-loop families:
`0x7df4495b1000->0x7df4495b1000` 342 samples,
`0xfffff80030dd1000->0xfffff80030dd1000` 189,
`0x7ff885684000->0x7ff885684000` 131, and
`0xfffff736d91c7000->0xfffff736d91c7000` 77. r1561 adds a default-off PC-range
post-input same-TB loop budget override and gives those late self-loop pages
budget64. The override fires heavily (466078 range hits, with same-loop
iterations dominated by `0x7df4495b1120` and `0xfffff80030dd19c0` when loops
actually run), but the result regresses to 4/10 fast at 12337/13478/13512 ms.
r1562 then routes the same late pages through TCI instead of accelerating them.
It is safer than r1561 and ties the best non-trace xHCI-safe single row
(12328 ms), but the repeat10 is still only 6/10 fast at 12328/12369/13480 ms.
The force-TCI hook fires heavily on slow rows (516968 hits), yet the visible
self-loop families remain in the late buckets. r1563 carries the same force-TCI
treatment into TCI-internal `goto_tb` / `goto_ptr` transitions and is worse:
9/10 valid desktop/xHCI/interrupt-safe rows, one `sysprep-dialog-open`, zero
valid fast rows, and 13484/13533/14652 ms. Its valid rows accumulate 1933581
force-TCI hits and expose a stronger late self-loop mix, including
`0x7df4495b1000->0x7df4495b1000` at 997,
`0xfffff80030dd1000->0xfffff80030dd1000` at 366, and
`0x7df449461000->0x7df449461000` at 191. r1564-r1566 then add late-route buckets
to stop guessing from PC pages alone. r1564 is too perturbing because its stride
gate is inside JS: only 7/10 valid rows, 3 `unknown`, zero valid fast rows, and
13518/14633/15756 ms. r1565 moves the stride gate into C and is usable telemetry:
10/10 desktop/xHCI/interrupt-safe, 5/10 fast, with fast rows at
12330-12372 ms and slow rows at 13462-13504 ms. The slow half is dominated by
existing `wasm-instance` route samples (`36184`), especially
`wasm-instance|mixed-or-other` (`18987`) plus MMU helper-bearing TBs; TCI
inner/counter work is secondary (`12755` and `6138`). r1566 replaces the
detailed JS maps with coarse C route/helper counters and confirms the same split
with less perturbation: 10/10 safe, 8/10 fast, 12331/12347.5/13521 ms, with
692224 active route records across eight fast rows versus 1728512 across two
slow rows. The slow rows are again dominated by existing `wasm-instance`
(`991048`) and `wasm-instance|mixed-or-other` (`505258`), while TCI
inner/counter work remains secondary. r1567/r1568 then use that lower-overhead
route-volume signal as a controller trigger, and both scheduling directions are
negative. r1567 injects extra runtime exits after 262144 active records for
`wasm-instance|mixed-or-other`; it fires only on intended slow rows but falls to
4/10 fast at 12342/13481/13538 ms. r1568 raises the runtime TB budget to 65536
after the same high-volume signal; it falls to 2/10 fast at
12346/14068/16884 ms, with slow rows growing to 20979712 active route records
and reaching HPET delta26. r1569-r1571 then test route fallback rather than
cadence. The mixed-or-other target becomes a no-fire control after correction:
under the current `win10-worker-runtime-stable3` profile,
`QEMU_WASM64_FORCE_HELPER_WASM=1` makes helper-call TBs require Wasm, so r1570
ties one 12328 ms row but records zero `force-tci` and only 2/10 fast at
12328/13500/13607 ms. A min1/all-helper diagnostic proves the mechanism can
force reachable classes (`force-tci 460142`) but is slow at 14730 ms. r1571 then
targets reachable load-store-mmu-only TBs after 262144 active records; it fires
on slow rows (`force-tci|load-store-mmu-only 724262`) but regresses to 3/10 fast
at 12334/13504/18066 ms and stretches the worst row to HPET delta29. r1572 then
adds a C-side heavy-hitter diagnostic for `wasm-instance|mixed-or-other` TBs
that require Wasm. It is diagnostic-only and 2/10 fast at 12331/13492/14643 ms,
but it identifies the dominant slow work unit: `0x7df4495b1120` accounts for
573163 top records, far ahead of `0x7df4495510e0` at 61200. The leading unit is
`requiresWasm=true`, helper flags 15, with one load-MMU helper, one store-MMU
helper, seven other helpers, first helper kind load-MMU and last helper kind
store-MMU. Fast rows never cross the top-TB threshold. r1573 keeps this
diagnostic default-off and adds helper import-name decoding. It is still
diagnostic-only: all 10 rows are after-interrupt/xHCI-safe, 9/10 are
`desktop-visible`, and the all-row transition band is 11281/13524/14706 ms
(fastest valid desktop row 12354 ms). The dominant PC `0x7df4495b1120`
accounts for 947015 records across six rows with the exact helper signature
`helper_ldq_mmu+punpcklbw_xmm+punpckhbw_xmm+pshuflw_xmm+pshufhw_xmm+gvec_mul16+gvec_usadd8+packuswb_xmm+helper_stq_mmu`;
`0x7df4495510e0` has the same signature at 81600 records. The adjacent
`0x7df449461260`, `0x7df44946138b`, and `0x7df4494614c5` PCs split the same
load/compute/store vector sequence into nearby fragments. The residual is
therefore no longer just "high route volume" or a generic mixed helper-Wasm
bucket; it is an XMM/gvec vector sequence bracketed by qemu load/store MMU
helpers. r1574 then enables broad `QEMU_WASM64_INLINE_XMM_SIMD=1` plus
`QEMU_WASM64_INLINE_GVEC_OPS=1` on the same r1573 diagnostic base and widens
top-TB tracking to all helper classes. It is safe and 4/5 fast at
12330/12330/13508 ms, but the helper-name signature still appears because helper
names are registered before the inline lowering decision. r1575 removes
cstats/top-TB overhead and repeats broad inline XMM/GVEC as a clean performance
probe. It is 10/10 desktop/xHCI/interrupt-safe but only 5/10 fast at
12386/12989/14678 ms. r1576 then moves XMM helper inlining before helper
registration, removing unused XMM helper imports from the TB helper-name table.
The top signature drops to
`helper_ldq_mmu+gvec_mul16+gvec_usadd8+helper_stq_mmu`, proving the residual is
now down to the MMU load/store bracket plus gvec operations. The diagnostic
repeat5 is only 2/5 fast at 12359/13513/13579 ms. r1577 removes the diagnostics
and is better than r1575, including a new xHCI-safe single-row best of 12326 ms,
but still only 8/10 fast at 12326/12374/14674 ms. r1578 then adds an opt-in
no-fallback path for the observed desc `0x201` gvec SIMD helpers before helper
registration. It does not trap and the diagnostic repeat5 is all safe at
12334/12342/12394 ms, but top-TB does not arm because active route records stay
below the 262144 threshold. r1579 clean repeat10 brings the tail back:
10/10 desktop/xHCI/interrupt-safe, only 6/10 fast, and 12329/12436/13568 ms.
r1580 repeats the same no-fallback artifact with top-TB's active-record threshold
lowered to 32768 and flush interval 8192. It is diagnostic-only at 5/5 safe,
3/5 fast, and 12342/12407/13551 ms, but it gives the missing post-cleanup
signature. The slow rows are dominated by `0x7df4495b1120` and
`0x7df4495510e0`, both now `helper_ldq_mmu+helper_stq_mmu`; the former
`gvec_mul16+gvec_usadd8` names are gone. A smaller
`helper_ldq_mmu+gvec_usadd16+helper_stq_mmu` signature remains at
`0x7ff885684bea`, but it is not the dominant tail. r1581 adds
`QEMU_WASM64_QEMU_LDST_STATS=1` to the same low-threshold top-TB diagnostic.
It is 5/5 desktop/xHCI/interrupt-safe at 12587/12690/13697 ms. The qemu_ld/st
counters show 99.59-99.72% overall TLB-hit rate: load misses are only
38.0k-47.8k, store misses 5.5k-6.1k, while total qemu_ld/st operations are
12.3M-18.9M. The dominant top PC remains `0x7df4495b1120` with
`helper_ldq_mmu+helper_stq_mmu` / `load-store-mmu-only` metadata, reaching
195838-587520 active records. This means the residual is not mainly actual MMU
slow-helper calls; it is a hot TLB-hit qemu load/store work unit whose fallback
imports still describe the TB. r1582 narrows the same question to the exact
dominant PC with default-off `QEMU_WASM64_QEMU_LDST_PC_STATS=1` targeted at
`0x7df4495b1120` and global qemu_ld/st stats disabled. It is 5/5
desktop/xHCI/interrupt-safe but diagnostic-only at 13474/14563/15761 ms. The
exact PC alone executes 3.91M-5.08M qemu_ld/st operations per row; load misses
are only 233-237, store misses are 0, and the PC-scoped hit rate is
99.994-99.995%. This confirms the remaining hot signature is millions of
TLB-hit qemu load/store fast-path operations inside a work unit, not MMU
slow-helper miss traffic. r1583 extends top-TB telemetry with the static TB
shape and reruns the same target. It is 3/3 desktop/xHCI/interrupt-safe but
diagnostic-only at 14528/14563/14596 ms. The static shape for
`0x7df4495b1120` is `wasmSize=4913`, `qemuLdCount=4`, `qemuStCount=2`, and
`qemuLdSizeMask=qemuStSizeMask=8`, with the same
`helper_ldq_mmu+helper_stq_mmu` signature. Thus the current residual is a
six-operation qword qemu_ld/st TB whose TLB-hit path is executed millions of
times, not a broad helper zoo or a slow-helper miss problem. The next concrete
redesign question is whether the emitted qemu_ld/st fast-path sequence,
per-operation TLB lookup, and per-operation checkpoint/block-index work can be
compressed or reused across that 4-load/2-store qword group. r1584 adds general
top-TB qemu_ld/st sequence telemetry and is 3/3 safe at 14603/14611/14762 ms,
but the target PC does not always remain in the top-TB map. r1585 therefore
moves the target static shape/sequence into `wasmTb.qemuLdstPc` and captures
the exact sequence independent of top-TB flush timing. It is 2/2 safe but
diagnostic-only at 21360/22498 ms. The sequence is stable:
`ldq addrReg2+0`, `ldq addrReg2+8`, `ldq addrReg6+0`, `ldq addrReg6+8`,
`stq addrReg4+0`, `stq addrReg4+8`; `wasmSize=4795`, `qemuLdCount=4`,
`qemuStCount=2`, and both size masks are 8. This identifies the next concrete
implementation target as adjacent qword-pair handling for the existing
`qemu_ld2` / `qemu_st2` lowering shape: reuse or coalesce TLB-hit lookup and
checkpoint/block-index work for each 0/8 pair, while retaining the existing
per-operation helper fallback on misses or page-crossing cases.
r1586 implements that adjacent-qword pair-fast idea as a global opt-in, but the
smoke hung in run 1 and wrote no result file, so it is a failed safety smoke
rather than a performance row. r1587 narrows pair-fast to the target PC and uses
two conventional 64-bit helper calls for miss fallback instead of a 128-bit
helper fallback. It completes repeat1 without a hang and reaches an
after-HID/interrupt/x86-interrupt/xHCI-ack transition at 13411 ms, but the stored
display classifier is `unknown` and manual screenshot review shows the Sysprep
dialog still open. The measurement classifier now has a centered title-bar
heuristic so future repeats classify this state as `sysprep-dialog-open`.
r1588 fixes the likely semantic bug by preserving the original guest address in
a local before qemu_ld2 pair-fast miss fallback writes `datalo`, covering the
observed `datalo == addr` overlap. That restores desktop safety but does not
improve the practical path: repeat1 reached `desktop-visible` at 22725 ms, and
repeat3 was 3/3 `desktop-visible`, after-interrupt-safe, and xHCI-ack-safe at
15726/15735/16930 ms. The target PC still reports the 4-load/2-store qword
sequence, 3.905M qemu_ld/st operations per row, only 236-237 load misses, zero
store misses, and a 99.9939% combined qemu_ld/st hit rate. Pair-fast needs a
lower-overhead hit-path or a broader work-unit reshape before it can be a
practical redesign. r1589 removes the qemu_ld/st PC stats and top-TB
diagnostics and tests target-PC pair-fast on the r1579 practical base. It is
still not promotable: only 4/5 `desktop-visible`, xHCI/interrupt-safe desktop
rows at 13509/13595/13667 ms, and one `sysprep-dialog-open` row at 12421 ms.
r1590 adds default-off split flags
`QEMU_WASM64_QEMU_LDST_PAIR_FAST_LD` and
`QEMU_WASM64_QEMU_LDST_PAIR_FAST_ST` to isolate load-pair and store-pair
effects. LD-only is 3/3 safe but 13503/13538/14703 ms; ST-only is 3/3 safe but
13495/13510/14597 ms. Neither half improves the practical path, and enabling
both is less safe than either half alone. r1591 verifies the split-flag artifact
with pair-fast unset, but this artifact family is not a clean performance
baseline: 2/3 desktop-safe at 24542/25660 ms with one `sysprep-dialog-open` row
at 23632 ms. Use r1591 only as default-off smoke for the split flags. The
pair-fast branch is now a negative result for local adjacent-qword substitution;
the next redesign needs a lower-overhead generated work-unit shape rather than
this pair-level TLB lookup sharing. r1592 gates qemu_ld/st shape collection and
op-count collection so those diagnostics no longer run during default-off
codegen, while preserving the helper-call TB flag used by helper-boundary
routing. That does not rescue the current source artifact: default-off smoke is
still only 2/3 desktop-safe at 23067/23118 ms with one `sysprep-dialog-open`
row at 23161 ms. r1593 restores the known r1578/r1579/r1581 clean artifact from
backup and reruns the same URL shape. It is 3/3 desktop/xHCI/interrupt-safe at
13462/13470/14585 ms. This proves the r1592 23 s regression is current-source
artifact specific rather than a measurement/server issue. r1594 returns to
current source after gating qemu_ld/st shape collection, op-count collection,
helper-boundary flag tracking, and the auto-short load-first-mixed import scan
so they are inactive unless their diagnostics request them. It recovers desktop
safety, but remains a 21-24.8 s regression: 3/3 desktop/xHCI/interrupt-safe at
21003/23515/24779 ms. The best row is +13003 ms over G2, +16003 ms over G5,
7.65x native, and +15509 ms over the 2x-native target. r1595 disables only
`INLINE_GVEC_NO_FALLBACK` on the same current artifact and remains slow at
21786 ms. r1596 disables all XMM/GVEC inline flags and remains slow at
20654 ms. The current-source regression is therefore not caused by the SIMD
inline/no-fallback path. r1597 re-enables target-PC pair-fast after the r1594
gating fixes, but the repeat is still not promotable: one
`sysprep-dialog-open` row at 13585 ms and only two desktop rows at
19265/20485 ms. Pair-fast no longer restores the r1589 13.5 s practical band on
the current source. File mtimes narrow the r1579-clean to r1597 current-source
delta to `tcg/wasm64.c`, `tcg/wasm64.h`, and
`tcg/wasm64/tcg-target.c.inc`, so the next cleanup should remove or compile-gate
the post-r1579 diagnostic/pair-fast source surface until a real work-unit
redesign beats the clean artifact. r1598 tested the direct cleanup hypothesis:
make the qemu_ld2/qemu_st2 128-bit-to-two-qword direct lower opt-in and fall
back to ld16/st16 helpers when no qemu_ld/st diagnostic or pair-fast flag is
active. That candidate produced no JSON and was still running after more than 4
minutes, so it is a failed no-result smoke and the patch was removed. The
regression is therefore not solved by simply returning i128 MMU operations to
ld16/st16 helpers. Next cleanup should target the remaining always-present TB
metadata/import-name surface or compare generated TB/module shape against the
clean artifact more directly. r1599 tests one slice of that surface by avoiding
helper-name string decode in `instantiate_wasm()` unless helper-call stats or
translation-unit stats are enabled. It is safe but not useful:
23194/23662/25815 ms, all `desktop-visible`, with module/instance totals still
in the same 1.9-2.4 s band as r1594. The patch was removed. The remaining
regression is therefore not explained by instantiate-time helper-name
`UTF8ToString()` alone. Keep the served directory on the clean r1579-family
artifact for baseline comparisons.

r1600/r1602 enabled `QEMU_WASM64_TRANSLATION_UNIT_STATS=1` on the clean
r1579-family artifact, and r1601 enabled the same diagnostic on the current
r1594-source artifact. All three rows were desktop/xHCI/interrupt-safe, but the
diagnostic itself is too perturbing for performance comparison: clean moved from
the r1593 13.5s class to 28134 ms and 21791 ms, while current was 20748 ms. The
shape data still rejects the simple "current creates more translation units"
hypothesis: current had 9316 units, 9036 helper TBs, 23375 helper imports, and
1908 ms module+instance total, versus clean 10300-10760 units, 10016-10398
helper TBs, 25903-26698 helper imports, and 2025-2457 ms module+instance total.
Top helpers remained the same MMU/cc family (`helper_ldul_mmu`,
`helper_ldq_mmu`, `helper_stl_mmu`, `helper_stq_mmu`, `cc_compute_c`,
`cc_compute_all`). TU stats should therefore remain diagnostic-only. The
current-source no-stats regression is more likely in always-present post-r1579
TCG source/runtime surface or emitted JS/Wasm hot-path shape than in raw
translation-unit/helper-import count.

r1603/r1604 compile-gated the TB helper-import name array: names are now written
only when helper stats, translation-unit stats, trace/superblock diagnostics,
late-route diagnostics, same-TB PC stats, or auto-short load-first-mixed codegen
needs them. The build passed and the current-source default-off artifact
improved materially: r1603 was 15831 ms, and r1604 repeat3 was
16001/19476/17120 ms, all desktop/xHCI/interrupt-safe. This is still slower
than the clean r1579-family artifact and the r1577 practical best, so it does
not update the fastest environment. It does show that always-present helper-name
metadata was a major part of the post-r1579 source regression, while the
remaining gap likely comes from other always-present TB header/runtime metadata
or emitted hot-path shape rather than helper-name decoding alone.

r1605/r1606 tested the next small default-off hot-path cleanup: omit the
browser same-TB loop fast-path compare/load block inside generated `goto` unless
same-TB loop budget or same-TB PC stats flags are present. The candidate
preserved budget-0 behavior by falling through to the normal `ctx.tb_ptr` store
and return. It improved fast rows (r1605 14773 ms; r1606 repeat3
14785/19534/11353 ms), but r1606 run3 finished `sysprep-dialog-open` despite
the transition timing. Treat this as unsafe and not promotable. The same-TB
emit gate was reverted. The negative result is still useful: same-TB loop code
shape affects wall time, but it is part of the current outer-loop timing/safety
contract and cannot simply be removed default-off.

r1607/r1608 kept the helper-import-name gating and added a safe
`instantiate_wasm()` default import-loop fastpath: when helper-call stats and
translation-unit stats are both off, helper imports bind directly to the Wasm
table target without helper-name string allocation/decoding. r1607 was 14809 ms;
r1608 repeat3 was 13611/13666/14767 ms, all desktop/xHCI/interrupt-safe.
Module+instance accounting dropped to 1229.7/1256.8/1332.8 ms in r1608, versus
r1604's 1494.6/1760.7/1560.1 ms and r1594's 2150.8/2341.7/2405.7 ms. This
brings the current source close to the clean r1593 family
(13462/14585/13470 ms), but it still does not beat the all-up practical best,
r1577 run 6 at 12326 ms. Keep both the helper-import-name gating and
instantiate fastpath as source cleanups; they recover most of the post-r1579
current-source regression without changing the fastest environment.

r1609 compile-gated the already-rejected qemu_ld/st PC-stats and pair-fast
diagnostic/prototype code out of the default build to test whether the remaining
current-source artifact surface was the cause. Static surface improved: the
current build shrank from r1608's JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`0c2519420fa217aecc4709d9ace4d3a9382d5f7dd462f1b3950da38ebd0f5968` to JS
`cdfbe9a97e9e93488da7dd2ff5534d23228963d93860b7c60f4fcaaa9753f24e` / Wasm
`d8ec5484202a7586dab4d2623c7d8eb963d3b94135cd2b2c2ad7faab144cb2ac`, and its
Wasm import/export names matched clean r1593. The runtime result rejects it:
r1609 repeat3 was 14741/19300/13478 ms, with only one `desktop-visible` row and
two `sysprep-dialog-open` rows despite after-HID/interrupt/xHCI timing. The
patch was reverted and the build restored to r1608. This means the residual is
not fixed by deleting the qemu_ld/st PC-stats/pair-fast artifact surface; keep
the r1608 helper-name/import-loop cleanup, and continue toward a real generated
work-unit shape change.

r1610 tested one such generated qemu_ld/st shape change under opt-in
`QEMU_WASM64_QEMU_LDST_NO_MISS_REWIND_BLOCKS=1`: omit the miss-helper rewind
block and miss-return checkpoint after the TLB-hit fast path. The candidate
built as JS
`5fe01ba102d193395287d0d78a619544e62a20b03c0702d268911797d00687ed` / Wasm
`d3efb9d36e5982671c7673b6408ec268b57b6e529a5edd511a78e8c0c708e745`, but the
repeat1 smoke failed immediately with `runtime failed: []` before producing a
measurement JSON. The patch was reverted, the build restored to r1608, and the
served directory restored to the clean r1579-family artifact. This rejects
simply dropping the qemu_ld/st miss rewind/checkpoint block: even on a
TLB-hit-heavy path it is part of the current helper-miss correctness contract.

r1611 tested a smaller qemu_ld generated-shape reduction under opt-in
`QEMU_WASM64_QEMU_LD_DIRECT_GLOBAL=1`: write the qemu_ld hit/miss result
directly to the guest register global instead of staging through
`TMP64_LOCAL_0` and then doing a separate local-get/global-set. The candidate
built as JS
`25cf63215d3b994ef7ea4f40d4619c531750d7eaf14c87ce134953a6760d9f17` / Wasm
`3d96e93a16feb76cddef197d9f0c142c8ae0db5342d93ea44099b4325d350673`, but the
repeat1 smoke failed immediately with `runtime failed: []` before producing a
measurement JSON. The patch was reverted, the build restored to r1608, and the
served directory restored to the clean r1579-family artifact. This rejects
treating the qemu_ld local-to-global staging as disposable overhead; it appears
entangled with the current TB resume/helper state contract.

r1612 made no source change and tried to run the current r1608 artifact with the
r1583 top-TB + qemu_ld/st PC diagnostic URL, to see whether the current
`qemuLdstSig` field could expose the exact 4-load/2-store signature for
`0x7df4495b1120`. It failed immediately with `runtime failed: []` before
producing a measurement JSON. The served directory was restored to the clean
r1579-family artifact. This means the full late-route top-TB/helper-name/inline
SIMD/qemu_ldst PC diagnostic stack is no longer a usable next observer on the
current artifact; the next observation should be a narrower single-purpose TB
dump or offline generated-TB inspection rather than stacking more runtime stats.

r1613 uses that narrower observer without changing source: temporarily serve
the current r1608 artifact, keep the r1577/r1579-style inline
XMM/GVEC/no-fallback URL policy, and enable only
`QEMU_WASM64_QEMU_LDST_PC_STATS=1` for `0x7df4495b1120`. The run completed as
`desktop-visible` and after-HID/interrupt/x86-interrupt/xHCI-safe, but it is
diagnostic-only at 21606 ms. It exposes the current detailed `qemuLdstSig`
that r1612 could not collect: `shapePc=0x7df4495b1120`, `wasmSize=4923` with
the PC-only stat increments present, `qemuLdCount=4`, `qemuStCount=2`,
`qemuLdSizeMask=qemuStSizeMask=8`, and no signature truncation. Runtime
counters were `ldHit=2601412`, `ldMiss=236`, `stHit=1300824`, `stMiss=0`
(3902472 total qemu_ld/st operations, 99.99395% hit rate). The six qword
operations are: two loads from addr reg 2 at offsets 0 and 8, two loads from
addr reg 6 at offsets 0 and 8, then two stores from addr reg 4 at offsets 0 and
8 using aux regs 2 and 3. This confirms the residual target as a compact
TLB-hit qemu_ld/st work unit rather than a helper-miss problem. The served
directory was restored to the clean r1579-family artifact after the run.

r1614 then tests whether translating only that exact PC as a one-instruction
TB is a viable treatment rather than only an observer. It keeps the clean
r1579-family served artifact, enables
`QEMU_WASM64_TCG_SHORT_PC_RANGES=0x7df4495b1120..0x7df4495b1120`,
`QEMU_WASM64_TCG_SHORT_PC_MAX_INSNS=1`, and
`QEMU_WASM64_TCG_SHORT_PC_NO_GOTO=1`, and leaves the same PC-scoped
qemu_ld/st stats on to preserve shape visibility. Repeat1 failed immediately
with `runtime failed: []` before a measurement JSON was written. Treat this as
a no-result safety rejection for splitting the dominant qemu_ld/st target down
to max1 under the current URL policy. It does not change the fastest
environment and reinforces that the next treatment should preserve the TB
resume/helper contract while reducing the 4-load/2-store TLB-hit sequence
itself, rather than forcing this PC into a singleton TB.

r1615 tests one smaller generated-shape cleanup inside the already-negative
target-PC pair-fast path. The opt-in change writes pair-fast qword load hits
directly to the destination globals instead of staging each hit through
`TMP64_LOCAL_0` and a local-get/global-set pair; it leaves the pair-fast miss
fallback and all block/resume checkpoints intact. The r1615 build was JS
`a9615f76b84fbd6d258397e140ce3a0a7daf13bfc6463be662aa25c727fc9080` and Wasm
`d40b656c63d080cffb738f92f3310a7c37f44ee03cab2f361072100f62829f86`, but the
target-PC pair-fast + direct-global repeat1 failed immediately with
`runtime failed: []` before writing a measurement JSON. The patch was removed,
the build directory was rebuilt back to the r1608 hashes, and the served
directory was restored to the clean r1579-family artifact. This closes the
cheap local-roundtrip hypothesis for the pair-fast branch: the failure is not
just the extra local staging on pair-fast load hits.

r1616/r1617 attempt the next lower-perturbation observer: an exact-PC
generated-TB op-sequence diagnostic. r1616 adds default-off
`QEMU_WASM64_TCG_PC_OP_STATS` for `0x7df4495b1120`, records only that TB's TCG
op histogram and first 192 op names into `wasmTb.pcOpStats`, and avoids global
op stats or runtime top-TB stacks. The build was JS
`063246c4ce1885f290a8b01c4934f67ee4a28ab85cf486bdecbcd164c5a29557` / Wasm
`7a20eba7870f8ed4f00308e1c6355a00eaf0831c4d5246c630bd7e70a1e06a61`, but the
target-PC diagnostic run failed immediately with `runtime failed: []` before
writing JSON. r1617 fixed the obvious wasm64 `DEC_PTR` omission when decoding
C op-name pointers in EM_JS, producing JS
`f24718f2b86ed46a97f88cc834fff9a28dde66aa828d3a1de8c8fcb80da3948f` / Wasm
`a0c39a86ddc49696dc4eebd1124b1d9050789178cafda3f57a880c8a3341e099`, but both
the target-PC diagnostic run and a default-off smoke failed immediately with
`runtime failed: []`. The patch was removed, the build directory was rebuilt
back to the r1608 hashes, and the served directory was restored to the clean
r1579-family artifact. Treat this as a no-result rejection of adding new EM_JS
codegen callbacks in `tcg-target.c.inc`; the needed offline/generated-TB
inspection should use an existing sync surface or an out-of-process dump rather
than expanding the hot artifact's JS callback surface.

r1618 tests the lower-risk observer variant after that EM_JS rejection: reuse
the existing `QEMU_WASM64_TCG_OP_STATS` infrastructure, but let its
enable/interval/max-dumps path read URL-provided JS env through the already
existing `wasm64_get_js_int_env()` / `wasm64_get_js_uint32_env()` helpers. The
candidate built as JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`f0d1e05fcb7a18c992c1225399656361f8c30eedb8aee26adf5f25eda2dc869a`. The
op-stats URL-env repeat1 (`interval=500000`, `max_dumps=2`) failed immediately
with `runtime failed: []` before writing JSON, and a default-off smoke of the
same artifact failed the same way. The r1618 patch was removed; the current
rebuilt build-dir artifact after removal is JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`d617fb3d64f2bdc9cd259e9ae4d1422e68b7ac64c8d21c36a3bc2e79245502ee`, and the
served directory is back on the clean r1579-family artifact. This also rejects
touching the existing op-stats enable path inside the browser artifact; the
next generated-TB inspection should stay outside the runtime artifact or reuse
an already-proven non-perturbing telemetry surface.

r1619 tries that second option directly: extend only the already-working
`qemuLdstPc` sync surface with a `wasmPtr` argument plus opt-in
`QEMU_WASM64_QEMU_LDST_PC_STATS_WASM_BYTES=1` serialization, so the exact
target TB's generated Wasm bytes could be disassembled outside the runtime.
The candidate built as JS
`4f18f94f5cb81e732ac920ff8e1f1a89afe718b10ea3d1589900260749ab3fae` / Wasm
`043bb78bceeab82fed9bad9e3e13a69331639905a22057217a0f03571108a1d8`, but a
default-off smoke failed immediately with `runtime failed: []` before writing
JSON. The bytes-on diagnostic was therefore not run. The r1619 patch was
removed; the current rebuilt build-dir artifact is back to JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`d617fb3d64f2bdc9cd259e9ae4d1422e68b7ac64c8d21c36a3bc2e79245502ee`, and the
served directory is again the clean r1579-family artifact. This means even
changing the proven `qemuLdstPc` callback signature is not safe on the current
browser artifact; the next generated-TB inspection must be fully outside the
runtime artifact or limited to fields already present in the working
r1613-style payload.

r1620 performs that outside-runtime inspection. Added
`scripts/qemu-wasm64/analyze-qemu-ldst-workunit.mjs` and generated
`measurements/qemu-wasm64/2026-05-25/qemu-ldst-workunit-analysis-r1620.{json,md}`
from existing `qemuLdstPc` measurement JSON. The representative model is the
current-source, low-perturbation r1613 exact-PC row: `0x7df4495b1120`,
`wasmSize=4923`, estimated 650412 TB executions in the transition, 3902472
qemu_ld/st operations, 236 load misses, zero store misses, and an any-miss
upper bound of 0.03628% per TB execution. The six-operation signature remains:
two qword loads from addr reg 2 at offsets 0/8, two qword loads from addr reg 6
at offsets 0/8, then two qword stores from addr reg 4 at offsets 0/8. The model
separates the rejected pair-fast shape from the next viable work-unit contract:
current per-qword lowering has six TLB probes, six hit branches, six miss
branches, six block-index updates, and six helper fallback sites; pair-fast
reduced probes and branches to three but kept six in-TB helper fallback sites.
The next redesign candidate should therefore be a pre-side-effect all-hit guard
for the three adjacent qword pairs, with fallback to the original TB before any
guest-visible side effect on miss/invalidation/page-crossing/unwind cases, and
a normal-TB-equivalent return boundary on the grouped hit path. That is a
different contract from local pair-fast substitution.

r1621 checks whether that contract can be prototyped by extending the existing
pair-fast path and records the result in
`measurements/qemu-wasm64/2026-05-25/qemu-ldst-allhit-guard-feasibility-r1621.{json,md}`.
No source or served artifact was changed. The source-level conclusion is that
`tcg_wasm_out_qemu_ld2_pair_fast()` and `tcg_wasm_out_qemu_st2_pair_fast()` are
local adjacent-pair transforms, not full-work-unit guards: the load path writes
guest result globals before later pairs can be checked, the store path performs
direct memory stores before its miss fallback, both paths advance `BLOCK_IDX`,
and both keep per-qword helper fallback inside the generated TB. The outer
`tcg_qemu_tb_exec()` contract also distinguishes pre-call force-TCI routing from
`WASM64_TB_RESUME_CURRENT` partial resume; unchanged-TB resume continues without
resetting `ctx.do_init`, so it is not an original-TB restart path. Therefore a
pair-fast-only r1621 prototype would be a narrower local experiment and was not
built. A true candidate needs a full-pattern TCG/codegen pre-scan or an exact-PC
fast clone/template that emits all three adjacent-pair TLB probes before the
first guest-visible load/store side effect, plus a one-shot original-TB/TCI
fallback route on any guard miss.

r1622 built that full-pattern idea as a scoped default-off prototype: an exact
target pre-scan, three adjacent-pair TLB probes before the first load/store side
effect, and a one-shot `ctx.do_init` sentinel so a guard miss could return
`WASM64_TB_RESUME_CURRENT` and let the outer loop run the same TB through
TCI/original fallback once. The candidate built as JS
`3848885f6d392ce8d1d8e42ebc7942488e51254ffbe7c27f5b00cd4ca90fe727` / Wasm
`bb39eaa3890b28d0f596f68a6a4666ec281d68cdf4202d7c58a8849530332206`, but the
default-off code-control smoke failed immediately with `runtime failed: []`
before a measurement JSON was written. The r1622 patch was removed; `rg` found
no remaining all-hit/sentinel references, `git diff --check` passed for the
three touched TCG files, the build directory rebuilt to JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`d617fb3d64f2bdc9cd259e9ae4d1422e68b7ac64c8d21c36a3bc2e79245502ee`, and the
served directory was restored to the clean r1579-family artifact. r1622 is
therefore a no-result rejection of putting the full pre-scan/sentinel path
directly into the hot artifact; the next attempt should split risk by proving
the one-shot fallback sentinel alone, or by generating a source-only/static
pre-scan dump outside the runtime artifact before another executable all-hit
guard.

r1623 performs that sentinel-only isolation. It adds only
`WASM64_TB_RESTART_TCI_DO_INIT=2` plus an outer-loop branch that would rerun the
current TB through TCI when generated code returns `WASM64_TB_RESUME_CURRENT`
with that sentinel in `ctx.do_init`; it does not change qemu_ld/st lowering,
pre-scan, or generated-code emission. The sentinel build passed as JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`1d4bd9141882d791345a747b9d8709db5eb7c578cfdcaa7e784482d2f0ccc85e`.
However, the non-diagnostic current-source control regressed to
`sysprep-dialog-open` at 11329 ms, while the paired no-sentinel build on the
same URL completed `desktop-visible` at 13590 ms. The exact r1613-style
qemu_ld/st PC diagnostic URL did complete with the sentinel build at 22683 ms
and preserved the target shape (`wasmSize=4923`, 2601411 load hits, 237 load
misses, 1300824 store hits, zero store misses), but that is weaker evidence
than the paired non-diagnostic failure. The r1623 sentinel patch was removed,
the build returned to JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` / Wasm
`d617fb3d64f2bdc9cd259e9ae4d1422e68b7ac64c8d21c36a3bc2e79245502ee`, and the
served directory was restored to the clean r1579-family artifact. This rejects
keeping even the executable fallback sentinel in the hot artifact before a
source-only/static pre-scan or out-of-runtime exact-template plan is available.

r1624 adds that source-only exact-template plan without changing source or the
served artifact. Added `scripts/qemu-wasm64/plan-qemu-ldst-exact-template.mjs`
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-ldst-exact-template-source-plan-r1624.{json,md}`
from r1620 and r1623. The script verifies that the memory envelope is stable and
template-shaped: exact PC `0x7df4495b1120`, six qword memory operations
(`ld2 R2`, `ld2 R6`, `st2 R4`), 99.99348% aggregate TLB-hit rate, 0 store
misses, and a selected current-source any-miss upper bound of 0.03628% per TB
execution. It also verifies that no executable all-hit/sentinel prototype code
remains active in `tcg/wasm64.h`, `tcg/wasm64.c`, or
`tcg/wasm64/tcg-target.c.inc`. The important result is the boundary:
`memoryEnvelopeReady=true` but `runnableFastCloneReady=false`. `qemuLdstPc`
records only the memory envelope; the complete non-memory TCG op/control-flow
sequence for the TB is still missing, and r1623 rejected the `ctx.do_init`
sentinel fallback. Therefore the next artifact should extract the non-memory
op/control-flow sequence or generate an out-of-runtime exact-template plan, not
another executable qemu_ld/st fast path using pair-fast-local fallback or
restart sentinel fallback.

r1625 extracts the measurable body envelope from existing artifacts without
changing source or the served artifact. Added
`scripts/qemu-wasm64/extract-qemu-ldst-body-envelope.mjs` and generated
`measurements/qemu-wasm64/2026-05-25/qemu-ldst-body-envelope-r1625.{json,md}`
from r1573 helper-name telemetry, r1583 top-TB/qemu_ldst shape telemetry, r1522
run-PC trace, and the r1624 template plan. The status is
`body_envelope_ready_not_runnable`: the memory envelope, helper/body envelope,
and run-PC envelope are all ready, but the exact TCG op/value/control-flow
sequence is still not. r1573 gives a stable pre-inline helper/import body
signature across six target-PC rows:
`helper_ldq_mmu+punpcklbw_xmm+punpckhbw_xmm+pshuflw_xmm+pshufhw_xmm+gvec_mul16+gvec_usadd8+packuswb_xmm+helper_stq_mmu`
with total count 947015. r1583 gives the post-inline static shape:
`wasmSize=4913`, `qemuLdCount=4`, `qemuStCount=2`, both size masks 8, and
`helper_ldq_mmu+helper_stq_mmu`. r1522 gives the control envelope around the
same PC: 10 rows, 28320 samples, 3728 target-touch samples, 3150 self-loops,
and balanced entries/exits of 289/289. This is useful evidence, but not a code
body: helper/import names do not prove ordered TCG op semantics or SSA/value
flow, and r1623 still rejects the only tested original-TB restart fallback.

r1626 then proves the exact guest x86 instruction stream for that same target
PC outside the browser artifact. Added
`scripts/qemu-wasm64/probe-native-target-pc-disasm.py`, which launches the
native x86_64 QEMU build on the same ready checkpoint, sends the same native
absolute click, samples `gva2gpa 0x7df4495b1120`, reads the target bytes when
the active post-click CR3 maps the page, and disassembles them with `objdump`.
It generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-native-disasm-r1626.{json,md,bin}`.
The target mapped 201 ms after click release at `gpa=0xf555120`; 160 bytes were
dumped. The disassembly starts with `movups (%rax),%xmm0`, decrements `ecx`,
unpacks bytes with `punpcklbw`/`punpckhbw`, ORs with `xmm8`, loads another
vector from `(%rdx)`, runs `psubw`, `pshuflw`/`pshufhw`, `pmullw`, `paddw`,
`psrlw`, `paddusb`, `packuswb`, stores with `movups %xmm0,(%rdx)`, advances
`rax`/`rdx` by 16, and branches back to `0x7df4495b1120` with `jne`. This
explains the r1625 helper/body envelope: the helper signature captures the
load/store, unpack/shuffle, multiply/add-saturate, and pack surface, but not
all simple inlined XMM ops or loop/control-flow. The exact guest instruction
stream is now known; the exact TCG op/value-flow sequence and Wasm64 clone body
are still not. The next safe extraction should map this x86 stream to TCG ops
offline, for example with a native `-d in_asm,op` target-filtered capture or a
non-browser plugin path, not by adding another callback to the hot browser
artifact.

r1627 performs that native target-filtered TCG op capture, again without
touching the browser artifact. Added
`scripts/qemu-wasm64/probe-native-target-pc-tcg-op.py`, which launches native
QEMU with `-d in_asm,op,op_opt -dfilter 0x7df4495b1120..0x7df4495b11c0`, sends
the same click, and parses the resulting log. It generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-native-tcg-op-r1627.{json,md,log}`.
The filtered log is 44565 bytes, with four filtered blocks and two blocks
starting at `0x7df4495b1120`. The primary optimized TCG block has 189 op lines,
84 vector ops, and exactly three native TCG memory ops:
`qemu_ld2_i128 ... rax`, `qemu_ld2_i128 ... rdx`, and
`qemu_st2_i128 ... rdx`. The helper calls are `punpcklbw_xmm` x2,
`punpckhbw_xmm` x2, `pshuflw_xmm` x2, `pshufhw_xmm` x2, and `packuswb_xmm` x1.
The branch/control tail is `brcond_i64 cc_dst,$0xffffffff,tstne,$L1` followed
by `goto_tb`/`exit_tb` exits. This closes the exact TCG-op discovery gap: native
TCG represents the two vector loads and one vector store as i128 memory ops,
and the Wasm64 envelope expands those into four qword loads and two qword
stores. The remaining redesign problem is preserving this op/value/control-flow
sequence in a Wasm64 exact-template or buffered pre-scan path with pre-side-effect
TLB probes and a separately proven original-TB miss fallback.

r1628 connects the r1627 TCG-op capture back to the current Wasm64 source
without changing source or the served artifact. Added
`scripts/qemu-wasm64/analyze-wasm64-template-feasibility-r1628.mjs` and
generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-wasm64-template-feasibility-r1628.{json,md}`.
The result is `template_contract_ready_source_only_not_runnable`. It verifies
all source anchors for the viable template contract: `tcg_out_tb_start` /
`tcg_out_tb_end`, `prepare_host_addr_wasm`, i128-to-qword canonicalization,
`tgen_qemu_ld2`, `tgen_qemu_st2`, the existing qemu_ld2/qemu_st2 pair-fast
emitters, XMM/GVEC inline helper hooks, `goto_tb`/`exit_tb`, and TCI fallback
cases. The feasibility checks now read `exactTcgOpSequenceReady=true`,
`wasm64LoweringAnchorsReady=true`, and `preBodyAllHitProbeContractReady=true`,
but `originalTbMissBypassImplemented=false` and
`runnableFastCloneReady=false`. The important implementation boundary is now
explicit: a target-PC clone may only enter the body after pre-probing the 16-byte
`RAX` load, 16-byte `RDX` load, and 16-byte `RDX` store address, and any miss
must bypass the clone before guest-visible memory or guest-state side effects
and run the original TB from its normal entry path. The current per-op pair-fast
miss fallback is not that bypass, and the `ctx.do_init` sentinel remains a
rejected shortcut.

r1629 narrows the first executable scaffold boundary without changing source or
served artifacts. Added
`scripts/qemu-wasm64/analyze-wasm64-preprobe-scaffold-r1629.mjs` and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-preprobe-scaffold-r1629.{json,md}`.
The result is `preprobe_scaffold_constraints_ready_source_only_not_runnable`.
The key source constraint is that the Wasm TB function currently has one i32
local and five i64 locals
(`0x2, 0x1, 0x7f, 0x5, 0x7e`, line 5660), while `prepare_host_addr_wasm`
hardcodes `TMP32_LOCAL_0_IDX`, `TMP64_LOCAL_0_IDX`, and `TMP64_LOCAL_1_IDX`.
The qemu_ld2 pair-fast path also reuses `TMP64_LOCAL_1_IDX` for its
address-preserve miss path. That is valid for one op at a time, but it cannot
preserve three independent preprobe results through the whole target-PC body.
Therefore the next executable patch should not substitute the body yet; it
should first add a default-off target-PC env gate plus a parameterized TLB
preprobe emitter that can write hit/base results to caller-selected
non-clobbered locals or equivalent storage. Timing runs should wait until a
side-effect-free miss bypass to the original TB exists.

r1630 implements the first source scaffold from r1629 in the WSL redesign fork.
The change refactors `prepare_host_addr_wasm` through a new
`prepare_host_addr_wasm_to_locals` helper that accepts caller-selected hit,
TLB-entry, and translated-host-address locals. Existing callers still go through
the wrapper with the original fixed locals (`TMP32_LOCAL_0_IDX`,
`TMP64_LOCAL_0_IDX`, `TMP64_LOCAL_1_IDX`), so the current qemu_ld/st lowering
shape is preserved while the next exact-template patch can hold independent
preprobe results. The incremental build target `ninja qemu-system-x86_64.js`
passed. A candidate served directory on port 8951 used JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` and Wasm
`ea5acd5ce6768e2284f918f84b2a1957f56b76fbf58e38d88d37eee852636b25`. The
default-off smoke
`system-prep-ok-stable3-redesign-fork-r1630-preprobe-scaffold-defaultoff-smoke-r1.json`
completed `desktop-visible` with OK signal, HID/interrupt/x86-interrupt/xHCI
validation true, desktop 8908 ms, and transition 14702 ms. Treat this as a
correctness scaffold only: it is slower than r1577 and does not change the
all-up fastest/practical rows. Added
`scripts/qemu-wasm64/summarize-wasm64-preprobe-scaffold-r1630.mjs` and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-preprobe-scaffold-implementation-r1630.{json,md}`.

r1631 adds the next narrow source scaffold: reserve independent i64 locals for
the exact-template preprobe without moving the existing temporary-local ABI.
The TB module local declaration changed from 32bit*1/64bit*5 to
32bit*1/64bit*10; `TMP32_LOCAL_0_IDX` remains 1, `TMP64_LOCAL_0_IDX..3`
remain 2..5, `CARRY_LOCAL_IDX` remains 6, and the reserved exact-preprobe
locals occupy 7..11. `MOD_3_VARIABLES_SIZE` stays 5 because the local section
encoding is still a one-byte group count plus one-byte i64 count. The
incremental build target `ninja qemu-system-x86_64.js` passed. A candidate
served directory on port 8952 used JS
`0a81351fa8e4a8e944b198a58999fbb5bc94d5bef2624ed7c41d387dd134dc64` and Wasm
`e464104457482aa496de02cdf03fa396f2e69f14120e5ed22a4458868da8b56f`. The
default-off smoke
`system-prep-ok-stable3-redesign-fork-r1631-local-scaffold-defaultoff-smoke-r1.json`
completed `desktop-visible` with OK signal, HID/interrupt/x86-interrupt/xHCI
validation true, desktop 8371 ms, and transition 13585 ms. Treat this as a
valid local-layout scaffold only: it is slower than r1577 and does not change
the all-up fastest/practical rows. Added
`scripts/qemu-wasm64/run-measure-r1631-local-scaffold.sh`,
`scripts/qemu-wasm64/summarize-wasm64-local-scaffold-r1631.mjs`, and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-local-scaffold-r1631.{json,md}`.

r1632 turns the reserved locals into an executable opt-in preprobe scaffold.
When `QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE=1` and the TB start PC matches
`0x7df4495b1120` (or `QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_PC`), `tcg_out_tb_start`
now emits three side-effect-free TLB probes before the TB body: R2 load, R6
load, and R4 store, using mmu index 2 and `MO_64`. The probes write host bases
to locals 7..9, reuse local 10 as the TLB-entry scratch, and accumulate all-hit
in local 11. The scaffold still does not consume the preprobe results or
substitute the body. The incremental build target `ninja qemu-system-x86_64.js`
passed. A candidate served directory on port 8953 used JS
`25cf63215d3b994ef7ea4f40d4619c531750d7eaf14c87ce134953a6760d9f17` and Wasm
`0b7b7adea769b0a2ff17c63ee85c2a100a28cf4770536e9bc995eb6354ac7c1d`. The
default-off smoke
`system-prep-ok-stable3-redesign-fork-r1632-exact-preprobe-defaultoff-smoke-r1.json`
completed `desktop-visible` with OK signal, HID/interrupt/x86-interrupt/xHCI
validation true, desktop 8382 ms, and transition 13581 ms. The opt-in smoke
`system-prep-ok-stable3-redesign-fork-r1632-exact-preprobe-optin-smoke-r1.json`
also completed with the same validation true, desktop 7364 ms, and transition
14687 ms. Treat this as a valid executable preprobe scaffold only, not a faster
row. Added `scripts/qemu-wasm64/run-measure-r1632-exact-preprobe.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-r1632.mjs`, and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-r1632.{json,md}`.

r1633 added an opt-in exact-preprobe hit/miss observer
(`QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS=1`) and exports it under
`workerAfter.wasmTb.exactPreprobe`. The default-off smoke
`system-prep-ok-stable3-redesign-fork-r1633-exact-preprobe-stats-defaultoff-smoke-r1.json`
ended `sysprep-dialog-open` at transition 11323 ms, so it is not a desktop OK
row. The opt-in stats smoke
`system-prep-ok-stable3-redesign-fork-r1633-exact-preprobe-stats-optin-stats-smoke-r1.json`
completed `desktop-visible`, OK signal true, with HID/interrupt/x86-interrupt/xHCI
validation true, desktop 7370 ms, transition 14731 ms, and exact-preprobe stats
`allHit=0`, `miss=846252`, `allHitPct=0`. r1634 then corrected the preprobe
memop from `MO_64` to `MO_64 | MO_ATOM_NONE` and rebuilt/served the port-8955
candidate as JS
`4774a2816cb684878c47daa7ece6d0741581014cbcaae825298db23e971bb3f5` and Wasm
`ac83932221f02f39926a07af5704c868f4da9d44e420a670cd350450dcb3c297`. The
r1634 default-off smoke
`system-prep-ok-stable3-redesign-fork-r1634-exact-preprobe-noat-defaultoff-smoke-r1.json`
completed `desktop-visible`, OK signal true, validation true, desktop 8390 ms,
and transition 14698 ms. The r1634 opt-in stats smoke
`system-prep-ok-stable3-redesign-fork-r1634-exact-preprobe-noat-optin-stats-smoke-r1.json`
also completed `desktop-visible`, OK signal true, validation true, desktop
8899 ms, transition 13597 ms, and exact-preprobe stats `allHit=0`,
`miss=650412`, `allHitPct=0`. This rejects the TB-entry backend-TCGReg
preprobe position: the r1625/r1628 qemu_ld/st signature registers R2/R6/R4 are
valid at the qemu_ld/st op emission point, but not as guest address values at
TB body entry. The exact-template design should continue via env-direct guest
architectural register loads or a generated-op-local/staged preprobe, not by
consuming the current TB-entry R2/R6/R4 locals. Added
`scripts/qemu-wasm64/run-measure-r1633-exact-preprobe-stats.sh`,
`scripts/qemu-wasm64/run-measure-r1634-exact-preprobe-noat.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-stats-r1634.mjs`, and
generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-stats-r1634.{json,md}`.

r1635 implements that env-direct branch as an opt-in diagnostic:
`QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_ENV_REGS=1` reads guest architectural RAX
from `env+0` and RDX from `env+16` at TB entry, then reuses the same TLB
comparator/addend helper through a new local-address wrapper. The default-off
smoke
`system-prep-ok-stable3-redesign-fork-r1635-exact-preprobe-envregs-defaultoff-smoke-r1.json`
completed `desktop-visible`, OK signal true, validation true, desktop 8393 ms,
and transition 13583 ms. The opt-in-env-stats smoke
`system-prep-ok-stable3-redesign-fork-r1635-exact-preprobe-envregs-optin-env-stats-smoke-r1.json`
completed `desktop-visible`, OK signal true, validation true, desktop 7367 ms,
transition 14716 ms, and exact-preprobe stats `allHit=650292`, `miss=120`,
`total=650412`, `allHitPct=99.98155015590119`. This proves the preprobe itself
and the `MO_64 | MO_ATOM_NONE` memop are sound when the address source is the
architectural state the target TCG ops actually use. The remaining runnable
clone work is now the all-hit-gated exact body and miss bypass; r1635 is not a
faster row because it still executes the original TB body after probing. Added
`scripts/qemu-wasm64/run-measure-r1635-exact-preprobe-envregs.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-envregs-r1635.mjs`, and
generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-envregs-r1635.{json,md}`.

r1636 attempted to consume the r1635 env-direct exact-preprobe host bases in
the exact target-PC `qemu_ld2`/`qemu_st2` lowering behind
`QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME=1`. On all-hit it directly uses
the precomputed RAX/RDX host bases for the two qword loads and one qword store;
on miss it falls back to the existing helper path before the existing miss
checkpoints. The build passed and the port-8958 candidate used JS
`ea169cef285f50ade5a495ee75352bc6cf359e5853a4da0c6a55a959c0c5c8ad`, Wasm
`3ce58da687c20502ff74ea1a9c98ea8f5f9c673cae35eb322c2a6d3db45c723e`, worker
`902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`, and index
`b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`. The first
default-off smoke ended `sysprep-dialog-open` at 12506 ms, the repeated
default-off smoke completed `desktop-visible`, OK signal true, validation true,
desktop 8387 ms, and transition 14678 ms, and the opt-in consume-stats smoke
ended `sysprep-dialog-open` at 11346 ms with exact-preprobe stats
`allHit=93275`, `miss=119`, `total=93394`,
`allHitPct=99.87258282116625`. The later r1637/r1638 audit shows this first
consume hook was still gated by the older aligned pair-fast predicate and did
not actually cover the target MOVUPS `MO_UNALN` i128 operation. Treat r1636 as
an attempted-consume smoke, not as proof that the precomputed host bases were
consumed. Added
`scripts/qemu-wasm64/run-measure-r1636-exact-preprobe-consume.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-consume-r1636.mjs`, and
generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-consume-r1636.{json,md}`.

r1637 fixes the target preprobe contract to the full 16-byte unaligned MOVUPS
unit and adds an opt-in host-base compare path. Instead of changing the normal
body, it recomputes the normal op-position qemu_ld2/qemu_st2 TLB host base and
compares it with the env-derived preprobe base. The default-off smoke ended
`sysprep-dialog-open` at 12455 ms. The opt-in compare smoke completed
`desktop-visible`, OK signal true, transition 14787 ms, with exact-preprobe
`allHit=845978`, `miss=274`, `allHitPct=99.96762193767341`,
`compareMatch=2537934`, `compareMismatch=0`, `compareFreshMiss=0`, and
`comparePreMiss=822`. This proves the env-derived RAX/RDX host bases match the
actual op-position TLB bases whenever the full 16-byte preprobe all-hit
condition holds.

r1638 then changes the consume gate to the true i128/unaligned-safe predicate
and enables compare plus qemu_ldst stats while consuming the 16-byte preprobe
result. The default-off smoke completed `desktop-visible`, OK signal true,
transition 14712 ms. The opt-in consume16/compare/stats smoke ended
`sysprep-dialog-open` at 12454 ms with exact-preprobe `allHit=288961`,
`miss=273`, `allHitPct=99.90561275645325`, `compareMatch=866883`,
`compareMismatch=0`, `compareFreshMiss=0`, and `comparePreMiss=819`; qemu_ldst
stats were `ldHit=4797011`, `ldMiss=29755`, `stHit=2484080`, and
`stMiss=3570`. This is the real consume16 negative result: address-source and
16-byte host-base equivalence are proven, but consuming only the target-PC
qemu_ld2/qemu_st2 host bases is still not promotable. Added
`scripts/qemu-wasm64/run-measure-r1637-exact-preprobe-compare.sh`,
`scripts/qemu-wasm64/run-measure-r1638-exact-preprobe-consume16.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-compare-consume16-r1638.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-compare-consume16-r1638.{json,md}`.

r1639 splits the true consume16 hook by side with
`QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME_LD` and
`QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME_ST`, and adds exact consume
counters to prove the intended path fired. Default-off repeat3 completed 3/3
desktop OK at 13544/14632/14663 ms. Load-only consume completed 1/3 desktop OK
at 14805 ms and had two `sysprep-dialog-open` rows at 12405/12378 ms; its
counters show `ldEnter=1692504/578468/578468` and `stEnter=0`. Store-only
consume completed 2/3 desktop OK at 15811/14692 ms and had one
`sysprep-dialog-open` row at 12383 ms; its counters show `ldEnter=0` and
`stEnter=846252/289234/650412`. Load+store consume completed 0/3 desktop OK at
12467/12422/12396 ms, with `ldEnter=578468` and `stEnter=289234` on each row.
All exact-preprobe stats rows retained `compareMismatch=0` and
`compareFreshMiss=0`. The split therefore confirms that host-base proof is not
the remaining problem; the immediate first-diff classification still needed a
postwait check before treating combined consume as unsafe. Added
`scripts/qemu-wasm64/run-measure-r1639-exact-preprobe-consume-split.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-consume-split-r1639.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-consume-split-r1639.{json,md}`.

r1640 reuses the r1639 artifact with `MEASURE_POST_TRANSITION_WAIT_MS=5000` to
test whether the immediate `sysprep-dialog-open` rows persist after first
display diff. Default-off postwait is 3/3 OK signal and 3/3 `desktop-visible`
at 13582/11263/11280 ms first-diff timestamps. Load+store consume postwait is
also 3/3 OK signal: two rows are `desktop-visible` at 12463/14653 ms and one
is `windows-rebooting` at 15753 ms. The consume rows retain
`compareMismatch=0`, with `ldEnter` around 1.69M-1.75M and `stEnter` around
846k-876k. Therefore the r1639 0/3 immediate result was an early-diff timing
artifact, not proof of persistent semantic failure. These rows are not promoted
as fastest measurements because transition time remains first display diff; the
actual OK-close time is only bounded by the 5 second postwait window. Added
`scripts/qemu-wasm64/run-measure-r1640-exact-preprobe-consume-postwait.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-consume-postwait-r1640.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-consume-postwait-r1640.{json,md}`.

r1641 adds an opt-in measurement-side OK-signal sampler
(`MEASURE_WAIT_OK_SIGNAL_MS=8000`, `MEASURE_OK_SIGNAL_SAMPLE_MS=250`) so first
display diff and first classifier OK can be separated. The default-off
OK-signal repeat is 3/3 OK at effective OK 13717/14772/13701 ms. Load+store
consume is also 3/3 OK with `compareMismatch=0`, but reaches effective OK at
14818/14238/14880 ms. The row with first display diff at 11253 ms reaches
`okSignal=true` only at 14238 ms after 8 samples. This confirms consume-both is
not a semantic failure, but it is not a speed win under the stricter OK-close
metric. Added
`scripts/qemu-wasm64/run-measure-r1641-exact-preprobe-consume-oksignal.sh`,
`scripts/qemu-wasm64/summarize-wasm64-exact-preprobe-consume-oksignal-r1641.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-exact-preprobe-consume-oksignal-r1641.{json,md}`.

r1642 adds a source-only target-PC work-unit residual summary from r1627/r1628
and r1641. The summary shows why true consume16 is safe but not faster:
consume16 directly covers only 3 native qemu memory op lines in the 189-line
optimized TCG body (1.59%), lowered to 4 qword loads plus 2 qword stores in
Wasm64. The remaining target-PC body still has 84 vector ops, 9 helper call
lines across the XMM helpers, 7 branch/control ops, and 86
scalar/register/cc/bookkeeping lines. Timing lines up with that scope:
r1641 consume-both is +537 ms slower than r1641 default-off at best effective OK
and +1912 ms slower than the current r1577 promotion-eligible fastest. Added
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-residual-r1642.mjs` and
generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-residual-r1642.{json,md}`.

r1643 creates the required separate source fork for the broader work-unit path:
`/home/kokoa/src/qemu-upstream-wasm64-step2-target-workunit-fork-20260525`,
branch `target-workunit-redesign-20260525`. The first source change adds
`QEMU_WASM64_TARGET_WORKUNIT_MISS_BYPASS_SCAFFOLD=1`, which wraps the original
TB body behind the exact-preprobe all-hit gate. The all-hit clone body is not
implemented yet and deliberately traps; `QEMU_WASM64_TARGET_WORKUNIT_FORCE_MISS=1`
forces the gate down the miss side for smoke testing. The new build passed
`ninja qemu-system-x86_64.js` and was served as JS
`96f2f5b36ef4ede75daa9a354a65ba940d5a31c6bcc5ca5574e0bf127ae4bce9` /
Wasm `1ccbfda1ae0aeec5b5eec9308c8fa0a42c48a03a2fd9340f1eebe245cf02b20d`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 14852/14793/13665 ms.
Force-miss scaffold repeat3 is 3/3 OK signal and xHCI-safe at effective OK
14956/14929/18170 ms, with `workunitGateEnter=680914`,
`workunitGateMissBypass=680914`, `workunitGateForceMiss=680914`, and
`workunitGateHitTrap=0` on every row. This proves the original-TB miss bypass
can be represented as the else side of a side-effect-free target-PC work-unit
gate. Added
`scripts/qemu-wasm64/run-measure-r1643-target-workunit-miss-bypass-scaffold.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-miss-bypass-r1643.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-miss-bypass-scaffold-r1643.{json,md}`.

r1644 keeps the same step2 fork and adds
`QEMU_WASM64_TARGET_WORKUNIT_HIT_PASSTHROUGH=1`, so the real all-hit side no
longer traps during measurement and both hit/miss paths continue into the
original TB body. The new build passed `ninja qemu-system-x86_64.js` and was
served as JS
`1f6572c71154931a64c977dacdb49b01304f1e976bedbf39503b9ad6705c3620` /
Wasm `310e5d59a6cfcf097dd281b6f82d466a7bfb2893a1c246202689e8408967f402`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 13754/13702/14813 ms.
Hit-passthrough repeat3 is 3/3 OK signal and xHCI-safe at effective OK
14871/14210/18216 ms. It records the real force-miss-free distribution:
`hitPass=845977, missBypass=275`; `hitPass=680640, missBypass=274`; and
`hitPass=845978, missBypass=274`, with `hitTrap=0` and `forceMiss=0` on every
row. This proves the all-hit side is the common path and that the remaining
work is the executable clone body, not the guard. Added
`scripts/qemu-wasm64/run-measure-r1644-target-workunit-hit-passthrough.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-hit-passthrough-r1644.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-hit-passthrough-r1644.{json,md}`.

r1645 creates the next separate source fork for clone-body work:
`/home/kokoa/src/qemu-upstream-wasm64-step3-target-workunit-clone-fork-20260525`,
branch `target-workunit-clone-20260525`. It adds
`QEMU_WASM64_TARGET_WORKUNIT_SHADOW_MEM_SLICE=1`; with the r1644
hit-passthrough gate enabled, the all-hit branch executes two v128 stores
sourced from the preprobed RAX host base, replaying the target TB's first MOVUPS
qemu_ld2/temp-store and first XMM store, then still falls through to the
original TB. The new build passed `ninja qemu-system-x86_64.js` and was served
as JS `3a156dafcddf51b6f2580b3e4c7d5c59c4729262cbbce116e69f8e20c222a975` /
Wasm `eb9cc428f5727891dd0a203bd1b26a573193ddb6f715fb2c94ad1d51eeb63c7b`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 13720/14213/13631 ms.
Shadow memory-slice repeat3 is 3/3 OK signal and xHCI-safe at effective OK
14925/14990/14182 ms. `shadowEnter` and `shadowSlice` exactly match the
all-hit passthrough count on every opt-in row: 845978, 680641, and 680640.
`hitTrap=0` and `forceMiss=0` on every row. This proves real memory64 SIMD
clone code can execute safely on the all-hit side before the original TB body.
It is still not the speed candidate because the original TB is not skipped.
Added `scripts/qemu-wasm64/run-measure-r1645-target-workunit-shadow-mem-slice.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-shadow-mem-r1645.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-shadow-mem-r1645.{json,md}`.

r1646 keeps the r1644 hit-passthrough gate and r1645 shadow memory slice, but
wraps the slice in the target TB's first branch precondition, `env[-20] >= 0`.
The incremental build passed `ninja qemu-system-x86_64.js` and was served as JS
`3a156dafcddf51b6f2580b3e4c7d5c59c4729262cbbce116e69f8e20c222a975` / Wasm
`1c1cf1c7bb08c04b2e8f9d8882597c68a8ffcbc11dada0c559c83e9ca53a2780`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 13671/12529/14812 ms.
Branch-guarded shadow memory-slice repeat3 is 3/3 OK signal and xHCI-safe at
effective OK 13847/14774/15912 ms. `shadowEnter` and `shadowSlice` exactly
match the all-hit passthrough count on every opt-in row: 680640, 845951, and
650579. `hitTrap=0` and `forceMiss=0` on every row. This proves real memory64
SIMD clone code can execute safely on the all-hit side after the target TB's
initial branch precondition, before falling through to the original TB body.
It is still not the speed candidate because the original TB is not skipped.
Added
`scripts/qemu-wasm64/run-measure-r1646-target-workunit-shadow-mem-branchguard.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-shadow-branchguard-r1646.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-shadow-branchguard-r1646.{json,md}`.

r1647 adds the next guarded shadow clone-body prefix in the same step3 fork:
`QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_PREFIX=1`. With the branch-guarded
r1646 memory slice still enabled, the all-hit branch continues through
`0x3e0 -> 0x420`, `punpcklbw`/`punpckhbw`-equivalent shuffles with env `0x560`,
and two `v128.or` merges with env `0x5e0`, then still falls through to the
original TB. The incremental build passed `ninja qemu-system-x86_64.js` and was
served as JS
`4d4e09a7f04e256043a4ca7ef6e2982575fda8e0a165138b86f331755e8aa1d0` / Wasm
`1fe886e396197d6236dfe2ee8cac3c420389edd951cef13b1f36b35c0d983dbf`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 13714/14833/13633 ms.
Shadow vector-prefix repeat3 is 3/3 OK signal and xHCI-safe at effective OK
14639/15931/15332 ms. `shadowMemEnter`, `shadowMemSlice`,
`shadowVecEnter`, and `shadowVecSlice` exactly match the all-hit passthrough
count on every opt-in row: 680640, 650138, and 680641. `hitTrap=0` and
`forceMiss=0` on every row. This proves a larger branch-ordered vector prefix
can execute safely on the all-hit side before falling through to the original
TB body. It is still not the speed candidate because the original TB is not
skipped. Added
`scripts/qemu-wasm64/run-measure-r1647-target-workunit-shadow-vec-prefix.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-shadow-vec-prefix-r1647.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-shadow-vec-prefix-r1647.{json,md}`.

r1648 extends that same branch-guarded shadow clone in the step3 fork with
`QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_MID=1`. The all-hit path now replays
the RDX MOVUPS load into env `0x460` and continues through the first middle
vector setup: env `0x4a0`/`0x4e0`/`0x520`, two subtractions,
`punpcklbw`/`punpckhbw`, three pshufw operations, one `i16x8.mul`, and the
pshufhw result from `0x520` to `0x4a0`, still before falling through to the
original TB. The incremental build passed `ninja qemu-system-x86_64.js` and was
served as JS
`4aaa7b02ac0f55a69cfc8dd4f441b1786a1334fbd40bc6522d000d987cb50907` / Wasm
`df4f07ed92accff8996a74efab0d402ea5b90887e7539e0acd2a7208dfbb7090`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK
14856/13649/13643 ms. Shadow vector-middle repeat3 is 3/3 OK signal and
xHCI-safe at effective OK 15775/14823/14202 ms, with raw first-diff transitions
12426/14680/11245 ms. `shadowMemEnter`, `shadowMemSlice`, `shadowVecEnter`,
`shadowVecSlice`, `shadowMidEnter`, and `shadowMidSlice` exactly match the
all-hit passthrough count on every opt-in row: 680641, 845978, and 680640.
`hitTrap=0` and `forceMiss=0` on every row. The 2026-05-25 rollover scan is now
1622 files / 2447 result rows / 1162 `desktop-visible` OK rows / 859
after-interrupt-safe rows / 793 xHCI-ack-safe rows. This is still a shadow
clone-body proof, not a speed promotion, because the original TB is not skipped.
The promotion-eligible all-up fastest remains r1577 run 6 at 12326 ms, which is
+4326 ms vs the G2 8000 ms target, +7326 ms vs the G5 5000 ms target, 4.49x
native, and +6832 ms vs the 2x-native 5494 ms target. Added
`scripts/qemu-wasm64/run-measure-r1648-target-workunit-shadow-vec-mid.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-shadow-vec-mid-r1648.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-shadow-vec-mid-r1648.{json,md}`.

r1649 extends the no-side-effect shadow clone further with
`QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_TAIL=1`. The all-hit path now continues
from the r1648 middle slice through the remaining vector arithmetic and pack
stage: add with env `0x620`, the second `i16x8.mul`, three word right shifts,
three word adds, two unsigned saturating byte adds, and
`i8x16.narrow_i16x8_u` into env `0x3e0`. The guest MOVUPS store,
architectural RAX/RDX/RIP updates, branch, and original-body skip are still not
enabled. The incremental build passed `ninja qemu-system-x86_64.js` and was
served as JS
`7b6db961a86ada0fb1ee24217349e91bd66070af130160d9a75314b109347f4c` / Wasm
`fede2865f84e768a23d8759fb6f0762db5166f8349a4d30ae113b2ab9b9a846e`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK 13714/13669/13709 ms.
Shadow vector-tail repeat3 is 3/3 OK signal and xHCI-safe at effective OK
14789/18251/20501 ms, with raw first-diff transitions 14654/18103/20363 ms.
`shadowMemSlice`, `shadowVecSlice`, `shadowMidSlice`, and `shadowTailSlice`
exactly match the all-hit passthrough count on every opt-in row: 845959,
650577, and 650138. `hitTrap=0` and `forceMiss=0` on every row. The
2026-05-25 scan is now 1624 files / 2453 result rows / 1168
`desktop-visible` OK rows / 865 after-interrupt-safe rows / 799 xHCI-ack-safe
rows. This is still a shadow clone-body proof and is slower than r1648 while
the original TB runs afterward, so it is not a speed promotion. The
promotion-eligible all-up fastest remains r1577 run 6 at 12326 ms, which is
+4326 ms vs the G2 8000 ms target, +7326 ms vs the G5 5000 ms target, 4.49x
native, and +6832 ms vs the 2x-native 5494 ms target. Added
`scripts/qemu-wasm64/run-measure-r1649-target-workunit-shadow-vec-tail.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-shadow-vec-tail-r1649.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-shadow-vec-tail-r1649.{json,md}`.

r1650 creates the next large-change fork,
`/home/kokoa/src/qemu-upstream-wasm64-step4-target-workunit-authoritative-fork-20260525`
on branch `target-workunit-authoritative-20260525`, and adds the first opt-in
authoritative store/state/exit candidate:
`QEMU_WASM64_TARGET_WORKUNIT_AUTHORITATIVE_EXIT=1`. The all-hit branch now runs
the full shadow clone through the pack stage, stores the packed vector to the
preprobed RDX host address, updates RAX/RDX/RCX-derived condition-code state,
handles the fallthrough RIP, and exits through `exit_tb(0)` before the original
TB body. The incremental build passed `ninja qemu-system-x86_64.js` and was
served as JS
`d2fb6a8b8bc7a8cb8387f5dc1498954822a5b61654a6b1a38aa3e146103767a0` / Wasm
`163fec852bd1cdb94bbdc2145689864102122577d1ea3aa7dcf3b9941127f22f`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK
14835/14883/14794 ms. Authoritative smoke is OK at 14830 ms. Authoritative
repeat3 is 3/3 OK signal and xHCI-safe at effective OK 19450/14853/18229 ms,
with raw first-diff transitions 19302/14703/12416 ms. `authEnter` and
`authStore` match the all-hit shadow-tail count on every opt-in row
845945/650114/845964/680639, and `authTaken + authFallthrough` equals the same
count, proving the original TB body is skipped on the all-hit authoritative
path. This is a semantic milestone but not a speed promotion: the best opt-in
OK-close is still 14830 ms in smoke and 14853 ms in repeat. The 2026-05-25
scan is now 1627 files / 2460 result rows / 1175 `desktop-visible` OK rows /
872 after-interrupt-safe rows / 806 xHCI-ack-safe rows. The
promotion-eligible all-up fastest remains r1577 run 6 at 12326 ms, which is
+4326 ms vs the G2 8000 ms target, +7326 ms vs the G5 5000 ms target, 4.49x
native, and +6832 ms vs the 2x-native 5494 ms target. Added
`scripts/qemu-wasm64/run-measure-r1650-target-workunit-authoritative-exit.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-authoritative-exit-r1650.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-authoritative-exit-r1650.{json,md}`.

r1651 keeps that same step4 fork and tests the lower-overhead same-TB
continuation boundary without creating an unbounded in-Wasm loop. It adds
`QEMU_WASM64_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT=1`: the fallthrough side
still exits through the r1650 path, but the taken branch now syncs the target
TB's RAX/RCX/RDX physical TCG globals from env, sets `BLOCK_IDX=0`, and returns
`WASM64_TB_RESUME_CURRENT` instead of `exit_tb(0)`. The incremental build
passed `ninja qemu-system-x86_64.js` and was served as JS
`4a47170be96bdca3f7846a713e0b41dad83990b4a169375d00190d3611ab7a8c` / Wasm
`901558270ddee8bb79c876fc255877c743802a95b24ad9e351ba6bcb71fbb8ad`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK
13678/14801/13698 ms. Taken-resume smoke is OK at 14847 ms. Taken-resume
repeat3 is 3/3 OK signal and xHCI-safe at effective OK 16046/14852/14822 ms.
On every opt-in row `takenExit=0`, `takenResume=646699-646701`, and
`fallthrough=3437`, proving the resume-current path is the taken path. This is
safe but still not a speed promotion; the best opt-in OK-close is 14822 ms. The
2026-05-25 scan is now 1630 files / 2467 result rows / 1182 `desktop-visible`
OK rows / 879 after-interrupt-safe rows / 813 xHCI-ack-safe rows. The
promotion-eligible all-up fastest remains r1577 run 6 at 12326 ms, which is
+4326 ms vs the G2 8000 ms target, +7326 ms vs the G5 5000 ms target, 4.49x
native, and +6832 ms vs the 2x-native 5494 ms target. Added
`scripts/qemu-wasm64/run-measure-r1651-target-workunit-taken-resume-current.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-taken-resume-current-r1651.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-taken-resume-current-r1651.{json,md}`.

r1652 keeps the same step4 fork and tests the next continuation boundary:
`QEMU_WASM64_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP=1` with the existing
`QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET`. The taken branch still syncs the target
TB's RAX/RCX/RDX physical TCG globals from env, but while the budget remains it
branches directly back to the current Wasm loop instead of returning to the
outer runtime; when the budget is zero or exhausted it falls back to r1651
`WASM64_TB_RESUME_CURRENT`. The incremental build passed
`ninja qemu-system-x86_64.js` and was served as JS
`75c74817aab332cec04fe1947046aa4b12d089cf87d0bc2dd186a1b401329d51` / Wasm
`31ecd0ed5b91810da8fabee75af82a357dd02f5227313889a3c217920df0f01c`.
Default-off OK-signal repeat3 is 3/3 OK at effective OK
14886/13786/13711 ms. Direct-loop budget16 is 1/1 smoke OK at 13728 ms and 3/3
repeat OK at 14858/15968/14215 ms. Budget64 is 1/1 smoke OK at 13881 ms and 3/3
repeat OK at 13690/18135/15350 ms. Budget256 smoke is OK at 13777 ms. On
budget64 repeat, `takenExit=0` and `directLoop=669079-831949`, proving the
bounded same-Wasm branch really fires. This remains safe but is still not a
speed promotion: the raw first-diff fastest improves slightly to 11207 ms, but
that same row needs `okSignalMs=18135`, and the best opt-in OK-close is
13690 ms. The 2026-05-25 scan is now 1636 files / 2479 result rows / 1194
`desktop-visible` OK rows / 891 after-interrupt-safe rows / 825
xHCI-ack-safe rows. The promotion-eligible all-up fastest remains r1577 run 6
at 12326 ms, which is +4326 ms vs the G2 8000 ms target, +7326 ms vs the G5
5000 ms target, 4.49x native, and +6832 ms vs the 2x-native 5494 ms target.
Added
`scripts/qemu-wasm64/run-measure-r1652-target-workunit-taken-direct-loop.sh`,
`scripts/qemu-wasm64/summarize-wasm64-target-workunit-taken-direct-loop-r1652.mjs`,
and generated
`measurements/qemu-wasm64/2026-05-25/qemu-target-pc-workunit-taken-direct-loop-r1652.{json,md}`.

The served artifact for r1578/r1579/r1581 is JS
`259601c47681c678cc3d602ba5642c4447d08290fb54a2aee720d7c79fc5ae22`,
Wasm `ba760ed5d3761f5c78263c67505502224334ade63258fd9a1cea9c357e74f96d`,
worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`,
and index `b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`.
The current r1582 diagnostic artifact is JS
`4486710f8795bc5f34fca175a9e8883d29e86b4a31add458516188165367383c`,
Wasm `ae841cef5d3823f7d22ec843bfaac5d0e60b99b72d0529950fdb95315e43465a`,
worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`,
and index `b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`.
The current r1583 diagnostic artifact is JS
`fe94c448014e1dde7b13169af3dd520090548b5644afdade599d6c8e3d37ac73`,
Wasm `cd322d6e745a1fb16a2d891e443153247e9506d3ce01bb7ed0e59fe3ecc29be3`,
worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`,
and index `b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`.
The r1594 current-source smoke artifact is JS
`f890f4bd3cb4dd67edad4e9124337d9643aa08ebc432cb348a9f5a38ad75f3b8`,
Wasm `43c1d9950ed19166c4c5849ea21bc62c8f599a9216bebfc7cf979098e83da6a4`,
worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`,
and index `b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`.
After the negative r1594 current-source smoke, the served baseline has been
restored to the clean r1579-family artifact: JS
`259601c47681c678cc3d602ba5642c4447d08290fb54a2aee720d7c79fc5ae22`,
Wasm `ba760ed5d3761f5c78263c67505502224334ade63258fd9a1cea9c357e74f96d`,
worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`,
and index `b36f1df1f5af5b5939eb192ffa882e75abf5967c8f3b253e53e4de0a760ccaf1`.
Therefore broad SIMD helper inlining, XMM import cleanup, GVEC no-fallback
cleanup, simple qemu_ld/st slow-helper removal, the targeted pair-fast branch,
and the latest exact-PC/op-stats/qemuLdstPc-byte observer attempts are not yet
the practical redesign. The r1620 outside-runtime model, r1621 feasibility
review, r1622 no-result prototype, r1623 sentinel-only rejection, r1624
source-only exact-template plan, r1625 body-envelope extraction, r1626 native
guest disassembly, r1627 native TCG-op dump, r1628 Wasm64 source feasibility
contract, r1629 preprobe scaffold constraint review, r1630 parameterized
preprobe scaffold source patch, r1631 local-layout scaffold, r1632 executable
opt-in preprobe scaffold, r1633 exact-preprobe stats observer, r1634 no-atomic
memop correction, r1635 env-direct architectural-register preprobe, r1636
attempted exact-preprobe consume, r1637 16-byte host-base compare, and r1638
true consume16 negative, r1639 per-kind consume split, r1640 postwait
reclassification, r1641 OK-signal timing, r1642 residual accounting, r1643
miss-bypass scaffolding, r1644 hit-passthrough all-hit distribution, r1645
shadow memory-slice execution, r1646 branch-guarded shadow execution, r1647
shadow vector-prefix execution, r1648 shadow vector-middle execution, r1649
shadow vector-tail execution, r1650 authoritative store-and-exit execution,
r1651 taken resume-current execution, and r1652 bounded same-Wasm taken
direct-loop execution narrow the next candidate to an all-hit guarded target-PC
work unit that must keep the r1650-r1652 state contract but reduce more than
the continuation/dispatcher edge.
Consume16 is safe enough to reach OK, but not faster under effective OK-close
timing, because it directly covers only 3 of 189 optimized TCG op lines while
the vector/helper/control and register-update body remains. The miss side of
the work-unit gate is now structurally proven under `FORCE_MISS=1`, r1644
shows the real all-hit side is overwhelmingly common without trapping, r1645
shows the all-hit side can run the first memory64 SIMD clone slice, and r1646
shows the slice can sit behind the target TB's initial branch precondition.
r1647 then shows the first vector prefix can run in the same branch-ordered
shadow path, r1648 extends that path through the RDX MOVUPS load and early
middle vector setup, and r1649 extends it through the remaining vector
arithmetic and pack stage; the guest MOVUPS store, architectural updates,
branch, and original-TB skip are still the missing executable parts.
The memory envelope, helper/body envelope, run-PC envelope, guest x86
instruction stream, and native TCG op/value/control-flow sequence are ready,
and the source anchors for the exact-template/pre-scan contract are identified.
The fixed-TMP probe helper has now been split behind a parameterized helper and
non-clobbered locals are reserved; the target-PC opt-in pre-body preprobe now
executes safely and reaches 99.98155% all-hit when fed from env. The 16-byte
preprobe host bases have now been proven identical to the normal op-position
TLB bases on all-hit (`compareMismatch=0`, `compareFreshMiss=0` in r1637), but
the true consume16 row in r1638 still ended `sysprep-dialog-open`, and r1639
shows load+store consume is 0/3 immediate desktop OK even though load-only and
store-only can individually complete some rows. r1640 then shows load+store
consume is 3/3 OK signal after a 5 second post-transition wait, so the
remaining r1640 question was precise OK-close timing, not persistent guest
corruption. r1641 then
measures that timing directly and shows consume-both reaches OK at
14238-14880 ms, slower than the default-off OK-signal repeat. r1642 then shows
that the consumed memory-op slice is too small to move OK-close time by itself.
r1643 implements and smokes the miss side of the work-unit gate in a separate
fork, r1644 confirms the all-hit side can be measured safely and is the common
route, r1645 runs the first shadow memory slice in that branch, r1646 moves
that slice behind the target TB's initial branch guard, r1647 extends the shadow
path through the first vector prefix, r1648 extends it through the RDX MOVUPS
load and early middle vector setup, r1649 extends it through the remaining
vector arithmetic and pack stage, and r1650 makes the clone authoritative with
the guest store, architectural state update, branch/fallthrough handling, and
original-body skip. r1651 replaces the taken `exit_tb(0)` with a
resume-current edge and proves that is safe; r1652 proves a bounded direct
branch back to the current Wasm loop is also safe; r1653 proves the same
authoritative clone body can use v128 locals instead of env temp stores/loads;
r1654 proves a guarded multi-iteration local-v128 batch can execute safely;
r1655 proves per-unit v128 constant hoisting is also safe; r1656 proves direct
const operands plus `local.tee` copy reduction is safe but slower; r1657 proves
the adjacent `0x7df4495a1120` PC is only a small 1x32-bit-load /
1x32-bit-store body, not another large `0x7df4495b1120` qword/vector work-unit;
and r1658 proves that the `0x7df449461xxx` fragments are not qemu_ld/st bodies
while `0xfffff80030dd19c0` is a second large qword-memory candidate
(8 qword loads, 8 qword stores, 2.49M qemu_ld/st ops, 99.8991% hit rate).
r1659 extracts that candidate's native optimized TCG body: 86 op lines, 8 qemu
memory ops, 15 vector ops, no helper calls, and the usual branch/control
skeleton. The qemu memory body is four `qemu_ld2_i128` loads from
`rdx+rcx+{0,0x10,0x20,0x30}` followed by four `qemu_st2_i128` stores through
`rcx`-relative addresses, so it is a helper-free exact-template candidate
rather than a helper/vector body like `0x7df4495b1120`. r1660 then creates the
separate `30dd19c0` fork/build and adds a default-off scaffold that only matches
the configured PC and counts `otherTargetScaffoldEnter` /
`otherTargetScaffoldPassthrough`, deliberately avoiding the 5b-specific
RAX/RDX exact-preprobe assumptions. The Emscripten Memory64 build passes
`ninja qemu-system-x86_64.js`. The default-off smoke is safe at 13736 ms
OK-signal, and the opt-in smoke proves the scaffold fires 155,403 times while
preserving the 8-load/8-store qemu_ld/st shape, but it is slower at 25086 ms
OK-signal. r1661 extends the same fork with a default-off all-hit preprobe for
the native r1659 memory bundle: four i128 loads at
`rdx+rcx+{0,0x10,0x20,0x30}` and, at this checkpoint, four entry-RCX-relative
store checks at `{-0x10,-0x40,-0x30,-0x20}`. The default-off row remains safe
at 13686 ms OK-signal. The opt-in preprobe row is also xHCI/interrupt-safe and records
155,404 entries, 152,979 all-hit entries, 2,425 misses, and 98.4396% all-hit;
the PC-scoped qemu_ld/st envelope remains 8 loads / 8 stores / 2,486,464 ops
with 99.9023% hit rate. It still passes through to the original TB body and is
slow at 25105 ms OK-signal. Therefore r1661 is a safe all-hit preprobe entry
point for the second target, not a speed promotion. r1662 then forks the r1661
state into
`/home/kokoa/src/qemu-upstream-wasm64-step10-other-target-shadow-load-fork-20260525`
before making the larger body-clone change. The new default-off
`QEMU_WASM64_OTHER_TARGET_WORKUNIT_SHADOW_LOADS=1` slice runs only behind the
all-hit gate, recomputes the four load host addresses, and copies the native
load temps into env slots `0x420`, `0x460`, `0x4a0`, and `0x4e0`. It does not
perform guest stores, update RCX/R9/RIP, or skip the original TB body. The
default-off row is xHCI/interrupt-safe at 13465 ms OK-signal. The opt-in row is
also safe and records `otherTargetShadowLoadEnter=155403` and
`otherTargetShadowLoadSlice=152901`, but still takes 25116 ms OK-signal.
Therefore r1662 proves a safe load-shadow slice for the second target, not a
speed promotion. r1663 then forks r1662 state into
`/home/kokoa/src/qemu-upstream-wasm64-step11-other-target-corrected-gate-fork-20260525`
and corrects the all-hit gate's store-address basis before store/state
substitution. Native r1659 stores once at entry `rcx-0x10`, then updates
`rcx += 0x40`; the remaining stores are entry-RCX offsets `0`, `0x10`, and
`0x20`, not `-0x40`, `-0x30`, and `-0x20`. The corrected gate therefore uses
`{-0x10,0,0x10,0x20}`. Default-off remains xHCI/interrupt-safe at desktop
8894 ms, first-diff 13544 ms, and OK-signal 13683 ms. The opt-in corrected-gate
shadow-load smoke is also safe at desktop 8394 ms, first-diff 23803 ms, and
OK-signal 23940 ms, with 155,402 preprobe entries, 152,935 all-hit entries,
2,467 misses, 98.4125% all-hit, and 152,935 shadow-load slices. The PC envelope
is still 8 loads / 8 stores, 2,486,432 qemu_ld/st ops, and 99.9005% hit
(`ldMiss=8`, `stMiss=2467`, `wasmSize=4997`). This keeps the second-target
template viable, but the next store/state substitution must start from r1663's
corrected gate rather than the older entry-offset model.
r1664 then creates the step12 fork
`/home/kokoa/src/qemu-upstream-wasm64-step12-other-target-store-state-fork-20260525`
and adds default-off `QEMU_WASM64_OTHER_TARGET_WORKUNIT_STORE_STATE_EXIT=1`.
On all-hit plus the native initial guard, it reloads the four i128 source
values, performs the four direct i128 stores, updates RCX/R9/cc state, copies
`0x4e0` back to `0x3e0`, sets `cc_op=0x23`, and exits instead of running the
original TB body. Misses and guard-negative entries fall back to the original
TB. Default-off remains safe at desktop 8903 ms, first-diff 13561 ms, and
OK-signal 13708 ms. The opt-in store/state smoke is also xHCI/interrupt-safe at
desktop 7375 ms, first-diff 23823 ms, and OK-signal 23968 ms. It proves
original-body skip on the common path: `otherTargetStoreStateSlice=152981`,
`otherTargetStoreStateStore=611924`, `otherTargetStoreStateTakenExit=150063`,
`otherTargetStoreStateFallthroughExit=2918`, `otherTargetScaffoldPassthrough=2422`
matching the miss count, and `otherTargetStoreStateGuardFallback=0`. The
PC-scoped qemu_ld/st count drops from the r1663 2,486,432 envelope to 38,752
ops because all-hit cloned executions no longer reach the generated qemu_ld/st
ops, while the TB still has the same 8-load/8-store shape at build time
(`wasmSize=5715`). This is a semantic milestone, not a speed promotion: the
second target's MMU ops and state body can be substituted safely, but OK-close
is still 23.97 s. The remaining residual is therefore not explained by
`30dd19c0` generated qemu_ld/st ops alone; it is more likely in exit/dispatch
cadence, following TB progress, or the need for a larger multi-PC exact-template
region.
The local-v128 budget16/64/256 sweep, r1654 batch2/direct-loop64 repeat, r1655
const-hoist repeats, and r1656 direct-body smokes remain too slow under
OK-signal timing: best r1653 OK-close is 13610 ms, the best raw local-v128
first-diff row is 12356 ms with OK signal at 14100 ms, r1654's best raw batch
row is 11278 ms with OK signal at 14220 ms, r1655's best const-hoist single OK
signal is 13648 ms, r1656's best direct-body OK signal is 14819 ms, and r1661's
all-hit preprobe is 25105 ms, while r1662's load-shadow slice is 25116 ms and
r1663's corrected-gate shadow-load slice is 23940 ms; r1664's store/state
substitution is 23968 ms despite eliminating most dynamic qemu_ld/st ops for
this PC. The
first runnable all-hit Wasm64 clone is therefore semantically viable, but the
remaining redesign cannot be another local pair-fast tweak, per-iteration
outer-loop resume, shallow direct-loop continuation, v128-local storage
rewrite, constant-hoist tweak, local-copy peephole, batch-width tweak,
direct-loop budget retune, or nearby-PC range clone; it needs lower clone-body
semantic cost or a larger exact-PC clone/template that also absorbs the
remaining post-diff guest progress, with the r1650-r1656 state contract
preserved. The next source fork should either continue the larger
`0x7df4495b1120` full-body template path, or explicitly switch to the newly
extracted helper-free `0xfffff80030dd19c0` exact-template path. The latter is
now based on native op-sequence evidence, a measured all-hit preprobe, a safe
load-shadow slice, the corrected r1663 store-address gate, and a safe r1664
store/state exit substitution, not only the truncated r1658 qemu_ld/st
signature.
The next redesign should not just
split
pre-ack/post-ack budgets or keep nudging the runtime
TB/HPET/admission/yield scalar knobs, and it should not chase helper-class,
semantic-boundary, visible-loop short-PC splits, late-only same-TB gates,
guest-timer-driven host-yield suppression, compile/instantiate focus, late
runtime-budget shrink, late virtual-clock scale-down, a single hot-PC target,
multi-mode local PC sizing, targeted same-TB loop acceleration, targeted
force-TCI, deeper TCI-internal force routing, or route-volume-triggered
scheduler cadence or helper-class route fallback to TCI as the main explanation.
It needs to reduce or reshape the continuation/work unit through the remaining
post-HPET18 work modes inside the xHCI-ack-to-desktop residual.
## 2026-05-25 r1665-r1666 continuation result

r1665 forks r1664 into
`/home/kokoa/src/qemu-upstream-wasm64-step13-other-target-store-state-continuation-fork-20260525`
and adds default-off
`QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT=1` for the
`0xfffff80030dd19c0` store/state clone.  It is safe but does not improve
OK-close: the exit control row is first-diff 23822 ms / OK-signal 23959 ms,
while the resume-current row is first-diff 23949 ms / OK-signal 24094 ms.
The counter moves from `otherTargetStoreStateTakenExit=150063` to
`otherTargetStoreStateTakenResumeCurrent=150179`, so the branch is being
rewritten, but the outside schedule/entry profile remains effectively the same.

r1666 forks that into
`/home/kokoa/src/qemu-upstream-wasm64-step14-other-target-store-state-direct-loop-fork-20260525`
and adds default-off
`QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP=1`.  With
`QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET=512`, the direct-loop smoke is safe but
slower at first-diff 24989 ms / OK-signal 25128 ms.  It records
`otherTargetStoreStateTakenDirectLoop=150064`, `sameTbLoopReturns=15609`, and
`sameTbLoopIterations=978455`, proving the branch depth and loop machinery work
but add work rather than reducing the end-to-end residual.

The 2026-05-25 12:26 JST full scan is now 1676 system-prep OK files / 2531
rows / 1246 desktop-visible rows / 943 after-interrupt-safe rows / 877 xHCI-safe
rows, with 0 parse errors and one legacy no-results file.  Fastest rows remain
unchanged: diagnostic classifier r1264 at 8519 ms, raw practical first-diff
r1652 run 2 at 11207 ms but not promotion-eligible because `okSignalMs=18135`,
and promotion-eligible explicit xHCI-safe r1577 run 6 at 12326 ms.  The
promotion-eligible gap is still +4326 ms vs G2 8000 ms, +7326 ms vs G5 5000 ms,
4.49x native, and +6832 ms vs the 2x-native 5494 ms target.

Conclusion: the second target PC's generated qemu_ld/st operations, its common
taken exit, and a shallow same-TB direct loop are all ruled out as sufficient
root causes.  The next redesign needs a larger exact-template or multi-PC
continuation that absorbs the remaining post-diff guest progress, not another
single-PC direct-loop or local budget retune.

## 2026-05-25 r1667-r1669 post-diff multi-PC candidate update

この時点のローカル時刻はまだ 2026-05-25 JST で、日付更新による全体再集計は未発生。
r1669 の同日内フルスキャンは 1676 `system-prep-ok*.json` files / 2531
rows / 1246 desktop-visible rows / 943 interrupt-safe rows / 877 xHCI-safe
rows、parse error 0、legacy no-result file 1。最速行も更新なしで、classifier
最速は r1264 8519 ms、raw practical first-diff 最速は r1652 run 2 11207 ms
だが `okSignalMs=18135` のため promotion 対象外、promotion-eligible 明示
xHCI-safe 最速は r1577 run 6 12326 ms。promotion-eligible gap は G2
8000 ms に +4326 ms、G5 5000 ms に +7326 ms、native 比 4.49x、2x-native
5494 ms target に +6832 ms のまま。

r1667 では post-diff same-family 候補 `0x7df4495510e0` の native TCG op dump
を追加し、primary block present、149 optimized op lines、5 qemu memory ops、
63 vector ops、`0x7df4495b1120` と同じ XMM helper family を確認した。これにより
`0x7df4495510e0` は単なる qemu_ld/st counter 候補ではなく、native-op-backed
work-unit 候補へ昇格した。

r1668 では `0x7df4495b1120` 周辺の predecessor/successor である
`0x7df4495b10eb` の native TCG op dump を追加した。234 optimized op lines、
10 qemu memory ops、94 vector ops を持つため、小さな edge stub ではなく、
`5b1120` work-unit region と重なる boundary/template 候補として扱う必要がある。

r1669 の集約では late-route top PCs は引き続き `0x7df4495b1120`
947015 records が支配的で、同系統の `0x7df4495510e0` が 81600 records で続く。
`0x7df4494614c5`、`0x7df449461260`、`0x7df44946138b` fragments も見えるが、
r1658 で PC-scoped qemu_ld/st body が見つからなかったため優先度は下げる。
一方 `0xfffff80030dd19c0` は helper-free second target として有効な control
だが、r1664-r1666 が示した通り、その local memory/state/exit substitution
だけでは最速行を動かせない。

結論更新: 次の QEMU source fork は local loop や scalar budget knob を追加する
段階ではない。`5b10eb -> 5b1120` region の multi-PC exact-template scaffold と
別 gate の `5510e0` body、またはその 3 PC を一つの post-diff work-unit envelope
として数える default-off 診断を step15 として作るのが次の確認対象。

## 2026-05-25 r1670 post-diff work-unit envelope stats

r1670 では QEMU source 変更前に step15 fork
`/home/kokoa/src/qemu-upstream-wasm64-step15-postdiff-workunit-envelope-stats-fork-20260525`
を作成し、default-off の `QEMU_WASM64_POSTDIFF_WORKUNIT_STATS=1` を追加した。
これは `0x7df4495b10eb`、`0x7df4495b1120`、`0x7df4495510e0` を一つの
`postdiffWorkunit` envelope として数える診断で、制御フローは変更しない。

検証は `git diff --check`、新規 worker-runtime configure、
`ninja qemu-system-x86_64.js`、`run-measure-r1670-postdiff-workunit-envelope-stats.sh`
の `bash -n`、default-off smoke、opt-in smoke まで通過。served artifact は
JS `6ad4fd73c179c7d8898ac023a0cd66499e9d0464650e36412ecb9ccfb76ed034`、
Wasm `37b24af9afa478f1963b5293e19e54dec006870c7b52a8a6d9ed1a4ce0d5e9e0`。

default-off smoke は desktop 9920 ms、first-diff 14696 ms、OK-signal
14836 ms、`desktop-visible` / `okSignal=true`。opt-in stats smoke は desktop
7367 ms、first-diff 13604 ms、OK-signal 13735 ms、同じく
`desktop-visible` / `okSignal=true`。opt-in の `workerAfter.wasmTb` には
`postdiffWorkunit.enter=684844`、`pc5b10eb=3440`、`pc5b1120=650412`、
`pc5510e0=30992` が出た。

r1670 追加後の全体スキャンは 1678 files / 2533 rows / 1248 desktop-visible
rows / 945 interrupt-safe rows / 879 xHCI-safe rows / parse error 0。最速は
更新なしで、classifier 最速 r1264 8519 ms、raw practical first-diff 最速
r1652 run 2 11207 ms、promotion-eligible 明示 xHCI-safe 最速 r1577 run 6
12326 ms のまま。promotion-eligible gap は G2 に +4326 ms、G5 に +7326 ms、
native 比 4.49x、2x-native target に +6832 ms。

結論更新: post-diff envelope は実在し、実行量は `0x7df4495b1120` が支配的。
`0x7df4495510e0` は same-family の小さめ body、`0x7df4495b10eb` は
boundary/setup body として扱う。次は counting ではなく、
`5b10eb -> 5b1120` region の larger exact-template scaffold と別 gate の
`5510e0` body へ進む。single-PC local loop や scalar budget retune は本線から
外す。

## 2026-05-25 r1671 post-diff exact-template probe stats

r1671 では QEMU source 変更前に step16 fork
`/home/kokoa/src/qemu-upstream-wasm64-step16-postdiff-exact-template-probe-fork-20260525`
を作成し、default-off の
`QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_PROBE=1` を追加した。制御フローは変更せず、
`0x7df4495b1120` と `0x7df4495510e0` が exact-template predicate に一致するか
だけを数える。`0x7df4495b10eb` は boundary/setup entry counter として残した。

検証は `git diff --check`、新規 worker-runtime configure、
`ninja qemu-system-x86_64.js`、
`run-measure-r1671-postdiff-exact-template-probe.sh` の `bash -n`、
default-off smoke、opt-in smoke まで通過。served artifact は JS
`448607458412c32e036ef53f5593531c54dc2e8852488377c8768bafe86ce382`、Wasm
`444c2233541167b10d472282eb424c3e146ed3408992e51fceb2b83b0a71f803`。summary は
`measurements/qemu-wasm64/2026-05-25/qemu-postdiff-exact-template-probe-r1671.md`。

default-off smoke は desktop 8911 ms、first-diff 13614 ms、OK-signal
13747 ms、`desktop-visible` / `okSignal=true`。opt-in probe smoke は desktop
7377 ms、first-diff 14730 ms、OK-signal 14873 ms、同じく
`desktop-visible` / `okSignal=true`。opt-in の `workerAfter.wasmTb` には
`postdiffWorkunit.enter=684844`、`pc5b10eb=3440`、`pc5b1120=650412`、
`pc5510e0=30992` が出た。

exact-template probe は `0x7df4495b1120` が 650412 enter / 650138 all-hit /
274 miss、all-hit 99.958%。`0x7df4495510e0` は 30992 enter / 30992 all-hit /
0 miss、all-hit 100.000%。このため `5510e0` は clean な body gate 候補、
`5b1120` は guarded fallback 付きなら高速化対象にできる候補として扱う。

r1671 追加後の全体スキャンは 1680 files / 2535 rows / 1250 desktop-visible
rows / 947 interrupt-safe rows / 881 xHCI-safe rows / parse error 0。最速は
更新なしで、classifier 最速 r1264 8519 ms、raw practical first-diff 最速
r1652 run 2 11207 ms、promotion-eligible 明示 xHCI-safe 最速 r1577 run 6
12326 ms のまま。promotion-eligible gap は G2 に +4326 ms、G5 に +7326 ms、
native 比 4.49x、2x-native target に +6832 ms。

結論更新: r1671 で predicate counting から guarded exact-template 実装へ進む
根拠は揃った。次の QEMU source fork は `5b1120` と `5510e0` の all-hit body を
consume し、miss は既存生成へ fallback する fast path を作る。`5b10eb` はまだ
large mixed setup/boundary なので、先に body 側を閉じる。

## 2026-05-25 r1672 post-diff exact-template fastpath rejection

r1672 creates the step17 QEMU source fork
`/home/kokoa/src/qemu-upstream-wasm64-step17-postdiff-exact-template-fastpath-fork-20260525`
and adds a default-off guarded exact-template fast path for
`0x7df4495b1120` and `0x7df4495510e0`.  `git diff --check` and
`ninja qemu-system-x86_64.js` pass.  The default-off artifact is safe:
desktop 8400 ms, first-diff 13567 ms, OK-signal 13715 ms,
`desktop-visible`, `okSignal=true`.

The opt-in fast path is rejected.  The full resume diagnostic reaches desktop
at 7368 ms but times out at 120971 ms in `sysprep-dialog-open`, with
`okSignal=false`.  Its counters are `postdiffWorkunit.enter=12480`,
`pc5b10eb=610`, `pc5b1120=11870`, and `pc5510e0=0`.  The `5b1120` local-v128
clone is executed (`workunitLocalV128Packed=11870`) and branches
(`workunitAuthoritativeTakenResumeCurrent=11260`,
`workunitAuthoritativeFallthroughExit=610`), so the first clone body is not
merely dead code.

The PC1-only direct-loop64 diagnostic also times out at 121125 ms.  Trace
records reach `0x7df4495510e0`, but no `pc5510e0` counter is synced before the
stall.  Therefore the current root cause is narrower than "PC2 clone is bad":
the suspect contract is the state handed from the prologue-injected `5b1120`
clone through the `5b11ba`/`5510e0` transition.  Next investigation should
compare env/global state at `5b11ba` and `5510e0` against the proven r1656
target-PC scaffold before cloning PC2 or widening the exact-template region.

The all-up measurement snapshot after r1672 is 1688 files / 2543 rows /
1251 desktop-visible / 948 interrupt-safe / 882 xHCI-safe / 0 parse errors.
Fastest rows remain unchanged: diagnostic classifier r1264 at 8519 ms, raw
practical r1652 run 2 at 11207 ms but non-promotion-eligible because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  The
promotion-eligible gap is still +4326 ms vs G2 8000 ms, +7326 ms vs G5
5000 ms, 4.49x native, and +6832 ms vs the 2x-native 5494 ms target.

## 2026-05-25 r1673 post-diff state-contract diagnostics

r1673 forks r1672 into
`/home/kokoa/src/qemu-upstream-wasm64-step18-postdiff-state-contract-diagnostics-fork-20260525`
and keeps the new probes default-off.  The added diagnostic samples
`5b1120`, `5b11ba`, `5b11dd`, `551000`, `5510a1`, `5510c3`, and `5510e0`
entry/after state so the rejected r1672 fastpath can be localized without
promoting it.

The default-off diagnostic artifact is safe but not faster: desktop 8407 ms,
first-diff 15913 ms, OK-signal 16049 ms, `desktop-visible`, `okSignal=true`.
The PC1-only fastpath still fails: desktop 7383 ms, timeout 46032 ms,
`sysprep-dialog-open`, `okSignal=false`, with `postdiffWorkunit.enter=12480`,
`pc5b10eb=610`, `pc5b1120=11870`, and `pc5510e0=0`.  The PC1-only
fallthrough-clean variant also fails: desktop 8400 ms, timeout 45943 ms,
`sysprep-dialog-open`, `okSignal=false`.

The clean run rules out the simple `env[-16]` residual hypothesis.  At the last
`0x7df4495510e0` entry, `env[-16]=0`, but `rdx=0x13a` is already wrong.  The
sampled transition shows `5b11ba -> 5b11dd` still has pointer-like
`rdx=0x22eb2592b74`, then `551000` starts with `rdx=0xe9` and returns to
`5510a1` with `rdx=0x13a`; that bad value persists into `5510e0`.  Therefore
the remaining contract break is the later `551000` region or its cross-region
entry contract, not merely the `5b1120` clone tail.

The all-up measurement snapshot after r1673 is 1691 files / 2546 rows /
1252 desktop-visible / 949 interrupt-safe / 883 xHCI-safe / 0 parse errors.
Fastest rows remain unchanged: diagnostic classifier r1264 at 8519 ms
(+519 vs G2, +3519 vs G5), raw practical first-diff r1652 run 2 at 11207 ms
(+3207 vs G2, +6207 vs G5) but non-promotion-eligible because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms
(+4326 vs G2, +7326 vs G5, 4.49x native, +6832 ms vs the 2x-native target).

Conclusion: r1673 is a diagnostic checkpoint only.  The next root-cause step
should compare or reconstruct the `0x7df449551000` entry contract against the
proven r1656 target-PC scaffold before cloning PC2 or widening the template.

## 2026-05-25 r1674 first/last state diagnostics

r1674 forks r1673 into
`/home/kokoa/src/qemu-upstream-wasm64-step19-postdiff-state-firstlast-diagnostics-fork-20260525`
and keeps the diagnostic default-off.  The new state sampler retains the first
and last sample for each `pc:stage`, plus early samples.  During this pass a
real source bug was found: `QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH_PC2=0`
was not honored by `wasm64_postdiff_exact_fastpath_tag_for_tb()`, so the prior
"PC1-only" run still emitted the PC2 clone.  r1674 fixes that gate and reruns
the comparison.

The default-off row remains safe: desktop 8909 ms, first-diff 14728 ms,
OK-signal 14884 ms, `desktop-visible`, `okSignal=true`.  The fixed PC1-only
clean fastpath is also safe but not faster: desktop 8908 ms, first-diff
12432 ms, OK-signal 19039 ms, `desktop-visible`, `okSignal=true`, with
`pc5510e0=31188`.  Enabling both PC1 and PC2 on the fixed build reproduces the
failure: desktop 8384 ms, timeout 45854 ms, `sysprep-dialog-open`,
`okSignal=false`, with `postdiffWorkunit.enter=12480`, `pc5b1120=11870`, and
`pc5510e0=0`.

The first/last samples correct the r1673 interpretation.  The first
`0x7df4495510e0` entry has `rdx=0x13a` in default-off, fixed PC1-only, and
PC1+PC2.  Default-off and fixed PC1-only both immediately record
`5510e0:after` from that state, while PC1+PC2 stops at `5510e0:entry` and
never records `5510e0:after`.  Therefore `rdx=0x13a` at the first `5510e0`
entry is normal for that point; the unsafe part is the generated PC2
clone/return-side-effect contract.

The all-up measurement snapshot after r1674 is 1694 files / 2549 rows /
1254 desktop-visible / 951 interrupt-safe / 885 xHCI-safe / 0 parse errors.
Fastest rows remain unchanged: diagnostic classifier r1264 at 8519 ms,
raw practical r1652 run 2 at 11207 ms but non-promotion-eligible because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  The
promotion-eligible gap is still +4326 ms vs G2 8000 ms, +7326 ms vs G5
5000 ms, 4.49x native, and +6832 ms vs the 2x-native 5494 ms target.

Conclusion: r1674 is not promotable.  PC1-only can remain a safe diagnostic
checkpoint, but the next root-cause work should isolate the PC2 generated clone
return/side-effect contract before widening the post-diff exact template.

## 2026-05-25 r1675 PC2 clone progress localization

r1675 forks r1674 into
`/home/kokoa/src/qemu-upstream-wasm64-step20-postdiff-pc2-clone-progress-diagnostics-fork-20260525`
and instruments the generated `0x7df4495510e0` PC2 clone with progress stages:
enter, after-loads, after-SIMD, after-store, taken-exit, and fallthrough-exit.

The first valid PC1+PC2 diagnostic clicked the visible display and reproduced
the r1674 stop as an immediate Wasm memory trap.  The state sampler recorded
one `pc2-clone-enter` sample and no `pc2-clone-after-loads`, with
`postdiffWorkunit.enter=12480`, `pc5b1120=11870`, and `pc5510e0=0`.  That
places the failure between the clone entry probe and the first load group.

The implementation bug was in the PC2 custom preprobe, not in the SIMD body:
`wasm64_postdiff_exact_probe_addr_local()` checked the TLB hit but wrote the
translated host address to `TMP64_LOCAL_1_IDX`, leaving
`EXACT_PREPROBE_RAX_HOST_LOCAL_IDX`, `EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX`,
and `EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX` as guest addresses for the clone.
The PC1 preprobe already overwrites the same locals with host addresses.  r1675
changes the PC2 helper to store the translated host address back into the same
local, matching the PC1 contract.

After that fix, the lightweight worker diagnostic reports no runtime errors and
the PC2 clone reaches all stages in the 45 s window:

- `postdiffWorkunit.enter=737552`, `pc5b10eb=3966`,
  `pc5b1120=702202`, `pc5510e0=31384`.
- `pc2-clone-enter=31384`, `pc2-clone-after-loads=31384`,
  `pc2-clone-after-simd=31384`, `pc2-clone-after-store=31384`,
  `pc2-clone-exit-taken=31256`, `pc2-clone-exit-fallthrough=128`.
- `workunitLocalV128Packed=700835`, authoritative PC2 enter/store `31384`,
  taken exits `31256`, and fallthrough exits `128`.

This revises the r1674 conclusion: the failing component was the PC2
preprobe-to-clone host-address contract.  At this point the worker diagnostic
proved the local clone could execute, but did not yet prove a promotable
practical row.

The fixed PC1+PC2 artifact was then run through a recreated full
`system-prep-ok`-shape runner.  Because the original runner had been lost, this
check used `measure-system-prep-ok-lite.mjs`: it keeps the historical OK click
guest coordinate `(545,499)` and writes compatible `results` / `stats`, but it
is heavier because it classifies Playwright screenshots.  A same-runner r1674
default-off calibration produced desktop 8915 ms and transition/OK 21789 ms.
The r1675 fixed PC1+PC2 row reached OK with no page/runtime errors, but was
slower: desktop 8774 ms and transition/OK 25747 ms.

Full r1675 counters at OK were `postdiffWorkunit.enter=684844`,
`pc5b10eb=3440`, `pc5b1120=650412`, `pc5510e0=30992`,
`workunitLocalV128Packed=650128`, PC2 authoritative enter/store
`30992` / `681120`, taken exits `30868`, and fallthrough exits `3561`.

The diagnostic full row still included state/progress sampling overhead.  A
production-ish repeat3 with the same host-local fix but without state/progress
diagnostics or work-unit counters was all `desktop-visible`, `okSignal=true`,
and error-free: transition times were 15200, 13531, and 15619 ms, with
corresponding OK times 15200, 16590, and 15619 ms.  This confirms the
host-address contract fix is correct and that the heavy diagnostic hooks caused
most of the 25747 ms full-diagnostic row.  The production-ish PC1+PC2 path is
still not a performance promotion; the practical fastest rows remain unchanged.

The recreated runner was calibrated against the remaining r1652 direct-loop64
served artifact.  r1652 lite repeat3 was all OK at transition/OK 14687, 16764,
and 15039 ms; r1675 production-ish is therefore competitive under the same
runner, with a better best transition (13531 ms) but worse OK median
(15619 ms).  Adding same-TB loop budget 64 to r1675 was safe but slower
(14884, 19426, 21381 ms), so the next r1675 direction should not be that knob.

## 2026-05-25 r1676 PC2 taken resume-current negative result

r1676 forks r1675 into
`/home/kokoa/src/qemu-upstream-wasm64-step21-postdiff-pc2-taken-resume-fork-20260525`
and adds the default-off
`QEMU_WASM64_POSTDIFF_PC2_TAKEN_RESUME_CURRENT` path.  The PC2 clone taken edge
now can store the taken RIP, sync RAX/RCX globals from env, record
`pc2-clone-resume-current-taken`, and return `WASM64_TB_RESUME_CURRENT`
instead of `exit_tb(0)`.

The build artifact is served from
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1676-postdiff-pc2-taken-resume`
with JS sha256
`fa167b43b526d10d05762fa8f89e0404a6f38deede69cc225bb66794195bb571` and Wasm
sha256
`3f51929f88e17eeb89c02225bcb848b5493c645a063ecd2d4bc139746f7abcea`.
The successful build used the known
`PKG_CONFIG_PATH=/builddeps/target/lib/pkgconfig` worker-runtime dependency
shape; omitting it reproduced the expected `zlib.h` build failure.

The worker diagnostic reached the new PC2 resume-current stage with no
page/runtime errors: PC2 progress was `enter=20988`,
`after-loads=20988`, `after-simd=20988`, `after-store=20988`,
`resume-current-taken=20902`, and `exit-fallthrough=86`.  This proves the
return-side contract is not immediately unsafe.

The throughput signal is negative.  In the same 45 s window r1676 recorded
`postdiffWorkunit.enter=309238`, `pc5510e0=20988`, and local-v128 packed
`285562`, far below the r1675 host-local fixed diagnostic
(`postdiffWorkunit.enter=737552`, `pc5510e0=31384`, local-v128 packed
`700835`).  The full production-ish row is safe but slow: desktop `7692 ms`,
transition/OK `19827 ms`, `desktop-visible`, `okSignal=true`, no errors.  That
is slower than every r1675 production-ish repeat under the same recreated
runner (`13531`, `15200`, `15619` ms), so PC2 taken resume-current should be
treated as a negative branch unless a new resume-boundary-cost hypothesis
appears.

A final no-source r1675 calibration combined the PC2 host-local fixed
production-ish path with the PC1 taken-direct-loop64 flags that were missing
from the earlier same-TB budget64 negative control.  It stayed safe
(`desktop-visible`, `okSignal=true`, no errors) and improved first-diff
transition slightly to `13032 ms`, but OK confirmation took `18082 ms`.  The
all-up fastest rows therefore remain unchanged: diagnostic classifier r1264 at
8519 ms, raw practical r1652 run 2 at 11207 ms but non-promotion-eligible
because `okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.
The latest strict scan is 1703 `system-prep-ok*.json` files / 2558 rows /
1263 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

The existing `30dd19c0` helper-free store/state exact-template was then stacked
with the r1675 PC1+PC2 host-local fixed production-ish exact fastpath without a
new source fork.  The combined URL-only repeat3 stayed safe
(`desktop-visible`, `okSignal=true`, no errors) at transition
12945 / 15285 / 19222 ms and OK signal 15812 / 15285 / 20667 ms.  This is the
best r1675-family first-diff so far, but not an all-up fastest update: it is
still behind r1652's raw 11207 ms first-diff and behind r1577's
promotion-eligible 12326 ms OK row.  Latest strict scan after keeping only the
three run-suffixed rows is 1706 files / 2561 rows / 1266 desktop-visible rows /
0 parse errors / 1 legacy no-results file.  The result reinforces the current
root-cause direction: independent single-PC exact-template substitutions are
safe but insufficient; the next fork should target a larger continuation shape
through the post-diff guest progress path.

r1677 then forks r1676 into
`/home/kokoa/src/qemu-upstream-wasm64-step22-postdiff-pc2-taken-direct-loop-fork-20260525`
and adds default-off `QEMU_WASM64_POSTDIFF_PC2_TAKEN_DIRECT_LOOP`.  The new PC2
clone edge branches back inside the current TB while the same-TB budget remains
and falls back to resume-current on budget exhaustion.  The worker diagnostic
is safe and shows the edge working: `postdiffWorkunit.enter=971402`,
`pc5510e0=41780`, local-v128 packed `923540`,
`workunitAuthoritativeTakenDirectLoop=41120`, and
`pc2-clone-direct-loop-taken=41120`.  This is better local throughput than
r1675/r1676, but the full-lite repeat3 is still slow at transition/OK
16620 / 18707 / 16661 ms.  Latest strict scan is now 1709 files / 2564 rows /
1269 desktop-visible rows / 0 parse errors / 1 legacy no-results file, and the
all-up fastest rows remain unchanged.  Therefore the single PC2 continuation
edge is also ruled out as sufficient; the next redesign must target a larger
post-diff continuation/work-unit shape or a scheduler/guest-progress boundary
that changes the OK tail directly.

The r1677 direct-loop path was then retested with same-TB budget16.  Repeat3
stayed safe (`desktop-visible`, `okSignal=true`, no errors) at transition
12135 / 13413 / 20763 ms and OK signal 13413 / 14658 / 20763 ms
(best/median/worst).  This is a better best first-diff than r1677 budget64 and
r1675 multi-PC, but still not an all-up fastest: it is 928 ms behind r1652's
raw 11207 ms first-diff row, and its best OK signal is 1087 ms behind r1577's
promotion-eligible 12326 ms row.
The latest strict scan, after keeping only the three run-suffixed budget16
rows, is 1712 files / 2567 rows / 1272 desktop-visible rows / 0 parse errors /
1 legacy no-results file.  Date rollover did not occur during this update; the
local time was still 2026-05-25 JST.  The budget retune narrows one sample but
does not change the root-cause conclusion: the long OK tail is outside this
single PC2 direct-loop edge.

The existing `0xfffff80030dd19c0` helper-free store/state exact-template was
then stacked onto the r1677 PC2 direct-loop budget16 condition without a new
source fork.  Repeat3 stayed safe (`desktop-visible`, `okSignal=true`, no
errors), but the timings regressed: transition 26170 / 21338 / 12459 ms and OK
signal 26170 / 21338 / 17758 ms.  The latest strict scan after keeping only the
three run-suffixed stack rows is 1715 files / 2570 rows / 1275
desktop-visible rows / 0 parse errors / 1 legacy no-results file.  Date
rollover still did not occur; the local time was 2026-05-25 JST.  This rules
out the immediate "stack more independent exact PC clones" direction: even the
safer PC2 budget16 shape becomes a 17.8-26.2 s OK-signal path when combined
with the second helper-free target.  The next redesign needs a larger
continuation or scheduler/guest-progress boundary, not another single-PC
exact-template substitution.

The final r1677 no-source sweep changed only the post-input runtime TB budget
on top of the PC2 direct-loop budget16 profile.  RTB 2048 stayed safe but
regressed to transition/OK 22598 / 15820 / 15146 ms, worse than base r1677
budget16.  RTB 2560 had two completed rows at transition 14986 / 13833 ms and
OK signal 14986 / 18871 ms, but the third row remained
`sysprep-dialog-open` and showed a compile storm (`instantiateCalls=161595`,
Wasm total 23624.6 ms).  The latest strict scan is 1721 files / 2576 rows /
1280 desktop-visible rows / 0 parse errors / 1 legacy no-results file.  Date
rollover still did not occur; the local time was 2026-05-25 JST.  The fastest
rows remain unchanged: diagnostic classifier r1264 at 8519 ms, raw practical
r1652 run 2 at 11207 ms but non-promotion because `okSignalMs=18135`, and
promotion-eligible r1577 run 6 at 12326 ms.  This rules out the immediate
runtime-budget retune path; the next source fork should target a larger
continuation/work-unit contract or a scheduler/guest-progress boundary that
changes the OK tail directly.

An additional r1677 boundary diagnostic used existing stats only, with no
source fork.  The diagnostic row stayed safe at desktop 9211 ms, transition
13647 ms, and OK signal 22637 ms, but it showed the shape of the remaining
boundary problem: PC2 direct-loop had `pc2-clone-direct-loop-taken=29351` and
only `pc2-clone-resume-current-taken=1710`, while partial resume stats recorded
678608 samples, all `normal-wasm-instance`,
`same-tb+resume-current+called-wasm`, and `load+store-mmu`.  This points the
dominant resume-current population back to the PC1-side work-unit path, not to
the new PC2 edge.  Combining the existing PC1 direct-loop flag with r1677 PC2
direct-loop was safe but still negative: budget16 reached transition/OK
16211 ms, and budget64 reached transition 12149 ms / OK signal 15240 ms.
Latest strict scan is 1724 files / 2579 rows / 1283 desktop-visible rows /
0 parse errors / 1 legacy no-results file; date rollover still did not occur
and the local time was 2026-05-25 JST.  This rules out the immediate
"PC1+PC2 both direct-loop" control.  The next source fork should generate or
admit a larger multi-PC post-diff work-unit contract, or otherwise change the
scheduler/guest-progress boundary that advances the OK signal, instead of only
reducing outer TCG entries.

The r1677 follow-up LD/ST diagnostic confirmed that the PC1-side continuation
really spans multiple adjacent guest PCs.  The diagnostic row stayed safe at
desktop 8956 ms and transition/OK 30538 ms.  In the `0x5b11ba..0x5b11ff`
window it recorded 22208 LD/ST observations with 99.8829% hit rate, and the
state-contract samples show the path continuing from `0x5b1120` through
`0x5b11ba` and `0x5b11dd` before reaching the later PC2 sequence.  This
strengthens the conclusion that a single PC2 edge or single resume-current
rewrite is not the right unit of optimization.

Step23 then created a source fork at
`/home/kokoa/src/qemu-upstream-wasm64-step23-postdiff-multipc-boundary-fork-20260525`
and added two default-off exit-on-budget controls:
`QEMU_WASM64_TARGET_WORKUNIT_DIRECT_LOOP_EXIT_ON_BUDGET=1` for the PC1-side
target work-unit direct-loop path, and
`QEMU_WASM64_POSTDIFF_PC2_DIRECT_LOOP_EXIT_ON_BUDGET=1` for the PC2 direct-loop
path.  The build succeeded and was served from
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1678-postdiff-directloop-exit-on-budget`.
The default-off control was safe but slow at transition/OK 20764 ms.  With both
exit-on-budget flags enabled, budget64 was also safe but slow at 21032 ms.
Budget16 produced one retained safe best at 14033 ms, but repeats were 19725 ms
and 21378 ms, so it is not a stable or promotable win.

The all-up fastest rows remain unchanged after r1678: diagnostic classifier
r1264 at 8519 ms, raw practical r1652 run 2 at 11207 ms but non-promotion
because `okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.
Latest strict scan after the LD/ST diagnostic and r1678 rows is 1731 files /
2587 rows / 1290 desktop-visible rows / 0 parse errors /
1 legacy no-results file.  Date rollover still did not occur; the local time
was 2026-05-25 JST.  The current root-cause direction is unchanged: the next
implementation should target a larger multi-PC post-diff work-unit body or an
explicit scheduler/guest-progress boundary, not another same-TB budget or
resume-current-return shape.

The same r1678 artifact was then checked with the previously safe PC1
local-v128 batch2 path enabled together with exit-on-budget.  Both URL-only
rows were safe but clearly negative: budget64 reached transition/OK 21492 ms
and budget16 reached 21657 ms.  The combination raises entries, schedules,
timer progress, and instantiate work instead of stabilizing r1678's single-run
14033 ms budget16 best.  This also leaves the all-up fastest rows unchanged.
Latest strict scan is now 1733 files / 2589 rows / 1292 desktop-visible rows /
0 parse errors / 1 legacy no-results file, with local time still 2026-05-25
JST.  The next source-level fork should not retread PC1 batch sizing; it should
either design a real `5b11ba/5b11dd` follow-up body with its separate 11-load /
2-store shape, or move to an explicit scheduler/guest-progress boundary that
changes the OK tail directly.

The completed native TCG-op follow-up probes sharpen that conclusion.  The new
`scripts/qemu-wasm64/probe-native-target-pc-tcg-op.py` dump utility now keeps
all filtered blocks in its JSON/Markdown output.  Replaying the checkpoint with
native QEMU shows `0x7df4495b11ba` as a small helper-free block with 13
optimized TCG ops and two `qemu_st_i64` stores, while `0x7df4495b11dd` is not a
native TB start in this replay.  Targeting the actual follow-up start
`0x7df4495b11cf` yields a 24-op helper-free block with one `qemu_ld_i64`, no
vector ops, and no helper calls.  Therefore the runtime LD/ST diagnostic's
`shapePc=0x7df4495b11dd` 4659-byte, 11-load / 2-store Wasm body is not directly
represented by a native start-PC body in these dumps.  A direct `5b11ba` or
`5b11cf` exact clone would be under-scoped; the next implementation must either
design the separate Wasm follow-up body contract explicitly or switch to the
scheduler/guest-progress boundary redesign.

Current all-up fastest rows remain unchanged after these completed probes:
diagnostic classifier r1264 at 8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x
native, +3025 ms vs the 2x-native target), raw practical first-diff r1652 run 2
at 11207 ms (+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs
2x-native) but non-promotion because `okSignalMs=18135`, and
promotion-eligible r1577 run 6 at 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  No date-rollover refresh was needed:
local time remained 2026-05-25 JST.  The native probes add no
`system-prep-ok*.json` rows, so the strict scan remains 1733 files / 2589 rows
/ 1292 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

r1682 closes the remaining native/browser shape ambiguity.  A new step24 fork
was created from step23 at
`/home/kokoa/src/qemu-upstream-wasm64-step24-postdiff-shape-hist-fork-20260525`
and adds a default-off browser-side `qemuLdstPcShapes` codegen histogram under
the existing `QEMU_WASM64_QEMU_LDST_PC_STATS=1` diagnostic path.  The build
passed and the served artifact was measured with
`scripts/qemu-wasm64/run-measure-r1682-shape-hist-lite.sh`.

The r1682 diagnostic row stayed safe but slow: desktop 10112 ms,
first-low-diff 15939 ms, OK signal 15939 ms, `desktop-visible`, no errors.
Runtime LD/ST stats over `0x7df4495b11ba..0x7df4495b11ff` still report the
hot shape as `shapePc=0x7df4495b11dd`, wasm size 4659 bytes,
`qemuLdCount=11`, `qemuStCount=2`, with 22088 total LD/ST observations and
99.9276% hit rate.  The new per-PC codegen histogram shows why this did not
match native replay: the browser generated three distinct Wasm TB shapes in
the range, `0x7df4495b11ba` as 845 bytes with 0 loads / 2 stores,
`0x7df4495b11cf` as 859 bytes with 1 load / 0 stores, and
`0x7df4495b11dd` as 4659 bytes with 11 loads / 2 stores.

Therefore the root-cause interpretation is now sharper: `5b11ba` and
`5b11cf` are real small native-start/codegen blocks, but they are not the
11-load / 2-store generated-Wasm body.  The missing G2/G5 fix cannot be a
naive exact clone of `5b11ba` or `5b11cf`; it must either target the separate
`5b11dd` generated-Wasm shape as its own body contract, or change the
scheduler / guest-progress boundary so the long OK tail advances directly.

Current all-up fastest rows remain unchanged after r1682: diagnostic
classifier r1264 at 8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native,
+3025 ms vs the 2x-native target), raw practical first-diff r1652 run 2 at
11207 ms (+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs
2x-native) but non-promotion because `okSignalMs=18135`, and
promotion-eligible r1577 run 6 at 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1682 itself is 15939 ms, diagnostic
only, and therefore +7939 ms vs G2, +10939 ms vs G5, about 5.80x native, and
+10445 ms vs 2x-native.

No date-rollover refresh was needed: local time remained 2026-05-25 19:37
JST.  The strict scan now includes the r1682 measurement row: 1734
`system-prep-ok*.json` files / 2590 rows / 1293 desktop-visible rows /
0 parse errors / 1 legacy no-results file.

r1683 adds the missing per-PC helper/op detail for that same browser-generated
shape.  A step25 fork was created from step24 at
`/home/kokoa/src/qemu-upstream-wasm64-step25-postdiff-shape-opstats-fork-20260525`.
It keeps the r1682 diagnostic default-off, extends `qemuLdstPcShapes` with
helper import names and per-TB TCG op histograms, and fixes
`QEMU_WASM64_TCG_OP_STATS` to read the browser/URL JS env during codegen.  The
step25 build passed and was served from
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1683-postdiff-shape-opstats`.

The initial r1683 row proved helper-name capture but had empty `opStats`
because the old op-stats gate did not see URL env at codegen time.  After the
env fix, `opstats2` stayed safe (`desktop-visible`, no errors) at desktop
9134 ms and first-low-diff/OK 26329 ms.  It is slow by design because op-stats
is diagnostic overhead, not a speed path.

The decisive root-cause data is the `5b11dd` shape detail.  The range still
has three generated Wasm TBs: `5b11ba` is 845 bytes with 0 loads / 2 stores,
helper `helper_stq_mmu`, and 27 total ops; `5b11cf` is 859 bytes with
1 load / 0 stores, helper `helper_ldul_mmu`, and 36 total ops; `5b11dd` is
4659 bytes with 11 loads / 2 stores, helpers `helper_stl_mmu`,
`helper_ldq_mmu`, and `helper_ldul_mmu`, and 27 unique / 265 total TCG ops.
The `5b11dd` histogram includes 6 `call`, 3 `qemu_ld2`,
8 `tci_qemu_ld_rrr`, 3 `tci_qemu_ld_rrrs`, and 2 `tci_qemu_st_rrr`.

This rules out the last simple exact-clone interpretation.  The problematic
browser body is helper-inclusive and side-effect-heavy; it is not the small
native `5b11ba` store block, and it is not the small native `5b11cf` load
block.  A useful redesign now has two credible paths: build an explicit
helper-inclusive `5b11dd` body contract with correct fallback and state
commit semantics, or avoid cloning it and instead change the scheduler /
guest-progress boundary that controls the long OK tail.

Current all-up fastest rows remain unchanged after r1683: diagnostic
classifier r1264 at 8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native,
+3025 ms vs the 2x-native target), raw practical first-diff r1652 run 2 at
11207 ms (+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs
2x-native) but non-promotion because `okSignalMs=18135`, and
promotion-eligible r1577 run 6 at 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1683-opstats2 is diagnostic-only at
26329 ms (+18329 ms vs G2, +21329 ms vs G5, about 9.58x native, +20835 ms vs
2x-native).

No date-rollover refresh was needed: local time remained 2026-05-25 19:57
JST.  The strict scan now includes both r1683 rows: 1736
`system-prep-ok*.json` files / 2592 rows / 1295 desktop-visible rows /
0 parse errors / 1 legacy no-results file.

r1684 then used the existing PC-range post-input same-TB loop budget hook
without changing source or rebuilding.  The runner
`scripts/qemu-wasm64/run-measure-r1684-pc-same-tb-budget-lite.sh` reuses the
r1683 served artifact, removes r1683 shape/op-stats overhead, and applies
`QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_LOOP_BUDGET_RANGES` with threshold 1.
The same-artifact control was a long-tail row: desktop 7661 ms, first diff
29355 ms, OK signal 40490 ms, 5504 TCG entries, 181 schedules, HPET delta 71,
and `sameTbLoopReturns=176759` / `sameTbLoopIterations=2587274`.  Exact
`0x7df4495b11dd..0x7df4495b11dd:0` fired 1136 times and cut this to desktop
9179 ms and first diff/OK 14059 ms, with 2304 entries, 82 schedules, HPET delta
23, and `sameTbLoopReturns=79148` / `sameTbLoopIterations=1140530`.  Exact
`5b11dd` budget4 was slower at 14838 ms.  Forcing the dominant same-TB loop PC
`0x7df4495b1120..0x7df4495b1120:0` fired 650412 times and reduced loop work to
24229 returns / 289459 iterations, but increased entries/schedules to 3008/104
and worsened OK to 15473 ms.

r1685 creates the ordered-op version of the same `5b11dd` diagnosis in a new
step26 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step26-postdiff-optrace-fork-20260525`.
The build passed from
`/home/kokoa/src/build-qemu-upstream-wasm64-step26-postdiff-optrace-fork-20260525-worker-runtime-pkgdeps-v2`
after configuring with `PKG_CONFIG_PATH=/builddeps/target/lib/pkgconfig`, and
the served diagnostic artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1685-postdiff-optrace`.
The runner is `scripts/qemu-wasm64/run-measure-r1685-optrace-lite.sh`.

The new default-off selector is `QEMU_WASM64_QEMU_LDST_PC_OP_TRACE=1`, layered
on top of the existing qemu-LD/ST PC shape filter.  It records an ordered
`opTrace` for each selected TB.  The same-artifact control without ordered
optrace was safe but slow at desktop 9230 ms and first diff/OK 25221 ms.
The ordered-op row was also safe but slower at desktop 11662 ms and first
diff/OK 30929 ms.  Both rows are diagnostic-only and do not update any fastest
environment.

The key root-cause result is the explicit `5b11dd` body contract:

- `0x7df4495b11ba`: 845 bytes, 0 qemu loads / 2 qemu stores, helper
  `helper_stq_mmu`, 27 ordered ops.
- `0x7df4495b11cf`: 859 bytes, 1 qemu load / 0 qemu stores, helper
  `helper_ldul_mmu`, 36 ordered ops.
- `0x7df4495b11dd`: 4659 bytes, 11 qemu loads / 2 qemu stores, helpers
  `helper_stl_mmu`, `helper_ldq_mmu`, and `helper_ldul_mmu`, 265 ordered ops,
  not truncated.

The `5b11dd` ordered trace includes qemu store/load boundaries at indices
`11`, `16`, `21`, `27`, `36`, `38`, `40`, `50`, `52`, `54`, `64`, `66`, `68`,
`77`, `101`, and `236`, helper calls at `97`, `121`, `152`, `161`, `223`, and
`231`, then branch/exit handling at `251` and `256-264`.  This removes the
remaining ambiguity: the problematic browser TB is a helper-inclusive
side-effect sequence, not a small exact clone target.  Any direct replacement
must preserve ordered qemu LD/ST/helper side effects and exact fallback/state
commit behavior, while any scheduler redesign must avoid the entries/schedules
growth that made local same-TB clipping and forced dominant-loop boundaries
miss G2/G5.

Current all-up fastest rows remain unchanged after r1685: diagnostic classifier
r1264 at 8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs
2x-native), raw first-diff r1652 run 2 at 11207 ms (+3207 ms vs G2,
+6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native) but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms
(+4326 ms vs G2, +7326 ms vs G5, 4.49x native, +6832 ms vs 2x-native).  r1685
control and optrace are diagnostic-only at 25221 ms and 30929 ms.  No
date-rollover refresh was needed because local time was still 2026-05-25 JST;
the same-day strict scan after r1685 is 1742 `system-prep-ok*.json` files /
2597 rows / 1301 desktop-visible rows / 0 parse errors / 1 legacy no-results
file.

r1686 rechecked the existing helper checkpoint boundary mechanisms against the
current postdiff fastpath without changing source.  The runner
`scripts/qemu-wasm64/run-measure-r1686-helper-checkpoint-lite.sh` reuses the
r1685 served artifact but removes qemu-LD/ST shape/optrace diagnostics.  The
stats-free baseline completed at desktop 9198 ms and first diff/OK 14001 ms,
which is still slower than the promotion-eligible r1577 row.

The checkpoint variants reject the simple "split around helper calls" redesign:

- `QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL=1` reached a first diff at
  69468 ms but never got an OK signal.  It created 61014 TCG entries,
  1916 schedules, 1951017 same-TB loop returns, and 45490 recorded
  `same-tb+resume-current+called-wasm` resumes.
- `QEMU_WASM64_TCG_SPLIT_STORE_AFTER_LOAD_HELPER=1` left the Sysprep dialog
  open with no transition.  It recorded 77570
  `same-tb+resume-current+called-wasm` resumes.
- `QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS=1` reached a visual
  diff at 10115 ms but never got an OK signal and raised TCG work to
  101216 entries / 3173 schedules / 4049111 same-TB loop returns.

This confirms the r1685 interpretation in the current artifact: the
helper-inclusive `5b11dd` body cannot be repaired by placing resume-current
checkpoints around the existing load/store helper boundaries.  Store
checkpointing creates scheduler churn, load-side checkpointing is still unsafe
for OK completion, and pre-store splitting breaks progress.  A valid redesign
must either keep the helper-inclusive continuation state within a larger
translation unit, or use a guest-progress policy that does not multiply
entries/schedules and same-TB loop returns.

Fastest rows remain unchanged after r1686: classifier r1264 8519 ms, raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`,
and promotion-eligible r1577 run 6 12326 ms.  No date-rollover refresh was
needed because local time was still 2026-05-25 JST.  The same-day strict scan
after r1686 is 1746 `system-prep-ok*.json` files / 2601 rows /
1302 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

r1687 then checked the other branch of the r1686 conclusion: non-checkpoint
guest-progress policy retuning.  The runner
`scripts/qemu-wasm64/run-measure-r1687-guest-progress-policy-lite.sh` reuses
the r1685 served artifact and varies only same-TB loop budget, post-input
runtime TB budget, and HPET-after-pointer-up period.  All rows were safe
`desktop-visible`, but none improved the practical fastest.

The same-TB loop budget sweep was negative: baseline repeat
`same16-runtime2304-hpet150` was 14868 ms, while same8 was 15814 ms, same32 was
18052 ms, and same64 was 16746 ms.  Runtime budget retuning was also negative:
runtime1152 was the best r1687 row at 14610 ms but still slower than r1686
baseline and r1577, while runtime4608 was 16643 ms.  HPET 100/250 ms were
19484/19674 ms.

This removes the simple scalar policy explanation.  The remaining G2/G5 gap is
not closed by moving the existing scheduler loop budget, runtime budget, or
post-pointer-up HPET period.  Combined with r1685/r1686, the next credible path
is a real larger-TU/helper-inclusive continuation contract or a new
guest-progress mechanism that changes the execution model, not further tuning
of the current same-TB/runtime/HPET knobs.

Fastest rows remain unchanged after r1687: classifier r1264 8519 ms, raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`,
and promotion-eligible r1577 run 6 12326 ms.  The best r1687 row at 14610 ms is
+6610 ms vs G2, +9610 ms vs G5, about 5.32x native, and +9116 ms vs 2x-native.
No date-rollover refresh was needed because local time was still
2026-05-25 JST.  The same-day strict scan after r1687 is 1754
`system-prep-ok*.json` files / 2609 rows / 1310 desktop-visible rows /
0 parse errors / 1 legacy no-results file.

r1688 adds a default-off qemu LD/ST PC-split diagnostic in a new step27 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step27-qemu-ldst-pc-split-stats-fork-20260525`.
The flag is `QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS=1`; it reuses the existing
`QEMU_WASM64_QEMU_LDST_PC_STATS` PC range and writes up to eight per-PC rows to
`stats.wasmTb.qemuLdstPcSplit`.  The worker-runtime build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step27-qemu-ldst-pc-split-stats-fork-20260525-worker-runtime-pkgdeps`,
and the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1688-ldst-pc-split-stats`
with JS sha256
`8f4c122bb1742a900ac39fd363aa8704b6038537dc41cba8fa7760004057a61c` and Wasm
sha256 `83a75dad7fda0df1b76e9393f73ba596f62c20bc389106842295b9be1988bc2a`.

The r1688 splitstats row is diagnostic-only and slow: desktop 10204 ms,
transition 26347 ms, OK signal 45298 ms, desktop-visible, no errors,
6464 TCG entries, 212 schedules, 202 host yields, `timerProgress=3056`, and
12967 Wasm instantiates / 2237.490 ms.  The aggregate selected qemu LD/ST range
records `ldHit=29015`, `ldMiss=37`, `stHit=19575`, `stMiss=27`, total 48654,
and 99.868% hits.  The split rows show:

- `0x7df4495b11ba`: `stHit=15725`, `stMiss=27`, total 15752, 99.829% hits.
- `0x7df4495b11cf`: `ldHit=7877`, no misses, total 7877, 100% hits.
- `0x7df4495b11dd`: `ldHit=21138`, `ldMiss=37`, `stHit=3850`, total 25025,
  99.852% hits.

This refines the r1685/r1686 conclusion.  The selected qemu LD/ST slow-path
misses are rare, all load misses are in `5b11dd`, all store misses are in
`5b11ba`, and `5b11cf` is all-hit.  The next direct-execution redesign should
therefore bias toward an all-hit larger-TU/direct replacement with an explicit
miss fallback and exact side-effect ordering, rather than inlining the full
helper slow path into the hot continuation.

Fastest rows remain unchanged after r1688: diagnostic classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1688 itself is far behind the targets:
transition +18347 ms vs G2 and +21347 ms vs G5; OK signal +37298 ms vs G2 and
+40298 ms vs G5.  No date-rollover refresh was needed because local time was
still 2026-05-25 JST.  The same-day strict scan after r1688 is 1755
`system-prep-ok*.json` files / 2610 rows / 1311 desktop-visible rows /
0 parse errors / 1 legacy no-results file.

r1689 adds the next default-off qemu LD/ST diagnostic in a step28 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step28-qemu-ldst-ordinal-stats-fork-20260525`.
The flag is `QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS=1`, layered on the same
PC range and PC-split slots.  It records qemu LD/ST hit/miss by guest PC and
qemu LD/ST ordinal under `stats.wasmTb.qemuLdstPcOrdinal`; the shape signature
cap is also raised to 16 so `5b11dd` is no longer truncated.

The worker-runtime build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step28-qemu-ldst-ordinal-stats-fork-20260525-worker-runtime-pkgdeps`,
and the served diagnostic artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1689-ldst-ordinal-stats`
with JS sha256
`bde13b1245a834093fafb3283d434b7ada8f08376533f718dd232f4998b0c92b` and Wasm
sha256 `973b2e13055d8ebad901846f7272e3e224e0416d89e9ce76b6aa560dbe0ea363`.
The runner is
`scripts/qemu-wasm64/run-measure-r1689-ldst-ordinal-stats-lite.sh`.

The r1689 ordinalstats row is diagnostic-only and slow: desktop/sysprep-dialog
detection 12461 ms, first display transition 43652 ms, no OK signal within
the measurement window, `finalStatus=called-run`, no errors, 5861 TCG entries,
193 schedules, 184 host yields, `timerProgress=4517`, and 126117 Wasm
instantiates / 22592.300 ms.  It does not update any fastest environment.

The key root-cause result is the ordinal-level miss distribution:

- `0x7df4495b11ba`: store ordinal 0 has 1161 hits / 6 misses; store ordinal
  1 is all-hit.
- `0x7df4495b11cf`: load ordinal 0 is all-hit.
- `0x7df4495b11dd`: load ordinal 4 has 1397 hits / 2 misses, load ordinal
  10 has 1393 hits / 6 misses, and load ordinal 11 has 1391 hits / 8 misses.
  All other `5b11dd` qemu LD/ST ordinals are all-hit, including stores
  ordinal 0 and ordinal 12.

The complete `5b11dd` qemu LD/ST signature is:
`st32 r4`, `ld64 r4`, `ld32 r3`, `ld64 r2`, `ld64/mop131 r6+0`,
`ld64/mop227 r6+8`, `ld64/mop131 r6+0`, `ld64/mop227 r6+8`,
`ld64/mop131 r5+0`, `ld64/mop227 r5+8`, `ld32 r4`, `ld32 r4`, `st32 r3`.
This means a credible direct body should be guarded as an all-hit path with
explicit fallback only around `5b11ba` store ordinal 0 and `5b11dd` load
ordinals 4/10/11, rather than trying to inline every helper slow path.

Fastest rows remain unchanged after r1689: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1689 itself is diagnostic-only:
transition +35652 ms vs G2 and +38652 ms vs G5, about 15.89x native, and
+38158 ms vs 2x-native.  No date-rollover refresh was needed because local
time was still 2026-05-25 JST; the same-day strict scan after r1689 is 1756
`system-prep-ok*.json` files / 2611 rows / 1311 desktop-visible rows /
0 parse errors / 1 legacy no-results file.

## 2026-05-25 r1690 selected-PC operand trace result

r1690 adds the missing operand layer for the selected qemu LD/ST trace in the
step29 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step29-qemu-op-arg-trace-fork-20260525`.
The new default-off flag is `QEMU_WASM64_QEMU_LDST_PC_OP_ARG_TRACE=1`, layered
on the same `0x7df4495b11ba..0x7df4495b11ff` shape/ordinal range.  The build
passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step29-qemu-op-arg-trace-fork-20260525-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1690-op-arg-trace`, with JS
sha256 `9cffb91b12009702bf01a582a616d6d14d1dd96725c5da4f654859e465c5be0e`
and Wasm sha256
`b7dd6e16f7f66e0e8db5164dbfef11bb3802bfcc07ea51f4c8f1099394756030`.

The r1690 diagnostic row is intentionally not a fastest row: desktop/dialog
detection 8868 ms, first display transition 40882 ms, no OK signal in the
shortened 60 s OK window, `finalStatus=called-run`, no errors, 4864 TCG
entries, 161 schedules, 152 host yields, and 11477 Wasm instantiates /
2213.415 ms.  The important result is that operand capture is complete:
`opTraceLen == opArgTraceLen` and no truncation for all three selected PCs.

Direct-body operands now known:

- `5b11ba`: store ordinal 0 is `st_rrr data=r4 addr=r3 oi=0x14062`
  and is the only miss-prone store; store ordinal 1 is
  `st_rrr data=r3 addr=r2 oi=0x14062` and is all-hit.
- `5b11cf`: the all-hit load is `ld_rrr data=r2 addr=r2 oi=0x14042`.
- `5b11dd`: scalar prefix is `st r5/r4 oi=0x14042`, then
  `ld r4/r4 oi=0x14062`, `ld r3/r3 oi=0x14042`, and
  `ld r2/r2 oi=0x14062`.  The three qemu_ld2 pairs use
  `(r7,r8,addr=r6,oi=0x15082)`, repeated once, then
  `(r6,r7,addr=r5,oi=0x15082)`; their fallback halves are
  `oi=0x15062 +0` and `oi=0x15c62 +8`.  The two late miss-prone scalar loads
  are separate `ld_rrr data=r4 addr=r4 oi=0x14042` sites, followed by the final
  all-hit store `st_rrr data=r2 addr=r3 oi=0x14042`.

Root-cause direction after r1690: the next implementation should be a guarded
all-hit direct body for `5b11ba/5b11cf/5b11dd`, not full helper slow-path
inlining.  The fallback boundaries remain the r1689 miss ordinals:
`5b11ba` store ordinal 0 and `5b11dd` load ordinals 4, 10, and 11.  The direct
body must keep ordinal position as part of the contract because `5b11dd`
contains operand-identical late `ld32 r4/r4` sites with different dynamic
positions.

Fastest rows remain unchanged after r1690: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  No date-rollover refresh was needed
because local time was still 2026-05-25 JST; the same-day strict scan after
r1690 is 1757 `system-prep-ok*.json` files / 2612 rows /
1311 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-25 r1691 first guarded 5b11ba direct-body result

r1691 adds the first guarded direct body from the r1690 operand contract in the
step30 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step30-postdiff-guarded-ldst-body-fork-20260525`.
The new opt-in is `QEMU_WASM64_POSTDIFF_5B11BA_DIRECT_BODY=1`.  It only covers
the small `0x7df4495b11ba` store-only block: preprobe the two `stq` targets,
directly store env RAX/RDX on all-hit, preserve the postdiff state/RIP update,
and exit the TB.  The larger `5b11cf/5b11dd` body was deliberately left for a
later step.

The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step30-postdiff-guarded-ldst-body-fork-20260525-worker-runtime-pkgdeps`.
The served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1691-5b11ba-direct-body`,
with JS sha256
`d951c690202dcd85b310ba7e9706a4046adf0d7294c2ce2bdb6e74c003c5fb5f` and Wasm
sha256 `f8af6e849a6ed70f341d2c77a958fb8c8829da1b45f1c7ee6b1289425cf96e0f`.

Measured rows after fixing the served htdocs package:

- `direct-prodish`: 10244 ms desktop/sysprep-dialog detection, 41931 ms first
  display transition, no OK signal, no errors.  `5b11ba` normal qemu store
  probes dropped to 6 total (3 hits / 3 misses), while postdiff state recorded
  4414 `5b11ba` entry/after samples.
- `direct-prodish-run2`: 10239 ms desktop/sysprep-dialog detection, 42563 ms
  transition, no OK signal, no errors.  `5b11ba` normal qemu store probes were
  18 total (9 hits / 9 misses), with 7486 state samples.
- `control-prodish`: same artifact, direct body disabled: 9159 ms detection,
  37375 ms transition, no OK signal, no errors.  `5b11ba` had the normal 4396
  qemu store probes.
- `control-prodish-run2`: 10242 ms detection, 40888 ms transition, no OK
  signal, no errors.  `5b11ba` had 3262 normal qemu store probes.

Root-cause update: the `5b11ba` clone is active and eliminates most of that
block's qemu_st traffic, but it does not improve wall time.  A store-only
direct body is too narrow; remaining `5b11dd` work and guest-progress cadence
still dominate, and the guard/preprobe cost is not amortized enough.  The next
direct-body experiment should either cover the larger `5b11dd` contract or
shift back to a broader guest-progress policy; a small `5b11ba` substitution
alone is not the missing G2/G5 fix.

Fastest rows remain unchanged after r1691: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  No date-rollover refresh was needed
because local time was still 2026-05-25 JST; the same-day strict scan after
r1691 is 1761 `system-prep-ok*.json` files / 2616 rows /
1311 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-25 r1692 5b11dd call-target contract result

r1692 adds call-target decoding to the selected-PC op-arg trace in the step31
fork:
`/home/kokoa/src/qemu-upstream-wasm64-step31-call-target-trace-fork-20260525`.
The trace format now records `format="call"` plus `callFuncIdx`,
`callHelperName`, and `callMode` for normal helper calls, inline XMM calls, and
no-fallback gvec SIMD calls.  The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step31-call-target-trace-fork-20260525-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1692-call-target-trace`,
with JS sha256
`7be4aa0d11ae35bb3000674929d16364691146045c1be69d012c687f125fa497` and Wasm
sha256 `6a37077c1a26fd8de74b57b5ec7ea44b076c23efc5801bc944362f73d1515480`.

The r1692 diagnostic row is not a speed candidate: desktop/sysprep-dialog
detection 9140 ms, first display transition 39218 ms, no OK signal in the
shortened 60 s OK window, `finalStatus=called-run`, no errors, 5152 TCG
entries, 171 schedules, 161 host yields, and 11588 Wasm instantiates /
2090.925 ms.

The previously opaque `5b11dd` calls are now named:

- op 97: `punpcklbw_xmm`, inline XMM.
- op 121: `punpcklbw_xmm`, inline XMM.
- op 152: `pshuflw_xmm`, inline XMM.
- op 161: `gvec_mul16`, inline gvec no-fallback.
- op 223: `gvec_usadd8`, inline gvec no-fallback.
- op 231: `packuswb_xmm`, inline XMM.

Root-cause update after r1692: `5b11dd` is no longer an arbitrary
helper-inclusive clone problem.  Under the current prod-ish flags, the
non-LD/ST calls are already deterministic SIMD inline paths.  A credible direct
body now needs to preprobe/consume the known qemu LD/ST sequence, then emit the
known SIMD sequence directly.  This is still a large body and should be forked
before implementation, but the remaining unknowns are now operand/register
translation and guard/fallback placement, not missing helper identities.

Fastest rows remain unchanged after r1692: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  No date-rollover refresh was needed
because local time was still 2026-05-25 JST; the same-day strict scan after
r1692 is 1762 `system-prep-ok*.json` files / 2617 rows /
1311 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-25 r1693 5b11dd staged all-hit preprobe result

r1693 adds a default-off, preprobe-only step32 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step32-5b11dd-staged-preprobe-fork-20260525`.
`QEMU_WASM64_POSTDIFF_5B11DD_STAGED_PREPROBE=1` checks the full `5b11dd`
qemu LD/ST address contract without replacing the body.  It handles the
dependency that r1692 exposed: final RAX/RDX data probes cannot be computed
until the RBP-relative stack loads have hit and produced the guest pointers.
The preprobe therefore checks the RBP-relative stack accesses and RIP-relative
constant pairs first, then directly reads the RBP-derived RAX/RDX values only
inside an all-hit guard, and finally probes the 32-bit RAX/RDX data load/store
addresses.  The original TCG body still runs afterward.

The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step32-5b11dd-staged-preprobe-fork-20260525-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1693-5b11dd-staged-preprobe`.
JS sha256 is
`3c4aeab954d3f594cbf718050edec64baf0d40aaa2b77301ddaf476202e91785` and Wasm
sha256 is
`7f5c06691aa26eea8dd130b129121d75fb18a1d6f533bf4074cd03302f3158d2`.

Measured rows:

- `staged-preprobe-prodish`: detection 10547 ms, transition 43019 ms, no OK
  signal, no errors.  `postdiffExactProbe.pc5b11dd` entered 1399 times with
  1393 all-hit and 6 miss cases, or 99.57% all-hit.
- `control-prodish`: same artifact with staged preprobe disabled: detection
  9190 ms, transition 44614 ms, no OK signal, no errors.

Root-cause update after r1693: the `5b11dd` address-resolution side is no
longer speculative.  Almost every observed entry can be guarded into a direct
body, while the few misses can safely fall back to the existing TCG path.  The
remaining implementation risk is now the 4-byte tail SIMD/state clone itself:
`5b11dd` is not the same as the existing 16-byte `5b1120` workunit because it
loads/stores 32-bit data and advances RAX/RDX by 4.  A direct body should use
the staged all-hit guard, emit the known inline SIMD sequence for the low
32-bit tail, store the final 32-bit result directly, then update RAX/RDX/RIP
and condition state exactly like the original body.

Fastest rows remain unchanged after r1693: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1693's best detection row is the
control row at 9190 ms but remains sysprep-dialog/no-OK; the staged-preprobe
row is 10547 ms and its display transition is 43019 ms.  No date-rollover
refresh was needed because local time was still 2026-05-25 JST.  The same-day
strict scan after r1693 is 1764 `system-prep-ok*.json` files / 2619 rows /
2619 desktop-visible rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1694 guarded 5b11dd direct body result

r1694 adds the first guarded direct replacement for the full `5b11dd` tail in
the step33 fork:
`/home/kokoa/src/qemu-upstream-wasm64-step33-5b11dd-direct-body-fork-20260525`.
It is default-off behind `QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY=1`, which
also enables the staged all-hit preprobe.  The direct path uses the r1693
address contract, emits the low-32-bit tail SIMD sequence inline, performs the
direct 32-bit store, updates RAX/RDX/CC/RIP, syncs globals, and exits the TB.
Probe misses continue through the normal TCG fallback.

The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step33-5b11dd-direct-body-fork-20260525-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1694-5b11dd-direct-body`.
JS sha256 is
`17250fb2362cdeaf2f6c624ba29cd31e1698e9f08650f5a4e20faa4b4ef1da91` and Wasm
sha256 is
`9ddd14188baa2896433881bac08b31c336e15c6e8bd687fbb1ef31682f5c05dc`.

Measured rows:

- `direct-prodish`: desktop 10186 ms, OK transition 46664 ms, final
  `desktop-visible`, no errors.  `pc5b11dd` all-hit was 1128/1136, or 99.30%.
- `direct-prodish-run2`: desktop 9391 ms, OK transition 45956 ms, final
  `desktop-visible`, no errors.  `pc5b11dd` all-hit was 1126/1136, or 99.12%.
- `control-prodish`: direct/staged flags disabled: desktop 10268 ms,
  transition 40784 ms, no OK signal, final `sysprep-dialog-open`, no errors.
- `staged-preprobe-prodish`: staged only: desktop 10433 ms, no >=5% display
  transition, no OK signal, final `sysprep-dialog-open`, no errors.
  `pc5b11dd` all-hit was 1654/1662, or 99.52%.

Root-cause update after r1694: the `5b11dd` body clone is no longer merely an
address-resolution theory.  The direct-body variant is the only r1694 row that
reaches the clean desktop/OK signal, and it reproduces in a second run.  It is
still not a performance promotion because OK transition remains 45956-46664 ms;
control/staged rows remain stuck in the sysprep dialog.  The next question is
therefore downstream of the cloned `5b11dd` exit: why the direct body can make
progress to OK, but only after tens of seconds of later guest execution.

Fastest rows after the 2026-05-26 date-rollover refresh remain: classifier
r1264 8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs
2x-native), raw first-diff r1652 run 2 11207 ms but non-promotion because
`okSignalMs=18135` (+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs
2x-native), and promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2,
+7326 ms vs G5, 4.49x native, +6832 ms vs 2x-native).  r1694's best OK row is
`direct-prodish-run2` at 45956 ms: +37956 ms vs G2, +40956 ms vs G5, about
16.73x native, and +40462 ms vs 2x-native.  The rollover strict scan after
r1694 is 1768 `system-prep-ok*.json` files / 2623 rows / 2623 desktopMs rows /
0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1695 low-overhead PC2 clone counter result

r1695 creates the step34 fork
`/home/kokoa/src/qemu-upstream-wasm64-step34-pc2-counter-diag-fork-20260526`
before adding default-off PC2 clone stage counters under
`QEMU_WASM64_POSTDIFF_PC2_CLONE_COUNTER_STATS=1`.  The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step34-pc2-counter-diag-fork-20260526-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1695-pc2-counter-diag`.
JS sha256 is
`2cb1351277e16ac6a8c39855701e85c4a8dfe70eb4fc77298a42db86ccfdb322` and Wasm
sha256 is
`3a698ac99dcbe84633e56bbd517cf5da6218039c4f8ad05451737900fd42d066`.

Measured rows:

- `direct-counterdiag`: desktop 7546 ms, first display transition 41026 ms, no
  OK signal, final `sysprep-dialog-open`, no errors.  It records
  `postdiffWorkunit.enter=574849`, `pc5b1120=550175`, and `pc5510e0=21428`.
  PC2 clone stage counters show 21428 enter/after-loads/after-SIMD/after-store
  hits, 20152 direct-loop-taken hits, 1150 exit-taken hits, 126
  exit-fallthrough hits, and 0 resume-current hits.  Wasm instantiates are
  11140 / 1911.695 ms, so the old helper diagnostic's 141k instantiate storm is
  gone.
- `direct-prodish`: counter/workunit flags disabled, direct body enabled:
  desktop 7638 ms, transition 38834 ms, no OK signal, final
  `sysprep-dialog-open`, no errors.
- `direct-prodish-run2`: counter/workunit flags disabled, direct body enabled:
  desktop 7549 ms, no >=5% display transition, no OK signal, final
  `sysprep-dialog-open`, no errors.
- r1694 sanity rerun `direct-prodish-run3`: desktop 7562 ms, OK transition
  47436 ms, final `desktop-visible`, no errors.  `pc5b11dd` all-hit was
  1128/1136, or 99.30%, and `pc5510e0` all-hit was 30991/30992, or 99.997%.

Root-cause update after r1695: the cheap counter mechanism is materially better
than the helper-call progress diagnostic, but step34 is not a valid performance
branch yet.  The default-off r1695 artifact fails twice while the previous r1694
artifact still reaches OK in a fresh same-day rerun.  The next root-cause step is
to isolate the default-off regression in the counter-stat plumbing before using
r1695 timings.  The PC2 clone distribution from the successful counter sample is
still useful: the clone mostly takes the direct loop and rarely exits through the
budget/fallthrough path, with no resume-current hits in this configuration.

Fastest rows after the r1695/r1694 rerun refresh remain: classifier r1264
8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native),
raw first-diff r1652 run 2 11207 ms but non-promotion because
`okSignalMs=18135` (+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs
2x-native), and promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2,
+7326 ms vs G5, 4.49x native, +6832 ms vs 2x-native).  r1694's best clean
direct-body initial desktop row is now `direct-prodish-run3` at 7562 ms, but its
OK transition is 47436 ms: +39436 ms vs G2, +42436 ms vs G5, about 17.27x
native, and +41942 ms vs 2x-native.  r1695's 7546-7549 ms desktop rows are not
counted because they end in `sysprep-dialog-open` with no OK signal.  The strict
scan after this refresh is 1774 `system-prep-ok*.json` files / 2629 rows / 2629
desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1696 separate PC2 clone counter result

r1696 creates the step35 fork
`/home/kokoa/src/qemu-upstream-wasm64-step35-pc2-counter-separate-fork-20260526`
from the r1694/step33 source.  It keeps the existing `postdiffExactProbe` enum,
array size, and JS sync signature unchanged and moves the PC2 clone stage
counters into a separate `postdiffPc2Clone` object gated by
`QEMU_WASM64_POSTDIFF_PC2_CLONE_COUNTER_STATS=1`.

The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step35-pc2-counter-separate-fork-20260526-worker-runtime-pkgdeps`;
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1696-pc2-counter-separate`.
JS sha256 is
`30cd3b964ed34dce0de8faf53f836973b60acea099e7bc6be04d4263c830b7bd` and Wasm
sha256 is
`ab59752dff5cb5d2cadc113145793086d2282529dcbf526c69364ee17a2205e9`.

Measured rows:

- `direct-prodish`: desktop 9164 ms, OK transition 49447 ms, final
  `desktop-visible`, no errors.  `pc5b11dd` all-hit was 1128/1136, or 99.30%;
  `pc5510e0` all-hit was 31432/31432.
- `direct-prodish-run2`: desktop 8422 ms, no >=5% display transition, no OK
  signal, final `sysprep-dialog-open`, no errors.  `pc5b11dd` all-hit was
  868/873 and `pc5510e0` all-hit was 636/636.
- `direct-prodish-run3`: desktop 7606 ms, transition 41073 ms, no OK signal,
  final `sysprep-dialog-open`, no errors.  `pc5b11dd` all-hit was 1653/1662 and
  `pc5510e0` all-hit was 31824/31824.
- `direct-counterdiag`: desktop 7574 ms, transition 42498 ms, no OK signal,
  final `sysprep-dialog-open`, no errors.  `postdiffWorkunit.enter=101510`,
  `pc5b1120=88843`, and `pc5510e0=11228`.  `postdiffPc2Clone` recorded 11228
  enter/after-loads/after-SIMD/after-store hits, 10552 direct-loop-taken hits,
  590 exit-taken hits, 86 exit-fallthrough hits, and 0 resume-current hits.

Root-cause update after r1696: r1695's always-synced exact-probe extension was
the wrong diagnostic shape.  r1696's separate counter object reduces the
default-off damage enough to regain one OK run, but the branch remains unstable
at 1/3 OK and is not a promotion candidate.  The PC2 clone itself is not failing
mid-body: the counterdiag row reaches every cloned stage equally and then mostly
takes the direct loop, with only a small budget/fallthrough exit tail.  The
remaining root-cause question is after that cloned `5510e0` exit: several
timeout rows still end with the same final `5510e0` state shape as the OK row
(`rip=0x7df449551150`, `rcx=0`, `ccDst=0`) without surfacing the OK signal.

Fastest rows after the r1696 refresh remain unchanged: classifier r1264 8519 ms
(+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs 2x-native), raw
first-diff r1652 run 2 11207 ms but non-promotion because `okSignalMs=18135`
(+3207 ms vs G2, +6207 ms vs G5, 4.08x native, +5713 ms vs 2x-native), and
promotion-eligible r1577 run 6 12326 ms (+4326 ms vs G2, +7326 ms vs G5,
4.49x native, +6832 ms vs 2x-native).  r1694's best clean direct-body initial
desktop row remains `direct-prodish-run3` at 7562 ms, with OK transition
47436 ms; r1696's clean OK row is slower at 49447 ms.  The strict scan after
r1696 is 1778 `system-prep-ok*.json` files / 2633 rows / 2633 desktopMs rows /
0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1696 input retry and long-window result

The measurement harness now supports default-off `MEASURE_CLICK_HOLD_MS`,
`MEASURE_CLICK_RETRY_INTERVAL_MS`, and `MEASURE_CLICK_RETRY_MAX`.  Defaults keep
the legacy single-click behavior.  This was added to test whether r1696's
sysprep-stuck rows are host-side click misses.

Two follow-up rows reject that hypothesis:

- `direct-prodish-clickretry`: hold 80 ms, retry every 2000 ms, max 3 retries.
  Desktop 7588 ms, transition 39810 ms, no OK signal, final
  `sysprep-dialog-open`, no errors.  The 4 click attempts produced 12 mouse
  events, 32 QEMU input sends, 12 USB HID changed reports / polls, and 12 xHCI
  events / interrupt raises, with no QEMU input drops.
- `direct-prodish-timeout120`: single click with a 120 s OK window.  Desktop
  7573 ms, transition 48068 ms, no OK signal after 120 s, final
  `sysprep-dialog-open`, no errors.  Input still reached QEMU/HID/xHCI.  The
  long wait produced 151265 Wasm instantiates / 21185.645 ms, exposing a
  post-click translation storm rather than eventual OK progress.

Root-cause update: r1696's stuck state is not a browser/Playwright click-loss
case and not a short-timeout artifact.  The HID tablet move/down/up reports are
visible in guest-facing USB reports and xHCI events, but the sysprep dialog stays
open.  Combined with the earlier final-state samples, this pushes the next
question past the direct `5b11dd`/`5510e0` clone itself: after delivered HID
interrupts, what guest/UI path either accepts the OK action or spins into the
late translation storm while leaving the same dialog visible.

Fastest rows remain unchanged:

- Classifier r1264: 8519 ms, +519 ms vs G2, +3519 ms vs G5, 3.10x native, and
  +3025 ms vs 2x-native.
- Raw first-diff r1652 run 2: 11207 ms, non-promotion because
  `okSignalMs=18135`, +3207 ms vs G2, +6207 ms vs G5, 4.08x native, and
  +5713 ms vs 2x-native.
- Promotion-eligible r1577 run 6: 12326 ms, +4326 ms vs G2, +7326 ms vs G5,
  4.49x native, and +6832 ms vs 2x-native.

The strict scan after the r1696 retry/120 s follow-up is 1780
`system-prep-ok*.json` files / 2635 rows / 2635 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1696 translation-unit and same-TB PC diagnostic

The r1696 runner now accepts source-free `EXTRA_ENV` additions.  Using the same
r1696 artifact with `QEMU_WASM64_TRANSLATION_UNIT_STATS=1` and
`QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS=1` produced the
`direct-prodish-unitstats` row: desktop 7581 ms, first display transition
39259 ms, no OK signal, final `sysprep-dialog-open`, and no errors.

The row recorded 4960 TCG entries, 164 schedules, 155 host yields,
`timerProgress=3622`, `guestTimerProgress=107`, and 11236 Wasm instantiates /
2016.065 ms.  Translation-unit stats show 11236 units, 10884 helper-bearing TBs,
352 no-helper TBs, 27766 helper references, 13379090 Wasm bytes, and 222128
import bytes.  The heaviest helpers remain qemu load/store and condition-code
helpers: `helper_ldul_mmu=4269`, `helper_ldq_mmu=3763`,
`cc_compute_c=3115`, `helper_stl_mmu=3062`, `helper_stq_mmu=3052`, and
`cc_compute_all=2649`.

Same-TB loop PC stats are the more useful root-cause signal: 65757 returns,
888810 iterations, 160 unique PCs, and 0 dropped PCs.  The dominant PCs are
`0x7df4495b1120` with 30466 returns / 475127 iterations,
`0xfffff80030dd19c0` with 9933 / 145055, `0x7ff8856867d0` with
5787 / 91577, `0xfffff736d91ae690` with 3113 / 45361,
`0x7ff885c02a96` with 1862 / 29785, and `0x7df4495510e0` with
1848 / 29536.

Root-cause update: the latest stuck r1696 path is not primarily a PC2 clone
mid-body failure.  The direct-body and PC2 clone counters already show the clone
can run through its stages, and the new loop stats show that the stuck runtime
is dominated by `5b1120`, then a kernel PC at `30dd19c0`, before the smaller
`5510e0` tail.  The next fork should compare success and stuck rows at those
loop PCs, and should keep helper-heavy translation storm containment in scope
instead of adding more `5510e0`-only probes.

Fastest rows remain unchanged after this diagnostic: classifier r1264
8519 ms (+519 ms vs G2, +3519 ms vs G5, 3.10x native, +3025 ms vs
2x-native), raw first-diff r1652 run 2 11207 ms but non-promotion because
`okSignalMs=18135` (+3207 ms vs G2, +6207 ms vs G5, 4.08x native,
+5713 ms vs 2x-native), and promotion-eligible r1577 run 6 12326 ms
(+4326 ms vs G2, +7326 ms vs G5, 4.49x native, +6832 ms vs 2x-native).
r1694 remains the semantic direct-body baseline with best clean initial desktop
7562 ms and actual OK transition 47436 ms.  The strict scan after the unitstats
follow-up is 1781 `system-prep-ok*.json` files / 2636 rows / 2636 desktopMs rows
/ 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1694 diagnostic-perturbation comparison

The r1694 runner now has the same default-off `EXTRA_ENV` hook as r1696.  A
diagnostic-free sanity row confirms the hook itself is neutral:
`direct-prodish-post-extraenv-sanity` reached desktop at 7625 ms, first display
transition at 42835 ms, OK at 44304 ms, and final `desktop-visible` with no
errors.  `pc5b11dd` all-hit was 1128/1136 and `pc5510e0` all-hit was
30992/30992.

The attempted r1694 success-side comparison exposed a diagnostic limitation:

- With same-TB PC stats only, `direct-prodish-sametbpc-success` reached desktop
  at 7598 ms but stayed `sysprep-dialog-open` with no OK.  It still reached the
  direct-body PCs (`pc5b11dd` 1128/1136 all-hit and `pc5510e0` 1271/1272
  all-hit).  Its top same-TB loop PCs were `0x7df4495b1120` at
  15870 returns / 243742 iterations, `0x7df4495a1120` at 9308 / 144107,
  `0x7ff88db489c0` at 2983 / 47676, `0x7ff885c02a96` at 1862 / 29785, and
  `0x7ff8856867d0` at 826 / 12880.
- With translation-unit stats added, `direct-prodish-unitstats-success` became
  too perturbative for comparison: desktop 7510 ms, no transition, no OK,
  `pc5b11dd=0`, `pc5510e0=0`, 7200 TCG entries, and 13042 Wasm instantiates.

Root-cause update: the current generic same-TB PC diagnostic cannot be treated
as a clean success-vs-stuck observer.  It changes r1694's successful path into a
stuck path, even though the default-off r1694 sanity row still reaches OK.
Within the diagnostic-stuck rows, r1696 remains distinguishable by much heavier
`0xfffff80030dd19c0` and `0x7ff8856867d0` looping than r1694 same-TB-only.
The next source fork should avoid broad hot-loop PC accounting and use a narrow
selected-PC comparator for `0x7df4495b1120`, `0xfffff80030dd19c0`, and
`0x7ff8856867d0`.

Fastest rows remain unchanged except for the r1694 direct-body OK reference:
classifier r1264 8519 ms, raw first-diff r1652 run 2 11207 ms but
non-promotion, and promotion-eligible r1577 run 6 12326 ms.  r1694's best clean
initial desktop remains 7562 ms, while its best clean OK transition is now
44304 ms from `direct-prodish-post-extraenv-sanity`.  The strict scan after the
r1694 comparison rows is 1784 `system-prep-ok*.json` files / 2639 rows /
2639 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1697 selected-PC loop comparator

r1697 creates the step36 fork
`/home/kokoa/src/qemu-upstream-wasm64-step36-selected-pc-compare-fork-20260526`
from r1694 before source edits.  The goal is to replace broad
`sameTbLoopPcStats` map accounting with a narrow default-off comparator for
`0x7df4495b1120`, `0xfffff80030dd19c0`, and `0x7ff8856867d0`, gated by
`QEMU_WASM64_TCG_SELECTED_PC_LOOP_STATS=1`.

The final v2 implementation calls the selected-PC JS collector only behind a
cached C-side env gate.  The build passed in
`/home/kokoa/src/build-qemu-upstream-wasm64-step36-selected-pc-compare-fork-20260526-worker-runtime-pkgdeps`;
the artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1697-selected-pc-compare`.
JS sha256 is
`098ea9a23f58b4d3c9deb7182e6c35108daa119c3130ffbf992fc8873b3e2686`; Wasm
sha256 is
`532783c1e26ed3f4c8f88e0432c10d4aa23e696829968e90db3e3826bc24ff81`.

Measured v2 rows:

- `direct-prodish-sanity2`: selected-PC disabled.  Desktop 9205 ms, transition
  43606 ms, no OK, final `sysprep-dialog-open`.  `pc5b11dd` all-hit was
  1385/1399 and `pc5510e0` was 11228/11228.
- `direct-selectedpc-v2-run1`: desktop 7393 ms, OK 47802 ms, final
  `desktop-visible`.  Selected-PC counts: `5b1120` 38830 returns / 611580
  iterations, `30dd19c0` 9933 / 145055, and `56867d0` 826 / 12880.
- `direct-selectedpc-v2-run2`: desktop 7535 ms, transition 38308 ms, no OK,
  final `sysprep-dialog-open`.  Selected-PC counts: `5b1120` 29162 / 456352,
  `30dd19c0` 7465 / 106689, and `56867d0` 886 / 13510.
- `direct-selectedpc-v2-run3`: desktop 7498 ms, no transition, no OK, final
  `sysprep-dialog-open`.  This row barely reaches the selected path:
  `5b1120` 52 / 494, while `5b11dd` and `5510e0` do not fire.

Root-cause update: the fixed-PC comparator is useful because it can capture an
OK row without the generic PC map, but r1697 is not stable enough to promote.
The main new finding is that `30dd19c0` is not itself the stuck marker: it is
large in the OK row and also large in a stuck row.  The failures now split into
two classes: late stuck rows after `5b11dd`/`5510e0` are active, and early
stalls where those PCs never fire.  The next fork should add phase-aware samples
for the selected PCs, for example first/last selected-PC timestamps and
post-click relation to transition/OK, instead of widening the PC counter set.

Fastest rows remain unchanged: classifier r1264 8519 ms, raw first-diff r1652
run 2 11207 ms but non-promotion, and promotion-eligible r1577 run 6 12326 ms.
r1697 selected-PC v2 run1 has a faster clean direct-body diagnostic initial
desktop at 7393 ms, but it is diagnostic-only and OK is still 47802 ms.  The
strict scan after r1697 is 1792 `system-prep-ok*.json` files / 2647 rows /
2647 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1697 selected-PC phase reconstruction

The existing r1697 `workerTimeline` snapshots were mined before creating another
source fork.  This gives coarse phase timing without adding more instrumentation.

Phase findings:

- OK row `direct-selectedpc-v2-run1`: selected-PC counters first move 6863 ms
  after the click and continue in bursts through 47255 ms after the click.
  OK/desktop transition occurs at 47802 ms.  Final counts are
  `5b1120=611580`, `30dd19c0=145055`, and `56867d0=12880`.  Last selected-PC
  movement is about 547 ms before OK.
- Late stuck row `direct-selectedpc-v2-run2`: selected-PC counters first move
  8894 ms after the click.  Display transition occurs at 38308 ms, but selected
  PCs continue moving through 48214 ms with no OK.  Final counts are
  `5b1120=456352`, `30dd19c0=106689`, and `56867d0=13510`.
- Early stuck row `direct-selectedpc-v2-run3`: only `5b1120` moves, once in the
  timeline at 9380 ms after the click, for 494 iterations.  `30dd19c0`,
  `56867d0`, `5b11dd`, and `5510e0` do not fire.

Root-cause update: selected-PC aggregate counts are not enough because the OK
row and the late-stuck row both have large `5b1120` and `30dd19c0` counts.  The
phase relationship is the useful signal: OK follows immediately after the final
selected-PC burst, while late stuck keeps running selected PCs after a display
transition without reaching OK.  The next fork should record a compact
per-selected-PC phase trail, not a wider PC set: first/last hit timestamps,
sample-to-sample deltas, and a final state sample for activity after transition.
Early stalls remain a separate class because the direct-body tail is never
reached.

No new measurement rows were added for this reconstruction; the strict scan
remains 1792 `system-prep-ok*.json` files / 2647 rows / 2647 desktopMs rows /
0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1698 selected-PC phase trail

r1698 creates
`/home/kokoa/src/qemu-upstream-wasm64-step37-selected-pc-phase-fork-20260526`
from r1697 and adds a compact selected-PC phase trail behind the same
`QEMU_WASM64_TCG_SELECTED_PC_LOOP_STATS=1` gate.  The artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1698-selected-pc-phase`;
JS sha256 is
`a4c7e33bb19e65fb39bda1b11a0e8693bc42b0062579c4337ce7e8e4081150cb`; Wasm
sha256 is
`18d5bc36d655f6678c467d194b1b090ee4d7f801d03b82b5cc8cdd115f9d2c93`.

Measured rows:

- `direct-prodish-sanity`: selected-PC phase disabled.  Desktop 8873 ms,
  transition 40631 ms, no OK, final `sysprep-dialog-open`.
- `direct-selectedpcphase-phase-run1`: desktop 8495 ms, transition 37878 ms,
  no OK.  Selected PCs first moved at +6709 ms and last moved at +48707 ms,
  10829 ms after transition.  Counts: `5b1120` 33283 / 521515, `30dd19c0`
  6846 / 99503, `56867d0` 5727 / 90947.
- `direct-selectedpcphase-phase-run2`: desktop 7527 ms, transition 40032 ms,
  no OK.  Selected PCs last moved 21732 ms after transition.  Counts:
  `5b1120` 5888 / 82955, `30dd19c0` 7494 / 109171, `56867d0` 6505 / 103402.
- `direct-selectedpcphase-phase-run3`: desktop 7512 ms, transition 38983 ms,
  no OK.  Selected PCs last moved 9486 ms after transition.  Counts:
  `5b1120` 5848 / 82555, `30dd19c0` 4265 / 61963, `56867d0` 6508 / 103437.
- `direct-selectedpcphase-phase-run4`: desktop 7489 ms, transition 39081 ms,
  no OK.  Selected PCs last moved 10323 ms after transition.  Counts:
  `5b1120` 55124 / 868101, `30dd19c0` 9973 / 145095, `56867d0`
  8736 / 138431.
- `direct-selectedpcphase-phase-run5`: desktop 7479 ms, no transition, no OK.
  This is the early-stall class: only `5b1120` moved, at 52 / 494, with no
  `30dd19c0` or `56867d0`.

Root-cause update: the phase trail confirms that aggregate selected-PC counts
are not sufficient.  r1698 run4 has `30dd19c0` at the same scale as the r1697
OK row, but remains stuck.  The more useful discriminator is temporal: late
stuck rows continue selected-PC execution 9.5-21.7 s after the first display
transition without producing the OK/desktop state, while early stalls never
reach the `30dd19c0`/`56867d0` tail.  The next redesign fork should target the
post-transition state boundary and the direct-body tail completion condition,
not widen the PC counter set.

Fastest rows remain unchanged: classifier r1264 8519 ms, raw first-diff r1652
run 2 11207 ms but non-promotion, and promotion-eligible r1577 run 6 12326 ms.
r1698's best initial desktop is 7479 ms, but it is no-transition/no-OK and
diagnostic-only.  The strict scan after r1698 is 1798 `system-prep-ok*.json`
files / 2653 rows / 2653 desktopMs rows / 0 parse errors / 1 legacy
no-results file.

## 2026-05-26 state-contract timeline mining

The existing r1697/r1698 rows already contain
`wasmTb.postdiffExactProbe` and `postdiffStateContract`, so another source fork
was not needed for the next cut of analysis.

Key timing:

- r1697 OK row `selectedpc-v2-run1`: OK at 47802 ms.  The last selected-PC hit
  was at 46686 ms, 1116 ms before OK; the last state-contract sample was at
  46062 ms, 1740 ms before OK.  Final exact-probe counts were
  `5b1120=650412`, `5510e0=30992`, `5b11dd=1136`.
- r1697 late-stuck row `selectedpc-v2-run2`: transition at 38308 ms, no OK.
  The last selected-PC hit and last state-contract sample both landed about
  9630 ms after transition.  Final exact-probe counts were `5b1120=485514`,
  `5510e0=21428`, `5b11dd=1438`.
- r1698 late-stuck rows show the same post-transition tail: last
  state-contract movement was 5945 ms after transition in `phase-run2`,
  8320 ms after transition in `phase-run3`, and 10329 ms after transition in
  `phase-run4`.
- r1698 `phase-run5` remains the early-stall class: no transition,
  `5b1120=546`, `5510e0=0`, `5b11dd=0`, and the final sample at
  `0x7df4495b11ba`.

The final state sample itself is not enough to classify success.  Both OK and
late-stuck rows can end at `0x7df4495510e0` after-stage with `envNeg16=1`.
The discriminating signal is that OK follows soon after the tail stops, while
late-stuck rows keep executing the same tail well after the first visual
transition and still time out in sysprep.

An r1698 click-retry row (`phase-clickretry`) sent six total clicks at 0,
10550, 21072, 31494, 42118, and 52170 ms.  QEMU recorded 48 input sends, 18
syncs, and no drops, but the row still ended `sysprep-dialog-open` with no OK.
That keeps input-loss as a low-priority explanation for the late-stuck class.
The strict scan after this row is 1799 `system-prep-ok*.json` files / 2654
rows / 2654 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 source-free tail-policy probes

Existing post-input controls were tested on r1698 before creating another
source fork:

- `phase-postsame4`
  (`QEMU_WASM64_TCG_POST_INPUT_SAME_TB_LOOP_BUDGET=4`): desktop 9153 ms, no
  transition, no OK.  It fragmented the tail (`sameTbLoopReturns=225751`) and
  still ended sysprep even though exact-probe counts were OK-like
  (`5b1120=650412`, `5510e0=30992`, `5b11dd=1136`).
- `phase-postsame64`
  (`QEMU_WASM64_TCG_POST_INPUT_SAME_TB_LOOP_BUDGET=64`): desktop 7705 ms,
  transition 40829 ms, no OK.  Tail activity continued 7902 ms after
  transition.
- `phase-force-tci-selected`
  (`QEMU_WASM64_TCG_POST_INPUT_PC_FORCE_TCI_RANGES` for the selected PCs):
  desktop 7602 ms, transition 40846 ms, no OK.  The force path was active
  (`postInputPcForceTci.hits=299183`) but the row still remained stuck.
- `phase-guesttimer-yield`
  (`QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_HOST_YIELD=1`): desktop
  9095 ms, transition 47738 ms, no OK.  This moved the last selected/state
  sample before the visual transition, but did not produce the OK/desktop
  state.

Root-cause update: none of these source-free controls recovers OK.  Lowering
same-TB budget makes the run worse, raising it still leaves late-stuck,
selected-PC force-TCI does not fix the path, and guest-timer host-yield shows
that merely stopping the selected/direct-body tail before transition is not
sufficient.  The next source fork should focus on the post-input
timer/input/state boundary, especially around guest timer progress and the
pointer-up HPET override, rather than widening selected-PC diagnostics.  The
strict scan after these rows is 1803 `system-prep-ok*.json` files / 2658 rows /
2658 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 HPET late-callback boundary

Four source-free r1698 rows then tested the existing pointer-up HPET late-period
controls with `QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_CALLBACKS=80`:

- `phase-hpet-late80-1000`
  (`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_MIN_PERIOD_MS=1000`): desktop
  9205 ms, transition 41304 ms, OK 55394 ms, final `desktop-visible`.  HPET
  recorded 84 callbacks / 252 arms, `minPeriodOverrideCallbackDelta=83`, and
  late mode active at 1000 ms.  Exact counts were `5b1120=284243`,
  `5510e0=41388`, and `5b11dd=1399`.  The selected/state tail still ran
  12.6-13.2 s after transition, but it then reached OK.
- `phase-hpet-late80-500`
  (`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_MIN_PERIOD_MS=500`): desktop
  9187 ms, transition 37198 ms, no OK, final `sysprep-dialog-open`.  HPET
  recorded 90 callbacks / 270 arms, `minPeriodOverrideCallbackDelta=89`, and
  late mode active at 500 ms.  Exact counts were `5b1120=1119393`,
  `5510e0=41780`, and `5b11dd=1925`; the selected/state tail still ran about
  10.9 s after transition and timed out.
- `phase-hpet-late80-750`
  (`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_MIN_PERIOD_MS=750`): desktop
  8782 ms, transition 41684 ms, no OK, final `sysprep-dialog-open`.  HPET
  recorded 87 callbacks / 270 arms and `minPeriodOverrideCallbackDelta=86`;
  the selected/state tail continued 16.8-19.5 s after transition and timed
  out.
- `phase-hpet-late80-900`
  (`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE_MIN_PERIOD_MS=900`): desktop
  8516 ms, transition and OK both at 48235 ms, final `desktop-visible`.  HPET
  recorded 82 callbacks / 255 arms, `minPeriodOverrideCallbackDelta=81`, and
  late mode active at 900 ms.  Exact counts were OK-like:
  `5b1120=650412`, `5510e0=30992`, and `5b11dd=1136`; the selected/state tail
  stopped 1.4-2.0 s before transition.

Repeat check: `late80-900` was only 1/3 OK.  The two repeats reached desktop at
9154 ms and 7549 ms, both transitioned visually, and both timed out with the
selected/state tail still running 8.4-18.5 s after transition.  `late80-1000`
was also only 1/3 OK: the first row reached OK at 55394 ms, the second timed
out after a visual transition, and the third fell into the early-stall class
with no transition, `5b1120=546`, `5510e0=0`, `5b11dd=0`, and only 18 HPET
callbacks.

Root-cause update: this is the first OK recovery on the r1698 selected-PC phase
artifact and it points directly at the HPET callback cadence after pointer-up.
The recovery is too slow to promote, but it is more discriminating than the
selected-PC, same-TB, force-TCI, or guest-timer-yield probes.  With threshold
80, 500 and 750 ms fail while 900 and 1000 ms can recover, but repeat
reliability is still only 1/3 for both 900 and 1000 ms.  The next redesign fork
should make the post-pointer-up HPET policy explicit, sweep thresholds around
80-90 callbacks with late periods around 900-1000 ms, and keep the early-stall
class separate because it never reaches the HPET late threshold.  Fastest
practical rows remain unchanged: classifier r1264 8519 ms, raw first-diff
r1652 run 2 11207 ms but non-promotion, and promotion-eligible r1577 run 6
12326 ms.  The strict scan after these eight rows is 1811
`system-prep-ok*.json` files / 2666 rows / 2666 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1699 HPET ladder fork

r1699 creates
`/home/kokoa/src/qemu-upstream-wasm64-step38-hpet-ladder-fork-20260526` and
adds default-off second/third HPET late-period rungs on top of the existing
single-rung pointer-up override.  The new env controls are
`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE2_CALLBACKS`,
`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE2_MIN_PERIOD_MS`,
`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE3_CALLBACKS`, and
`QEMU_WASM64_HPET_AFTER_POINTER_UP_LATE3_MIN_PERIOD_MS`.  The artifact hashes
are JS `206d4f4d4c9163bee170e58175a3bc23978dd8e0cff840157500fbece94f2413`
and Wasm `277108461bdd6ca500d930d95f40b09e8afd3591ccd653f7817a6fbfd556ca59`.

Measured ladder behavior:

- r1698 fixed `late80-1500` was checked before the fork and was too coarse:
  desktop 9186 ms, no transition, no OK.
- r1699 hard ladder `80/900 -> 84/1500 -> 88/2500` was 1/3 OK.  The one OK
  row reached OK at 59467 ms with level 2 / 1500 ms active; one repeat had no
  transition, and one late-stuck repeat timed out after transition.
- r1699 soft ladder `80/900 -> 86/1000` was 2/3 OK in the override sweep, with
  OK at 54056 ms and 59530 ms.  The failed repeat still had the tail running
  after transition.  Level 2 did not fire in those three rows.
- r1699 soft85 ladder `80/900 -> 85/1000` was 1/3 OK.  The OK row reached
  45033 ms, the fastest HPET recovery so far, but both repeats timed out after
  transition; one failure did exercise level 2 / 1000 ms.
- The runner default is now the best observed shape, `80/900 -> 86/1000`, but
  its first default row timed out, so it is not stable enough to promote.

Root-cause update: the HPET ladder is useful instrumentation and gives a
slightly faster recovery sample, but it does not solve reliability.  HPET
callback cadence is part of the issue, yet the same direct-body/state tail can
still continue long after transition even when the ladder is active.  The next
fork should stop treating HPET period as the only control surface: late-stuck
needs an explicit post-transition/state-boundary intervention, while
early-stall needs a separate path because it never reaches `5510e0`/`5b11dd`
or the HPET late threshold.  Fastest practical rows remain unchanged:
classifier r1264 8519 ms, raw first-diff r1652 run 2 11207 ms but
non-promotion, and promotion-eligible r1577 run 6 12326 ms.  The strict scan
after r1699 is 1822 `system-prep-ok*.json` files / 2677 rows / 2677 desktopMs
rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1699 guest-timer drain follow-up

The source-free r1699 `ladder-drain16-run1` follow-up kept the default soft
ladder `80/900 -> 86/1000` and enabled the existing guest-timer drain hook with
16 extra slices after HPET callback delta 80.  The row reached desktop at
9206 ms and transitioned visually at 38946 ms, but it timed out without OK and
ended `sysprep-dialog-open`.

The drain path was active, not dormant: HPET reached 86 callbacks
(`minPeriodOverrideCallbackDelta=85`, level 1 at 900 ms), and TCG reported
`postInputHpetDeltaGuestTimerDrainArms=4`,
`postInputHpetDeltaGuestTimerDrainDrained=64`, and remaining drain 0.  Despite
that, the direct-body/state tail continued after transition: state last moved
19356 ms after transition at `0x7df4495510e0`, and selected-PC last moved
19964 ms after transition with last key `pc30dd19c0`.  Exact counts were
`5b1120=505594`, `5510e0=31384`, and `5b11dd=1662`.

Root-cause update: guest-timer drain is insufficient as the late-stuck
intervention.  The row strengthens the split diagnosis: late-stuck needs a
stronger state-boundary/post-transition policy than extra guest-timer drain
slices, while early-stall remains a separate path that never reaches the HPET
late threshold.  Fastest practical rows remain unchanged: classifier r1264
8519 ms, raw first-diff r1652 run 2 11207 ms but non-promotion, and
promotion-eligible r1577 run 6 12326 ms.  The strict scan after this row is
1823 `system-prep-ok*.json` files / 2678 rows / 2678 desktopMs rows / 0 parse
errors / 1 legacy no-results file.

## 2026-05-26 r1699 no-guest-timer skip follow-up

The next source-free repeat set enabled
`QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER=1` and allowed that skip during
post-input only after HPET delta 80.  This tested whether stopping CPU slices
without guest timer progress can replace the failed drain-only intervention.

Results were 1/3 OK:

- `ladder-noskip80-run1`: desktop 9419 ms, transition and OK both at 45763 ms,
  final `desktop-visible`.  No-skip was active and selected/state tails stopped
  843 ms / 1474 ms before transition.  Exact counts were OK-like:
  `5b1120=650852`, `5510e0=31432`, `5b11dd=1136`.
- `ladder-noskip80-run2`: desktop 8420 ms, transition 42095 ms, no OK, final
  `sysprep-dialog-open`.  No-skip was active, but exact counts stopped at
  `5b1120=88843`, `5510e0=11228`, `5b11dd=1399`; selected/state tails still
  moved 2472 ms / 1792 ms after transition.
- `ladder-noskip80-run3`: desktop 9237 ms, transition 40407 ms, no OK, final
  `sysprep-dialog-open`.  It repeated the run2 exact-count shape and kept the
  selected/state tails 4066 ms / 2861 ms after transition.

Root-cause update: no-guest-timer skip at HPET delta 80 attacks the right
late-stuck surface more directly than guest-timer drain.  It can produce the
OK-row tail shape and reduces failed tails from the earlier 18-20 s range to a
few seconds.  It is not stable, though, and the two failures suggest it can
cut guest progress before enough `5510e0` work accumulates.  The next probe
should add a heartbeat interval or move the skip threshold later.  Fastest
practical rows remain unchanged, and the strict scan after this set is 1826
`system-prep-ok*.json` files / 2681 rows / 2681 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1699 heartbeat and threshold follow-up

Additional source-free rows tested whether no-guest-timer skip can be made
stable by either adding heartbeat CPU slices or delaying activation.

Adding `QEMU_WASM64_TCG_NO_GUEST_TIMER_CPU_INTERVAL=16` to no-skip80 was still
1/3 OK.  The OK row (`ladder-noskip80hb16-run3`) reached OK at 45573 ms and
stopped selected/state tails before transition, but the two failures restored
the late-stuck shape: exact counts rose to `5b1120=702642..728153` and
`5510e0=31824`, while selected/state tails continued about 16-19 s after
transition.  Heartbeats therefore fix some under-progress but reopen the tail
runaway.

Delaying activation was also not enough.  `ladder-noskip83-run1` activated
no-skip at HPET delta 83 and still timed out after transition with
`5b1120=284683`, `5510e0=21428`, and `5b11dd=1399`; selected/state tails still
moved 4.6-5.2 s after transition.  `ladder-noskip85-run1` reached OK at
53102 ms, but no-skip never activated because the row only reached HPET delta
83, so it is just another unstable soft-ladder recovery sample.

Root-cause update: static HPET-delta skip policy is the wrong final control
surface.  HPET delta 80 can suppress the tail but can cut progress too early;
heartbeat16 restores progress but also restores long late-stuck tails; delta 83
still fails; delta 85 may not activate.  The next fork should use a richer
state-boundary condition, combining HPET late state with selected/state-tail
movement or exact-count phase.  The strict scan after these rows is 1831
`system-prep-ok*.json` files / 2686 rows / 2686 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1700 state-boundary fork

r1700 creates
`/home/kokoa/src/qemu-upstream-wasm64-step39-state-boundary-fork-20260526`
before changing source.  The new opt-in scheduler gate keeps the old HPET-delta
no-guest-timer skip behavior available, but adds
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_NO_GUEST_TIMER_SKIP=1`.  When enabled,
skip is allowed only after the HPET delta threshold and after
`postdiffExactProbe` reaches minimum exact counts for `5510e0` and `5b1120`
(defaults 30000 and 600000).  The artifact hashes are JS
`ceb5fa51883aedf3dc4546c6082299256f1b2e32da84794c6f7eb5aa1c1855ab` and Wasm
`f6134707cbbd8fab046563cb0cc12201e1feab84321d6d1e9763eaf99776c90b`.

Initial result:

- `stateboundary-run1`: desktop 9281 ms, transition 36568 ms, no OK, final
  `sysprep-dialog-open`.  The new gate activated with
  `postInputHpetDeltaNoGuestTimerSkipReason=state-boundary`,
  `postInputStateBoundaryNoGuestTimerSkipChecks=99451`, and 260 waits before
  activation.  Exact counts were `5b1120=702202`, `5510e0=31384`,
  `5b11dd=1662`, so the gate avoided the no-skip80 under-progress shape.
  It still did not solve late-stuck: selected/state tails continued about
  10.7 s after transition.

Root-cause update: exact-count phase is useful as a gate input but not
sufficient alone.  It can prevent early activation before `5510e0` work has
accumulated, yet the guest can still remain in the late direct-body/state tail.
The next r1700 change should add another boundary signal, likely `5b11dd`
phase/upper-bound behavior or selected/state-tail idle age, before deciding to
skip CPU slices.  The strict scan after r1700 run1 is 1832
`system-prep-ok*.json` files / 2687 rows / 2687 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1700 heartbeat and pc3-cap follow-up

The state-boundary fork was tested with heartbeat and delayed-threshold
controls.  Heartbeat did not solve the tradeoff:

- `stateboundary-hb64-run1`: no OK, 54805 skips and 856 heartbeats, with
  selected/state tails 23.8 s after transition.
- `stateboundary-hb256-run1`: no OK, 12043 skips and 47 heartbeats, with tails
  16.4-19.2 s after transition.
- `stateboundary-hb1024-run1`: no OK, skip did not activate because the exact
  minima were not reached (`5b1120=88403`, `5510e0=20988`).
- `stateboundary-th85-run1`: no transition and low exact counts
  (`5b1120=37381`, `5510e0=196`, `5b11dd=873`).

Root-cause update: heartbeat restores CPU progress but also restores the
late-stuck tail; delaying by HPET delta can fall into under-progress.  The
control signal must include live tail/phase information.

r1700 was then extended with default-off
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MAX_PC5B11DD`, which prevents the
state-boundary no-guest-timer skip from activating after `5b11dd` exceeds a
configured cap.  The rebuilt artifact hashes are JS
`9a3769c755651f1beb12705065a950f950d8d89f141d39ce02042f3f5155f7d3` and Wasm
`c9221e6a848bfbfb9af3392a45ce9e25b0288c7a69c15f17e7c4c4da4b7b953d`.

Initial pc3-cap rows:

- `stateboundary-pc3max1300-run1`: max `5b11dd=1300`, default `5b1120` min
  600000.  Desktop 9141 ms, transition 43040 ms, no OK.  It did not reach the
  `5b1120` min (`5b1120=506034`), so the new max branch was not exercised.
  The tail was shorter than previous late-stuck rows: selected/state tails
  3.9 s / 3.3 s after transition.
- `pc3cap500k-r1`: lowered `5b1120` min to 500000, but the row fell into the
  early-stall class: desktop 7486 ms, no transition, `5b1120=546`,
  `5510e0=0`, `5b11dd=0`.

Root-cause update: `5b11dd` cap is implemented and available for further
testing, but it has not yet proven recovery.  The current evidence argues for
a live selected/state tail condition or bounded burst controller rather than
more static exact-count thresholds.  The strict scan after these rows is 1838
`system-prep-ok*.json` files / 2693 rows / 2693 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1700 bounded-burst and pulse follow-up

r1700 then added default-off bounded state-boundary skip controls:

- `QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_MAX_CHECKS`
- `QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_COOLDOWN_CHECKS`

The one-shot burst rows did not recover OK.  `burst4096-r1` exhausted exactly
4096 skips and timed out with tails about 20 s after transition.  `burst512-r1`
exhausted 512 skips and timed out with tails about 17 s after transition.
`burst1024-r1` never activated because the exact minima were not reached.

The pulse rows also did not recover:

- `pulse512-64-r1`: 8 burst/cooldown cycles, 4096 total skips and 483 cooldown
  checks.  Exact counts were OK-like (`5b1120=650852`, `5510e0=31432`,
  `5b11dd=1136`), but there was no visual transition.
- `pulse128-128-r1`: transition 41296 ms, no OK, tails about 19.4 s after
  transition.
- `pulse256-256-r1`: transition 41272 ms, no OK, tails about 17.0-17.9 s after
  transition.

Root-cause update: metering state-boundary skip is not sufficient.  Strong
pulses can reach the OK-like exact-count phase without producing the visual
transition, while weaker pulses let the late tail continue.  The missing signal
is not just HPET delta or exact-count phase; the scheduler needs live tail
activity/idle-age or a display/state boundary signal.  The rebuilt artifact
hashes are JS `8b73e543eababc293708ba0954a871c8f22e334ef4c826347ac365a542de27e1`
and Wasm `89bbd507790430e657b1ecbb8873f68719c8935573f710773c1e6bf151457464`.
The strict scan after these rows is 1844 `system-prep-ok*.json` files / 2699
rows / 2699 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1700 live tail-idle gate follow-up

r1700 then added a default-off live tail-idle stop condition:

- `QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_STOP_MS`

The current artifact hashes are JS
`3346b22385ffc92f220c1b0fbff936fdcf7ec01bb943fe77f87950c76b9f8bfd` and Wasm
`84b760f8362c72d5a4ca9b6614f1fbdcd1ff786d4a90eabe977c50a97425c6f7`.

The control reads the selected-PC loop tail and the postdiff state-contract
tail.  If those tails have been idle longer than the configured threshold, the
state-boundary no-guest-timer skip waits rather than suppressing more CPU
slices.

Results:

- `tailidle1000-r1`: no OK.  Tail-idle alone still allowed a 23 s post-transition
  tail, so it is not the missing control by itself.
- `pulse512-64-tailidle1000-r1/r3/r4`: 3/4 OK with OK at 46211, 47275, and
  55107 ms.  Successful rows used 1024 no-guest-timer skips and exact counts
  around `5b1120=650k`, `5510e0=31k`, `5b11dd=1136`; selected/state tails
  stopped before transition.
- `pulse512-64-tailidle1000-r2`: no OK.  It reached transition at 39258 ms but
  exact counts advanced to `5b1120=702202`, `5510e0=31384`, `5b11dd=1662`;
  selected/state tails continued 9.0-9.7 s after transition.
- `pulse512-64-tailidle2500-r1`: no OK.  The longer idle threshold allowed
  3072 skips and advanced to `5b1120=923553`, `5510e0=41780`,
  `5b11dd=1925`, with a 12.8-13.5 s post-transition tail.

Root-cause update: live tail-age is a real missing signal.  It converts the
same pulse controller from 0/1 OK into a 3/4 OK repeat set, and the
success/failure split is now concrete: `5b11dd=1136` with tails stopped before
transition is the OK shape, while `5b11dd=1662+` with tails still moving after
transition remains late-stuck.  This is still far from promotion because the
best OK is 46211 ms and one 1000 ms repeat fails.  The next redesign should
harden this live-tail/`5b11dd` boundary, not just tune static HPET or burst
thresholds.  The runner now has `direct-tailpulse` for the current candidate
combination.

Fastest practical rows remain unchanged: classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, and promotion-eligible
r1577 run 6 at 12326 ms.  The best HPET recovery remains r1699 at 45033 ms;
best r1700 live-tail OK is 46211 ms.  The strict scan after these rows is 1850
`system-prep-ok*.json` files / 2705 rows / 2705 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1700 tail-boundary retune negative controls

The current r1700 artifact was then tested with source-free boundary retunes
before making another source change.

`MAX_PC5B11DD` did not harden the candidate.  `tailpc3max1200-r1` still reached
OK, but only at 52982 ms.  The other cap rows either fell into the early-stall
`546/0/0` exact-count shape or stayed in `min-exact` wait with
`5b11dd=1662`.  The cap therefore suppresses useful skip too bluntly.

Shorter tail-idle thresholds were also worse.  `tailpulse512-64-idle750-r1/r2`
were 0/2 OK and both landed on the `5b11dd=1662` late-stuck shape with
selected/state tails still 15.7-17.1 s after transition.
`tailpulse512-64-idle500-r1/r2` were also 0/2 OK and never activated skip
because they stayed in `min-exact` wait.

Heartbeat on top of the current 1000 ms tailpulse reintroduced over-progress:
`hb64` reached `5b1120=1145344`, `5510e0=52616`, `5b11dd=2188`, and `hb256`
reached `5b1120=726945`, `5510e0=41780`, `5b11dd=1925`.  Both timed out with
selected/state tails still about 14-15 s after transition.

Root-cause update: the useful control region is narrow and cannot be stabilized
by the existing static knobs.  The best evidence still points to a live
boundary problem: successful rows stop selected/state tails before transition
at `5b11dd=1136`, while failed rows resume or continue tail motion after
transition at `5b11dd=1662+`.  The next source-level change should model that
state directly, for example by latching a "tail-stopped success window" and
disabling further no-guest-timer skip if the selected/state tail resumes or if
the transition/display boundary has not appeared after the window.

Fastest practical rows remain unchanged: classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, and promotion-eligible
r1577 run 6 at 12326 ms.  Best HPET recovery remains r1699 at 45033 ms, and
best r1700 live-tail OK remains 46211 ms.  The strict scan after these rows is
1860 `system-prep-ok*.json` files / 2715 rows / 2715 desktopMs rows / 0 parse
errors / 1 legacy no-results file.

## 2026-05-26 r1701 tail-window source fork

A new fork was created before the next source-level policy:

- source: `/home/kokoa/src/qemu-upstream-wasm64-step40-tail-window-fork-20260526`
- build:
  `/home/kokoa/src/build-qemu-upstream-wasm64-step40-tail-window-fork-20260526-worker-runtime-pkgdeps`
- artifact: `/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1701-tail-window`
- runner: `scripts/qemu-wasm64/run-measure-r1701-tail-window-lite.sh`

r1701 adds two default-off interpretations of the observed tail-idle window:
`TAIL_IDLE_LATCH_MS` stops no-guest-timer skip after the tail has gone idle,
while `TAIL_IDLE_CLAMP_MS` keeps no-guest-timer skip active after the tail has
gone idle.  The current clamp-capable artifact hashes are JS
`7e244424286247be426cac3b42104339d95f42a155198e5796fccd29591b0f91` and Wasm
`1ad5d922c557c2d034d4ed5e46d7e67b1361f8f33580020a0b94551baaa0b456`.

Results were negative:

- `taillatch1000-r1/r2`: latch did not fire; both remained in `min-exact`.
- `taillatch1000-min5b1120-500k-r1`: latch fired at
  `702202/31384/1662`, but allowing CPU after that point let the tail continue;
  final exact counts reached `727713/31384/1925`.
- `tailclamp1000-r1`: clamp did not fire because the row stopped at
  `638238/21232/1136`, below the `5510e0` minimum.
- `tailclamp1000-min5510e0-21000-r1`: clamp fired too late at
  `923993/42220/1925`, produced 48754 skips, and still timed out.
- `tailclamp500-min5510e0-21000-r1`: clamp fired earlier but still at
  `702202/31384/1662`, produced 94734 skips, and timed out.

Root-cause update: the boundary is not "tail idle happened" by itself.  Once
the row has reached `5b11dd=1662+`, both allowing CPU and suppressing CPU are
too late.  The recovery signal must be captured before that, around the
`5b11dd=1136` window that appears in successful r1700 rows.  The next source
change should detect the first entry into that window and make the scheduler
decision from that earlier phase, rather than waiting for later idle-age or
lowering exact minima.

Fastest practical rows remain unchanged: classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, and promotion-eligible
r1577 run 6 at 12326 ms.  Best HPET recovery remains r1699 at 45033 ms, and
best live-tail OK remains r1700 `pulse512-64-tailidle1000-r1` at 46211 ms.  The
strict scan after these rows is 1867 `system-prep-ok*.json` files / 2722 rows /
2722 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1702 early pc5b11dd window fork

The next source fork is
`/home/kokoa/src/qemu-upstream-wasm64-step41-early-window-fork-20260526`, with
build dir
`/home/kokoa/src/build-qemu-upstream-wasm64-step41-early-window-fork-20260526-worker-runtime-pkgdeps`,
artifact `/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1702-early-window`,
and runner `scripts/qemu-wasm64/run-measure-r1702-early-window-lite.sh`.
The artifact hashes are JS
`304d84e8041f45d51c3d8fd040be1c4dd8872ba86fca61eec0418865a62511a5` and Wasm
`c809b59dba454eac5ec8dac3a507aea5b626544c60aea22f21496aea36040aa3`.

r1702 moves the `pc5b11dd` window-hold observation before the `min-exact`
return.  This proved the missing observation point exists:
`early-windowhold-r1` saw `62892/10592/1136` with
`postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly=true`.  However,
with the 1000 ms hold it released immediately because the tail was already idle
for 4251 ms, produced 0 skips, and timed out after transition at 44688 ms with
final exact counts `480851/20988/1399`.

Extending the hold to 10000 ms produced 44767 skips and kept final exact counts
at the early `62892/10592/1136` point, with selected/state tails stopped before
transition, but still no OK.  This is a new under-progress shape: it preserves
the desired `1136` count too aggressively and never reaches the practical OK
state.

The intermediate `early-wh6000-r1` row behaved the same way: it produced 38519
hold skips and stayed at `62892/10592/1136`, with no OK.  This narrows the
source-free hold range: 6000-10000 ms still freezes the row before useful
progress, while 1000 ms releases before it can help.

Moving the window to `1300..1450` captured a later `284243/20988/1399` point
and produced 65673 skips, but final exact counts still advanced to
`702202/31384/1662`; selected/state tails continued about 20.5 s after
transition and the row timed out.

Root-cause update: the r1700 success boundary is not simply "first time
`pc5b11dd` is in the 1136 window."  That first hit is much too early.  The
policy needs two phases: observe the early window without immediately changing
the scheduler, then activate no-guest-timer skip only after additional progress
or tail criteria indicate the row is near the useful r1700 boundary.  A released
early observation must also stop blocking the normal state-boundary path, or it
causes under-progress/no-skip rows.

Fastest practical rows remain unchanged after r1702: classifier r1264 at
8519 ms, raw first-diff r1652 run 2 at 11207 ms but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  Best HPET
recovery remains r1699 at 45033 ms, and best live-tail recovery remains r1700
`pulse512-64-tailidle1000-r1` at 46211 ms.  The strict scan after these rows is
1873 `system-prep-ok*.json` files / 2728 rows / 2728 desktopMs rows / 0 parse
errors / 1 legacy no-results file.

## 2026-05-26 r1703 deferred pc5b11dd activation fork

The next source fork is
`/home/kokoa/src/qemu-upstream-wasm64-step42-deferred-window-fork-20260526`,
with build dir
`/home/kokoa/src/build-qemu-upstream-wasm64-step42-deferred-window-fork-20260526-worker-runtime-pkgdeps`,
artifact
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1703-deferred-window`, and
runner `scripts/qemu-wasm64/run-measure-r1703-deferred-window-lite.sh`.  The
artifact hashes are JS
`e843a1b65ccbf05e0ddc732ea734e897f8ed6a6e53e8c46d588c9ba7a47ed455` and Wasm
`8f482842765731c3bf887ae31a28ee4ecae4d9c2cc7112f5dcceeb41b112c6e1`.

r1703 adds default-off
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_DEFER_UNTIL_MIN_EXACT`.
With this flag, an early `pc5b11dd` window hit is recorded but does not
immediately start skip or release the path.  The window hold can activate later
after the exact minima are met.

Results:

- `defer-wh1000-r1`: the early `62892/10592/1136` window was recorded, but the
  default exact minima were not met.  It timed out after transition at 43217 ms
  with final exact counts `284243/20988/1399`, 0 skips, and 1326 `min-exact`
  waits.
- `defer-min250k-20k-wh1000-r1`: lowering activation minima to
  `5b1120=250000` and `5510e0=20000` activated the deferred window at
  `284243/20988/1399`, produced 6966 hold skips, then released.  It still timed
  out after transition at 43711 ms, with selected/state tails continuing about
  15.5 s after transition.
- `defer-min250k-20k-wh5000-r1`: this row did not observe the early deferred
  window and fell back to regular `state-boundary` skip.  It produced 10752
  skips, over-progressed to `1119393/41780/1925`, and timed out after
  transition at 40827 ms.

Root-cause update: two-phase observation/activation is mechanically viable but
still lacks the right activation signal.  Static exact minima either never
activate, activate too late at `1399`, or miss the deferred signal and revert to
the old over-progress path.  The next policy should key activation on a dynamic
tail transition after the early `1136` observation, not only on exact-count
thresholds.

Fastest practical rows remain unchanged after r1703: classifier r1264 at
8519 ms, raw first-diff r1652 run 2 at 11207 ms but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  Best HPET
recovery remains r1699 at 45033 ms, and best live-tail recovery remains r1700
`pulse512-64-tailidle1000-r1` at 46211 ms.  The strict scan after these rows is
1876 `system-prep-ok*.json` files / 2731 rows / 2731 desktopMs rows / 0 parse
errors / 1 legacy no-results file.

## 2026-05-26 r1704 tail-transition pc5b11dd activation fork

The next source fork is
`/home/kokoa/src/qemu-upstream-wasm64-step43-tail-transition-fork-20260526`,
with build dir
`/home/kokoa/src/build-qemu-upstream-wasm64-step43-tail-transition-fork-20260526-worker-runtime-pkgdeps`,
artifact
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1704-tail-transition`, and
runner `scripts/qemu-wasm64/run-measure-r1704-tail-transition-lite.sh`.  The
artifact hashes are JS
`d35da28f061e0e278a43a68f803ce138eb38fe8d475678b1b204117729731470` and Wasm
`3a4cc34bb35d85500be3f675106d3d622908026db6cdc1f13bae3747d40ad961`.

r1704 adds default-off
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_TAIL_TRANSITION_IDLE_MS`.
After an early `pc5b11dd` window observation, it waits for the selected/state
tail to resume and then become idle for the configured interval.  When that
happens, it bypasses the `min-exact` wait and allows the existing bounded
state-boundary skip path to run with reason
`state-boundary-pc5b11dd-tail-transition`.

Results:

- `tailtrans1000-r1`: OK at 53062 ms.  It deferred at
  `258732/392/1136`, became ready at `650412/30992/1136`, and recorded 3488
  bounded skips.  However, ready was about 1.15 s after the displayed
  transition, so the tail-transition skip did not cause the OK transition.
- `tailtrans1000-pc3w1300-1450-r1`: no OK.  It deferred at
  `282611/10788/1382`, became ready at `702202/31384/1662`, and ready was
  about 19.7 s after transition.
- `tailtrans500-r1`: no transition and no OK.  The final exact counts were
  `37821/636/873`, so the configured `1000..1200` window was never observed.
- `tailtrans500-pc3w800-1200-r1`: no OK.  It deferred at
  `63332/21232/1136`, became ready at `63332/41632/1136`, and ready was about
  15.9 s after transition.

Root-cause update: the dynamic tail-transition trigger is observable and can
coexist with the bounded state-boundary skip path, but it is still too late.
The only OK row reached desktop-visible before the new skip reason became
ready; the non-OK ready rows became ready 15.9-19.7 s after transition.  This
rules out "tail resumed then idled after the early `1136` observation" as the
missing activation signal.  The next source change should search one phase
earlier, likely in the selected/state trail immediately before transition or in
the HPET callback phase that precedes the r1700 live-tail OK rows.

Fastest practical rows remain unchanged after r1704: classifier r1264 at
8519 ms, raw first-diff r1652 run 2 at 11207 ms but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  Best HPET
recovery remains r1699 at 45033 ms, best live-tail recovery remains r1700
`pulse512-64-tailidle1000-r1` at 46211 ms, and r1704's only OK row is slower at
53062 ms.  The strict scan after these rows is 1880 `system-prep-ok*.json`
files / 2735 rows / 2735 desktopMs rows / 0 parse errors / 1 legacy no-results
file.

## 2026-05-26 r1705 early bounded pc5b11dd burst fork

The next source fork is
`/home/kokoa/src/qemu-upstream-wasm64-step44-early-burst-fork-20260526`, with
build dir
`/home/kokoa/src/build-qemu-upstream-wasm64-step44-early-burst-fork-20260526-worker-runtime-pkgdeps`,
artifact `/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1705-early-burst`,
and runner `scripts/qemu-wasm64/run-measure-r1705-early-burst-lite.sh`.  The
final artifact hashes are JS
`b499863d29527a8fc8d91c78520f705efdd3425d072f160237b79e73239838cc` and Wasm
`4fa7bec192f611df0d1d5bc95192c0b754a6f259417e6a530bf9d98400fc489a`.

r1705 adds default-off
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_BYPASS_MIN_EXACT`.
The idea is to use the early `pc5b11dd=1136` window without the continuous
hold that froze r1702: if the row is in the configured window, bypass
`min-exact` and let the normal bounded burst/cooldown plus tail-idle controls
decide how much CPU to skip.  After the first measurement, the same fork was
extended so this window can also bypass the HPET-delta threshold; that proved
necessary because the 80-delta gate was often reached after transition.

Results:

- Before the HPET bypass patch, `earlyburst-pc3w1000-1200-max1200-r1` reached
  transition at 40390 ms but no OK.  Bypass was first observed at
  `259172/11668/1136`, after the useful transition, and the row ended at
  `923993/42660/1925`.
- `earlyburst-pc3w1000-1200-th60-max1200-r1` lowered the threshold to 60 but
  never reached the window, ending at `37821/636/873` with no transition.
- After the HPET bypass patch, `hb-r1` started skip before transition at
  `63332/3144/1136` and `63332/11032/1136`, proving the early gate is reachable.
  It still timed out after transition at 42265 ms and ended in the `1662` path.
- `hb128-r1` recovered, but slowly: OK at 56295 ms, final exact counts
  `650852/31432/1136`, 768 skips.
- `hb256-r1` reached transition at 40200 ms but no OK and ended at
  `506034/31824/1662`.

Root-cause update: the failure is no longer simply that the early `1136` signal
is invisible.  r1705 makes it visible before transition and shows that bounded
skip can act on it.  The first early `1136` state is still too early: strong
bursts drive the row into the late `1662` failure, while weak bursts can recover
only much more slowly than the existing r1699/r1700 best rows.  The next target
should be a later in-window progress band, roughly after the row has reached
`454k/20k/1136` but before it leaves the `1136` window, rather than acting at
`63k/11k/1136`.

Fastest practical rows remain unchanged after r1705: classifier r1264 at
8519 ms, raw first-diff r1652 run 2 at 11207 ms but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  Best HPET
recovery remains r1699 at 45033 ms, best live-tail recovery remains r1700
`pulse512-64-tailidle1000-r1` at 46211 ms, and r1705's only OK row is slower at
56295 ms.  The strict scan after these rows is 1885 `system-prep-ok*.json`
files / 2740 rows / 2740 desktopMs rows / 0 parse errors / 1 legacy no-results
file.

## 2026-05-26 r1705 source-free burst/cooldown sweep

Timeline mining after the initial r1705 rows changed the interpretation of the
"middle band" target.  Successful r1699/r1700 rows do pass through
`454k/20k/1136` and `650k/31k/1136` before transition, but most failed rows
leave the `1136` window before reaching that band.  They are usually around
`62k/10k/1136` or `258k/10k/1136`, then jump to `1399` and later `1662`.
That means a static trigger at `454k/20k/1136` would not fire in the failing
rows that need recovery.

The r1705 artifact was retuned without another source edit:

- 96/64, 112/128, 128/64, 144/128, 160/96, and 256/128 all failed.  The
  failure modes were either early stall, `1399`, or `1662/1925/2188`
  over-progress.
- 128/128 was repeated three times.  It produced 2/3 OK:
  `hb128-r1` at 56295 ms and `hb128-r2` at 46510 ms, while `hb128-r3` failed
  at `923993/42220/1925`.

Root-cause update: the useful r1705 behavior is a narrow control pocket, not a
new stable fastest path.  128/128 can guide the early `1136` state into the
middle `1136` band, but the success is still variable and best OK is 46510 ms,
slower than r1699's 45033 ms and slightly slower than r1700's 46211 ms.  Less
cooldown or stronger bursts push the row into late failure; weaker bursts do
not reliably reach the middle band.  The next source policy should therefore be
adaptive: start from the early `1136` observation, monitor whether selected-PC
progress is moving toward the middle band, and reduce or stop burst pressure
before the row exits to `1399`.

Fastest practical rows remain unchanged after the r1705 sweep: classifier r1264
at 8519 ms, raw first-diff r1652 run 2 at 11207 ms but non-promotion because
`okSignalMs=18135`, and promotion-eligible r1577 run 6 at 12326 ms.  Best HPET
recovery remains r1699 at 45033 ms, best live-tail recovery remains r1700
`pulse512-64-tailidle1000-r1` at 46211 ms, and best r1705 row is `hb128-r2` at
46510 ms.  The strict scan after these rows is 1892 `system-prep-ok*.json`
files / 2747 rows / 2747 desktopMs rows / 0 parse errors / 1 legacy no-results
file.

## 2026-05-26 r1706 adaptive pc5b11dd burst fork

r1706 was forked from r1705 as
`/home/kokoa/src/qemu-upstream-wasm64-step45-adaptive-burst-fork-20260526`
before changing the source policy.  The build directory is
`/home/kokoa/src/build-qemu-upstream-wasm64-step45-adaptive-burst-fork-20260526-worker-runtime-pkgdeps`,
the served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1706-adaptive-burst`, and
the runner is `scripts/qemu-wasm64/run-measure-r1706-adaptive-burst-lite.sh`.
The new default-off source gate is
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_ADAPTIVE_BURST`.

The build passed `ninja qemu-system-x86_64.js`; artifact hashes are JS
`880ca315e7c76178ba21a0abaaedc361144e32a04e64d649b5ed64c2e6dfe840`, Wasm
`8b984b9d92abca9a17392cb3730472d5d860b21c07f53a8a79153775236ba7d6`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Root-cause update: r1706 shows that the strict `pc5b11dd <= 1200` cap was too
narrow for adaptive control.  Default 1200-window adaptive, soft 1200-window
adaptive, and catchup-disabled 128/128-equivalent adaptive all failed.  Widening
the observation window to `pc5b11dd <= 2000` produced the only useful pocket:
`w2000-r1` OK at 53284 ms and `w2000-r2` OK at 45450 ms, while `w2000-r3` and
`w2000-r4` still failed after transition.  The best row's exact path is
`650412/30992/1136` with 1664 adaptive skips.  Soft w2000, lower early cooldown,
and an 80k catchup threshold all failed, usually ending in `1399/1662/1925`.

Fastest recovery accounting changes only within the live-tail/adaptive family:
r1706 `w2000-r2` at 45450 ms beats r1700 `pulse512-64-tailidle1000-r1`
at 46211 ms by 761 ms.  It does not beat r1699 `ladder-soft85-run1` at
45033 ms, so the overall HPET recovery fastest remains unchanged.  Current
fastest rows after r1706 are classifier r1264 at 8519 ms, raw first-diff r1652
at 11207 ms, promotion-eligible r1577 at 12326 ms, HPET recovery r1699 at
45033 ms, and adaptive/live-tail r1706 at 45450 ms.  The r1706 adaptive row is
+37450 ms vs G2 8000, +40450 ms vs G5 5000, about 16.55x native, and
+39956 ms vs the 2x-native 5494 ms target.  The strict scan after these rows is
1905 `system-prep-ok*.json` files / 2760 rows / 2760 desktopMs rows / 0 parse
errors / 1 legacy no-results file.

## 2026-05-26 r1706 follow-up, r1707 escape, and r1708 cap

After the initial r1706 documentation, the remaining source-free retunes showed
the widened adaptive window was still not stable.  `w1400-r1` reached OK at
45817 ms, but repeats failed at `702642/31824/1662` and `546/0/0`.
`w2000-catch80k-stop-r1` stopped in the useful middle band
`455012/21232/1136` without transition, while adding a strong ready phase
over-progressed to `702202/31384/1662`.

r1707 added a source-level `escape` phase in
`/home/kokoa/src/qemu-upstream-wasm64-step46-adaptive-escape-fork-20260526`.
The phase reduces adaptive pressure after `pc5b11dd > 1200` while staying
inside the widened `pc5b11dd <= 2000` window.  The artifact was served from
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1707-adaptive-escape`
with JS `2a082a623f0ca418e7984581b48677782a92da09df6f525aebde1fc78bf2b960`
and Wasm `7b8b02785ecc6b1b1fd50814587fddddb123714eaaed42d8ec03a54e1f561c16`.

The best r1707 row, `esc32c256-r1`, reached transition at 36695 ms and OK at
44488 ms, ending at `680914/31188/1438` with 224 no-guest-timer skips.  This is
the fastest recovery OK observed so far, 545 ms faster than r1699
`ladder-soft85-run1` at 45033 ms.  The repeat behavior is not promotable:
`esc32c256-r2` ended at `923553/41780/1925`, `esc32c256-r3` ended at
`506034/31824/1662`, and neighboring escape settings either stalled before the
window or stopped at `1399/1662`.

r1708 added
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_TOTAL_SKIP_CAP` in
`/home/kokoa/src/qemu-upstream-wasm64-step47-adaptive-escape-cap-fork-20260526`.
The served artifact was
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1708-adaptive-escape-cap`
with JS `2b903885dccbdc460e9ab29f6546044418eab387b1721e5b999e2f00e6fceb78`
and Wasm `5f773dad4613e4ce986e0a05c19e409d0af4284da692030d02d8f3e939e708d4`.
The cap rows did not recover: cap256 ended at `676691/21184/1399`, cap288 at
`923553/41780/1925`, and cap320 at `702202/31384/1662`.

Root-cause update: the escape phase found a faster recovery basin but also
sharpened the failure boundary.  Total skip count is not a sufficient control
signal; the system can land at `1399`, `1662`, or `1925` at nearby caps.  The
next useful policy needs a state-based exit from escape, probably tied to
selected/state tail movement or a direct recovery signal after `pc5b11dd`
leaves `1136`, rather than a static skip budget.

Current fastest rows after r1708 are classifier r1264 at 8519 ms, raw
first-diff r1652 at 11207 ms but non-promotion, promotion-eligible r1577 at
12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.  The r1707
recovery row is +36488 ms vs G2 8000, +39488 ms vs G5 5000, about 16.20x
native, and +38994 ms vs the 2x-native 5494 ms target.  The latest strict scan
is 1921 `system-prep-ok*.json` files / 2776 rows / 2776 desktopMs rows / 0
parse errors / 1 legacy no-results file.

## 2026-05-26 r1709 prewindow-risk result

r1709 tested whether the high `pc56867d0` selected-PC pattern that separates
many failed r1706/r1707 repeats could be turned into a rescue trigger before
the `pc5b11dd` window.  The fork is
`/home/kokoa/src/qemu-upstream-wasm64-step48-prewindow-risk-fork-20260526`,
served from
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1709-prewindow-risk`, with
runner `scripts/qemu-wasm64/run-measure-r1709-prewindow-risk-lite.sh`.

The first rows exposed a source bug: `pc56867d0PrewindowRisk` was scoped inside
one state-boundary block and then read in the later adaptive block, producing
`ReferenceError: pc56867d0PrewindowRisk is not defined`.  After moving that
state to the outer EM_JS function scope, the rebuilt artifact hashes are JS
`3fe842cfb294304e85e31da8fbbabba21b8af34cc0a85faf13af6de9b3cdc942`, Wasm
`356bfd158fb143be5a6f50095672a872418cbd9d0923bb587e237e92b6144da6`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Post-fix measurements did not recover:

- `risk32-scopefix-r1`: transition 41548 ms, no OK, final
  `21184/702202/1662`, 544 skips.
- `risk256-p16c128-r1`: transition 41351 ms, no OK, final
  `42220/924433/1925`, 736 skips.
- `risk32-cap224-r1`: transition 38760 ms, no OK, final
  `41780/1119393/1925`, 224 skips.

Root-cause update: high prewindow `pc56867d0` is a classifier, not a usable
rescue trigger for the current adaptive policy.  Once this high-return path is
visible, adding prewindow or escape pressure tends to push the run into
`1662/1925`; even a total skip cap matching the r1707 success count does not
hold the recovery path.  The next policy should use high `pc56867d0` as an
exclusion or escape-kill signal and search one layer earlier than worker
snapshots, because the signal can jump from 0 to more than 2000 between samples.

Current fastest rows after r1709 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
That recovery row is still +36488 ms vs G2 8000, +39488 ms vs G5 5000, about
16.20x native, and +38994 ms vs the 2x-native 5494 ms target.  The latest
strict scan after r1709 is 1928 `system-prep-ok*.json` files / 2783 rows /
2783 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1710 pc56867d0 window-guard result

Three source-free checks after r1709 ruled out simple stop/cap variants:
r1709 `risk32-pre0-esc0-r1` still failed at `31384/727713/1925`, r1707
`esc0-r1` stalled at `196/37381/873` with no transition, and r1708
`cap224-r1` failed at `21184/675923/1399` even though 224 skips matches the
r1707 success row's total skip count.

r1710 was forked as
`/home/kokoa/src/qemu-upstream-wasm64-step49-pc56-window-guard-fork-20260526`.
It adds default-off
`QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD`,
which suppresses adaptive skip inside the active `pc5b11dd` window once
`pc56867d0` selected-PC returns pass a configured threshold.  The served
artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1710-pc56-window-guard`;
hashes are JS
`1261dda105a667bebd0ae377903a321990a6695e665ffbde5299bd00a4d20fa1`, Wasm
`b77ee3d6e94acb0de787475f40f567aa037f4d5d1a038949f0fe3435dcaec723`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Measured rows:

- `guard2048-r1`: transition 39269 ms, no OK, final
  `41780/1119393/1925`, 0 skips.  The guard activated and prevented adaptive
  skip, but the run still naturally progressed to `1925`.
- `guard4096-r1`: transition 39517 ms, no OK, final `41780/923553/1925`, 256
  skips.  Letting the controller apply some early pressure before the guard
  also failed.

Root-cause update: high `pc56867d0` is a real discriminator, but not a late
control lever.  It is not enough to stop or cap adaptive skipping after the high
return count is visible; the run is already on a failure path that can progress
to `1399/1925` without further skip help.  The next fork should instrument the
first `pc56867d0` threshold crossing at the selected-loop callback level, with
exact counters, HPET delta, and tail timestamps captured at the crossing, then
target the cause of entering that path rather than adding more window skip
guards.

Current fastest rows after r1710 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
That recovery row remains +36488 ms vs G2 8000, +39488 ms vs G5 5000, about
16.20x native, and +38994 ms vs the 2x-native 5494 ms target.  The latest
strict scan after r1710 is 1933 `system-prep-ok*.json` files / 2788 rows /
2788 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1711 pc56867d0 crossing-stats result

r1711 was forked from r1710 as
`/home/kokoa/src/qemu-upstream-wasm64-step50-pc56-crossing-stats-fork-20260526`.
It adds default-off
`QEMU_WASM64_TCG_SELECTED_PC56867D0_CROSSING_STATS=1`, which records exact
post-diff counters, HPET delta, selected-loop scheduling data, tail timestamps,
and adaptive state when `pc56867d0` first crosses configured selected-loop return
thresholds.  The served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1711-pc56-crossing-stats`;
hashes are JS
`b0d1a8afcacc5eb4d19bac28d5bd6be7b4f75980424d4af7cd8ca2ca40a1da34`, Wasm
`648dc52be1a06e60f1b8e1bf40c789c45ae6479e5cd193583a33d87cf104bcca`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Measured rows:

- `cross-r1`: transition 40339 ms, no OK, final `42220/1119833/1925`.
  `pc56867d0` crossed 512/1024/1536/2048 at exact `636/37821/873`, then crossed
  4096 at `11032/63332/1136`.
- `cross-r2`: no transition/OK, final `21232/455012/1136`.  Only crossing 512
  occurred, at exact `636/259172/1136`.
- `cross-soft-r1`: transition 46215 ms, no OK, final `20988/284243/1399`.
  `pc56867d0` crossed 512/1024/1536/2048 at exact `196/37381/873`, then crossed
  4096 at `10592/62892/1136`.

Root-cause update: high `pc56867d0` is not just a late symptom after
`pc5b1120` or `pc5b11dd` has already over-progressed.  In two transitioning
rows it crosses the low/high classifier boundary while exact counters are still
near the early stalled shapes (`196/37381/873` or `636/37821/873`), and only
later crosses 4096 around the jump toward `pc5b11dd=1136`.  The control problem
is therefore one layer earlier than r1709/r1710 gates: find why the selected
loop starts repeatedly revisiting `pc56867d0` from the low-exact state, then
compare that route/TB/import source against the r1707 success row.

Current fastest rows after r1711 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
That recovery row remains +36488 ms vs G2 8000, +39488 ms vs G5 5000, about
16.20x native, and +38994 ms vs the 2x-native 5494 ms target.  The latest
strict scan after r1711 is 1936 `system-prep-ok*.json` files / 2791 rows /
2791 desktopMs rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1712 pc56867d0 TB fingerprint result

r1712 was forked from r1711 as
`/home/kokoa/src/qemu-upstream-wasm64-step51-pc56-tb-fingerprint-fork-20260526`.
It adds default-off `QEMU_WASM64_TCG_SELECTED_PC_TB_FINGERPRINT=1` to record the
TB pointer, counter, Wasm/import sizes, import names, helper class, trace
counters, and superblock metadata at selected-PC entries and crossings.  The
served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1712-pc56-tb-fingerprint`;
hashes are JS
`7b25d00d38fd3400b0a0a09596815aa8c44707076d6510ba91d10f0752586a49`, Wasm
`5efd2f3ef7385acb4835d9bf0153c26aec5af06d19d2c6bc2e671a0371754561`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The fingerprint rows all identify the same `pc56867d0` shape:
route 4 (`normal-wasm-instance`), one already-instantiated TB (`counter=1000`),
Wasm size 1886 bytes, a single `helper_stq_mmu` import, helper class
`store-mmu-only`, no trace hot count, and no superblock chain.  `tb-r1`,
`tb-r2`, and `tb-soft-r1` still failed, ending at `1662`, `1662`, and `1399`;
the 512-2048 crossings were at exact `196/37381/873`, and the 4096 crossing was
at `10592/62892/1136`.

Two source-free controls sharpened the diagnosis:

- Forcing only `0x7ff8856867d0` to TCI at HPET delta 60 eliminated selected-loop
  returns (`pc56867d0=0`, 116840 force hits) but failed at
  `20988/88403/1399`.
- Lowering only that PC's same-TB loop budget to 1 at HPET delta 60 reached OK
  once at 54725 ms, final `41388/480083/1399`, but the repeat failed at
  `31384/702202/1662`.

Root-cause update: the bad path is now a specific small store-helper Wasm TB,
not a generic high-PC or generic skip-count condition.  A blunt TCI escape is
too early and lands at `1399`; a per-PC same-TB loop cap can re-open recovery
but is not stable as a static rule.  The next policy should be phase-aware:
cap the `0x7ff8856867d0` same-TB loop after the low-exact plateau and before
the 4096 crossing, then release or retune it around `pc5b11dd=1136/1399`.

Current fastest rows after r1712 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
The new r1712 OK row is slower and not repeat-stable.  The latest strict scan
after r1712 is 1943 `system-prep-ok*.json` files / 2798 rows / 2798 desktopMs
rows / 0 parse errors / 1 legacy no-results file.

## 2026-05-26 r1713 pc56867d0 phase budget result

r1713 was forked from r1712 as
`/home/kokoa/src/qemu-upstream-wasm64-step52-pc56-phase-budget-fork-20260526`.
It adds default-off
`QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BUDGET`, a phase-aware cap inside
`wasm64_get_post_input_pc_same_tb_loop_budget` for only
`0x7ff8856867d0`.  The served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1713-pc56-phase-budget`;
hashes are JS
`c8926a6f8f8d9355a47c26b7d055f22301b7f483be4015fd301a38a1584dcc67`, Wasm
`1d172cd8a27767df08c141163a4382dce65399226a798a8ca92dac17ea2a3c05`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The policy worked as an actuator but not as a recovery policy.  In `phase-r1`,
budget 1 was applied only between selected-loop returns 2048 and 4096, and the
4096 crossing stayed at exact `196/37381/873` with loop count 1 instead of the
r1712 failure jump to `10592/62892/1136`.  The row still failed at
`20988/284243/1399`.  Wider variants failed too: `phase8192-r1` ended at
`31384/505594/1662`, while unbounded `pc5b11dd <= 1398/1399/1661` variants
ended at `1399` without OK.

Root-cause update: capping the store-helper TB is necessary but not sufficient.
It can hold the low plateau, but cap-only control under-progresses
`pc5510e0` or lets the run drift to `1662` when held too long.  The r1712
static budget1 OK row likely depended on a later release/ready balance, not
only the initial cap.  The next fork should make that explicit: budget 1 through
the 4096 crossing, then a controlled release or higher budget once
`pc5b11dd` reaches 1136/1399 while `pc5510e0` is still below the recovery band.

Current fastest rows after r1713 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
r1713 produced no OK rows.  The latest strict scan after r1713 is 1949
`system-prep-ok*.json` files / 2804 rows / 2804 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.

## 2026-05-26 r1714 pc56867d0 release budget result

r1714 was forked from r1713 as
`/home/kokoa/src/qemu-upstream-wasm64-step53-pc56-release-budget-fork-20260526`.
It adds a default-off release phase to the r1713 controller inside
`wasm64_get_post_input_pc_same_tb_loop_budget`, still scoped only to guest PC
`0x7ff8856867d0`.  The served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1714-pc56-release-budget`;
hashes are JS
`32c2e76628e296e6a9b5274713068cd73164bd04ba05f6a61bb7d31f28be9b17`, Wasm
`e395b1ca11472e412fd5f79ac5664f19f1519344892e5c451b2999d714dd4c7e`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The release controller works as an actuator but not as a recovery policy.  In
`rel4-r1`, budget 1 was applied 2048 times and release budget 4 was applied
12291 times.  The row transitioned at 45359 ms but produced no OK and ended at
`31384/505594/1662`; the first `pc56867d0` crossings were already at
`10592/258732/1136`, and the last release exact counters were
`21184/480083/1399`.  The `rel16-r1` row did not reach the controlled
`pc56867d0` phase in this run: desktop at 10403 ms, no transition/OK, final
`196/37381/873`, `pc56867d0=0`.

Root-cause update: a two-phase cap/release controller is still too coarse.
Budget 4 releases the store-helper TB enough to fall back into the `1662`
failure basin; budget 16 was not reached in the representative run.  The
readiness condition cannot be only "`pc5b1120` is high enough while `pc5b11dd`
is 1136..1399"; r1714 satisfied that shape at the crossings and still failed.
The next fork should add a stricter release model, such as smaller release
budget, release cooldown, or release gated by `pc5510e0` staying within a narrow
recovery-progress band.

Current fastest rows after r1714 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
r1714 produced no OK rows.  The latest strict scan after r1714 is 1951
`system-prep-ok*.json` files / 2806 rows / 2806 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.  No date-rollover refresh was needed because local
time is still 2026-05-26 JST.

## 2026-05-26 r1715 pc56867d0 release cooldown result

r1715 was forked from r1714 as
`/home/kokoa/src/qemu-upstream-wasm64-step54-pc56-release-cooldown-fork-20260526`.
It adds default-off release cooldown controls to the `pc56867d0` controller:
`RELEASE_COOLDOWN_CHECKS`, `RELEASE_COOLDOWN_MS`, and
`RELEASE_COOLDOWN_BUDGET`.  The served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1715-pc56-release-cooldown`;
hashes are JS
`00cedd63b18860a513d7c8bd6092f41aafa1e59d8ff570ff1ec4142c8841b91e`, Wasm
`32dbed89aede1c4d58c77b50000b83a59f896f76a6df690561a7a76c255dbb6d`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The cooldown actuator brackets the failure.  With release budget 2 and cooldown
32, the row transitioned at 42871 ms but fell back into `31384/309754/1662`.
With cooldown 48/56/64, the rows stayed below `1662` but stalled at
`20988/284243/1399` or `21184/480083/1399`.  Relaxing the `pc5b11dd` cap from
1399 to 1450 did not reach the r1707 success band; it overshot to
`31384/702202/1662` and `41780/1119393/1925`.

Root-cause update: continuous release was too coarse, and cooldown proves there
is a narrow release-volume boundary.  However, cooldown currently ignores the
exact-counter window once armed.  That makes it unable to move from
`pc5b11dd=1399` toward the r1707 success shape (`pc5b11dd=1438`) without
overshooting.  The next fork should make cooldown exact-window aware: disarm or
switch budget when `pc5b11dd`, `pc5b1120`, or `pc5510e0` leaves the release
window, then use a separate ready band around the r1707 success counters.

Current fastest rows after r1715 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
r1715 produced no OK rows.  The latest strict scan after r1715 is 1959
`system-prep-ok*.json` files / 2814 rows / 2814 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.  No date-rollover refresh was needed because local
time is still 2026-05-26 JST.

## 2026-05-26 r1716 pc56867d0 window-aware cooldown result

r1716 was forked from r1715 as
`/home/kokoa/src/qemu-upstream-wasm64-step55-pc56-window-aware-cooldown-fork-20260526`.
It adds default-off cooldown window recheck controls:
`RELEASE_COOLDOWN_RECHECK_WINDOW` and `RELEASE_COOLDOWN_EXIT_BUDGET`.  The
served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1716-pc56-window-aware-cooldown`;
hashes are JS
`4f8b456beac51cc9b184bb01e88a5cbac3cace01f4ced6684ad90fcc56db10f2`, Wasm
`baae153a59ac036b83f2f144022b0d87c59cb69cf50cc544b6b4c67cac900c0c`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The new actuator can mechanically disarm, but the callback location is too
sparse.  `win-cool64-p2max650k-r1` recorded one disarm and one exit-budget hit
at exact `21184/676691/1399` with `lastCooldownExitReason=pc5b1120-max`, but it
still ended at `31384/702202/1662`.  Other `p3max1450` rows overshot to
`1662` with no disarm because no later `pc56867d0` budget callback observed the
window exit.  One row, `win-cool48-r1`, reached OK at 55147 ms, but it did not
exercise the controller (`pc56867d0=826`, no hits/release/cooldown) and did not
repeat.

Root-cause update: the release/cooldown state cannot live only in the
`pc56867d0` same-TB budget callback.  That callback is the right place to
control this TB, but not a sufficiently frequent observer for exact-counter
window exits.  The next fork should move or mirror the release-window check into
a more frequent boundary, such as the post-input state-boundary skip path or the
exact probe update path, then use that global state to gate the `pc56867d0`
budget callback.

Current fastest rows after r1716 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
r1716 produced one slower non-repeat OK row that did not exercise the new
controller.  The latest strict scan after r1716 is 1967 `system-prep-ok*.json`
files / 2822 rows / 2822 desktopMs rows / 0 parse errors / 1 legacy no-results
file.  No date-rollover refresh was needed because local time is still
2026-05-26 JST.

## 2026-05-26 r1717 boundary-window-sync attempt and WSL blocker

r1717 was forked from r1716 as
`/home/kokoa/src/qemu-upstream-wasm64-step56-pc56-boundary-window-sync-fork-20260526`.
It mirrors release-window observation from the sparse `pc56867d0` budget
callback into the post-input boundary path, then lets the `pc56867d0` callback
honor that boundary state through
`QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BOUNDARY_WINDOW_SYNC=1`.  The
served artifact is
`/home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1717-pc56-boundary-window-sync`;
hashes are JS
`09571fd77e4a379ba02d6f132c7e921a3a9bd72d9a8742f23125fc15ecf4d1dd`, Wasm
`e1c001a4975169b87e5c44d2145cc8fe81f18d2ed888d0669759f9b183c649ed`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

The r1717 build and static checks passed, but measurement is currently blocked
by WSL launch instability rather than a usable QEMU result.  The first paired
`boundary-cool64-r1` / `boundary-cool48-r1` attempt timed out without JSON.
After stopping only those r1717 wrapper processes, new WSL commands repeatedly
failed with `getpwnam(kokoa) failed` / `getpwuid(1000) failed`.  `wsl
--terminate Ubuntu-24.04` and later `wsl --shutdown` recover only the first WSL
command; the next WSL invocation returns the same user-lookup failure.  A
standalone Playwright `about:blank` launch succeeds immediately after
`wsl --shutdown`, but r1717 measurement attempts then either fail before click
(`display canvas has no clickable bounding box`), fail during `page.goto`
because the browser target closes, or hang until the 300 s harness timeout.

Root-cause update: r1717 has not yet falsified or validated the boundary-sync
design.  There are 0 r1717 JSON rows, so the current fastest rows remain
classifier r1264 at 8519 ms, raw first-diff r1652 run 2 at 11207 ms but
non-promotion, promotion-eligible r1577 run 6 at 12326 ms, and fastest recovery
r1707 `esc32c256-r1` at 44488 ms.  The strict scan remains 1967
`system-prep-ok*.json` files / 2822 rows / 2822 desktopMs rows / 0 parse errors
/ 1 legacy no-results file.  No date-rollover refresh was needed because local
time is still 2026-05-26 JST.  Before drawing any performance conclusion from
r1717, fix or avoid the WSL consecutive-launch failure and rerun the measurement
single-threaded.

## 2026-05-26 WSL rootfs integrity finding during r1717 retry

The r1717 follow-up did not reach a new QEMU data point.  The blocker has been
identified as WSL filesystem integrity:

- A successful first launch of `Ubuntu-24.04` reports in `dmesg` that `/dev/sdd`
  had a previous `IO failure`, was marked as needing filesystem check, and was
  mounted with errors.
- The distro VHD is
  `C:\Users\kokoa\AppData\Local\wsl\{2966cfae-e11e-48a3-ab9a-bc4115b56f81}\ext4.vhdx`.
  From `wsl --system`, the VHD is visible as `/dev/sdd`.
- Read-only `e2fsck -fn /dev/sdd` reports orphaned inodes, deleted inodes with
  zero dtime, bitmap/free-count differences, and `Filesystem still has errors`.
- `e2fsck -p /dev/sdd` could not repair because `/dev/sdd is in use` from the
  WSL system environment.  Disabling WSLg in `~/.wslconfig` was tested and
  reverted because it prevents `wsl --system` from starting.

This explains the observed measurement instability: new WSL launches can fail
before running QEMU with `getpwnam(kokoa) failed`, `getpwuid(1000) failed`,
`/home/kokoa/.profile: Input/output error`, `/usr/bin/node: Input/output
error`, or OpenSSL config I/O errors.  Therefore r1717 still has no performance
meaning: it has 0 JSON rows and has not validated or invalidated the
boundary-window-sync design.  The next root-cause step is environmental repair
or replacement of the WSL rootfs, then rerun the new
`diag-r1717-boundary-window-sync-lite` helper before returning to normal
measurement.

## 2026-05-26 r1717 result after repaired WSL distro fork

The rootfs problem was worked around without overwriting the original distro:
the original `Ubuntu-24.04` VHDX was copied to
`E:\win\backups\wsl\2026-05-26-Ubuntu-24.04-ext4-before-fsck\ext4.vhdx`,
the copy was repaired with `e2fsck -fy` from `wsl --system`, and the repaired
copy was imported in place as `Ubuntu-24.04-fsck-20260526`.  A read-only
`e2fsck -fn` after repair reported no remaining filesystem errors, and the new
distro passed consecutive launch smoke as user `kokoa`.

On this repaired distro, the r1717 diagnostic helper reached the page and
display: `page.goto` succeeded at 10985 ms and the `#display` bounding box
became nonzero at about 31207 ms.  That explains the previous
`display canvas has no clickable bounding box` failures with the 30000 ms
desktop wait.

Two r1717 measurements were then collected with 90000 ms desktop/OK timeouts:

- `boundary-cool48-fsck-r1`: desktop 19067 ms, transition 48827 ms, no OK,
  exact `21428/410041/1399`.  Boundary-window sync was active; release hits
  were 103, cooldown hits 4916, and boundary-window checks 3931.
- `boundary-cool64-fsck-r1`: desktop 20593 ms, transition 49423 ms, no OK,
  exact `20988/480851/1399`.  Boundary-window sync was active; release hits
  were 296, cooldown hits 18940, and boundary-window checks 3140.

Root-cause update: r1717 validates that the new boundary observer is wired and
measurable, but it does not solve the recovery.  Both rows remain inside the
configured release window and stall in the `1399` basin, so the new observer has
nothing to block or disarm.  The missing control is now more precise: the
release model needs an in-window progress objective, not only an out-of-window
exit.  It must keep `pc5b1120` moving toward/above the r1707 success region
while nudging `pc5b11dd` past 1399 toward about 1438 without overshooting into
1662.

Current fastest rows after r1717 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
The latest strict scan is 1969 `system-prep-ok*.json` files / 2824 rows /
2824 desktopMs rows / 0 parse errors / 1 legacy no-results file, including
2 r1717 JSON rows.  No date-rollover refresh was needed because local time is
still 2026-05-26 JST.

## 2026-05-26 r1718 progress-band result

r1718 adds an in-window progress band on top of the r1717 boundary observer.
The fresh build initially selected host zlib and failed on missing `zlib.h`
under emcc; rebuilding after forcing pkg-config to
`/builddeps/target/lib/pkgconfig` fixed the build.  The served artifact hashes
are JS `27cf619ba62fc2567780674e016ccb41a5e8d4bb3400de157b569d017d22cf31`,
Wasm `e51aaade22c5dd651ed2f410d655f4e9b5fa17ecd983097a635b6d788722dc0b`,
and vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Two repaired-distro measurements were collected with 90000 ms desktop/OK
timeouts:

- `progress-cool64-fsck-r1`: desktop 23046 ms, transition 43574 ms, no OK,
  state `sysprep-dialog-open`, exact `11228/278378/1333`, adaptive exact
  `21428/284683/1399`.  The progress band was checked but did not activate
  because the exact path stayed below the 350k `pc5b1120` minimum.
- `progress-cool48-fsck-r1`: desktop 18099 ms, transition 41169 ms, no OK,
  state `sysprep-dialog-open`, exact `32020/898042/1662`, adaptive exact
  `42220/929390/1985`.  The last useful release exact was
  `21624/676691/1399`, so the progress target can push `pc5b1120` beyond 650k,
  but the row then overshoots into the known bad `pc5b11dd >= 1662` basin.

Root-cause update: the r1718 result narrows the missing control.  r1717 was
under-progress in the 1399 basin; r1718 cool48 proves that more in-window drive
can reach the `pc5b1120` target but needs a clamp/disarm immediately after that
handoff, before `pc5b11dd` escapes the 1399-1450 safe window.  This does not
update any fastest row because neither r1718 measurement reached OK.

Current fastest rows after r1718 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
The latest strict scan is 1971 `system-prep-ok*.json` files / 2826 rows /
2826 desktopMs rows / 0 parse errors / 1 legacy no-results file, including
2 r1717 JSON rows and 2 r1718 JSON rows.  No date-rollover refresh was needed
because local time is still 2026-05-26 JST.

## 2026-05-26 r1719 progress-target clamp result

r1719 adds an after-target clamp/disarm path on top of the r1718 progress
band.  The served artifact hashes are JS
`abb078b1043e3e38144e5af2d23eb9eeff61f395515dc2a0659373e28d787464`, Wasm
`64e86e4a337ccb750b68ba94a1f913a8814531629278a24cdd699c0796846072`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.
The initial measurement attempt failed before JSON output because the long
case suffix exceeded the Windows screenshot path limit; the runner was updated
to shorter suffixes and revalidated with `bash -n`.

Two repaired-distro measurements were collected with 90000 ms desktop/OK
timeouts:

- `cool48-target650k-clamp16-r1`: desktop 19557 ms, OK/transition 47615 ms,
  state `desktop-visible`, `okSignal=true`, exact/adaptive
  `31432/650852/1136`.  The target clamp was configured and checked, but never
  activated because `pc5b11dd=1136` is below the configured `1399..1450`
  target window.
- `cool64-target650k-clamp16-r1`: desktop 18533 ms, transition 45051 ms, no
  OK, state `sysprep-dialog-open`, exact `11228/279445/1344`, adaptive
  `31824/506034/1662`.  Progress band hit 12 times, but the exact path never
  reached the 650k target inside the safe window, so the target clamp again did
  not activate.

Root-cause update: r1719 confirms the clamp wiring is present but the measured
rows did not enter the intended clamp condition.  The new OK row is useful
because it shows a low-`pc5b11dd=1136` route can reach `pc5b1120 ~= 650k` and
recover, but it is slower than r1707 and does not update the fastest list.
The next design should treat the `1136` low basin as an explicit route or
widen the handoff condition, instead of assuming all recoverable paths pass
through the `1399..1450` progress window.

Current fastest rows after r1719 remain classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and fastest recovery r1707 `esc32c256-r1` at 44488 ms.
The r1719 OK row is 47615 ms, which is +3127 ms behind r1707 and +2582 ms
behind the prior stable HPET r1699 `ladder-soft85-run1` at 45033 ms.  The
latest strict scan is 1973 `system-prep-ok*.json` files / 2828 rows /
2828 desktopMs rows / 0 parse errors / 1 legacy no-results file, including
2 r1717 JSON rows, 2 r1718 JSON rows, and 2 r1719 JSON rows.  No
date-rollover refresh was needed because local time was still
2026-05-26 14:04 JST.

## 2026-05-26 r1719 source-free retune result

Follow-up source-free retunes on the r1719 artifact refined the root cause:

- `cool48-target650k-clamp16-r2` failed at `31824/754222/1662`, no OK.  It
  again entered the progress band and overshot.
- A misquoted target480 attempt produced a valid no-suffix clamp16 repeat.  In
  that row target clamp finally fired 60 times at budget16, last target-clamp
  exact `21624/676363/1399`, but the run still failed at
  `31824/701874/1662`.  Therefore the missing action is not merely "fire the
  target clamp"; returning budget16 after target is too permissive.
- `cool48-target650k-clamp16-b1-r1`, using
  `PROGRESS_TARGET_CLAMP_BUDGET=1`, reached OK at 39988 ms with exact
  `20988/284243/1399` and adaptive `41388/1067603/1399`.  This is the fastest
  observed recovery OK so far, but target clamp did not fire in that row.
- The immediate repeat `b1-r2` failed at `32020/727385/1925`, so the budget1
  retune is not stable.
- Target480/budget1 rows did not exercise clamp either: one slow OK stayed in
  the low `1136` basin, and one timed out at `21672/455452/1136`.

Root-cause update: the safe-window target can be reached
(`21624/676363/1399`), but the current post-target behavior lets the adaptive
boundary path continue until `pc5b11dd` escapes into `1662/1925`.  The next
source fork should latch the safe-window target and use it as a boundary
handoff/hold signal, not just a same-TB loop budget return.  The fastest
observed recovery row is now r1719 `b1-r1` at 39988 ms, but it is a non-repeat
diagnostic until the handoff is stabilized.

Current fastest rows after this retune are classifier r1264 at 8519 ms, raw
first-diff r1652 run 2 at 11207 ms but non-promotion, promotion-eligible r1577
run 6 at 12326 ms, and best observed recovery r1719
`cool48-target650k-clamp16-b1-r1` at 39988 ms.  The best stable/prior HPET
recovery remains r1699 `ladder-soft85-run1` at 45033 ms, and the previous
observed recovery leader r1707 `esc32c256-r1` was 44488 ms.  The latest strict
scan is 1979 `system-prep-ok*.json` files / 2834 rows / 2834 desktopMs rows /
0 parse errors / 1 legacy no-results file, including 2 r1717 JSON rows,
2 r1718 JSON rows, and 8 r1719 JSON rows.  No date-rollover refresh was needed
because local time was still 2026-05-26 14:29 JST.

## 2026-05-26 r1720 progress-target hold result

r1720 adds a source-level safe-window target latch.  When the
`pc56867d0` phase target clamp fires, the source now records
`progressTargetHoldActive` and the exact counters; the boundary/adaptive
no-guest-timer path can then return 0 with wait reason `progress-target-hold`.
This was built from the step59 fork with the emsdk 3.1.74 toolchain after a
failed `/usr/bin/emcc` 3.1.6 build exposed syscall-stub prototype conflicts.
The served artifact hashes are JS
`608dc37326676c6a370e385bd78c0c1cf759fc48ca1e32b2b1b95859a9d74bfe`, Wasm
`bb35fac66374dd6b6fa30653e8c01ce7627bf2ac892d70b5ad04b2e9d46f5f7e`, and
vm-worker `902c19332fbaeeedba4328ea5213f54d30c21bebf217c80b0e9234e448a935ec`.

Measured rows:

- target650/hold16 did not latch and failed at `31824/506034/1662`.
- target480/hold16 latched at `21184/480083/1399` with 60 hold hits, but the
  boundary observer still later saw `31384/505594/1662`; it failed with the
  dialog open.
- target480/hold1 latched at `21624/480083/1399` with 360 hold hits, and the
  boundary hold current stayed at the same `21624/480083/1399`.  This proves
  the hard hold can freeze the adaptive path at the intended safe target, but
  it still left the sysprep dialog open.

Root-cause update: r1720 confirms that the missing primitive can now be wired
across the phase and boundary/adaptive paths.  A permanent hold is too strict:
it prevents the `1662` runaway in the target480/budget1 case, but it also
prevents the remaining transition to OK.  The next design should use the latch
as a staged handoff, such as a bounded post-target pulse with a hard
`pc5b11dd <= 1450` guard, rather than a simple stop.

Current fastest rows remain classifier r1264 at 8519 ms, raw first-diff r1652
run 2 at 11207 ms but non-promotion, promotion-eligible r1577 run 6 at
12326 ms, and best observed recovery r1719
`cool48-target650k-clamp16-b1-r1` at 39988 ms.  r1720 produced no OK row.  The
latest strict scan is 1982 `system-prep-ok*.json` files / 2837 rows /
2837 desktopMs rows / 0 parse errors / 1 legacy no-results file, including
2 r1717 JSON rows, 2 r1718 JSON rows, 8 r1719 JSON rows, and 3 r1720 JSON
rows.  No date-rollover refresh was needed because local time was still
2026-05-26 14:54 JST.
