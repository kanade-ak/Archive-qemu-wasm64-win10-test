# wasm64 full i128 memory semantics entry plan

This plan records the work completed to enable full 128-bit QEMU memory
semantics on the wasm64 browser backend.  The current implementation advertises
`TCG_TARGET_HAS_qemu_ldst_i128=1`, so normal i128 lowering reaches
`qemu_ld2/qemu_st2`; the wasm64 backend then chooses either ordered 64-bit
direct pair accesses or a 128-bit MMU helper fallback.

## Current baseline

- `TCG_TARGET_HAS_qemu_ldst_i128` is `1`.
- `TCG_TARGET_HAS_qemu_ldst_i128_pair` is `1` for wasm64.
- `QEMU_WASM64_I128_PAIR_OPS=ld|st|1` enables only pair-safe direct ops.
- `QEMU_WASM64_I128_FULL_OPS=helper|helper-ld|helper-st` enables the wider
  development path where non-pair-safe i128 memops reach `qemu_ld2/qemu_st2`
  but the wasm64 backend calls the 128-bit MMU helper instead of weakening
  atomicity to two 64-bit direct accesses.
- The pair-safe gate accepts only memory operations that can legally be split
  into ordered 64-bit accesses: `MO_ATOM_NONE` and `MO_ATOM_IFALIGN_PAIR`,
  without byte-swap.
- `MO_ATOM_IFALIGN`, `MO_ATOM_SUBALIGN`, `MO_ATOM_WITHIN16`, and
  `MO_ATOM_WITHIN16_PAIR` still route away from the pair-safe direct path.
  Under the helper full gate they are source-routed to the 128-bit MMU helper.
  `MO_ATOM_IFALIGN`, `MO_ATOM_SUBALIGN`, scalar `MO_ATOM_WITHIN16`, and
  `MO_ATOM_WITHIN16_PAIR` now have executable required coverage under
  parallel TCG. `MO_ATOM_SUBALIGN` and scalar `MO_ATOM_WITHIN16` use forced-op
  probes until a natural target instruction source is added.
- Helper-routed softmmu TLB miss, page-crossing fault order, and PL011 MMIO
  fallback now have executable required browser coverage. The i128 plugin
  callback value contract is covered by the required source-equivalence guard.
- wasm64 helpers use `tci_tb_ptr` for `GETPC()` on `__wasm64__`, avoiding the
  removed Emscripten return-address converter path.

## Goal

Make wasm64 able to run every normal QEMU i128 memory lowering path without
semantic holes in alignment handling, atomicity, byte order, helper fallback,
fault precision, plugin callbacks, and softmmu/MMIO behavior.

The end state is now reached for the tracked browser matrix:
`TCG_TARGET_HAS_qemu_ldst_i128=1` is enabled after the required full-i128 matrix
passes.

## Non-goals for the first implementation step

- Do not replace helper-routed non-pair-safe memops with direct 64-bit pairs.
- Do not treat the pair-safe gate as proof of 16-byte atomicity.
- Do not add direct handling for an atomicity class before a test exists that
  distinguishes it from ordered pair behavior.

## Phase 1: guards and inventory

1. Add an explicit wasm64 full-i128 predicate separate from
   `TCG_TARGET_HAS_qemu_ldst_i128_pair`. Completed by
   `TCG_TARGET_HAS_qemu_ldst_i128_full`.
2. Keep the development predicate controlled by a clearly named runtime or
   compile-time gate. Completed by parsing `QEMU_WASM64_I128_FULL_OPS` while
   permitting only the explicit pair-safe/helper probe modes.
3. Add a matrix/list mode that enumerates every i128 memop class the backend
   will need to handle:
   `MO_ATOM_NONE`, `MO_ATOM_IFALIGN_PAIR`, `MO_ATOM_IFALIGN`,
   `MO_ATOM_SUBALIGN`, `MO_ATOM_WITHIN16`, `MO_ATOM_WITHIN16_PAIR`, byte-swap,
   softmmu TLB miss, page crossing, MMIO, and plugin callback cases. Completed
   by `run-full-i128-memory-matrix.sh --list`.
4. Add source-level assertions or checks that normal full-i128 lowering remains
   intentionally enabled only after the backend helper fallback and matrix are
   present. Completed by checking `TCG_TARGET_HAS_qemu_ldst_i128=1`, the
   backend fallback markers, and wasm64 `GETPC()` source handling.

Acceptance:

- `check-full-i128-readiness.sh` passes.
- `check-direct-op-backlog.sh` passes.
- `run-full-i128-memory-matrix.sh --list` still describes the full matrix.
- Browser smoke behavior is covered by the required matrix.

## Phase 2: slow path and fault model

Status: full-gate `qemu_ld2/qemu_st2` routing implemented for the selected
load/store directions, with direct output only for pair-safe memops and 128-bit
MMU helper fallback for non-pair-safe memops.

`QEMU_WASM64_I128_FULL_OPS=pair-safe-ld|pair-safe-st|pair-safe` routes the
selected load/store directions through wasm64 `qemu_ld2/qemu_st2`. The backend
then emits direct 64-bit pairs only for the already-proven `MO_ATOM_NONE` /
`MO_ATOM_IFALIGN_PAIR` subset; stronger atomicity classes call the 128-bit MMU
helper. The full gate strips `MO_BSWAP` before emitting `qemu_ld2/qemu_st2` and
applies the normal lane swap plus `bswap64` sequence around the op.

`QEMU_WASM64_I128_FULL_OPS=helper-ld|helper-st|helper` is retained as an alias
for the same selected-direction helper-capable path. The helper fallback keeps
full atomicity, MMIO, TLB miss, and page-crossing semantics on the existing
QEMU helper path instead of approximating them in direct wasm. Normal lowering
now reaches this backend classification via `TCG_TARGET_HAS_qemu_ldst_i128=1`.

Validation checkpoint:

- AArch64 initramfs smoke with `QEMU_WASM64_I128_FULL_OPS=pair-safe` reached
  `/ #` in 12.052 seconds.
- Existing i128 markers passed: pair edge, fault order, exclusive, ASIMD Q,
  and microtests.
- Op-stats confirmed `qemu_ld2 gen=26 wasm_exec=736` and
  `qemu_st2 gen=48 wasm_exec=736`.
- `run-full-i128-memory-matrix.sh --required` now executes the three broad
  target-enabled pair-safe smoke modes, the AArch64 LSE2 `WITHIN16_PAIR` smoke, the
  s390x/ppc64 byte-swap self-check probes, the AArch64 helper-fault smoke
  entries for softmmu TLB miss plus first/second page-crossing faults, the
  AArch64 baremetal PL011 MMIO fallback probe, and the i128 plugin callback
  source-equivalence guard. It checks the expected `qemu_ld2/qemu_st2`
  postconditions where browser execution is involved.
- Retained summary after enabling `TCG_TARGET_HAS_qemu_ldst_i128=1`:
  `/home/kokoa/src/artifacts-full-i128-target-enabled-required-20260430-r3/full-i128-memory-summary.tsv`.
- `check-full-i128-source-guards.sh` keeps the full gate limited to explicit
  pair-safe/helper modes, verifies that enabled directions do not fall back to
  the generic `gen_helper_ld_i128` path, and checks that the wasm64 backend has
  128-bit MMU helper fallback markers and op-stats accounting for
  non-pair-safe `qemu_ld2/qemu_st2`.
- Emscripten 4.0.23 removed `USE_OFFSET_CONVERTER`, so the browser link
  configs no longer use that flag. The wasm64 i128 helper fallback passes an
  explicit generated-code return address to `helper_ld16_mmu` /
  `helper_st16_mmu`; generic helpers use `tci_tb_ptr` for wasm64 `GETPC()`.

The direct `qemu_ld2/qemu_st2` emitter must not be used as the general i128
lowering target for memops whose semantics require more than pair-safe
64-bit accesses.  The current implementation preserves those cases by using
the existing 128-bit MMU helper. Browser execution now proves the TLB miss,
page-crossing fault-order, and MMIO fallback portions:

- AArch64 initramfs helper-fault smoke covers TLB miss and first/second
  page-crossing fault ordering.
- AArch64 baremetal PL011 `ldp/stp` covers memory-region dispatch through the
  128-bit MMIO helper fallback and requires `[wasm64-i128-mmio]` load/store
  trace markers.
- `plugin-callbacks` covers the i128 callback value contract at source level:
  `plugin_gen_mem_callbacks_i128()` stores low/high lanes into `CPUState`, the
  public plugin API exposes `QEMU_PLUGIN_MEM_VALUE_U128`, and the plugin memory
  test compares the 16-byte region-summary image for both endian orders.
  Current browser packs keep `CONFIG_PLUGIN` disabled because QEMU plugins are
  shared-library loaded.

Acceptance:

- Forced-op TB selftests or guest probes cover helper-routed `qemu_ld2/qemu_st2`
  for `MO_ATOM_IFALIGN` load/store, TLB miss, first-half fault, and second-half
  fault for both load and store, and MMIO fallback via a device-dispatch guest
  probe.
- Source-equivalence guard covers i128 plugin callback low/high value
  publication and test-side U128 byte-image handling.
- AArch64 initramfs i128 fault-order markers still pass.
- `TCG_TARGET_HAS_qemu_ldst_i128=1` remains enabled.

## Phase 3: atomicity classes

Implement only the atomicity classes whose semantics can be demonstrated:

- `MO_ATOM_NONE`: ordered pair behavior.
- `MO_ATOM_IFALIGN_PAIR`: pair atomicity when the access is aligned enough for
  two independent 64-bit atomic accesses.
- `MO_ATOM_IFALIGN`: guest-proven by the s390x `LPQ/STPQ` parallel probe.
  s390x lowers these instructions as `MO_BE | MO_128`, whose default
  atomicity is `MO_ATOM_IFALIGN`. The matrix runs that guest with `-smp 2`,
  `tcg,thread=multi`, and forced wasm TB instantiation so QEMU does not reduce
  the atomicity to `MO_ATOM_NONE`.
- `MO_ATOM_SUBALIGN`: helper-routed coverage is proven by an AArch64 parallel
  forced-op probe with `QEMU_WASM64_I128_FORCE_ATOM=subalign`, which captures
  `memop=0x864` and verifies the baremetal lane/order self-check.
- `MO_ATOM_WITHIN16` and `MO_ATOM_WITHIN16_PAIR`: source-routed to helper under
  helper full gate. `MO_ATOM_WITHIN16_PAIR` is guest-proven by an AArch64
  baremetal `-cpu max -smp 2` LSE2 probe that captures `memop=0x664` with
  limited i128 trace output. Scalar `MO_ATOM_WITHIN16` is covered by the same
  parallel baremetal guest under `QEMU_WASM64_I128_FORCE_ATOM=within16`, which
  captures `memop=0x464`.
- Natural-source audit: `check-full-i128-natural-atom-sources.sh` is part of
  readiness. It guards the natural IFALIGN and WITHIN16_PAIR sources, rejects
  unexpected natural 128-bit SUBALIGN candidates, and documents scalar
  WITHIN16 as forced-only. The AArch64 `ldxp/stxp` baremetal self-check is kept
  as an executable audit probe, but it does not currently expose a standalone
  scalar `memop=0x4xx` `qemu_ld2/st2` trace.

Acceptance:

- Each class has a guest probe or forced-op test that fails under the wrong
  implementation.
- No class is routed to direct wasm64 output merely because a weaker class
  passed.

## Phase 4: byte-swap and endian handling

Status: source path implemented for the full gate; s390x/ppc64 softmmu guest
assets, target browser packs, and no-prompt browser probes now prove
guest-level TCG op generation and lane/order self-verification for
byte-swapped i128 load/store.

The pair-safe runtime gate still rejects byte-swap.  The full gate handles
byte-swapped i128 load/store by stripping `MO_BSWAP` before `qemu_ld2/qemu_st2`,
swapping high/low lanes, and applying `bswap64` to each lane.

Guest asset checkpoint:

- `mk-s390x-i128-bswap-probe.sh` emits a raw softmmu image that loops over
  `LPQ/STPQ`, which lower to `MO_BE|MO_128`. It verifies the stored byte image
  with scalar `CLC` compares before staying in the pass loop. The module runs
  this raw image as the s390 IPL firmware.
- `mk-ppc64-i128-bswap-probe.sh` emits a raw softmmu image that loops over
  `LQ/STQ`, whose default big-endian ppc64 memop becomes byte-swapped i128 on
  the wasm64 browser host. It verifies the stored high/low 64-bit lanes with
  scalar `LD/CMPD` compares before staying in the pass loop. The module uses
  `-machine none` and places the raw image at the ppc64 exception vector used
  by this minimal probe.
- `run-i128-softmmu-probe.sh` is the intended browser harness because these
  tiny guests are TCG op probes, not prompt-producing Linux guests.

Validation checkpoint:

- Source compile passed for `tcg_tcg-op-ldst.c.o` with Docker Emscripten
  4.0.23.
- `check-full-i128-source-guards.sh` verifies that the source-ready path strips
  `MO_BSWAP` before direct pair emission and applies `bswap64` to both lanes.
- The required full-gate pair-safe browser matrix still passed after the source
  path was added:
  `/home/kokoa/src/artifacts-full-i128-memory-bswap-source-latest/full-i128-memory-summary.tsv`.
- s390x/ppc64 raw guest assets now assemble locally with cross binutils.
- `qemu-system-s390x.js` and `qemu-system-ppc64.js` were built with Docker
  Emscripten 4.0.23 from a combined `s390x-softmmu,ppc64-softmmu` build.
- Browser probes confirmed `qemu_ld2_i128`, `qemu_st2_i128`, and the adjacent
  `bswap64_i64` lane handling in the generated TCG op dump:
  `/home/kokoa/src/artifacts-s390x-i128-bswap-selfverify` and
  `/home/kokoa/src/artifacts-ppc64-i128-bswap-selfverify`.
- The browser probes reject the target-specific fail-loop PC, so a lane/order
  mismatch in the guest self-check fails the harness instead of merely
  producing i128 ops.
- The required full-i128 matrix now includes `byteswap-s390x` and
  `byteswap-ppc64`.

Acceptance:

- Load byte-swap tests verify both lane order and per-lane byte reversal.
- Store byte-swap tests verify the exact memory image.
- Mixed endian cases stay correct across helper and direct paths.

## Phase 5: enablement decision

Status: complete for the tracked browser matrix.

1. Experimental full-i128 gate entries were added for pair-safe and helper
   routes.
2. Op stats and prompt time were compared against the pair-safe and helper
   baselines.
3. `TCG_TARGET_HAS_qemu_ldst_i128` was set to `1` for wasm64, with helper
   fallback preserving non-pair-safe semantics.

Final acceptance:

- Required browser smoke matrix passes under the broad target-enabled path.
- Required full-i128 matrix passes:
  `/home/kokoa/src/artifacts-full-i128-target-enabled-required-20260430-r3/full-i128-memory-summary.tsv`.
- >4GiB Memory64 QEMU probe and 5-15 minute soak coverage remain separate
  whole-system regression gates, not blockers for the i128 semantic enablement.

## Completed coding path

- Added the full-i128 predicate/gate and matrix scaffold.
- Added helper fallback for non-pair-safe `qemu_ld2/qemu_st2` output.
- Added required coverage for atomicity classes, byte-swap, TLB miss, page
  crossing, MMIO fallback, and plugin callback value publication.
- Enabled normal i128 lowering through `TCG_TARGET_HAS_qemu_ldst_i128=1`.
