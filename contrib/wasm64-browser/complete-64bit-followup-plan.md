# wasm64 complete 64-bit follow-up plan

This plan tracks the remaining work after broad wasm64 i128 memory semantics
and minimal browser plugin shared-library callbacks started passing.  The goal
is to remove the remaining known gaps for a practical "complete 64-bit" browser
QEMU target.

## Current baseline

- `TCG_TARGET_HAS_qemu_ldst_i128=1` is enabled for wasm64.
- Pair-safe i128 memops use ordered direct 64-bit pair accesses.
- Stronger atomicity, byte-swap, TLB miss, page-crossing fault, and MMIO i128
  paths route through the 128-bit MMU helper fallback.
- The required full-i128 matrix passes with source-level i128 plugin callback
  value checks.
- Browser shared-library plugins can load and receive `tb-trans` / `tb-exec`
  callbacks through side modules.
- Browser shared-library plugins can also receive U128 memory callbacks at
  runtime on AArch64 initramfs (`artifacts-plugin-u128mem-aarch64-20260430-r4`).
- Browser wasm64 now has a GLib-using contrib plugin checkpoint with
  `hotblocks` (`artifacts-plugin-hotblocks-aarch64-20260430-r4`).
- Browser wasm64 now has a plugin-side C11 atomic operation checkpoint with
  `wasm64atomic` (`artifacts-plugin-wasm64atomic-x86_64-20260430-r1`).
- Browser wasm64 now has a libc/locale/POSIX filesystem plugin checkpoint
  with `wasm64libc` (`artifacts-plugin-wasm64libc-x86_64-20260430-r7`).
- Browser wasm64 now has an iconv plugin checkpoint with `wasm64iconv`
  (`artifacts-plugin-wasm64iconv-x86_64-20260430-r2`).
- Browser wasm64 now has a misc libc/POSIX plugin checkpoint with
  `wasm64misc` (`artifacts-plugin-wasm64misc-x86_64-20260430-r1`).
- Browser wasm64 now has a process-spawn boundary checkpoint with
  `wasm64process` (`artifacts-plugin-wasm64process-x86_64-20260430-r1`).

## Tracked gaps

1. Browser runtime i128 plugin memory callback
   - Completed: `contrib/plugins/wasm64u128mem.c` registers browser side-module
     memory callbacks and observes `QEMU_PLUGIN_MEM_VALUE_U128` load/store
     values at runtime on AArch64 initramfs.
   - Artifact: `/home/kokoa/src/artifacts-plugin-u128mem-aarch64-20260430-r4/summary.json`.

2. General contrib plugin support in browser
   - Completed: `hotblocks` builds as a small side module against main-module
     GLib exports and reaches `install` / `tb-trans` browser markers.
   - Artifact: `/home/kokoa/src/artifacts-plugin-hotblocks-aarch64-20260430-r4/summary.json`.
   - Completed: `wasm64atomic` builds as an Emscripten side module, executes
     plugin-side C11 atomic fetch/add and compare-exchange operations, and
     reaches `install` / `tb-trans` / `tb-exec` browser markers.
   - Artifact: `/home/kokoa/src/artifacts-plugin-wasm64atomic-x86_64-20260430-r1/summary.json`.
   - Remaining boundary: plugins needing unreviewed per-plugin imports are
     still not blanket supported. Process spawning is explicitly validated as
     a browser unsupported boundary rather than a missing symbol.

3. Natural guest sources for forced atomicity entries
   - `MO_ATOM_SUBALIGN` and scalar `MO_ATOM_WITHIN16` are covered by forced-op
     probes.
   - Completed investigation: source audit and AArch64 `ldxp`/`stxp` runtime
     probe did not find a standalone natural 128-bit `MO_ATOM_SUBALIGN` or
     scalar `MO_ATOM_WITHIN16` `qemu_ld2/st2` entry. Keeping the forced entries
     is intentional.

4. Long-running regression gates
   - 5-minute >4GiB/Memory64 smoke has passed.
   - Implemented: soak artifacts now summarize Node RSS, browser JS heap,
     terminal/log growth, signatures, and top generated/executed TCG op stats.
   - Completed: retained 10-minute x86_64 true >4GiB and AArch64 initramfs
     soak artifacts passed with accounting enabled.

5. x86_64 sequential matrix flake
   - Immediate reruns pass, but sequential matrix runs have shown intermittent
     x86_64 kernel panic candidates.
   - Completed current probe pass: amplified alternating runs did not reproduce
     kernel/page-fault signatures. The only strict-threshold failures observed
     were prompt-budget misses under the old 30-second budget.

## Phase 1: browser U128 memory callback side module

Implement a new Emscripten side-module plugin that:

- registers `qemu_plugin_register_vcpu_tb_trans_cb`;
- registers `qemu_plugin_register_vcpu_mem_cb` for translated instructions;
- calls `qemu_plugin_mem_get_value()` from the memory callback;
- detects `QEMU_PLUGIN_MEM_VALUE_U128`;
- emits stable browser-test markers for at least one U128 load and one U128
  store, including high/low lane text.

Preferred first guest is the existing AArch64 initramfs i128 probe because it
already produces load and store i128 traffic and reaches a prompt.  If the
plugin-enabled AArch64 browser build is too expensive, an x86_64 probe may be
used only after confirming it naturally produces U128 callbacks.

Acceptance:

- Completed on 2026-04-30 with `run-browser-smoke.sh` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=18068`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-u128mem-aarch64-20260430-r4/summary.json`:
  - `[wasm64-plugin-u128mem] install`
  - `[wasm64-plugin-u128mem] tb-trans`
  - `[wasm64-plugin-u128mem] load-u128`
  - `[wasm64-plugin-u128mem] store-u128`
- The retained browser artifact is separate from the full-i128 matrix for now;
  the matrix continues to carry the source-level plugin callback guard.

## Phase 2: contrib plugin compatibility boundary

Test at least one representative non-minimal contrib plugin in browser wasm64.
Start with a plugin whose dependencies are small enough to link as an
Emscripten side module.  If GLib-linked plugins fail due to unresolved libc,
allocator, or atomic imports, record the exact import/export gap and add a
source guard or README boundary.

Acceptance:

- Completed on 2026-04-30 with `hotblocks` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=23085`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-hotblocks-aarch64-20260430-r4/summary.json`:
  - `[wasm64-plugin-hotblocks] install`
  - `[wasm64-plugin-hotblocks] tb-trans`
- The Emscripten path avoids statically linking GLib into the side module and
  instead exports the minimal GLib functions required by `hotblocks` from the
  main module.
- Follow-up completed on 2026-04-30 with `wasm64atomic` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20074`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64atomic-x86_64-20260430-r1/summary.json`:
  - `[wasm64-plugin-atomic] install`
  - `[wasm64-plugin-atomic] tb-trans`
  - `[wasm64-plugin-atomic] tb-exec`
- `check-full-i128-source-guards.sh` now keeps the atomic plugin source and
  browser module in the repo-local readiness guard.
- Follow-up completed on 2026-04-30 with `wasm64libc` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20075`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64libc-x86_64-20260430-r7/summary.json`:
  - `[wasm64-plugin-libc] malloc`
  - `[wasm64-plugin-libc] filesystem libc-fs-ok`
  - `[wasm64-plugin-libc] install ok`
- The Emscripten `MAIN_MODULE=2` path now has a stdlib anchor for reviewed
  plugin libc imports. The validated runtime probe covers `setlocale`,
  `malloc/free`, `snprintf`, `strcspn`, and POSIX `open/read/write/close`
  filesystem calls. Stdio symbols are anchored/exported for future plugin
  compatibility, but the retained passing smoke uses the POSIX path.
- Follow-up completed on 2026-04-30 with `wasm64iconv` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20072`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64iconv-x86_64-20260430-r2/summary.json`:
  - `[wasm64-plugin-iconv] converted iconv-ok`
  - `[wasm64-plugin-iconv] install ok`
- The reviewed plugin export/anchor set now includes `iconv_open`, `iconv`,
  and `iconv_close`.
- Follow-up completed on 2026-04-30 with `wasm64misc` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20073`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64misc-x86_64-20260430-r1/summary.json`:
  - `[wasm64-plugin-misc] env ok`
  - `[wasm64-plugin-misc] time ok`
  - `[wasm64-plugin-misc] stat ok`
  - `[wasm64-plugin-misc] dirent ok`
  - `[wasm64-plugin-misc] install ok`
- The reviewed plugin export/anchor set now also includes common env/time/cwd
  and filesystem traversal imports: `setenv`, `getenv`, `clock_gettime`,
  `time`, `getcwd`, `mkdir`, `stat`, `opendir`, `readdir`, `closedir`, and
  `unlink`.
- Follow-up completed on 2026-04-30 with `wasm64process` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20074`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64process-x86_64-20260430-r1/summary.json`:
  - `[wasm64-plugin-process] system-null no-shell`
  - `[wasm64-plugin-process] system-command unsupported`
  - `[wasm64-plugin-process] install ok`
- The reviewed plugin export/anchor set includes `system`, but the browser
  runtime is intentionally validated as no-shell/unsupported for actual
  command execution.
- Follow-up completed on 2026-04-30 with `wasm64stdio` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20084`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64stdio-x86_64-20260430-r3/summary.json`:
  - `[wasm64-plugin-stdio] text line:42:stdio`
  - `[wasm64-plugin-stdio] fgetc ok`
  - `[wasm64-plugin-stdio] binary QEMU`
  - `[wasm64-plugin-stdio] install ok`
- `wasm64stdio` is now the retained browser checkpoint for FILE based plugin
  output used by `bbv`, `drcov`, and `uftrace`. The reviewed export/anchor set
  includes `fiprintf`/`fprintf`, `fputc`, `fflush`, `fgetc`, `fread`, and
  `memcmp` in addition to the existing `fopen`, `fclose`, `fgets`, `fputs`,
  and `fwrite` coverage.
- Follow-up completed on 2026-04-30 with `wasm64socket` reaching root prompt
  (`rootPrompt=true`, `rootPromptMs=20079`).
- Expected markers are all present in
  `/home/kokoa/src/artifacts-plugin-wasm64socket-x86_64-20260430-r1/summary.json`:
  - `[wasm64-plugin-socket] socket unsupported` or `opened`
  - `[wasm64-plugin-socket] connect bad-fd` or `unsupported`
  - `[wasm64-plugin-socket] install ok`
- `wasm64socket` is now the retained browser boundary checkpoint for AF_UNIX
  `socket`/`connect` imports used by `lockstep`. Browser runtime socket
  communication is expected to fail cleanly rather than aborting during
  side-module load or plugin install.

## Phase 3: natural atomicity probes

Look for natural target instructions that lower to `MO_ATOM_SUBALIGN` and
scalar `MO_ATOM_WITHIN16` without forced environment overrides.  Prefer
existing targets already in the browser matrix.

Acceptance:

- Completed on 2026-04-30:
  - `check-full-i128-natural-atom-sources.sh` audits target translator sources.
  - AArch64 baremetal now includes an `ldxp`/`stxp` self-check, but the browser
    trace did not produce a standalone natural scalar `memop=0x4xx` entry.
  - `atom-within16-pair`, `atom-subalign`, and `atom-within16` still pass in
    `/home/kokoa/src/artifacts-full-i128-phase3-atomicity-20260430-r1/full-i128-memory-summary.tsv`.
- Result: no practical natural 128-bit source for `MO_ATOM_SUBALIGN` or scalar
  `MO_ATOM_WITHIN16` is currently available; the forced-op entries are retained
  as the intended executable coverage.

## Phase 4: soak and memory/TB accounting

Run 10-15 minute browser soaks after Phase 1, with op-stats and memory/TB
accounting enabled where available.

Acceptance:

- Accounting implementation completed on 2026-04-30:
  - `soak.js` writes an `accounting` object into each `summary.json`.
  - `samples.tsv` carries Node RSS/heap, browser JS heap, terminal bytes,
    console line count, and signatures for every sample.
  - `run-soak-matrix.sh` summarizes RSS and browser heap deltas/max values in
    `soak-summary.tsv`.
  - Output-path check:
    `/home/kokoa/src/artifacts-soak-accounting-aarch64-20260430-r1/soak-summary.tsv`
    passed a short AArch64 initramfs soak with `rootPrompt=true`,
    `opStatsCount=41`, and `signatures=[]`.
- Completed 10-minute gate on 2026-04-30:
  `/home/kokoa/src/artifacts-soak-phase4-10m-20260430-r1/soak-summary.tsv`.
  - `x86_64-memory64-gt4g`: `PASS`, `rootPromptMs=24080`,
    `opStatsCount=50`, `signatures=[]`, `node_rss_delta=-49152`,
    `browser_js_heap_delta=-3175360`.
  - `aarch64-initramfs`: `PASS`, `rootPromptMs=11044`, `opStatsCount=41`,
    `signatures=[]`, `node_rss_delta=442368`,
    `browser_js_heap_delta=4289140`.
- No unbounded memory/TB growth was observed during the retained 10-minute
  sample windows.

## Phase 5: x86_64 sequential flake closure

Continue narrowing the sequential matrix flake with the existing x86 probe
tools.  Keep this separate from i128 semantics unless a direct regression is
proven.

Acceptance:

- Completed on 2026-04-30:
  - `run-x86-flake-probe.sh` now records `failure_reason`, prompt timing
    summaries, memory64-mode summaries, signature counts, and failure-reason
    counts.
  - Strict 30-second amplified probe:
    `/home/kokoa/src/artifacts-x86-flake-amplify-10x-20260430-r1/summary.json`
    reached root prompt in all 10 iterations but exceeded the strict prompt
    budget (`rootPromptMs` 34112-46160 ms), with no kernel/page-fault
    signatures.
  - 60-second amplified probe:
    `/home/kokoa/src/artifacts-x86-flake-amplify-10x-60s-20260430-r1/summary.json`
    passed all 10 alternating `MEMORY64=1/2` iterations, with
    `signatureCounts={}` and root prompt range 33110-44153 ms.
- Current status: no deterministic x86_64 crash reproducer remains from this
  probe set; treat the historical sequential panic as non-reproduced unless a
  future run captures a signature-bearing artifact.
