/* SPDX-License-Identifier: MIT */
/*
 * Define Wasm target-specific operand constraints.
 *
 * Based on tci/tcg-target-con-str.h
 *
 * Copyright (c) 2021 Linaro
 */

/*
 * Define constraint letters for register sets:
 * REGS(letter, register_mask)
 */
REGS('r', MAKE_64BIT_MASK(0, TCG_TARGET_NB_REGS))

/*
 * Define constraint letters for constants:
 * CONST(letter, TCG_CT_CONST_* bit set)
 */
CONST('Z', TCG_CT_CONST_ZERO)
