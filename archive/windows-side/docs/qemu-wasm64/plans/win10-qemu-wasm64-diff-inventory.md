# Win10 QEMU-Wasm64 Branch / Diff Inventory

作成日: 2026-05-15

## 対象

- 計画書: `E:\win\win10-qemu-wasm64-migration-plan.md`
- WSL リポジトリ: `/home/kokoa/src/qemu-upstream-wasm64-step1`
- 元ブランチ: `review/wasm64-split-series-b16bfea`
- Win10 作業ブランチ: `qemu-upstream-wasm64-step1-win10`
- 分岐元 HEAD: `29e3e59`

## 現在の未コミット差分

`qemu-upstream-wasm64-step1-win10` 上で、既存ファイル 9 件の変更と新規ファイル 8 件を保持している。
差分は破棄・stash・commit していない。

```text
 M contrib/wasm64-browser/index.html
 M contrib/wasm64-browser/README.md
 M include/ui/console.h
 M meson.build
 M qapi/ui.json
 M ui/input.c
 M ui/meson.build
 M util/meson.build
 M util/osdep.c
?? contrib/wasm64-browser/module-win10-bios.js
?? contrib/wasm64-browser/module-win10-installer.js
?? contrib/wasm64-browser/serve-coop.py
?? contrib/wasm64-browser/win10-input-smoke.js
?? contrib/wasm64-browser/win10-browser-vm.md
?? contrib/wasm64-browser/win10-storage-overlay.md
?? ui/wasm-canvas.c
?? util/wasm-syscall-stubs.c
```

`git diff --check` は問題なし。

## 差分の分類

### 1. Browser loader / smoke UI

- `contrib/wasm64-browser/index.html`
- `contrib/wasm64-browser/README.md`
- `contrib/wasm64-browser/module-win10-bios.js`
- `contrib/wasm64-browser/module-win10-installer.js`
- `contrib/wasm64-browser/serve-coop.py`
- `contrib/wasm64-browser/win10-input-smoke.js`
- `contrib/wasm64-browser/win10-browser-vm.md`
- `contrib/wasm64-browser/win10-storage-overlay.md`
- 目的: xterm 単体の smoke UI から、Canvas 表示とシリアル表示を併用できる browser pack UI へ拡張する。
- Win10 移行での扱い: Firmware/WinPE/Win10 画面表示の受け皿になるため、Win10 本線へ持ち込む。
- 主な変更:
  - `#display-canvas` と `#display-wrap` を追加。
  - `Module.hideSerialTerminal` で serial terminal を隠せるようにする。
  - `memory64_mode` / `instantiate_num` / `initial_memory` / `env` を URL query から上書き可能にする。
  - Win10 BIOS smoke 用に `-display wasm-canvas`、SeaBIOS 用 `-L pack/`、IDE `pack/empty.raw`、usb-kbd、usb-tablet、std VGA の起動 module を追加。
  - Win10 installer/WinPE smoke 用に IDE CD-ROM の起動 module を追加。
  - COOP/COEP 付きのローカルHTTP server helperを追加。
  - P0/P1 の BIOS smoke pack 再生成手順、Win10 installed raw のローカル作成手順、native ISO smoke 結果、input smoke 手順を追加。
  - OPFS overlay 設計を追加。

### 2. wasm-canvas display / input backend

- `ui/wasm-canvas.c`
- `qapi/ui.json`
- `ui/meson.build`
- `meson.build`
- `include/ui/console.h`
- `ui/input.c`
- 目的: Emscripten build で `-display wasm-canvas` を使えるようにし、Canvas 描画、キーボード、マウス入力を QEMU UI 層へ接続する。
- Win10 移行での扱い: Win10 デスクトップ表示と usb-tablet 入力の中核なので、最優先で保持する。
- 主な変更:
  - `DisplayType` に `wasm-canvas` を追加し、`CONFIG_WASM_CANVAS` を Emscripten host で有効化。
  - `ui/wasm-canvas.c` を Emscripten host の UI source に追加。
  - `qemu_mouse_set_first_absolute()` / `qemu_mouse_set_first_relative()` を追加。
  - Canvas への framebuffer 描画、キーコード変換、絶対/相対マウス入力、wheel 入力、入力イベント統計を実装。

### 3. Emscripten syscall stubs

- `util/wasm-syscall-stubs.c`
- `util/meson.build`
- `util/osdep.c`
- 目的: browser build で頻出する libc syscall stub 警告と一部未実装 syscall の扱いを QEMU 側で安定化する。
- Win10 移行での扱い: GUI/長時間起動時の console noise と overhead を抑える支援差分として保持する。
- 主な変更:
  - `madvise` / `mprotect` を成功扱いにする。
  - `prlimit64` の代表的な resource を browser build 向けに返す。
  - `pipe2` は `-ENOSYS` を返す。
  - link anchor を `util/osdep.c` から参照し、stub がリンクから落ちないようにする。

## 推奨コミット分割

1. `browser: add canvas-aware wasm64 smoke page`
   - `contrib/wasm64-browser/index.html`
   - `contrib/wasm64-browser/README.md`
   - `contrib/wasm64-browser/module-win10-bios.js`
   - `contrib/wasm64-browser/module-win10-installer.js`
   - `contrib/wasm64-browser/serve-coop.py`
   - `contrib/wasm64-browser/win10-input-smoke.js`
   - `contrib/wasm64-browser/win10-browser-vm.md`
   - `contrib/wasm64-browser/win10-storage-overlay.md`

2. `ui: add wasm-canvas display backend`
   - `ui/wasm-canvas.c`
   - `qapi/ui.json`
   - `ui/meson.build`
   - `meson.build`
   - `include/ui/console.h`
   - `ui/input.c`

3. `util: add emscripten syscall stubs`
   - `util/wasm-syscall-stubs.c`
   - `util/meson.build`
   - `util/osdep.c`

## 次の確認候補

- `qemu-system-x86_64.{js,wasm,data}` の再現 build。
- 既存 x86_64 Linux smoke の回帰確認。
- `module-win10-bios.js` を使い、SeaBIOS + 空 disk で Firmware 画面または No bootable device 表示をブラウザで確認。

## 2026-05-21 追加差分

この inventory は 2026-05-15 時点の旧 `wasm64-browser` 差分から始まっている。2026-05-21 時点の実用化作業は WSL repo の `contrib/wasm64-browser2` と worker-runtime build が本線で、主な追加差分は以下。

### Windows workspace

- `scripts/qemu-wasm64/measure-system-prep-ok.mjs`
  - summary schema を `qemu-wasm64-measure-v1` に固定。
  - `stats.timeline`, `stats.tcg`, `stats.inputTxn`, `stats.storage`, `stats.display`, `stats.cpu` を集約。
  - old JSON normalize mode を追加。
  - same-TB loop stats の delta field を追加。
  - `MEASURE_USER_DATA_DIR` による persistent Chromium profile 測定を追加。
  - top-level `stats.storage` に repeat run 合計を集約。
  - migration cache / kick coalescing の stats fields を集約。
- `scripts/qemu-wasm64/native_ok_ready_transition_measure.py`
  - wasm 測定と同じ event 名で native summary を出力。
- `scripts/qemu-wasm64/run-measure-*.sh`
  - WSL からの測定 script path を `scripts/qemu-wasm64/measure-system-prep-ok.mjs` へ修正。

### WSL QEMU repo

- `contrib/wasm64-browser2/index.html`
  - stable2 profile に `QEMU_WASM64_FORCE_HELPER_WASM=1` を明示。
  - `win10-worker-runtime-stable3` profile を追加。現在の stable3 は `QEMU_WASM64_TCG_ACTIVE_DELAY_MS=2000`, `QEMU_WASM64_TCG_KICK_COALESCE_MS=1000`, `QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER=1`, `QEMU_WASM64_POST_CONT_STATS_INTERVAL_MS=60000`, `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB=0`, `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_PTR=1`, `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=300000`, `QEMU_WASM64_POLL_YIELD_US=15000`, `QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=100` を含む。
  - QMP `cont` 送信後に worker の periodic stats interval を落とす `stats.interval` message を送る。
- `contrib/wasm64-browser2/vm-worker.js`
  - host input/chardev event seq、TCG host wake、post-input boost、stats interval tuning、`tcgExitReasons` collection を追加。
  - `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS` を worker 側の post-input boost でも解釈し、TCG boost duration と virtual clock scale duration を分離できるようにした。`r196` では G2/G5 改善にならなかったため opt-in 診断機能に留める。
  - periodic stats は compact payload を post し、migration `recentRanges` などの重い診断配列は測定スクリプトの worker 直接 eval でのみ読む。
  - 起動直後は QMP continue 用に 1 秒 stats を維持し、`stats.interval` message で post-cont interval へ切り替える。
- `accel/tcg/tcg-accel-ops-browser.c`
  - browser cooperative scheduler の active/idle/post-input flags、host wake export、dynamic cflags、post-input slices override、stats を追加。
  - post-input no-goto を `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB` と `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_PTR` に分離。`r244-r249` の結果、`goto_tb` だけを許可し、storm を起こす `goto_ptr` は無効のままにする profile へ昇格した。
  - `QEMU_WASM64_TCG_KICK_COALESCE_MS` を追加。既定は従来同等、opt-in で duplicate kick schedule を throttle する。
  - active/idle delay の実験上限を 60 秒へ拡大。ただし 60 秒 cadence は idle timer progress が止まるため標準 profile には入れない。
  - `QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER` を追加。due timer を clock type ごとに先に走らせ、guest-visible timer progress と CPU wake/work が無い時だけ CPU 実行を省く。`QEMU_WASM64_TCG_NO_GUEST_TIMER_CPU_INTERVAL` は heartbeat 実験用。
  - `guestTimerRuns`, `guestTimerProgress`, `noGuestTimerCpuSkips`, `noGuestTimerCpuHeartbeats` stats を追加。
- `tcg/wasm64.c`, `tcg/wasm64.h`, `tcg/wasm64/tcg-target.c.inc`
  - runtime TB budget / host-event exit reason stats。
  - host-event check interval と cached post-input runtime TB budget により per-TB JS polling を削減。
  - helper-call TB force-wasm flag。
  - browser non-pthread の bounded same-TB in-Wasm loop flag。
  - same-TB loop stats。
  - trace runtime と heavy JS diagnostics を分離。`QEMU_WASM64_TRACE_RUNTIME=1` は dispatcher/counter のみ、`QEMU_WASM64_TRACE_STATS=1` または `QEMU_WASM64_TRACE_RUNTIME_STATS=1` で sample/probe stats を出す。
  - `QEMU_WASM64_TRACE_MIN_HITS`, `QEMU_WASM64_TRACE_MAX_TBS`, `QEMU_WASM64_TRACE_MAX_US`, `QEMU_WASM64_TRACE_POST_INPUT`, `QEMU_WASM64_TRACE_COMPILE_MISSING` は opt-in trace runtime の実験 flag として保持。
  - `QEMU_WASM64_INLINE_GVEC_SIMD=1` / `QEMU_WASM64_INLINE_XMM_SIMD=1` / `QEMU_WASM64_INLINE_GVEC_OPS=1` は opt-in 実験 flag。hot XMM unpack/pack/pshuf helper と `gvec_mul16`/`gvec_usadd8` を TB 内の compact Wasm SIMD/scalar lowering へ落とす。`r221/r223/r229` は 20.3s 級までの小改善、`r232/r234` の true gvec direct は 21.4s 級へ悪化したため、標準 profile では無効。
  - `r284` で direct-lowering flag semantics を修正。`QEMU_WASM64_INLINE_XMM_SIMD` は XMM helper、`QEMU_WASM64_INLINE_GVEC_OPS` は true gvec helper を制御する。
  - helper stats は gvec desc histogram を記録する。`r231` で hot gvec desc は `0x201` と確認したが、direct lowering しても G2/G5 は改善しなかった。
- `system/cpu-timers.c`, `util/qemu-timer.c`, `hw/timer/hpet.c`, `hw/timer/i8254.c`
  - virtual clock scale/drift stats、HPET/PIT coalesce/tuning flags。
- `ui/browser-canvas.c`, `ui/input.c`, `hw/usb/dev-hid.c`, `hw/usb/hcd-xhci.c`, `hw/usb/hcd-xhci-pci.c`, `hw/intc/apic.c`, `accel/tcg/cpu-exec.c`
  - input transaction, HID/xHCI/APIC/interrupt/display progress markers。
  - `accel/tcg/cpu-exec.c` に `QEMU_WASM64_EXEC_TRACE=all` の TB entry histogram と、targeted short-PC tuning flags を追加。
  - short-PC flags: `QEMU_WASM64_TCG_SHORT_PC_LOW`, `QEMU_WASM64_TCG_SHORT_PC_HIGH`, `QEMU_WASM64_TCG_SHORT_PC_RANGES`, `QEMU_WASM64_TCG_SHORT_PC_MAX_INSNS`, `QEMU_WASM64_TCG_SHORT_PC_NO_GOTO`。
  - short-PC stats の 64-bit page 表示を BigInt ベースへ修正し、kernel PC が `0xfffff800...` として読めるようにした。
- `block/browser-*`, `io/channel-browser-http.c`, `include/io/channel-browser-http.h`, `hw/ide/core.c`
  - browser-http/browser-overlay stats and storage markers are part of the active branch and are used by the schema.
  - migration `browser-http` に opt-in IndexedDB cache を追加。`QEMU_WASM64_MIGRATION_CACHE=1` と cache id / write mode / warm delay で cold restore と warm restore を分離して測定できる。
- `scripts/qemu-wasm64/wasm-fuse-prototype.mjs`
  - helper import を複製した fused Wasm module の最小 call-index rewrite prototype。
  - synthetic TB module 2 本で `WebAssembly.validate` と実行結果 `17` を確認済み。
  - 2026-05-22 追記: fused dispatcher が合成 memory 上の `ctx.tb_ptr` を読み、期待 next TB と一致した時だけ次 TB へ進み、不一致なら最初の TB 結果で return する最小形も確認済み。`node scripts/qemu-wasm64/wasm-fuse-prototype.mjs` は `{"ok":true,"fusedBytes":128,"transitionFusedBytes":144,"result":17,"transitionResult":18,"stoppedResult":9}` を返す。QEMU runtime path には r706-r713 で一時統合したが、2-TB helper-import-remap fusion は OK 14.7-26.1s へ悪化したため reverted。prototype は regression 再発防止用の最小検証として残す。
- `scripts/qemu-wasm64/measure-system-prep-ok.mjs`
  - 2026-05-22 追記: opt-in `MEASURE_WORKER_TIMELINE_MS` と `MEASURE_WORKER_SELF_TIMELINE_MS` を追加し、post-action 中の worker progress を `stats.workerTimeline` / `stats.workerSelfTimeline` に記録できるようにした。通常 run では sampleCount 0 で既存 schema と互換。
  - 2026-05-22 追記: opt-in `MEASURE_CHROME_ARGS` を追加し、JSON array または空白区切りで Chrome launch args を渡せるようにした。run JSON には `chromeArgs` を保存する。r676-r680 で V8 Wasm tiering/wrapper/lazy flags を切り分けたが、G2/G5 改善にはならなかった。
- `accel/tcg/cpu-exec.c`, `target/i386/tcg/system/seg_helper.c`
  - 2026-05-22 追記: 通常 profile でも TCG/x86 interrupt recent ring を最大 512 件保持するようにした。`QEMU_WASM64_INPUT_RECENT_TRACE=1` の 4096 件 detailed ring は維持しつつ、通常 OK run でも `transitionAfterInterrupt` / `transitionAfterX86Interrupt` を判定できるようにするための schema 改善。r662/r663 で validation は改善したが、OK は 12385/14647 ms で G2/G5 改善ではない。
- URL-only rejected follow-up
  - 2026-05-22 追記: `QEMU_WASM64_INPUT_DRAIN_LIMIT=2` と `QEMU_WASM64_INPUT_MIN_BUTTON_HOLD_MS=120` / hold なしを r664/r665 で確認した。button-up delivery は r664 で 361 ms まで短縮できたが、OK は 12376/12392 ms の標準級で、click hold/drain timing は G2/G5 残差ではない。source/served artifact は変更しない。
  - 2026-05-22 追記: recent512 current artifact の no-sample idle を r666/r667 で再監査すると renderer 5.22% / 5.10% で、TCG delta 0 でも G3 閾値を超えた。`QEMU_WASM64_TCG_ACTIVE_DELAY_MS=10000` は r668 で 4.80% まで下がるが repeat r670 は 5.17%、30000 の r671 も schedules 1 で 5.09% のため、単純な active delay 延長は標準化しない。display refresh 10000 の r672 は 5.14%、active10000+display10000 の r673 は 5.03%。desktop 後 settle を 10 秒へ伸ばした r674/r675 は 4.68% / 4.84% で steady idle は pass。OK smoke r669 は 12376 ms で G2/G5 改善もない。
  - 2026-05-22 追記: Chrome/V8 Wasm tiering/wrapper/lazy flags を r676-r680 で確認した。低 tiering budget は OK 13507 ms へ悪化し、`--no-wasm-dynamic-tiering` は 12394 ms、`--no-wasm-generic-wrapper` は 12407 ms、`--turbo-optimize-inlined-js-wasm-wrappers` は 13600 ms、`--no-wasm-lazy-compilation` は 12395 ms で標準同等または悪化。browser-side tiering/wrapper/lazy tuning は標準化しない。
  - 2026-05-22 追記: `-icount shift=auto,sleep=off` r681 は final display diff が出ず、entries 218111 / schedules 6819 へ膨らんだ。既存 `QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH=1` r682 は OK 12421 ms で標準同等。どちらも source/served artifact は変更しない。
  - 2026-05-22 追記: current artifact の `QEMU_WASM64_POLL_YIELD_US=1` r688 は OK 14699 ms、entries 1183、instantiates 8875 / 1201 ms へ悪化した。poll sleep 極小化は標準化しない。
  - 2026-05-22 追記: r700-r704 では current artifact の既存 profile/scheduler knob を再確認した。`QEMU_WASM64_TCG_MAX_INSTANCES=500000` r700 は stable3 profile 既定と同じため実質 no-op で OK 12369 ms の標準同等。`QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER=0` r701 は HID 到達が 1893 ms へ遅れ、OK 13558 ms、entries 1120、instantiates 8125 へ悪化した。`QEMU_WASM64_TCG_ZERO_DELAY_TIMER=1` r702 は OK 12406 ms、`QEMU_WASM64_TCG_MAIN_LOOP_POLL_INTERVAL=1` r703 は HID 到達 1867 ms / OK 12379 ms、`QEMU_WASM64_TCG_KICK_COALESCE_MS=0` r704 は OK 12372 ms だが schedules 572 / kicks 539 へ大幅増。source/served artifact は変更しない。
  - 2026-05-22 追記: `QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH=1` r705 を URL-only で再確認した。desktop 7375 ms、OK 12372 ms、instantiates 7954 / 1003.6 ms で標準同等。source/served artifact は変更しない。
  - 2026-05-22 追記: r715/r716 では `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET` を 65536 / 2048 に振った。r715 は entries 256 / schedules 18 まで減ったが OK 13536 ms へ悪化し、r716 は entries 3776 / schedules 128 で OK 12411 ms の標準同等だった。post-input runtime budget だけでは G2/G5 は閉じない。
  - 2026-05-22 追記: r717-r719 では `QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB=1`、`QEMU_WASM64_DISPLAY_REFRESH_INTERVAL_MS=0`、`QEMU_WASM64_FORCE_HELPER_WASM=0` を確認した。r717 は OK 16998 ms、r718 は refreshCalls 103 / OK 14671 ms、r719 は final diff なしで不採用。goto_tb off、display refresh 即時化、helper-call TB の Wasm 強制解除は標準化しない。
  - 2026-05-22 追記: r720 は helper stats 診断で、`gvec_mul16` 2030278、`punpcklbw_xmm` 1973936、`pshuflw_xmm` 1710854、`pshufhw_xmm` 1698581、`punpckhbw_xmm` 1646650、`gvec_usadd8` 1637305 calls が残ることを確認した。診断 overhead 込みで OK 14713 ms のため runtime change ではない。
  - 2026-05-22 追記: r721-r724 では current `QEMU_WASM64_INLINE_XMM_SIMD=1` と `QEMU_WASM64_INLINE_GVEC_OPS=1` を再確認した。r721 は単発 OK 10126 ms だったが repeat r722 は 12423 ms、gvec 併用 r723 は 12373 ms、instantiate 10000 併用 r724 は 12383 ms に戻った。current XMM/gvec direct-lowering は repeat-safe win ではない。
  - 2026-05-22 追記: r729-r731 では HPET IRQ shape knob を確認した。`QEMU_WASM64_HPET_SUPPRESS_IRQ=1` r729 は final diff なし、guestTimerProgress 2、instantiates 12645 / 1735.4 ms。`QEMU_WASM64_HPET_FORCE_PULSE_IRQ=1` r730 は OK 12388 ms の標準同等。`QEMU_WASM64_HPET_DROP_INITIAL_IRQS=16` r731 も final diff なし、guestTimerProgress 2、instantiates 12416 / 1754.9 ms。HPET IRQ suppress/drop は進行停止、force-pulse は改善なしで、source/served artifact は変更しない。
  - 2026-05-22 追記: r732 では `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=8` と `QEMU_WASM64_INLINE_XMM_SIMD=1` を重ねたが OK 14754 ms へ悪化した。source/served artifact は変更しない。
  - 2026-05-22 追記: r737 は `QEMU_WASM64_HELPER_STATS=1` と current `QEMU_WASM64_INLINE_XMM_SIMD=1` / `QEMU_WASM64_INLINE_GVEC_OPS=1` を重ねた measurement-only 診断。OK は 12408 ms で、上位 helper は `cc_compute_all` 171011、`cc_compute_c` 143555、`helper_ldq_mmu`、`write_crN`、`cc_compute_nz`、`comiss`、`gvec_usadd16` へ移った。source/served artifact は変更しない。
  - 2026-05-22 追記: r749/r750 は `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET` を `env_` prefix なしで渡した malformed URL だったため override 証跡として扱わない。正しい `env_QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET` の r751/r752 では 16384 が OK 15820 ms、4096 が OK 14688 ms へ悪化した。source/served artifact は変更しない。
  - 2026-05-22 追記: r757-r759 では既存 HPET/module knobs を URL-only で再確認した。`QEMU_WASM64_HPET_LATE_DELAY_MS=1` は OK 13607 ms、`QEMU_WASM64_HPET_INPUT_BOOST_MS=60000` + `QEMU_WASM64_HPET_INPUT_MIN_PERIOD_MS=50` は OK 14657 ms へ悪化。`QEMU_WASM64_WASM_MODULE_CACHE=1` は OK 12372 ms だが module cache hits 0 相当で、source/served artifact は変更しない。
  - 2026-05-22 追記: r767 は `QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL=64` の URL-only check。hostYields 18 / schedules 28 まで減ったが、OK は 13572 ms、timerProgress 609、instantiates 8362 / 1150.9 ms へ悪化した。source/served artifact は変更しない。
  - 2026-05-22 追記: r768 は `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=500000` + `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_MS=500` の URL-only check。短時間 scale 期限後に stable3 の post-input 300k ではなく global 100k へ戻り、observed scale 0.117、OK 19209 ms、instantiates 9909 / 1388.6 ms へ悪化した。source/served artifact は変更しない。
  - 2026-05-22 追記: r772 は user-mode `sysret` 復帰先 `0x7ff88b7d0000-0x7ff88b7dffff` / `0x7ff88db80000-0x7ff88db8ffff` だけを `QEMU_WASM64_TCG_SHORT_PC_RANGES` にした URL-only targeted short-PC check。shortPc は 4405 hits したが、OK 12433 ms、entries 980、instantiates 8016 / 1070.2 ms で標準同等だった。source/served artifact は変更しない。
- Temporary source rejected follow-up
  - 2026-05-22 追記: r683-r687 では helper-call を持つ TB を trace runtime へ opt-in 許可する `QEMU_WASM64_TRACE_ALLOW_HELPER_BOUNDARY` を一時実装した。r684 は entries を 767 まで下げたが OK 12388 ms、r685 max32 は 15789 ms、r686 minHits4/max32 は 13524 ms で不採用。patch は戻し、r687 復旧 smoke は OK 12391 ms。served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r689-r691 では guest timer progress 後だけ worker host yield へ回す `QEMU_WASM64_TCG_POST_INPUT_YIELD_ON_GUEST_TIMER` を一時実装した。default-off r689 は OK 12437 ms、opt-in r690 は OK 12488 msで、host yields は 33 から 57 へ増えたが final display diff は縮まらなかった。patch は戻し、r691 復旧 smoke は OK 14665 ms。served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r692-r695 では post-input 中の TCG runtime continuation を host wall-time で切る `QEMU_WASM64_TCG_POST_INPUT_RUNTIME_MAX_US` を一時実装した。default-off r692 は OK 12430 ms、64ms cap r693 は 17032 ms、250ms cap r694 は 15868 msで不採用。patch は戻し、r695 復旧 smoke は OK 14688 ms。served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r696-r699 では post-input 中の guest timer deadline に応じて TCG runtime continuation から戻る `QEMU_WASM64_TCG_POST_INPUT_TIMER_DEADLINE_NS` を一時実装した。default-off r696 は OK 12376 ms、due-only r697 は timer exits 28 でも OK 12372 ms で標準同等、10ms threshold r698 は timer exits 3349 / schedules 147 に増えて OK 13522 ms へ悪化したため不採用。patch は戻し、r699 復旧 smoke は OK 12422 ms。served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r706-r713 では `QEMU_WASM64_TRACE_FUSE=1` の 2-TB helper-import-remap fusion を一時実装した。既存 TB Wasm body を2本コピーし、helper import を複製して `call` index を remap、global section をコピーし、`ctx.tb_ptr` guard と `ctx.do_init=1` で2本目へ進む形である。r708 は validate error、r709 は `ctx.do_init` 未設定で停止、r710/r711/r712 は build/call できたが OK 26136 / 22700 / 14710 ms へ悪化した。patch は戻し、r713 復旧 smoke は desktop 7366 ms、OK 12385 ms、`traceFuse=null`、instantiates 7927 / 1017.8 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r725/r726 では top4 XMM helper だけを direct-lowering する `QEMU_WASM64_INLINE_XMM_TOP4` を一時実装した。artifact は Wasm 43814940 bytes へ 440 bytes 増え、r725 は desktop 7381 ms、OK 12424 ms、instantiates 7837 / 1025.8 ms で標準同等だった。patch は戻し、r726 復旧 smoke は desktop 7377 ms、OK 12424 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r733-r736 では post-input 中の due timer run を間引く `QEMU_WASM64_TCG_POST_INPUT_TIMER_RUN_INTERVAL` を一時実装した。default-off r733 は OK 12374 ms、interval4 r734 は timerRuns を 1984 から 497 へ減らしたが OK 12370 ms、interval16 r735 は timerRuns 113 / guestTimerProgress 14 で OK 12452 ms。timer run 回数は主因ではないため patch は戻し、r736 復旧 smoke は desktop 7367 ms、OK 13524 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r738-r742 では `tcg/wasm64/tcg-target.c.inc` に `QEMU_WASM64_INLINE_CC_HELPER_CALLS` / `QEMU_WASM64_INLINE_PURE_HELPER_CALLS` を一時追加し、CC helper または pure helper の helper-boundary を外す opt-in を試した。r739/r740 は entries/schedules を下げたが OK 12370/12385 ms の標準級で、r741 pure helper boundaryless は OK 14655 ms へ悪化。patch は戻し、r742 restored smoke は OK 12389 ms、served artifact は標準サイズへ復旧した。
  - 2026-05-22 追記: r743 は `tcg/wasm64.c` の helper stats に一時 `opBins` を追加した診断。`punpckldq_xmm` 306995 calls と LOGIC 系 CC op の偏りを確認したが、diagnostic patch は戻した。
  - 2026-05-22 追記: r744-r748 では `tcg/wasm64/tcg-target.c.inc` に `punpckldq_xmm` / `punpckhdq_xmm` direct-lowering と `QEMU_WASM64_INLINE_CC_LOGIC` を一時追加した。r745 で `punpckldq_xmm` は helper top から消えたが OK 12433 ms、r746 LOGIC CC direct-Wasm も OK 12440 ms で不採用。patch は戻し、r748 restored repeat は desktop 7370 ms、OK 12385 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r753-r756 では `tcg/wasm64/tcg-target.c.inc` に `gvec_usadd16` direct SIMD lowering を一時追加した。Wasm は 43814540 bytes へ 40 bytes 増えたが、default-off r753 は OK 12396 ms、gvec r754 は 12386 ms、XMM+gvec r755 は 12392 ms で標準同等。patch は戻し、r756 restored smoke は desktop 7363 ms、OK 12398 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r760-r762 では `target/i386/tcg/system/misc_helper.c` に `QEMU_WASM64_CR8_SKIP_NOOP` を一時追加し、CR8/TPR no-op 更新時だけ `cpu_set_apic_tpr()` を省く opt-in を試した。default-off r760 は OK 12399 ms、opt-in r761 は OK 12437 ms で標準同等または悪化。patch は戻し、r762 restored smoke は desktop 7379 ms、OK 12398 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r763-r766 では `tcg/wasm64/tcg-target.c.inc` に direct-inline helper boundary exact split を一時追加した。`WASM_TB_FLAG_HAS_CALL` は既存どおり維持しつつ、`WASM_TB_FLAG_TRACE_HELPER_BOUNDARY` だけを実 helper call emit に限定する実験である。default-off r763 は OK 12507 ms、XMM opt-in r764 は OK 12425 ms、XMM+trace r765 は entries 832 まで下がったが OK 13572 ms へ悪化した。patch は戻し、r766 restored smoke は desktop 7372 ms、OK 12423 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r769-r771 では `contrib/wasm64-browser2/vm-worker.js`, `hw/usb/dev-hid.c`, `system/cpu-timers.c` に `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_BURST_PPM/MS` を一時追加し、入力直後だけ 500k/500ms、その後は通常 300k post-input scale に戻す staged clock を試した。default-off r769 は OK 15872 ms、opt-in r770 は OK 14668 ms、timerProgress 616、guestTimerProgress 36、instantiates 8587 / 1182.4 ms へ悪化した。patch は戻し、r771 restored smoke は desktop 7369 ms、OK 13523 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r773-r779 では `tcg/wasm64.h`, `tcg/wasm64.c`, `tcg/wasm64/tcg-target.c.inc` に TB-header table-index tail-dispatch を一時追加した。`QEMU_WASM64_TCG_RETURN_CALL_BUDGET=32` で `goto_tb` successor を `return_call_indirect` する設計だったが、budget32 は CPU/input 登録前に停止し、`goto_ptr` 除外後も、通常 `call_indirect` + `return` に置き換えても final diff なしだった。patch は戻し、r779 restored smoke は desktop 7388 ms、OK 13617 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r781-r785 では `hw/i386/x86-cpu.c`, `contrib/wasm64-browser2/vm-worker.js`, `hw/usb/dev-hid.c` に post-input TSC read scale を一時追加した。`QEMU_WASM64_POST_INPUT_TSC_SCALE_PPM=3000000` で Windows 側の TSC/QPC 読みだけを速め、virtual timer cadence と分離する狙いだったが、default-off r781 は OK 14691 ms、3x r782 は 15842 ms、1ms cached check r783 は 14671 ms、virtual clock 100k + TSC 3x r784 は 19193 ms で不採用。patch は戻し、r785 restored smoke は desktop 7385 ms、OK 13502 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r786-r789 では `hw/timer/hpet.c` に post-input HPET counter read scale を一時追加した。`QEMU_WASM64_POST_INPUT_HPET_READ_SCALE_PPM` は `HPET_COUNTER` read path だけを変え、timer scheduling 側は変えない設計だったが、3x r787 と 1.5x r788 はどちらも final diff なしで、entries/timerRuns/instantiates が増えた。patch は戻し、r789 restored smoke は desktop 7379 ms、OK 12406 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
- Build variant rejected follow-up
  - 2026-05-22 追記: r714 では `/home/kokoa/src/build-qemu-upstream-wasm64-step1-worker-runtime-lto-r714` に `--enable-lto` の separate build を作った。Meson は `b_lto=true`、`optimization=2`、`debug=true`、`b_ndebug=false`、`qom_cast_debug=true` で、artifact は JS 443623 bytes / Wasm 49270075 bytes。served artifact を一時差し替えた `system-prep-ok-stable3-lto-o2-r714` は desktop 前に Wasm `RuntimeError: unreachable` で停止し、測定 JSON は残らなかった。不採用とし、served artifact は標準 JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。
  - 2026-05-22 追記: r727/r728 では標準 served Wasm を一時的に emsdk Binaryen `wasm-opt -O2` へ差し替え、既存 opt-in `QEMU_WASM64_INLINE_XMM_SIMD=1` を重ねた。Wasm は 20272379 bytes へ縮んだが r727 は desktop 7381 ms、OK 12464 ms、entries 960、instantiates 7714 / 1070.9 ms で標準同等。served Wasm は標準へ戻し、r728 restored smoke は desktop 7385 ms、OK 12387 ms、served artifact は JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes に復旧した。

### Served runtime

- htdocs: `/home/kokoa/src/htdocs-qemu-wasm64-clean-ok`
- verified artifacts copied:
  - `qemu-system-x86_64.js`
  - `qemu-system-x86_64.wasm`
  - `index.html`
  - `vm-worker.js`
- fixed served raw symlink:
  - `win10-m1-worker-runtime-ok-ready-checkpoint.raw -> /home/kokoa/src/win10-sysprep-complete-external-20260519-r1/win10-m1-sysprep-complete.raw`

### Current status

- G0/G1/G3/G4/G6 are pass when G3 is judged with no-screenshot-sampling CPU measurement; restored standard repeat `r564/r565` gives renderer 4.80% / 4.67% with TCG entries 0, and r574 reconfirms x86 interrupt delivery/handling at 574/575 ms.
- G2/G5/G7 remain fail or not run by the strict plan targets.
- Latest served stable3 measurement after promoting `QEMU_WASM64_TCG_YIELD_INTERVAL=0`, `QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM=300000`, and `QEMU_WASM64_POLL_YIELD_US=15000`: final standard `system-prep-ok-stable3-final-standard-r519.json` gives desktop 7372 ms, OK transition 12372 ms, inputToHid 51 ms, HID-to-firstDiff 12321 ms, and 7828 instantiates / 1.01s instantiate. After the rejected prewarm-next experiment was reverted, `system-prep-ok-stable3-standard-restored-after-prewarm-schema-r598.json` gives desktop 7391 ms, OK transition 13581 ms, `prewarmNext=null`, and 8278 instantiates / 1.08s instantiate. After the rejected union-probe source patch was reverted, `system-prep-ok-stable3-standard-restored-after-unionprobe-r607.json` gives desktop 7367 ms, OK transition 12367 ms, `traceUnionProbe=null`, `prewarmNext=null`, and 7967 instantiates / 1.03s instantiate. After the rejected fused-union runtime patch was reverted, `system-prep-ok-stable3-standard-restored-after-fusedunion-r613.json` gives desktop 7363 ms, OK transition 12370 ms, `traceFuse=null`, and 8005 instantiates / 1.01s instantiate. After the rejected after-interrupt trace gate was reverted, `system-prep-ok-stable3-standard-restored-after-afterinterrupt-r616.json` gives desktop 7362 ms, OK transition 12404 ms, `transitionAfterInterrupt=true`, and 8026 instantiates / 1.03s instantiate. After the rejected delayed-clock worker patch was reverted, `system-prep-ok-stable3-standard-restored-after-delayclock-r623.json` gives desktop 7389 ms, OK transition 12429 ms, `traceFuse=null`, `traceUnionProbe=null`, `prewarmNext=null`, and 7853 instantiates / 1.05s instantiate. After the rejected post-link wasm-opt served-Wasm swap was reverted, `system-prep-ok-stable3-standard-restored-after-wasmopt-r629.json` gives desktop 7384 ms, OK transition 12429 ms, `traceFuse=null`, `traceUnionProbe=null`, `prewarmNext=null`, and 7922 instantiates / 1.06s instantiate; after the Oz follow-up was reverted, `system-prep-ok-stable3-standard-restored-after-wasmopt-oz-r631.json` gives desktop 7381 ms, OK transition 12397 ms, and 7864 instantiates / 1.00s instantiate. After the rejected C-side light trace counter patch was reverted, `system-prep-ok-stable3-standard-restored-r634.json` gives desktop 7363 ms, OK transition 12371 ms, `transitionAfterInterrupt=true`, and 7827 instantiates / 1.02s instantiate. After the rejected pre-click hot successor prewarm patch was reverted, `system-prep-ok-stable3-standard-restored-r638.json` gives desktop 7363 ms, OK transition 12427 ms, `preActionPrewarm=null`, and 7906 instantiates / 1.04s instantiate. After the rejected helper-boundary TCI bridge patch was reverted, noisy `system-prep-ok-stable3-standard-restored-r640.json` gives desktop 8393 ms / OK 13530 ms, while repeat `system-prep-ok-stable3-standard-restored-repeat-r641.json` gives desktop 7382 ms, OK transition 12414 ms, and 7769 instantiates / 1.03s instantiate. After the rejected post-link O2 + bounded trace runtime combination was reverted, `system-prep-ok-stable3-standard-restored-r643.json` gives desktop 7368 ms, OK transition 12401 ms, and 7787 instantiates / 1.04s instantiate. Worker self-timeline standard `system-prep-ok-stable3-workerselftimeline-r645.json` gives desktop 7371 ms, OK transition 12372 ms, and shows worker self-timer gaps average 647 ms / max 1846 ms. Posthostyield8/4 retuning produced only unstable or diagnostic wins: input-recent r646/r651 are 11240/11331 ms, but hostyield4 repeat r649/r650 is 13553/13511 ms and hostyield8 normal r652 is 14683 ms, so no profile change was made. Wasm TB bookkeeping toggles r653-r660 were reverted after all-off r654 failed to repeat; recent512 r662/r663 improved normal-run interrupt validation but OK stayed 12385/14647 ms. Final no-sample idle `system-prep-idle-stable3-final-standard-nosample-r520.json` gives desktop 7370 ms, renderer 4.37%, TCG entries 0, schedules 15, and 0 post-action instantiates. The served artifact after the schema-only recent-ring patch is JS 442876 bytes / Wasm 43814500 bytes / worker 30835 bytes with `optimization=1/debug=true/b_ndebug=false/qom_cast_debug=true`.
- Targeted short-PC best evidence: `system-prep-ok-stable3-shortpc-hotkernel-r140.json` gives OK transition 20172 ms with kernel hot range `0xfffff8002e049000-0xfffff8002e04cfff`, max insns 64, targeted goto on. Broader/narrower/max256 variants and trace-runtime combinations regress to 20.8-22.3s.
- Post-input broad direct goto remains rejected: `system-prep-ok-stable3-postgoto-budget512-r157.json` still timed out with 71342 instantiate calls and renderer 109.95%, even with runtime TB budget 512. The split follow-up proves why: `system-prep-ok-stable3-post-gotoptr-only-r245.json` timed out with 35802 instantiates / 4.61s instantiate, while `goto_tb` only avoided the storm.
- Latest idle evidence: profiler `r462` put the idle residual in Chromium renderer `DedicatedWorker`, not post-action TCG. `QEMU_WASM64_POLL_YIELD_US=15000` gives no-sample idle 4.80% at `r475`, final 4.37% at `r520`, and restored standard repeat 4.80% / 4.67% at `r564/r565`; standard screenshot-sampling runs remain measurement-edge around 5%. Earlier `r449-r460` current rebuild failures are therefore resolved for current no-sample G3, while browser screenshot/proc sampling remains too noisy for strict idle judging.
- Best recent OK evidence for the promoted stable3 profile remains 12.4s-class and failing: final standard `r519` is 12372 ms, restored default-off `r536` is 12431 ms, standard repeat `r550` is 12421 ms, restored standard `r590` is 12390 ms, post-prewarm restored standard `r598` is 13581 ms, post-unionprobe restored standard `r607` is 12367 ms, post-fusedunion restored standard `r613` is 12370 ms, post-afterinterrupt restored standard `r616` is 12404 ms, post-delayclock restored standard `r623` is 12429 ms, post-wasmopt restored standard `r629` is 12429 ms, post-wasmopt-oz restored standard `r631` is 12397 ms, post-lightdiag restored standard `r634` is 12371 ms, post-prewarm-hot restored standard `r638` is 12427 ms, post-bridge restored repeat `r641` is 12414 ms, post-O2+trace restored `r643` is 12401 ms, and worker self-timeline standard `r645` is 12372 ms. New follow-ups `r464-r652` confirm the residual: link `-O2` single-run OK 10103 ms (`r482`), post-link wasm-opt O2 `r624` 11293 ms, `INSTANTIATE_NUM=10000` single-run 10116 ms (`r508`), current default-off `r547` 10142 ms, gvec-only r602 11255 ms, and posthostyield8 input-recent r646/r651 11240/11331 ms are not repeat/source-reproducible safe wins; normalized r547/r602 and r624 have `transitionBeforeInterrupt=true`, while hostyield8 normal r652 regresses to 14683 ms. Compile `-O2` is flat (`r487` 12370 ms); compile+link `-O2`, link `-O3`, link `-Oz`, post-link `wasm-opt`, post-link optimizer + trace runtime, clock/display refresh tuning, HPET cadence tuning, post-input host-yield retuning, `goto_ptr`, trace runtime, same-TB, hold-click checks, revisited `goto_tb`/outer tail-dispatch variants, temporary trace-candidate probing, poll-yield retuning, wakeable poll sleep, cold-chain continuation, direct Wasm table `call_indirect`, Wasm `return_call_indirect`, post-input TCI forcing, trace helper-boundary TCI bridge, PC trace diagnostics, r572 hot-chain short-PC targeting, C-side trace cache/light counters, Memory64=2 / 4GiB lowering, Wasm runner modules, internal fused Wasm modules, same-import helper-inclusive fused/probe modules, helper-import-remap fused runtime, after-interrupt trace gate, capped trace runtime, delayed clock boost, post-input instantiate threshold overrides, HPET cadence overrides, post-input successor prewarm, pre-click hot successor prewarm, union-fusion probe, worker timeline diagnostics, and current gvec/XMM direct-lowering all fail G2/G5. Direct call reduces entries (`r553/r554` 672/704 vs standard 928-class) but worsens OK to 13.6-14.7s and raises instantiates; return-call reduces entries further (`r562/r563` 479) but only reaches 11.3s; posthostyield16 `r555` and current recheck `r618` are flat at 12.4s; hostyield4 r647 reaches 11.2s once but repeats r649/r650 return to 13.5s; trace cache `r557/r558` regresses to 15.8s; TCI forcing `r566-r568` is flat or worse at 12.4-15.8s; PC trace diagnostics `r572` identifies hot chains but still runs 14.6s; targeted short-PC on those ranges `r573` regresses to 13.6s; input recent `r574` runs OK 14688 ms while x86 IRQ is handled at 575 ms; mem32/4GiB `r575` times out before desktop; Wasm runner `r576-r578` regresses to 15.8s with 756-1205 runner builds; internal fused no-helper TB module `r579` regresses to 15834 ms vs trace-control 14678 ms despite 197 fused builds and 163k calls, C-cached `r580` remains 15830 ms; helper-inclusive same-import fusion/probe `r581-r586` forms zero runnable builds/calls/candidates even at minHits4 and post-transition probe; post-input instantiate threshold `r587-r589` either times out or runs 14.7s; HPET `r591/r592` regresses to 15.8/14.6s; prewarm-next `r593-r596` is 12.4-15.8s and does not beat standard; r599 shows union candidates exist but not a runtime win; r601-r606 inline checks do not reproduce a G2 win; r609-r612 fused union runtime builds/calls modules but all timeout and delay interrupt handling to about 30s; r615 after-interrupt trace gate worsens OK to 14640 ms; r619/r620 capped trace runtime is 16.9/12.4s; r621/r622 delayed clock is 15.9/14.7s; r625-r628 wasm-opt follow-ups are 12.4-13.6s; r630 Oz is 12.4s; r632/r633 light trace diagnostics are 14.7s and confirm cold-entry/helper-boundary/no-next dominance; r635/r636 pre-click hot prewarm forms zero candidates, r637 minHits1 pre-instantiates 10 TBs but regresses to 14644 ms, r639 helper-boundary TCI bridge regresses to 14664 ms, and r642 O2+trace regresses to 14685 ms. G2/G5 remain fail; G3 has current restored no-sample pass evidence at `r564/r565`.
- r653-r726 addendum: Wasm TB stats/GC/helper-cache bookkeeping toggles were tested and reverted; all-off r654 reached 10104 ms once but all-off repeat r659 returned to 12368 ms, and the individual toggles r655-r658 stayed 12.3s-class. The kept 512-entry default interrupt recent ring makes normal-run transition validation more reliable (`transitionAfterInterrupt` and `transitionAfterX86Interrupt` true in r662/r663), but it is schema-only: r662 is 12385 ms and r663 is 14647 ms. URL-only input drain checks r664/r665 stayed 12.4s-class even when button-up delivery shortened, so click hold/drain timing is not the residual. Current recent512 idle r666/r667 is 5.22/5.10%, active/display cadence r668-r673 is not repeat-stable below 5%, but 10s-settled steady idle r674/r675 is 4.68/4.84%; G3 is partial. Chrome/V8 Wasm flags r676-r680 are 13.5/12.4/12.4/13.6/12.4s and do not close G2/G5. icount/backward-branch/helper-boundary trace/poll-yield checks r681-r688 also fail. r689-r691 guest-timer-aware worker yield increases host yields but keeps OK at 12.4-14.7s. r692-r695 runtime wall-time cap increases timer/instantiate work and keeps OK at 12.4-17.0s. r696-r699 timer-deadline exit is flat at due-only and worse with 10ms threshold. r700 max-instances is no-op because stable3 already sets the same value, r701 no-guest-timer CPU skip disable worsens input/OK, r702 zero-delay timer is standard-equivalent, r703 main-loop poll delays HID, and r704 kick coalesce off only increases schedules/kicks. r705 backward-branch repeat is standard-equivalent. r706-r712 2-TB helper-import-remap fusion can validate/call after global-section and `ctx.do_init` fixes but worsens OK to 14.7-26.1s; r713 restored standard artifact has OK 12385 ms and `traceFuse=null`. r714 LTO+O2 separate build fails before desktop with Wasm `unreachable`, so it does not satisfy even baseline correctness. r715-r724 show runtime-budget, display-refresh, helper-Wasm, and current XMM/gvec direct-lowering rechecks are standard-equivalent or worse except non-repeat r721. r725 top4 XMM direct-lowering is also standard-equivalent and was reverted; r726 confirms restored standard artifact sizes. Temporary source patches were reverted and artifact size restored. G2/G5 remain fail.
- r727-r728 addendum: post-link `wasm-opt -O2` plus current XMM direct-lowering was tested as an artifact-only combination. r727 shrank Wasm to 20272379 bytes but stayed OK 12464 ms; r728 restored the standard served Wasm and measured OK 12387 ms. Source changes were not promoted, and G2/G5 remain fail.
- r729-r731 addendum: HPET IRQ suppress/drop-initial URL-only checks stall final progress, while force-pulse remains standard-equivalent. No source or served artifact changes were made.
- r732-r736 addendum: posthostyield8+XMM URL-only check worsened to 14754 ms. The temporary post-input timer-run interval source patch showed timerRuns can be cut 4-17x without moving OK below 12.4s; the patch was reverted and served artifacts were restored.
- r737-r748 addendum: helper stats and opBins diagnostics showed the residual moving to CC helpers, `punpckldq_xmm`, MMU/CR8, SSE scalar, and `gvec_usadd16`, but CC/pure helper boundaryless, `punpckldq/h dq` direct-lowering, and LOGIC CC direct-Wasm did not improve OK below 12.4s. All temporary source patches were reverted, and r748 restored standard served artifact sizes.
- r749-r756 addendum: malformed r749/r750 budget URLs are excluded from gate evidence; corrected r751/r752 budget overrides regress to 15.8s / 14.7s. Temporary `gvec_usadd16` direct-lowering is standard-equivalent and was reverted; r756 restored standard served artifact sizes.
- r757-r759 addendum: HPET late-delay/input-boost and Wasm module cache URL-only checks do not improve G2/G5. HPET variants increase timer/instantiate work, and module cache has no useful hits.
- r760-r762 addendum: temporary CR8 no-op TPR skip is standard-equivalent or worse. r761 opt-in stays OK 12437 ms and raises entries/timerRuns, so the patch was reverted; r762 restored smoke confirms the standard served artifact sizes and OK 12398 ms.
- r763-r766 addendum: direct-inline helper boundary exact split is insufficient. It keeps XMM-only at 12.4s-class and worsens XMM+trace to 13.6s despite lower entries, so the patch was reverted; r766 restored smoke confirms the standard served artifact sizes and OK 12423 ms.
- r767 addendum: post-input host-yield interval 64 is worse than the profile default. It lowers yield/schedule counts but raises timer and instantiate work, leaving OK at 13.6s.
- r768-r771 addendum: short/staged post-input virtual-clock bursts are rejected. Existing `*_SCALE_MS=500` falls back to global 100k and stretches OK to 19.2s; the temporary burst-then-300k source patch still raises timer/instantiate work and remains 14.7s-class. r771 restored standard served artifact sizes.
- r772 addendum: targeted short-PC on user-mode `sysret` return regions fired 4405 times but remained standard-class at OK 12433 ms. Kernel hot PC and user-mode return PC TB sizing/goto tweaks are both insufficient.
- r773-r779 addendum: TB-header table-index tail-dispatch is rejected. budget32 stalls before CPU/input progress, and the call-indirect fallback shows the same stop; r779 restored standard served artifact sizes and OK 13617 ms.
- r780-r785 addendum: URL-only host tick 3GHz and temporary post-input TSC read scaling are rejected. Host tick 3GHz worsened to OK 14690 ms; TSC 3x, cached TSC 3x, and TSC 3x with virtual clock back at 100k all worsened or stayed 14.7-19.2s. r785 restored standard served artifact sizes and OK 13502 ms.
- r786-r789 addendum: temporary HPET counter read scaling is rejected. Default-off stayed standard-class, but HPET read 3x and 1.5x both produced no final diff and increased runtime work; r789 restored standard served artifact sizes and OK 12406 ms.
- r790-r792 addendum: URL-only clocksource/timer checks are rejected. 500k virtual clock plus HPET 500ms clamp worsened to OK 20382 ms, `hpet=off` failed runtime/migration compatibility, and `+invtsc` stayed standard-class at OK 12369 ms.
- Input recent trace evidence: `system-prep-ok-stable3-inputtrace-r173.json` shows x86 interrupt delivery at 532 ms, and current `system-prep-ok-stable3-inputrecent-r574.json` shows x86 delivered/handled 574/575 ms, so the remaining delay is not browser input, HID, xHCI, or CPU interrupt delivery.
- Rejected G2/G5 follow-ups: same-TB loop budget 16 (`r174`) regressed to 22622 ms, HPET 1 ms (`r175`) regressed to 29448 ms, post-input dense 128 (`r176`) regressed to 34073 ms, helper Wasm off (`r177`) stalled, light exec trace (`r178`) was diagnostic-only at 35031 ms, and new `0xfffff80030dd...` short-PC range (`r179`) stayed at 20334 ms.
- Additional rejected G2/G5 follow-ups: post-input virtual clock 100% with HPET min 1000 us (`r180`) still timed out with 79231 instantiate calls / 10.5s instantiate total; C-side exec-next trace runtime (`r181/r182`) did not form useful chains; sequential exec-loop transition probing (`r183`) formed 256 chains but every dispatch exited after 1 TB and OK regressed to 24866 ms. The r183 exec-loop recording probe was not promoted, and the unconditional default-path recording call was removed after the diagnostic run.
- Latest rejected G2/G5 follow-ups: instantiate threshold 100 (`r184`) regressed to 21497 ms, post-input TB budget 65536 (`r185`) stayed at 21607 ms, direct-goto with instantiate threshold 100k (`r186`) regressed to 36239 ms with 78028 instantiates, host-event check interval 1024 (`r187`) stayed at 21439 ms, and helper Wasm off + TCI yield (`r188`) made no progress after the click. Existing tuning flags are exhausted for the current 20s class residual.
- Additional diagnostics: helper-off TCI trace (`r189`) stopped at the `cc_compute_all` helper-call path; conservative outer-chain prediction (`r190/r191`) stayed at 20324/20323 ms and was removed rather than promoted; short 100% virtual-clock boosts (`r192/r193`) timed out with only low-diff screen movement. These confirm that neither helper TCI fallback, outer-loop prediction, nor virtual-clock burst tuning is a practical G2/G5 fix in the current design.
- Final rejected tuning checks in this pass: OK-side Wasm module cache (`r194`) produced 8462 misses and 0 hits, and 10s virtual-clock boost with standard HPET 50 ms (`r195`) still timed out despite HPET callbacks 138. Module reuse at the current TB granularity and timer interrupt increase do not address the residual.
- Additional r196-r643 checks: decoupled virtual-clock scale duration (`r196`) raised observed scale to 0.20 but still timed out; post-input boost 3s with/without heartbeat (`r198/r199`) lowered renderer CPU to about 12% but stopped OK progress; host yield 0 (`r201`) stayed at 21441 ms; `INSTANTIATE_NUM=0` (`r202`) caused 137k instantiates / 15.5s compile+instantiate and timed out; helper/SIMD/backend/trace/no-goto/direct-lowering experiments through `r242` did not beat the gates; `goto_tb` only (`r244/r246/r248/r263`) reached 18.0-20.4s without storm and was promoted, while `goto_ptr` paths remained storm-prone; `r250-r320` clock/budget/input/max-insns/goto_ptr-chain/vector/yield follow-ups were rejected; lazy local-reg (`r322-r324`) gave no win; link `-O2/-O3` (`r325-r330/r332`) improved OK to 15.7-15.9s but failed idle; Asyncify checks (`r335-r343`) were unsafe or flat; inner TCG yield removal (`r344-r348`) improved the standard profile to OK 13519 ms and idle 4.47%; 300k clock after yield0 (`r356-r360`) improved the standard profile to OK 12373 ms and idle 4.62%; `r367-r440` host-event/budget/same-TB/link-opt/post-host-yield/tracepost/final-loop/link assertions/helper-boundary/tail-call checks reached a single best 9064 ms but did not pass G2/G5 and were reverted; `r441-r444` proved O2+HPET50 without tailcall is baseline-class and bounded tail-compile returns to 11.3-12.5s; `r462-r520` restored current idle with poll yield 15ms but left final OK at 12372 ms; `r521-r533` rechecked `goto_tb` helper and outer continuation on the current artifact, but helper nesting or no-instance/exit/max-tbs stopping kept OK at 12.4-17.0s; `r534-r535` temporary candidate stats showed long chain candidates are dominated by missing/cold TBs (minHits4: missing 1.05M / 1.48M candidate TBs), while existing-instance-only candidates are typically 3-5 TB and max 8 TB; `r540-r544` showed 30ms poll wait can lower idle to 4.93% but delays input delivery to 1.9-2.0s and worsens OK to 14.7-15.8s; `r545-r546` wakeable poll sleep did not wake input fast enough and also failed idle; `r547-r549` rechecked cold-but-instantiated continuation on current artifact, but r547's 10.1s result has `transitionBeforeInterrupt=true` and allow-cold chain worsened OK to 15.8-15.9s while raising entries/instantiates; `r550/r551` confirmed current standard remains OK 12.4s while one idle run was 5.53%; `r552-r554` showed direct `call_indirect` successor calls reduce entry count but worsen wall time and instantiate churn; `r555` showed posthostyield16 is flat on the current poll-yield artifact; `r556-r558` showed C-side trace cache also regresses to 15.8s; `r559-r563` showed `return_call_indirect` reduces entries to 479 at budget32/64 but still stops at 11.3s; `r564/r565` restored no-sample idle to 4.80% / 4.67%; `r566-r568` showed post-input TCI forcing is flat or worse; `r569-r572` identified hot PCs (`0x2e1d60d0`, `0x2e20db40`, `0x2e04bb40`) but also confirmed cold-chain/no-instance/helper-boundary dominance; `r573` showed targeting those hot PCs with short-PC ranges regresses to 13.6s; `r574` confirmed current input/xHCI/x86 IRQ delivery is fast but OK remains 14.7s under trace; `r575` showed Memory64=2 / 4GiB lowering cannot restore desktop; `r576-r578` showed an outer Wasm runner module for existing TB functions regresses to 15.8s and creates 756-1205 runner builds; `r579/r580` showed import-free internal fused modules remain 15.8s even after removing per-dispatch JS lookup; `r581-r586` showed helper-inclusive same-import fused/probe modules do not form runnable candidates (builds/calls/candidates 0 even at minHits4 and post-transition probe); `r587-r589` showed post-input instantiate threshold overrides either storm or regress; `r590` restored standard OK to 12390 ms; `r591/r592` showed post-input HPET cadence overrides regress to 15.8/14.6s; `r593-r596` showed successor prewarm is flat or worse; `r598` restored standard and fixed absent prewarm stats to `null`; `r599` showed union-fusion candidates but no runtime win; `r600-r606` showed helper direct-lowering is not a repeatable G2 win; `r607` restored standard and fixed absent union/prewarm stats to `null`; `r609-r612` showed helper-import-remap fused runtime can build/call modules but regresses to timeout and about 30s interrupt handling; `r613` restored standard with `traceFuse=null`; `r614/r615` showed post-input後半/割り込み後 trace runtime gating is flat or worse; `r616` restored standard; `r617/r618` showed global instantiate threshold plus posthostyield16 is still 12.4s; `r619/r620` showed capped trace runtime is 16.9s with stats and 12.4s without stats; `r621/r622` showed delayed clock boost regresses; `r623` restored standard; `r624-r630` showed emsdk Binaryen post-link wasm-opt O2 can shrink Wasm to 20.3MB and improve OK to 11.3s but O4/Oz/follow-ups regress and G2/G5 remain fail; `r631` restored standard; `r632/r633` showed C-side light trace counters confirm cold-entry/helper-boundary/no-next dominance but the temporary artifact is 14.7s-class; `r634` restored standard to 12371 ms; `r635/r636` pre-click hot prewarm formed zero candidates; `r637` minHits1 pre-instantiated 10 TBs but regressed to 14644 ms; `r638` restored standard to 12427 ms; `r639` helper-boundary TCI bridge regressed to 14664 ms; `r641` restored repeat returned to 12414 ms; `r642` O2+bounded-trace regressed to 14685 ms; `r643` restored standard returned to 12401 ms. Candidate, dynamic-poll, wakeable-poll, cold-chain, direct-call, return-call, TCI-force, trace-helper-bridge, PC-diagnostic, trace-cache/light-counter, mem32/4GiB, runner-module, fused-module, post-input instantiate-threshold, HPET cadence, successor-prewarm, pre-click-hot-prewarm, union-probe, fused-union runtime, after-interrupt trace gate, capped trace runtime, delayed clock boost, post-link wasm-opt, post-link-wasmopt-plus-trace, and direct-lowering experiment artifacts were reverted or kept outside standard, and served artifacts are restored to standard. G2/G5 remain fail.
- G6 storage pass evidence: `system-prep-ok-stable3-g6-migration-r124.json` gives cold desktop 8204 ms, warm desktop 9461 ms, run2 migration rangeBytes 0 / cacheHits 93, overlayHits 2, pendingWrites 0, cacheErrors 0.
- Best measured profile is exposed as `profile=win10-worker-runtime-stable3`, but stable2 remains the baseline/fallback profile.

r785 update: TSC/QPC read scaling is not the missing lever. `QEMU_WASM64_HOST_TICK_HZ=3000000000` without source changes regressed to OK 14690 ms. A temporary source patch added post-input TSC read scaling via `QEMU_WASM64_POST_INPUT_TSC_SCALE_PPM`, including a cached JS-state variant, but default-off/3x/cached3x/vclock100k+3x all stayed 14.7-19.2s. The patch was reverted, TSC-scale identifiers are absent, and r785 restored standard served sizes with desktop 7385 ms / OK 13502 ms.

r789 update: HPET counter read scaling is also not viable. A temporary patch scaled only `HPET_COUNTER` guest reads behind `QEMU_WASM64_POST_INPUT_HPET_READ_SCALE_PPM` while leaving HPET timer scheduling unchanged. The 3x and 1.5x runs both produced no final display diff and inflated entries/timerRuns/instantiates, so the patch was reverted. HPET read-scale identifiers are absent, and r789 restored standard served sizes with desktop 7379 ms / OK 12406 ms.

r792 update: clocksource escape hatches do not help on the checkpoint. `machine=pc-i440fx-8.2,hpet=off` fails runtime/migration compatibility before a JSON can be written, `+invtsc` is standard-equivalent at OK 12369 ms, and 500k post-input virtual clock plus HPET 500ms clamp regresses to OK 20382 ms.

## P0 生成済みローカル成果物

- BIOS smoke asset directory: `/home/kokoa/src/win10-bios-pack-assets`
- BIOS smoke pack: `/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-win10-bios-pack`
- Published htdocs: `/home/kokoa/src/htdocs-qemu-wasm64-win10-bios`

## P1 生成済みローカル成果物

- Native ISO smoke artifacts: `/home/kokoa/src/artifacts-win10-p1-iso-smoke-20260515-144102`
- Native ISO smoke summary: `/home/kokoa/src/artifacts-win10-p1-iso-smoke-20260515-144102/summary.json`
- Reached screen: Windows Setup language screen at 120 seconds using `/mnt/e/win/Windows.iso`
- Browser input smoke artifacts: `/home/kokoa/src/artifacts-win10-p1-input-smoke-20260515-final`
- Browser input smoke result: pass with `usb-kbd` + `usb-tablet`; mouse `+14`, key `+10`, runtime errors `0`
- WSL Playwright deps: `/home/kokoa/src/qemu-wasm64-playwright-deps`
