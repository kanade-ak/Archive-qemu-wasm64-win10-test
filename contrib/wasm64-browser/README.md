# wasm64 browser smoke helpers

This directory contains local helper files for publishing and smoke-testing
Emscripten QEMU system builds in a browser.

For the Windows 10 browser VM track, see
[`win10-browser-vm.md`](win10-browser-vm.md). It records the P0 BIOS smoke
pack, the `module-win10-bios.js` entry point, and the local-only installed raw
image creation flow. The P1 storage design is in
[`win10-storage-overlay.md`](win10-storage-overlay.md).
Post-desktop CPU investigation notes and the `QEMU_WASM64_POLL_YIELD_US`
recommendation are in
[`win10-post-desktop-cpu-investigation.md`](win10-post-desktop-cpu-investigation.md).

## Publish

```sh
contrib/wasm64-browser/publish.sh \
  --build-dir /path/to/build \
  --target x86_64 \
  --htdocs /tmp/qemu-wasm64-x86_64/htdocs \
  --module contrib/wasm64-browser/module-x86_64.js \
  --memory64-mode 2 \
  --initial-memory 4295032832 \
  --env QEMU_WASM64_TCG_OP_STATS=1 \
  --port 8892
```

The build directory must already contain:

- `qemu-system-$target.js`
- `qemu-system-$target.wasm`
- `qemu-system-$target.data`
- `load.js`

The script copies the artifacts into `htdocs`, installs the common browser
loader, and starts an `httpd` container when `--port` is provided.
`--initial-memory BYTES` patches the browser page to set
`Module.INITIAL_MEMORY` before the Emscripten loader starts; use it only with a
matching build-time memory declaration.

If Docker is not available, serve a published directory with the same
COOP/COEP requirements using:

```sh
python3 contrib/wasm64-browser/serve-coop.py \
  --directory /tmp/qemu-wasm64-x86_64/htdocs \
  --port 8892
```

## Pack sync

After rebuilding one target, update the reusable matrix pack directory with:

```sh
contrib/wasm64-browser/sync-pack-artifacts.sh \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-full \
  --pack-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack \
  --target x86_64
```

This replaces the manual copy of `qemu-system-$target.{js,wasm,data}` and
`load.js`. It also validates that `load.js` points at the target `.data` file
and that `remote_package_size` matches the actual `.data` size. Use
`--fix-load-size` only when the package bytes are known to be correct and the
size metadata is the only mismatch; changed guest assets still require
regenerating the Emscripten `.data` package and `load.js` together.

When guest assets also need to be regenerated, use `regenerate-pack.sh`. It
copies `qemu-system-$target.{js,wasm}` from a build directory, repacks an asset
directory under `/pack`, regenerates `qemu-system-$target.data` and `load.js`,
and writes `pack-manifest.json` with source paths, sizes, and SHA256 hashes.

```sh
contrib/wasm64-browser/regenerate-pack.sh \
  --target x86_64 \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-full \
  --asset-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-full/pack \
  --pack-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-regenerated-pack \
  --module contrib/wasm64-browser/module-x86_64.js
```

`--instantiate-num N` publishes a runtime override for
`QEMU_WASM64_INSTANTIATE_NUM`. Use a very large value, such as `2147483647`,
to keep hot TBs on the forked TCI path for a differential browser run.

`--env KEY=VALUE` publishes additional QEMU environment variables. The helper
patches the generated Emscripten loader so the values are visible to both the
main module and pthread workers.

## Smoke test

Install Playwright in the working directory used to run the script:

```sh
npm install playwright
npx playwright install chromium firefox
```

Then run:

```sh
NODE_PATH=./node_modules \
  node contrib/wasm64-browser/smoke.js http://127.0.0.1:8892/ \
    --browser chromium \
    --max-root-prompt-ms 30000 \
    --artifact-dir /tmp/qemu-wasm64-smoke
```

The smoke test waits for the xterm console, presses Enter when BusyBox asks for
console activation, and passes only when a `~ #` or `/ #` root prompt appears.
When `--max-root-prompt-ms` is set, the prompt must also arrive within that
wall-clock budget. `--artifact-dir` stores `screenshot.png`, `terminal.txt`,
`console.txt`, and `summary.json` for timeout and regression triage.

`run-browser-smoke.sh` combines publish and smoke into one reproducible command:

```sh
contrib/wasm64-browser/run-browser-smoke.sh \
  --build-dir /path/to/pack-build \
  --target aarch64 \
  --module contrib/wasm64-browser/module-aarch64-virt-initramfs.js \
  --memory64-mode 2 \
  --enable-op-stats \
  --max-root-prompt-ms 30000 \
  --artifact-dir /tmp/qemu-wasm64-aarch64-part3
```

The runner records `metadata.txt`, `publish.log`, and `smoke.log` in the
artifact directory. When `QEMU_WASM64_TCG_OP_STATS=1` is enabled, `smoke.js`
also writes `op-stats.json` and `op-stats.txt` from browser console output.
`--enable-op-stats` also sets `QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000000` so
prompt-reaching smoke tests capture stats without waiting for QEMU to exit. It
sets `QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=1` to avoid flooding the browser
terminal during boot.

`run-smoke-matrix.sh` wraps the known Part4/Part5 local gates:

```sh
contrib/wasm64-browser/run-smoke-matrix.sh --list
contrib/wasm64-browser/run-smoke-matrix.sh \
  --required \
  --artifact-root /home/kokoa/src/artifacts-part5-local
contrib/wasm64-browser/run-smoke-matrix.sh \
  --regenerated \
  --artifact-root /home/kokoa/src/artifacts-regenerated-pack-matrix
```

The default `--required` mode runs the short prompt gates plus the required
op-stats subset. Use `--entry NAME` for a single gate, `--long` for the generic
Ubuntu arm64 stress gate, `--regenerated` for regenerated-pack prompt gates,
and `--dry-run` to print the underlying `run-browser-smoke.sh` commands without
starting a browser. Use `--keep-going` when one failed entry should not stop the
rest of the matrix; the runner writes `matrix-summary.tsv` under the artifact
root.

`run-x86-flake-probe.sh` runs only the x86_64 browser pack and alternates
`MEMORY64=1` and `MEMORY64=2` by default. It writes one artifact directory per
iteration, records pack hashes, and extracts known failure signatures such as
kernel BUG, page fault, `copy_fpstate_to_sigframe`, and wasm/browser errors.
The aggregate `summary.json` includes mode-by-mode prompt timing, signature
counts, and failure-reason counts so prompt-budget misses are separated from
crash signatures.

```sh
contrib/wasm64-browser/run-x86-flake-probe.sh \
  --iterations 20 \
  --pattern alternating \
  --keep-going
```

Use `--amplify` to set `QEMU_WASM64_INSTANTIATE_NUM=2147483647`, which was the
strongest previously observed x86_64 flake amplifier.

`run-memory64-mode2-boundary-probe.sh` is a standalone browser probe for the
Emscripten `MEMORY64=2` shape: shared wasm32 memory with a 65536-page / 4GiB
ceiling. The default grows to 49152 pages, or 3GiB, and writes bytes around the
large-address boundaries.

```sh
contrib/wasm64-browser/run-memory64-mode2-boundary-probe.sh \
  --target-pages 49152 \
  --artifact-dir /home/kokoa/src/artifacts-memory64-mode2-boundary-3g
```

`run-memory64-gt4g-qemu-probe.sh` is the true Memory64 counterpart for real
QEMU browser packs. It requires a QEMU build linked with a >4GiB initial memory
profile and validates the Emscripten glue, pack preload, pthread memory import,
and guest prompt path together.

```sh
contrib/wasm64-browser/run-memory64-gt4g-qemu-probe.sh \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-pack \
  --artifact-dir /home/kokoa/src/artifacts-memory64-gt4g-qemu-20260429-0705
```

`run-browser-soak.sh` publishes a pack, waits for the root prompt, then keeps
the browser alive while sampling Node memory, Chromium performance metrics,
terminal size, console output, and optional `[wasm64-op-stats]` output.

```sh
contrib/wasm64-browser/run-browser-soak.sh \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack \
  --target x86_64 \
  --module contrib/wasm64-browser/module-x86_64.js \
  --memory64-mode 1 \
  --initial-memory 4295032832 \
  --enable-op-stats \
  --soak-ms 300000 \
  --sample-ms 60000 \
  --artifact-dir /home/kokoa/src/artifacts-x86_64-soak-5m
```

`run-soak-matrix.sh` wraps the required Step4 soak set: x86_64 `MEMORY64=1`,
x86_64 `MEMORY64=2`, RISC-V, AArch64 initramfs, and the true >4GiB x86_64
pack. The default duration is 10 minutes per entry with op-stats enabled.

```sh
contrib/wasm64-browser/run-soak-matrix.sh --list
contrib/wasm64-browser/run-soak-matrix.sh \
  --required \
  --artifact-root /home/kokoa/src/artifacts-soak-matrix-20260429-0910
```

`run-i128-pair-matrix.sh` validates the Step6 pair-safe i128 path. It uses the
AArch64 initramfs pack built with wasm64 `qemu_ld2/qemu_st2` support and checks
op-stats postconditions: default mode must not generate pair ops, `ld` mode
must generate only `qemu_ld2`, `st` mode must generate only `qemu_st2`, and
`1` mode must generate and execute both.  It also requires the initramfs
terminal markers for i128 pair edge, first/second-half fault ordering,
exclusive-pair atomic update, and final microtest PASS.

```sh
contrib/wasm64-browser/run-i128-pair-matrix.sh --list
contrib/wasm64-browser/run-i128-pair-matrix.sh \
  --required \
  --artifact-root /home/kokoa/src/artifacts-step6-i128-pair-matrix-20260429-0940
```

`full-i128-memory-semantics-plan.md` records the full i128 memory semantics
work. wasm64 now advertises `TCG_TARGET_HAS_qemu_ldst_i128=1`; normal i128
lowering reaches `qemu_ld2/qemu_st2`, with pair-safe memops emitted as ordered
64-bit direct accesses and stronger atomicity/fault/MMIO cases helper-routed.

```sh
contrib/wasm64-browser/check-full-i128-readiness.sh
```

The readiness check verifies that broad full i128 lowering remains enabled, the
pair-safe predicate remains available, the direct-op backlog has not regressed,
and the full matrix still exposes the required entries.
It also runs `check-full-i128-source-guards.sh`, which keeps the full gate
limited to explicit pair-safe/helper modes for targeted probes, verifies that
normal lowering does not fall back to the generic `gen_helper_ld_i128` path, and
checks that non-pair-safe `qemu_ld2/qemu_st2` output has a 128-bit MMU helper
fallback instead of being lowered to direct 64-bit pairs. It also checks that
the helper fallback is included in op-stats accounting, that the byte-swap
source path strips `MO_BSWAP` before emitting `qemu_ld2/qemu_st2`, and that
wasm64 helpers use the `tci_tb_ptr` GETPC fallback instead of Emscripten return
address conversion.

The full i128 memory matrix lists every tracked class and can execute the
currently ready full-gate pair-safe subset, byte-swap self-check probes, helper
fault probes, MMIO fallback probe, and i128 plugin callback source-equivalence
guard:

```sh
contrib/wasm64-browser/run-full-i128-memory-matrix.sh --list
contrib/wasm64-browser/run-full-i128-memory-matrix.sh --dry-run
contrib/wasm64-browser/run-full-i128-memory-matrix.sh --required
```

The matrix reports the broad `TCG_TARGET_HAS_qemu_ldst_i128` path as ready for
the pair-safe smoke entries, runs a
parallel s390x LPQ/STPQ probe for `MO_ATOM_IFALIGN`, `byteswap-s390x`,
`byteswap-ppc64`, and an AArch64 baremetal `-cpu max -smp 2` LSE2 probe for
`MO_ATOM_WITHIN16_PAIR`, plus forced AArch64 parallel probes for
`MO_ATOM_SUBALIGN` and scalar `MO_ATOM_WITHIN16`. It also runs AArch64
initramfs helper-fault smokes for softmmu TLB miss and first/second
page-crossing fault order, plus an AArch64 baremetal PL011 MMIO fallback probe
that requires `[wasm64-i128-mmio]` load/store trace markers. The
`plugin-callbacks` entry validates the i128 plugin value contract at source
level: low/high CPUState callback values, the public U128 plugin API, and the
plugin mem test's 16-byte region-summary byte image. A separate browser runtime
smoke validates minimal wasm64 shared-library plugin load with
`contrib/plugins/wasm64load.c`, TB callbacks with
`contrib/plugins/wasm64probe.c`, and U128 memory callbacks with
`contrib/plugins/wasm64u128mem.c`. It also validates `hotblocks` as a
GLib-backed contrib plugin using main-module GLib exports,
`wasm64atomic` as a side module that executes plugin-side C11 atomic RMW/CAS
operations, `wasm64libc` for reviewed locale/allocation/POSIX filesystem
imports, `wasm64iconv` for reviewed iconv imports, and `wasm64misc` for
reviewed env/time/cwd/stat/dirent imports. `wasm64process` validates that
browser process spawning resolves `system()` but reports no-shell/unsupported
without aborting QEMU. `wasm64stdio` validates reviewed FILE based plugin
output imports: `fiprintf`/`fprintf`, `fputc`, `fflush`, `fgetc`, `fread`,
`fwrite`, and `memcmp`.
`wasm64socket` validates that AF_UNIX `socket`/`connect` imports used by
`lockstep` resolve in browser side modules while actual socket communication
remains unsupported without aborting QEMU.
Plugins that need other unreviewed imports still need per-plugin
export/cross-module validation before they are part of the standard pack
matrix.
The byte-swap probes cover the byte-swap helper fallback route. Their target
translators emit 128-bit memops with default IFALIGN atomicity before wasm64
strips `MO_BSWAP` for `qemu_ld2/qemu_st2`, but the executable probes run in
single-thread TCG where QEMU reduces atomicity to `MO_ATOM_NONE`; the separate
`atom-ifalign` entry runs the s390x probe with `-smp 2`, `tcg,thread=multi`,
and forced wasm TB instantiation.
The wider development gate is
`QEMU_WASM64_I128_FULL_OPS=helper-ld|helper-st|helper`; it is an alias for the
same selected-direction helper-capable path. Stronger atomicity memops reach
`qemu_ld2/qemu_st2`, where the wasm64 backend calls `helper_ld16_mmu` /
`helper_st16_mmu`. Normal lowering now reaches the same backend classification
through `TCG_TARGET_HAS_qemu_ldst_i128=1`.

The AArch64 LSE2 entry uses `module-aarch64-virt-baremetal-max-mt-smp2.js` and
a bounded `QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX` trace to require
`memop=0x664`, which is `MO_ATOM_WITHIN16_PAIR | MO_ALIGN_8 | MO_128`.
The forced AArch64 atom entries use `QEMU_WASM64_I128_FORCE_ATOM=subalign` and
`QEMU_WASM64_I128_FORCE_ATOM=within16` to require `memop=0x864` and
`memop=0x464` while keeping the selected forced-atom behavior explicit.
`check-full-i128-natural-atom-sources.sh` is part of the readiness gate and
records the current natural-source boundary: s390x IFALIGN and AArch64
WITHIN16_PAIR have natural executable coverage, while SUBALIGN and scalar
WITHIN16 intentionally remain forced-op coverage until a target guest exposes a
standalone matching `qemu_ld2/st2` memop.

`run-local-validation.sh` combines patch apply-check and a selected smoke
matrix mode:

```sh
contrib/wasm64-browser/run-local-validation.sh \
  --patch-dir /home/kokoa/src/qemu-upstream-wasm64-step1-patches/part5-HEAD \
  --smoke required \
  --artifact-root /home/kokoa/src/artifacts-part5-validation-local
```

It also runs `check-direct-op-backlog.sh` by default. That check keeps the
wasm64 `C_NotImplemented` outop backlog limited to the intentional
`divs2/divu2` pair.

`run-soak-matrix.sh` is the long-run gate for memory/TB accounting. New soak
artifacts include an `accounting` object in `summary.json`, expanded
`samples.tsv` memory/log columns, and matrix-level RSS / browser JS heap
delta-max columns in `soak-summary.tsv`. Use new soak artifacts for 10-15
minute regression decisions; older retained runs are still useful prompt/pass
evidence but do not carry the full accounting summary.
The current retained Phase 4 gate is
`/home/kokoa/src/artifacts-soak-phase4-10m-20260430-r1/soak-summary.tsv`,
where x86_64 true >4GiB and AArch64 initramfs both passed 10-minute Chromium
soaks with op-stats and bounded memory/log counters.

See `reproducibility.md` for the current pack directories, asset sources, and
the validation-harness decision.

## AArch64 test guests

`mk-aarch64-baremetal.sh OUTFILE` builds a tiny raw AArch64 image for QEMU
`virt`. It writes directly to the PL011 UART, runs arithmetic, branch, and
memory checks, then prints `/ #`. This is the fast browser smoke guest for
checking wasm64 TCG aarch64 execution without Linux boot noise.

`module-aarch64-virt-baremetal.js` runs that image with:

```sh
-machine virt -cpu cortex-a53 -m 128M -accel tcg,tb-size=500 -kernel pack/Image
```

`mk-aarch64-initramfs.sh OUTFILE` builds a tiny static `/init` initramfs. Use it
with a matching native aarch64 Linux `Image` and
`module-aarch64-virt-initramfs.js` when Linux boot coverage is required. The
initramfs includes an AArch64 `stp/ldp` stack-pair probe that protects the
browser-only i128 softmmu unwind regression fixed during Step2. It also checks
i128 pair edge cases for wasm64: an 8-byte aligned but not 16-byte aligned pair
access, a page-crossing `stp` fault that commits only the first doubleword, and
a page-crossing `ldp` fault that does not publish partial destination-register
updates or post-index writeback. The Step6 probe additionally checks first-half
fault ordering, proving that the second doubleword is not touched when the
first doubleword faults, and an `ldxp`/`stxp` exclusive-pair update that
exercises the i128 cmpxchg lowering path. The baremetal probe also carries an
`ldxp`/`stxp` self-check used by the natural scalar WITHIN16 audit, although
that path does not currently produce a standalone scalar WITHIN16
`qemu_ld2/st2` trace. It also includes an `ldr/str q` ASIMD probe that verifies
128-bit vector pair lane/order behavior.

## s390x and ppc64 i128 byte-swap probes

`mk-s390x-i128-bswap-probe.sh OUTFILE` builds a raw s390x image that uses
`LPQ/STPQ`, then verifies the stored byte image with scalar `CLC` compares.
These instructions lower to `MO_BE|MO_128` and therefore force the full-i128
byte-swap source path on little-endian wasm64 browser hosts.

`mk-ppc64-i128-bswap-probe.sh OUTFILE` builds a raw ppc64 image that uses
`LQ/STQ`, then verifies the stored two-lane image with scalar `LD/CMPD`
compares. On the default big-endian ppc64 softmmu target, the translator emits
`DEF_MEMOP(MO_128)`, which becomes the same byte-swapped i128 memory class on
the little-endian browser host. The image is linked for the ppc64 exception
vector address used by the `-machine none` probe module, so it can run without
SLOF or VOF firmware.

The matching modules are:

```sh
contrib/wasm64-browser/module-s390x-i128-bswap-probe.js
contrib/wasm64-browser/module-ppc64-i128-bswap-probe.js
```

The s390x module runs `probe.bin` as the s390 IPL firmware. The ppc64 module
uses `-machine none` and QEMU's generic loader to place `probe.bin` at the
exception vector. Since these guests intentionally do not print a shell prompt,
use `run-i128-softmmu-probe.sh` with terminal-text expectations instead of
`run-browser-smoke.sh` after a target-specific browser pack has been
regenerated.

The browser probe should require `qemu_ld2_i128`, `qemu_st2_i128`, and
`bswap64_i64`, and reject the target-specific fail-loop PC. Current retained
artifacts are:

```sh
/home/kokoa/src/artifacts-s390x-i128-bswap-selfverify
/home/kokoa/src/artifacts-ppc64-i128-bswap-selfverify
```

These probes are part of `run-full-i128-memory-matrix.sh --required` as
`byteswap-s390x` and `byteswap-ppc64`.

## Current local status

Verified on 2026-04-28 with Chromium:

- `x86_64-softmmu`, `MEMORY64=2` with
  `-Dwasm64_32bit_address_limit=true`: reaches `~ #` in 20.1 seconds.
- `x86_64-softmmu`, `MEMORY64=1`: reaches `~ #` in 20.1 seconds.
- `riscv64-softmmu`, `MEMORY64=1`: Chromium reaches `~ #` in 13.1 seconds after
  the Step2 extract direct-emission change.
- `aarch64-softmmu`, `MEMORY64=2`: the bare-metal microtest guest reaches `/ #`
  in 3.0-4.0 seconds with `QEMU_WASM64_INSTANTIATE_NUM` set to `0`, `1`, `1500`,
  and `2147483647`.
- `aarch64-softmmu`, `MEMORY64=2`: the Linux initramfs module uses
  `-icount shift=3` so the ARM generic timer is driven by instruction count in
  browser runs. Without `-icount`, the guest completes the PL011 probe and the
  clocksource change callback, but stalls while returning from
  `stop_machine()` after switching Linux from `jiffies` to `arch_sys_counter`.
- `aarch64-softmmu`, `MEMORY64=2`: the static glibc initramfs reaches `/ #` in
  11.1 seconds after splitting legal i128 softmmu accesses into two i64
  accesses for Emscripten builds. The previous browser failure was a precise
  unwind issue on an AArch64 `stp` stack fault: the i128 helper path restored to
  the TB start, re-executed the stack adjustment, and eventually exhausted the
  8 MiB user stack.
- Part4 work is currently committed through
  `db2aae7 wasm64-browser: verify i128 pair edge cases`.
- The AArch64 Linux initramfs pair-edge probe reaches
  `wasm64-aarch64-init: i128-pair-edge PASS` and `/ #` in 10.0-11.0 seconds
  with and without op stats:
  `/home/kokoa/src/artifacts-part3-20260428-aarch64-i128-edge` and
  `/home/kokoa/src/artifacts-part3-20260428-aarch64-i128-edge-stats`.
- `not`, `andc`, and `orc` have TCI fallback, TB selftests, direct wasm64
  emission, and AArch64 bare-metal forced probes.
- `deposit` const-input coverage is verified by AArch64 bare-metal forced
  `MOVK` and `UBFIZ` probes. The current direct implementation covers the
  immediate and zero-input paths.
- `bswap16`, `bswap32`, and `bswap64` have TCI fallback, TB selftests, and
  direct wasm64 emission. AArch64 bare-metal probes cover the 32-bit and 64-bit
  generated cases; `bswap16` is covered by the TB selftest and stats execution
  count.
- The latest Part3 smoke artifacts are:
  `/home/kokoa/src/artifacts-part3-20260428-aarch64-bswap-initramfs`,
  `/home/kokoa/src/artifacts-part3-20260428-riscv64-bswap`,
  `/home/kokoa/src/artifacts-part3-20260428-x86_64-memory64-1-bswap`, and
  `/home/kokoa/src/artifacts-part3-20260428-x86_64-memory64-2-bswap`.
- The clean Part4 smoke matrix passes with regenerated packs:
  `/home/kokoa/src/artifacts-part4-20260428-aarch64-baremetal`,
  `/home/kokoa/src/artifacts-part4-20260428-aarch64-initramfs`,
  `/home/kokoa/src/artifacts-part4-20260428-riscv64`,
  `/home/kokoa/src/artifacts-part4-20260428-x86_64-memory64-1`, and
  `/home/kokoa/src/artifacts-part4-20260428-x86_64-memory64-2`.
- Generic Ubuntu arm64 kernel/rootfs is a long stress gate, not a short smoke
  requirement. With `module-aarch64-virt-shell.js`, the current Part4 pack
  reaches `~ #` in 26.1 seconds, and the op-stats run reaches `~ #` in
  30.1 seconds:
  `/home/kokoa/src/artifacts-part4-20260428-aarch64-ubuntu-shell-180s` and
  `/home/kokoa/src/artifacts-part4-20260428-aarch64-ubuntu-shell-stats-180s`.
- Direct i128 load/store and broad helper-unwind reduction are intentionally
  not adopted in Part4. Direct i128 still needs a precise slow-path strategy
  before replacing the helper route for TLB miss, page-crossing, and fault
  cases.
- Part5 starts the upstream-readiness and reproducibility phase. The first
  helper is `run-smoke-matrix.sh`, which records the required short gates,
  required op-stats subset, and optional generic Ubuntu arm64 long stress gate
  in one repo-local entry point.
