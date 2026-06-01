/* SPDX-License-Identifier: MIT */
/*
 * Tiny Code Generator for QEMU
 *
 * Copyright (c) 2009, 2011 Stefan Weil
 * Copyright (c) 2018 SiFive, Inc
 * Copyright (c) 2008-2009 Arnaud Patard <arnaud.patard@rtp-net.org>
 * Copyright (c) 2009 Aurelien Jarno <aurelien@aurel32.net>
 * Copyright (c) 2008 Fabrice Bellard
 *
 * Based on tci/tcg-target.c.inc and riscv/tcg-target.c.inc
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "qemu/queue.h"
#include "../wasm64.h"

/* This is included to get the number of threads via tcg_max_ctxs. */
#include "../tcg-internal.h"

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
void browser_tcg_auto_short_pc_note_load_first_mixed(vaddr pc);
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten/em_js.h>

EM_JS(int32_t, tcg_wasm64_target_js_int_env, (const char *name), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env[UTF8ToString(pn(name))];
    if (raw === undefined || raw === null || String(raw).length === 0) {
        return -1;
    }
    const value = Number(raw);
    if (!Number.isFinite(value) || value < 0) {
        return -1;
    }
    return Math.min(value, 0x7fffffff) | 0;
});

EM_JS(int, tcg_wasm64_target_js_string_env,
      (const char *name, char *out, int out_size), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env[UTF8ToString(pn(name))];
    if (raw === undefined || raw === null || out_size <= 0) {
        return 0;
    }
    const text = String(raw);
    stringToUTF8(text, pn(out), Number(out_size) | 0);
    return text.length;
});
#else
static int32_t tcg_wasm64_target_js_int_env(const char *name)
{
    return -1;
}

static int tcg_wasm64_target_js_string_env(const char *name, char *out,
                                           int out_size)
{
    (void)name;
    (void)out;
    (void)out_size;
    return 0;
}
#endif

/* Used for function call generation. */
#define TCG_TARGET_CALL_STACK_OFFSET 0
#define TCG_TARGET_STACK_ALIGN       8
#define TCG_TARGET_CALL_ARG_I32      TCG_CALL_ARG_NORMAL
#define TCG_TARGET_CALL_ARG_I64      TCG_CALL_ARG_NORMAL
#define TCG_TARGET_CALL_ARG_I128     TCG_CALL_ARG_NORMAL
#define TCG_TARGET_CALL_RET_I128     TCG_CALL_RET_NORMAL

typedef uint32_t tcg_insn_unit_tci;

#define TCG_CT_CONST_ZERO 0x100

static const int tcg_target_reg_alloc_order[] = {
    TCG_REG_R2,
    TCG_REG_R3,
    TCG_REG_R4,
    TCG_REG_R5,
    TCG_REG_R6,
    TCG_REG_R7,
    TCG_REG_R8,
    TCG_REG_R9,
    TCG_REG_R10,
    TCG_REG_R11,
    TCG_REG_R12,
    TCG_REG_R13,
    TCG_REG_R14,
    TCG_REG_R15,
    /* 2 of these are call clobbered, so use them last. */
    TCG_REG_R1,
    TCG_REG_R0,
};

#ifdef CONFIG_DEBUG_TCG
static const char *const tcg_target_reg_names[TCG_TARGET_NB_REGS] = {
    "r00",
    "r01",
    "r02",
    "r03",
    "r04",
    "r05",
    "r06",
    "r07",
    "r08",
    "r09",
    "r10",
    "r11",
    "r12",
    "r13",
    "r14",
    "r15",
};
#endif

/* No call arguments via registers.  All will be stored on the "stack". */
static const int tcg_target_call_iarg_regs[] = { };

#define WASM64_TB_OP_TRACE_MAX 512
#define WASM64_TB_OP_ARG_TRACE_ARG_MAX 6

enum Wasm64OpArgTraceFormat {
    WASM64_OP_ARG_TRACE_UNKNOWN,
    WASM64_OP_ARG_TRACE_L,
    WASM64_OP_ARG_TRACE_P,
    WASM64_OP_ARG_TRACE_R,
    WASM64_OP_ARG_TRACE_V,
    WASM64_OP_ARG_TRACE_RI,
    WASM64_OP_ARG_TRACE_RL,
    WASM64_OP_ARG_TRACE_RR,
    WASM64_OP_ARG_TRACE_RRM,
    WASM64_OP_ARG_TRACE_RRR,
    WASM64_OP_ARG_TRACE_RRRR,
    WASM64_OP_ARG_TRACE_RRRS,
    WASM64_OP_ARG_TRACE_RRS,
    WASM64_OP_ARG_TRACE_RRBB,
    WASM64_OP_ARG_TRACE_RRRB,
    WASM64_OP_ARG_TRACE_RRRBB,
    WASM64_OP_ARG_TRACE_RRRC,
    WASM64_OP_ARG_TRACE_RRRRRC,
    WASM64_OP_ARG_TRACE_CALL,
};

#define WASM64_OP_ARG_CALL_HELPER 0
#define WASM64_OP_ARG_CALL_INLINE_XMM 1
#define WASM64_OP_ARG_CALL_INLINE_GVEC_NO_FALLBACK 2
#define WASM64_OP_ARG_CALL_INLINE_GVEC_FALLBACK 3

static TCGReg tcg_target_call_oarg_reg(TCGCallReturnKind kind, int slot)
{
    tcg_debug_assert(kind == TCG_CALL_RET_NORMAL);
    tcg_debug_assert(slot >= 0 && slot < 128 / TCG_TARGET_REG_BITS);
    return TCG_REG_R0 + slot;
}

static TCGConstraintSetIndex
tcg_target_op_def(TCGOpcode op, TCGType type, unsigned flags)
{
    return C_NotImplemented;
}

/* Test if a constant matches the constraint. */
static bool tcg_target_const_match(int64_t val, int ct,
                                   TCGType type, TCGCond cond, int vece)
{
    if ((ct & TCG_CT_CONST_ZERO) && val == 0) {
        return true;
    }
    return ct & TCG_CT_CONST;
}

static void tcg_out_nop_fill(tcg_insn_unit *p, int count)
{
    memset(p, 0, sizeof(*p) * count);
}

static __thread uint32_t wasm64_current_tb_op_count[NB_OPS];
static __thread uint8_t wasm64_current_tb_op_trace[WASM64_TB_OP_TRACE_MAX];
static __thread uint16_t wasm64_current_tb_op_trace_len;
static __thread uint8_t wasm64_current_tb_op_trace_truncated;
static __thread bool wasm64_current_tb_op_trace_active;
static __thread uint8_t
    wasm64_current_tb_op_arg_trace_format[WASM64_TB_OP_TRACE_MAX];
static __thread uint8_t
    wasm64_current_tb_op_arg_trace_argc[WASM64_TB_OP_TRACE_MAX];
static __thread uint64_t
    wasm64_current_tb_op_arg_trace_args[WASM64_TB_OP_TRACE_MAX]
                                        [WASM64_TB_OP_ARG_TRACE_ARG_MAX];
static __thread uint16_t wasm64_current_tb_op_arg_trace_len;
static __thread uint8_t wasm64_current_tb_op_arg_trace_truncated;
static __thread bool wasm64_current_tb_op_arg_trace_active;
static __thread uint16_t wasm64_current_tb_qemu_ld_count;
static __thread uint16_t wasm64_current_tb_qemu_st_count;
static __thread uint16_t wasm64_current_tb_qemu_ld_size_mask;
static __thread uint16_t wasm64_current_tb_qemu_st_size_mask;
static __thread uint8_t wasm64_current_tb_qemu_ldst_sig_len;
static __thread uint8_t wasm64_current_tb_qemu_ldst_sig_truncated;
static __thread uint64_t
    wasm64_current_tb_qemu_ldst_sig[WASM64_QEMU_LDST_SIG_MAX];
static __thread uint8_t wasm64_current_tb_qemu_ldst_stat_next_ordinal;
static __thread bool wasm64_current_tb_has_call;
static __thread uint8_t wasm64_exact_preprobe_ld2_ordinal;
static __thread uint8_t wasm64_exact_preprobe_st2_ordinal;
static __thread uint8_t wasm64_exact_preprobe_compare_ld2_ordinal;
static __thread uint8_t wasm64_exact_preprobe_compare_st2_ordinal;
static __thread bool wasm64_current_tb_target_workunit_gate_open;
static int wasm64_current_tb_shape_tracking_enabled = -1;
static int wasm64_current_tb_helper_boundary_tracking_enabled = -1;
static int wasm64_current_tb_op_trace_tracking_enabled = -1;
static int wasm64_current_tb_op_arg_trace_tracking_enabled = -1;
static int wasm64_helper_import_names_enabled = -1;
static int wasm64_codegen_auto_short_load_first_mixed_enabled = -1;

static bool wasm64_target_env_flag(const char *name)
{
    const char *env;
    int32_t js_value = tcg_wasm64_target_js_int_env(name);

    if (js_value >= 0) {
        return js_value != 0;
    }

    env = getenv(name);
    return env && *env && strcmp(env, "0") != 0;
}

static bool wasm64_current_tb_shape_tracking(void)
{
    if (wasm64_current_tb_shape_tracking_enabled < 0) {
        wasm64_current_tb_shape_tracking_enabled =
            wasm64_target_env_flag("QEMU_WASM64_QEMU_LDST_PC_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB");
    }
    return wasm64_current_tb_shape_tracking_enabled;
}

static bool wasm64_current_tb_helper_boundary_tracking(void)
{
    if (wasm64_current_tb_helper_boundary_tracking_enabled < 0) {
        wasm64_current_tb_helper_boundary_tracking_enabled =
            tcg_wasm64_op_stats_enabled() ||
            wasm64_target_env_flag("QEMU_WASM64_TRACE_RUNTIME") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_EXEC") ||
            wasm64_target_env_flag("QEMU_WASM64_FORCE_HELPER_WASM") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB");
    }
    return wasm64_current_tb_helper_boundary_tracking_enabled;
}

static bool wasm64_current_tb_op_trace_tracking(void)
{
    if (wasm64_current_tb_op_trace_tracking_enabled < 0) {
        wasm64_current_tb_op_trace_tracking_enabled =
            wasm64_target_env_flag("QEMU_WASM64_QEMU_LDST_PC_OP_TRACE");
    }
    return wasm64_current_tb_op_trace_tracking_enabled;
}

static bool wasm64_current_tb_op_arg_trace_tracking(void)
{
    if (wasm64_current_tb_op_arg_trace_tracking_enabled < 0) {
        wasm64_current_tb_op_arg_trace_tracking_enabled =
            wasm64_target_env_flag("QEMU_WASM64_QEMU_LDST_PC_OP_ARG_TRACE");
    }
    return wasm64_current_tb_op_arg_trace_tracking_enabled;
}

static bool wasm64_helper_import_names_enabled_for_codegen(void)
{
    if (wasm64_helper_import_names_enabled < 0) {
        wasm64_helper_import_names_enabled =
            wasm64_target_env_flag("QEMU_WASM64_HELPER_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TRANSLATION_UNIT_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TRACE_RUNTIME") ||
            wasm64_target_env_flag("QEMU_WASM64_TRACE_RUNTIME_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TRACE_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TRACE_COMPILE_MISSING") ||
            wasm64_target_env_flag("QEMU_WASM64_QEMU_LDST_PC_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_EXEC") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_BUILD_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_PLAN_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_CANDIDATE_STATS") ||
            wasm64_target_env_flag("QEMU_WASM64_SUPERBLOCK_HELPER_TRACE") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_AUTO_SHORT_LOAD_FIRST_MIXED") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_BOUNDARY_TRACE") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_CSTATS") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_CONTROL") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB") ||
            wasm64_target_env_flag("QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS");
    }
    return wasm64_helper_import_names_enabled;
}

static bool wasm64_codegen_auto_short_load_first_mixed(void)
{
    if (wasm64_codegen_auto_short_load_first_mixed_enabled < 0) {
        wasm64_codegen_auto_short_load_first_mixed_enabled =
            wasm64_target_env_flag(
                "QEMU_WASM64_TCG_AUTO_SHORT_LOAD_FIRST_MIXED");
    }
    return wasm64_codegen_auto_short_load_first_mixed_enabled;
}

static void tcg_wasm64_record_out_op(TCGOpcode op)
{
    if (op == INDEX_op_call && wasm64_current_tb_helper_boundary_tracking()) {
        wasm64_current_tb_has_call = true;
    }
    if (wasm64_current_tb_op_trace_active) {
        if (wasm64_current_tb_op_trace_len < WASM64_TB_OP_TRACE_MAX) {
            wasm64_current_tb_op_trace[
                wasm64_current_tb_op_trace_len++] = op;
        } else {
            wasm64_current_tb_op_trace_truncated = 1;
        }
    }
    if (wasm64_current_tb_op_arg_trace_active) {
        uint16_t n = wasm64_current_tb_op_arg_trace_len;

        if (n < WASM64_TB_OP_TRACE_MAX) {
            wasm64_current_tb_op_arg_trace_format[n] =
                WASM64_OP_ARG_TRACE_UNKNOWN;
            wasm64_current_tb_op_arg_trace_argc[n] = 0;
            memset(wasm64_current_tb_op_arg_trace_args[n], 0,
                   sizeof(wasm64_current_tb_op_arg_trace_args[n]));
            wasm64_current_tb_op_arg_trace_len = n + 1;
        } else {
            wasm64_current_tb_op_arg_trace_truncated = 1;
        }
    }
    if (tcg_wasm64_op_stats_enabled()) {
        wasm64_current_tb_op_count[op]++;
        tcg_wasm64_op_stats_gen(op);
    }
}

static void tcg_wasm64_record_last_out_op_args(
    enum Wasm64OpArgTraceFormat format, uint8_t argc,
    uint64_t a0, uint64_t a1, uint64_t a2,
    uint64_t a3, uint64_t a4, uint64_t a5)
{
    uint16_t n;
    uint64_t args[WASM64_TB_OP_ARG_TRACE_ARG_MAX] = {
        a0, a1, a2, a3, a4, a5,
    };

    if (!wasm64_current_tb_op_arg_trace_active ||
        wasm64_current_tb_op_arg_trace_len == 0) {
        return;
    }

    n = wasm64_current_tb_op_arg_trace_len - 1;
    wasm64_current_tb_op_arg_trace_format[n] = format;
    if (argc > WASM64_TB_OP_ARG_TRACE_ARG_MAX) {
        argc = WASM64_TB_OP_ARG_TRACE_ARG_MAX;
        wasm64_current_tb_op_arg_trace_truncated = 1;
    }
    wasm64_current_tb_op_arg_trace_argc[n] = argc;
    memset(wasm64_current_tb_op_arg_trace_args[n], 0,
           sizeof(wasm64_current_tb_op_arg_trace_args[n]));
    memcpy(wasm64_current_tb_op_arg_trace_args[n], args,
           argc * sizeof(args[0]));
}

static void tcg_wasm64_record_last_out_op_call(uint64_t func_idx,
                                               const char *name,
                                               uint64_t mode)
{
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_CALL, 3, func_idx, (uintptr_t)name, mode,
        0, 0, 0);
}

static void wasm64_current_tb_note_qemu_ldst(bool is_ld, MemOp mop,
                                             TCGReg addr_reg,
                                             uint32_t addr_offset,
                                             int aux_reg)
{
    uint16_t bit = 1u << (mop & MO_SIZE);

    if (is_ld) {
        if (wasm64_current_tb_qemu_ld_count < UINT16_MAX) {
            wasm64_current_tb_qemu_ld_count++;
        }
        wasm64_current_tb_qemu_ld_size_mask |= bit;
    } else {
        if (wasm64_current_tb_qemu_st_count < UINT16_MAX) {
            wasm64_current_tb_qemu_st_count++;
        }
        wasm64_current_tb_qemu_st_size_mask |= bit;
    }

    if (wasm64_current_tb_qemu_ldst_sig_len < WASM64_QEMU_LDST_SIG_MAX) {
        uint64_t sig = (uint64_t)(is_ld ? 1 : 2) |
            ((uint64_t)(mop & 0xff) << 8) |
            ((uint64_t)(addr_reg & 0xff) << 16) |
            ((uint64_t)(aux_reg & 0xff) << 24) |
            ((uint64_t)addr_offset << 32);

        wasm64_current_tb_qemu_ldst_sig[
            wasm64_current_tb_qemu_ldst_sig_len++] = sig;
    } else {
        wasm64_current_tb_qemu_ldst_sig_truncated = 1;
    }
}

static bool patch_reloc(tcg_insn_unit *code_ptr, int type,
                        intptr_t value, intptr_t addend)
{
    intptr_t diff = value - (intptr_t)(code_ptr + 4);

    tcg_debug_assert(addend == 0);
    tcg_debug_assert(type == 20);

    if (diff == sextract32(diff, 0, type)) {
        tcg_patch32(code_ptr,
                    deposit32(*(uint32_t *)code_ptr, 32 - type, type, diff));
        return true;
    }
    return false;
}

/* converts a TCG register to a wasm variable index */
static const uint8_t tcg_target_reg_index[TCG_TARGET_NB_REGS] = {
    0,  /* TCG_REG_R0 */
    1,  /* TCG_REG_R1 */
    2,  /* TCG_REG_R2 */
    3,  /* TCG_REG_R3 */
    4,  /* TCG_REG_R4 */
    5,  /* TCG_REG_R5 */
    6,  /* TCG_REG_R6 */
    7,  /* TCG_REG_R7 */
    8,  /* TCG_REG_R8 */
    9,  /* TCG_REG_R9 */
    10, /* TCG_REG_R10 */
    11, /* TCG_REG_R11 */
    12, /* TCG_REG_R12 */
    13, /* TCG_REG_R13 */
    14, /* TCG_REG_R14 */
    15, /* TCG_REG_R15 */
};

#define REG_IDX(r) tcg_target_reg_index[r]

/* Global variable used for storing the current block index */
#define BLOCK_IDX 16

/* Local variable pointing to WasmContext */
#define CTX_IDX 0

/* Temporary local variables */
#define TMP32_LOCAL_0_IDX 1
#define TMP64_LOCAL_0_IDX 2
#define TMP64_LOCAL_1_IDX 3
#define TMP64_LOCAL_2_IDX 4
#define TMP64_LOCAL_3_IDX 5
#define CARRY_LOCAL_IDX 6

/* Reserved locals for the target-PC exact-template preprobe scaffold. */
#define EXACT_PREPROBE_RAX_HOST_LOCAL_IDX 7
#define EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX 8
#define EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX 9
#define EXACT_PREPROBE_ENTRY_LOCAL_IDX 10
#define EXACT_PREPROBE_ADDR_LOCAL_IDX 11
#define EXACT_PREPROBE_ALLHIT_LOCAL_IDX EXACT_PREPROBE_ADDR_LOCAL_IDX

/* Optional v128 locals for the target-PC local clone body. */
#define TARGET_WORKUNIT_V128_0_IDX 12
#define TARGET_WORKUNIT_V128_1_IDX 13
#define TARGET_WORKUNIT_V128_2_IDX 14
#define TARGET_WORKUNIT_V128_3_IDX 15
#define TARGET_WORKUNIT_V128_4_IDX 16
#define TARGET_WORKUNIT_V128_5_IDX 17
#define TARGET_WORKUNIT_V128_CONST_560_IDX 18
#define TARGET_WORKUNIT_V128_CONST_5E0_IDX 19
#define TARGET_WORKUNIT_V128_CONST_5A0_IDX 20
#define TARGET_WORKUNIT_V128_CONST_620_IDX 21

QEMU_BUILD_BUG_ON(TMP32_LOCAL_0_IDX != 1);
QEMU_BUILD_BUG_ON(TMP64_LOCAL_0_IDX != 2);
QEMU_BUILD_BUG_ON(TMP64_LOCAL_1_IDX != 3);
QEMU_BUILD_BUG_ON(TMP64_LOCAL_2_IDX != 4);
QEMU_BUILD_BUG_ON(TMP64_LOCAL_3_IDX != 5);
QEMU_BUILD_BUG_ON(CARRY_LOCAL_IDX != 6);
QEMU_BUILD_BUG_ON(EXACT_PREPROBE_RAX_HOST_LOCAL_IDX != 7);
QEMU_BUILD_BUG_ON(EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX != 8);
QEMU_BUILD_BUG_ON(EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX != 9);
QEMU_BUILD_BUG_ON(EXACT_PREPROBE_ENTRY_LOCAL_IDX != 10);
QEMU_BUILD_BUG_ON(EXACT_PREPROBE_ADDR_LOCAL_IDX != 11);
QEMU_BUILD_BUG_ON(TARGET_WORKUNIT_V128_0_IDX != 12);
QEMU_BUILD_BUG_ON(TARGET_WORKUNIT_V128_5_IDX != 17);
QEMU_BUILD_BUG_ON(TARGET_WORKUNIT_V128_CONST_620_IDX != 21);

/* Function index */
#define CHECK_UNWINDING_IDX 0 /* A function to check the Asyncify status */
#define HELPER_IDX_START 1 /* The first index of helper functions */

#define PTR_TYPE 0x7e

typedef enum {
    OPC_UNREACHABLE = 0x00,
    OPC_LOOP = 0x03,
    OPC_IF = 0x04,
    OPC_ELSE = 0x05,
    OPC_END = 0x0b,
    OPC_BR = 0x0c,
    OPC_RETURN = 0x0f,
    OPC_CALL = 0x10,
    OPC_LOCAL_GET = 0x20,
    OPC_LOCAL_SET = 0x21,
    OPC_LOCAL_TEE = 0x22,
    OPC_GLOBAL_GET = 0x23,
    OPC_GLOBAL_SET = 0x24,

    OPC_I32_LOAD = 0x28,
    OPC_I64_LOAD = 0x29,
    OPC_I64_LOAD8_S = 0x30,
    OPC_I64_LOAD8_U = 0x31,
    OPC_I64_LOAD16_S = 0x32,
    OPC_I64_LOAD16_U = 0x33,
    OPC_I64_LOAD32_S = 0x34,
    OPC_I64_LOAD32_U = 0x35,
    OPC_I32_STORE = 0x36,
    OPC_I64_STORE = 0x37,
    OPC_I64_STORE8 = 0x3c,
    OPC_I64_STORE16 = 0x3d,
    OPC_I64_STORE32 = 0x3e,

    OPC_I32_CONST = 0x41,
    OPC_I64_CONST = 0x42,

    OPC_I32_EQZ = 0x45,
    OPC_I32_EQ = 0x46,
    OPC_I32_NE = 0x47,
    OPC_I32_LT_S = 0x48,
    OPC_I32_LT_U = 0x49,
    OPC_I32_GT_S = 0x4a,
    OPC_I32_GT_U = 0x4b,
    OPC_I32_LE_S = 0x4c,
    OPC_I32_LE_U = 0x4d,
    OPC_I32_GE_S = 0x4e,
    OPC_I32_GE_U = 0x4f,

    OPC_I64_EQZ = 0x50,
    OPC_I64_EQ = 0x51,
    OPC_I64_NE = 0x52,
    OPC_I64_LT_S = 0x53,
    OPC_I64_LT_U = 0x54,
    OPC_I64_GT_S = 0x55,
    OPC_I64_GT_U = 0x56,
    OPC_I64_LE_S = 0x57,
    OPC_I64_LE_U = 0x58,
    OPC_I64_GE_S = 0x59,
    OPC_I64_GE_U = 0x5a,

    OPC_I32_CLZ = 0x67,
    OPC_I32_CTZ = 0x68,
    OPC_I32_POPCNT = 0x69,
    OPC_I32_ADD = 0x6a,
    OPC_I32_SUB = 0x6b,
    OPC_I32_DIV_S = 0x6d,
    OPC_I32_DIV_U = 0x6e,
    OPC_I32_REM_S = 0x6f,
    OPC_I32_REM_U = 0x70,
    OPC_I32_AND = 0x71,
    OPC_I32_OR = 0x72,
    OPC_I32_XOR = 0x73,
    OPC_I32_SHL = 0x74,
    OPC_I32_SHR_S = 0x75,
    OPC_I32_SHR_U = 0x76,
    OPC_I32_ROTL = 0x77,
    OPC_I32_ROTR = 0x78,

    OPC_I64_CLZ = 0x79,
    OPC_I64_CTZ = 0x7a,
    OPC_I64_POPCNT = 0x7b,
    OPC_I64_ADD = 0x7c,
    OPC_I64_SUB = 0x7d,
    OPC_I64_MUL = 0x7e,
    OPC_I64_DIV_S = 0x7f,
    OPC_I64_DIV_U = 0x80,
    OPC_I64_REM_S = 0x81,
    OPC_I64_REM_U = 0x82,
    OPC_I64_AND = 0x83,
    OPC_I64_OR = 0x84,
    OPC_I64_XOR = 0x85,
    OPC_I64_SHL = 0x86,
    OPC_I64_SHR_S = 0x87,
    OPC_I64_SHR_U = 0x88,
    OPC_I64_ROTL = 0x89,
    OPC_I64_ROTR = 0x8a,

    OPC_I32_WRAP_I64 = 0xa7,
    OPC_I64_EXTEND_I32_S = 0xac,
    OPC_I64_EXTEND_I32_U = 0xad,
    OPC_I64_EXTEND8_S = 0xc2,
    OPC_I64_EXTEND16_S = 0xc3,
} WasmInsn;

typedef enum {
    BLOCK_NORET = 0x40,
    BLOCK_I64 = 0x7e,
    BLOCK_I32 = 0x7f,
} WasmBlockType;

typedef enum {
    SIMD_V128_LOAD = 0x00,
    SIMD_V128_STORE = 0x0b,
    SIMD_I8X16_SHUFFLE = 0x0d,
    SIMD_V128_OR = 0x50,
    SIMD_I8X16_NARROW_I16X8_U = 0x66,
    SIMD_I8X16_ADD_SAT_U = 0x70,
    SIMD_I16X8_SHR_U = 0x8d,
    SIMD_I16X8_ADD = 0x8e,
    SIMD_I16X8_SUB = 0x91,
    SIMD_I16X8_MUL = 0x95,
} WasmSimdInsn;

#define BUF_SIZE 1024
typedef struct LinkedBufEntry {
    uint8_t data[BUF_SIZE];
    uint32_t size;
    QSIMPLEQ_ENTRY(LinkedBufEntry) entry;
} LinkedBufEntry;

typedef QSIMPLEQ_HEAD(, LinkedBufEntry) LinkedBuf;

static void linked_buf_out8(LinkedBuf *linked_buf, uint8_t v)
{
    LinkedBufEntry *buf = QSIMPLEQ_LAST(linked_buf, LinkedBufEntry, entry);
    if (!buf || (buf->size == BUF_SIZE)) {
        LinkedBufEntry *e = tcg_malloc(sizeof(LinkedBufEntry));
        e->size = 0;
        QSIMPLEQ_INSERT_TAIL(linked_buf, e, entry);
        buf = e;
    }
    buf->data[buf->size++] = v;
}

static void linked_buf_out_leb128(LinkedBuf *p, uint64_t v)
{
    uint8_t b;
    do {
        b = v & 0x7f;
        v >>= 7;
        if (v != 0) {
            b |= 0x80;
        }
        linked_buf_out8(p, b);
    } while (v != 0);
}

static void linked_buf_out_sleb128(LinkedBuf *p, int64_t v)
{
    bool more = true;
    uint8_t b;
    while (more) {
        b = v & 0x7f;
        v >>= 7;
        if (((v == 0) && ((b & 0x40) == 0)) ||
            ((v == -1) && ((b & 0x40) != 0))) {
            more = false;
        } else {
            b |= 0x80;
        }
        linked_buf_out8(p, b);
    }
}

static int linked_buf_len(LinkedBuf *p)
{
    int total = 0;
    LinkedBufEntry *e;

    QSIMPLEQ_FOREACH(e, p, entry) {
        total += e->size;
    }
    return total;
}

static int linked_buf_write(LinkedBuf *p, void *dst)
{
    int total = 0;
    LinkedBufEntry *e;

    QSIMPLEQ_FOREACH(e, p, entry) {
        memcpy(dst, e->data, e->size);
        dst += e->size;
        total += e->size;
    }
    return total;
}

/*
 * wasm code is generataed in the dynamically allocated buffer which
 * are managed as a linked list.
 */
static __thread LinkedBuf sub_buf;

static void init_sub_buf(void)
{
    QSIMPLEQ_INIT(&sub_buf);
}
static int sub_buf_len(void)
{
    return linked_buf_len(&sub_buf);
}
static void tcg_wasm_out8(TCGContext *s, uint8_t v)
{
    linked_buf_out8(&sub_buf, v);
}
static void tcg_wasm_out_leb128(TCGContext *s, uint64_t v)
{
    linked_buf_out_leb128(&sub_buf, v);
}
static void tcg_wasm_out_sleb128(TCGContext *s, int64_t v)
{
    linked_buf_out_sleb128(&sub_buf, v);
}

static void tcg_wasm_out_op(TCGContext *s, WasmInsn opc)
{
    tcg_wasm_out8(s, opc);
}
static void tcg_wasm_out_op_simd(TCGContext *s, WasmSimdInsn opc)
{
    tcg_wasm_out8(s, 0xfd);
    tcg_wasm_out_leb128(s, opc);
}
static void tcg_wasm_out_op_simd_shuffle(TCGContext *s,
                                          const uint8_t lanes[16])
{
    tcg_wasm_out_op_simd(s, SIMD_I8X16_SHUFFLE);
    for (int i = 0; i < 16; i++) {
        tcg_wasm_out8(s, lanes[i]);
    }
}
static void tcg_wasm_out_op_idx(TCGContext *s, WasmInsn opc, uint32_t idx)
{
    tcg_wasm_out8(s, opc);
    tcg_wasm_out_leb128(s, idx);
}
static void tcg_wasm_out_op_block(TCGContext *s, WasmInsn opc, WasmBlockType t)
{
    tcg_wasm_out8(s, opc);
    tcg_wasm_out8(s, t);
}
static void tcg_wasm_out_op_const(TCGContext *s, WasmInsn opc, int64_t v)
{
    tcg_wasm_out8(s, opc);
    switch (opc) {
    case OPC_I32_CONST:
        tcg_wasm_out_sleb128(s, (int32_t)v);
        break;
    case OPC_I64_CONST:
        tcg_wasm_out_sleb128(s, v);
        break;
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_o1_i2(
    TCGContext *s, WasmInsn opc, TCGReg ret, TCGReg arg1, TCGReg arg2)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
    tcg_wasm_out_op(s, opc);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}
static void tcg_wasm_out_o1_i2_type(
    TCGContext *s, TCGType type, WasmInsn opc32, WasmInsn opc64,
    TCGReg ret, TCGReg arg1, TCGReg arg2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, opc32);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_o1_i2(s, opc64, ret, arg1, arg2);
        break;
    default:
        g_assert_not_reached();
    }
}

static const struct {
    WasmInsn i32;
    WasmInsn i64;
} tcg_cond_to_inst[] = {
    [TCG_COND_EQ] =  { OPC_I32_EQ,   OPC_I64_EQ },
    [TCG_COND_NE] =  { OPC_I32_NE,   OPC_I64_NE },
    [TCG_COND_LT] =  { OPC_I32_LT_S, OPC_I64_LT_S },
    [TCG_COND_GE] =  { OPC_I32_GE_S, OPC_I64_GE_S },
    [TCG_COND_LE] =  { OPC_I32_LE_S, OPC_I64_LE_S },
    [TCG_COND_GT] =  { OPC_I32_GT_S, OPC_I64_GT_S },
    [TCG_COND_LTU] = { OPC_I32_LT_U, OPC_I64_LT_U },
    [TCG_COND_GEU] = { OPC_I32_GE_U, OPC_I64_GE_U },
    [TCG_COND_LEU] = { OPC_I32_LE_U, OPC_I64_LE_U },
    [TCG_COND_GTU] = { OPC_I32_GT_U, OPC_I64_GT_U }
};

static void tcg_wasm_out_cond(
    TCGContext *s, TCGType type, TCGCond cond, TCGReg arg1, TCGReg arg2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, tcg_cond_to_inst[cond].i32);
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
        tcg_wasm_out_op(s, tcg_cond_to_inst[cond].i64);
        break;
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_setcond(TCGContext *s, TCGType type, TCGReg ret,
                                 TCGReg arg1, TCGReg arg2, TCGCond cond)
{
    tcg_wasm_out_cond(s, type, cond, arg1, arg2);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_negsetcond(TCGContext *s, TCGType type, TCGReg ret,
                                    TCGReg arg1, TCGReg arg2, TCGCond cond)
{
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_cond(s, type, cond, arg1, arg2);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op(s, OPC_I64_SUB);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_movcond(TCGContext *s, TCGType type, TCGReg ret,
                                 TCGReg c1, TCGReg c2,
                                 TCGReg v1, TCGReg v2,
                                 TCGCond cond)
{
    tcg_wasm_out_cond(s, type, cond, c1, c2);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_I64);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(v1));
    tcg_wasm_out_op(s, OPC_ELSE);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(v2));
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_sextract(TCGContext *s, TCGReg dest, TCGReg arg1,
                                  int pos, int len)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));

    if (pos == 0) {
        switch (len) {
        case 8:
            tcg_wasm_out_op(s, OPC_I64_EXTEND8_S);
            break;
        case 16:
            tcg_wasm_out_op(s, OPC_I64_EXTEND16_S);
            break;
        case 32:
            tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
            tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_S);
            break;
        default:
            g_assert_not_reached();
        }
    } else {
        g_assert_not_reached();
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

static void tcg_wasm_out_extract(TCGContext *s, TCGReg dest, TCGReg arg1,
                                 int pos, int len)
{
    int64_t mask = ~0ULL >> (64 - len);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
    if (pos > 0) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, pos);
        tcg_wasm_out_op(s, OPC_I64_SHR_U);
    }
    if ((pos + len) < 64) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, mask);
        tcg_wasm_out_op(s, OPC_I64_AND);
    }
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

static void tcg_wasm_out_deposit_reg(TCGContext *s, TCGType type,
                                     TCGReg dest, TCGReg arg1, TCGReg arg2,
                                     int pos, int len, bool arg1_zero)
{
    uint64_t type_mask = type == TCG_TYPE_I32 ? UINT32_MAX : UINT64_MAX;
    uint64_t field_mask = MAKE_64BIT_MASK(pos, len);
    uint64_t keep_mask = type_mask & ~field_mask;

    if (arg1_zero) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    } else {
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        if (keep_mask != UINT64_MAX) {
            tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)keep_mask);
            tcg_wasm_out_op(s, OPC_I64_AND);
        }
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
    if (pos > 0) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, pos);
        tcg_wasm_out_op(s, OPC_I64_SHL);
    }
    if (field_mask != UINT64_MAX) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)field_mask);
        tcg_wasm_out_op(s, OPC_I64_AND);
    }

    tcg_wasm_out_op(s, OPC_I64_OR);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

static void tcg_wasm_out_deposit_imm(TCGContext *s, TCGType type,
                                     TCGReg dest, TCGReg arg1,
                                     tcg_target_long arg2, int pos, int len)
{
    uint64_t type_mask = type == TCG_TYPE_I32 ? UINT32_MAX : UINT64_MAX;
    uint64_t field_mask = MAKE_64BIT_MASK(pos, len);
    uint64_t keep_mask = type_mask & ~field_mask;
    uint64_t field_value = ((uint64_t)arg2 << pos) & field_mask;

    if (keep_mask) {
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        if (keep_mask != UINT64_MAX) {
            tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)keep_mask);
            tcg_wasm_out_op(s, OPC_I64_AND);
        }
        if (field_value) {
            tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)field_value);
            tcg_wasm_out_op(s, OPC_I64_OR);
        }
    } else {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)field_value);
    }
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

static void tcg_wasm_out_byte_swap_term(TCGContext *s, TCGReg arg,
                                        unsigned src_shift,
                                        unsigned dst_shift)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg));
    if (src_shift) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, src_shift);
        tcg_wasm_out_op(s, OPC_I64_SHR_U);
    }
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xff);
    tcg_wasm_out_op(s, OPC_I64_AND);
    if (dst_shift) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, dst_shift);
        tcg_wasm_out_op(s, OPC_I64_SHL);
    }
}

static void tcg_wasm_out_bswap(TCGContext *s, TCGReg dest, TCGReg arg,
                               unsigned bytes)
{
    unsigned i;

    tcg_debug_assert(bytes == 2 || bytes == 4 || bytes == 8);
    for (i = 0; i < bytes; i++) {
        tcg_wasm_out_byte_swap_term(s, arg, i * 8, (bytes - i - 1) * 8);
        if (i) {
            tcg_wasm_out_op(s, OPC_I64_OR);
        }
    }
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

static void tcg_wasm_out_extract2(TCGContext *s, TCGType type, TCGReg dest,
                                  TCGReg low, TCGReg high, int shr)
{
    int width = type == TCG_TYPE_I32 ? 32 : 64;

    if (shr == 0) {
        tcg_wasm_out_extract(s, dest, low, 0, width);
        return;
    }
    if (shr == width) {
        tcg_wasm_out_extract(s, dest, high, 0, width);
        return;
    }

    tcg_debug_assert(shr > 0 && shr < width);

    if (type == TCG_TYPE_I32) {
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(low));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_const(s, OPC_I32_CONST, shr);
        tcg_wasm_out_op(s, OPC_I32_SHR_U);

        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(high));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_const(s, OPC_I32_CONST, width - shr);
        tcg_wasm_out_op(s, OPC_I32_SHL);

        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(low));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, shr);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(high));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, width - shr);
    tcg_wasm_out_op(s, OPC_I64_SHL);

    tcg_wasm_out_op(s, OPC_I64_OR);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dest));
}

/*
 * The size of the offset field of Wasm's load/store instruction differs
 * depending on the "-sMEMORY64" flag value: 64bit when "-sMEMORY64=1"
 * and 32bit when "-sMEMORY64=2".
 */
#if defined(WASM64_MEMORY64_2)
typedef uint32_t wasm_ldst_offset_t;
#else
typedef uint64_t wasm_ldst_offset_t;
#endif
static void tcg_wasm_out_op_ldst(
    TCGContext *s, WasmInsn instr, uint32_t a, wasm_ldst_offset_t o)
{
    tcg_wasm_out_op(s, instr);
    tcg_wasm_out_leb128(s, a);
    tcg_wasm_out_leb128(s, (wasm_ldst_offset_t)o);
}

static void tcg_wasm_out_op_simd_ldst(
    TCGContext *s, WasmSimdInsn instr, uint32_t a, wasm_ldst_offset_t o)
{
    tcg_wasm_out_op_simd(s, instr);
    tcg_wasm_out_leb128(s, a);
    tcg_wasm_out_leb128(s, (wasm_ldst_offset_t)o);
}

/*
 * tcg_wasm_out_norm_ptr emits instructions to adjust the 64bit pointer value
 * at the top of the stack to satisfy Wasm's memory addressing requirements.
 */
static intptr_t tcg_wasm_out_norm_ptr(TCGContext *s, intptr_t offset)
{
#if defined(WASM64_MEMORY64_2)
    /*
     * If Emscripten's "-sMEMORY64=2" is enabled,
     * the address size is limited to 32bit.
     */
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
#endif
    /*
     * Wasm's load/store instructions don't support negative value in
     * the offset field. So this function calculates the target address
     * using the base and the offset and makes the offset field 0.
     */
    if (offset < 0) {
#if defined(WASM64_MEMORY64_2)
        tcg_wasm_out_op_const(s, OPC_I32_CONST, offset);
        tcg_wasm_out_op(s, OPC_I32_ADD);
#else
        tcg_wasm_out_op_const(s, OPC_I64_CONST, offset);
        tcg_wasm_out_op(s, OPC_I64_ADD);
#endif
        offset = 0;
    }
    return offset;
}

static void tcg_wasm_out_ld(
    TCGContext *s, WasmInsn opc, TCGReg val, TCGReg base, intptr_t offset)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(base));
    offset = tcg_wasm_out_norm_ptr(s, offset);
    tcg_wasm_out_op_ldst(s, opc, 0, offset);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(val));
}

static void tcg_wasm_out_st(
    TCGContext *s, WasmInsn opc, TCGReg val, TCGReg base, intptr_t offset)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(base));
    offset = tcg_wasm_out_norm_ptr(s, offset);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(val));
    tcg_wasm_out_op_ldst(s, opc, 0, offset);
}

static void tcg_wasm_out_mov(TCGContext *s, TCGReg ret, TCGReg arg)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_movi(TCGContext *s, TCGType type,
                              TCGReg ret, tcg_target_long arg)
{
   switch (type) {
   case TCG_TYPE_I32:
       tcg_wasm_out_op_const(s, OPC_I64_CONST, (int32_t)arg);
       break;
   case TCG_TYPE_I64:
       tcg_wasm_out_op_const(s, OPC_I64_CONST, arg);
       break;
   default:
       g_assert_not_reached();
   }
   tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_neg(TCGContext *s, TCGReg ret, TCGReg arg)
{
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg));
    tcg_wasm_out_op(s, OPC_I64_SUB);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_ctpop64(TCGContext *s, TCGReg ret, TCGReg arg)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg));
    tcg_wasm_out_op(s, OPC_I64_POPCNT);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
}

static void tcg_wasm_out_cz(
    TCGContext *s, TCGType type, WasmInsn opc32, WasmInsn opc64,
    TCGReg ret, TCGReg arg1, TCGReg arg2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_EQZ);
        tcg_wasm_out_op_block(s, OPC_IF, BLOCK_I32);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_ELSE);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, opc32);
        tcg_wasm_out_op(s, OPC_END);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, OPC_I64_EQZ);
        tcg_wasm_out_op_block(s, OPC_IF, BLOCK_I64);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg2));
        tcg_wasm_out_op(s, OPC_ELSE);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(arg1));
        tcg_wasm_out_op(s, opc64);
        tcg_wasm_out_op(s, OPC_END);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(ret));
        break;
    default:
        g_assert_not_reached();
    }
}

typedef struct LabelInfo {
    int label;
    int block;
    QSIMPLEQ_ENTRY(LabelInfo) entry;
} LabelInfo;

static __thread QSIMPLEQ_HEAD(, LabelInfo) label_info;

static void init_label_info(void)
{
    QSIMPLEQ_INIT(&label_info);
}

static void add_label(int label, int block)
{
    LabelInfo *e = tcg_malloc(sizeof(LabelInfo));
    e->label = label;
    e->block = block;
    QSIMPLEQ_INSERT_TAIL(&label_info, e, entry);
}

typedef struct BlockPlaceholder {
    int label;
    int pos;
    QSIMPLEQ_ENTRY(BlockPlaceholder) entry;
} BlockPlaceholder;

static __thread QSIMPLEQ_HEAD(, BlockPlaceholder) block_placeholder;
static __thread int64_t cur_block_idx;

static void init_blocks(void)
{
    QSIMPLEQ_INIT(&block_placeholder);
    cur_block_idx = 0;
}

static void add_block_placeholder(int label, int pos)
{
    BlockPlaceholder *e = tcg_malloc(sizeof(BlockPlaceholder));
    e->label = label;
    e->pos = pos;
    QSIMPLEQ_INSERT_TAIL(&block_placeholder, e, entry);
}

static int get_block_of_label(int label)
{
    LabelInfo *e;
    QSIMPLEQ_FOREACH(e, &label_info, entry) {
        if (e->label == label) {
            return e->block;
        }
    }
    return -1;
}

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_exit_on_backward_branch(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv("QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_EXIT_ON_BACKWARD_BRANCH");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_exit_on_backward_branch(void)
{
    return false;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_exit_after_helper_call(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv("QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_exit_after_helper_call(void)
{
    return false;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_exit_after_load_helper_global(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv("QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_exit_after_load_helper_global(void)
{
    return false;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_exit_after_load_helper_global_in_miss(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv(
            "QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_exit_after_load_helper_global_in_miss(void)
{
    return false;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_exit_after_store_helper_call(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv("QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_exit_after_store_helper_call(void)
{
    return false;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static bool wasm64_tcg_split_store_after_load_helper(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = getenv(
            "QEMU_WASM64_TCG_SPLIT_STORE_AFTER_LOAD_HELPER");
        int32_t js_value = tcg_wasm64_target_js_int_env(
            "QEMU_WASM64_TCG_SPLIT_STORE_AFTER_LOAD_HELPER");

        enabled = false;
        if (js_value >= 0) {
            enabled = js_value != 0;
        } else if (env && *env) {
            enabled = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}
#else
static bool wasm64_tcg_split_store_after_load_helper(void)
{
    return false;
}
#endif

static __thread bool wasm64_current_tb_seen_load_mmu_helper;

enum Wasm64CodegenHelperKind {
    WASM64_CODEGEN_HELPER_NONE = 0,
    WASM64_CODEGEN_HELPER_LOAD_MMU = 1,
    WASM64_CODEGEN_HELPER_STORE_MMU = 2,
    WASM64_CODEGEN_HELPER_OTHER = 3,
};

static uint32_t wasm64_codegen_helper_kind(const char *name)
{
    if (!name) {
        return WASM64_CODEGEN_HELPER_OTHER;
    }
    if (g_str_has_prefix(name, "helper_ld") && strstr(name, "_mmu")) {
        return WASM64_CODEGEN_HELPER_LOAD_MMU;
    }
    if (g_str_has_prefix(name, "helper_st") && strstr(name, "_mmu")) {
        return WASM64_CODEGEN_HELPER_STORE_MMU;
    }
    return WASM64_CODEGEN_HELPER_OTHER;
}

static bool wasm64_codegen_tb_is_load_first_mixed_helper(
    const struct WasmTBHeader *h)
{
    const char **names;
    uint32_t name_count;
    uint32_t first_kind = WASM64_CODEGEN_HELPER_NONE;
    bool has_load_mmu = false;
    bool has_store_mmu = false;

    if (!h || !h->import_name_ptr || h->import_name_size <= 0) {
        return false;
    }
    names = h->import_name_ptr;
    name_count = (uint32_t)h->import_name_size / sizeof(void *);
    for (uint32_t i = 0; i < name_count; i++) {
        uint32_t kind = wasm64_codegen_helper_kind(names[i]);

        if (first_kind == WASM64_CODEGEN_HELPER_NONE) {
            first_kind = kind;
        }
        if (kind == WASM64_CODEGEN_HELPER_LOAD_MMU) {
            has_load_mmu = true;
        } else if (kind == WASM64_CODEGEN_HELPER_STORE_MMU) {
            has_store_mmu = true;
        }
    }
    return first_kind == WASM64_CODEGEN_HELPER_LOAD_MMU &&
           has_load_mmu && has_store_mmu;
}

static void tcg_wasm_out_new_block(TCGContext *s)
{
    tcg_wasm_out_op(s, OPC_END); /* close this block */

    /* next block */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, ++cur_block_idx);
    tcg_wasm_out_op(s, OPC_I64_LE_U);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
}

static void tcg_out_label_cb(TCGContext *s, TCGLabel *l)
{
    add_label(l->id, cur_block_idx + 1);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_br_to_label(TCGContext *s, TCGLabel *l, bool br_if)
{
    int toploop_depth = 1;
    if (br_if) {
        tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
        toploop_depth++;
    }
    tcg_wasm_out8(s, OPC_I64_CONST);

    add_block_placeholder(l->id, sub_buf_len());

    tcg_wasm_out8(s, 0x80); /* placeholder for the target block idx */
    tcg_wasm_out8(s, 0x80);
    tcg_wasm_out8(s, 0x80);
    tcg_wasm_out8(s, 0x80);
    tcg_wasm_out8(s, 0x00);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    if (get_block_of_label(l->id) != -1) {
        /*
         * The label is placed before this br, branch to the top of loop.
         * In the dedicated browser worker runtime, turn backward branches
         * into resumable TB exits.  The generated TB stores the destination
         * block index in BLOCK_IDX before this point; returning with ctx.tb_ptr
         * unchanged lets the next invocation continue at that block while
         * giving the outer TCG/browser scheduler a chance to run timers,
         * input, QMP and host yields.
        */
        if (wasm64_tcg_exit_on_backward_branch()) {
            tcg_wasm_out_op_const(s, OPC_I64_CONST,
                                  (intptr_t)WASM64_TB_RESUME_CURRENT);
            tcg_wasm_out_op(s, OPC_RETURN);
        } else {
            tcg_wasm_out_op_idx(s, OPC_BR, toploop_depth);
        }
    } else {
        /*
         * The label will be generated after this br,
         * branch to the end of the current block
         */
        tcg_wasm_out_op_idx(s, OPC_BR, toploop_depth - 1);
    }
    if (br_if) {
        tcg_wasm_out_op(s, OPC_END);
    }
}

static void tcg_wasm_out_br(TCGContext *s, TCGLabel *l)
{
    tcg_wasm_out_br_to_label(s, l, false);
}

static void tcg_wasm_out_brcond(TCGContext *s, TCGType type,
                                TCGReg arg1, TCGReg arg2,
                                TCGCond cond, TCGLabel *l)
{
    tcg_wasm_out_cond(s, type, cond, arg1, arg2);
    tcg_wasm_out_br_to_label(s, l, true);
}

#define CTX_OFFSET(f) offsetof(struct WasmContext, f)

static intptr_t tcg_wasm_out_get_ctx(TCGContext *s, intptr_t off)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CTX_IDX);
    return tcg_wasm_out_norm_ptr(s, off);
}

static void tcg_wasm_out_exit_tb(TCGContext *s, uintptr_t arg)
{
    intptr_t ofs;

    /* Store ctx.tb_ptr = 0 which indicates there is no next TB */
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(tb_ptr));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);

    /* Return the control to the caller */
    tcg_wasm_out_op_const(s, OPC_I64_CONST, arg);
    tcg_wasm_out_op(s, OPC_RETURN);
}

static void tcg_wasm_out_goto(TCGContext *s, TCGReg target, int block_depth)
{
    intptr_t ofs;

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    /*
     * The browser worker cannot spin in an unbounded same-TB loop without
     * starving host events.  Allow a bounded fast path when the runtime sets a
     * loop budget in WasmContext; otherwise fall through to the normal TB exit.
     */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(target));
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(tb_ptr));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op(s, OPC_I64_EQ);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_NE);
    tcg_wasm_out_op(s, OPC_I32_AND);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op(s, OPC_I32_LT_U);
    tcg_wasm_out_op(s, OPC_I32_AND);

    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_idx(s, OPC_BR, block_depth);
    tcg_wasm_out_op(s, OPC_END);
#else
    /* Check if the target TB is the same as the current TB */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(target));
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(tb_ptr));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op(s, OPC_I64_EQ);

    /*
     * If the target TB is the same as the current TB, no need to return to the
     * caller. Just branch to the top of the current TB.
     */
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_idx(s, OPC_BR, block_depth); /* br to the top of loop */
    tcg_wasm_out_op(s, OPC_END);
#endif

    /* Store the target TB to ctx.tb_ptr and return */
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(tb_ptr));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(target));
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_RETURN);
}

static void tcg_wasm_out_goto_ptr(TCGContext *s, TCGReg arg)
{
    tcg_wasm_out_goto(s, arg, 2);
}

static void tcg_wasm_out_goto_tb(
    TCGContext *s, int which, uintptr_t cur_reset_ptr)
{
    intptr_t ofs;

    /* Set the target TB in the tmp variable. */
    tcg_wasm_out_op_const(s, OPC_I64_CONST, get_jmp_target_addr(s, which));
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_TMP));

    /* Goto the target TB if it's registered. */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_REG_TMP));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_reset_ptr);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_goto(s, TCG_REG_TMP, 3);
    tcg_wasm_out_op(s, OPC_END);
}

static void push_arg_i64(TCGContext *s, int *stack_offset)
{
    intptr_t ofs;
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_REG_CALL_STACK));
    ofs = tcg_wasm_out_norm_ptr(s, *stack_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    *stack_offset = *stack_offset + 8;
}

static void tcg_wasm_out_call_arg_i64(TCGContext *s, int stack_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_REG_CALL_STACK));
    ofs = tcg_wasm_out_norm_ptr(s, stack_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
}

static void gen_call(TCGContext *s,
                     const TCGHelperInfo *info, uint32_t func_idx)
{
    unsigned typemask = info->typemask;
    int rettype = typemask & 7;
    int stack_offset = 0;
    intptr_t ofs;

    if (rettype ==  dh_typecode_i128) {
        /* receive 128bit return value via the buffer */
        ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    }

    for (typemask >>= 3; typemask; typemask >>= 3) {
        switch (typemask & 7) {
        case dh_typecode_void:
            break;
        case dh_typecode_i32:
        case dh_typecode_s32:
            push_arg_i64(s, &stack_offset);
            tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
            break;
        case dh_typecode_i64:
        case dh_typecode_s64:
            push_arg_i64(s, &stack_offset);
            break;
        case dh_typecode_i128:
            /*
             * Emscripten's wasm64 C ABI passes __int128 arguments as two
             * i64 values.  The TCG call frame stores them in consecutive
             * 64-bit slots in target helper argument order.
             */
            push_arg_i64(s, &stack_offset);
            push_arg_i64(s, &stack_offset);
            break;
        case dh_typecode_ptr:
            push_arg_i64(s, &stack_offset);
            break;
        default:
            g_assert_not_reached();
        }
    }

    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);

    switch (rettype) {
    case dh_typecode_void:
        break;
    case dh_typecode_i32:
    case dh_typecode_s32:
        /*
         * Emscripten/wasm32-style helper returns place a 32-bit result in the
         * low half of the TCG register.  Keep the high half zeroed like TCI and
         * native 64-bit hosts that return through a 32-bit register.
         */
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_R0));
        break;
    case dh_typecode_i64:
    case dh_typecode_s64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_R0));
        break;
    case dh_typecode_i128:
        ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        ofs = tcg_wasm_out_norm_ptr(s, 0);
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_R0));
        ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        ofs = tcg_wasm_out_norm_ptr(s, 8);
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_R1));
        break;
    case dh_typecode_ptr:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_R0));
        break;
    default:
        g_assert_not_reached();
    }
}

static bool wasm64_inline_gvec_simd(void);
static bool wasm64_inline_gvec_no_fallback(void);
static bool wasm64_inline_xmm_simd(void);

static bool tcg_wasm_helper_name_to_inline_gvec_simd(const char *name,
                                                     WasmSimdInsn *op)
{
    if (!name) {
        return false;
    }
    if (strcmp(name, "gvec_mul16") == 0) {
        *op = SIMD_I16X8_MUL;
        return true;
    }
    if (strcmp(name, "gvec_usadd8") == 0) {
        *op = SIMD_I8X16_ADD_SAT_U;
        return true;
    }
    return false;
}

static bool tcg_wasm_helper_is_inline_gvec_simd(const char *name,
                                                WasmSimdInsn *op)
{
    if (!wasm64_inline_gvec_simd()) {
        return false;
    }
    return tcg_wasm_helper_name_to_inline_gvec_simd(name, op);
}

static void tcg_wasm_out_inline_gvec_simd_call(TCGContext *s,
                                               const TCGHelperInfo *info,
                                               uint32_t func_idx,
                                               WasmSimdInsn op)
{
    intptr_t ofs;

    /*
     * simd_desc(oprsz=16, maxsz=16, data=0) == 0x201.  Other gvec sizes
     * keep the helper fallback so clear_high and non-XMM cases stay intact.
     */
    tcg_wasm_out_call_arg_i64(s, 24);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0x201);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);

    tcg_wasm_out_call_arg_i64(s, 0);
    ofs = tcg_wasm_out_norm_ptr(s, 0);

    tcg_wasm_out_call_arg_i64(s, 8);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_call_arg_i64(s, 16);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, ofs);

    tcg_wasm_out_op(s, OPC_ELSE);
    gen_call(s, info, func_idx);
    tcg_wasm_out_op(s, OPC_END);
}

static void tcg_wasm_out_inline_gvec_simd_no_fallback_call(TCGContext *s,
                                                           WasmSimdInsn op)
{
    intptr_t ofs;

    tcg_wasm_out_call_arg_i64(s, 24);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0x201);
    tcg_wasm_out_op(s, OPC_I32_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op(s, OPC_UNREACHABLE);
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_call_arg_i64(s, 0);
    ofs = tcg_wasm_out_norm_ptr(s, 0);

    tcg_wasm_out_call_arg_i64(s, 8);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_call_arg_i64(s, 16);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, ofs);
}

static void tcg_wasm_out_inline_xmm_binary_simd_call(TCGContext *s,
                                                     WasmSimdInsn op)
{
    intptr_t ofs;

    tcg_wasm_out_call_arg_i64(s, 8);
    ofs = tcg_wasm_out_norm_ptr(s, 0);

    tcg_wasm_out_call_arg_i64(s, 16);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_call_arg_i64(s, 24);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, ofs);
}

static void tcg_wasm_out_inline_xmm_shuffle_call(TCGContext *s,
                                                 const uint8_t lanes[16])
{
    intptr_t ofs;

    tcg_wasm_out_call_arg_i64(s, 8);
    ofs = tcg_wasm_out_norm_ptr(s, 0);

    tcg_wasm_out_call_arg_i64(s, 16);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_call_arg_i64(s, 24);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);

    tcg_wasm_out_op_simd_shuffle(s, lanes);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, ofs);
}

static void tcg_wasm_out_i64_load_arg_ptr_to_local(TCGContext *s,
                                                   uint8_t local,
                                                   int arg_stack_offset,
                                                   int mem_offset)
{
    intptr_t ofs;

    tcg_wasm_out_call_arg_i64(s, arg_stack_offset);
    ofs = tcg_wasm_out_norm_ptr(s, mem_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void tcg_wasm_out_i64_store_local_to_arg_ptr(TCGContext *s,
                                                    int arg_stack_offset,
                                                    int mem_offset,
                                                    uint8_t local)
{
    intptr_t ofs;

    tcg_wasm_out_call_arg_i64(s, arg_stack_offset);
    ofs = tcg_wasm_out_norm_ptr(s, mem_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static void tcg_wasm_out_pshufw_lane(TCGContext *s, uint8_t src_local,
                                     int lane)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src_local);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    if (lane != 0) {
        tcg_wasm_out_op_const(s, OPC_I32_CONST, lane * 2);
        tcg_wasm_out_op(s, OPC_I32_SHR_U);
    }
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 3);
    tcg_wasm_out_op(s, OPC_I32_AND);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 4);
    tcg_wasm_out_op(s, OPC_I64_SHL);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffff);
    tcg_wasm_out_op(s, OPC_I64_AND);
    if (lane != 0) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, lane * 16);
        tcg_wasm_out_op(s, OPC_I64_SHL);
    }
}

static void tcg_wasm_out_pshufw_result_to_local(TCGContext *s,
                                                uint8_t src_local,
                                                uint8_t dst_local)
{
    tcg_wasm_out_pshufw_lane(s, src_local, 0);
    for (int lane = 1; lane < 4; lane++) {
        tcg_wasm_out_pshufw_lane(s, src_local, lane);
        tcg_wasm_out_op(s, OPC_I64_OR);
    }
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst_local);
}

static void tcg_wasm_out_inline_xmm_pshufw_call(TCGContext *s, bool high)
{
    tcg_wasm_out_call_arg_i64(s, 16);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP32_LOCAL_0_IDX);

    tcg_wasm_out_i64_load_arg_ptr_to_local(s, TMP64_LOCAL_0_IDX, 8, 0);
    tcg_wasm_out_i64_load_arg_ptr_to_local(s, TMP64_LOCAL_1_IDX, 8, 8);
    tcg_wasm_out_pshufw_result_to_local(
        s, high ? TMP64_LOCAL_1_IDX : TMP64_LOCAL_0_IDX,
        TMP64_LOCAL_2_IDX);

    if (high) {
        tcg_wasm_out_i64_store_local_to_arg_ptr(s, 0, 0, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_i64_store_local_to_arg_ptr(s, 0, 8, TMP64_LOCAL_2_IDX);
    } else {
        tcg_wasm_out_i64_store_local_to_arg_ptr(s, 0, 0, TMP64_LOCAL_2_IDX);
        tcg_wasm_out_i64_store_local_to_arg_ptr(s, 0, 8, TMP64_LOCAL_1_IDX);
    }
}

static bool tcg_wasm_try_inline_xmm_simd_call(TCGContext *s,
                                              const char *name)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    static const uint8_t punpckhbw[16] = {
        8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31,
    };
    static const uint8_t punpcklqdq[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23,
    };
    static const uint8_t punpckhqdq[16] = {
        8, 9, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29, 30, 31,
    };
    if (!name || !wasm64_inline_xmm_simd()) {
        return false;
    }
    if (strcmp(name, "packuswb_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_binary_simd_call(
            s, SIMD_I8X16_NARROW_I16X8_U);
        return true;
    }
    if (strcmp(name, "punpcklbw_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_shuffle_call(s, punpcklbw);
        return true;
    }
    if (strcmp(name, "punpckhbw_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_shuffle_call(s, punpckhbw);
        return true;
    }
    if (strcmp(name, "punpcklqdq_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_shuffle_call(s, punpcklqdq);
        return true;
    }
    if (strcmp(name, "punpckhqdq_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_shuffle_call(s, punpckhqdq);
        return true;
    }
    if (strcmp(name, "pshuflw_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_pshufw_call(s, false);
        return true;
    }
    if (strcmp(name, "pshufhw_xmm") == 0) {
        tcg_wasm64_record_last_out_op_call(
            UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_XMM);
        tcg_wasm_out_inline_xmm_pshufw_call(s, true);
        return true;
    }
    return false;
}

static bool tcg_wasm_try_inline_gvec_simd_no_fallback_call(TCGContext *s,
                                                           const char *name)
{
    WasmSimdInsn op;

    if (!wasm64_inline_gvec_no_fallback()) {
        return false;
    }
    if (!tcg_wasm_helper_name_to_inline_gvec_simd(name, &op)) {
        return false;
    }

    tcg_wasm64_record_last_out_op_call(
        UINT64_MAX, name, WASM64_OP_ARG_CALL_INLINE_GVEC_NO_FALLBACK);
    tcg_wasm_out_inline_gvec_simd_no_fallback_call(s, op);
    return true;
}

static __thread LinkedBuf types_buf;

static void init_types_buf(void)
{
    QSIMPLEQ_INIT(&types_buf);
}

static void types_buf_out8(uint8_t v)
{
    linked_buf_out8(&types_buf, v);
}

static void gen_func_type_call(TCGContext *s, const TCGHelperInfo *info)
{
    unsigned typemask = info->typemask;
    int rettype = typemask & 7;
    uint32_t vec_size = 0;

    if (rettype == dh_typecode_i128) {
        vec_size++;
    }
    for (int m = typemask >> 3; m; m >>= 3) {
        if ((m & 7) == dh_typecode_i128) {
            vec_size += 2;
        } else if ((m & 7) != dh_typecode_void) {
            vec_size++;
        }
    }

    types_buf_out8(0x60);
    linked_buf_out_leb128(&types_buf, vec_size);

    if (rettype == dh_typecode_i128) {
        types_buf_out8(PTR_TYPE);
    }

    for (int m = typemask >> 3; m; m >>= 3) {
        switch (m & 7) {
        case dh_typecode_void:
            break;
        case dh_typecode_i32:
        case dh_typecode_s32:
            types_buf_out8(0x7f);
            break;
        case dh_typecode_i64:
        case dh_typecode_s64:
            types_buf_out8(0x7e);
            break;
        case dh_typecode_i128:
            types_buf_out8(0x7e);
            types_buf_out8(0x7e);
            break;
        case dh_typecode_ptr:
            types_buf_out8(PTR_TYPE);
            break;
        default:
            g_assert_not_reached();
        }
    }

    switch (rettype) {
    case dh_typecode_void:
    case dh_typecode_i128:
        types_buf_out8(0x0);
        break;
    case dh_typecode_i32:
    case dh_typecode_s32:
        types_buf_out8(0x1);
        types_buf_out8(0x7f);
        break;
    case dh_typecode_i64:
    case dh_typecode_s64:
        types_buf_out8(0x1);
        types_buf_out8(0x7e);
        break;
    case dh_typecode_ptr:
        types_buf_out8(0x1);
        types_buf_out8(PTR_TYPE);
        break;
    default:
        g_assert_not_reached();
    }
}

static __thread LinkedBuf imports_buf;

static void init_imports_buf(void)
{
    QSIMPLEQ_INIT(&imports_buf);
}

static void imports_buf_out8(uint8_t v)
{
    linked_buf_out8(&imports_buf, v);
}

typedef struct HelperInfo {
    intptr_t idx_on_qemu;
    const char *name;
    QSIMPLEQ_ENTRY(HelperInfo) entry;
} HelperInfo;

static __thread QSIMPLEQ_HEAD(, HelperInfo) helpers;
__thread uint32_t helper_idx;

static void init_helpers(void)
{
    QSIMPLEQ_INIT(&helpers);
    helper_idx = HELPER_IDX_START;
}

static uint32_t register_helper(TCGContext *s, intptr_t helper_idx_on_qemu,
                                const char *name)
{
    uint32_t typeidx = helper_idx + 1;
    char buf[11]; /* enough for decimal int max + NULL*/
    int n = snprintf(buf, sizeof(buf), "%d", helper_idx - HELPER_IDX_START);

    tcg_debug_assert(helper_idx_on_qemu >= 0);

    HelperInfo *e = tcg_malloc(sizeof(HelperInfo));
    e->idx_on_qemu = helper_idx_on_qemu;
    e->name = name;
    QSIMPLEQ_INSERT_TAIL(&helpers, e, entry);

    tcg_debug_assert(n < sizeof(buf));
    imports_buf_out8(6); /* helper */
    imports_buf_out8(0x68);
    imports_buf_out8(0x65);
    imports_buf_out8(0x6c);
    imports_buf_out8(0x70);
    imports_buf_out8(0x65);
    imports_buf_out8(0x72);
    linked_buf_out_leb128(&imports_buf, (uint32_t)n);
    for (int i = 0; i < n; i++) {
        imports_buf_out8(buf[i]);
    }
    imports_buf_out8(0); /* type(0) */
    linked_buf_out_leb128(&imports_buf, typeidx);

    return helper_idx++;
}

static int helpers_len(void)
{
    int n = 0;
    HelperInfo *e;

    QSIMPLEQ_FOREACH(e, &helpers, entry) {
        n++;
    }
    return n;
}

static int helpers_write_to_array(intptr_t *dst)
{
    intptr_t *start = dst;
    HelperInfo *e;

    QSIMPLEQ_FOREACH(e, &helpers, entry) {
        *dst++ = e->idx_on_qemu;
    }
    return (intptr_t)dst - (intptr_t)start;
}

static int helpers_write_names_to_array(intptr_t *dst)
{
    intptr_t *start = dst;
    HelperInfo *e;

    QSIMPLEQ_FOREACH(e, &helpers, entry) {
        *dst++ = (intptr_t)e->name;
    }
    return (intptr_t)dst - (intptr_t)start;
}

static int wasm64_qemu_ldst_helper_enabled = -1;
static int wasm64_qemu_ldst_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_split_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_ordinal_stats_enabled = -1;
static uint64_t wasm64_qemu_ldst_pc_stats_low;
static uint64_t wasm64_qemu_ldst_pc_stats_high;
static int wasm64_qemu_ldst_pair_fast_enabled = -1;
static int wasm64_qemu_ldst_pair_fast_ld_enabled = -1;
static int wasm64_qemu_ldst_pair_fast_st_enabled = -1;
static int wasm64_qemu_ldst_pair_fast_pc_initialized;
static int wasm64_qemu_ldst_pair_fast_pc_configured;
static uint64_t wasm64_qemu_ldst_pair_fast_pc_low;
static uint64_t wasm64_qemu_ldst_pair_fast_pc_high;
static int wasm64_qemu_ldst_exact_preprobe_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_stats_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_env_regs_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_consume_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_consume_ld_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_consume_st_enabled = -1;
static int wasm64_qemu_ldst_exact_preprobe_compare_enabled = -1;
static int wasm64_target_workunit_miss_bypass_scaffold_enabled = -1;
static int wasm64_target_workunit_force_miss_enabled = -1;
static int wasm64_target_workunit_hit_passthrough_enabled = -1;
static int wasm64_target_workunit_shadow_mem_slice_enabled = -1;
static int wasm64_target_workunit_shadow_vec_prefix_enabled = -1;
static int wasm64_target_workunit_shadow_vec_mid_enabled = -1;
static int wasm64_target_workunit_shadow_vec_tail_enabled = -1;
static int wasm64_target_workunit_authoritative_exit_enabled = -1;
static int wasm64_target_workunit_taken_resume_current_enabled = -1;
static int wasm64_target_workunit_taken_direct_loop_enabled = -1;
static int wasm64_target_workunit_direct_loop_exit_on_budget_enabled = -1;
static int wasm64_target_workunit_local_v128_enabled = -1;
static int wasm64_target_workunit_local_v128_batch_count = -1;
static int wasm64_target_workunit_local_v128_const_hoist_enabled = -1;
static int wasm64_target_workunit_local_v128_direct_body_enabled = -1;
static int wasm64_other_target_workunit_scaffold_enabled = -1;
static int wasm64_other_target_workunit_preprobe_enabled = -1;
static int wasm64_other_target_workunit_shadow_loads_enabled = -1;
static int wasm64_other_target_workunit_store_state_exit_enabled = -1;
static int wasm64_other_target_workunit_taken_resume_current_enabled = -1;
static int wasm64_other_target_workunit_taken_direct_loop_enabled = -1;
static int wasm64_postdiff_workunit_stats_enabled = -1;
static int wasm64_postdiff_exact_template_probe_enabled = -1;
static int wasm64_postdiff_exact_template_fastpath_enabled = -1;
static int wasm64_postdiff_exact_template_fastpath_pc2_enabled = -1;
static int wasm64_postdiff_5b11ba_direct_body_enabled = -1;
static int wasm64_postdiff_5b11dd_staged_preprobe_enabled = -1;
static int wasm64_postdiff_5b11dd_direct_body_enabled = -1;
static int wasm64_postdiff_pc2_clone_progress_enabled = -1;
static int wasm64_postdiff_pc2_taken_resume_current_enabled = -1;
static int wasm64_postdiff_pc2_taken_direct_loop_enabled = -1;
static int wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled = -1;
static int wasm64_postdiff_fastpath_fallthrough_clean_enabled = -1;
static int wasm64_postdiff_workunit_pc_initialized;
static uint64_t wasm64_postdiff_workunit_pc0 = 0x7df4495b10ebULL;
static uint64_t wasm64_postdiff_workunit_pc1 = 0x7df4495b1120ULL;
static uint64_t wasm64_postdiff_workunit_pc2 = 0x7df4495510e0ULL;
static int wasm64_qemu_ldst_exact_preprobe_env_offsets_initialized;
static uint64_t wasm64_qemu_ldst_exact_preprobe_env_rax_offset;
static uint64_t wasm64_qemu_ldst_exact_preprobe_env_rdx_offset = 16;
static int wasm64_qemu_ldst_exact_preprobe_pc_initialized;
static uint64_t wasm64_qemu_ldst_exact_preprobe_pc = 0x7df4495b1120ULL;
static int wasm64_other_target_workunit_pc_initialized;
static uint64_t wasm64_other_target_workunit_pc = 0xfffff80030dd19c0ULL;
static int wasm64_inline_gvec_simd_enabled = -1;
static int wasm64_inline_gvec_no_fallback_enabled = -1;
static int wasm64_inline_xmm_simd_enabled = -1;

static bool wasm64_target_read_u64_env(const char *name, uint64_t *value)
{
    const char *env;
    char js_value[64];

    if (tcg_wasm64_target_js_string_env(name, js_value,
                                        sizeof(js_value)) > 0 &&
        qemu_strtou64(js_value, NULL, 0, value) == 0) {
        return true;
    }

    env = getenv(name);
    return env && *env && qemu_strtou64(env, NULL, 0, value) == 0;
}

static bool wasm64_qemu_ldst_pc_stats_enabled_for_codegen(void)
{
    const char *env;
    uint64_t pc, low, high;
    int32_t js_value;
    bool has_range;

    if (wasm64_qemu_ldst_pc_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_stats_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PC_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_STATS");
        wasm64_qemu_ldst_pc_stats_enabled = env && *env &&
            strcmp(env, "0") != 0;
    }
    if (!wasm64_qemu_ldst_pc_stats_enabled) {
        return false;
    }

    if (wasm64_target_read_u64_env("QEMU_WASM64_QEMU_LDST_PC_STATS_PC",
                                   &pc)) {
        low = pc;
        high = pc;
        has_range = true;
    } else {
        low = 0;
        high = 0;
        has_range = wasm64_target_read_u64_env(
            "QEMU_WASM64_QEMU_LDST_PC_STATS_PC_LOW", &low);
        if (!wasm64_target_read_u64_env(
                "QEMU_WASM64_QEMU_LDST_PC_STATS_PC_HIGH", &high)) {
            high = low;
        }
    }
    if (!has_range) {
        wasm64_qemu_ldst_pc_stats_enabled = 0;
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }

    wasm64_qemu_ldst_pc_stats_low = low;
    wasm64_qemu_ldst_pc_stats_high = high;
    return true;
}

static bool wasm64_qemu_ldst_pc_stats_enabled_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_pc_stats_enabled_for_codegen() &&
        s->gen_pc_start >= wasm64_qemu_ldst_pc_stats_low &&
        s->gen_pc_start <= wasm64_qemu_ldst_pc_stats_high;
}

static bool wasm64_qemu_ldst_pc_split_stats_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_pc_split_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_split_stats_enabled &&
            wasm64_qemu_ldst_pc_stats_enabled_for_codegen();
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_split_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS");
        wasm64_qemu_ldst_pc_split_stats_enabled = env && *env &&
            strcmp(env, "0") != 0;
    }

    return wasm64_qemu_ldst_pc_split_stats_enabled &&
        wasm64_qemu_ldst_pc_stats_enabled_for_codegen();
}

static bool wasm64_qemu_ldst_pc_split_stats_enabled_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_pc_split_stats_enabled_for_codegen() &&
        s->gen_pc_start >= wasm64_qemu_ldst_pc_stats_low &&
        s->gen_pc_start <= wasm64_qemu_ldst_pc_stats_high;
}

static bool wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_pc_ordinal_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_ordinal_stats_enabled &&
            wasm64_qemu_ldst_pc_stats_enabled_for_codegen();
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_ordinal_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS");
        wasm64_qemu_ldst_pc_ordinal_stats_enabled = env && *env &&
            strcmp(env, "0") != 0;
    }

    return wasm64_qemu_ldst_pc_ordinal_stats_enabled &&
        wasm64_qemu_ldst_pc_stats_enabled_for_codegen();
}

static bool wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_codegen() &&
        s->gen_pc_start >= wasm64_qemu_ldst_pc_stats_low &&
        s->gen_pc_start <= wasm64_qemu_ldst_pc_stats_high;
}

static int wasm64_qemu_ldst_pc_slot_for_tb(TCGContext *s, bool enabled)
{
    uint64_t pc;

    if (!enabled) {
        return -1;
    }

    pc = s->gen_pc_start;
    for (uint32_t i = 0; i < wasm64_qemu_ldst_pc_split_count; i++) {
        if (wasm64_qemu_ldst_pc_split_pcs[i] == pc) {
            return i;
        }
    }

    if (wasm64_qemu_ldst_pc_split_count >=
        WASM64_QEMU_LDST_PC_SPLIT_MAX) {
        wasm64_qemu_ldst_pc_split_overflow_count++;
        return -1;
    }

    wasm64_qemu_ldst_pc_split_pcs[wasm64_qemu_ldst_pc_split_count] = pc;
    return wasm64_qemu_ldst_pc_split_count++;
}

static int wasm64_qemu_ldst_pc_split_slot_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_pc_slot_for_tb(
        s, wasm64_qemu_ldst_pc_split_stats_enabled_for_tb(s));
}

static int wasm64_qemu_ldst_pc_ordinal_slot_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_pc_slot_for_tb(
        s, wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_tb(s));
}

static uint8_t wasm64_qemu_ldst_alloc_stat_ordinal(void)
{
    uint8_t ordinal = wasm64_current_tb_qemu_ldst_stat_next_ordinal;

    if (ordinal < WASM64_QEMU_LDST_ORDINAL_MAX) {
        wasm64_current_tb_qemu_ldst_stat_next_ordinal = ordinal + 1;
        return ordinal;
    }
    return UINT8_MAX;
}

static bool wasm64_qemu_ldst_pair_fast(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_pair_fast_enabled >= 0) {
        return wasm64_qemu_ldst_pair_fast_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PAIR_FAST");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pair_fast_enabled = js_value != 0;
        return wasm64_qemu_ldst_pair_fast_enabled;
    }
    env = getenv("QEMU_WASM64_QEMU_LDST_PAIR_FAST");
    wasm64_qemu_ldst_pair_fast_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_pair_fast_enabled;
}

static bool wasm64_qemu_ldst_pair_fast_kind(bool is_ld)
{
    int *enabled = is_ld ? &wasm64_qemu_ldst_pair_fast_ld_enabled :
        &wasm64_qemu_ldst_pair_fast_st_enabled;
    const char *name = is_ld ? "QEMU_WASM64_QEMU_LDST_PAIR_FAST_LD" :
        "QEMU_WASM64_QEMU_LDST_PAIR_FAST_ST";
    const char *env;
    int32_t js_value;

    if (*enabled >= 0) {
        return *enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(name);
    if (js_value >= 0) {
        *enabled = js_value != 0;
        return *enabled;
    }

    env = getenv(name);
    if (env && *env) {
        *enabled = strcmp(env, "0") != 0;
        return *enabled;
    }

    *enabled = wasm64_qemu_ldst_pair_fast();
    return *enabled;
}

static bool wasm64_qemu_ldst_pair_fast_pc_allows(TCGContext *s)
{
    uint64_t pc, low, high;

    if (!wasm64_qemu_ldst_pair_fast()) {
        return false;
    }
    if (!wasm64_qemu_ldst_pair_fast_pc_initialized) {
        wasm64_qemu_ldst_pair_fast_pc_initialized = 1;
        if (wasm64_target_read_u64_env("QEMU_WASM64_QEMU_LDST_PAIR_FAST_PC",
                                       &pc)) {
            low = pc;
            high = pc;
            wasm64_qemu_ldst_pair_fast_pc_configured = 1;
        } else {
            low = 0;
            high = 0;
            wasm64_qemu_ldst_pair_fast_pc_configured =
                wasm64_target_read_u64_env(
                    "QEMU_WASM64_QEMU_LDST_PAIR_FAST_PC_LOW", &low);
            if (!wasm64_target_read_u64_env(
                    "QEMU_WASM64_QEMU_LDST_PAIR_FAST_PC_HIGH", &high)) {
                high = low;
            }
        }
        if (high < low) {
            uint64_t tmp = low;
            low = high;
            high = tmp;
        }
        wasm64_qemu_ldst_pair_fast_pc_low = low;
        wasm64_qemu_ldst_pair_fast_pc_high = high;
    }
    if (!wasm64_qemu_ldst_pair_fast_pc_configured) {
        return true;
    }
    return s->gen_pc_start >= wasm64_qemu_ldst_pair_fast_pc_low &&
        s->gen_pc_start <= wasm64_qemu_ldst_pair_fast_pc_high;
}

static bool wasm64_qemu_ldst_exact_preprobe_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_exact_preprobe_enabled >= 0) {
        return wasm64_qemu_ldst_exact_preprobe_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE");
    if (js_value >= 0) {
        wasm64_qemu_ldst_exact_preprobe_enabled = js_value != 0;
        return wasm64_qemu_ldst_exact_preprobe_enabled;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE");
    wasm64_qemu_ldst_exact_preprobe_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_exact_preprobe_enabled;
}

static bool wasm64_qemu_ldst_exact_preprobe_stats_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_exact_preprobe_stats_enabled >= 0) {
        return wasm64_qemu_ldst_exact_preprobe_stats_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_exact_preprobe_stats_enabled = js_value != 0;
        return wasm64_qemu_ldst_exact_preprobe_stats_enabled;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS");
    wasm64_qemu_ldst_exact_preprobe_stats_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_exact_preprobe_stats_enabled;
}

static bool
wasm64_qemu_ldst_exact_preprobe_env_regs_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_exact_preprobe_env_regs_enabled >= 0) {
        return wasm64_qemu_ldst_exact_preprobe_env_regs_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_ENV_REGS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_exact_preprobe_env_regs_enabled = js_value != 0;
        return wasm64_qemu_ldst_exact_preprobe_env_regs_enabled;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_ENV_REGS");
    wasm64_qemu_ldst_exact_preprobe_env_regs_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_exact_preprobe_env_regs_enabled;
}

static bool
wasm64_qemu_ldst_exact_preprobe_consume_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_exact_preprobe_consume_enabled >= 0) {
        return wasm64_qemu_ldst_exact_preprobe_consume_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME");
    if (js_value >= 0) {
        wasm64_qemu_ldst_exact_preprobe_consume_enabled = js_value != 0;
        return wasm64_qemu_ldst_exact_preprobe_consume_enabled;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME");
    wasm64_qemu_ldst_exact_preprobe_consume_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_exact_preprobe_consume_enabled;
}

static bool
wasm64_qemu_ldst_exact_preprobe_consume_kind_for_codegen(bool is_ld)
{
    int *enabled = is_ld ?
        &wasm64_qemu_ldst_exact_preprobe_consume_ld_enabled :
        &wasm64_qemu_ldst_exact_preprobe_consume_st_enabled;
    const char *name = is_ld ?
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME_LD" :
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_CONSUME_ST";
    const char *env;
    int32_t js_value;

    if (*enabled >= 0) {
        return *enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(name);
    if (js_value >= 0) {
        *enabled = js_value != 0;
        return *enabled;
    }

    env = getenv(name);
    if (env && *env) {
        *enabled = strcmp(env, "0") != 0;
        return *enabled;
    }

    *enabled = wasm64_qemu_ldst_exact_preprobe_consume_enabled_for_codegen();
    return *enabled;
}

static bool
wasm64_qemu_ldst_exact_preprobe_compare_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_exact_preprobe_compare_enabled >= 0) {
        return wasm64_qemu_ldst_exact_preprobe_compare_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_COMPARE");
    if (js_value >= 0) {
        wasm64_qemu_ldst_exact_preprobe_compare_enabled = js_value != 0;
        return wasm64_qemu_ldst_exact_preprobe_compare_enabled;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_COMPARE");
    wasm64_qemu_ldst_exact_preprobe_compare_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_exact_preprobe_compare_enabled;
}

static bool
wasm64_target_workunit_miss_bypass_scaffold_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_miss_bypass_scaffold_enabled >= 0) {
        return wasm64_target_workunit_miss_bypass_scaffold_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_MISS_BYPASS_SCAFFOLD");
    if (js_value >= 0) {
        wasm64_target_workunit_miss_bypass_scaffold_enabled =
            js_value != 0;
        return wasm64_target_workunit_miss_bypass_scaffold_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_MISS_BYPASS_SCAFFOLD");
    wasm64_target_workunit_miss_bypass_scaffold_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_miss_bypass_scaffold_enabled;
}

static bool wasm64_target_workunit_force_miss_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_force_miss_enabled >= 0) {
        return wasm64_target_workunit_force_miss_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_FORCE_MISS");
    if (js_value >= 0) {
        wasm64_target_workunit_force_miss_enabled = js_value != 0;
        return wasm64_target_workunit_force_miss_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_FORCE_MISS");
    wasm64_target_workunit_force_miss_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_force_miss_enabled;
}

static bool wasm64_target_workunit_hit_passthrough_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_hit_passthrough_enabled >= 0) {
        return wasm64_target_workunit_hit_passthrough_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_HIT_PASSTHROUGH");
    if (js_value >= 0) {
        wasm64_target_workunit_hit_passthrough_enabled = js_value != 0;
        return wasm64_target_workunit_hit_passthrough_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_HIT_PASSTHROUGH");
    wasm64_target_workunit_hit_passthrough_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_hit_passthrough_enabled;
}

static bool wasm64_target_workunit_shadow_mem_slice_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_shadow_mem_slice_enabled >= 0) {
        return wasm64_target_workunit_shadow_mem_slice_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_SHADOW_MEM_SLICE");
    if (js_value >= 0) {
        wasm64_target_workunit_shadow_mem_slice_enabled = js_value != 0;
        return wasm64_target_workunit_shadow_mem_slice_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_SHADOW_MEM_SLICE");
    wasm64_target_workunit_shadow_mem_slice_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_shadow_mem_slice_enabled;
}

static bool wasm64_target_workunit_shadow_vec_prefix_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_shadow_vec_prefix_enabled >= 0) {
        return wasm64_target_workunit_shadow_vec_prefix_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_PREFIX");
    if (js_value >= 0) {
        wasm64_target_workunit_shadow_vec_prefix_enabled = js_value != 0;
        return wasm64_target_workunit_shadow_vec_prefix_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_PREFIX");
    wasm64_target_workunit_shadow_vec_prefix_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_shadow_vec_prefix_enabled;
}

static bool wasm64_target_workunit_shadow_vec_mid_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_shadow_vec_mid_enabled >= 0) {
        return wasm64_target_workunit_shadow_vec_mid_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_MID");
    if (js_value >= 0) {
        wasm64_target_workunit_shadow_vec_mid_enabled = js_value != 0;
        return wasm64_target_workunit_shadow_vec_mid_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_MID");
    wasm64_target_workunit_shadow_vec_mid_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_shadow_vec_mid_enabled;
}

static bool wasm64_target_workunit_shadow_vec_tail_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_shadow_vec_tail_enabled >= 0) {
        return wasm64_target_workunit_shadow_vec_tail_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_TAIL");
    if (js_value >= 0) {
        wasm64_target_workunit_shadow_vec_tail_enabled = js_value != 0;
        return wasm64_target_workunit_shadow_vec_tail_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_SHADOW_VEC_TAIL");
    wasm64_target_workunit_shadow_vec_tail_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_shadow_vec_tail_enabled;
}

static bool wasm64_target_workunit_authoritative_exit_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_authoritative_exit_enabled >= 0) {
        return wasm64_target_workunit_authoritative_exit_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_AUTHORITATIVE_EXIT");
    if (js_value >= 0) {
        wasm64_target_workunit_authoritative_exit_enabled = js_value != 0;
        return wasm64_target_workunit_authoritative_exit_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_AUTHORITATIVE_EXIT");
    wasm64_target_workunit_authoritative_exit_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_authoritative_exit_enabled;
}

static bool wasm64_target_workunit_taken_resume_current_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_taken_resume_current_enabled >= 0) {
        return wasm64_target_workunit_taken_resume_current_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT");
    if (js_value >= 0) {
        wasm64_target_workunit_taken_resume_current_enabled = js_value != 0;
        return wasm64_target_workunit_taken_resume_current_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT");
    wasm64_target_workunit_taken_resume_current_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_taken_resume_current_enabled;
}

static bool wasm64_target_workunit_taken_direct_loop_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_taken_direct_loop_enabled >= 0) {
        return wasm64_target_workunit_taken_direct_loop_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP");
    if (js_value >= 0) {
        wasm64_target_workunit_taken_direct_loop_enabled = js_value != 0;
        return wasm64_target_workunit_taken_direct_loop_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP");
    wasm64_target_workunit_taken_direct_loop_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_taken_direct_loop_enabled;
}

static bool
wasm64_target_workunit_direct_loop_exit_on_budget_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_direct_loop_exit_on_budget_enabled >= 0) {
        return wasm64_target_workunit_direct_loop_exit_on_budget_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_DIRECT_LOOP_EXIT_ON_BUDGET");
    if (js_value >= 0) {
        wasm64_target_workunit_direct_loop_exit_on_budget_enabled =
            js_value != 0;
        return wasm64_target_workunit_direct_loop_exit_on_budget_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_DIRECT_LOOP_EXIT_ON_BUDGET");
    wasm64_target_workunit_direct_loop_exit_on_budget_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_direct_loop_exit_on_budget_enabled;
}

static bool wasm64_target_workunit_local_v128_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_local_v128_enabled >= 0) {
        return wasm64_target_workunit_local_v128_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128");
    if (js_value >= 0) {
        wasm64_target_workunit_local_v128_enabled = js_value != 0;
        return wasm64_target_workunit_local_v128_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128");
    wasm64_target_workunit_local_v128_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_local_v128_enabled;
}

static int wasm64_target_workunit_local_v128_batch_for_codegen(void)
{
    uint64_t value = 0;
    int32_t js_value;

    if (wasm64_target_workunit_local_v128_batch_count >= 0) {
        return wasm64_target_workunit_local_v128_batch_count;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_BATCH");
    if (js_value >= 0) {
        value = js_value;
    } else {
        wasm64_target_read_u64_env(
            "QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_BATCH", &value);
    }

    if (value < 2) {
        wasm64_target_workunit_local_v128_batch_count = 0;
    } else if (value > 8) {
        wasm64_target_workunit_local_v128_batch_count = 8;
    } else {
        wasm64_target_workunit_local_v128_batch_count = value;
    }
    return wasm64_target_workunit_local_v128_batch_count;
}

static bool wasm64_target_workunit_local_v128_const_hoist_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_local_v128_const_hoist_enabled >= 0) {
        return wasm64_target_workunit_local_v128_const_hoist_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_CONST_HOIST");
    if (js_value >= 0) {
        wasm64_target_workunit_local_v128_const_hoist_enabled =
            js_value != 0;
        return wasm64_target_workunit_local_v128_const_hoist_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_CONST_HOIST");
    wasm64_target_workunit_local_v128_const_hoist_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_local_v128_const_hoist_enabled;
}

static bool wasm64_target_workunit_local_v128_direct_body_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_target_workunit_local_v128_direct_body_enabled >= 0) {
        return wasm64_target_workunit_local_v128_direct_body_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_DIRECT_BODY");
    if (js_value >= 0) {
        wasm64_target_workunit_local_v128_direct_body_enabled =
            js_value != 0;
        return wasm64_target_workunit_local_v128_direct_body_enabled;
    }

    env = getenv("QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_DIRECT_BODY");
    wasm64_target_workunit_local_v128_direct_body_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_target_workunit_local_v128_direct_body_enabled;
}

static bool wasm64_other_target_workunit_scaffold_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_scaffold_enabled >= 0) {
        return wasm64_other_target_workunit_scaffold_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_SCAFFOLD");
    if (js_value >= 0) {
        wasm64_other_target_workunit_scaffold_enabled = js_value != 0;
        return wasm64_other_target_workunit_scaffold_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_SCAFFOLD");
    wasm64_other_target_workunit_scaffold_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_scaffold_enabled;
}

static bool wasm64_other_target_workunit_scaffold_for_tb(TCGContext *s)
{
    uint64_t pc;

    if (!wasm64_other_target_workunit_scaffold_for_codegen()) {
        return false;
    }
    if (!wasm64_other_target_workunit_pc_initialized) {
        wasm64_other_target_workunit_pc_initialized = 1;
        if (wasm64_target_read_u64_env("QEMU_WASM64_OTHER_TARGET_WORKUNIT_PC",
                                       &pc)) {
            wasm64_other_target_workunit_pc = pc;
        }
    }
    return s->gen_pc_start == wasm64_other_target_workunit_pc;
}

static bool wasm64_other_target_workunit_preprobe_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_preprobe_enabled >= 0) {
        return wasm64_other_target_workunit_preprobe_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_PREPROBE");
    if (js_value >= 0) {
        wasm64_other_target_workunit_preprobe_enabled = js_value != 0;
        return wasm64_other_target_workunit_preprobe_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_PREPROBE");
    wasm64_other_target_workunit_preprobe_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_preprobe_enabled;
}

static bool wasm64_other_target_workunit_shadow_loads_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_shadow_loads_enabled >= 0) {
        return wasm64_other_target_workunit_shadow_loads_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_SHADOW_LOADS");
    if (js_value >= 0) {
        wasm64_other_target_workunit_shadow_loads_enabled = js_value != 0;
        return wasm64_other_target_workunit_shadow_loads_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_SHADOW_LOADS");
    wasm64_other_target_workunit_shadow_loads_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_shadow_loads_enabled;
}

static bool wasm64_other_target_workunit_store_state_exit_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_store_state_exit_enabled >= 0) {
        return wasm64_other_target_workunit_store_state_exit_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_STORE_STATE_EXIT");
    if (js_value >= 0) {
        wasm64_other_target_workunit_store_state_exit_enabled = js_value != 0;
        return wasm64_other_target_workunit_store_state_exit_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_STORE_STATE_EXIT");
    wasm64_other_target_workunit_store_state_exit_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_store_state_exit_enabled;
}

static bool
wasm64_other_target_workunit_taken_resume_current_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_taken_resume_current_enabled >= 0) {
        return wasm64_other_target_workunit_taken_resume_current_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT");
    if (js_value >= 0) {
        wasm64_other_target_workunit_taken_resume_current_enabled = js_value != 0;
        return wasm64_other_target_workunit_taken_resume_current_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT");
    wasm64_other_target_workunit_taken_resume_current_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_taken_resume_current_enabled;
}

static bool
wasm64_other_target_workunit_taken_direct_loop_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_other_target_workunit_taken_direct_loop_enabled >= 0) {
        return wasm64_other_target_workunit_taken_direct_loop_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP");
    if (js_value >= 0) {
        wasm64_other_target_workunit_taken_direct_loop_enabled = js_value != 0;
        return wasm64_other_target_workunit_taken_direct_loop_enabled;
    }

    env = getenv("QEMU_WASM64_OTHER_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP");
    wasm64_other_target_workunit_taken_direct_loop_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_other_target_workunit_taken_direct_loop_enabled;
}

static bool wasm64_postdiff_workunit_stats_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_workunit_stats_enabled >= 0) {
        return wasm64_postdiff_workunit_stats_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_WORKUNIT_STATS");
    if (js_value >= 0) {
        wasm64_postdiff_workunit_stats_enabled = js_value != 0;
        return wasm64_postdiff_workunit_stats_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_WORKUNIT_STATS");
    wasm64_postdiff_workunit_stats_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_workunit_stats_enabled;
}

static void wasm64_postdiff_workunit_init_pcs(void)
{
    if (wasm64_postdiff_workunit_pc_initialized) {
        return;
    }

    wasm64_postdiff_workunit_pc_initialized = 1;
    wasm64_target_read_u64_env("QEMU_WASM64_POSTDIFF_WORKUNIT_PC0",
                               &wasm64_postdiff_workunit_pc0);
    wasm64_target_read_u64_env("QEMU_WASM64_POSTDIFF_WORKUNIT_PC1",
                               &wasm64_postdiff_workunit_pc1);
    wasm64_target_read_u64_env("QEMU_WASM64_POSTDIFF_WORKUNIT_PC2",
                               &wasm64_postdiff_workunit_pc2);
}

static int wasm64_postdiff_workunit_tag_for_tb(TCGContext *s)
{
    if (!wasm64_postdiff_workunit_stats_for_codegen()) {
        return 0;
    }

    wasm64_postdiff_workunit_init_pcs();
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc0) {
        return 1;
    }
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc1) {
        return 2;
    }
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc2) {
        return 3;
    }
    return 0;
}

static bool wasm64_postdiff_exact_template_probe_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_exact_template_probe_enabled >= 0) {
        return wasm64_postdiff_exact_template_probe_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_PROBE");
    if (js_value >= 0) {
        wasm64_postdiff_exact_template_probe_enabled = js_value != 0;
        return wasm64_postdiff_exact_template_probe_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_PROBE");
    wasm64_postdiff_exact_template_probe_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_exact_template_probe_enabled;
}

static bool wasm64_postdiff_exact_template_fastpath_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_exact_template_fastpath_enabled >= 0) {
        return wasm64_postdiff_exact_template_fastpath_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH");
    if (js_value >= 0) {
        wasm64_postdiff_exact_template_fastpath_enabled = js_value != 0;
        return wasm64_postdiff_exact_template_fastpath_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH");
    wasm64_postdiff_exact_template_fastpath_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_exact_template_fastpath_enabled;
}

static bool wasm64_postdiff_exact_template_fastpath_pc2_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_exact_template_fastpath_pc2_enabled >= 0) {
        return wasm64_postdiff_exact_template_fastpath_pc2_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH_PC2");
    if (js_value >= 0) {
        wasm64_postdiff_exact_template_fastpath_pc2_enabled = js_value != 0;
        return wasm64_postdiff_exact_template_fastpath_pc2_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH_PC2");
    if (env && *env) {
        wasm64_postdiff_exact_template_fastpath_pc2_enabled =
            strcmp(env, "0") != 0;
    } else {
        wasm64_postdiff_exact_template_fastpath_pc2_enabled = true;
    }
    return wasm64_postdiff_exact_template_fastpath_pc2_enabled;
}

static bool wasm64_postdiff_5b11ba_direct_body_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_5b11ba_direct_body_enabled >= 0) {
        return wasm64_postdiff_5b11ba_direct_body_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_5B11BA_DIRECT_BODY");
    if (js_value >= 0) {
        wasm64_postdiff_5b11ba_direct_body_enabled = js_value != 0;
        return wasm64_postdiff_5b11ba_direct_body_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_5B11BA_DIRECT_BODY");
    wasm64_postdiff_5b11ba_direct_body_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_5b11ba_direct_body_enabled;
}

static bool wasm64_postdiff_5b11dd_staged_preprobe_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_5b11dd_staged_preprobe_enabled >= 0) {
        return wasm64_postdiff_5b11dd_staged_preprobe_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_5B11DD_STAGED_PREPROBE");
    if (js_value >= 0) {
        wasm64_postdiff_5b11dd_staged_preprobe_enabled = js_value != 0;
        return wasm64_postdiff_5b11dd_staged_preprobe_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_5B11DD_STAGED_PREPROBE");
    wasm64_postdiff_5b11dd_staged_preprobe_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_5b11dd_staged_preprobe_enabled;
}

static bool wasm64_postdiff_5b11dd_direct_body_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_5b11dd_direct_body_enabled >= 0) {
        return wasm64_postdiff_5b11dd_direct_body_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY");
    if (js_value >= 0) {
        wasm64_postdiff_5b11dd_direct_body_enabled = js_value != 0;
        return wasm64_postdiff_5b11dd_direct_body_enabled;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY");
    wasm64_postdiff_5b11dd_direct_body_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_5b11dd_direct_body_enabled;
}

static bool wasm64_postdiff_pc2_clone_progress_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_pc2_clone_progress_enabled >= 0) {
        return wasm64_postdiff_pc2_clone_progress_enabled != 0;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_PC2_CLONE_PROGRESS_STATS");
    if (js_value >= 0) {
        wasm64_postdiff_pc2_clone_progress_enabled = js_value != 0;
        return wasm64_postdiff_pc2_clone_progress_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_PC2_CLONE_PROGRESS_STATS");
    wasm64_postdiff_pc2_clone_progress_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_pc2_clone_progress_enabled != 0;
}

static bool wasm64_postdiff_pc2_taken_resume_current_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_pc2_taken_resume_current_enabled >= 0) {
        return wasm64_postdiff_pc2_taken_resume_current_enabled != 0;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_PC2_TAKEN_RESUME_CURRENT");
    if (js_value >= 0) {
        wasm64_postdiff_pc2_taken_resume_current_enabled = js_value != 0;
        return wasm64_postdiff_pc2_taken_resume_current_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_PC2_TAKEN_RESUME_CURRENT");
    wasm64_postdiff_pc2_taken_resume_current_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_pc2_taken_resume_current_enabled != 0;
}

static bool wasm64_postdiff_pc2_taken_direct_loop_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_pc2_taken_direct_loop_enabled >= 0) {
        return wasm64_postdiff_pc2_taken_direct_loop_enabled != 0;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_PC2_TAKEN_DIRECT_LOOP");
    if (js_value >= 0) {
        wasm64_postdiff_pc2_taken_direct_loop_enabled = js_value != 0;
        return wasm64_postdiff_pc2_taken_direct_loop_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_PC2_TAKEN_DIRECT_LOOP");
    wasm64_postdiff_pc2_taken_direct_loop_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_pc2_taken_direct_loop_enabled != 0;
}

static bool wasm64_postdiff_pc2_direct_loop_exit_on_budget_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled >= 0) {
        return wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled != 0;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_PC2_DIRECT_LOOP_EXIT_ON_BUDGET");
    if (js_value >= 0) {
        wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled =
            js_value != 0;
        return wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_PC2_DIRECT_LOOP_EXIT_ON_BUDGET");
    wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_pc2_direct_loop_exit_on_budget_enabled != 0;
}

static bool wasm64_postdiff_fastpath_fallthrough_clean_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_fastpath_fallthrough_clean_enabled >= 0) {
        return wasm64_postdiff_fastpath_fallthrough_clean_enabled != 0;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_POSTDIFF_FASTPATH_FALLTHROUGH_CLEAN");
    if (js_value >= 0) {
        wasm64_postdiff_fastpath_fallthrough_clean_enabled = js_value != 0;
        return wasm64_postdiff_fastpath_fallthrough_clean_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_FASTPATH_FALLTHROUGH_CLEAN");
    wasm64_postdiff_fastpath_fallthrough_clean_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_postdiff_fastpath_fallthrough_clean_enabled != 0;
}

static int wasm64_postdiff_exact_probe_tag_for_tb(TCGContext *s)
{
    if (!wasm64_postdiff_exact_template_probe_for_codegen()) {
        return 0;
    }

    wasm64_postdiff_workunit_init_pcs();
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc0) {
        return 1;
    }
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc1) {
        return 2;
    }
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc2) {
        return 3;
    }
    return 0;
}

static int wasm64_postdiff_exact_fastpath_tag_for_tb(TCGContext *s)
{
    if (!wasm64_postdiff_exact_template_fastpath_for_codegen()) {
        return 0;
    }

    wasm64_postdiff_workunit_init_pcs();
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc1) {
        return 2;
    }
    if (s->gen_pc_start == wasm64_postdiff_workunit_pc2 &&
        wasm64_postdiff_exact_template_fastpath_pc2_for_codegen()) {
        return 3;
    }
    if (wasm64_postdiff_5b11ba_direct_body_for_codegen() &&
        s->gen_pc_start == wasm64_postdiff_workunit_pc1 + 0x9a) {
        return 4;
    }
    return 0;
}

static void
wasm64_qemu_ldst_exact_preprobe_env_offsets(uint64_t *rax_offset,
                                            uint64_t *rdx_offset)
{
    if (!wasm64_qemu_ldst_exact_preprobe_env_offsets_initialized) {
        wasm64_qemu_ldst_exact_preprobe_env_offsets_initialized = 1;
        wasm64_target_read_u64_env(
            "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_ENV_RAX_OFFSET",
            &wasm64_qemu_ldst_exact_preprobe_env_rax_offset);
        wasm64_target_read_u64_env(
            "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_ENV_RDX_OFFSET",
            &wasm64_qemu_ldst_exact_preprobe_env_rdx_offset);
    }

    *rax_offset = wasm64_qemu_ldst_exact_preprobe_env_rax_offset;
    *rdx_offset = wasm64_qemu_ldst_exact_preprobe_env_rdx_offset;
}

static bool wasm64_qemu_ldst_exact_preprobe_enabled_for_tb(TCGContext *s)
{
    uint64_t pc;

    if (!wasm64_qemu_ldst_exact_preprobe_enabled_for_codegen()) {
        return false;
    }
    if (!wasm64_qemu_ldst_exact_preprobe_pc_initialized) {
        wasm64_qemu_ldst_exact_preprobe_pc_initialized = 1;
        if (wasm64_target_read_u64_env(
                "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_PC", &pc)) {
            wasm64_qemu_ldst_exact_preprobe_pc = pc;
        }
    }
    return s->gen_pc_start == wasm64_qemu_ldst_exact_preprobe_pc;
}

static void tcg_wasm_out_qemu_st_direct_offset(
    TCGContext *s, TCGReg lo, uint8_t base, MemOp opc,
    uint32_t host_offset);
static void tcg_wasm_out_qemu_ld_direct_local(
    TCGContext *s, uint8_t result_local, uint8_t base, MemOp opc);

static bool wasm64_qemu_ldst_exact_preprobe_consume_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_exact_preprobe_enabled_for_tb(s) &&
        wasm64_qemu_ldst_exact_preprobe_env_regs_enabled_for_codegen() &&
        wasm64_qemu_ldst_exact_preprobe_consume_enabled_for_codegen();
}

static bool wasm64_qemu_ldst_exact_preprobe_compare_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_exact_preprobe_enabled_for_tb(s) &&
        wasm64_qemu_ldst_exact_preprobe_stats_enabled_for_codegen() &&
        wasm64_qemu_ldst_exact_preprobe_env_regs_enabled_for_codegen() &&
        wasm64_qemu_ldst_exact_preprobe_compare_enabled_for_codegen();
}

static bool wasm64_target_workunit_miss_bypass_scaffold_for_tb(TCGContext *s)
{
    return wasm64_qemu_ldst_exact_preprobe_enabled_for_tb(s) &&
        wasm64_qemu_ldst_exact_preprobe_env_regs_enabled_for_codegen() &&
        wasm64_target_workunit_miss_bypass_scaffold_enabled_for_codegen();
}

static bool wasm64_force_qemu_ldst_helper(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_helper_enabled >= 0) {
        return wasm64_qemu_ldst_helper_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env("QEMU_WASM64_QEMU_LDST_HELPER");
    if (js_value >= 0) {
        wasm64_qemu_ldst_helper_enabled = js_value != 0;
        return wasm64_qemu_ldst_helper_enabled;
    }
    env = getenv("QEMU_WASM64_QEMU_LDST_HELPER");
    wasm64_qemu_ldst_helper_enabled = env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_helper_enabled;
}

static bool wasm64_qemu_ldst_stats_enabled_for_codegen(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_stats_enabled >= 0) {
        return wasm64_qemu_ldst_stats_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env("QEMU_WASM64_QEMU_LDST_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_stats_enabled = js_value != 0;
        return wasm64_qemu_ldst_stats_enabled;
    }
    env = getenv("QEMU_WASM64_QEMU_LDST_STATS");
    wasm64_qemu_ldst_stats_enabled = env && *env && strcmp(env, "0") != 0;
    return wasm64_qemu_ldst_stats_enabled;
}

static bool wasm64_inline_gvec_simd(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_inline_gvec_simd_enabled >= 0) {
        return wasm64_inline_gvec_simd_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env("QEMU_WASM64_INLINE_GVEC_OPS");
    if (js_value >= 0) {
        wasm64_inline_gvec_simd_enabled = js_value != 0;
        return wasm64_inline_gvec_simd_enabled;
    }
    env = getenv("QEMU_WASM64_INLINE_GVEC_OPS");
    wasm64_inline_gvec_simd_enabled = env && *env && strcmp(env, "0") != 0;
    return wasm64_inline_gvec_simd_enabled;
}

static bool wasm64_inline_gvec_no_fallback(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_inline_gvec_no_fallback_enabled >= 0) {
        return wasm64_inline_gvec_no_fallback_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env(
        "QEMU_WASM64_INLINE_GVEC_NO_FALLBACK");
    if (js_value >= 0) {
        wasm64_inline_gvec_no_fallback_enabled = js_value != 0;
        return wasm64_inline_gvec_no_fallback_enabled;
    }
    env = getenv("QEMU_WASM64_INLINE_GVEC_NO_FALLBACK");
    wasm64_inline_gvec_no_fallback_enabled =
        env && *env && strcmp(env, "0") != 0;
    return wasm64_inline_gvec_no_fallback_enabled;
}

static bool wasm64_inline_xmm_simd(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_inline_xmm_simd_enabled >= 0) {
        return wasm64_inline_xmm_simd_enabled;
    }

    js_value = tcg_wasm64_target_js_int_env("QEMU_WASM64_INLINE_XMM_SIMD");
    if (js_value >= 0) {
        wasm64_inline_xmm_simd_enabled = js_value != 0;
        return wasm64_inline_xmm_simd_enabled;
    }
    js_value = tcg_wasm64_target_js_int_env("QEMU_WASM64_INLINE_GVEC_SIMD");
    if (js_value >= 0) {
        wasm64_inline_xmm_simd_enabled = js_value != 0;
        return wasm64_inline_xmm_simd_enabled;
    }
    env = getenv("QEMU_WASM64_INLINE_XMM_SIMD");
    if (env && *env) {
        wasm64_inline_xmm_simd_enabled = strcmp(env, "0") != 0;
        return wasm64_inline_xmm_simd_enabled;
    }
    env = getenv("QEMU_WASM64_INLINE_GVEC_SIMD");
    wasm64_inline_xmm_simd_enabled = env && *env && strcmp(env, "0") != 0;
    return wasm64_inline_xmm_simd_enabled;
}

static int64_t get_helper_idx(TCGContext *s, intptr_t helper_idx_on_qemu)
{
    uint32_t idx = HELPER_IDX_START;
    HelperInfo *e;

    QSIMPLEQ_FOREACH(e, &helpers, entry) {
        if (e->idx_on_qemu == helper_idx_on_qemu) {
            return idx;
        }
        idx++;
    }
    return -1;
}

static void tcg_wasm_out_handle_unwinding(TCGContext *s)
{
    tcg_wasm_out_op_idx(s, OPC_CALL, CHECK_UNWINDING_IDX);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    /* returns if unwinding */
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_op(s, OPC_END);
}

static void tcg_wasm_out_qemu_helper_call_boundary(TCGContext *s)
{
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_store_after_load_helper_split(TCGContext *s)
{
    if (!wasm64_tcg_split_store_after_load_helper() ||
        !wasm64_current_tb_seen_load_mmu_helper) {
        return;
    }

    /*
     * Split before the store operation, not after the load helper.  The
     * resumed block recomputes the store address/value from globals instead
     * of relying on Wasm locals surviving an outer-loop return.
     */
    wasm64_current_tb_seen_load_mmu_helper = false;
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_helper_return_checkpoint(TCGContext *s)
{
    if (!wasm64_tcg_exit_after_helper_call()) {
        return;
    }

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_helper_return_checkpoint_if_miss(TCGContext *s,
                                                          uint8_t hit_var)
{
    if (!wasm64_tcg_exit_after_helper_call()) {
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_load_helper_global_checkpoint(TCGContext *s)
{
    if (!wasm64_tcg_exit_after_load_helper_global()) {
        return;
    }

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_load_helper_global_checkpoint_if_miss(TCGContext *s,
                                                               uint8_t hit_var)
{
    if (!wasm64_tcg_exit_after_load_helper_global()) {
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_load_helper_global_in_miss_checkpoint(TCGContext *s)
{
    if (!wasm64_tcg_exit_after_load_helper_global_in_miss()) {
        return;
    }

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_load_helper_global_in_miss_checkpoint_end_if(
    TCGContext *s)
{
    if (wasm64_tcg_exit_after_load_helper_global_in_miss()) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
        tcg_wasm_out_op_const(s, OPC_I64_CONST,
                              (intptr_t)WASM64_TB_RESUME_CURRENT);
        tcg_wasm_out_op(s, OPC_RETURN);
        tcg_wasm_out_op(s, OPC_END);
        tcg_wasm_out_new_block(s);
    } else {
        tcg_wasm_out_op(s, OPC_END);
    }
}

static void tcg_wasm_out_store_helper_return_checkpoint(TCGContext *s)
{
    if (!wasm64_tcg_exit_after_store_helper_call() &&
        !wasm64_tcg_exit_after_helper_call()) {
        return;
    }

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_store_helper_return_checkpoint_if_miss(TCGContext *s,
                                                                uint8_t hit_var)
{
    if (!wasm64_tcg_exit_after_store_helper_call() &&
        !wasm64_tcg_exit_after_helper_call()) {
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_new_block(s);
}

static void tcg_wasm_out_call(TCGContext *s, intptr_t func,
                              const TCGHelperInfo *info)
{
    intptr_t ofs;
    int64_t func_idx;
    WasmSimdInsn inline_simd_op;

    /*
     * XMM inlines have no helper fallback, so keep unused helpers out of the
     * import table and TB helper-name metadata.
     */
    if (tcg_wasm_try_inline_xmm_simd_call(s, info->name)) {
        return;
    }

    /*
     * Diagnostic only: hot gvec SIMD descs have been observed as 0x201.  When
     * explicitly requested, emit that path without registering an unused helper
     * fallback so the import table and TB metadata expose the next residual.
     */
    if (tcg_wasm_try_inline_gvec_simd_no_fallback_call(s, info->name)) {
        return;
    }

    func_idx = get_helper_idx(s, func);
    if (func_idx < 0) {
        func_idx = register_helper(s, func, info->name);
        gen_func_type_call(s, info);
    }

    if (tcg_wasm_helper_is_inline_gvec_simd(info->name, &inline_simd_op)) {
        tcg_wasm64_record_last_out_op_call(
            func_idx, info->name, WASM64_OP_ARG_CALL_INLINE_GVEC_FALLBACK);
        tcg_wasm_out_inline_gvec_simd_call(s, info, func_idx, inline_simd_op);
        return;
    }

    tcg_wasm64_record_last_out_op_call(
        func_idx, info->name, WASM64_OP_ARG_CALL_HELPER);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(tci_tb_ptr));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (uint64_t)s->code_ptr);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);

    /*
     * update the block index so that the possible rewinding will
     * skip this block
     */
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    gen_call(s, info, func_idx);
    tcg_wasm_out_handle_unwinding(s);
}

static void gen_func_type_qemu_ld(TCGContext *s, uint32_t oi)
{
    types_buf_out8(0x60);
    types_buf_out8(0x4);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x7e);
    types_buf_out8(0x7f);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x1);
    types_buf_out8(0x7e);
}

static void gen_func_type_qemu_st(TCGContext *s, uint32_t oi)
{
    MemOp mop = get_memop(oi);

    types_buf_out8(0x60);
    types_buf_out8(0x5);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x7e);
    switch (mop & MO_SSIZE) {
    case MO_UQ:
        types_buf_out8(0x7e);
        break;
    default:
        types_buf_out8(0x7f);
        break;
    }
    types_buf_out8(0x7f);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x0);
}

static void gen_func_type_qemu_ld16(TCGContext *s)
{
    types_buf_out8(0x60);
    types_buf_out8(0x5);
    types_buf_out8(PTR_TYPE); /* hidden Int128 return buffer */
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x7e);
    types_buf_out8(0x7f);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x0);
}

static void gen_func_type_qemu_st16(TCGContext *s)
{
    types_buf_out8(0x60);
    types_buf_out8(0x6);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x7e);
    types_buf_out8(0x7e); /* Int128 low half */
    types_buf_out8(0x7e); /* Int128 high half */
    types_buf_out8(0x7f);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x0);
}

static void gen_func_type_postdiff_pc2_clone_progress(TCGContext *s)
{
    (void)s;
    types_buf_out8(0x60);
    types_buf_out8(0x2);
    types_buf_out8(PTR_TYPE);
    types_buf_out8(0x7f);
    types_buf_out8(0x0);
}

static void *qemu_ld_helper_ptr(uint32_t oi)
{
    MemOp mop = get_memop(oi);
    switch (mop & MO_SSIZE) {
    case MO_UB:
        return helper_ldub_mmu;
    case MO_SB:
        return helper_ldsb_mmu;
    case MO_UW:
        return helper_lduw_mmu;
    case MO_SW:
        return helper_ldsw_mmu;
    case MO_UL:
        return helper_ldul_mmu;
    case MO_SL:
        return helper_ldsl_mmu;
    case MO_UQ:
        return helper_ldq_mmu;
    default:
        g_assert_not_reached();
    }
}

static const char *qemu_ld_helper_name(uint32_t oi)
{
    MemOp mop = get_memop(oi);
    switch (mop & MO_SSIZE) {
    case MO_UB:
        return "helper_ldub_mmu";
    case MO_SB:
        return "helper_ldsb_mmu";
    case MO_UW:
        return "helper_lduw_mmu";
    case MO_SW:
        return "helper_ldsw_mmu";
    case MO_UL:
        return "helper_ldul_mmu";
    case MO_SL:
        return "helper_ldsl_mmu";
    case MO_UQ:
        return "helper_ldq_mmu";
    default:
        g_assert_not_reached();
    }
}

#define MIN_TLB_MASK_TABLE_OFS INT_MIN

static void tcg_wasm_out_guest_addr(TCGContext *s, TCGReg addr_reg,
                                    uint32_t offset)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(addr_reg));
    if (offset) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, offset);
        tcg_wasm_out_op(s, OPC_I64_ADD);
    }
}

static void tcg_wasm_out_guest_addr_local(TCGContext *s, uint8_t addr_local,
                                          uint32_t offset)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, addr_local);
    if (offset) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, offset);
        tcg_wasm_out_op(s, OPC_I64_ADD);
    }
}

static void tcg_wasm_out_guest_addr_source(TCGContext *s, uint8_t addr_source,
                                           bool addr_source_is_local,
                                           uint32_t offset)
{
    if (addr_source_is_local) {
        tcg_wasm_out_guest_addr_local(s, addr_source, offset);
    } else {
        tcg_wasm_out_guest_addr(s, addr_source, offset);
    }
}

static void prepare_host_addr_wasm_source_to_locals(
    TCGContext *s, uint8_t hit_var, uint8_t entry_var, uint8_t host_var,
    uint8_t addr_source, bool addr_source_is_local, MemOpIdx oi, bool is_ld,
    uint32_t addr_offset)
{
    MemOp opc = get_memop(oi);
    TCGAtomAlign aa;
    unsigned a_mask;
    unsigned s_bits = opc & MO_SIZE;
    unsigned s_mask = (1u << s_bits) - 1;
    int mem_index = get_mmuidx(oi);
    int fast_ofs = tlb_mask_table_ofs(s, mem_index);
    int mask_ofs = fast_ofs + offsetof(CPUTLBDescFast, mask);
    int table_ofs = fast_ofs + offsetof(CPUTLBDescFast, table);
    int add_off = offsetof(CPUTLBEntry, addend);
    tcg_target_long compare_mask;
    int offset;

    if (!tcg_use_softmmu) {
        g_assert_not_reached();
    }

    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, hit_var);

    aa = atom_and_align_for_opc(s, opc, MO_ATOM_IFALIGN, false);
    a_mask = (1u << aa.align) - 1;

    /* Get the CPUTLBEntry offset */
    tcg_wasm_out_guest_addr_source(s, addr_source, addr_source_is_local,
                                   addr_offset);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          TARGET_PAGE_BITS - CPU_TLB_ENTRY_BITS);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    offset = tcg_wasm_out_norm_ptr(s, mask_ofs);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, offset);
    tcg_wasm_out_op(s, OPC_I64_AND);

    /* Get the pointer to the target CPUTLBEntry */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    offset = tcg_wasm_out_norm_ptr(s, table_ofs);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, offset);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, entry_var);

    /* Load the tlb copmarator */
    offset = tcg_wasm_out_norm_ptr(s, is_ld ? offsetof(CPUTLBEntry, addr_read)
                                   : offsetof(CPUTLBEntry, addr_write));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, offset);

    /*
     * For aligned accesses, we check the first byte and include the
     * alignment bits within the address.  For unaligned access, we
     * check that we don't cross pages using the address of the last
     * byte of the access.
     */
    tcg_wasm_out_guest_addr_source(s, addr_source, addr_source_is_local,
                                   addr_offset);
    if (a_mask < s_mask) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, s_mask - a_mask);
        tcg_wasm_out_op(s, OPC_I64_ADD);
    }
    compare_mask = (uint64_t)TARGET_PAGE_MASK | a_mask;
    tcg_wasm_out_op_const(s, OPC_I64_CONST, compare_mask);
    tcg_wasm_out_op(s, OPC_I64_AND);

    /* Compare masked address with the TLB entry. */
    tcg_wasm_out_op(s, OPC_I64_EQ);

    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);

    /* TLB Hit - translate address using addend.  */
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, entry_var);
    offset = tcg_wasm_out_norm_ptr(s, add_off);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, offset);
    tcg_wasm_out_guest_addr_source(s, addr_source, addr_source_is_local,
                                   addr_offset);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, host_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, hit_var);

    tcg_wasm_out_op(s, OPC_END);
}

static void prepare_host_addr_wasm_to_locals(TCGContext *s, uint8_t hit_var,
                                             uint8_t entry_var,
                                             uint8_t host_var,
                                             TCGReg addr_reg, MemOpIdx oi,
                                             bool is_ld,
                                             uint32_t addr_offset)
{
    prepare_host_addr_wasm_source_to_locals(s, hit_var, entry_var, host_var,
                                            addr_reg, false, oi, is_ld,
                                            addr_offset);
}

static void prepare_host_addr_wasm_local_to_locals(TCGContext *s,
                                                   uint8_t hit_var,
                                                   uint8_t entry_var,
                                                   uint8_t host_var,
                                                   uint8_t addr_local,
                                                   MemOpIdx oi, bool is_ld,
                                                   uint32_t addr_offset)
{
    prepare_host_addr_wasm_source_to_locals(s, hit_var, entry_var, host_var,
                                            addr_local, true, oi, is_ld,
                                            addr_offset);
}

static uint8_t prepare_host_addr_wasm(TCGContext *s, uint8_t *hit_var,
                                      TCGReg addr_reg, MemOpIdx oi,
                                      bool is_ld, uint32_t addr_offset)
{
    *hit_var = TMP32_LOCAL_0_IDX;
    prepare_host_addr_wasm_to_locals(s, *hit_var, TMP64_LOCAL_0_IDX,
                                     TMP64_LOCAL_1_IDX, addr_reg, oi, is_ld,
                                     addr_offset);

    return TMP64_LOCAL_1_IDX;
}

static void tcg_wasm_out_qemu_ldst_counter_inc(TCGContext *s,
                                               uint64_t *counter);
static void wasm64_exact_preprobe_stat_inc(TCGContext *s,
                                           enum Wasm64ExactPreprobeStat stat);

static void wasm64_exact_preprobe_accumulate_hit(TCGContext *s)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
}

static void wasm64_exact_preprobe_count_result(TCGContext *s)
{
    if (!wasm64_qemu_ldst_exact_preprobe_stats_enabled_for_codegen()) {
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I64_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[WASM64_EXACT_PREPROBE_MISS]);
    tcg_wasm_out_op(s, OPC_ELSE);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[WASM64_EXACT_PREPROBE_ALL_HIT]);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_exact_preprobe_load_env_i64_to_local(TCGContext *s,
                                                        uint8_t local,
                                                        uint64_t env_offset)
{
    intptr_t offset;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    offset = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void wasm64_emit_target_pc_exact_preprobe_env_regs(TCGContext *s,
                                                         MemOpIdx oi)
{
    uint64_t rax_offset;
    uint64_t rdx_offset;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);

    /*
     * The target x86_64 block uses guest RAX for the first 16-byte load and
     * guest RDX for the second load and final store.  Read architectural state
     * from env at TB entry; backend TCGReg operands are not live there.
     */
    wasm64_exact_preprobe_load_env_i64_to_local(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, rax_offset);
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX,
        oi, true, 0);
    wasm64_exact_preprobe_accumulate_hit(s);

    wasm64_exact_preprobe_load_env_i64_to_local(
        s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, rdx_offset);
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX,
        EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, oi, true, 0);
    wasm64_exact_preprobe_accumulate_hit(s);

    wasm64_exact_preprobe_load_env_i64_to_local(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, rdx_offset);
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX,
        EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, oi, false, 0);
    wasm64_exact_preprobe_accumulate_hit(s);
}

static void wasm64_emit_target_pc_exact_preprobe_scaffold(TCGContext *s)
{
    MemOpIdx oi = make_memop_idx(MO_128 | MO_ATOM_NONE | MO_UNALN, 2);

    if (!wasm64_qemu_ldst_exact_preprobe_enabled_for_tb(s)) {
        return;
    }

    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);

    if (wasm64_qemu_ldst_exact_preprobe_env_regs_enabled_for_codegen()) {
        wasm64_emit_target_pc_exact_preprobe_env_regs(s, oi);
    } else {
        prepare_host_addr_wasm_to_locals(
            s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
            EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, TCG_REG_R2, oi, true, 0);
        wasm64_exact_preprobe_accumulate_hit(s);

        prepare_host_addr_wasm_to_locals(
            s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
            EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, TCG_REG_R6, oi, true, 0);
        wasm64_exact_preprobe_accumulate_hit(s);

        prepare_host_addr_wasm_to_locals(
            s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
            EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, TCG_REG_R4, oi, false, 0);
        wasm64_exact_preprobe_accumulate_hit(s);
    }
    wasm64_exact_preprobe_count_result(s);
}

static void wasm64_emit_v128_copy_from_host_local_to_env(
    TCGContext *s, uint8_t host_local, intptr_t env_offset)
{
    intptr_t dst_ofs;
    intptr_t src_ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    dst_ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, host_local);
    src_ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, src_ofs);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, dst_ofs);
}

static void wasm64_emit_v128_load_env(TCGContext *s, intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);
}

static void wasm64_emit_i64_load_env_to_local(TCGContext *s, uint8_t local,
                                              intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void wasm64_emit_i64_store_local_to_env(TCGContext *s, uint8_t local,
                                               intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static void wasm64_emit_i32_store_local_to_env(TCGContext *s, uint8_t local,
                                               intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, ofs);
}

static void wasm64_emit_i64_load_env_to_global(TCGContext *s, TCGReg dst,
                                               intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(dst));
}

static void wasm64_emit_i64_store_const_to_env(TCGContext *s, uint64_t value,
                                               intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, value);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static void wasm64_emit_i32_store_const_to_env(TCGContext *s, uint32_t value,
                                               intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, value);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, ofs);
}

static void wasm64_emit_i8_store_const_to_env(TCGContext *s, uint32_t value,
                                              intptr_t env_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, value);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE8, 0, ofs);
}

static void wasm64_emit_i64_add_const_env_to_env(TCGContext *s,
                                                 intptr_t env_offset,
                                                 int64_t addend)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, addend);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static void wasm64_emit_i64_sub_const_i32wrap_env_to_env_and_cc(
    TCGContext *s, intptr_t rcx_offset, intptr_t cc_dst_offset,
    intptr_t cc_src_offset, uint32_t subtrahend)
{
    intptr_t ofs;

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, rcx_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, -(int64_t)subtrahend);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    wasm64_emit_i64_store_const_to_env(s, 1, cc_src_offset);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, rcx_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static void wasm64_emit_i64_sub1_i32wrap_env_to_env_and_cc(
    TCGContext *s, intptr_t rcx_offset, intptr_t cc_dst_offset,
    intptr_t cc_src_offset)
{
    wasm64_emit_i64_sub_const_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset, 1);
}

static void wasm64_emit_target_workunit_sync_tcg_globals(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    intptr_t rdx_offset)
{
    /*
     * The authoritative clone writes architectural state to env.  If we resume
     * the same Wasm TB instead of returning through the full TB dispatcher, keep
     * the physical TCG globals used by this optimized block aligned for any
     * later miss fallback into the original body.
     */
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R2, rax_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R3, rcx_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R4, rdx_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R6, rdx_offset);
}

static void wasm64_emit_postdiff_pc2_sync_tcg_globals(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset)
{
    /*
     * The PC2 clone updates RAX and RCX in env.  Resume-current re-enters this
     * Wasm TB directly, so keep the TCG globals that can be consumed by a
     * later miss fallback aligned with architectural state.
     */
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R2, rax_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R3, rcx_offset);
}

static void wasm64_emit_other_target_workunit_sync_tcg_globals(
    TCGContext *s, intptr_t rcx_offset, intptr_t rdx_offset,
    intptr_t r9_offset)
{
    /*
     * The cloned 30dd body stores architectural state in env.  Keep the TCG
     * globals that this TB commonly uses aligned before re-entering it through
     * the resume-current path.
     */
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R3, rcx_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R4, rdx_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R6, rdx_offset);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_R9, r9_offset);
}

static void wasm64_emit_resume_current_from_block_zero(TCGContext *s)
{
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST,
                          (intptr_t)WASM64_TB_RESUME_CURRENT);
    tcg_wasm_out_op(s, OPC_RETURN);
}

static void wasm64_emit_postdiff_pc2_clone_progress(TCGContext *s,
                                                    uint32_t stage);

static void wasm64_emit_postdiff_pc2_taken_direct_loop_or_resume_current(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    uint32_t loop_br_depth)
{
    intptr_t count_ofs;
    intptr_t budget_ofs;

    wasm64_emit_postdiff_pc2_sync_tcg_globals(s, rax_offset, rcx_offset);

    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_NE);

    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op(s, OPC_I32_LT_U);
    tcg_wasm_out_op(s, OPC_I32_AND);

    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, count_ofs);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP);
    wasm64_emit_postdiff_pc2_clone_progress(s, 108);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_idx(s, OPC_BR, loop_br_depth);
    tcg_wasm_out_op(s, OPC_END);

    if (wasm64_postdiff_pc2_direct_loop_exit_on_budget_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_emit_postdiff_pc2_clone_progress(s, 105);
        tcg_wasm_out_exit_tb(s, 0);
        return;
    }
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
    wasm64_emit_postdiff_pc2_clone_progress(s, 107);
    wasm64_emit_resume_current_from_block_zero(s);
}

static void
wasm64_emit_other_target_workunit_taken_direct_loop_or_resume_current(
    TCGContext *s, intptr_t rcx_offset, intptr_t rdx_offset,
    intptr_t r9_offset, uint32_t loop_br_depth)
{
    intptr_t count_ofs;
    intptr_t budget_ofs;

    wasm64_emit_other_target_workunit_sync_tcg_globals(
        s, rcx_offset, rdx_offset, r9_offset);

    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_NE);

    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op(s, OPC_I32_LT_U);
    tcg_wasm_out_op(s, OPC_I32_AND);

    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, count_ofs);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_DIRECT_LOOP);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_idx(s, OPC_BR, loop_br_depth);
    tcg_wasm_out_op(s, OPC_END);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_RESUME_CURRENT);
    wasm64_emit_resume_current_from_block_zero(s);
}

static void wasm64_emit_target_workunit_taken_direct_loop_or_resume_current(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    intptr_t rdx_offset, uint32_t loop_br_depth)
{
    intptr_t count_ofs;
    intptr_t budget_ofs;

    wasm64_emit_target_workunit_sync_tcg_globals(
        s, rax_offset, rcx_offset, rdx_offset);

    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_NE);

    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    budget_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_budget));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, budget_ofs);
    tcg_wasm_out_op(s, OPC_I32_LT_U);
    tcg_wasm_out_op(s, OPC_I32_AND);

    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    count_ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_get_ctx(s, CTX_OFFSET(same_tb_loop_count));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, count_ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, count_ofs);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_DIRECT_LOOP);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_op_idx(s, OPC_BR, loop_br_depth);
    tcg_wasm_out_op(s, OPC_END);

    if (wasm64_target_workunit_direct_loop_exit_on_budget_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT);
        tcg_wasm_out_exit_tb(s, 0);
        return;
    }
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
    wasm64_emit_resume_current_from_block_zero(s);
}

static void wasm64_emit_target_workunit_finish_after_store(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    intptr_t rdx_offset)
{
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;

    wasm64_emit_i64_sub1_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset);
    wasm64_emit_i64_add_const_env_to_env(s, rax_offset, 0x10);
    wasm64_emit_i64_add_const_env_to_env(s, rdx_offset, 0x10);
    wasm64_emit_i8_store_const_to_env(s, 1, -16);
    wasm64_emit_i32_store_const_to_env(s, 0x12, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffffffffULL);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    if (wasm64_target_workunit_taken_direct_loop_for_codegen()) {
        wasm64_emit_target_workunit_taken_direct_loop_or_resume_current(
            s, rax_offset, rcx_offset, rdx_offset, 5);
    } else if (wasm64_target_workunit_taken_resume_current_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s,
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
        wasm64_emit_target_workunit_sync_tcg_globals(
            s, rax_offset, rcx_offset, rdx_offset);
        wasm64_emit_resume_current_from_block_zero(s);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT);
        tcg_wasm_out_exit_tb(s, 0);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_add_const_env_to_env(s, rip_offset, 0x9a);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_target_workunit_finish_after_store_batch(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    intptr_t rdx_offset, uint32_t batch_count)
{
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;

    wasm64_emit_i64_sub_const_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset, batch_count);
    wasm64_emit_i64_add_const_env_to_env(s, rax_offset, 0x10 * batch_count);
    wasm64_emit_i64_add_const_env_to_env(s, rdx_offset, 0x10 * batch_count);
    wasm64_emit_i8_store_const_to_env(s, 1, -16);
    wasm64_emit_i32_store_const_to_env(s, 0x12, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffffffffULL);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    if (wasm64_target_workunit_taken_direct_loop_for_codegen()) {
        wasm64_emit_target_workunit_taken_direct_loop_or_resume_current(
            s, rax_offset, rcx_offset, rdx_offset, 6);
    } else if (wasm64_target_workunit_taken_resume_current_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s,
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
        wasm64_emit_target_workunit_sync_tcg_globals(
            s, rax_offset, rcx_offset, rdx_offset);
        wasm64_emit_resume_current_from_block_zero(s);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT);
        tcg_wasm_out_exit_tb(s, 0);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_add_const_env_to_env(s, rip_offset, 0x9a);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_target_workunit_finish_after_store_absolute_rip(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset,
    intptr_t rdx_offset, uint64_t taken_rip, uint64_t fallthrough_rip)
{
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;

    wasm64_emit_i64_sub1_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset);
    wasm64_emit_i64_add_const_env_to_env(s, rax_offset, 0x10);
    wasm64_emit_i64_add_const_env_to_env(s, rdx_offset, 0x10);
    wasm64_emit_i8_store_const_to_env(s, 1, -16);
    wasm64_emit_i32_store_const_to_env(s, 0x12, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffffffffULL);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_i64_store_const_to_env(s, taken_rip, rip_offset);
    if (wasm64_target_workunit_taken_direct_loop_for_codegen()) {
        wasm64_emit_target_workunit_taken_direct_loop_or_resume_current(
            s, rax_offset, rcx_offset, rdx_offset, 5);
    } else if (wasm64_target_workunit_taken_resume_current_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s,
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
        wasm64_emit_target_workunit_sync_tcg_globals(
            s, rax_offset, rcx_offset, rdx_offset);
        wasm64_emit_resume_current_from_block_zero(s);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT);
        wasm64_emit_target_workunit_sync_tcg_globals(
            s, rax_offset, rcx_offset, rdx_offset);
        tcg_wasm_out_exit_tb(s, 0);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_store_const_to_env(s, fallthrough_rip, rip_offset);
    if (wasm64_postdiff_fastpath_fallthrough_clean_for_codegen()) {
        wasm64_emit_i8_store_const_to_env(s, 0, -16);
    }
    wasm64_emit_target_workunit_sync_tcg_globals(
        s, rax_offset, rcx_offset, rdx_offset);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_target_workunit_authoritative_exit(TCGContext *s)
{
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;

    if (!wasm64_target_workunit_authoritative_exit_for_codegen()) {
        return;
    }

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER);

    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, 0x3e0);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, MO_64, 0);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, 0x3e8);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, MO_64, 8);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE);

    wasm64_emit_target_workunit_finish_after_store(
        s, rax_offset, rcx_offset, rdx_offset);
}

static void wasm64_emit_v128_copy_env_to_env(TCGContext *s,
                                             intptr_t src_env_offset,
                                             intptr_t dst_env_offset)
{
    intptr_t dst_ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    dst_ofs = tcg_wasm_out_norm_ptr(s, dst_env_offset);
    wasm64_emit_v128_load_env(s, src_env_offset);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, dst_ofs);
}

static void wasm64_emit_v128_binary_env_to_env(TCGContext *s,
                                               WasmSimdInsn op,
                                               intptr_t src1_env_offset,
                                               intptr_t src2_env_offset,
                                               intptr_t dst_env_offset)
{
    intptr_t dst_ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    dst_ofs = tcg_wasm_out_norm_ptr(s, dst_env_offset);
    wasm64_emit_v128_load_env(s, src1_env_offset);
    wasm64_emit_v128_load_env(s, src2_env_offset);
    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, dst_ofs);
}

static void wasm64_emit_v128_shift_imm_env_to_env(TCGContext *s,
                                                  WasmSimdInsn op,
                                                  intptr_t src_env_offset,
                                                  uint32_t imm,
                                                  intptr_t dst_env_offset)
{
    intptr_t dst_ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    dst_ofs = tcg_wasm_out_norm_ptr(s, dst_env_offset);
    wasm64_emit_v128_load_env(s, src_env_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, imm);
    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, dst_ofs);
}

static void wasm64_emit_v128_shuffle_env_to_env(TCGContext *s,
                                                const uint8_t lanes[16],
                                                intptr_t src1_env_offset,
                                                intptr_t src2_env_offset,
                                                intptr_t dst_env_offset)
{
    intptr_t dst_ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    dst_ofs = tcg_wasm_out_norm_ptr(s, dst_env_offset);
    wasm64_emit_v128_load_env(s, src1_env_offset);
    wasm64_emit_v128_load_env(s, src2_env_offset);
    tcg_wasm_out_op_simd_shuffle(s, lanes);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, dst_ofs);
}

static void wasm64_emit_v128_pshufw_env_to_env(TCGContext *s,
                                               intptr_t src_env_offset,
                                               intptr_t dst_env_offset,
                                               bool high)
{
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0xff);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP32_LOCAL_0_IDX);
    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, src_env_offset);
    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_1_IDX, src_env_offset + 8);
    tcg_wasm_out_pshufw_result_to_local(
        s, high ? TMP64_LOCAL_1_IDX : TMP64_LOCAL_0_IDX,
        TMP64_LOCAL_2_IDX);

    if (high) {
        wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX,
                                           dst_env_offset);
        wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_2_IDX,
                                           dst_env_offset + 8);
    } else {
        wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_2_IDX,
                                           dst_env_offset);
        wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_1_IDX,
                                           dst_env_offset + 8);
    }
}

static void wasm64_emit_v128_load_env_to_local(TCGContext *s, uint8_t local,
                                               intptr_t env_offset)
{
    wasm64_emit_v128_load_env(s, env_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void wasm64_emit_v128_load_host_local_to_local(TCGContext *s,
                                                      uint8_t local,
                                                      uint8_t host_local,
                                                      intptr_t offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, host_local);
    ofs = tcg_wasm_out_norm_ptr(s, offset);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void wasm64_emit_v128_load_host_local_to_two_locals(TCGContext *s,
                                                           uint8_t local,
                                                           uint8_t copy_local,
                                                           uint8_t host_local,
                                                           intptr_t offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, host_local);
    ofs = tcg_wasm_out_norm_ptr(s, offset);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_LOAD, 4, ofs);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, copy_local);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void wasm64_emit_v128_store_local_to_host_local(TCGContext *s,
                                                       uint8_t local,
                                                       uint8_t host_local,
                                                       intptr_t offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, host_local);
    ofs = tcg_wasm_out_norm_ptr(s, offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_simd_ldst(s, SIMD_V128_STORE, 4, ofs);
}

static void wasm64_emit_v128_copy_local_to_local(TCGContext *s, uint8_t src,
                                                 uint8_t dst)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst);
}

static void wasm64_emit_v128_copy_then_shift_imm_local_to_local(TCGContext *s,
                                                                WasmSimdInsn op,
                                                                uint8_t src,
                                                                uint32_t imm,
                                                                uint8_t copy_dst,
                                                                uint8_t shifted_dst)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, copy_dst);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, imm);
    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, shifted_dst);
}

static void wasm64_emit_v128_load_env_or_const_to_local(TCGContext *s,
                                                        uint8_t dst,
                                                        intptr_t env_offset,
                                                        uint8_t const_local,
                                                        bool const_hoist)
{
    if (const_hoist) {
        wasm64_emit_v128_copy_local_to_local(s, const_local, dst);
    } else {
        wasm64_emit_v128_load_env_to_local(s, dst, env_offset);
    }
}

static void wasm64_emit_v128_binary_local_to_local(TCGContext *s,
                                                   WasmSimdInsn op,
                                                   uint8_t src1,
                                                   uint8_t src2,
                                                   uint8_t dst)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src2);
    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst);
}

static void wasm64_emit_v128_shift_imm_local_to_local(TCGContext *s,
                                                      WasmSimdInsn op,
                                                      uint8_t src,
                                                      uint32_t imm,
                                                      uint8_t dst)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, imm);
    tcg_wasm_out_op_simd(s, op);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst);
}

static void wasm64_emit_v128_shuffle_local_to_local(TCGContext *s,
                                                    const uint8_t lanes[16],
                                                    uint8_t src1,
                                                    uint8_t src2,
                                                    uint8_t dst)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, src2);
    tcg_wasm_out_op_simd_shuffle(s, lanes);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst);
}

static void wasm64_emit_v128_pshufw_local_to_local(TCGContext *s,
                                                   uint8_t src, uint8_t dst,
                                                   bool high)
{
    static const uint8_t pshuflw_ff[16] = {
        6, 7, 6, 7, 6, 7, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    };
    static const uint8_t pshufhw_ff[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 14, 15, 14, 15, 14, 15, 14, 15,
    };

    wasm64_emit_v128_shuffle_local_to_local(
        s, high ? pshufhw_ff : pshuflw_ff, src, src, dst);
}

static void wasm64_emit_target_workunit_local_v128_iteration(
    TCGContext *s, intptr_t offset, bool const_hoist, bool direct_body)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    static const uint8_t punpckhbw[16] = {
        8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31,
    };
    const uint8_t v3e0 = TARGET_WORKUNIT_V128_0_IDX;
    const uint8_t v420 = TARGET_WORKUNIT_V128_1_IDX;
    const uint8_t v460 = TARGET_WORKUNIT_V128_2_IDX;
    const uint8_t v4e0 = TARGET_WORKUNIT_V128_3_IDX;
    const uint8_t v4a0 = TARGET_WORKUNIT_V128_4_IDX;
    const uint8_t vtmp = TARGET_WORKUNIT_V128_5_IDX;
    const uint8_t v560 = TARGET_WORKUNIT_V128_CONST_560_IDX;
    const uint8_t v5e0 = TARGET_WORKUNIT_V128_CONST_5E0_IDX;
    const uint8_t v5a0 = TARGET_WORKUNIT_V128_CONST_5A0_IDX;
    const uint8_t v620 = TARGET_WORKUNIT_V128_CONST_620_IDX;

    if (direct_body) {
        wasm64_emit_v128_load_host_local_to_two_locals(
            s, v3e0, v420, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, offset);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpcklbw, v3e0, v560, v3e0);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpckhbw, v420, v560, v420);
        wasm64_emit_v128_binary_local_to_local(
            s, SIMD_V128_OR, v3e0, v5e0, v3e0);
        wasm64_emit_v128_binary_local_to_local(
            s, SIMD_V128_OR, v420, v5e0, v420);

        wasm64_emit_v128_load_host_local_to_two_locals(
            s, v460, v4e0, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, offset);
        wasm64_emit_v128_binary_local_to_local(
            s, SIMD_I16X8_SUB, v5a0, v3e0, v4a0);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpcklbw, v460, v560, v460);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpckhbw, v4e0, v560, v4e0);
    } else {
        wasm64_emit_v128_load_host_local_to_local(
            s, v3e0, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, offset);
        wasm64_emit_v128_copy_local_to_local(s, v3e0, v420);
        wasm64_emit_v128_load_env_or_const_to_local(s, vtmp, 0x560, v560,
                                                    const_hoist);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpcklbw, v3e0, vtmp, v3e0);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpckhbw, v420, vtmp, v420);
        wasm64_emit_v128_load_env_or_const_to_local(s, vtmp, 0x5e0, v5e0,
                                                    const_hoist);
        wasm64_emit_v128_binary_local_to_local(s, SIMD_V128_OR, v3e0, vtmp,
                                               v3e0);
        wasm64_emit_v128_binary_local_to_local(s, SIMD_V128_OR, v420, vtmp,
                                               v420);

        wasm64_emit_v128_load_host_local_to_local(
            s, v460, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, offset);
        wasm64_emit_v128_load_env_or_const_to_local(s, v4a0, 0x5a0, v5a0,
                                                    const_hoist);
        wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_SUB, v4a0, v3e0,
                                               v4a0);
        wasm64_emit_v128_copy_local_to_local(s, v460, v4e0);
        wasm64_emit_v128_load_env_or_const_to_local(s, vtmp, 0x560, v560,
                                                    const_hoist);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpcklbw, v460, vtmp, v460);
        wasm64_emit_v128_shuffle_local_to_local(
            s, punpckhbw, v4e0, vtmp, v4e0);
    }
    wasm64_emit_v128_pshufw_local_to_local(s, v4a0, v4a0, false);
    if (direct_body) {
        wasm64_emit_v128_binary_local_to_local(
            s, SIMD_I16X8_SUB, v5a0, v420, vtmp);
    } else {
        wasm64_emit_v128_load_env_or_const_to_local(s, vtmp, 0x5a0, v5a0,
                                                    const_hoist);
        wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_SUB, vtmp, v420,
                                               vtmp);
    }
    wasm64_emit_v128_pshufw_local_to_local(s, v4a0, v4a0, true);
    wasm64_emit_v128_pshufw_local_to_local(s, vtmp, vtmp, false);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_MUL, v460, v4a0,
                                           v460);
    wasm64_emit_v128_pshufw_local_to_local(s, vtmp, v4a0, true);

    if (!direct_body) {
        wasm64_emit_v128_load_env_or_const_to_local(s, vtmp, 0x620, v620,
                                                    const_hoist);
    }
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v460, direct_body ? v620 : vtmp, v460);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_MUL, v4e0, v4a0,
                                           v4e0);
    if (direct_body) {
        wasm64_emit_v128_copy_then_shift_imm_local_to_local(
            s, SIMD_I16X8_SHR_U, v460, 8, v4a0, v460);
    } else {
        wasm64_emit_v128_copy_local_to_local(s, v460, v4a0);
        wasm64_emit_v128_shift_imm_local_to_local(
            s, SIMD_I16X8_SHR_U, v460, 8, v460);
    }
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v4e0, direct_body ? v620 : vtmp, v4e0);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_ADD, v4a0, v460,
                                           v4a0);
    if (direct_body) {
        wasm64_emit_v128_copy_then_shift_imm_local_to_local(
            s, SIMD_I16X8_SHR_U, v4e0, 8, v460, v4e0);
    } else {
        wasm64_emit_v128_copy_local_to_local(s, v4e0, v460);
        wasm64_emit_v128_shift_imm_local_to_local(
            s, SIMD_I16X8_SHR_U, v4e0, 8, v4e0);
    }
    wasm64_emit_v128_shift_imm_local_to_local(s, SIMD_I16X8_SHR_U, v4a0, 8,
                                              v4a0);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I16X8_ADD, v460, v4e0,
                                           v460);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I8X16_ADD_SAT_U, v3e0,
                                           v4a0, v3e0);
    wasm64_emit_v128_shift_imm_local_to_local(s, SIMD_I16X8_SHR_U, v460, 8,
                                              v460);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I8X16_ADD_SAT_U, v420,
                                           v460, v420);
    wasm64_emit_v128_binary_local_to_local(s, SIMD_I8X16_NARROW_I16X8_U,
                                           v3e0, v420, v3e0);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_PACKED);
    wasm64_emit_v128_store_local_to_host_local(
        s, v3e0, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, offset);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_STORE);
}

static void wasm64_emit_target_workunit_local_v128_clone(TCGContext *s)
{
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    bool const_hoist =
        wasm64_target_workunit_local_v128_const_hoist_for_codegen();
    bool direct_body = const_hoist &&
        wasm64_target_workunit_local_v128_direct_body_for_codegen();

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER);
    if (const_hoist) {
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_560_IDX, 0x560);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5E0_IDX, 0x5e0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5A0_IDX, 0x5a0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_620_IDX, 0x620);
    }
    wasm64_emit_target_workunit_local_v128_iteration(
        s, 0, const_hoist, direct_body);
    wasm64_emit_target_workunit_finish_after_store(
        s, rax_offset, rcx_offset, rdx_offset);
}

static void wasm64_emit_target_workunit_local_v128_clone_absolute_rip(
    TCGContext *s, uint64_t taken_rip, uint64_t fallthrough_rip)
{
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    bool const_hoist =
        wasm64_target_workunit_local_v128_const_hoist_for_codegen();
    bool direct_body = const_hoist &&
        wasm64_target_workunit_local_v128_direct_body_for_codegen();

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER);
    if (const_hoist) {
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_560_IDX, 0x560);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5E0_IDX, 0x5e0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5A0_IDX, 0x5a0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_620_IDX, 0x620);
    }
    wasm64_emit_target_workunit_local_v128_iteration(
        s, 0, const_hoist, direct_body);
    wasm64_emit_target_workunit_finish_after_store_absolute_rip(
        s, rax_offset, rcx_offset, rdx_offset, taken_rip, fallthrough_rip);
}

static void
wasm64_emit_target_workunit_local_v128_page_span_guard(TCGContext *s,
                                                       intptr_t env_offset,
                                                       uint32_t bytes)
{
    intptr_t ofs;
    uint64_t page_size = TARGET_PAGE_SIZE;

    tcg_debug_assert(bytes <= page_size);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, env_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, page_size - 1);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, page_size - bytes);
    tcg_wasm_out_op(s, OPC_I64_LE_U);
}

static void
wasm64_emit_target_workunit_local_v128_batch_guard(TCGContext *s,
                                                   intptr_t rax_offset,
                                                   intptr_t rcx_offset,
                                                   intptr_t rdx_offset,
                                                   uint32_t batch_count)
{
    intptr_t ofs;
    uint32_t bytes = batch_count * 16;

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, rax_offset);
    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_1_IDX, rdx_offset);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, rcx_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, batch_count);
    tcg_wasm_out_op(s, OPC_I32_GE_U);

    wasm64_emit_target_workunit_local_v128_page_span_guard(
        s, rax_offset, bytes);
    tcg_wasm_out_op(s, OPC_I32_AND);

    wasm64_emit_target_workunit_local_v128_page_span_guard(
        s, rdx_offset, bytes);
    tcg_wasm_out_op(s, OPC_I32_AND);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, bytes);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op(s, OPC_I64_LE_U);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, bytes);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op(s, OPC_I64_LE_U);
    tcg_wasm_out_op(s, OPC_I32_OR);
    tcg_wasm_out_op(s, OPC_I32_AND);
}

static void wasm64_emit_target_workunit_local_v128_batch_clone(
    TCGContext *s, uint32_t batch_count)
{
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    uint32_t i;
    bool const_hoist =
        wasm64_target_workunit_local_v128_const_hoist_for_codegen();
    bool direct_body = const_hoist &&
        wasm64_target_workunit_local_v128_direct_body_for_codegen();

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_ENTER);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER);
    if (const_hoist) {
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_560_IDX, 0x560);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5E0_IDX, 0x5e0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_5A0_IDX, 0x5a0);
        wasm64_emit_v128_load_env_to_local(
            s, TARGET_WORKUNIT_V128_CONST_620_IDX, 0x620);
    }
    for (i = 0; i < batch_count; i++) {
        wasm64_emit_target_workunit_local_v128_iteration(
            s, i * 16, const_hoist, direct_body);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_PACKED);
    }
    wasm64_emit_target_workunit_finish_after_store_batch(
        s, rax_offset, rcx_offset, rdx_offset, batch_count);
}

static void wasm64_emit_target_workunit_shadow_vec_tail(TCGContext *s)
{
    if (!wasm64_target_workunit_shadow_vec_tail_for_codegen() &&
        !wasm64_target_workunit_authoritative_exit_for_codegen()) {
        return;
    }

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_ENTER);

    /*
     * Third shadow slice: finish the vector arithmetic and pack stage, but do
     * not issue the guest MOVUPS store or update architectural RAX/RDX/RIP.
     */
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x460, 0x620, 0x460);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_MUL, 0x4e0, 0x4a0, 0x4e0);
    wasm64_emit_v128_copy_env_to_env(s, 0x460, 0x4a0);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x460, 8,
                                          0x460);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x4e0, 0x620, 0x4e0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x4a0, 0x460, 0x4a0);
    wasm64_emit_v128_copy_env_to_env(s, 0x4e0, 0x460);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x4e0, 8,
                                          0x4e0);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x4a0, 8,
                                          0x4a0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x460, 0x4e0, 0x460);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I8X16_ADD_SAT_U, 0x3e0, 0x4a0,
                                       0x3e0);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x460, 8,
                                          0x460);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I8X16_ADD_SAT_U, 0x420, 0x460,
                                       0x420);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I8X16_NARROW_I16X8_U, 0x3e0,
                                       0x420, 0x3e0);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_SLICE);
    wasm64_emit_target_workunit_authoritative_exit(s);
}

static void wasm64_emit_target_workunit_shadow_vec_mid(TCGContext *s)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    static const uint8_t punpckhbw[16] = {
        8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31,
    };

    if (!wasm64_target_workunit_shadow_vec_mid_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_tail_for_codegen() &&
        !wasm64_target_workunit_authoritative_exit_for_codegen()) {
        return;
    }

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_ENTER);

    /*
     * Second shadow slice: replay the RDX MOVUPS load and the first middle
     * vector operations through the pshuf/multiply setup.  This remains
     * shadow-only; the original TB executes afterward and overwrites these
     * same env temporaries.
     */
    wasm64_emit_v128_copy_from_host_local_to_env(
        s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, 0xbe0);
    wasm64_emit_v128_copy_from_host_local_to_env(
        s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, 0x460);
    wasm64_emit_v128_copy_env_to_env(s, 0x5a0, 0x4a0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_SUB, 0x4a0, 0x3e0, 0x4a0);
    wasm64_emit_v128_copy_env_to_env(s, 0x460, 0x4e0);
    wasm64_emit_v128_shuffle_env_to_env(s, punpcklbw, 0x460, 0x560, 0x460);
    wasm64_emit_v128_shuffle_env_to_env(s, punpckhbw, 0x4e0, 0x560, 0x4e0);
    wasm64_emit_v128_pshufw_env_to_env(s, 0x4a0, 0x4a0, false);
    wasm64_emit_v128_copy_env_to_env(s, 0x5a0, 0x520);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_SUB, 0x520, 0x420, 0x520);
    wasm64_emit_v128_pshufw_env_to_env(s, 0x4a0, 0x4a0, true);
    wasm64_emit_v128_pshufw_env_to_env(s, 0x520, 0x520, false);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_MUL, 0x460, 0x4a0, 0x460);
    wasm64_emit_v128_pshufw_env_to_env(s, 0x520, 0x4a0, true);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_SLICE);
    wasm64_emit_target_workunit_shadow_vec_tail(s);
}

static void wasm64_emit_target_workunit_shadow_vec_prefix(TCGContext *s)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    static const uint8_t punpckhbw[16] = {
        8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31,
    };

    if (!wasm64_target_workunit_shadow_vec_prefix_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_mid_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_tail_for_codegen() &&
        !wasm64_target_workunit_authoritative_exit_for_codegen()) {
        return;
    }

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_ENTER);

    /*
     * Continue the shadow clone through the first target-PC vector prefix:
     * 0x3e0 -> 0x420, punpcklbw/punpckhbw with the env 0x560 source, then the
     * two OR merges with env 0x5e0.  The original TB still runs afterward.
     */
    wasm64_emit_v128_copy_env_to_env(s, 0x3e0, 0x420);
    wasm64_emit_v128_shuffle_env_to_env(s, punpcklbw, 0x3e0, 0x560, 0x3e0);
    wasm64_emit_v128_shuffle_env_to_env(s, punpckhbw, 0x420, 0x560, 0x420);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_V128_OR, 0x3e0, 0x5e0, 0x3e0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_V128_OR, 0x420, 0x5e0, 0x420);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_SLICE);
    wasm64_emit_target_workunit_shadow_vec_mid(s);
}

static void wasm64_emit_target_workunit_shadow_mem_slice(TCGContext *s)
{
    intptr_t ofs;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    int batch_count;

    if (!wasm64_target_workunit_shadow_mem_slice_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_prefix_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_mid_for_codegen() &&
        !wasm64_target_workunit_shadow_vec_tail_for_codegen() &&
        !wasm64_target_workunit_authoritative_exit_for_codegen()) {
        return;
    }

    /*
     * First executable all-hit clone slice: replay the target TB's first
     * MOVUPS qemu_ld2/v128 store using the preprobed host base, then let the
     * original TB execute normally.  This proves the clone body can issue
     * memory64 SIMD load/store code on the hot all-hit side before we make it
     * authoritative and skip the original body.
     */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, -20);
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_GE_S);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    if (wasm64_target_workunit_authoritative_exit_for_codegen()) {
        wasm64_emit_i8_store_const_to_env(s, 0, -16);
    }
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_ENTER);
    if (wasm64_target_workunit_local_v128_for_codegen() &&
        wasm64_target_workunit_authoritative_exit_for_codegen()) {
        batch_count = wasm64_target_workunit_local_v128_batch_for_codegen();
        if (batch_count > 1) {
            wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset,
                                                        &rdx_offset);
            rcx_offset = rax_offset + 8;
            wasm64_emit_target_workunit_local_v128_batch_guard(
                s, rax_offset, rcx_offset, rdx_offset, batch_count);
            tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
            wasm64_emit_target_workunit_local_v128_batch_clone(s, batch_count);
            tcg_wasm_out_op(s, OPC_END);
        }
        wasm64_emit_target_workunit_local_v128_clone(s);
        tcg_wasm_out_op(s, OPC_END);
        return;
    }
    wasm64_emit_v128_copy_from_host_local_to_env(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, 0xbe0);
    wasm64_emit_v128_copy_from_host_local_to_env(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, 0x3e0);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_SLICE);
    wasm64_emit_target_workunit_shadow_vec_prefix(s);
    tcg_wasm_out_op(s, OPC_END);
}

static void
wasm64_emit_other_target_workunit_addr_rcx_to_local(TCGContext *s,
                                                    uint8_t local,
                                                    intptr_t rcx_offset,
                                                    int64_t addend)
{
    wasm64_emit_i64_load_env_to_local(s, local, rcx_offset);
    if (addend != 0) {
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
        tcg_wasm_out_op_const(s, OPC_I64_CONST, addend);
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
    }
}

static void
wasm64_emit_other_target_workunit_addr_rdx_rcx_to_local(TCGContext *s,
                                                        uint8_t local,
                                                        intptr_t rdx_offset,
                                                        intptr_t rcx_offset,
                                                        int64_t addend)
{
    intptr_t ofs;

    wasm64_emit_i64_load_env_to_local(s, local, rdx_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, rcx_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    if (addend != 0) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, addend);
        tcg_wasm_out_op(s, OPC_I64_ADD);
    }
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
}

static void
wasm64_emit_other_target_workunit_preprobe_addr(TCGContext *s, MemOpIdx oi,
                                                bool is_ld)
{
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, oi, is_ld, 0);
    wasm64_exact_preprobe_accumulate_hit(s);
}

static void
wasm64_emit_other_target_workunit_preprobe_count_result(TCGContext *s)
{
    if (!wasm64_qemu_ldst_exact_preprobe_stats_enabled_for_codegen()) {
        return;
    }

    wasm64_exact_preprobe_count_result(s);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I64_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_MISS);
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ALL_HIT);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_other_target_workunit_preprobe(TCGContext *s)
{
    const int64_t ld_offsets[] = { 0, 0x10, 0x20, 0x30 };
    const int64_t st_offsets[] = { -0x10, 0, 0x10, 0x20 };
    MemOpIdx ld_oi = make_memop_idx(MO_128 | MO_ATOM_NONE | MO_UNALN, 4);
    MemOpIdx st_oi =
        make_memop_idx(MO_128 | MO_ATOM_IFALIGN_PAIR | MO_ALIGN_16, 4);
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    size_t i;

    if (!wasm64_other_target_workunit_preprobe_for_codegen() &&
        !wasm64_other_target_workunit_shadow_loads_for_codegen() &&
        !wasm64_other_target_workunit_store_state_exit_for_codegen()) {
        return;
    }

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ENTER);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);

    for (i = 0; i < ARRAY_SIZE(ld_offsets); i++) {
        wasm64_emit_other_target_workunit_addr_rdx_rcx_to_local(
            s, TMP64_LOCAL_2_IDX, rdx_offset, rcx_offset, ld_offsets[i]);
        wasm64_emit_other_target_workunit_preprobe_addr(s, ld_oi, true);
    }
    for (i = 0; i < ARRAY_SIZE(st_offsets); i++) {
        wasm64_emit_other_target_workunit_addr_rcx_to_local(
            s, TMP64_LOCAL_2_IDX, rcx_offset, st_offsets[i]);
        wasm64_emit_other_target_workunit_preprobe_addr(s, st_oi, false);
    }
    wasm64_emit_other_target_workunit_preprobe_count_result(s);
}

static void wasm64_emit_other_target_workunit_shadow_load_one(
    TCGContext *s, intptr_t rdx_offset, intptr_t rcx_offset, int64_t addend,
    intptr_t env_offset)
{
    MemOpIdx ld_oi = make_memop_idx(MO_128 | MO_ATOM_NONE | MO_UNALN, 4);

    wasm64_emit_other_target_workunit_addr_rdx_rcx_to_local(
        s, TMP64_LOCAL_2_IDX, rdx_offset, rcx_offset, addend);
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, ld_oi, true, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_v128_copy_from_host_local_to_env(
        s, TMP64_LOCAL_1_IDX, env_offset);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_other_target_workunit_shadow_loads(TCGContext *s)
{
    static const int64_t ld_offsets[] = { 0, 0x10, 0x20, 0x30 };
    static const intptr_t env_offsets[] = { 0x420, 0x460, 0x4a0, 0x4e0 };
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    size_t i;

    if (!wasm64_other_target_workunit_shadow_loads_for_codegen()) {
        return;
    }

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_ENTER);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_SLICE);
    for (i = 0; i < ARRAY_SIZE(ld_offsets); i++) {
        wasm64_emit_other_target_workunit_shadow_load_one(
            s, rdx_offset, rcx_offset, ld_offsets[i], env_offsets[i]);
    }
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_other_target_workunit_store_i128_from_env(
    TCGContext *s, intptr_t rcx_offset, int64_t addr_addend,
    intptr_t env_offset)
{
    MemOpIdx st_oi =
        make_memop_idx(MO_128 | MO_ATOM_IFALIGN_PAIR | MO_ALIGN_16, 4);

    wasm64_emit_other_target_workunit_addr_rcx_to_local(
        s, TMP64_LOCAL_2_IDX, rcx_offset, addr_addend);
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, st_oi, false, 0);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, env_offset);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, TMP64_LOCAL_1_IDX, MO_64, 0);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, env_offset + 8);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, TMP64_LOCAL_1_IDX, MO_64, 8);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_STORE);
}

static void wasm64_emit_other_target_workunit_update_loop_state(
    TCGContext *s, intptr_t rcx_offset, intptr_t r9_offset,
    intptr_t cc_dst_offset, intptr_t cc_src_offset)
{
    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, rcx_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0x40);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);
    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX, rcx_offset);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0x40);
    tcg_wasm_out_op(s, OPC_I64_LT_U);
    tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);
    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_1_IDX, cc_src_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, r9_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, -1);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);
    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX, r9_offset);
    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
}

static void wasm64_emit_other_target_workunit_store_state_exit(TCGContext *s)
{
    static const int64_t ld_offsets[] = { 0, 0x10, 0x20, 0x30 };
    static const intptr_t ld_env_offsets[] = { 0x420, 0x460, 0x4a0, 0x4e0 };
    static const int64_t st_offsets[] = { -0x10, -0x40, -0x30, -0x20 };
    static const intptr_t st_env_offsets[] = { 0x3e0, 0x420, 0x460, 0x4a0 };
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;
    uint64_t r9_offset;
    intptr_t ofs;
    size_t i;

    if (!wasm64_other_target_workunit_store_state_exit_for_codegen()) {
        return;
    }

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;
    r9_offset = rax_offset + 72;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_ENTER);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, -20);
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_GE_S);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_SLICE);
    wasm64_emit_i8_store_const_to_env(s, 0, -16);
    for (i = 0; i < ARRAY_SIZE(ld_offsets); i++) {
        wasm64_emit_other_target_workunit_shadow_load_one(
            s, rdx_offset, rcx_offset, ld_offsets[i], ld_env_offsets[i]);
    }

    wasm64_emit_other_target_workunit_store_i128_from_env(
        s, rcx_offset, st_offsets[0], st_env_offsets[0]);
    wasm64_emit_other_target_workunit_update_loop_state(
        s, rcx_offset, r9_offset, cc_dst_offset, cc_src_offset);
    for (i = 1; i < ARRAY_SIZE(st_offsets); i++) {
        wasm64_emit_other_target_workunit_store_i128_from_env(
            s, rcx_offset, st_offsets[i], st_env_offsets[i]);
    }

    wasm64_emit_v128_copy_env_to_env(s, 0x4e0, 0x3e0);
    wasm64_emit_i8_store_const_to_env(s, 1, -16);
    wasm64_emit_i32_store_const_to_env(s, 0x23, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    if (wasm64_other_target_workunit_taken_direct_loop_for_codegen()) {
        wasm64_emit_other_target_workunit_taken_direct_loop_or_resume_current(
            s, rcx_offset, rdx_offset, r9_offset, 5);
    } else if (wasm64_other_target_workunit_taken_resume_current_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s,
            WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_RESUME_CURRENT);
        wasm64_emit_other_target_workunit_sync_tcg_globals(
            s, rcx_offset, rdx_offset, r9_offset);
        wasm64_emit_resume_current_from_block_zero(s);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_EXIT);
        tcg_wasm_out_exit_tb(s, 0);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_add_const_env_to_env(s, rip_offset, 0x2f);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_GUARD_FALLBACK);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_op(s, OPC_END);
}

static void
wasm64_emit_target_workunit_miss_bypass_scaffold(TCGContext *s)
{
    bool hit_passthrough;

    if (!wasm64_target_workunit_miss_bypass_scaffold_for_tb(s)) {
        return;
    }

    /*
     * First structural step for the larger target-PC work-unit: prove the
     * original TB body can live behind a side-effect-free miss bypass.  The
     * optional hit-passthrough mode counts real all-hit entries while still
     * running the original TB body, before a replacement clone body exists.
     */
    hit_passthrough = wasm64_target_workunit_hit_passthrough_for_codegen();
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_GATE_ENTER);
    if (wasm64_target_workunit_force_miss_for_codegen()) {
        tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_GATE_FORCE_MISS);
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    if (hit_passthrough) {
        wasm64_emit_target_workunit_shadow_mem_slice(s);
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_PASSTHROUGH);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_TRAP);
        tcg_wasm_out_op(s, OPC_UNREACHABLE);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_GATE_MISS_BYPASS);
    if (hit_passthrough) {
        tcg_wasm_out_op(s, OPC_END);
        return;
    }
    wasm64_current_tb_target_workunit_gate_open = true;
}

static void
wasm64_emit_other_target_workunit_scaffold(TCGContext *s)
{
    if (!wasm64_other_target_workunit_scaffold_for_tb(s)) {
        return;
    }

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_ENTER);
    wasm64_emit_other_target_workunit_preprobe(s);
    wasm64_emit_other_target_workunit_shadow_loads(s);
    wasm64_emit_other_target_workunit_store_state_exit(s);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_PASSTHROUGH);
}

static void tcg_wasm_out_qemu_ldst_counter_inc(TCGContext *s,
                                               uint64_t *counter)
{
    intptr_t ofs;

    tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)(uintptr_t)counter);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)(uintptr_t)counter);
    tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, 0);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
}

static int tcg_wasm_out_qemu_ldst_stat_inc_base(
    TCGContext *s, enum Wasm64QemuLdstStat stat)
{
    int pc_split_slot;

    if (wasm64_qemu_ldst_stats_enabled_for_codegen()) {
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_qemu_ldst_stats[stat]);
    }
    if (wasm64_qemu_ldst_pc_stats_enabled_for_tb(s)) {
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_qemu_ldst_pc_stats[stat]);
    }
    pc_split_slot = wasm64_qemu_ldst_pc_split_slot_for_tb(s);
    if (pc_split_slot >= 0) {
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_qemu_ldst_pc_split_stats[pc_split_slot][stat]);
    }
    return pc_split_slot;
}

static void tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
    TCGContext *s, enum Wasm64QemuLdstStat stat, uint8_t ordinal)
{
    int pc_slot = tcg_wasm_out_qemu_ldst_stat_inc_base(s, stat);

    if (!wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_tb(s)) {
        return;
    }
    if (ordinal >= WASM64_QEMU_LDST_ORDINAL_MAX) {
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_qemu_ldst_pc_ordinal_overflow_count);
        return;
    }
    if (pc_slot < 0) {
        pc_slot = wasm64_qemu_ldst_pc_ordinal_slot_for_tb(s);
    }
    if (pc_slot < 0) {
        return;
    }
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_qemu_ldst_pc_ordinal_stats[pc_slot][ordinal][stat]);
}

static bool tcg_wasm_qemu_ldst_ordinal_event_target(TCGContext *s,
                                                     uint8_t ordinal)
{
    return s->gen_pc_start == 0x7df4495b11ddULL &&
        ordinal >= 10 && ordinal <= 12;
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_array_addr(
    TCGContext *s, uint64_t *base)
{
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)(uintptr_t)base);
    tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_3_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 8);
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op(s, OPC_I64_ADD);
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_store_local(
    TCGContext *s, uint64_t *base, uint8_t local)
{
    tcg_wasm_out_qemu_ldst_ordinal_event_array_addr(s, base);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, 0);
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_store_const(
    TCGContext *s, uint64_t *base, uint64_t value)
{
    tcg_wasm_out_qemu_ldst_ordinal_event_array_addr(s, base);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, value);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, 0);
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_store_ptr(
    TCGContext *s, uint64_t *base, uint64_t *value_ptr)
{
    tcg_wasm_out_qemu_ldst_ordinal_event_array_addr(s, base);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (int64_t)(uintptr_t)value_ptr);
    tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, 0);
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_store_guest_addr(
    TCGContext *s, uint64_t *base, TCGReg addr_reg, uint32_t addr_offset)
{
    tcg_wasm_out_qemu_ldst_ordinal_event_array_addr(s, base);
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, 0);
}

static void tcg_wasm_out_qemu_ldst_ordinal_event_record(
    TCGContext *s, enum Wasm64QemuLdstStat stat, uint8_t ordinal,
    TCGReg addr_reg, uint32_t addr_offset, MemOpIdx oi, int pc_slot)
{
    intptr_t ofs;

    if (!tcg_wasm_qemu_ldst_ordinal_event_target(s, ordinal) ||
        pc_slot < 0) {
        return;
    }

    tcg_wasm_out_op_const(
        s, OPC_I64_CONST,
        (int64_t)(uintptr_t)&wasm64_qemu_ldst_pc_ordinal_event_count);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_const(
        s, OPC_I64_CONST,
        (int64_t)(uintptr_t)&wasm64_qemu_ldst_pc_ordinal_event_count);
    tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP64_LOCAL_2_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_2_IDX);
    tcg_wasm_out_op_const(
        s, OPC_I64_CONST, WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX - 1);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_3_IDX);

    tcg_wasm_out_qemu_ldst_ordinal_event_store_local(
        s, wasm64_qemu_ldst_pc_ordinal_event_index, TMP64_LOCAL_2_IDX);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_const(
        s, wasm64_qemu_ldst_pc_ordinal_event_pc, s->gen_pc_start);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_const(
        s, wasm64_qemu_ldst_pc_ordinal_event_ordinal, ordinal);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_const(
        s, wasm64_qemu_ldst_pc_ordinal_event_stat, stat);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_guest_addr(
        s, wasm64_qemu_ldst_pc_ordinal_event_guest_addr, addr_reg,
        addr_offset);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_const(
        s, wasm64_qemu_ldst_pc_ordinal_event_oi, oi);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_ptr(
        s, wasm64_qemu_ldst_pc_ordinal_event_count_before,
        &wasm64_qemu_ldst_pc_ordinal_stats[pc_slot][ordinal][stat]);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_ptr(
        s, wasm64_qemu_ldst_pc_ordinal_event_exact_pc5510e0,
        &wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER]);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_ptr(
        s, wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b1120,
        &wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER]);
    tcg_wasm_out_qemu_ldst_ordinal_event_store_ptr(
        s, wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b11dd,
        &wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER]);
}

static void tcg_wasm_out_qemu_ldst_ordinal_last_detail(
    TCGContext *s, enum Wasm64QemuLdstStat stat, uint8_t ordinal,
    TCGReg addr_reg, uint32_t addr_offset, MemOpIdx oi)
{
    int pc_slot;
    intptr_t ofs;

    if (!wasm64_qemu_ldst_pc_ordinal_stats_enabled_for_tb(s) ||
        ordinal >= WASM64_QEMU_LDST_ORDINAL_MAX) {
        return;
    }

    pc_slot = wasm64_qemu_ldst_pc_ordinal_slot_for_tb(s);
    if (pc_slot < 0) {
        return;
    }

    tcg_wasm_out_op_const(
        s, OPC_I64_CONST,
        (int64_t)(uintptr_t)
        &wasm64_qemu_ldst_pc_ordinal_last_guest_addr
            [pc_slot][ordinal][stat]);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);

    tcg_wasm_out_op_const(
        s, OPC_I64_CONST,
        (int64_t)(uintptr_t)
        &wasm64_qemu_ldst_pc_ordinal_last_oi[pc_slot][ordinal][stat]);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, oi);
    tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);

    tcg_wasm_out_qemu_ldst_ordinal_event_record(
        s, stat, ordinal, addr_reg, addr_offset, oi, pc_slot);
}

static void wasm64_exact_preprobe_stat_inc(TCGContext *s,
                                           enum Wasm64ExactPreprobeStat stat)
{
    if (wasm64_qemu_ldst_exact_preprobe_stats_enabled_for_codegen()) {
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_exact_preprobe_stats[stat]);
    }
}

static void wasm64_emit_postdiff_workunit_stats(TCGContext *s)
{
    int tag = wasm64_postdiff_workunit_tag_for_tb(s);

    if (!tag) {
        return;
    }

    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_postdiff_workunit_stats[WASM64_POSTDIFF_WORKUNIT_ENTER]);
    switch (tag) {
    case 1:
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC0_5B10EB]);
        break;
    case 2:
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC1_5B1120]);
        break;
    case 3:
        tcg_wasm_out_qemu_ldst_counter_inc(
            s, &wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC2_5510E0]);
        break;
    default:
        break;
    }
}

static void wasm64_postdiff_exact_probe_stat_inc(
    TCGContext *s, enum Wasm64PostdiffExactProbeStat stat)
{
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_postdiff_exact_probe_stats[stat]);
}

static void wasm64_emit_postdiff_pc2_clone_progress(TCGContext *s,
                                                    uint32_t stage)
{
    intptr_t helper_ptr;
    int64_t func_idx;

    if (!wasm64_postdiff_pc2_clone_progress_for_codegen()) {
        return;
    }

    helper_ptr = (intptr_t)wasm64_postdiff_pc2_clone_progress;
    func_idx = get_helper_idx(s, helper_ptr);
    if (func_idx < 0) {
        func_idx = register_helper(
            s, helper_ptr, "wasm64_postdiff_pc2_clone_progress");
        gen_func_type_postdiff_pc2_clone_progress(s);
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_op_const(s, OPC_I32_CONST, stage);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
}

static void wasm64_postdiff_exact_probe_count_result(
    TCGContext *s, enum Wasm64PostdiffExactProbeStat all_hit_stat,
    enum Wasm64PostdiffExactProbeStat miss_stat)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I64_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_postdiff_exact_probe_stat_inc(s, miss_stat);
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_postdiff_exact_probe_stat_inc(s, all_hit_stat);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_postdiff_exact_probe_load_env_add_to_local(
    TCGContext *s, uint8_t local, uint64_t env_offset, int64_t addend)
{
    wasm64_exact_preprobe_load_env_i64_to_local(s, local, env_offset);
    if (addend != 0) {
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
        tcg_wasm_out_op_const(s, OPC_I64_CONST, addend);
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, local);
    }
}

static void wasm64_postdiff_exact_probe_addr_local(
    TCGContext *s, uint8_t addr_local, MemOpIdx oi, bool is_ld)
{
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        addr_local, addr_local, oi, is_ld, 0);
    wasm64_exact_preprobe_accumulate_hit(s);
}

static void wasm64_postdiff_exact_probe_addr_local_to_host(
    TCGContext *s, uint8_t host_local, uint8_t addr_local, MemOpIdx oi,
    bool is_ld)
{
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        host_local, addr_local, oi, is_ld, 0);
    wasm64_exact_preprobe_accumulate_hit(s);
}

static void wasm64_postdiff_direct_prepare_addr_local_to_host(
    TCGContext *s, uint8_t host_local, uint8_t addr_local, MemOpIdx oi,
    bool is_ld)
{
    prepare_host_addr_wasm_local_to_locals(
        s, TMP32_LOCAL_0_IDX, EXACT_PREPROBE_ENTRY_LOCAL_IDX,
        host_local, addr_local, oi, is_ld, 0);
}

static void wasm64_postdiff_exact_probe_direct_ld_if_hit(
    TCGContext *s, uint8_t dst_local, uint8_t host_local, MemOpIdx oi)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ld_direct_local(s, dst_local, host_local,
                                      get_memop(oi));
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_postdiff_exact_probe_if_allhit_open(TCGContext *s)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
}

static void wasm64_postdiff_exact_probe_rip_pair(
    TCGContext *s, uint64_t rip_offset, int64_t addend, MemOpIdx lo_oi,
    MemOpIdx hi_oi)
{
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rip_offset, addend);
    wasm64_postdiff_exact_probe_addr_local(
        s, TMP64_LOCAL_2_IDX, lo_oi, true);
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rip_offset, addend + 8);
    wasm64_postdiff_exact_probe_addr_local(
        s, TMP64_LOCAL_2_IDX, hi_oi, true);
}

static void wasm64_emit_postdiff_exact_fastpath_guard_open(TCGContext *s);

static void wasm64_postdiff_direct_load_i64_guest_to_env(
    TCGContext *s, uint8_t addr_local, MemOpIdx oi, intptr_t env_offset)
{
    wasm64_postdiff_direct_prepare_addr_local_to_host(
        s, TMP64_LOCAL_1_IDX, addr_local, oi, true);
    tcg_wasm_out_qemu_ld_direct_local(
        s, TMP64_LOCAL_0_IDX, TMP64_LOCAL_1_IDX, get_memop(oi));
    wasm64_emit_i64_store_local_to_env(s, TMP64_LOCAL_0_IDX, env_offset);
}

static void wasm64_postdiff_direct_load_i32_guest_to_env_low(
    TCGContext *s, uint8_t addr_local, MemOpIdx oi, intptr_t env_offset)
{
    wasm64_postdiff_direct_prepare_addr_local_to_host(
        s, TMP64_LOCAL_1_IDX, addr_local, oi, true);
    tcg_wasm_out_qemu_ld_direct_local(
        s, TMP64_LOCAL_0_IDX, TMP64_LOCAL_1_IDX, get_memop(oi));
    wasm64_emit_i64_store_const_to_env(s, 0, env_offset);
    wasm64_emit_i64_store_const_to_env(s, 0, env_offset + 8);
    wasm64_emit_i32_store_local_to_env(s, TMP64_LOCAL_0_IDX, env_offset);
}

static void wasm64_postdiff_direct_load_rip_pair_to_env(
    TCGContext *s, uint64_t rip_offset, int64_t addend, MemOpIdx lo_oi,
    MemOpIdx hi_oi, intptr_t env_offset)
{
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rip_offset, addend);
    wasm64_postdiff_direct_load_i64_guest_to_env(
        s, TMP64_LOCAL_2_IDX, lo_oi, env_offset);
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rip_offset, addend + 8);
    wasm64_postdiff_direct_load_i64_guest_to_env(
        s, TMP64_LOCAL_2_IDX, hi_oi, env_offset + 8);
}

static void wasm64_emit_postdiff_5b11dd_direct_clone(TCGContext *s)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    const MemOpIdx ld32_oi = 0x14042;
    const MemOpIdx st32_oi = 0x14042;
    const MemOpIdx ld64_oi = 0x14062;
    const MemOpIdx rip_lo_oi = 0x15062;
    const MemOpIdx rip_hi_oi = 0x15c62;
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rbp_offset;
    uint64_t rcx_offset;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rbp_offset = rax_offset + 40;
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_DIRECT_ENTER);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -56);
    wasm64_postdiff_direct_prepare_addr_local_to_host(
        s, TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, st32_oi, false);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, rax_offset);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, TMP64_LOCAL_1_IDX, get_memop(st32_oi), 0);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -48);
    wasm64_postdiff_direct_load_i64_guest_to_env(
        s, TMP64_LOCAL_2_IDX, ld64_oi, rax_offset);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -56);
    wasm64_postdiff_direct_load_i64_guest_to_env(
        s, TMP64_LOCAL_2_IDX, ld32_oi, rcx_offset);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -40);
    wasm64_postdiff_direct_load_i64_guest_to_env(
        s, TMP64_LOCAL_2_IDX, ld64_oi, rdx_offset);

    wasm64_emit_i64_store_const_to_env(s, 0, 0x4a0);
    wasm64_emit_i64_store_const_to_env(s, 0, 0x4a8);
    wasm64_postdiff_direct_load_rip_pair_to_env(
        s, rip_offset, -0x116d, rip_lo_oi, rip_hi_oi, 0x4e0);
    wasm64_postdiff_direct_load_rip_pair_to_env(
        s, rip_offset, -0x117d, rip_lo_oi, rip_hi_oi, 0x520);
    wasm64_postdiff_direct_load_rip_pair_to_env(
        s, rip_offset, -0x118d, rip_lo_oi, rip_hi_oi, 0x560);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_2_IDX, rax_offset);
    wasm64_postdiff_direct_load_i32_guest_to_env_low(
        s, TMP64_LOCAL_2_IDX, ld32_oi, 0x3e0);
    wasm64_emit_i64_sub1_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset);
    wasm64_emit_v128_shuffle_env_to_env(s, punpcklbw, 0x3e0, 0x4a0, 0x3e0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_V128_OR, 0x3e0, 0x520, 0x3e0);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_2_IDX, rdx_offset);
    wasm64_postdiff_direct_load_i32_guest_to_env_low(
        s, TMP64_LOCAL_2_IDX, ld32_oi, 0x420);
    wasm64_emit_v128_shuffle_env_to_env(s, punpcklbw, 0x420, 0x4a0, 0x420);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_SUB, 0x4e0, 0x3e0,
                                       0x460);
    wasm64_emit_v128_pshufw_env_to_env(s, 0x460, 0x460, false);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_MUL, 0x420, 0x460,
                                       0x420);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x420, 0x560,
                                       0x420);
    wasm64_emit_v128_copy_env_to_env(s, 0x420, 0x460);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x420, 8,
                                          0x420);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I16X8_ADD, 0x460, 0x420,
                                       0x460);
    wasm64_emit_v128_shift_imm_env_to_env(s, SIMD_I16X8_SHR_U, 0x460, 8,
                                          0x460);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I8X16_ADD_SAT_U, 0x3e0,
                                       0x460, 0x3e0);
    wasm64_emit_v128_binary_env_to_env(s, SIMD_I8X16_NARROW_I16X8_U, 0x3e0,
                                       0x3e0, 0x3e0);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_2_IDX, rdx_offset);
    wasm64_postdiff_direct_prepare_addr_local_to_host(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, TMP64_LOCAL_2_IDX,
        st32_oi, false);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, 0x3e0);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX,
        get_memop(st32_oi), 0);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_STORE);

    wasm64_emit_i64_add_const_env_to_env(s, rax_offset, 4);
    wasm64_emit_i64_add_const_env_to_env(s, rdx_offset, 4);
    wasm64_emit_i8_store_const_to_env(s, 1, -12);
    wasm64_emit_i32_store_const_to_env(s, 0x12, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffffffffULL);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_i64_store_const_to_env(
        s, wasm64_postdiff_workunit_pc1 + 0xf0, rip_offset);
    wasm64_emit_target_workunit_sync_tcg_globals(
        s, rax_offset, rcx_offset, rdx_offset);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_TAKEN_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_store_const_to_env(
        s, wasm64_postdiff_workunit_pc1 + 0x145, rip_offset);
    if (wasm64_postdiff_fastpath_fallthrough_clean_for_codegen()) {
        wasm64_emit_i8_store_const_to_env(s, 0, -16);
    }
    wasm64_emit_target_workunit_sync_tcg_globals(
        s, rax_offset, rcx_offset, rdx_offset);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_postdiff_exact_probe_5b11dd_staged(TCGContext *s)
{
    const MemOpIdx ld32_oi = 0x14042;
    const MemOpIdx st32_oi = 0x14042;
    const MemOpIdx ld64_oi = 0x14062;
    const MemOpIdx rip_lo_oi = 0x15062;
    const MemOpIdx rip_hi_oi = 0x15c62;
    const uint64_t rip_offset = 0x100;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rbp_offset;
    bool staged_preprobe = wasm64_postdiff_5b11dd_staged_preprobe_for_codegen();
    bool direct_body = wasm64_postdiff_5b11dd_direct_body_for_codegen();

    if (!staged_preprobe && !direct_body) {
        return;
    }

    wasm64_postdiff_workunit_init_pcs();
    if (s->gen_pc_start != wasm64_postdiff_workunit_pc1 + 0xbd) {
        return;
    }

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rbp_offset = rax_offset + 40;

    wasm64_postdiff_exact_probe_stat_inc(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -56);
    wasm64_postdiff_exact_probe_addr_local(
        s, TMP64_LOCAL_2_IDX, st32_oi, false);
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -56);
    wasm64_postdiff_exact_probe_addr_local(
        s, TMP64_LOCAL_2_IDX, ld32_oi, true);

    wasm64_postdiff_exact_probe_rip_pair(s, rip_offset, -0x116d, rip_lo_oi,
                                         rip_hi_oi);
    wasm64_postdiff_exact_probe_rip_pair(s, rip_offset, -0x117d, rip_lo_oi,
                                         rip_hi_oi);
    wasm64_postdiff_exact_probe_rip_pair(s, rip_offset, -0x118d, rip_lo_oi,
                                         rip_hi_oi);

    wasm64_postdiff_exact_probe_if_allhit_open(s);
    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -48);
    wasm64_postdiff_exact_probe_addr_local_to_host(
        s, TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, ld64_oi, true);
    wasm64_postdiff_exact_probe_direct_ld_if_hit(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, TMP64_LOCAL_1_IDX, ld64_oi);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, TMP64_LOCAL_2_IDX, rbp_offset, -40);
    wasm64_postdiff_exact_probe_addr_local_to_host(
        s, TMP64_LOCAL_1_IDX, TMP64_LOCAL_2_IDX, ld64_oi, true);
    wasm64_postdiff_exact_probe_direct_ld_if_hit(
        s, TMP64_LOCAL_3_IDX, TMP64_LOCAL_1_IDX, ld64_oi);
    tcg_wasm_out_op(s, OPC_END);

    wasm64_postdiff_exact_probe_if_allhit_open(s);
    wasm64_postdiff_exact_probe_addr_local_to_host(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX,
        EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, ld32_oi, true);
    wasm64_postdiff_exact_probe_addr_local_to_host(
        s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, TMP64_LOCAL_3_IDX,
        ld32_oi, true);
    wasm64_postdiff_exact_probe_addr_local_to_host(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, TMP64_LOCAL_3_IDX,
        st32_oi, false);
    tcg_wasm_out_op(s, OPC_END);

    wasm64_postdiff_exact_probe_count_result(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ALL_HIT,
        WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_MISS);

    if (direct_body) {
        wasm64_postdiff_exact_probe_if_allhit_open(s);
        wasm64_emit_postdiff_exact_fastpath_guard_open(s);
        wasm64_emit_postdiff_5b11dd_direct_clone(s);
        tcg_wasm_out_op(s, OPC_END);
        tcg_wasm_out_op(s, OPC_END);
    }
}

static void wasm64_emit_postdiff_exact_probe_5b1120(TCGContext *s)
{
    MemOpIdx oi = make_memop_idx(MO_128 | MO_ATOM_NONE | MO_UNALN, 2);

    wasm64_postdiff_exact_probe_stat_inc(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    wasm64_emit_target_pc_exact_preprobe_env_regs(s, oi);
    wasm64_postdiff_exact_probe_count_result(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ALL_HIT,
        WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_MISS);
}

static void wasm64_emit_postdiff_exact_probe_5510e0(TCGContext *s)
{
    MemOpIdx oi_un = make_memop_idx(MO_128 | MO_ATOM_NONE | MO_UNALN, 2);
    MemOpIdx oi_al16 =
        make_memop_idx(MO_128 | MO_ATOM_NONE | MO_ALIGN_16, 2);
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rbp_offset;
    int i;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rbp_offset = rax_offset + 40;

    wasm64_postdiff_exact_probe_stat_inc(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, rax_offset, 0);
    wasm64_postdiff_exact_probe_addr_local(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, oi_un, true);

    for (i = 0; i < 3; i++) {
        wasm64_postdiff_exact_probe_load_env_add_to_local(
            s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, rbp_offset, -0x30);
        wasm64_postdiff_exact_probe_addr_local(
            s, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, oi_al16, true);
    }

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, rax_offset, 0);
    wasm64_postdiff_exact_probe_addr_local(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, oi_un, false);

    wasm64_postdiff_exact_probe_count_result(
        s, WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ALL_HIT,
        WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_MISS);
}

static void wasm64_emit_postdiff_exact_template_probe(TCGContext *s)
{
    if (wasm64_postdiff_exact_template_fastpath_for_codegen()) {
        return;
    }

    switch (wasm64_postdiff_exact_probe_tag_for_tb(s)) {
    case 1:
        wasm64_postdiff_exact_probe_stat_inc(
            s, WASM64_POSTDIFF_EXACT_PROBE_PC0_5B10EB_ENTER);
        break;
    case 2:
        wasm64_emit_postdiff_exact_probe_5b1120(s);
        break;
    case 3:
        wasm64_emit_postdiff_exact_probe_5510e0(s);
        break;
    default:
        break;
    }
}

static void wasm64_emit_postdiff_5510e0_finish_after_store(
    TCGContext *s, intptr_t rax_offset, intptr_t rcx_offset)
{
    const uint64_t rip_offset = 0x100;
    const uint64_t cc_dst_offset = 0x110;
    const uint64_t cc_src_offset = 0x118;
    const uint64_t cc_op_offset = 0x128;

    wasm64_emit_i64_sub1_i32wrap_env_to_env_and_cc(
        s, rcx_offset, cc_dst_offset, cc_src_offset);
    wasm64_emit_i64_add_const_env_to_env(s, rax_offset, 0x10);
    wasm64_emit_i8_store_const_to_env(s, 1, -16);
    wasm64_emit_i32_store_const_to_env(s, 0x12, cc_op_offset);

    wasm64_emit_i64_load_env_to_local(s, TMP64_LOCAL_0_IDX, cc_dst_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0xffffffffULL);
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op(s, OPC_I64_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_i64_store_const_to_env(
        s, wasm64_postdiff_workunit_pc2, rip_offset);
    if (wasm64_postdiff_pc2_taken_direct_loop_for_codegen()) {
        wasm64_emit_postdiff_pc2_taken_direct_loop_or_resume_current(
            s, rax_offset, rcx_offset, 5);
    } else if (wasm64_postdiff_pc2_taken_resume_current_for_codegen()) {
        wasm64_exact_preprobe_stat_inc(
            s,
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT);
        wasm64_emit_postdiff_pc2_clone_progress(s, 107);
        wasm64_emit_postdiff_pc2_sync_tcg_globals(
            s, rax_offset, rcx_offset);
        wasm64_emit_resume_current_from_block_zero(s);
    } else {
        wasm64_exact_preprobe_stat_inc(
            s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT);
        wasm64_emit_postdiff_pc2_clone_progress(s, 105);
        tcg_wasm_out_exit_tb(s, 0);
    }
    tcg_wasm_out_op(s, OPC_ELSE);
    wasm64_emit_i64_store_const_to_env(
        s, wasm64_postdiff_workunit_pc2 + 0x70, rip_offset);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_emit_postdiff_pc2_clone_progress(s, 106);
    tcg_wasm_out_exit_tb(s, 0);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_emit_postdiff_5510e0_v128_clone(TCGContext *s)
{
    static const uint8_t punpcklbw[16] = {
        0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23,
    };
    static const uint8_t punpckhbw[16] = {
        8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31,
    };
    const uint8_t v3e0 = TARGET_WORKUNIT_V128_0_IDX;
    const uint8_t v420 = TARGET_WORKUNIT_V128_1_IDX;
    const uint8_t v460 = TARGET_WORKUNIT_V128_2_IDX;
    const uint8_t v4a0 = TARGET_WORKUNIT_V128_4_IDX;
    const uint8_t vtmp = TARGET_WORKUNIT_V128_5_IDX;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rcx_offset;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rcx_offset = rax_offset + 8;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER);
    wasm64_emit_postdiff_pc2_clone_progress(s, 101);

    wasm64_emit_v128_load_host_local_to_local(
        s, v3e0, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, 0);
    wasm64_emit_v128_load_env_to_local(s, v420, 0x560);
    wasm64_emit_v128_load_host_local_to_local(
        s, vtmp, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, 0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_SUB, v420, vtmp, v420);
    wasm64_emit_postdiff_pc2_clone_progress(s, 102);

    wasm64_emit_v128_copy_local_to_local(s, v3e0, v460);
    wasm64_emit_v128_load_env_to_local(s, vtmp, 0x4e0);
    wasm64_emit_v128_shuffle_local_to_local(
        s, punpcklbw, v3e0, vtmp, v3e0);
    wasm64_emit_v128_shuffle_local_to_local(
        s, punpckhbw, v460, vtmp, v460);
    wasm64_emit_v128_pshufw_local_to_local(s, v420, v420, false);
    wasm64_emit_v128_pshufw_local_to_local(s, v420, v420, true);

    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_MUL, v3e0, v420, v3e0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_MUL, v460, v420, v460);
    wasm64_emit_v128_load_env_to_local(s, vtmp, 0x520);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v3e0, vtmp, v3e0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v460, vtmp, v460);

    wasm64_emit_v128_copy_local_to_local(s, v3e0, v420);
    wasm64_emit_v128_shift_imm_local_to_local(
        s, SIMD_I16X8_SHR_U, v3e0, 8, v3e0);
    wasm64_emit_v128_copy_local_to_local(s, v460, v4a0);
    wasm64_emit_v128_shift_imm_local_to_local(
        s, SIMD_I16X8_SHR_U, v460, 8, v460);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v420, v3e0, v420);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I16X8_ADD, v4a0, v460, v4a0);
    wasm64_emit_v128_shift_imm_local_to_local(
        s, SIMD_I16X8_SHR_U, v420, 8, v420);
    wasm64_emit_v128_shift_imm_local_to_local(
        s, SIMD_I16X8_SHR_U, v4a0, 8, v4a0);

    wasm64_emit_v128_load_host_local_to_local(
        s, vtmp, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, 0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I8X16_ADD_SAT_U, v420, vtmp, v420);
    wasm64_emit_v128_load_host_local_to_local(
        s, vtmp, EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX, 0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I8X16_ADD_SAT_U, v4a0, vtmp, v4a0);
    wasm64_emit_v128_binary_local_to_local(
        s, SIMD_I8X16_NARROW_I16X8_U, v420, v4a0, v420);
    wasm64_emit_postdiff_pc2_clone_progress(s, 103);

    wasm64_emit_v128_store_local_to_host_local(
        s, v420, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, 0);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE);
    wasm64_emit_postdiff_pc2_clone_progress(s, 104);
    wasm64_emit_postdiff_5510e0_finish_after_store(s, rax_offset, rcx_offset);
}

static void wasm64_emit_postdiff_exact_probe_5b11ba(TCGContext *s)
{
    const MemOpIdx st_oi = 0x14062;
    uint64_t rax_offset;
    uint64_t rdx_offset;
    uint64_t rbp_offset;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);
    rbp_offset = rax_offset + 40;

    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, rbp_offset, -48);
    wasm64_postdiff_exact_probe_addr_local(
        s, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX, st_oi, false);

    wasm64_postdiff_exact_probe_load_env_add_to_local(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, rbp_offset, -40);
    wasm64_postdiff_exact_probe_addr_local(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, st_oi, false);

    wasm64_exact_preprobe_count_result(s);
}

static void wasm64_emit_postdiff_5b11ba_store_clone(TCGContext *s)
{
    const MemOpIdx st_oi = 0x14062;
    const uint64_t rip_offset = 0x100;
    uint64_t rax_offset;
    uint64_t rdx_offset;

    wasm64_qemu_ldst_exact_preprobe_env_offsets(&rax_offset, &rdx_offset);

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_ENTER);

    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, rax_offset);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, EXACT_PREPROBE_RAX_HOST_LOCAL_IDX,
        get_memop(st_oi), 0);
    wasm64_emit_i64_load_env_to_global(s, TCG_REG_TMP, rdx_offset);
    tcg_wasm_out_qemu_st_direct_offset(
        s, TCG_REG_TMP, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX,
        get_memop(st_oi), 0);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_STORE);

    wasm64_emit_i8_store_const_to_env(s, 1, -12);
    wasm64_emit_i64_add_const_env_to_env(s, rip_offset, 0x15);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_FALLTHROUGH_EXIT);
    tcg_wasm_out_exit_tb(s, 0);
}

static void wasm64_emit_postdiff_exact_fastpath_guard_open(TCGContext *s)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    ofs = tcg_wasm_out_norm_ptr(s, -20);
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_GE_S);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_i8_store_const_to_env(s, 0, -16);
}

static void wasm64_emit_postdiff_exact_template_fastpath(TCGContext *s)
{
    int tag = wasm64_postdiff_exact_fastpath_tag_for_tb(s);

    if (!tag) {
        return;
    }

    if (tag == 2) {
        wasm64_emit_postdiff_exact_probe_5b1120(s);
    } else if (tag == 3) {
        wasm64_emit_postdiff_exact_probe_5510e0(s);
    } else if (tag == 4) {
        wasm64_emit_postdiff_exact_probe_5b11ba(s);
    } else {
        return;
    }

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_postdiff_exact_fastpath_guard_open(s);
    if (tag == 2) {
        wasm64_emit_target_workunit_local_v128_clone_absolute_rip(
            s, wasm64_postdiff_workunit_pc1,
            wasm64_postdiff_workunit_pc1 + 0x9a);
    } else if (tag == 3) {
        wasm64_emit_postdiff_5510e0_v128_clone(s);
    } else {
        wasm64_emit_postdiff_5b11ba_store_clone(s);
    }
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_op(s, OPC_END);
}

static void wasm64_canonicalize_memop_i128_as_i64(MemOp ret[2], MemOp orig)
{
    MemOp mop_1 = orig, mop_2;
    MemOp atom = mop_1 & MO_ATOM_MASK;

    tcg_debug_assert((orig & MO_SIZE) == MO_128);
    tcg_debug_assert((orig & MO_BSWAP) == 0);
    tcg_debug_assert(atom == MO_ATOM_NONE || atom == MO_ATOM_IFALIGN_PAIR);

    mop_1 = (mop_1 & ~MO_SIZE) | MO_64;
    mop_2 = mop_1;

    switch (mop_1 & MO_AMASK) {
    case MO_UNALN:
    case MO_ALIGN_2:
    case MO_ALIGN_4:
        break;
    case MO_ALIGN_8:
        mop_1 = (mop_1 & ~MO_AMASK) | MO_ALIGN;
        mop_2 = mop_1;
        break;
    case MO_ALIGN:
        mop_1 = (mop_1 & ~MO_AMASK) | MO_ALIGN_16;
        break;
    case MO_ALIGN_16:
    case MO_ALIGN_32:
    case MO_ALIGN_64:
        mop_2 = (mop_2 & ~MO_AMASK) | MO_ALIGN;
        break;
    default:
        g_assert_not_reached();
    }

    ret[0] = mop_1;
    ret[1] = mop_2;
}

static bool wasm64_qemu_ldst_i128_pair_safe(MemOp mop)
{
    if (mop & MO_BSWAP) {
        return false;
    }

    switch (mop & MO_ATOM_MASK) {
    case MO_ATOM_NONE:
    case MO_ATOM_IFALIGN_PAIR:
        return true;
    case MO_ATOM_IFALIGN:
    case MO_ATOM_SUBALIGN:
    case MO_ATOM_WITHIN16:
    case MO_ATOM_WITHIN16_PAIR:
        return false;
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_qemu_ld_direct_local(
    TCGContext *s, uint8_t result_local, uint8_t base, MemOp opc)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    switch (opc & MO_SSIZE) {
    case MO_UB:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD8_U, 0, ofs);
        break;
    case MO_SB:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD8_S, 0, ofs);
        break;
    case MO_UW:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD16_U, 0, ofs);
        break;
    case MO_SW:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD16_S, 0, ofs);
        break;
    case MO_UL:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD32_U, 0, ofs);
        break;
    case MO_SL:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD32_S, 0, ofs);
        break;
    case MO_UQ:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        break;
    default:
        g_assert_not_reached();
    }
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, result_local);
}

static void tcg_wasm_out_qemu_ld_direct_local_offset(
    TCGContext *s, uint8_t result_local, uint8_t base, MemOp opc,
    uint32_t host_offset)
{
    intptr_t ofs;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
    ofs = tcg_wasm_out_norm_ptr(s, host_offset);
    switch (opc & MO_SSIZE) {
    case MO_UB:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD8_U, 0, ofs);
        break;
    case MO_SB:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD8_S, 0, ofs);
        break;
    case MO_UW:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD16_U, 0, ofs);
        break;
    case MO_SW:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD16_S, 0, ofs);
        break;
    case MO_UL:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD32_U, 0, ofs);
        break;
    case MO_SL:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD32_S, 0, ofs);
        break;
    case MO_UQ:
        tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
        break;
    default:
        g_assert_not_reached();
    }
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, result_local);
}

static void tcg_wasm_out_qemu_ld_helper_to_local(
    TCGContext *s, uint8_t result_local, TCGReg addr_reg,
    uint32_t addr_offset, MemOpIdx oi)
{
    intptr_t helper_idx;
    int64_t func_idx;
    uint8_t ordinal;

    helper_idx = (intptr_t)qemu_ld_helper_ptr(oi);
    func_idx = get_helper_idx(s, helper_idx);
    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_ld_helper_name(oi));
        gen_func_type_qemu_ld(s, oi);
    }

    wasm64_current_tb_seen_load_mmu_helper = true;
    tcg_wasm_out_qemu_helper_call_boundary(s);
    ordinal = wasm64_qemu_ldst_alloc_stat_ordinal();
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, ordinal);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, result_local);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_helper_return_checkpoint(s);
}

static void tcg_wasm_out_qemu_ld_helper_local_to_global_in_miss(
    TCGContext *s, TCGReg data_reg, uint8_t addr_local,
    uint32_t addr_offset, MemOpIdx oi)
{
    intptr_t helper_idx = (intptr_t)qemu_ld_helper_ptr(oi);
    int64_t func_idx = get_helper_idx(s, helper_idx);

    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_ld_helper_name(oi));
        gen_func_type_qemu_ld(s, oi);
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr_local(s, addr_local, addr_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(data_reg));
}

static int tcg_wasm_out_qemu_ld_to_local(TCGContext *s, uint8_t result_local,
                                         TCGReg addr_reg, uint32_t addr_offset,
                                         MemOpIdx oi)
{
    intptr_t helper_idx;
    int64_t func_idx;
    MemOp mop = get_memop(oi);
    uint8_t base_var, hit_var;
    uint8_t ordinal;

    if (wasm64_force_qemu_ldst_helper()) {
        tcg_wasm_out_qemu_ld_helper_to_local(s, result_local, addr_reg,
                                             addr_offset, oi);
        return -1;
    }
    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(true, mop, addr_reg, addr_offset,
                                         result_local);
    }
    ordinal = wasm64_qemu_ldst_alloc_stat_ordinal();

    helper_idx = (intptr_t)qemu_ld_helper_ptr(oi);
    func_idx = get_helper_idx(s, helper_idx);
    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_ld_helper_name(oi));
        gen_func_type_qemu_ld(s, oi);
    }

    wasm64_current_tb_seen_load_mmu_helper = true;
    base_var = prepare_host_addr_wasm(s, &hit_var, addr_reg, oi, true,
                                      addr_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_LD_HIT, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, ordinal);
    tcg_wasm_out_qemu_ld_direct_local(s, result_local, base_var, mop);
    tcg_wasm_out_op(s, OPC_END);

    /*
     * update the block index so that the possible rewinding will
     * skip this block
     */
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_LD_MISS, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, ordinal);

    /* call the target helper */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);

    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, result_local);
    tcg_wasm_out_handle_unwinding(s);

    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_helper_return_checkpoint_if_miss(s, hit_var);
    return hit_var;
}

static void tcg_wasm_out_qemu_ld_global_checkpoint_in_miss(
    TCGContext *s, TCGReg data_reg, TCGReg addr_reg, uint32_t addr_offset,
    MemOpIdx oi)
{
    intptr_t helper_idx;
    int64_t func_idx;
    MemOp mop = get_memop(oi);
    uint8_t base_var, hit_var;
    uint8_t ordinal;

    if (wasm64_force_qemu_ldst_helper()) {
        tcg_wasm_out_qemu_ld_helper_to_local(s, TMP64_LOCAL_0_IDX, addr_reg,
                                             addr_offset, oi);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(data_reg));
        tcg_wasm_out_load_helper_global_in_miss_checkpoint(s);
        return;
    }
    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(true, mop, addr_reg, addr_offset,
                                         data_reg);
    }
    ordinal = wasm64_qemu_ldst_alloc_stat_ordinal();

    helper_idx = (intptr_t)qemu_ld_helper_ptr(oi);
    func_idx = get_helper_idx(s, helper_idx);
    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_ld_helper_name(oi));
        gen_func_type_qemu_ld(s, oi);
    }

    wasm64_current_tb_seen_load_mmu_helper = true;
    base_var = prepare_host_addr_wasm(s, &hit_var, addr_reg, oi, true,
                                      addr_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_LD_HIT, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, ordinal);
    tcg_wasm_out_qemu_ld_direct_local(s, TMP64_LOCAL_0_IDX, base_var, mop);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(data_reg));
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_LD_MISS, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, ordinal);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(data_reg));
    tcg_wasm_out_load_helper_global_in_miss_checkpoint_end_if(s);
}

static void tcg_wasm_out_qemu_ld(TCGContext *s, TCGReg data_reg,
                                 TCGReg addr_reg, MemOpIdx oi)
{
    int checkpoint_var;

    if (wasm64_tcg_exit_after_load_helper_global_in_miss()) {
        tcg_wasm_out_qemu_ld_global_checkpoint_in_miss(
            s, data_reg, addr_reg, 0, oi);
        return;
    }

    checkpoint_var = tcg_wasm_out_qemu_ld_to_local(
        s, TMP64_LOCAL_0_IDX, addr_reg, 0, oi);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(data_reg));
    if (checkpoint_var < 0) {
        tcg_wasm_out_load_helper_global_checkpoint(s);
    } else {
        tcg_wasm_out_load_helper_global_checkpoint_if_miss(
            s, checkpoint_var);
    }
}

static void *qemu_st_helper_ptr(uint32_t oi)
{
    MemOp mop = get_memop(oi);
    switch (mop & MO_SIZE) {
    case MO_8:
        return helper_stb_mmu;
    case MO_16:
        return helper_stw_mmu;
    case MO_32:
        return helper_stl_mmu;
    case MO_64:
        return helper_stq_mmu;
    default:
        g_assert_not_reached();
    }
}

static const char *qemu_st_helper_name(uint32_t oi)
{
    MemOp mop = get_memop(oi);
    switch (mop & MO_SIZE) {
    case MO_8:
        return "helper_stb_mmu";
    case MO_16:
        return "helper_stw_mmu";
    case MO_32:
        return "helper_stl_mmu";
    case MO_64:
        return "helper_stq_mmu";
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_qemu_st_direct(
    TCGContext *s, TCGReg lo, uint8_t base, MemOp opc)
{
    intptr_t ofs;
    switch (opc & (MO_SSIZE)) {
    case MO_8:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, 0);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE8, 0, ofs);
        break;
    case MO_16:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, 0);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE16, 0, ofs);
        break;
    case MO_32:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, 0);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE32, 0, ofs);
        break;
    case MO_64:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, 0);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
        break;
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_qemu_st_direct_offset(
    TCGContext *s, TCGReg lo, uint8_t base, MemOp opc, uint32_t host_offset)
{
    intptr_t ofs;

    switch (opc & MO_SSIZE) {
    case MO_8:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, host_offset);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE8, 0, ofs);
        break;
    case MO_16:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, host_offset);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE16, 0, ofs);
        break;
    case MO_32:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, host_offset);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE32, 0, ofs);
        break;
    case MO_64:
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base);
        ofs = tcg_wasm_out_norm_ptr(s, host_offset);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(lo));
        tcg_wasm_out_op_ldst(s, OPC_I64_STORE, 0, ofs);
        break;
    default:
        g_assert_not_reached();
    }
}

static void tcg_wasm_out_qemu_st_helper_offset(
    TCGContext *s, TCGReg data_reg, TCGReg addr_reg, uint32_t addr_offset,
    MemOpIdx oi)
{
    intptr_t helper_idx;
    int64_t func_idx;
    MemOp mop = get_memop(oi);
    uint8_t ordinal;

    helper_idx = (intptr_t)qemu_st_helper_ptr(oi);
    func_idx = get_helper_idx(s, helper_idx);
    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_st_helper_name(oi));
        gen_func_type_qemu_st(s, oi);
    }

    tcg_wasm_out_qemu_helper_call_boundary(s);
    ordinal = wasm64_qemu_ldst_alloc_stat_ordinal();
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, ordinal);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    switch (mop & MO_SSIZE) {
    case MO_UQ:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        break;
    default:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        break;
    }
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_store_helper_return_checkpoint(s);
}

static void tcg_wasm_out_qemu_st_helper_offset_in_miss(
    TCGContext *s, TCGReg data_reg, TCGReg addr_reg, uint32_t addr_offset,
    MemOpIdx oi)
{
    intptr_t helper_idx = (intptr_t)qemu_st_helper_ptr(oi);
    int64_t func_idx = get_helper_idx(s, helper_idx);
    MemOp mop = get_memop(oi);

    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_st_helper_name(oi));
        gen_func_type_qemu_st(s, oi);
    }

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    switch (mop & MO_SSIZE) {
    case MO_UQ:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        break;
    default:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        break;
    }
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_handle_unwinding(s);
}

static void tcg_wasm_out_qemu_st_offset(TCGContext *s, TCGReg data_reg,
                                        TCGReg addr_reg, uint32_t addr_offset,
                                        MemOpIdx oi)
{
    intptr_t helper_idx;
    int64_t func_idx;
    MemOp mop = get_memop(oi);
    uint8_t base_var, hit_var;
    uint8_t ordinal;

    tcg_wasm_out_store_after_load_helper_split(s);

    if (wasm64_force_qemu_ldst_helper()) {
        tcg_wasm_out_qemu_st_helper_offset(s, data_reg, addr_reg,
                                           addr_offset, oi);
        return;
    }
    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(false, mop, addr_reg, addr_offset,
                                         data_reg);
    }
    ordinal = wasm64_qemu_ldst_alloc_stat_ordinal();

    helper_idx = (intptr_t)qemu_st_helper_ptr(oi);
    func_idx = get_helper_idx(s, helper_idx);
    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, qemu_st_helper_name(oi));
        gen_func_type_qemu_st(s, oi);
    }

    base_var = prepare_host_addr_wasm(s, &hit_var, addr_reg, oi, false,
                                      addr_offset);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_ST_HIT, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_HIT, ordinal);
    tcg_wasm_out_qemu_st_direct(s, data_reg, base_var, mop); /* fast path */
    tcg_wasm_out_op(s, OPC_END);

    /*
     * update the block index so that the possible rewinding will
     * skip this block
     */
    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_ordinal_last_detail(
        s, WASM64_QEMU_LDST_ST_MISS, ordinal, addr_reg, addr_offset, oi);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, ordinal);

    /* call the target helper */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr_reg, addr_offset);
    switch (mop & MO_SSIZE) {
    case MO_UQ:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        break;
    default:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(data_reg));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        break;
    }
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);

    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_handle_unwinding(s);

    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_store_helper_return_checkpoint_if_miss(s, hit_var);
}

static void tcg_wasm_out_qemu_st(TCGContext *s, TCGReg data_reg,
                                 TCGReg addr_reg, MemOpIdx oi)
{
    tcg_wasm_out_qemu_st_offset(s, data_reg, addr_reg, 0, oi);
}

static void tcg_out_op_l(TCGContext *s, TCGOpcode op, TCGLabel *l0)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_L, 1, (uintptr_t)l0, 0, 0, 0, 0, 0);
    tcg_out_reloc(s, s->code_ptr, 20, l0, 0);
    insn = deposit32(insn, 0, 8, op);
    tcg_out32(s, insn);
}

static void tcg_out_op_p(TCGContext *s, TCGOpcode op, void *p0)
{
    tcg_insn_unit_tci insn = 0;
    intptr_t diff;

    tcg_wasm64_record_out_op(op);
    /* Special case for exit_tb: map null -> 0. */
    if (p0 == NULL) {
        diff = 0;
    } else {
        diff = p0 - (void *)(s->code_ptr + 4);
        tcg_debug_assert(diff != 0);
        if (diff != sextract32(diff, 0, 20)) {
            tcg_raise_tb_overflow(s);
        }
    }
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_P, 1, (uint64_t)diff, 0, 0, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 12, 20, diff);
    tcg_out32(s, insn);
}

static void tcg_out_op_r(TCGContext *s, TCGOpcode op, TCGReg r0)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_R, 1, r0, 0, 0, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    tcg_out32(s, insn);
}

static void tcg_out_op_v(TCGContext *s, TCGOpcode op)
{
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_V, 0, 0, 0, 0, 0, 0, 0);
    tcg_out32(s, (uint8_t)op);
}

static void tcg_out_op_ri(TCGContext *s, TCGOpcode op, TCGReg r0, int32_t i1)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(i1 == sextract32(i1, 0, 20));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RI, 2, r0, (uint64_t)i1, 0, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 20, i1);
    tcg_out32(s, insn);
}

static void tcg_out_op_rl(TCGContext *s, TCGOpcode op, TCGReg r0, TCGLabel *l1)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RL, 2, r0, (uintptr_t)l1, 0, 0, 0, 0);
    tcg_out_reloc(s, s->code_ptr, 20, l1, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    tcg_out32(s, insn);
}

static void tcg_out_op_rr(TCGContext *s, TCGOpcode op, TCGReg r0, TCGReg r1)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RR, 2, r0, r1, 0, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrm(TCGContext *s, TCGOpcode op,
                           TCGReg r0, TCGReg r1, TCGArg m2)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(m2 == extract32(m2, 0, 16));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRM, 3, r0, r1, m2, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 16, m2);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrr(TCGContext *s, TCGOpcode op,
                           TCGReg r0, TCGReg r1, TCGReg r2)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRR, 3, r0, r1, r2, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrr(TCGContext *s, TCGOpcode op,
                            TCGReg r0, TCGReg r1,
                            TCGReg r2, TCGReg r3)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRR, 4, r0, r1, r2, r3, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 4, r3);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrs(TCGContext *s, TCGOpcode op,
                            TCGReg r0, TCGReg r1, TCGReg r2, int32_t i3)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(i3 == sextract32(i3, 0, 12));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRS, 4, r0, r1, r2, (uint64_t)i3, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 12, i3);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrs(TCGContext *s, TCGOpcode op,
                           TCGReg r0, TCGReg r1, intptr_t i2)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(i2 == sextract32(i2, 0, 16));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRS, 3, r0, r1, (uint64_t)i2, 0, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 16, i2);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrbb(TCGContext *s, TCGOpcode op, TCGReg r0,
                            TCGReg r1, uint8_t b2, uint8_t b3)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(b2 == extract32(b2, 0, 6));
    tcg_debug_assert(b3 == extract32(b3, 0, 6));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRBB, 4, r0, r1, b2, b3, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 6, b2);
    insn = deposit32(insn, 22, 6, b3);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrb(TCGContext *s, TCGOpcode op, TCGReg r0,
                            TCGReg r1, TCGReg r2, uint8_t b3)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(b3 == extract32(b3, 0, 6));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRB, 4, r0, r1, r2, b3, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 6, b3);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrbb(TCGContext *s, TCGOpcode op, TCGReg r0,
                             TCGReg r1, TCGReg r2, uint8_t b3, uint8_t b4)
{
    tcg_insn_unit_tci insn = 0;

    tcg_debug_assert(b3 == extract32(b3, 0, 6));
    tcg_debug_assert(b4 == extract32(b4, 0, 6));
    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRBB, 5, r0, r1, r2, b3, b4, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 6, b3);
    insn = deposit32(insn, 26, 6, b4);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrc(TCGContext *s, TCGOpcode op,
                            TCGReg r0, TCGReg r1, TCGReg r2, TCGCond c3)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRC, 4, r0, r1, r2, c3, 0, 0);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 4, c3);
    tcg_out32(s, insn);
}

static void tcg_out_op_rrrrrc(TCGContext *s, TCGOpcode op,
                              TCGReg r0, TCGReg r1, TCGReg r2,
                              TCGReg r3, TCGReg r4, TCGCond c5)
{
    tcg_insn_unit_tci insn = 0;

    tcg_wasm64_record_out_op(op);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRRRC, 6, r0, r1, r2, r3, r4, c5);
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 4, r3);
    insn = deposit32(insn, 24, 4, r4);
    insn = deposit32(insn, 28, 4, c5);
    tcg_out32(s, insn);
}

static void tgen_and(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_and, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_AND, a0, a1, a2);
}

static const TCGOutOpBinary outop_and = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_and,
};

static void tgen_or(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_or, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_OR, a0, a1, a2);
}

static const TCGOutOpBinary outop_or = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_or,
};

static void tgen_xor(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_xor, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_XOR, a0, a1, a2);
}

static const TCGOutOpBinary outop_xor = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_xor,
};

static void tgen_not(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1)
{
    tcg_out_op_rr(s, INDEX_op_not, a0, a1);
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_const(s, OPC_I32_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_XOR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_const(s, OPC_I64_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I64_XOR);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static const TCGOutOpUnary outop_not = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_not,
};

static void tgen_andc(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_andc, a0, a1, a2);
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_const(s, OPC_I32_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_XOR);
        tcg_wasm_out_op(s, OPC_I32_AND);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_const(s, OPC_I64_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_XOR);
        tcg_wasm_out_op(s, OPC_I64_AND);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static const TCGOutOpBinary outop_andc = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_andc,
};

static void tgen_orc(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_orc, a0, a1, a2);
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_const(s, OPC_I32_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_XOR);
        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_const(s, OPC_I64_CONST, -1);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_XOR);
        tcg_wasm_out_op(s, OPC_I64_OR);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static const TCGOutOpBinary outop_orc = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_orc,
};

static void tcg_wasm_out_inverted_binary(TCGContext *s, TCGType type,
                                         WasmInsn opc32, WasmInsn opc64,
                                         TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, opc32);
        tcg_wasm_out_op_const(s, OPC_I32_CONST, -1);
        tcg_wasm_out_op(s, OPC_I32_XOR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, opc64);
        tcg_wasm_out_op_const(s, OPC_I64_CONST, -1);
        tcg_wasm_out_op(s, OPC_I64_XOR);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_add(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_add, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_ADD, a0, a1, a2);
}

static const TCGOutOpBinary outop_add = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_add,
};

static void tgen_sub(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_sub, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_SUB, a0, a1, a2);
}

static const TCGOutOpSubtract outop_sub = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_sub,
};

static void tgen_mul(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_mul, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_MUL, a0, a1, a2);
}

static const TCGOutOpBinary outop_mul = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_mul,
};

static void tcg_out_sextract(TCGContext *s, TCGType type, TCGReg rd,
                             TCGReg rs, unsigned pos, unsigned len)
{
    tcg_out_op_rrbb(s, INDEX_op_sextract, rd, rs, pos, len);
    tcg_wasm_out_sextract(s, rd, rs, pos, len);
}

static const TCGOutOpExtract outop_sextract = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tcg_out_sextract,
};

static void tgen_shl(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_shl, a0, a1, a2);
    tcg_wasm_out_o1_i2(s, OPC_I64_SHL, a0, a1, a2);
}

static const TCGOutOpBinary outop_shl = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_shl,
};

static void tgen_shr(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGReg orig_a1 = a1;
    if (type < TCG_TYPE_REG) {
        tcg_out_op_rrbb(s, INDEX_op_extract, TCG_REG_TMP, a1, 0, 32);
        a1 = TCG_REG_TMP;
    }
    tcg_out_op_rrr(s, INDEX_op_shr, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_SHR_U, OPC_I64_SHR_U,
                            a0, orig_a1, a2);
}

static const TCGOutOpBinary outop_shr = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_shr,
};

static void tgen_sar(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGReg orig_a1 = a1;
    if (type < TCG_TYPE_REG) {
        tcg_out_op_rrbb(s, INDEX_op_sextract, TCG_REG_TMP, a1, 0, 32);
        a1 = TCG_REG_TMP;
    }
    tcg_out_op_rrr(s, INDEX_op_sar, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_SHR_S, OPC_I64_SHR_S,
                            a0, orig_a1, a2);
}

static const TCGOutOpBinary outop_sar = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_sar,
};

static void tgen_setcond_tci(TCGContext *s, TCGType type, TCGCond cond,
                             TCGReg dest, TCGReg arg1, TCGReg arg2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_setcond32
                     : INDEX_op_setcond);
    tcg_out_op_rrrc(s, opc, dest, arg1, arg2, cond);
}

static void tgen_setcond(TCGContext *s, TCGType type, TCGCond cond,
                         TCGReg dest, TCGReg arg1, TCGReg arg2)
{
    tgen_setcond_tci(s, type, cond, dest, arg1, arg2);
    tcg_wasm_out_setcond(s, type, dest, arg1, arg2, cond);
}

static const TCGOutOpSetcond outop_setcond = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_setcond,
};

static void tgen_negsetcond(TCGContext *s, TCGType type, TCGCond cond,
                            TCGReg dest, TCGReg arg1, TCGReg arg2)
{
    tgen_setcond_tci(s, type, cond, dest, arg1, arg2);
    tcg_out_op_rr(s, INDEX_op_neg, dest, dest);
    tcg_wasm_out_negsetcond(s, type, dest, arg1, arg2, cond);
}

static const TCGOutOpSetcond outop_negsetcond = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_negsetcond,
};

static void tgen_movcond(TCGContext *s, TCGType type, TCGCond cond,
                         TCGReg ret, TCGReg c1, TCGArg c2, bool const_c2,
                         TCGArg vt, bool const_vt, TCGArg vf, bool consf_vf)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_movcond32
                     : INDEX_op_movcond);
    tcg_out_op_rrrrrc(s, opc, ret, c1, c2, vt, vf, cond);
    tcg_wasm_out_movcond(s, type, ret, c1, c2, vt, vf, cond);
}

static const TCGOutOpMovcond outop_movcond = {
    .base.static_constraint = C_O1_I4(r, r, r, r, r),
    .out = tgen_movcond,
};

static void tcg_tci_out_movi(TCGContext *s, TCGType type,
                             TCGReg ret, tcg_target_long arg)
{
    switch (type) {
    case TCG_TYPE_I32:
        arg = (int32_t)arg;
        /* fall through */
    case TCG_TYPE_I64:
        break;
    default:
        g_assert_not_reached();
    }

    if (arg == sextract32(arg, 0, 20)) {
        tcg_out_op_ri(s, INDEX_op_tci_movi, ret, arg);
    } else {
        tcg_insn_unit_tci insn = 0;

        tcg_wasm64_record_out_op(INDEX_op_tci_movl);
        new_pool_label(s, arg, 20, s->code_ptr, 0);
        insn = deposit32(insn, 0, 8, INDEX_op_tci_movl);
        insn = deposit32(insn, 8, 4, ret);
        tcg_out32(s, insn);
    }
}

static bool tcg_out_mov(TCGContext *s, TCGType type, TCGReg ret, TCGReg arg)
{
    tcg_out_op_rr(s, INDEX_op_mov, ret, arg);
    tcg_wasm_out_mov(s, ret, arg);
    return true;
}

static void tcg_out_movi(TCGContext *s, TCGType type,
                         TCGReg ret, tcg_target_long arg)
{
    tcg_tci_out_movi(s, type, ret, arg);
    tcg_wasm_out_movi(s, type, ret, arg);
}

static void stack_bounds_check(TCGReg base, intptr_t offset)
{
    if (base == TCG_REG_CALL_STACK) {
        tcg_debug_assert(offset >= 0);
        tcg_debug_assert(offset < (TCG_STATIC_CALL_ARGS_SIZE +
                                   TCG_STATIC_FRAME_SIZE));
    }
}

static void tcg_out_ldst(TCGContext *s, TCGOpcode op, TCGReg val,
                         TCGReg base, intptr_t offset)
{
    stack_bounds_check(base, offset);
    if (offset != sextract32(offset, 0, 16)) {
        tcg_tci_out_movi(s, TCG_TYPE_PTR, TCG_REG_TMP, offset);
        tcg_out_op_rrr(s, INDEX_op_add, TCG_REG_TMP, TCG_REG_TMP, base);
        base = TCG_REG_TMP;
        offset = 0;
    }
    tcg_out_op_rrs(s, op, val, base, offset);
}

static void tcg_out_ld(TCGContext *s, TCGType type, TCGReg val, TCGReg base,
                       intptr_t offset)
{
    TCGOpcode op = INDEX_op_ld;
    WasmInsn wasm_opc = OPC_I64_LOAD;

    if (type == TCG_TYPE_I32) {
        op = INDEX_op_ld32u;
        wasm_opc = OPC_I64_LOAD32_U;
    }
    tcg_out_ldst(s, op, val, base, offset);
    tcg_wasm_out_ld(s, wasm_opc, val, base, offset);
}

static void tgen_ld8u(TCGContext *s, TCGType type, TCGReg dest,
                      TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld8u, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD8_U, dest, base, offset);
}

static const TCGOutOpLoad outop_ld8u = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld8u,
};

static void tgen_ld8s(TCGContext *s, TCGType type, TCGReg dest,
                      TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld8s, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD8_S, dest, base, offset);
}

static const TCGOutOpLoad outop_ld8s = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld8s,
};

static void tgen_ld16u(TCGContext *s, TCGType type, TCGReg dest,
                       TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld16u, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD16_U, dest, base, offset);
}

static const TCGOutOpLoad outop_ld16u = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld16u,
};

static void tgen_ld16s(TCGContext *s, TCGType type, TCGReg dest,
                       TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld16s, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD16_S, dest, base, offset);
}

static const TCGOutOpLoad outop_ld16s = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld16s,
};

static void tgen_ld32u(TCGContext *s, TCGType type, TCGReg dest,
                       TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld32u, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD32_U, dest, base, offset);
}

static const TCGOutOpLoad outop_ld32u = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld32u,
};

static void tgen_ld32s(TCGContext *s, TCGType type, TCGReg dest,
                       TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_ld32s, dest, base, offset);
    tcg_wasm_out_ld(s, OPC_I64_LOAD32_S, dest, base, offset);
}

static const TCGOutOpLoad outop_ld32s = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_ld32s,
};

static void tgen_st8(TCGContext *s, TCGType type, TCGReg data,
                     TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_st8, data, base, offset);
    tcg_wasm_out_st(s, OPC_I64_STORE8, data, base, offset);
}

static const TCGOutOpStore outop_st8 = {
    .base.static_constraint = C_O0_I2(r, r),
    .out_r = tgen_st8,
};

static void tgen_st16(TCGContext *s, TCGType type, TCGReg data,
                      TCGReg base, ptrdiff_t offset)
{
    tcg_out_ldst(s, INDEX_op_st16, data, base, offset);
    tcg_wasm_out_st(s, OPC_I64_STORE16, data, base, offset);
}

static const TCGOutOpStore outop_st16 = {
    .base.static_constraint = C_O0_I2(r, r),
    .out_r = tgen_st16,
};

static void tcg_out_st(TCGContext *s, TCGType type, TCGReg val, TCGReg base,
                       intptr_t offset)
{
    TCGOpcode op = INDEX_op_st;
    WasmInsn wasm_opc = OPC_I64_STORE;

    if (type == TCG_TYPE_I32) {
        op = INDEX_op_st32;
        wasm_opc = OPC_I64_STORE32;
    }
    tcg_out_ldst(s, op, val, base, offset);
    tcg_wasm_out_st(s, wasm_opc, val, base, offset);
}

static const TCGOutOpStore outop_st = {
    .base.static_constraint = C_O0_I2(r, r),
    .out_r = tcg_out_st,
};

static inline bool tcg_out_sti(TCGContext *s, TCGType type, TCGArg val,
                               TCGReg base, intptr_t ofs)
{
    return false;
}

static void tcg_out_ext8s(TCGContext *s, TCGType type, TCGReg rd, TCGReg rs)
{
    tcg_out_sextract(s, type, rd, rs, 0, 8);
    tcg_wasm_out_sextract(s, rd, rs, 0, 8);
}

static void tcg_out_ext8u(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_op_rrbb(s, INDEX_op_extract, rd, rs, 0, 8);
    tcg_wasm_out_extract(s, rd, rs, 0, 8);
}

static void tcg_out_ext16s(TCGContext *s, TCGType type, TCGReg rd, TCGReg rs)
{
    tcg_out_sextract(s, type, rd, rs, 0, 16);
    tcg_wasm_out_sextract(s, rd, rs, 0, 16);
}

static void tcg_out_ext16u(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_op_rrbb(s, INDEX_op_extract, rd, rs, 0, 16);
    tcg_wasm_out_extract(s, rd, rs, 0, 16);
}

static void tcg_out_ext32s(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_sextract(s, TCG_TYPE_I64, rd, rs, 0, 32);
    tcg_wasm_out_sextract(s, rd, rs, 0, 32);
}

static void tcg_out_ext32u(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_op_rrbb(s, INDEX_op_extract, rd, rs, 0, 32);
    tcg_wasm_out_extract(s, rd, rs, 0, 32);
}

static void tcg_out_exts_i32_i64(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_ext32s(s, rd, rs);
}

static void tcg_out_extu_i32_i64(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_ext32u(s, rd, rs);
}

static void tcg_out_extrl_i64_i32(TCGContext *s, TCGReg rd, TCGReg rs)
{
    tcg_out_op_rr(s, INDEX_op_mov, rd, rs);
    tcg_wasm_out_extract(s, rd, rs, 0, 32);
}

static void tgen_extrh_i64_i32(TCGContext *s, TCGType t, TCGReg a0, TCGReg a1)
{
    tcg_out_op_rrbb(s, INDEX_op_extract, a0, a1, 32, 32);
    tcg_wasm_out_extract(s, a0, a1, 32, 32);
}

static const TCGOutOpUnary outop_extrh_i64_i32 = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_extrh_i64_i32,
};

static void tgen_divs(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_divs32
                     : INDEX_op_divs);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_DIV_S, OPC_I64_DIV_S, a0, a1, a2);
}

static const TCGOutOpBinary outop_divs = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_divs,
};

static void tgen_divu(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_divu32
                     : INDEX_op_divu);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_DIV_U, OPC_I64_DIV_U, a0, a1, a2);
}

static const TCGOutOpBinary outop_divu = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_divu,
};

static void tgen_rems(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_rems32
                     : INDEX_op_rems);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_REM_S, OPC_I64_REM_S, a0, a1, a2);
}

static const TCGOutOpBinary outop_rems = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_rems,
};

static void tgen_remu(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_remu32
                     : INDEX_op_remu);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_REM_U, OPC_I64_REM_U, a0, a1, a2);
}

static const TCGOutOpBinary outop_remu = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_remu,
};

static void tgen_neg(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1)
{
    tcg_out_op_rr(s, INDEX_op_neg, a0, a1);
    tcg_wasm_out_neg(s, a0, a1);
}

static const TCGOutOpUnary outop_neg = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_neg,
};

static void tgen_ctpop(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_ctpop32
                     : INDEX_op_ctpop);
    tcg_out_op_rr(s, opc, a0, a1);
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_POPCNT);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_ctpop64(s, a0, a1);
        break;
    default:
        g_assert_not_reached();
    }
}

static TCGConstraintSetIndex cset_ctpop(TCGType type, unsigned flags)
{
    return C_O1_I1(r, r);
}

static const TCGOutOpUnary outop_ctpop = {
    .base.static_constraint = C_Dynamic,
    .base.dynamic_constraint = cset_ctpop,
    .out_rr = tgen_ctpop,
};

static void tgen_rotl(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_rotl32
                     : INDEX_op_rotl);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_ROTL, OPC_I64_ROTL, a0, a1, a2);
}

static const TCGOutOpBinary outop_rotl = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_rotl,
};

static void tgen_rotr(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_rotr32
                     : INDEX_op_rotr);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_o1_i2_type(s, type, OPC_I32_ROTR, OPC_I64_ROTR, a0, a1, a2);
}

static const TCGOutOpBinary outop_rotr = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_rotr,
};

static void tgen_clz(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_clz32
                     : INDEX_op_clz);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_cz(s, type, OPC_I32_CLZ, OPC_I64_CLZ, a0, a1, a2);
}

static const TCGOutOpBinary outop_clz = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_clz,
};

static void tgen_ctz(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = (type == TCG_TYPE_I32
                     ? INDEX_op_tci_ctz32
                     : INDEX_op_ctz);
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_cz(s, type, OPC_I32_CTZ, OPC_I64_CTZ, a0, a1, a2);
}

static const TCGOutOpBinary outop_ctz = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_ctz,
};

static void tgen_brcond(TCGContext *s, TCGType type, TCGCond cond,
                        TCGReg arg0, TCGReg arg1, TCGLabel *l)
{
    tgen_setcond_tci(s, type, cond, TCG_REG_TMP, arg0, arg1);
    tcg_out_op_rl(s, INDEX_op_brcond, TCG_REG_TMP, l);
    tcg_wasm_out_brcond(s, type, arg0, arg1, cond, l);
}

static const TCGOutOpBrcond outop_brcond = {
    .base.static_constraint = C_O0_I2(r, r),
    .out_rr = tgen_brcond,
};

static void tcg_out_br(TCGContext *s, TCGLabel *l)
{
    tcg_out_op_l(s, INDEX_op_br, l);
    tcg_wasm_out_br(s, l);
}

static void tcg_out_exit_tb(TCGContext *s, uintptr_t arg)
{
    tcg_out_op_p(s, INDEX_op_exit_tb, (void *)arg);
    tcg_wasm_out_exit_tb(s, arg);
}

static void tcg_out_goto_tb(TCGContext *s, int which)
{
    /* indirect jump method. */
    tcg_out_op_p(s, INDEX_op_goto_tb, (void *)get_jmp_target_addr(s, which));
    set_jmp_reset_offset(s, which);
    tcg_wasm_out_goto_tb(s, which, (intptr_t)s->code_ptr);
}

static void tcg_out_goto_ptr(TCGContext *s, TCGReg a0)
{
    tcg_out_op_r(s, INDEX_op_goto_ptr, a0);
    tcg_wasm_out_goto_ptr(s, a0);
}

void tb_target_set_jmp_target(const TranslationBlock *tb, int n,
                              uintptr_t jmp_rx, uintptr_t jmp_rw)
{
    /* Always indirect, nothing to do */
}

static void tcg_out_addi_ptr(TCGContext *s, TCGReg rd, TCGReg rs,
                             tcg_target_long imm)
{
    /* This function is only used for passing structs by reference. */
    g_assert_not_reached();
}

static void tcg_out_call(TCGContext *s, const tcg_insn_unit *func,
                         const TCGHelperInfo *info)
{
    ffi_cif *cif = info->cif;
    tcg_insn_unit_tci insn = 0;
    uint8_t which;

    if (cif->rtype == &ffi_type_void) {
        which = 0;
    } else {
        tcg_debug_assert(cif->rtype->size == 4 ||
                         cif->rtype->size == 8 ||
                         cif->rtype->size == 16);
        which = ctz32(cif->rtype->size) - 1;
    }
    tcg_wasm64_record_out_op(INDEX_op_call);
    new_pool_l4(s, 20, s->code_ptr, 0, (uintptr_t)func, (uintptr_t)cif,
                (uintptr_t)info->name, 0);
    insn = deposit32(insn, 0, 8, INDEX_op_call);
    insn = deposit32(insn, 8, 4, which);
    tcg_out32(s, insn);
    tcg_wasm_out_call(s, (intptr_t)func, info);
}

static void tgen_qemu_ld(TCGContext *s, TCGType type, TCGReg data,
                         TCGReg addr, MemOpIdx oi)
{
    if (oi & ~0xffff) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrr(s, INDEX_op_tci_qemu_ld_rrr, data, addr, TCG_REG_TMP);
    } else {
        tcg_out_op_rrm(s, INDEX_op_qemu_ld, data, addr, oi);
    }
    tcg_wasm_out_qemu_ld(s, data, addr, oi);
}

static void tcg_tci_out_qemu_ld(TCGContext *s, TCGReg data,
                                TCGReg addr, MemOpIdx oi)
{
    if (oi & ~0xffff) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrr(s, INDEX_op_tci_qemu_ld_rrr, data, addr, TCG_REG_TMP);
    } else {
        tcg_out_op_rrm(s, INDEX_op_qemu_ld, data, addr, oi);
    }
}

static void tcg_tci_out_qemu_ld_offset(TCGContext *s, TCGReg data,
                                       TCGReg addr, int32_t offset,
                                       MemOpIdx oi)
{
    if (offset == 0) {
        tcg_tci_out_qemu_ld(s, data, addr, oi);
    } else {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrrs(s, INDEX_op_tci_qemu_ld_rrrs, data, addr,
                        TCG_REG_TMP, offset);
    }
}

static void tcg_tci_out_qemu_st(TCGContext *s, TCGReg data,
                                TCGReg addr, MemOpIdx oi)
{
    if (oi & ~0xffff) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrr(s, INDEX_op_tci_qemu_st_rrr, data, addr, TCG_REG_TMP);
    } else {
        tcg_out_op_rrm(s, INDEX_op_qemu_st, data, addr, oi);
    }
}

static void tcg_tci_out_qemu_st_offset(TCGContext *s, TCGReg data,
                                       TCGReg addr, int32_t offset,
                                       MemOpIdx oi)
{
    if (offset == 0) {
        tcg_tci_out_qemu_st(s, data, addr, oi);
    } else {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrrs(s, INDEX_op_tci_qemu_st_rrrs, data, addr,
                        TCG_REG_TMP, offset);
    }
}

static const TCGOutOpQemuLdSt outop_qemu_ld = {
    .base.static_constraint = C_O1_I1(r, r),
    .out = tgen_qemu_ld,
};

static void tgen_qemu_st(TCGContext *s, TCGType type, TCGReg data,
                         TCGReg addr, MemOpIdx oi)
{
    if (oi & ~0xffff) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrr(s, INDEX_op_tci_qemu_st_rrr, data, addr, TCG_REG_TMP);
    } else {
        tcg_out_op_rrm(s, INDEX_op_qemu_st, data, addr, oi);
    }
    tcg_wasm_out_qemu_st(s, data, addr, oi);
}

static const TCGOutOpQemuLdSt outop_qemu_st = {
    .base.static_constraint = C_O0_I2(r, r),
    .out = tgen_qemu_st,
};

static int64_t qemu_ld16_helper_idx(TCGContext *s)
{
    intptr_t helper_idx = (intptr_t)helper_ld16_mmu;
    int64_t func_idx = get_helper_idx(s, helper_idx);

    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, "helper_ld16_mmu");
        gen_func_type_qemu_ld16(s);
    }
    return func_idx;
}

static int64_t qemu_st16_helper_idx(TCGContext *s)
{
    intptr_t helper_idx = (intptr_t)helper_st16_mmu;
    int64_t func_idx = get_helper_idx(s, helper_idx);

    if (func_idx < 0) {
        func_idx = register_helper(s, helper_idx, "helper_st16_mmu");
        gen_func_type_qemu_st16(s);
    }
    return func_idx;
}

static void tcg_wasm_out_buf128_to_regs(TCGContext *s, TCGReg lo, TCGReg hi)
{
    intptr_t ofs;

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    ofs = tcg_wasm_out_norm_ptr(s, 0);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(lo));

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    ofs = tcg_wasm_out_norm_ptr(s, 8);
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(hi));
}

static void tcg_wasm_out_qemu_ld16_helper(TCGContext *s, TCGReg datalo,
                                          TCGReg datahi, TCGReg addr,
                                          MemOpIdx oi)
{
    int64_t func_idx = qemu_ld16_helper_idx(s);
    intptr_t ofs;

    wasm64_current_tb_seen_load_mmu_helper = true;
    tcg_wasm_out_qemu_helper_call_boundary(s);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(buf128));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr, 0);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_buf128_to_regs(s, datalo, datahi);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_helper_return_checkpoint(s);
    tcg_wasm_out_load_helper_global_checkpoint(s);
}

static void tcg_wasm_out_qemu_st16_helper(TCGContext *s, TCGReg datalo,
                                          TCGReg datahi, TCGReg addr,
                                          MemOpIdx oi)
{
    int64_t func_idx = qemu_st16_helper_idx(s);

    tcg_wasm_out_qemu_helper_call_boundary(s);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_guest_addr(s, addr, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(datalo));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(datahi));
    tcg_wasm_out_op_const(s, OPC_I32_CONST, oi);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, (intptr_t)s->code_ptr);
    tcg_wasm_out_op_idx(s, OPC_CALL, func_idx);
    tcg_wasm_out_handle_unwinding(s);
    tcg_wasm_out_store_helper_return_checkpoint(s);
}

static bool wasm64_qemu_ldst_pair_fast_safe(MemOp mop[2])
{
    return (mop[0] & MO_SIZE) == MO_64 &&
        (mop[1] & MO_SIZE) == MO_64 &&
        (mop[0] & MO_BSWAP) == 0 &&
        (mop[1] & MO_BSWAP) == 0 &&
        (mop[0] & MO_AMASK) == MO_ALIGN_16;
}

static bool wasm64_qemu_ldst_exact_preprobe_i128_safe(MemOp mop)
{
    return (mop & MO_SIZE) == MO_128 && wasm64_qemu_ldst_i128_pair_safe(mop);
}

static void wasm64_exact_preprobe_allhit_to_tmp32(TCGContext *s)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP32_LOCAL_0_IDX);
}

static void wasm64_exact_preprobe_compare_host_base(
    TCGContext *s, uint8_t expected_host_var, TCGReg addr, MemOpIdx oi,
    bool is_ld)
{
    uint8_t hit_var = TMP32_LOCAL_0_IDX;
    uint8_t base_var = TMP64_LOCAL_1_IDX;

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, EXACT_PREPROBE_ALLHIT_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_COMPARE_PRE_MISS]);
    tcg_wasm_out_op(s, OPC_ELSE);

    prepare_host_addr_wasm_to_locals(s, hit_var, TMP64_LOCAL_0_IDX, base_var,
                                     addr, oi, is_ld, 0);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_COMPARE_FRESH_MISS]);
    tcg_wasm_out_op(s, OPC_ELSE);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, base_var);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, expected_host_var);
    tcg_wasm_out_op(s, OPC_I64_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_COMPARE_MATCH]);
    tcg_wasm_out_op(s, OPC_ELSE);
    tcg_wasm_out_qemu_ldst_counter_inc(
        s, &wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_COMPARE_MISMATCH]);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_op(s, OPC_END);
}

static void tcg_wasm_out_qemu_ld2_exact_preprobe_compare(
    TCGContext *s, TCGReg addr, MemOpIdx oi)
{
    uint8_t host_var;
    uint8_t ordinal;

    if (!wasm64_qemu_ldst_exact_preprobe_compare_for_tb(s) ||
        !wasm64_qemu_ldst_exact_preprobe_i128_safe(get_memop(oi))) {
        return;
    }

    ordinal = wasm64_exact_preprobe_compare_ld2_ordinal++;
    if (ordinal == 0) {
        host_var = EXACT_PREPROBE_RAX_HOST_LOCAL_IDX;
    } else if (ordinal == 1) {
        host_var = EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX;
    } else {
        return;
    }

    wasm64_exact_preprobe_compare_host_base(s, host_var, addr, oi, true);
}

static void tcg_wasm_out_qemu_st2_exact_preprobe_compare(
    TCGContext *s, TCGReg addr, MemOpIdx oi)
{
    uint8_t ordinal;

    if (!wasm64_qemu_ldst_exact_preprobe_compare_for_tb(s) ||
        !wasm64_qemu_ldst_exact_preprobe_i128_safe(get_memop(oi))) {
        return;
    }

    ordinal = wasm64_exact_preprobe_compare_st2_ordinal++;
    if (ordinal != 0) {
        return;
    }

    wasm64_exact_preprobe_compare_host_base(
        s, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, addr, oi, false);
}

static bool tcg_wasm_out_qemu_ld2_exact_preprobe_consume(
    TCGContext *s, TCGReg datalo, TCGReg datahi, TCGReg addr, MemOp mop[2],
    MemOpIdx oi, MemOpIdx oi0, MemOpIdx oi1)
{
    uint8_t host_var;
    uint8_t addr_var = TMP64_LOCAL_1_IDX;
    uint8_t ordinal;
    uint8_t stat_ordinal0, stat_ordinal1;

    if (!wasm64_qemu_ldst_exact_preprobe_consume_for_tb(s) ||
        !wasm64_qemu_ldst_exact_preprobe_consume_kind_for_codegen(true) ||
        !wasm64_qemu_ldst_exact_preprobe_i128_safe(get_memop(oi))) {
        return false;
    }

    ordinal = wasm64_exact_preprobe_ld2_ordinal++;
    if (ordinal == 0) {
        host_var = EXACT_PREPROBE_RAX_HOST_LOCAL_IDX;
    } else if (ordinal == 1) {
        host_var = EXACT_PREPROBE_RDX_LOAD_HOST_LOCAL_IDX;
    } else {
        return false;
    }

    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(true, mop[0], addr, 0, datalo);
        wasm64_current_tb_note_qemu_ldst(true, mop[1], addr, 8, datahi);
    }
    stat_ordinal0 = wasm64_qemu_ldst_alloc_stat_ordinal();
    stat_ordinal1 = wasm64_qemu_ldst_alloc_stat_ordinal();
    wasm64_current_tb_seen_load_mmu_helper = true;

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_LD_ENTER);
    wasm64_exact_preprobe_allhit_to_tmp32(s);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_LD_HIT);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, stat_ordinal1);
    tcg_wasm_out_qemu_ld_direct_local_offset(
        s, TMP64_LOCAL_0_IDX, host_var, mop[0], 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datalo));
    tcg_wasm_out_qemu_ld_direct_local_offset(
        s, TMP64_LOCAL_0_IDX, host_var, mop[1], 8);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datahi));
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(addr));
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, addr_var);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_LD_MISS);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, stat_ordinal1);
    tcg_wasm_out_qemu_ld_helper_local_to_global_in_miss(
        s, datalo, addr_var, 0, oi0);
    tcg_wasm_out_qemu_ld_helper_local_to_global_in_miss(
        s, datahi, addr_var, 8, oi1);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_helper_return_checkpoint_if_miss(s, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_load_helper_global_checkpoint_if_miss(s, TMP32_LOCAL_0_IDX);
    return true;
}

static bool tcg_wasm_out_qemu_st2_exact_preprobe_consume(
    TCGContext *s, TCGReg datalo, TCGReg datahi, TCGReg addr, MemOp mop[2],
    MemOpIdx oi, MemOpIdx oi0, MemOpIdx oi1)
{
    uint8_t ordinal;
    uint8_t stat_ordinal0, stat_ordinal1;

    if (!wasm64_qemu_ldst_exact_preprobe_consume_for_tb(s) ||
        !wasm64_qemu_ldst_exact_preprobe_consume_kind_for_codegen(false) ||
        !wasm64_qemu_ldst_exact_preprobe_i128_safe(get_memop(oi))) {
        return false;
    }

    ordinal = wasm64_exact_preprobe_st2_ordinal++;
    if (ordinal != 0) {
        return false;
    }

    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(false, mop[0], addr, 0, datalo);
        wasm64_current_tb_note_qemu_ldst(false, mop[1], addr, 8, datahi);
    }
    stat_ordinal0 = wasm64_qemu_ldst_alloc_stat_ordinal();
    stat_ordinal1 = wasm64_qemu_ldst_alloc_stat_ordinal();

    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_ST_ENTER);
    wasm64_exact_preprobe_allhit_to_tmp32(s);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_ST_HIT);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_HIT, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_HIT, stat_ordinal1);
    tcg_wasm_out_qemu_st_direct_offset(
        s, datalo, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, mop[0], 0);
    tcg_wasm_out_qemu_st_direct_offset(
        s, datahi, EXACT_PREPROBE_RDX_STORE_HOST_LOCAL_IDX, mop[1], 8);
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_exact_preprobe_stat_inc(
        s, WASM64_EXACT_PREPROBE_CONSUME_ST_MISS);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, stat_ordinal1);
    tcg_wasm_out_qemu_st_helper_offset_in_miss(s, datalo, addr, 0, oi0);
    tcg_wasm_out_qemu_st_helper_offset_in_miss(s, datahi, addr, 8, oi1);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_store_helper_return_checkpoint_if_miss(s, TMP32_LOCAL_0_IDX);
    return true;
}

static bool tcg_wasm_out_qemu_ld2_pair_fast(TCGContext *s, TCGReg datalo,
                                            TCGReg datahi, TCGReg addr,
                                            MemOp mop[2], MemOpIdx oi0,
                                            MemOpIdx oi1)
{
    uint8_t base_var, hit_var, addr_var = TMP64_LOCAL_1_IDX;
    uint8_t stat_ordinal0, stat_ordinal1;

    if (!wasm64_qemu_ldst_pair_fast_kind(true) ||
        !wasm64_qemu_ldst_pair_fast_pc_allows(s) ||
        !wasm64_qemu_ldst_pair_fast_safe(mop)) {
        return false;
    }

    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(true, mop[0], addr, 0, datalo);
        wasm64_current_tb_note_qemu_ldst(true, mop[1], addr, 8, datahi);
    }
    stat_ordinal0 = wasm64_qemu_ldst_alloc_stat_ordinal();
    stat_ordinal1 = wasm64_qemu_ldst_alloc_stat_ordinal();
    wasm64_current_tb_seen_load_mmu_helper = true;

    base_var = prepare_host_addr_wasm(s, &hit_var, addr, oi0, true, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_HIT, stat_ordinal1);
    tcg_wasm_out_qemu_ld_direct_local_offset(
        s, TMP64_LOCAL_0_IDX, base_var, mop[0], 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datalo));
    tcg_wasm_out_qemu_ld_direct_local_offset(
        s, TMP64_LOCAL_0_IDX, base_var, mop[1], 8);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datahi));
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    /*
     * qemu_ld2 outputs can overlap the address register. Preserve the guest
     * address before miss fallback writes datalo.
     */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(addr));
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, addr_var);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_LD_MISS, stat_ordinal1);

    tcg_wasm_out_qemu_ld_helper_local_to_global_in_miss(
        s, datalo, addr_var, 0, oi0);
    tcg_wasm_out_qemu_ld_helper_local_to_global_in_miss(
        s, datahi, addr_var, 8, oi1);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_helper_return_checkpoint_if_miss(s, hit_var);
    tcg_wasm_out_load_helper_global_checkpoint_if_miss(s, hit_var);
    return true;
}

static bool tcg_wasm_out_qemu_st2_pair_fast(TCGContext *s, TCGReg datalo,
                                            TCGReg datahi, TCGReg addr,
                                            MemOp mop[2], MemOpIdx oi0,
                                            MemOpIdx oi1)
{
    uint8_t base_var, hit_var;
    uint8_t stat_ordinal0, stat_ordinal1;

    if (!wasm64_qemu_ldst_pair_fast_kind(false) ||
        !wasm64_qemu_ldst_pair_fast_pc_allows(s) ||
        !wasm64_qemu_ldst_pair_fast_safe(mop)) {
        return false;
    }

    if (wasm64_current_tb_shape_tracking()) {
        wasm64_current_tb_note_qemu_ldst(false, mop[0], addr, 0, datalo);
        wasm64_current_tb_note_qemu_ldst(false, mop[1], addr, 8, datahi);
    }
    stat_ordinal0 = wasm64_qemu_ldst_alloc_stat_ordinal();
    stat_ordinal1 = wasm64_qemu_ldst_alloc_stat_ordinal();

    base_var = prepare_host_addr_wasm(s, &hit_var, addr, oi0, false, 0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 1);
    tcg_wasm_out_op(s, OPC_I32_EQ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_HIT, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_HIT, stat_ordinal1);
    tcg_wasm_out_qemu_st_direct_offset(s, datalo, base_var, mop[0], 0);
    tcg_wasm_out_qemu_st_direct_offset(s, datahi, base_var, mop[1], 8);
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_const(s, OPC_I64_CONST, cur_block_idx + 1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    tcg_wasm_out_new_block(s);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, hit_var);
    tcg_wasm_out_op(s, OPC_I32_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, stat_ordinal0);
    tcg_wasm_out_qemu_ldst_stat_inc_ordinal(
        s, WASM64_QEMU_LDST_ST_MISS, stat_ordinal1);

    tcg_wasm_out_qemu_st_helper_offset_in_miss(s, datalo, addr, 0, oi0);
    tcg_wasm_out_qemu_st_helper_offset_in_miss(s, datahi, addr, 8, oi1);
    tcg_wasm_out_op(s, OPC_END);
    tcg_wasm_out_store_helper_return_checkpoint_if_miss(s, hit_var);
    return true;
}

static void tgen_qemu_ld2(TCGContext *s, TCGType type, TCGReg datalo,
                          TCGReg datahi, TCGReg addr, MemOpIdx oi)
{
    MemOp mop[2];
    MemOpIdx oi0, oi1;
    int mmu_idx = get_mmuidx(oi);
    int checkpoint_var;

    tcg_debug_assert(type == TCG_TYPE_I128);
    if (!wasm64_qemu_ldst_i128_pair_safe(get_memop(oi))) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrrr(s, INDEX_op_qemu_ld2, datalo, datahi, addr,
                        TCG_REG_TMP);
        tcg_wasm64_record_out_op(INDEX_op_qemu_ld2);
        tcg_wasm64_record_last_out_op_args(
            WASM64_OP_ARG_TRACE_RRRR, 4, datalo, datahi, addr, oi, 0, 0);
        tcg_wasm_out_qemu_ld16_helper(s, datalo, datahi, addr, oi);
        return;
    }

    wasm64_canonicalize_memop_i128_as_i64(mop, get_memop(oi));
    oi0 = make_memop_idx(mop[0], mmu_idx);
    oi1 = make_memop_idx(mop[1], mmu_idx);

    /*
     * Keep a TCI fallback shape for rare no-instance execution.  The direct
     * wasm stream below is the authoritative qemu_ld2 implementation.
     */
    tcg_wasm64_record_out_op(INDEX_op_qemu_ld2);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRR, 4, datalo, datahi, addr, oi, 0, 0);
    tcg_tci_out_qemu_ld_offset(s, datalo, addr, 0, oi0);
    tcg_tci_out_qemu_ld_offset(s, datahi, addr, 8, oi1);

    tcg_wasm_out_qemu_ld2_exact_preprobe_compare(s, addr, oi);

    if (tcg_wasm_out_qemu_ld2_exact_preprobe_consume(
            s, datalo, datahi, addr, mop, oi, oi0, oi1)) {
        return;
    }

    if (tcg_wasm_out_qemu_ld2_pair_fast(s, datalo, datahi, addr,
                                        mop, oi0, oi1)) {
        return;
    }

    checkpoint_var = tcg_wasm_out_qemu_ld_to_local(
        s, TMP64_LOCAL_0_IDX, addr, 0, oi0);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_TMP));
    if (checkpoint_var < 0) {
        tcg_wasm_out_load_helper_global_checkpoint(s);
    } else {
        tcg_wasm_out_load_helper_global_checkpoint_if_miss(
            s, checkpoint_var);
    }
    checkpoint_var = tcg_wasm_out_qemu_ld_to_local(
        s, TMP64_LOCAL_0_IDX, addr, 8, oi1);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_REG_TMP));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datalo));
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(datahi));
    if (checkpoint_var < 0) {
        tcg_wasm_out_load_helper_global_checkpoint(s);
    } else {
        tcg_wasm_out_load_helper_global_checkpoint_if_miss(
            s, checkpoint_var);
    }
}

static const TCGOutOpQemuLdSt2 outop_qemu_ld2 = {
    .base.static_constraint = C_N2_I1(r, r, r),
    .out = tgen_qemu_ld2,
};

static void tgen_qemu_st2(TCGContext *s, TCGType type, TCGReg datalo,
                          TCGReg datahi, TCGReg addr, MemOpIdx oi)
{
    MemOp mop[2];
    MemOpIdx oi0, oi1;
    int mmu_idx = get_mmuidx(oi);

    tcg_debug_assert(type == TCG_TYPE_I128);
    if (!wasm64_qemu_ldst_i128_pair_safe(get_memop(oi))) {
        tcg_out_movi(s, TCG_TYPE_I32, TCG_REG_TMP, oi);
        tcg_out_op_rrrr(s, INDEX_op_qemu_st2, datalo, datahi, addr,
                        TCG_REG_TMP);
        tcg_wasm64_record_out_op(INDEX_op_qemu_st2);
        tcg_wasm64_record_last_out_op_args(
            WASM64_OP_ARG_TRACE_RRRR, 4, datalo, datahi, addr, oi, 0, 0);
        tcg_wasm_out_qemu_st16_helper(s, datalo, datahi, addr, oi);
        return;
    }

    wasm64_canonicalize_memop_i128_as_i64(mop, get_memop(oi));
    oi0 = make_memop_idx(mop[0], mmu_idx);
    oi1 = make_memop_idx(mop[1], mmu_idx);

    tcg_wasm64_record_out_op(INDEX_op_qemu_st2);
    tcg_wasm64_record_last_out_op_args(
        WASM64_OP_ARG_TRACE_RRRR, 4, datalo, datahi, addr, oi, 0, 0);
    tcg_tci_out_qemu_st_offset(s, datalo, addr, 0, oi0);
    tcg_tci_out_qemu_st_offset(s, datahi, addr, 8, oi1);

    tcg_wasm_out_qemu_st2_exact_preprobe_compare(s, addr, oi);

    if (tcg_wasm_out_qemu_st2_exact_preprobe_consume(
            s, datalo, datahi, addr, mop, oi, oi0, oi1)) {
        return;
    }

    if (tcg_wasm_out_qemu_st2_pair_fast(s, datalo, datahi, addr,
                                        mop, oi0, oi1)) {
        return;
    }

    tcg_wasm_out_qemu_st_offset(s, datalo, addr, 0, oi0);
    tcg_wasm_out_qemu_st_offset(s, datahi, addr, 8, oi1);
}

static const TCGOutOpQemuLdSt2 outop_qemu_st2 = {
    .base.static_constraint = C_O0_I3(r, r, r),
    .out = tgen_qemu_st2,
};

bool tcg_target_has_memory_bswap(MemOp memop)
{
    return false;
}

static bool tcg_out_qemu_ld_slow_path(TCGContext *s, TCGLabelQemuLdst *l)
{
    g_assert_not_reached();
}

static bool tcg_out_qemu_st_slow_path(TCGContext *s, TCGLabelQemuLdst *l)
{
    g_assert_not_reached();
}

static void tcg_out_mb(TCGContext *s, unsigned a0)
{
    tcg_out_op_v(s, INDEX_op_mb);

    /*
     * Wasm's threading proposal provides atomic.fence instruction as the fence
     * operator.
     * https://webassembly.github.io/threads/core/syntax/instructions.html#atomic-memory-instructions
     */
    tcg_wasm_out8(s, 0xfe);
    tcg_wasm_out8(s, 0x03);
    tcg_wasm_out8(s, 0x00);
}

static void tgen_deposit(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1,
                         TCGReg a2, unsigned ofs, unsigned len)
{
    tcg_out_op_rrrbb(s, INDEX_op_deposit, a0, a1, a2, ofs, len);
    tcg_wasm_out_deposit_reg(s, type, a0, a1, a2, ofs, len, false);
}

static void tgen_depositi(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1,
                          tcg_target_long a2, unsigned ofs, unsigned len)
{
    tcg_tci_out_movi(s, type, TCG_REG_TMP, a2);
    tcg_out_op_rrrbb(s, INDEX_op_deposit, a0, a1, TCG_REG_TMP, ofs, len);
    tcg_wasm_out_deposit_imm(s, type, a0, a1, a2, ofs, len);
}

static void tgen_depositz(TCGContext *s, TCGType type, TCGReg a0,
                          TCGReg a2, unsigned ofs, unsigned len)
{
    tcg_tci_out_movi(s, type, TCG_REG_TMP, 0);
    tcg_out_op_rrrbb(s, INDEX_op_deposit, a0, TCG_REG_TMP, a2, ofs, len);
    tcg_wasm_out_deposit_reg(s, type, a0, TCG_REG_TMP, a2, ofs, len, true);
}

static const TCGOutOpDeposit outop_deposit = {
    .base.static_constraint = C_O1_I2(r, rZ, ri),
    .out_rrr = tgen_deposit,
    .out_rri = tgen_depositi,
    .out_rzr = tgen_depositz,
};

static void tgen_extract(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1,
                         unsigned ofs, unsigned len)
{
    tcg_out_op_rrbb(s, INDEX_op_extract, a0, a1, ofs, len);
    tcg_wasm_out_extract(s, a0, a1, ofs, len);
}

static const TCGOutOpExtract outop_extract = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_extract,
};

static void tgen_extract2(TCGContext *s, TCGType type, TCGReg a0,
                          TCGReg a1, TCGReg a2, unsigned shr)
{
    int width = type == TCG_TYPE_I32 ? 32 : 64;

    if (shr == 0) {
        tcg_out_op_rr(s, INDEX_op_mov, a0, a1);
    } else if (shr == width) {
        tcg_out_op_rr(s, INDEX_op_mov, a0, a2);
    } else if (type == TCG_TYPE_I32) {
        tcg_out_op_rrrb(s, INDEX_op_tci_extract2_i32, a0, a1, a2, shr);
    } else {
        tcg_out_op_rrrb(s, INDEX_op_extract2, a0, a1, a2, shr);
    }
    tcg_wasm_out_extract2(s, type, a0, a1, a2, shr);
}

static const TCGOutOpExtract2 outop_extract2 = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_extract2,
};

static void tgen_bswap16(TCGContext *s, TCGType type,
                         TCGReg a0, TCGReg a1, unsigned flags)
{
    tcg_out_op_rr(s, INDEX_op_bswap16, a0, a1);
    tcg_wasm_out_bswap(s, a0, a1, 2);
    if (flags & TCG_BSWAP_OS) {
        tcg_out_ext16s(s, type, a0, a0);
    }
}

static const TCGOutOpBswap outop_bswap16 = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_bswap16,
};

static void tgen_bswap32(TCGContext *s, TCGType type,
                         TCGReg a0, TCGReg a1, unsigned flags)
{
    tcg_out_op_rr(s, INDEX_op_bswap32, a0, a1);
    tcg_wasm_out_bswap(s, a0, a1, 4);
    if (flags & TCG_BSWAP_OS) {
        tcg_out_ext32s(s, a0, a0);
    }
}

static const TCGOutOpBswap outop_bswap32 = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_bswap32,
};

static void tgen_bswap64(TCGContext *s, TCGType type, TCGReg a0, TCGReg a1)
{
    tcg_out_op_rr(s, INDEX_op_bswap64, a0, a1);
    tcg_wasm_out_bswap(s, a0, a1, 8);
}

static const TCGOutOpUnary outop_bswap64 = {
    .base.static_constraint = C_O1_I1(r, r),
    .out_rr = tgen_bswap64,
};

static void tcg_wasm_out_reg32(TCGContext *s, TCGReg reg)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(reg));
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
}

static void tcg_wasm_out_carry32(TCGContext *s)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
    tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
}

static void tcg_wasm_out_addco(TCGContext *s, TCGType type,
                               TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_addco(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_addco32
                                         : INDEX_op_addco;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_addco(s, type, a0, a1, a2);
}

static const TCGOutOpBinary outop_addco = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_addco,
};

static void tcg_wasm_out_addci(TCGContext *s, TCGType type,
                               TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_ADD);
        tcg_wasm_out_carry32(s);
        tcg_wasm_out_op(s, OPC_I32_ADD);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_addci(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_addci32
                                         : INDEX_op_addci;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_addci(s, type, a0, a1, a2);
}

static const TCGOutOpAddSubCarry outop_addci = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_addci,
};

static void tcg_wasm_out_addcio(TCGContext *s, TCGType type,
                                TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_carry32(s);
        tcg_wasm_out_op(s, OPC_I32_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op(s, OPC_I64_ADD);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_addcio(TCGContext *s, TCGType type,
                        TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_addcio32
                                         : INDEX_op_addcio;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_addcio(s, type, a0, a1, a2);
}

static const TCGOutOpBinary outop_addcio = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_addcio,
};

static void tcg_wasm_out_subbo(TCGContext *s, TCGType type,
                               TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_SUB);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_SUB);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_subbo(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_subbo32
                                         : INDEX_op_subbo;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_subbo(s, type, a0, a1, a2);
}

static const TCGOutOpAddSubCarry outop_subbo = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_subbo,
};

static void tcg_wasm_out_subbi(TCGContext *s, TCGType type,
                               TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_SUB);
        tcg_wasm_out_carry32(s);
        tcg_wasm_out_op(s, OPC_I32_SUB);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_SUB);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op(s, OPC_I64_SUB);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_subbi(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_subbi32
                                         : INDEX_op_subbi;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_subbi(s, type, a0, a1, a2);
}

static const TCGOutOpAddSubCarry outop_subbi = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_subbi,
};

static void tcg_wasm_out_subbio(TCGContext *s, TCGType type,
                                TCGReg a0, TCGReg a1, TCGReg a2)
{
    switch (type) {
    case TCG_TYPE_I32:
        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_SUB);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_carry32(s);
        tcg_wasm_out_op(s, OPC_I32_SUB);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP32_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);

        tcg_wasm_out_reg32(s, a1);
        tcg_wasm_out_reg32(s, a2);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op(s, OPC_I32_WRAP_I64);
        tcg_wasm_out_carry32(s);
        tcg_wasm_out_op(s, OPC_I32_LT_U);
        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    case TCG_TYPE_I64:
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_SUB);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op(s, OPC_I64_SUB);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);

        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, CARRY_LOCAL_IDX);
        tcg_wasm_out_op(s, OPC_I64_LT_U);
        tcg_wasm_out_op(s, OPC_I32_OR);
        tcg_wasm_out_op(s, OPC_I64_EXTEND_I32_U);
        tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);

        tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
        tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
        break;
    default:
        g_assert_not_reached();
    }
}

static void tgen_subbio(TCGContext *s, TCGType type,
                        TCGReg a0, TCGReg a1, TCGReg a2)
{
    TCGOpcode opc = type == TCG_TYPE_I32 ? INDEX_op_tci_subbio32
                                         : INDEX_op_subbio;
    tcg_out_op_rrr(s, opc, a0, a1, a2);
    tcg_wasm_out_subbio(s, type, a0, a1, a2);
}

static const TCGOutOpAddSubCarry outop_subbio = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_subbio,
};

static void tgen_eqv(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_eqv, a0, a1, a2);
    tcg_wasm_out_inverted_binary(s, type, OPC_I32_XOR, OPC_I64_XOR,
                                 a0, a1, a2);
}

static const TCGOutOpBinary outop_eqv = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_eqv,
};

static void tgen_nand(TCGContext *s, TCGType type,
                      TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_nand, a0, a1, a2);
    tcg_wasm_out_inverted_binary(s, type, OPC_I32_AND, OPC_I64_AND,
                                 a0, a1, a2);
}

static const TCGOutOpBinary outop_nand = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_nand,
};

static void tgen_nor(TCGContext *s, TCGType type,
                     TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_out_op_rrr(s, INDEX_op_nor, a0, a1, a2);
    tcg_wasm_out_inverted_binary(s, type, OPC_I32_OR, OPC_I64_OR,
                                 a0, a1, a2);
}

static const TCGOutOpBinary outop_nor = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_nor,
};

static const TCGOutOpDivRem outop_divs2 = {
    /*
     * Intentionally left unsupported for now. Normal wasm64 div/rem ops are
     * direct; divs2/divu2 are 2-word 128/64 divide forms used only by targets
     * that benefit from a native paired divide. WebAssembly has no equivalent
     * primitive, so advertising these would replace correct helper/lowering
     * paths with a large synthetic sequence that still needs separate
     * overflow and trap-order validation.
     */
    .base.static_constraint = C_NotImplemented,
};

static const TCGOutOpDivRem outop_divu2 = {
    /* See outop_divs2. */
    .base.static_constraint = C_NotImplemented,
};

static void tcg_wasm_out_reg_lo32(TCGContext *s, TCGReg reg)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(reg));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, UINT32_MAX);
    tcg_wasm_out_op(s, OPC_I64_AND);
}

static void tcg_wasm_out_reg_hi32(TCGContext *s, TCGReg reg)
{
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(reg));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 32);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
}

static void tcg_wasm_out_local_lo32(TCGContext *s, uint32_t local)
{
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, local);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, UINT32_MAX);
    tcg_wasm_out_op(s, OPC_I64_AND);
}

static void tcg_wasm_out_muluh_to_local(TCGContext *s, uint32_t dst_local,
                                        TCGReg a1, TCGReg a2)
{
    tcg_wasm_out_reg_lo32(s, a1);
    tcg_wasm_out_reg_lo32(s, a2);
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 32);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

    tcg_wasm_out_reg_lo32(s, a1);
    tcg_wasm_out_reg_hi32(s, a2);
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_local_lo32(s, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_0_IDX);

    tcg_wasm_out_reg_hi32(s, a1);
    tcg_wasm_out_reg_lo32(s, a2);
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_2_IDX);

    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_local_lo32(s, TMP64_LOCAL_2_IDX);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_TEE, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 32);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_3_IDX);

    tcg_wasm_out_reg_hi32(s, a1);
    tcg_wasm_out_reg_hi32(s, a2);
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 32);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_2_IDX);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 32);
    tcg_wasm_out_op(s, OPC_I64_SHR_U);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_3_IDX);
    tcg_wasm_out_op(s, OPC_I64_ADD);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst_local);
}

static void tcg_wasm_out_mulsh_to_local(TCGContext *s, uint32_t dst_local,
                                        TCGReg a1, TCGReg a2)
{
    tcg_wasm_out_muluh_to_local(s, dst_local, a1, a2);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, dst_local);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 63);
    tcg_wasm_out_op(s, OPC_I64_SHR_S);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op(s, OPC_I64_SUB);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 63);
    tcg_wasm_out_op(s, OPC_I64_SHR_S);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a1));
    tcg_wasm_out_op(s, OPC_I64_AND);
    tcg_wasm_out_op(s, OPC_I64_SUB);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, dst_local);
}

static TCGConstraintSetIndex cset_mul2(TCGType type, unsigned flags)
{
    return type == TCG_TYPE_REG ? C_O2_I2(r, r, r, r) : C_NotImplemented;
}

static void tgen_mulu2(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2, TCGReg a3)
{
    tcg_debug_assert(type == TCG_TYPE_I64);
    tcg_out_op_rrrr(s, INDEX_op_mulu2, a0, a1, a2, a3);
    tcg_wasm_out_muluh_to_local(s, TMP64_LOCAL_0_IDX, a2, a3);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a3));
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a1));
}

static const TCGOutOpMul2 outop_mulu2 = {
    .base.static_constraint = C_Dynamic,
    .base.dynamic_constraint = cset_mul2,
    .out_rrrr = tgen_mulu2,
};

static void tgen_muls2(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2, TCGReg a3)
{
    tcg_debug_assert(type == TCG_TYPE_I64);
    tcg_out_op_rrrr(s, INDEX_op_muls2, a0, a1, a2, a3);
    tcg_wasm_out_mulsh_to_local(s, TMP64_LOCAL_0_IDX, a2, a3);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a2));
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(a3));
    tcg_wasm_out_op(s, OPC_I64_MUL);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_1_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a1));
}

static const TCGOutOpMul2 outop_muls2 = {
    .base.static_constraint = C_Dynamic,
    .base.dynamic_constraint = cset_mul2,
    .out_rrrr = tgen_muls2,
};

static void tgen_muluh(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_debug_assert(type == TCG_TYPE_I64);
    tcg_out_op_rrr(s, INDEX_op_muluh, a0, a1, a2);
    tcg_wasm_out_muluh_to_local(s, TMP64_LOCAL_0_IDX, a1, a2);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
}

static const TCGOutOpBinary outop_muluh = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_muluh,
};

static void tgen_mulsh(TCGContext *s, TCGType type,
                       TCGReg a0, TCGReg a1, TCGReg a2)
{
    tcg_debug_assert(type == TCG_TYPE_I64);
    tcg_out_op_rrr(s, INDEX_op_mulsh, a0, a1, a2);
    tcg_wasm_out_mulsh_to_local(s, TMP64_LOCAL_0_IDX, a1, a2);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_GET, TMP64_LOCAL_0_IDX);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(a0));
}

static const TCGOutOpBinary outop_mulsh = {
    .base.static_constraint = C_O1_I2(r, r, r),
    .out_rrr = tgen_mulsh,
};

static bool tcg_out_xchg(TCGContext *s, TCGType type, TCGReg r1, TCGReg r2)
{
    return false;
}

static void tcg_out_set_borrow(TCGContext *s)
{
    tcg_out_op_v(s, INDEX_op_tci_setcarry);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);
}

static void tcg_out_set_carry(TCGContext *s)
{
    tcg_out_op_v(s, INDEX_op_tci_setcarry);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 1);
    tcg_wasm_out_op_idx(s, OPC_LOCAL_SET, CARRY_LOCAL_IDX);
}

/* Generate global QEMU prologue and epilogue code. */
static inline void tcg_target_qemu_prologue(TCGContext *s)
{
}

static const uint8_t mod_1[] = {
    0x0, 0x61, 0x73, 0x6d, /* magic */
    0x01, 0x0, 0x0, 0x0,   /* version */

    0x01,                         /* type section */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placehodler for size */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placehodler for num of types vec */
    0x60,                         /* 0: Type of "start" function */
    0x01, PTR_TYPE,               /* arg: ctx pointer */
    0x01, PTR_TYPE,               /* return: res */
    0x60,                         /* 1: Type of the asyncify helper */
    0x0,                          /* no argument */
    0x01, 0x7f,                   /* return: res (i32) */
};

#define MOD_1_PH_TYPE_SECTION_SIZE_OFF 9
#define MOD_1_PH_TYPE_VEC_NUM_OFF 14

static const uint8_t mod_2[] = {
    0x02,                                     /* import section */
    0x80, 0x80, 0x80, 0x80, 0x00,             /* placehodler for size */
    0x80, 0x80, 0x80, 0x80, 0x00,             /* placehodler for imports num */
    0x03, 0x65, 0x6e, 0x76,                   /* module: "env" */
    0x06, 0x6d, 0x65, 0x6d, 0x6f, 0x72, 0x79, /* name: "memory" */
#if defined(WASM64_MEMORY64_2)
    /* 32bit memory is used for Emscripten's "-sMEMORY64=2" configuration. */
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    0x02, 0x01,                               /* mem with max */
#else
    0x02, 0x03,                               /* shared mem */
#endif
    0x00, 0x80, 0x80, 0x04,                   /* min: 0, max: 65536 pages */
#else
    /*
     * 64bit memory is used for Emscripten's "-sMEMORY64=1" configuration.
     * Note: the maximum 64bit memory size of the engine implementations is
     * limited to 262144 pages(16GiB)
     * https://webassembly.github.io/memory64/js-api/#limits
     */
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    0x02, 0x05,                               /* mem64 with max */
#else
    0x02, 0x07,                               /* shared mem(64bit) */
#endif
    0x00, 0x80, 0x80, 0x10,                   /* min: 0, max: 262144 pages */
#endif
    0x06, 0x68, 0x65, 0x6c, 0x70, 0x65, 0x72, /* module: "helper" */
    0x01, 0x75,                               /* name: "u" */
    0x00, 0x01,                               /* func type 1 */
};

#define MOD_2_PH_IMPORT_SECTION_SIZE_OFF 1
#define MOD_2_PH_IMPORT_VEC_NUM_OFF 6

static const uint8_t mod_3[] = {
    0x03,       /* function section */
    2, 1, 0x00, /* function type 0 */

    0x06,                         /* global section */
    86,                           /* section size */
    17,                           /* num of global vars */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */

    0x07,                               /* export section */
    13,                                 /* size of section */
    1,                                  /* num of funcs */
    0x05, 0x73, 0x74, 0x61, 0x72, 0x74, /* "start" function */
    0x00, 0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for func index*/

    0x0a,                         /* code section */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for section size*/
    1,                            /* num of codes */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for code size */
    0x2, 0x1, 0x7f, 0xa, 0x7e,    /* local variables (32bit*1, 64bit*10) */
};

static const uint8_t mod_3_v128[] = {
    0x03,       /* function section */
    2, 1, 0x00, /* function type 0 */

    0x06,                         /* global section */
    86,                           /* section size */
    17,                           /* num of global vars */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */
    0x7e, 0x01, 0x42, 0x00, 0x0b, /* 0-cleared 64bit var */

    0x07,                               /* export section */
    13,                                 /* size of section */
    1,                                  /* num of funcs */
    0x05, 0x73, 0x74, 0x61, 0x72, 0x74, /* "start" function */
    0x00, 0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for func index*/

    0x0a,                         /* code section */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for section size*/
    1,                            /* num of codes */
    0x80, 0x80, 0x80, 0x80, 0x00, /* placeholder for code size */
    0x3, 0x1, 0x7f, 0xa, 0x7e,    /* local variables (32bit*1, 64bit*10, */
    0xa, 0x7b,                    /* v128*10) */
};

#define MOD_3_PH_EXPORT_START_FUNC_IDX 102
#define MOD_3_PH_CODE_SECTION_SIZE_OFF 108
#define MOD_3_PH_CODE_SIZE_OFF 114
#define MOD_3_VARIABLES_SIZE 5
#define MOD_3_CODE_SECTION_SIZE_ADD 11
#define MOD_3_V128_VARIABLES_SIZE 7
#define MOD_3_V128_CODE_SECTION_SIZE_ADD 13

static void fill_uint32_leb128(uint8_t *b, uint32_t v)
{
    do {
        *b |= v & 0x7f;
        v >>= 7;
        b++;
    } while (v != 0);
}

typedef struct FillValueU32 {
    int64_t offset;
    uint32_t value;
} FillValueU32;

static int write_mod(TCGContext *s, const uint8_t mod[], int len,
                     FillValueU32 values[], int values_len)
{
    void *base = s->code_ptr;

    if (unlikely(((void *)s->code_ptr + len)
                 > s->code_gen_highwater)) {
        return -1;
    }

    memcpy(s->code_ptr, mod, len);
    s->code_ptr += len;

    for (int i = 0; i < values_len; i++) {
        fill_uint32_leb128(base + values[i].offset, values[i].value);
    }

    return 0;
}

static int write_mod_code(TCGContext *s)
{
    void *base = s->code_ptr;
    int code_size = sub_buf_len();
    BlockPlaceholder *e;

    if (unlikely(((void *)s->code_ptr + code_size) > s->code_gen_highwater)) {
        return -1;
    }
    linked_buf_write(&sub_buf, s->code_ptr);
    s->code_ptr += code_size;

    QSIMPLEQ_FOREACH(e, &block_placeholder, entry) {
        uint8_t *ph = e->pos + base;
        int blk = get_block_of_label(e->label);
        tcg_debug_assert(blk >= 0);
        fill_uint32_leb128(ph, blk);
    }

    return 0;
}

static void tcg_out_tb_start(TCGContext *s)
{
    int size;
    intptr_t ofs;
    struct WasmTBHeader *h;

    init_sub_buf();
    init_blocks();
    init_label_info();
    init_helpers();
    init_types_buf();
    init_imports_buf();

    /* TB starts from a header */
    h = (struct WasmTBHeader *)(s->code_ptr);
    s->code_ptr += sizeof(struct WasmTBHeader);
    memset(wasm64_current_tb_op_count, 0, sizeof(wasm64_current_tb_op_count));
    wasm64_current_tb_op_trace_len = 0;
    wasm64_current_tb_op_trace_truncated = 0;
    wasm64_current_tb_op_trace_active = false;
    wasm64_current_tb_op_arg_trace_len = 0;
    wasm64_current_tb_op_arg_trace_truncated = 0;
    wasm64_current_tb_op_arg_trace_active = false;
    wasm64_current_tb_qemu_ld_count = 0;
    wasm64_current_tb_qemu_st_count = 0;
    wasm64_current_tb_qemu_ld_size_mask = 0;
    wasm64_current_tb_qemu_st_size_mask = 0;
    wasm64_current_tb_qemu_ldst_sig_len = 0;
    wasm64_current_tb_qemu_ldst_sig_truncated = 0;
    memset(wasm64_current_tb_qemu_ldst_sig, 0,
           sizeof(wasm64_current_tb_qemu_ldst_sig));
    wasm64_current_tb_qemu_ldst_stat_next_ordinal = 0;
    wasm64_current_tb_has_call = false;
    wasm64_exact_preprobe_ld2_ordinal = 0;
    wasm64_exact_preprobe_st2_ordinal = 0;
    wasm64_exact_preprobe_compare_ld2_ordinal = 0;
    wasm64_exact_preprobe_compare_st2_ordinal = 0;
    wasm64_current_tb_target_workunit_gate_open = false;
    wasm64_current_tb_seen_load_mmu_helper = false;
    h->flags = 0;
    h->guest_pc = s->gen_pc_start;
    if (wasm64_qemu_ldst_pc_stats_enabled_for_tb(s)) {
        wasm64_current_tb_op_arg_trace_active =
            wasm64_current_tb_op_arg_trace_tracking();
        wasm64_current_tb_op_trace_active =
            wasm64_current_tb_op_trace_tracking() ||
            wasm64_current_tb_op_arg_trace_active;
    }
    h->import_name_ptr = NULL;
    h->import_name_size = 0;
    h->op_stats_ptr = NULL;
    h->op_stats_len = 0;
    h->qemu_ld_count = 0;
    h->qemu_st_count = 0;
    h->qemu_ld_size_mask = 0;
    h->qemu_st_size_mask = 0;
    h->qemu_ldst_sig_len = 0;
    h->qemu_ldst_sig_truncated = 0;
    h->qemu_ldst_sig_reserved = 0;
    memset(h->qemu_ldst_sig, 0, sizeof(h->qemu_ldst_sig));
    h->trace_exec_count = 0;
    h->trace_direct_goto_count = 0;
    h->trace_hot_count = 0;
    h->trace_last_next_tb = NULL;
    h->superblock_func = NULL;
    h->superblock_chain_len = 0;
    h->superblock_helper_access_flags = 0;
    h->superblock_negative_until_hot_count = 0;
    h->superblock_entry_limit_until_hot_count = 0;
    h->superblock_entry_call_count = 0;

    /* locate counters */
    h->counter_ptr = (int32_t *)s->code_ptr;
    size = tcg_max_ctxs * sizeof(int32_t);
    memset(s->code_ptr, 0, size);
    s->code_ptr += size;

    /* locate the instance information */
    h->info_ptr = (struct WasmInstanceInfo **)s->code_ptr;
    size = tcg_max_ctxs * sizeof(void *);
    memset(s->code_ptr, 0, size);
    s->code_ptr += size;

    /* Followed by TCI code */
    h->tci_ptr = s->code_ptr;

    /* Initialize fundamental registers */
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, REG_IDX(TCG_AREG0));
    tcg_wasm_out_op(s, OPC_I64_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(env));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_AREG0));

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(stack));
    tcg_wasm_out_op_ldst(s, OPC_I64_LOAD, 0, ofs);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, REG_IDX(TCG_REG_CALL_STACK));
    tcg_wasm_out_op(s, OPC_END);

    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(do_init));
    tcg_wasm_out_op_ldst(s, OPC_I32_LOAD, 0, ofs);
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op(s, OPC_I32_NE);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    tcg_wasm_out_op_const(s, OPC_I64_CONST, 0);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_SET, BLOCK_IDX);
    ofs = tcg_wasm_out_get_ctx(s, CTX_OFFSET(do_init));
    tcg_wasm_out_op_const(s, OPC_I32_CONST, 0);
    tcg_wasm_out_op_ldst(s, OPC_I32_STORE, 0, ofs);
    tcg_wasm_out_op(s, OPC_END);

    tcg_wasm_out_op_block(s, OPC_LOOP, BLOCK_NORET);
    tcg_wasm_out_op_idx(s, OPC_GLOBAL_GET, BLOCK_IDX);
    tcg_wasm_out_op(s, OPC_I64_EQZ);
    tcg_wasm_out_op_block(s, OPC_IF, BLOCK_NORET);
    wasm64_emit_postdiff_workunit_stats(s);
    wasm64_emit_postdiff_exact_template_probe(s);
    wasm64_emit_postdiff_exact_template_fastpath(s);
    wasm64_emit_postdiff_exact_probe_5b11dd_staged(s);
    wasm64_emit_target_pc_exact_preprobe_scaffold(s);
    wasm64_emit_other_target_workunit_scaffold(s);
    wasm64_emit_target_workunit_miss_bypass_scaffold(s);
}

static int tcg_out_tb_end(TCGContext *s)
{
    int res;
    struct WasmTBHeader *h = (struct WasmTBHeader *)(s->code_buf);
    bool use_v128_locals = wasm64_target_workunit_local_v128_for_codegen() ||
        wasm64_postdiff_exact_template_fastpath_for_codegen();
    const uint8_t *mod3 = use_v128_locals ? mod_3_v128 : mod_3;
    int mod3_len = use_v128_locals ? sizeof(mod_3_v128) : sizeof(mod_3);
    int variables_size = use_v128_locals ?
        MOD_3_V128_VARIABLES_SIZE : MOD_3_VARIABLES_SIZE;
    int code_section_add = use_v128_locals ?
        MOD_3_V128_CODE_SECTION_SIZE_ADD : MOD_3_CODE_SECTION_SIZE_ADD;

    if (wasm64_current_tb_target_workunit_gate_open) {
        tcg_wasm_out_op(s, OPC_END); /* end workunit miss-bypass if */
    }
    tcg_wasm_out_op(s, OPC_END); /* end if */
    tcg_wasm_out_op(s, OPC_END); /* end loop */
    tcg_wasm_out_op(s, OPC_UNREACHABLE);
    tcg_wasm_out_op(s, OPC_END); /* end func */

    /* write wasm blob */
    h->wasm_ptr = s->code_ptr;

    res = write_mod(s, mod_1, sizeof(mod_1), (FillValueU32[]) {
            {
                MOD_1_PH_TYPE_SECTION_SIZE_OFF,
                linked_buf_len(&types_buf) +
                sizeof(mod_1) - MOD_1_PH_TYPE_VEC_NUM_OFF
            },
            {
                MOD_1_PH_TYPE_VEC_NUM_OFF,
                HELPER_IDX_START + helpers_len() + 1/* start */
            },
    }, 2);
    if (res < 0) {
        return res;
    }
    s->code_ptr += linked_buf_write(&types_buf, s->code_ptr);

    res = write_mod(s, mod_2, sizeof(mod_2), (FillValueU32[]) {
            {
                MOD_2_PH_IMPORT_SECTION_SIZE_OFF,
                linked_buf_len(&imports_buf) +
                sizeof(mod_2) - MOD_2_PH_IMPORT_VEC_NUM_OFF
            },
            {
                MOD_2_PH_IMPORT_VEC_NUM_OFF,
                HELPER_IDX_START + helpers_len() + 1/* memory */
            },
    }, 2);
    if (res < 0) {
        return res;
    }
    s->code_ptr += linked_buf_write(&imports_buf, s->code_ptr);

    res = write_mod(s, mod3, mod3_len, (FillValueU32[]) {
        {
            MOD_3_PH_EXPORT_START_FUNC_IDX,
            HELPER_IDX_START + helpers_len()
        },
        {
            MOD_3_PH_CODE_SECTION_SIZE_OFF,
            sub_buf_len() + code_section_add
        },
        {
            MOD_3_PH_CODE_SIZE_OFF,
            sub_buf_len() + variables_size
        },
    }, 3);
    if (res < 0) {
        return res;
    }

    res = write_mod_code(s);
    if (res < 0) {
        return res;
    }
    h->wasm_size = (intptr_t)s->code_ptr - (intptr_t)h->wasm_ptr;
    h->qemu_ld_count = wasm64_current_tb_qemu_ld_count;
    h->qemu_st_count = wasm64_current_tb_qemu_st_count;
    h->qemu_ld_size_mask = wasm64_current_tb_qemu_ld_size_mask;
    h->qemu_st_size_mask = wasm64_current_tb_qemu_st_size_mask;
    h->qemu_ldst_sig_len = wasm64_current_tb_qemu_ldst_sig_len;
    h->qemu_ldst_sig_truncated =
        wasm64_current_tb_qemu_ldst_sig_truncated;
    memcpy(h->qemu_ldst_sig, wasm64_current_tb_qemu_ldst_sig,
           sizeof(h->qemu_ldst_sig));
    if (wasm64_qemu_ldst_pc_stats_enabled_for_tb(s)) {
        wasm64_qemu_ldst_pc_shape.guest_pc = h->guest_pc;
        wasm64_qemu_ldst_pc_shape.wasm_size =
            h->wasm_size > 0 ? (uint32_t)h->wasm_size : 0;
        wasm64_qemu_ldst_pc_shape.qemu_ld_count = h->qemu_ld_count;
        wasm64_qemu_ldst_pc_shape.qemu_st_count = h->qemu_st_count;
        wasm64_qemu_ldst_pc_shape.qemu_ld_size_mask =
            h->qemu_ld_size_mask;
        wasm64_qemu_ldst_pc_shape.qemu_st_size_mask =
            h->qemu_st_size_mask;
        wasm64_qemu_ldst_pc_shape.qemu_ldst_sig_len =
            h->qemu_ldst_sig_len;
        wasm64_qemu_ldst_pc_shape.qemu_ldst_sig_truncated =
            h->qemu_ldst_sig_truncated;
        memcpy(wasm64_qemu_ldst_pc_shape.qemu_ldst_sig,
               h->qemu_ldst_sig,
               sizeof(wasm64_qemu_ldst_pc_shape.qemu_ldst_sig));
    }

    /* record imported helper functions */
    if (unlikely(((void *)s->code_ptr + helpers_len() * sizeof(intptr_t) * 2)
                 > s->code_gen_highwater)) {
        return -1;
    }
    h->import_ptr = s->code_ptr;
    s->code_ptr += helpers_write_to_array((intptr_t *)s->code_ptr);
    h->import_size = (intptr_t)s->code_ptr - (intptr_t)h->import_ptr;
    if (wasm64_helper_import_names_enabled_for_codegen()) {
        h->import_name_ptr = s->code_ptr;
        s->code_ptr += helpers_write_names_to_array((intptr_t *)s->code_ptr);
        h->import_name_size =
            (intptr_t)s->code_ptr - (intptr_t)h->import_name_ptr;
    } else {
        h->import_name_ptr = NULL;
        h->import_name_size = 0;
    }
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    if (wasm64_codegen_auto_short_load_first_mixed() &&
        wasm64_codegen_tb_is_load_first_mixed_helper(h)) {
        browser_tcg_auto_short_pc_note_load_first_mixed((vaddr)h->guest_pc);
    }
#endif
    if (wasm64_current_tb_has_call) {
        h->flags |= WASM_TB_FLAG_HAS_CALL |
                    WASM_TB_FLAG_TRACE_HELPER_BOUNDARY;
    }

    if (tcg_wasm64_op_stats_enabled()) {
        int n = 0;
        struct WasmTBOpStat *stats;

        for (int i = 0; i < NB_OPS; i++) {
            n += wasm64_current_tb_op_count[i] != 0;
        }
        if (unlikely(((void *)s->code_ptr +
                      n * sizeof(struct WasmTBOpStat))
                     > s->code_gen_highwater)) {
            return -1;
        }
        h->op_stats_ptr = (struct WasmTBOpStat *)s->code_ptr;
        h->op_stats_len = n;
        stats = h->op_stats_ptr;
        for (int i = 0; i < NB_OPS; i++) {
            if (wasm64_current_tb_op_count[i]) {
                *stats++ = (struct WasmTBOpStat) {
                    .op = i,
                    .count = wasm64_current_tb_op_count[i],
                };
            }
        }
        s->code_ptr = (void *)stats;
    }

    if (wasm64_qemu_ldst_pc_stats_enabled_for_tb(s)) {
        wasm64_qemu_ldst_pc_shape_js_record(
            wasm64_qemu_ldst_pc_stats_low,
            wasm64_qemu_ldst_pc_stats_high,
            h->guest_pc,
            h->wasm_size > 0 ? (uint32_t)h->wasm_size : 0,
            h->qemu_ld_count,
            h->qemu_st_count,
            h->qemu_ld_size_mask,
            h->qemu_st_size_mask,
            h->qemu_ldst_sig,
            h->qemu_ldst_sig_len,
            h->qemu_ldst_sig_truncated,
            h->import_name_ptr,
            h->import_name_size,
            h->op_stats_ptr,
            h->op_stats_len,
            wasm64_current_tb_op_trace_active ?
                wasm64_current_tb_op_trace : NULL,
            wasm64_current_tb_op_trace_len,
            wasm64_current_tb_op_trace_truncated,
            wasm64_current_tb_op_arg_trace_active ?
                wasm64_current_tb_op_arg_trace_format : NULL,
            wasm64_current_tb_op_arg_trace_active ?
                wasm64_current_tb_op_arg_trace_argc : NULL,
            wasm64_current_tb_op_arg_trace_active ?
                wasm64_current_tb_op_arg_trace_args : NULL,
            wasm64_current_tb_op_arg_trace_len,
            WASM64_TB_OP_ARG_TRACE_ARG_MAX,
            wasm64_current_tb_op_arg_trace_truncated);
    }

    return 0;
}

static void tcg_target_init(TCGContext *s)
{
    /* The current code uses uint8_t for tcg operations. */
    tcg_debug_assert(tcg_op_defs_max <= UINT8_MAX);

    /* Registers available for 32 bit operations. */
    tcg_target_available_regs[TCG_TYPE_I32] = BIT(TCG_TARGET_NB_REGS) - 1;
    /* Registers available for 64 bit operations. */
    tcg_target_available_regs[TCG_TYPE_I64] = BIT(TCG_TARGET_NB_REGS) - 1;
    /*
     * The TCI "registers" are in the local stack frame and
     * cannot be clobbered by the called helper functions. Additionally, Wasm
     * modules for a TB and QEMU itself (i.e. helpers) are separated so also
     * those variables aren't clobbered by the called helper functions.
     * However, the TB assumes a 128-bit return value and assigns to
     * the return value registers.
     */
    tcg_target_call_clobber_regs =
        MAKE_64BIT_MASK(TCG_REG_R0, 128 / TCG_TARGET_REG_BITS);

    s->reserved_regs = 0;
    tcg_regset_set_reg(s->reserved_regs, TCG_REG_TMP);
    tcg_regset_set_reg(s->reserved_regs, TCG_REG_CALL_STACK);

    /* The call arguments come first, followed by the temp storage. */
    tcg_set_frame(s, TCG_REG_CALL_STACK, TCG_STATIC_CALL_ARGS_SIZE,
                  TCG_STATIC_FRAME_SIZE);
}
