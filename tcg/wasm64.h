/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TCG_WASM_H
#define TCG_WASM_H

/*
 * WasmContext is a data shared among QEMU and wasm modules.
 */
struct WasmContext {
    /*
     * Pointer to the TB to be executed.
     */
    void *tb_ptr;

    /*
     * Pointer to the tci_tb_ptr variable.
     */
    void *tci_tb_ptr;

    /*
     * Buffer to store 128bit return value on call.
     */
    void *buf128;

    /*
     * Pointer to the CPUArchState struct.
     */
    CPUArchState *env;

    /*
     * Pointer to a stack array.
     */
    uint64_t *stack;

    /*
     * Flag indicating whether to initialize the block index(1) or not(0).
     */
    uint32_t do_init;

    /*
     * Bounded same-TB in-wasm loop budget for browser non-pthread runtimes.
    */
    uint32_t same_tb_loop_budget;
    uint32_t same_tb_loop_count;

    /*
     * Number of TB bodies completed by an opt-in superblock dispatcher call.
     * Normal single-TB execution ignores this field.
     */
    uint32_t superblock_run_tbs;

};

#define WASM64_TB_RESUME_CURRENT ((uintptr_t)-1)

enum Wasm64QemuLdstStat {
    WASM64_QEMU_LDST_LD_HIT,
    WASM64_QEMU_LDST_LD_MISS,
    WASM64_QEMU_LDST_ST_HIT,
    WASM64_QEMU_LDST_ST_MISS,
    WASM64_QEMU_LDST_STAT_COUNT,
};

#define WASM64_QEMU_LDST_PC_SPLIT_MAX 8
#define WASM64_QEMU_LDST_ORDINAL_MAX 16
#define WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX 512

enum Wasm64ExactPreprobeStat {
    WASM64_EXACT_PREPROBE_ALL_HIT,
    WASM64_EXACT_PREPROBE_MISS,
    WASM64_EXACT_PREPROBE_COMPARE_MATCH,
    WASM64_EXACT_PREPROBE_COMPARE_MISMATCH,
    WASM64_EXACT_PREPROBE_COMPARE_FRESH_MISS,
    WASM64_EXACT_PREPROBE_COMPARE_PRE_MISS,
    WASM64_EXACT_PREPROBE_CONSUME_LD_ENTER,
    WASM64_EXACT_PREPROBE_CONSUME_LD_HIT,
    WASM64_EXACT_PREPROBE_CONSUME_LD_MISS,
    WASM64_EXACT_PREPROBE_CONSUME_ST_ENTER,
    WASM64_EXACT_PREPROBE_CONSUME_ST_HIT,
    WASM64_EXACT_PREPROBE_CONSUME_ST_MISS,
    WASM64_EXACT_PREPROBE_WORKUNIT_GATE_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_TRAP,
    WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_PASSTHROUGH,
    WASM64_EXACT_PREPROBE_WORKUNIT_GATE_MISS_BYPASS,
    WASM64_EXACT_PREPROBE_WORKUNIT_GATE_FORCE_MISS,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_SLICE,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_SLICE,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_SLICE,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_SLICE,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP,
    WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_PACKED,
    WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_PACKED,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_ENTER,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_PASSTHROUGH,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ENTER,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ALL_HIT,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_MISS,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_ENTER,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_SLICE,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_ENTER,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_SLICE,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_STORE,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_EXIT,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_RESUME_CURRENT,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_DIRECT_LOOP,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_FALLTHROUGH_EXIT,
    WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_GUARD_FALLBACK,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_STORE,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_DIRECT_LOOP,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_STORE,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_FALLTHROUGH_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_DIRECT_ENTER,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_STORE,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_TAKEN_EXIT,
    WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_FALLTHROUGH_EXIT,
    WASM64_EXACT_PREPROBE_STAT_COUNT,
};

enum Wasm64PostdiffWorkunitStat {
    WASM64_POSTDIFF_WORKUNIT_ENTER,
    WASM64_POSTDIFF_WORKUNIT_PC0_5B10EB,
    WASM64_POSTDIFF_WORKUNIT_PC1_5B1120,
    WASM64_POSTDIFF_WORKUNIT_PC2_5510E0,
    WASM64_POSTDIFF_WORKUNIT_STAT_COUNT,
};

enum Wasm64PostdiffExactProbeStat {
    WASM64_POSTDIFF_EXACT_PROBE_PC0_5B10EB_ENTER,
    WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER,
    WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ALL_HIT,
    WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_MISS,
    WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER,
    WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ALL_HIT,
    WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_MISS,
    WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER,
    WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ALL_HIT,
    WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_MISS,
    WASM64_POSTDIFF_EXACT_PROBE_STAT_COUNT,
};

extern uint64_t wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t
    wasm64_qemu_ldst_pc_split_stats[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t
    wasm64_qemu_ldst_pc_split_pcs[WASM64_QEMU_LDST_PC_SPLIT_MAX];
extern uint32_t wasm64_qemu_ldst_pc_split_count;
extern uint64_t wasm64_qemu_ldst_pc_split_overflow_count;
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_stats[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_last_guest_addr[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_last_oi[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
extern uint64_t wasm64_qemu_ldst_pc_ordinal_event_count;
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_index[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_pc[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_ordinal[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_stat[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_guest_addr[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_oi[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_count_before[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5510e0[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b1120[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b11dd[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
extern uint64_t wasm64_qemu_ldst_pc_ordinal_overflow_count;
extern uint64_t wasm64_exact_preprobe_stats[WASM64_EXACT_PREPROBE_STAT_COUNT];
extern uint64_t
    wasm64_postdiff_workunit_stats[WASM64_POSTDIFF_WORKUNIT_STAT_COUNT];
extern uint64_t
    wasm64_postdiff_exact_probe_stats[
        WASM64_POSTDIFF_EXACT_PROBE_STAT_COUNT];

void wasm64_postdiff_pc2_clone_progress(CPUArchState *env, uint32_t stage);

#define WASM64_QEMU_LDST_SIG_MAX 16

struct Wasm64QemuLdstPcShape {
    uint64_t guest_pc;
    uint32_t wasm_size;
    uint16_t qemu_ld_count;
    uint16_t qemu_st_count;
    uint16_t qemu_ld_size_mask;
    uint16_t qemu_st_size_mask;
    uint8_t qemu_ldst_sig_len;
    uint8_t qemu_ldst_sig_truncated;
    uint16_t reserved;
    uint64_t qemu_ldst_sig[WASM64_QEMU_LDST_SIG_MAX];
};

extern struct Wasm64QemuLdstPcShape wasm64_qemu_ldst_pc_shape;

void wasm64_qemu_ldst_pc_shape_js_record(
    uint64_t pc_low, uint64_t pc_high, uint64_t shape_pc,
    uint32_t wasm_size, uint32_t qemu_ld_count, uint32_t qemu_st_count,
    uint32_t qemu_ld_size_mask, uint32_t qemu_st_size_mask,
    void *qemu_ldst_sig_ptr, uint32_t qemu_ldst_sig_len,
    uint32_t qemu_ldst_sig_truncated, void *import_name_vec_ptr,
    uint32_t import_name_vec_size, void *op_stats_ptr,
    uint32_t op_stats_len, void *op_trace_ptr, uint32_t op_trace_len,
    uint32_t op_trace_truncated, void *op_arg_trace_format_ptr,
    void *op_arg_trace_argc_ptr, void *op_arg_trace_args_ptr,
    uint32_t op_arg_trace_len, uint32_t op_arg_trace_arg_max,
    uint32_t op_arg_trace_truncated);

/* Instantiated Wasm function of a TB */
typedef uintptr_t (*wasm_tb_func)(struct WasmContext *);

static inline uintptr_t call_wasm_tb(wasm_tb_func f, struct WasmContext *ctx)
{
    return f(ctx);
}

/*
 * WasmInstanceInfo holds the relationship between TB and Wasm instance.
 */
struct WasmInstanceInfo {
    void *tb_ptr;
    wasm_tb_func tb_func;
};

struct WasmTBOpStat {
    uint8_t op;
    uint32_t count;
};

#define WASM_TB_FLAG_HAS_CALL              (1u << 0)
#define WASM_TB_FLAG_TRACE_HELPER_BOUNDARY (1u << 1)

/*
 * A TB of the Wasm backend starts from a header which contains pointers for
 * each data stored in the following region in the TB.
 */
struct WasmTBHeader {
    uint32_t flags;
    uint64_t guest_pc;

    /*
     * Pointer to the region containing TCI instructions.
     */
    void *tci_ptr;

    /*
     * Pointer to the region containing Wasm instructions.
     */
    void *wasm_ptr;
    int wasm_size;

    /*
     * Pointer to the array containing imported function pointers.
     */
    void *import_ptr;
    int import_size;
    void *import_name_ptr;
    int import_name_size;

    /*
     * Counter holds how many times the TB is executed before the instantiation
     * for each thread.
     */
    int32_t *counter_ptr;

    /*
     * Pointer to the instance information on each thread.
     */
    struct WasmInstanceInfo **info_ptr;

    /*
     * Compact per-TB TCG op histogram used only when
     * QEMU_WASM64_TCG_OP_STATS is enabled.
     */
    struct WasmTBOpStat *op_stats_ptr;
    uint16_t op_stats_len;
    uint16_t qemu_ld_count;
    uint16_t qemu_st_count;
    uint16_t qemu_ld_size_mask;
    uint16_t qemu_st_size_mask;
    uint8_t qemu_ldst_sig_len;
    uint8_t qemu_ldst_sig_truncated;
    uint16_t qemu_ldst_sig_reserved;
    uint64_t qemu_ldst_sig[WASM64_QEMU_LDST_SIG_MAX];

    /*
     * Trace-runtime metadata. These fields are maintained when
     * QEMU_WASM64_TRACE_RUNTIME or QEMU_WASM64_TRACE_STATS is enabled; heavy
     * JS diagnostics are emitted only by the stats flags.
     */
    uint32_t trace_exec_count;
    uint32_t trace_direct_goto_count;
    uint32_t trace_hot_count;
    void *trace_last_next_tb;

    /*
     * Opt-in short superblock dispatcher cache. The function pointer is
     * populated only when the superblock execution experiment is enabled.
     */
    wasm_tb_func superblock_func;
    uint32_t superblock_chain_len;
    uint32_t superblock_helper_access_flags;
    uint32_t superblock_negative_until_hot_count;
    uint32_t superblock_entry_limit_until_hot_count;
    uint32_t superblock_entry_call_count;

};

static inline void *get_tci_ptr(void *tb_ptr)
{
    return ((struct WasmTBHeader *)tb_ptr)->tci_ptr;
}

static inline int32_t get_counter(void *tb_ptr, int idx)
{
    return ((struct WasmTBHeader *)tb_ptr)->counter_ptr[idx];
}

static inline void set_counter(void *tb_ptr, int idx, int v)
{
    ((struct WasmTBHeader *)tb_ptr)->counter_ptr[idx] = v;
}

static inline struct WasmInstanceInfo *get_info(void *tb_ptr, int idx)
{
    return ((struct WasmTBHeader *)tb_ptr)->info_ptr[idx];
}

static inline void set_info(void *tb_ptr, int idx,
                            struct WasmInstanceInfo *info)
{
    ((struct WasmTBHeader *)tb_ptr)->info_ptr[idx] = info;
}

bool tcg_wasm64_op_stats_enabled(void);
void tcg_wasm64_op_stats_gen(uint8_t op);
void tcg_wasm64_op_stats_tci_exec(uint8_t op);
void tcg_wasm64_op_stats_wasm_exec(void *tb_ptr);

#endif
