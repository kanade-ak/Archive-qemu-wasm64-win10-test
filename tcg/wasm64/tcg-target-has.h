/* SPDX-License-Identifier: MIT */
#ifndef TCG_TARGET_HAS_H
#define TCG_TARGET_HAS_H

#define TCG_TARGET_HAS_tst 0
#define TCG_TARGET_HAS_extr_i64_i32 0
#define TCG_TARGET_HAS_qemu_ldst_i128 1
/*
 * The backend emits qemu_ld2/qemu_st2 for normal i128 lowering.  Pair-safe
 * memops use ordered 64-bit direct accesses; stronger atomicity, fault, and
 * MMIO cases are routed to the 128-bit MMU helper by the wasm64 output path.
 */
#define TCG_TARGET_HAS_qemu_ldst_i128_pair 1
/*
 * Historical development predicate for the full i128 memory semantics matrix.
 * It remains defined so the browser validation scripts can keep exercising the
 * same named entries, but normal lowering no longer depends on this opt-in.
 */
#define TCG_TARGET_HAS_qemu_ldst_i128_full 1

#define TCG_TARGET_extract_valid(type, ofs, len) \
    ((len) > 0 && \
     (ofs) + (len) <= ((type) == TCG_TYPE_I32 ? 32 : 64))
#define TCG_TARGET_sextract_valid(type, ofs, len) \
    ((ofs == 0) && ((len == 8) || (len == 16) || (len == 32)))
#define TCG_TARGET_deposit_valid(type, ofs, len) \
    ((len) > 0 && (len) < 64 && \
     (ofs) + (len) <= ((type) == TCG_TYPE_I32 ? 32 : 64))

#endif
