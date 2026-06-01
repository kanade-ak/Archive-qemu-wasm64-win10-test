/* SPDX-License-Identifier: MIT */
/*
 * Based on tci/tcg-target-opc.h.inc
 *
 * These opcodes for use between the tci generator and interpreter.
 */
DEF(tci_movi, 1, 0, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_movl, 1, 0, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_setcarry, 0, 0, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_setcond32, 1, 2, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_movcond32, 1, 2, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_addco32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_addci32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_addcio32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_subbo32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_subbi32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_subbio32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_divs32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_divu32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_rems32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_remu32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_clz32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_ctz32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_ctpop32, 1, 1, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_rotl32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_rotr32, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_extract2_i32, 1, 2, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_qemu_ld_rrr, 1, 2, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_qemu_st_rrr, 0, 3, 0, TCG_OPF_NOT_PRESENT)
DEF(tci_qemu_ld_rrrs, 1, 2, 1, TCG_OPF_NOT_PRESENT)
DEF(tci_qemu_st_rrrs, 0, 3, 1, TCG_OPF_NOT_PRESENT)
