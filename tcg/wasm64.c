/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * WebAssembly backend with forked TCI, based on tci.c
 *
 * Copyright (c) 2009, 2011, 2016 Stefan Weil
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "exec/cpu-common.h"
#include "tcg/tcg.h"
#include "tcg/tcg-ldst.h"
#include "tcg/helper-info.h"
#include <ffi.h>
#include <emscripten.h>
#include <emscripten/console.h>
#include "wasm64.h"

#ifdef TARGET_I386
#include "cpu.h"
#include "accel/tcg/cpu-ldst.h"
#endif

/* TBs executed more than this value will be compiled to wasm */
#define DEFAULT_INSTANTIATE_NUM 1500

#define EM_JS_PRE(ret, name, args, body...) EM_JS(ret, name, args, body)

#define DEC_PTR(p) bigintToI53Checked(p)
#define ENC_PTR(p) BigInt(p)
#if defined(WASM64_MEMORY64_2)
#define ENC_WASM_TABLE_IDX(i) Number(i)
#else
#define ENC_WASM_TABLE_IDX(i) i
#endif

EM_JS_PRE(void*, instantiate_wasm, (void *wasm_begin,
                                    int wasm_size,
                                    void *import_vec_begin,
                                    int import_vec_size,
                                    void *import_name_vec_begin,
                                    int import_name_vec_size),
{
    const env = globalThis.__qemuWasm64Env || {};
    const statsEnabled = true;
    const stats = statsEnabled ?
      (globalThis.__qemuWasm64WasmTbStats ||
        (globalThis.__qemuWasm64WasmTbStats = {
          instantiateCalls: 0,
          moduleMs: 0,
          instanceMs: 0,
          totalMs: 0,
          maxMs: 0,
        })) : null;
    const startedAt = statsEnabled ? performance.now() : 0;
    const memory_v = new DataView(HEAP8.buffer);
    const wasm = HEAP8.subarray(DEC_PTR(wasm_begin),
                                DEC_PTR(wasm_begin) + wasm_size);
    var helper = {};
    helper.u = () => {
        return (Asyncify.state != Asyncify.State.Unwinding) ? 1 : 0;
    };
    const helperStatsEnabled = env.QEMU_WASM64_HELPER_STATS &&
      !/^(0|false|off|no)$/i.test(String(env.QEMU_WASM64_HELPER_STATS));
    const helperStats = helperStatsEnabled ?
      (stats.helperCalls || (stats.helperCalls = {})) : null;
    const unitStatsEnabled = env.QEMU_WASM64_TRANSLATION_UNIT_STATS &&
      !/^(0|false|off|no)$/i.test(String(env.QEMU_WASM64_TRANSLATION_UNIT_STATS));
    const helperNames = unitStatsEnabled ? [] : null;
    const nameCount = Math.floor(Number(import_name_vec_size || 0) / 8);
    for (var i = 0; i < import_vec_size / 8; i++) {
        const idx = memory_v.getBigInt64(
            DEC_PTR(import_vec_begin) + i * 8, true);
        const target = wasmTable.get(ENC_WASM_TABLE_IDX(idx));
        if (!helperStatsEnabled && !unitStatsEnabled) {
            helper[i] = target;
            continue;
        }
        let name = `helper#${i}`;
        if (i < nameCount) {
            const namePtr = memory_v.getBigInt64(
                DEC_PTR(import_name_vec_begin) + i * 8, true);
            if (namePtr) {
                name = UTF8ToString(DEC_PTR(namePtr));
            }
        }
        if (helperNames) {
            helperNames.push(name);
        }
        if (!helperStatsEnabled) {
            helper[i] = target;
            continue;
        }
        helper[i] = (...args) => {
            const entry = helperStats[name] || (helperStats[name] = {
                calls: 0,
            });
            entry.calls++;
            if (name.startsWith('gvec_') && args.length >= 4) {
                const desc = Number(args[3]) >>> 0;
                const descBins = entry.descBins || (entry.descBins = {});
                descBins[desc] = (descBins[desc] || 0) + 1;
            }
            entry.updatedAt = Date.now();
            return target(...args);
        };
    }
    const cacheEnabled = env.QEMU_WASM64_WASM_MODULE_CACHE &&
      !/^(0|false|off|no)$/i.test(String(env.QEMU_WASM64_WASM_MODULE_CACHE));
    let mod = null;
    let cacheHit = false;
    const moduleStartedAt = statsEnabled ? performance.now() : 0;
    if (cacheEnabled) {
      const limit = Math.max(1, Math.min(500000,
        Number(env.QEMU_WASM64_WASM_MODULE_CACHE_LIMIT || 100000) || 100000));
      let h1 = 2166136261 >>> 0;
      let h2 = 0x9e3779b9 >>> 0;
      for (let i = 0; i < wasm.length; i++) {
        const b = wasm[i];
        h1 ^= b;
        h1 = Math.imul(h1, 16777619) >>> 0;
        h2 = (Math.imul(h2 ^ b, 1597334677) + i) >>> 0;
      }
      const key = `${wasm.length}:${h1.toString(16)}:${h2.toString(16)}`;
      const root = Module.__wasm_tb;
      const cache = root.module_cache || (root.module_cache = new Map());
      const cached = cache.get(key);
      if (cached && cached.bytes.length === wasm.length) {
        cacheHit = true;
        for (let i = 0; i < wasm.length; i++) {
          if (cached.bytes[i] !== wasm[i]) {
            cacheHit = false;
            break;
          }
        }
        if (cacheHit) {
          mod = cached.module;
        }
      }
      if (!mod) {
        mod = new WebAssembly.Module(new Uint8Array(wasm));
        if (cache.size >= limit) {
          cache.clear();
          if (stats) {
            stats.moduleCacheClears = (stats.moduleCacheClears || 0) + 1;
          }
        }
        cache.set(key, { module: mod, bytes: new Uint8Array(wasm) });
      }
      if (stats) {
        stats.moduleCacheSize = cache.size;
        if (cacheHit) {
          stats.moduleCacheHits = (stats.moduleCacheHits || 0) + 1;
        } else {
          stats.moduleCacheMisses = (stats.moduleCacheMisses || 0) + 1;
        }
      }
    } else {
      mod = new WebAssembly.Module(new Uint8Array(wasm));
    }
    const moduleEndedAt = statsEnabled ? performance.now() : 0;
    const inst = new WebAssembly.Instance(mod, {
            "env" : {
                "memory" : wasmMemory,
            },
            "helper" : helper,
    });
    const endedAt = statsEnabled ? performance.now() : 0;

    Module.__wasm_tb.inst_gc_registry.register(inst, "tbinstance");

    if (stats) {
      const moduleMs = moduleEndedAt - moduleStartedAt;
      const instanceMs = endedAt - moduleEndedAt;
      const totalMs = endedAt - startedAt;
      stats.instantiateCalls++;
      stats.moduleMs += moduleMs;
      stats.instanceMs += instanceMs;
      stats.totalMs += totalMs;
      stats.maxMs = Math.max(stats.maxMs || 0, totalMs);
      stats.last = {
        wasmSize: Number(wasm_size) | 0,
        importSize: Number(import_vec_size) | 0,
        moduleMs,
        instanceMs,
        totalMs,
      };
      if (unitStatsEnabled) {
        const units = stats.translationUnits || (stats.translationUnits = {
          count: 0,
          helperCountTotal: 0,
          helperTbCount: 0,
          noHelperTbCount: 0,
          wasmBytes: 0,
          importBytes: 0,
          moduleMs: 0,
          instanceMs: 0,
          byHelperCount: {},
          byWasmBucket: {},
          topHelpers: {},
        });
        const helperCount = helperNames.length;
        const wasmBytes = Number(wasm_size) | 0;
        const importBytes = Number(import_vec_size) | 0;
        const wasmBucket = `${Math.floor(wasmBytes / 1024)}KiB`;
        const helperBucket = String(helperCount);
        const helperEntry = units.byHelperCount[helperBucket] ||
          (units.byHelperCount[helperBucket] = {
            count: 0,
            wasmBytes: 0,
            importBytes: 0,
            moduleMs: 0,
            instanceMs: 0,
          });
        const wasmEntry = units.byWasmBucket[wasmBucket] ||
          (units.byWasmBucket[wasmBucket] = {
            count: 0,
            helperCountTotal: 0,
            moduleMs: 0,
            instanceMs: 0,
          });
        units.count++;
        units.helperCountTotal += helperCount;
        if (helperCount) {
          units.helperTbCount++;
        } else {
          units.noHelperTbCount++;
        }
        units.wasmBytes += wasmBytes;
        units.importBytes += importBytes;
        units.moduleMs += moduleMs;
        units.instanceMs += instanceMs;
        helperEntry.count++;
        helperEntry.wasmBytes += wasmBytes;
        helperEntry.importBytes += importBytes;
        helperEntry.moduleMs += moduleMs;
        helperEntry.instanceMs += instanceMs;
        wasmEntry.count++;
        wasmEntry.helperCountTotal += helperCount;
        wasmEntry.moduleMs += moduleMs;
        wasmEntry.instanceMs += instanceMs;
        for (const name of helperNames) {
          const entry = units.topHelpers[name] || (units.topHelpers[name] = {
            count: 0,
          });
          entry.count++;
        }
      }
      stats.updatedAt = Date.now();
    }

    return ENC_PTR(addFunction(inst.exports.start, 'ii'));
});

static inline void wasm64_tcg_debug_stage(int stage) { }

static int32_t wasm64_instantiate_num = -1;
static uint64_t wasm64_tcg_yield_interval;
static int wasm64_tcg_yield_interval_initialized;
static uint64_t wasm64_tcg_runtime_tb_budget;
static int wasm64_tcg_runtime_tb_budget_initialized;
static uint64_t wasm64_tcg_instantiate_budget;
static int wasm64_tcg_instantiate_budget_initialized;
static uint32_t wasm64_tcg_same_tb_loop_budget;
static int wasm64_tcg_same_tb_loop_budget_initialized;
static uint32_t wasm64_tcg_host_event_check_interval;
static int wasm64_tcg_host_event_check_interval_initialized;
static int wasm64_trace_stats_enabled = -1;
static int wasm64_trace_runtime_enabled = -1;
static int wasm64_trace_compile_missing_enabled = -1;
static int wasm64_trace_post_input_enabled = -1;
static uint32_t wasm64_trace_min_hits;
static int wasm64_trace_min_hits_initialized;
static uint32_t wasm64_trace_max_tbs;
static int wasm64_trace_max_tbs_initialized;
static uint32_t wasm64_trace_max_us;
static int wasm64_trace_max_us_initialized;
static int wasm64_superblock_candidate_stats_enabled = -1;
static uint32_t wasm64_superblock_candidate_max_tbs;
static int wasm64_superblock_candidate_max_tbs_initialized;
static int wasm64_superblock_plan_stats_enabled = -1;
static uint32_t wasm64_superblock_plan_max_tbs;
static int wasm64_superblock_plan_max_tbs_initialized;
static uint32_t wasm64_superblock_plan_max_unique_helpers;
static int wasm64_superblock_plan_max_unique_helpers_initialized;
static uint32_t wasm64_superblock_plan_max_missing_tbs;
static int wasm64_superblock_plan_max_missing_tbs_initialized;
static uint32_t wasm64_superblock_plan_max_imports;
static int wasm64_superblock_plan_max_imports_initialized;
static uint32_t wasm64_superblock_plan_max_wasm_bytes;
static int wasm64_superblock_plan_max_wasm_bytes_initialized;
static uint32_t wasm64_superblock_store_helper_max_chain_tbs;
static int wasm64_superblock_store_helper_max_chain_tbs_initialized;
static uint32_t wasm64_superblock_background_build_max_probes;
static int wasm64_superblock_background_build_max_probes_initialized;
static int wasm64_superblock_build_stats_enabled = -1;
static uint32_t wasm64_superblock_build_max_tbs;
static int wasm64_superblock_build_max_tbs_initialized;
static uint32_t wasm64_superblock_negative_cache_hot_delta;
static int wasm64_superblock_negative_cache_hot_delta_initialized;
static int wasm64_superblock_exec_enabled = -1;
static int wasm64_superblock_exec_cache_only_enabled = -1;
static int wasm64_superblock_exec_use_header_cache_enabled = -1;
static int wasm64_superblock_exec_allow_helpers_enabled = -1;
static int wasm64_superblock_exec_allow_store_helpers_enabled = -1;
static int wasm64_superblock_exec_allow_store_only_helpers_enabled = -1;
static int wasm64_superblock_exec_allow_load_mmu_only_helpers_enabled = -1;
static int wasm64_superblock_exec_store_safe_only_enabled = -1;
static int wasm64_superblock_exec_reject_store_helpers_enabled = -1;
static int wasm64_superblock_exec_project_class_budget_enabled = -1;
static int wasm64_superblock_stop_background_after_class_budget_enabled = -1;
static int wasm64_superblock_disable_after_class_budgets_enabled = -1;
static int wasm64_superblock_disable_after_helper_chain_enabled = -1;
static int wasm64_superblock_skip_after_helper_chain_enabled = -1;
static int wasm64_superblock_disable_after_store_helper_enabled = -1;
static int wasm64_superblock_exit_after_store_helper_enabled = -1;
static int
    wasm64_superblock_exec_pre_progress_disable_on_entry_pc_call_limit_enabled =
        -1;
static int wasm64_superblock_boundary_epoch_stats_enabled = -1;
static int wasm64_superblock_resume_followup_stats_enabled = -1;
static int wasm64_tcg_boundary_trace_enabled = -1;
static uint32_t wasm64_tcg_boundary_trace_interval;
static int wasm64_tcg_boundary_trace_interval_initialized;
static uint32_t wasm64_tcg_boundary_trace_max_samples;
static int wasm64_tcg_boundary_trace_max_samples_initialized;
static int wasm64_post873_tb_exit_edge_trace_enabled = -1;
static uint32_t wasm64_superblock_boundary_epoch_sample_interval;
static int wasm64_superblock_boundary_epoch_sample_interval_initialized;
static int wasm64_superblock_split_unknown_missing_helper_after_budget_enabled = -1;
static int wasm64_superblock_block_any_missing_helper_after_unknown_budget_enabled = -1;
static int wasm64_superblock_require_mmu_enabled = -1;
static int wasm64_superblock_require_ldq_mmu_enabled = -1;
static int wasm64_superblock_require_store_mmu_enabled = -1;
static int wasm64_superblock_require_stq_mmu_enabled = -1;
static int wasm64_partial_resume_stats_enabled = -1;
static int wasm64_tcg_store_helper_checkpoint_enabled = -1;
static int wasm64_tcg_all_helper_checkpoint_enabled = -1;
static int wasm64_late_route_buckets_enabled = -1;
static uint32_t wasm64_late_route_buckets_stride;
static int wasm64_late_route_buckets_stride_initialized;
static __thread uint64_t wasm64_late_route_buckets_observed;
static int wasm64_late_route_cstats_enabled = -1;
static uint32_t wasm64_late_route_cstats_check_interval;
static int wasm64_late_route_cstats_check_interval_initialized;
static uint32_t wasm64_late_route_cstats_flush_interval;
static int wasm64_late_route_cstats_flush_interval_initialized;
static int wasm64_late_route_top_tb_enabled = -1;
static uint32_t wasm64_late_route_top_tb_route;
static int wasm64_late_route_top_tb_route_initialized;
static int32_t wasm64_late_route_top_tb_helper_class;
static int wasm64_late_route_top_tb_helper_class_initialized;
static uint32_t wasm64_late_route_top_tb_min_active_records;
static int wasm64_late_route_top_tb_min_active_records_initialized;
static int wasm64_late_route_top_tb_requires_wasm;
static int wasm64_late_route_top_tb_requires_wasm_initialized;
static uint32_t wasm64_late_route_top_tb_flush_interval;
static int wasm64_late_route_top_tb_flush_interval_initialized;
#define WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT 12
#define WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT 5
#define WASM64_LATE_ROUTE_CSTATS_COUNTER_BUCKET_COUNT 5
#define WASM64_LATE_ROUTE_TOP_TB_CAPACITY 32
typedef struct Wasm64LateRouteCStatsFlush {
    uint32_t version;
    uint32_t by_route[WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT];
    uint32_t by_route_helper[WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT *
                             WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT];
    uint32_t by_has_instance[2];
    uint32_t by_counter_bucket[WASM64_LATE_ROUTE_CSTATS_COUNTER_BUCKET_COUNT];
} Wasm64LateRouteCStatsFlush;
static __thread uint64_t wasm64_late_route_cstats_observed;
static __thread uint64_t wasm64_late_route_cstats_active_records;
static __thread uint64_t wasm64_late_route_cstats_flushes;
static __thread uint32_t wasm64_late_route_cstats_pending_records;
static __thread int wasm64_late_route_cstats_active_cached;
static __thread Wasm64LateRouteCStatsFlush wasm64_late_route_cstats_pending;
typedef struct Wasm64LateRouteTopTBEntry {
    void *tb_ptr;
    uint64_t guest_pc;
    uint32_t count;
    uint32_t helper_class;
    uint32_t helper_flags;
    int32_t counter;
    uint32_t requires_wasm;
    uint32_t load_count;
    uint32_t store_count;
    uint32_t other_count;
    uint32_t first_kind;
    uint32_t last_kind;
} Wasm64LateRouteTopTBEntry;
static __thread uint64_t wasm64_late_route_top_tb_records;
static __thread uint64_t wasm64_late_route_top_tb_flushes;
static __thread uint32_t wasm64_late_route_top_tb_pending_records;
static __thread Wasm64LateRouteTopTBEntry
    wasm64_late_route_top_tb_entries[WASM64_LATE_ROUTE_TOP_TB_CAPACITY];
static int wasm64_late_route_control_enabled = -1;
static uint32_t wasm64_late_route_control_min_active_records;
static int wasm64_late_route_control_min_active_records_initialized;
static uint32_t wasm64_late_route_control_exit_interval;
static int wasm64_late_route_control_exit_interval_initialized;
static int32_t wasm64_late_route_control_helper_class;
static int wasm64_late_route_control_helper_class_initialized;
static __thread uint64_t wasm64_late_route_control_seen;
static __thread uint64_t wasm64_late_route_control_exits;
static int wasm64_late_route_force_tci_enabled = -1;
static uint32_t wasm64_late_route_force_tci_min_active_records;
static int wasm64_late_route_force_tci_min_active_records_initialized;
static int32_t wasm64_late_route_force_tci_helper_class;
static int wasm64_late_route_force_tci_helper_class_initialized;
static uint64_t wasm64_late_route_bulk_budget;
static int wasm64_late_route_bulk_budget_initialized;
static uint32_t wasm64_late_route_bulk_budget_min_active_records;
static int wasm64_late_route_bulk_budget_min_active_records_initialized;
static uint32_t wasm64_superblock_exec_max_calls;
static int wasm64_superblock_exec_max_calls_initialized;
static uint32_t wasm64_superblock_exec_max_actual_tbs;
static int wasm64_superblock_exec_max_actual_tbs_initialized;
static uint32_t wasm64_superblock_exec_max_helper_free_actual_tbs;
static int wasm64_superblock_exec_max_helper_free_actual_tbs_initialized;
static uint32_t wasm64_superblock_exec_helper_free_store_ratio_num;
static int wasm64_superblock_exec_helper_free_store_ratio_num_initialized;
static uint32_t wasm64_superblock_exec_helper_free_store_ratio_den;
static int wasm64_superblock_exec_helper_free_store_ratio_den_initialized;
static uint32_t wasm64_superblock_exec_helper_free_store_ratio_headroom;
static int wasm64_superblock_exec_helper_free_store_ratio_headroom_initialized;
static uint32_t wasm64_superblock_exec_max_store_mmu_actual_tbs;
static int wasm64_superblock_exec_max_store_mmu_actual_tbs_initialized;
static uint32_t wasm64_superblock_exec_user_load_mmu_only_call_limit;
static int wasm64_superblock_exec_user_load_mmu_only_call_limit_initialized;
static uint64_t wasm64_superblock_exec_entry_pc_call_limit_pc;
static int wasm64_superblock_exec_entry_pc_call_limit_pc_initialized;
static uint32_t wasm64_superblock_exec_entry_pc_call_limit;
static int wasm64_superblock_exec_entry_pc_call_limit_initialized;
static uint32_t wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits;
static int wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits_initialized;
static uint32_t wasm64_superblock_exec_protected_min_hits;
static int wasm64_superblock_exec_protected_min_hits_initialized;
static uint32_t wasm64_superblock_exec_post_input_block_ms;
static int wasm64_superblock_exec_post_input_block_ms_initialized;
static uint32_t wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs;
static int
    wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_initialized;
static uint32_t wasm64_superblock_exec_post_input_pre_interrupt_max_ms;
static int wasm64_superblock_exec_post_input_pre_interrupt_max_ms_initialized;
static __thread uint32_t
    wasm64_superblock_exec_post_input_pre_interrupt_epoch_seen;
static __thread uint32_t
    wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_baseline;
static __thread uint32_t
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_epoch_seen;
static uint64_t wasm64_superblock_exec_require_entry_pc;
static int wasm64_superblock_exec_require_entry_pc_initialized;
static uint64_t wasm64_superblock_exec_require_next_pc;
static int wasm64_superblock_exec_require_next_pc_initialized;
static int wasm64_superblock_exec_allow_cold_entry_pc_enabled = -1;
static uint64_t wasm64_superblock_exec_cold_entry_pc;
static int wasm64_superblock_exec_cold_entry_pc_initialized;
static uint64_t wasm64_superblock_exec_load_mmu_only_entry_pc;
static int wasm64_superblock_exec_load_mmu_only_entry_pc_initialized;
static __thread uint32_t wasm64_superblock_exec_actual_tbs_total;
static __thread uint32_t wasm64_superblock_exec_helper_free_actual_tbs_total;
static __thread uint32_t wasm64_superblock_exec_store_mmu_actual_tbs_total;
static __thread uint32_t wasm64_superblock_exec_user_load_mmu_only_calls_total;
#define WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX 16
#define WASM64_SUPERBLOCK_PROTECTED_ENTRY_PC_RANGE_MAX 16
#define WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX 16
#define WASM64_SUPERBLOCK_POST_PROGRESS_ENTRY_PC_RANGE_MAX 16
#define WASM64_SUPERBLOCK_PRE_PROGRESS_PROGRESS_CAP_RANGE_MAX 16
#define WASM64_SUPERBLOCK_CAP_PROGRESS_WEIGHT_SCALE 1024ULL
typedef struct Wasm64SuperblockEntryPcCallLimit {
    uint64_t low;
    uint64_t high;
    uint32_t limit;
} Wasm64SuperblockEntryPcCallLimit;
typedef struct Wasm64SuperblockProtectedEntryPcRange {
    uint64_t low;
    uint64_t high;
    uint32_t min_hits;
} Wasm64SuperblockProtectedEntryPcRange;
typedef struct Wasm64SuperblockEntryPcRange {
    uint64_t low;
    uint64_t high;
} Wasm64SuperblockEntryPcRange;
typedef struct Wasm64SuperblockProgressCapRange {
    uint64_t low;
    uint64_t high;
    uint32_t num;
    uint32_t den;
    uint32_t headroom;
} Wasm64SuperblockProgressCapRange;
typedef struct Wasm64SuperblockCapProgressWeightRange {
    uint64_t low;
    uint64_t high;
    uint32_t num;
    uint32_t den;
} Wasm64SuperblockCapProgressWeightRange;
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_entry_pc_call_limits[
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static size_t wasm64_superblock_exec_entry_pc_call_limits_count;
static int wasm64_superblock_exec_entry_pc_call_limits_initialized;
static __thread uint32_t wasm64_superblock_exec_entry_pc_call_limit_calls[
    WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static __thread uint32_t wasm64_superblock_exec_entry_pc_call_limit_skips[
    WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static size_t
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count;
static int
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_initialized;
static __thread uint32_t
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls[
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static __thread uint32_t
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips[
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static Wasm64SuperblockProtectedEntryPcRange
    wasm64_superblock_exec_protected_entry_pc_ranges[
        WASM64_SUPERBLOCK_PROTECTED_ENTRY_PC_RANGE_MAX];
static size_t wasm64_superblock_exec_protected_entry_pc_ranges_count;
static int wasm64_superblock_exec_protected_entry_pc_ranges_initialized;
static Wasm64SuperblockEntryPcRange
    wasm64_superblock_exec_pre_progress_entry_pc_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t wasm64_superblock_exec_pre_progress_entry_pc_ranges_count;
static int wasm64_superblock_exec_pre_progress_entry_pc_ranges_initialized;
static Wasm64SuperblockEntryPcRange
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count;
static int
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_initialized;
static Wasm64SuperblockCapProgressWeightRange
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_PROGRESS_CAP_RANGE_MAX];
static size_t
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count;
static int
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_initialized;
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits[
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count;
static int
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits_initialized;
static Wasm64SuperblockProgressCapRange
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_PROGRESS_CAP_RANGE_MAX];
static size_t
    wasm64_superblock_exec_pre_progress_progress_cap_ranges_count;
static int
    wasm64_superblock_exec_pre_progress_progress_cap_ranges_initialized;
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_post_progress_entry_pc_call_limits[
        WASM64_SUPERBLOCK_POST_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t wasm64_superblock_exec_post_progress_entry_pc_call_limits_count;
static int
    wasm64_superblock_exec_post_progress_entry_pc_call_limits_initialized;
static __thread bool wasm64_superblock_exec_pre_progress_seen;
static __thread bool wasm64_superblock_exec_pre_progress_disabled;
static uint32_t wasm64_superblock_exec_pre_progress_exit_calls;
static int wasm64_superblock_exec_pre_progress_exit_calls_initialized;
static uint32_t wasm64_superblock_exec_pre_progress_exit_actual_tbs;
static int wasm64_superblock_exec_pre_progress_exit_actual_tbs_initialized;
static uint32_t
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num;
static int
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num_initialized;
static uint32_t
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den;
static int
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den_initialized;
static uint32_t
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom;
static int
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom_initialized;
static uint32_t
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom;
static int
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom_initialized;
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count;
static int
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_initialized;
static Wasm64SuperblockEntryPcCallLimit
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX];
static size_t
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count;
static int
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_initialized;
static __thread uint32_t wasm64_superblock_exec_pre_progress_calls;
static __thread uint32_t wasm64_superblock_exec_pre_progress_actual_tbs;
static __thread uint32_t
    wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs;
static __thread uint64_t
    wasm64_superblock_exec_pre_progress_cap_progress_actual_tb_units;
static __thread uint32_t
    wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX];
static __thread bool wasm64_superblock_class_budget_blocked_seen;
static __thread uint32_t wasm64_tcg_boundary_trace_counter;
static __thread uint32_t wasm64_tcg_boundary_trace_samples;
static __thread bool wasm64_superblock_resume_followup_pending;
static __thread void *wasm64_superblock_resume_followup_from_tb;
static __thread void *wasm64_superblock_resume_followup_tb;
static __thread void *wasm64_superblock_resume_followup_func;
static __thread uint32_t wasm64_superblock_resume_followup_chain_len;
static __thread uint32_t wasm64_superblock_resume_followup_actual_tbs;
static __thread uint32_t wasm64_superblock_resume_followup_state_flags;
static __thread uint32_t wasm64_superblock_resume_followup_helper_flags;
static uint32_t wasm64_superblock_exec_min_tbs;
static int wasm64_superblock_exec_min_tbs_initialized;
static uint32_t wasm64_superblock_inline_helper_unknown_missing_call_budget;
static int wasm64_superblock_inline_helper_unknown_missing_call_budget_initialized;
static uint32_t wasm64_superblock_inline_helper_rearm_normal_tbs;
static int wasm64_superblock_inline_helper_rearm_normal_tbs_initialized;
static uint32_t wasm64_superblock_inline_helper_rearm_normal_exits;
static int wasm64_superblock_inline_helper_rearm_normal_exits_initialized;
static uint32_t wasm64_superblock_inline_helper_rearm_mainloop_epochs;
static int wasm64_superblock_inline_helper_rearm_mainloop_epochs_initialized;
static uint32_t wasm64_superblock_inline_helper_rearm_timer_epochs;
static int wasm64_superblock_inline_helper_rearm_timer_epochs_initialized;
static uint32_t wasm64_superblock_inline_helper_rearm_host_event_epochs;
static int wasm64_superblock_inline_helper_rearm_host_event_epochs_initialized;
static int wasm64_transition_metadata_enabled = -1;
static uint64_t wasm64_tci_host_yield_interval;
static int wasm64_tci_host_yield_interval_initialized;
static int wasm64_op_stats_enabled = -1;
static uint64_t wasm64_op_gen_count[NB_OPS];
static uint64_t wasm64_op_tci_exec_count[NB_OPS];
static uint64_t wasm64_op_wasm_exec_count[NB_OPS];
static uint64_t wasm64_op_stats_exec_total;
static uint64_t wasm64_op_stats_interval;
static uint64_t wasm64_op_stats_max_dumps;
static uint64_t wasm64_op_stats_dump_count;
static bool wasm64_op_stats_atexit_registered;
static int wasm64_qemu_ldst_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_split_stats_enabled = -1;
static int wasm64_qemu_ldst_pc_ordinal_stats_enabled = -1;
static int wasm64_exact_preprobe_stats_enabled = -1;
static int wasm64_postdiff_workunit_stats_enabled = -1;
static int wasm64_postdiff_exact_probe_stats_enabled = -1;
static int wasm64_postdiff_state_contract_stats_enabled = -1;
static int wasm64_selected_pc_loop_stats_enabled = -1;
static uint64_t wasm64_qemu_ldst_pc_stats_low;
static uint64_t wasm64_qemu_ldst_pc_stats_high;
uint64_t wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_STAT_COUNT];
uint64_t wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_STAT_COUNT];
uint64_t
    wasm64_qemu_ldst_pc_split_stats[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_STAT_COUNT];
uint64_t wasm64_qemu_ldst_pc_split_pcs[WASM64_QEMU_LDST_PC_SPLIT_MAX];
uint32_t wasm64_qemu_ldst_pc_split_count;
uint64_t wasm64_qemu_ldst_pc_split_overflow_count;
uint64_t
    wasm64_qemu_ldst_pc_ordinal_stats[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_last_guest_addr[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_last_oi[
        WASM64_QEMU_LDST_PC_SPLIT_MAX][WASM64_QEMU_LDST_ORDINAL_MAX]
        [WASM64_QEMU_LDST_STAT_COUNT];
uint64_t wasm64_qemu_ldst_pc_ordinal_event_count;
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_index[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_pc[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_ordinal[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_stat[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_guest_addr[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_oi[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_count_before[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5510e0[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b1120[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t
    wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b11dd[
        WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX];
uint64_t wasm64_qemu_ldst_pc_ordinal_overflow_count;
uint64_t wasm64_exact_preprobe_stats[WASM64_EXACT_PREPROBE_STAT_COUNT];
uint64_t
    wasm64_postdiff_workunit_stats[WASM64_POSTDIFF_WORKUNIT_STAT_COUNT];
uint64_t
    wasm64_postdiff_exact_probe_stats[
        WASM64_POSTDIFF_EXACT_PROBE_STAT_COUNT];
struct Wasm64QemuLdstPcShape wasm64_qemu_ldst_pc_shape;

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
static uint32_t wasm64_tci_trace_pc;
static int wasm64_tci_trace_pc_initialized;
static int wasm64_tci_trace_all = -1;

EM_JS_PRE(void, wasm64_tci_trace_stats,
          (uint32_t stage, uint32_t op, const char *name,
           uint32_t pc, uint32_t eip, uint32_t esp, uint32_t stack0,
           uint32_t taddr, uint32_t r0, uint32_t r1, uint32_t r2,
           uint32_t v0, uint32_t v1, uint32_t v2, uint32_t aux), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const stats = globalThis.__qemuWasm64TciTrace ||
      (globalThis.__qemuWasm64TciTrace = {
        total: 0,
        events: [],
        last: [],
      });
    const sample = {
        stage: Number(stage) >>> 0,
        op: Number(op) >>> 0,
        name: name ? UTF8ToString(pn(name)) : "",
        pc: Number(pc) >>> 0,
        eip: Number(eip) >>> 0,
        esp: Number(esp) >>> 0,
        stack0: Number(stack0) >>> 0,
        taddr: Number(taddr) >>> 0,
        r0: Number(r0) >>> 0,
        r1: Number(r1) >>> 0,
        r2: Number(r2) >>> 0,
        v0: Number(v0) >>> 0,
        v1: Number(v1) >>> 0,
        v2: Number(v2) >>> 0,
        aux: Number(aux) >>> 0,
        at: Date.now(),
      };
    if (stats.events.length < 512) {
      stats.events.push(sample);
    }
    stats.last.push(sample);
    if (stats.last.length > 128) {
      stats.last.shift();
    }
    stats.total++;
});

EM_JS_PRE(void, wasm64_tci_trace_call_stats,
          (uint32_t stage, uint32_t op, const char *name,
           const char *helper_name, uint32_t pc, uint32_t eip,
           uint32_t esp, uint32_t stack0, uint32_t func,
           uint32_t r0, uint32_t r1, uint32_t r2,
           uint32_t v0, uint32_t v1, uint32_t v2, uint32_t aux), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const stats = globalThis.__qemuWasm64TciTrace ||
      (globalThis.__qemuWasm64TciTrace = {
        total: 0,
        events: [],
        last: [],
      });
    const sample = {
        stage: Number(stage) >>> 0,
        op: Number(op) >>> 0,
        name: name ? UTF8ToString(pn(name)) : "",
        helper: helper_name ? UTF8ToString(pn(helper_name)) : "",
        pc: Number(pc) >>> 0,
        eip: Number(eip) >>> 0,
        esp: Number(esp) >>> 0,
        stack0: Number(stack0) >>> 0,
        func: Number(func) >>> 0,
        r0: Number(r0) >>> 0,
        r1: Number(r1) >>> 0,
        r2: Number(r2) >>> 0,
        v0: Number(v0) >>> 0,
        v1: Number(v1) >>> 0,
        v2: Number(v2) >>> 0,
        aux: Number(aux) >>> 0,
        at: Date.now(),
      };
    if (stats.events.length < 512) {
      stats.events.push(sample);
    }
    stats.last.push(sample);
    if (stats.last.length > 128) {
      stats.last.shift();
    }
    stats.total++;
});

EM_JS_PRE(int32_t, wasm64_tci_trace_js_pc, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env.QEMU_WASM64_TCI_TRACE_PC;
    if (raw === undefined || raw === null || String(raw).length === 0) {
        return -1;
    }
    const value = Number(raw);
    if (!Number.isFinite(value) || value < 0) {
        return -1;
    }
    return Math.min(value, 0x7fffffff) | 0;
});

EM_JS_PRE(int32_t, wasm64_tci_trace_js_all, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env.QEMU_WASM64_TCI_TRACE_ALL;
    if (raw === undefined || raw === null || String(raw).length === 0) {
        return -1;
    }
    return /^(0|false|off|no)$/i.test(String(raw)) ? 0 : 1;
});

static bool wasm64_tci_trace_all_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tci_trace_all >= 0) {
        return wasm64_tci_trace_all != 0;
    }
    js_value = wasm64_tci_trace_js_all();
    if (js_value >= 0) {
        wasm64_tci_trace_all = js_value != 0;
        return wasm64_tci_trace_all != 0;
    }
    env = getenv("QEMU_WASM64_TCI_TRACE_ALL");
    wasm64_tci_trace_all = env && *env &&
                            !g_regex_match_simple("^(0|false|off|no)$", env,
                                                  G_REGEX_CASELESS, 0);
    return wasm64_tci_trace_all != 0;
}

static uint32_t wasm64_tci_trace_configured_pc(void)
{
    const char *env;
    uint64_t value;
    int32_t js_value;

    if (wasm64_tci_trace_pc_initialized) {
        return wasm64_tci_trace_pc;
    }
    wasm64_tci_trace_pc_initialized = 1;
    js_value = wasm64_tci_trace_js_pc();
    if (js_value >= 0) {
        wasm64_tci_trace_pc = js_value;
        return wasm64_tci_trace_pc;
    }
    env = getenv("QEMU_WASM64_TCI_TRACE_PC");
    if (env && *env && !qemu_strtou64(env, NULL, 0, &value)) {
        wasm64_tci_trace_pc = value;
    }
    return wasm64_tci_trace_pc;
}

static uint32_t wasm64_i386_pc(CPUArchState *env)
{
    if (env->hflags & HF_CS64_MASK) {
        return env->eip;
    }
    return (uint32_t)(env->segs[R_CS].base + env->eip);
}

static uint64_t wasm64_i386_pc64(CPUArchState *env)
{
    if (env->hflags & HF_CS64_MASK) {
        return env->eip;
    }
    return (uint32_t)(env->segs[R_CS].base + env->eip);
}

static uint32_t wasm64_i386_stack0(CPUArchState *env)
{
    if (env->regs[R_ESP] >= 0x00100000) {
        return 0;
    }
    return cpu_ldl_le_data(env, env->regs[R_ESP]);
}

static bool wasm64_tci_trace_enabled_for_tb(CPUArchState *env)
{
    uint32_t trace_pc = wasm64_tci_trace_configured_pc();

    return wasm64_tci_trace_all_enabled() ||
           (trace_pc && env && wasm64_i386_pc(env) == trace_pc);
}

static void wasm64_tci_trace_event(CPUArchState *env, uint32_t stage,
                                   TCGOpcode opc, uint32_t taddr,
                                   TCGReg r0, TCGReg r1, TCGReg r2,
                                   tcg_target_ulong v0,
                                   tcg_target_ulong v1,
                                   tcg_target_ulong v2,
                                   tcg_target_ulong aux)
{
    wasm64_tci_trace_stats(stage, opc, tcg_op_defs[opc].name,
                           wasm64_i386_pc(env), env->eip, env->regs[R_ESP],
                           wasm64_i386_stack0(env), taddr,
                           r0, r1, r2, v0, v1, v2, aux);
}

static void wasm64_tci_trace_call_event(CPUArchState *env, uint32_t stage,
                                        TCGOpcode opc, const char *helper_name,
                                        uint32_t func, TCGReg r0, TCGReg r1,
                                        TCGReg r2, tcg_target_ulong v0,
                                        tcg_target_ulong v1,
                                        tcg_target_ulong v2,
                                        tcg_target_ulong aux)
{
    wasm64_tci_trace_call_stats(stage, opc, tcg_op_defs[opc].name,
                                helper_name, wasm64_i386_pc(env), env->eip,
                                env->regs[R_ESP], wasm64_i386_stack0(env),
                                func, r0, r1, r2, v0, v1, v2, aux);
}
#else
static bool wasm64_tci_trace_enabled_for_tb(CPUArchState *env)
{
    return false;
}

static void wasm64_tci_trace_event(CPUArchState *env, uint32_t stage,
                                   TCGOpcode opc, uint32_t taddr,
                                   TCGReg r0, TCGReg r1, TCGReg r2,
                                   tcg_target_ulong v0,
                                   tcg_target_ulong v1,
                                   tcg_target_ulong v2,
                                   tcg_target_ulong aux)
{
}

static void wasm64_tci_trace_call_event(CPUArchState *env, uint32_t stage,
                                        TCGOpcode opc, const char *helper_name,
                                        uint32_t func, TCGReg r0, TCGReg r1,
                                        TCGReg r2, tcg_target_ulong v0,
                                        tcg_target_ulong v1,
                                        tcg_target_ulong v2,
                                        tcg_target_ulong aux)
{
}
#endif

#if defined(__EMSCRIPTEN__)
EM_JS_PRE(int32_t, wasm64_get_js_instantiate_num, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env.QEMU_WASM64_INSTANTIATE_NUM;
    if (raw === undefined || raw === null || String(raw).length === 0) {
        return -1;
    }
    const value = Number(raw);
    if (!Number.isFinite(value) || value < 0) {
        return -1;
    }
    return Math.min(value, 0x7fffffff) | 0;
});

EM_JS_PRE(int32_t, wasm64_get_js_int_env, (const char *name), {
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
EM_JS_PRE(uint32_t, wasm64_get_js_uint32_env, (const char *name), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env[UTF8ToString(pn(name))];
    if (raw === undefined || raw === null || String(raw).length === 0) {
        return 0xffffffff;
    }
    const value = Number(raw);
    if (!Number.isFinite(value) || value < 0) {
        return 0xffffffff;
    }
    return value >>> 0;
});
EM_JS_PRE(int, wasm64_get_js_string_env,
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
EM_JS_PRE(void, wasm64_qemu_ldst_stats_js_sync,
          (double ld_hit, double ld_miss, double st_hit, double st_miss), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const totalLd = Number(ld_hit) + Number(ld_miss);
    const totalSt = Number(st_hit) + Number(st_miss);
    const total = totalLd + totalSt;
    stats.qemuLdst = {
      enabled: true,
      ldHit: Number(ld_hit),
      ldMiss: Number(ld_miss),
      stHit: Number(st_hit),
      stMiss: Number(st_miss),
      totalLd,
      totalSt,
      total,
      ldHitPct: totalLd ? Number(ld_hit) * 100 / totalLd : 0,
      stHitPct: totalSt ? Number(st_hit) * 100 / totalSt : 0,
      hitPct: total ? (Number(ld_hit) + Number(st_hit)) * 100 / total : 0,
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_exact_preprobe_stats_js_sync,
          (double all_hit, double miss, double compare_match,
           double compare_mismatch, double compare_fresh_miss,
           double compare_pre_miss, double consume_ld_enter,
           double consume_ld_hit, double consume_ld_miss,
           double consume_st_enter, double consume_st_hit,
           double consume_st_miss, double workunit_gate_enter,
           double workunit_gate_hit_trap,
           double workunit_gate_hit_passthrough,
           double workunit_gate_miss_bypass,
           double workunit_gate_force_miss,
           double workunit_shadow_mem_enter,
           double workunit_shadow_mem_slice,
           double workunit_shadow_vec_enter,
           double workunit_shadow_vec_slice,
           double workunit_shadow_mid_enter,
           double workunit_shadow_mid_slice,
           double workunit_shadow_tail_enter,
           double workunit_shadow_tail_slice,
           double workunit_authoritative_enter,
           double workunit_authoritative_store,
           double workunit_authoritative_taken_exit,
           double workunit_authoritative_taken_resume_current,
           double workunit_authoritative_taken_direct_loop,
           double workunit_authoritative_fallthrough_exit,
           double workunit_local_v128_enter,
           double workunit_local_v128_packed,
           double workunit_local_v128_batch_enter,
           double workunit_local_v128_batch_packed,
           double other_target_scaffold_enter,
           double other_target_scaffold_passthrough,
           double other_target_preprobe_enter,
           double other_target_preprobe_all_hit,
           double other_target_preprobe_miss,
           double other_target_shadow_load_enter,
           double other_target_shadow_load_slice,
           double other_target_store_state_enter,
           double other_target_store_state_slice,
           double other_target_store_state_store,
           double other_target_store_state_taken_exit,
           double other_target_store_state_taken_resume_current,
           double other_target_store_state_taken_direct_loop,
           double other_target_store_state_fallthrough_exit,
           double other_target_store_state_guard_fallback), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const total = Number(all_hit) + Number(miss);
    const compareTotal = Number(compare_match) + Number(compare_mismatch) +
      Number(compare_fresh_miss) + Number(compare_pre_miss);
    const consumeLdTotal = Number(consume_ld_hit) + Number(consume_ld_miss);
    const consumeStTotal = Number(consume_st_hit) + Number(consume_st_miss);
    const otherTargetPreprobeTotal = Number(other_target_preprobe_all_hit) +
      Number(other_target_preprobe_miss);
    stats.exactPreprobe = {
      enabled: true,
      allHit: Number(all_hit),
      miss: Number(miss),
      total,
      allHitPct: total ? Number(all_hit) * 100 / total : 0,
      missPct: total ? Number(miss) * 100 / total : 0,
      compareMatch: Number(compare_match),
      compareMismatch: Number(compare_mismatch),
      compareFreshMiss: Number(compare_fresh_miss),
      comparePreMiss: Number(compare_pre_miss),
      compareTotal,
      compareMismatchPct:
        compareTotal ? Number(compare_mismatch) * 100 / compareTotal : 0,
      compareFreshMissPct:
        compareTotal ? Number(compare_fresh_miss) * 100 / compareTotal : 0,
      comparePreMissPct:
        compareTotal ? Number(compare_pre_miss) * 100 / compareTotal : 0,
      consumeLdEnter: Number(consume_ld_enter),
      consumeLdHit: Number(consume_ld_hit),
      consumeLdMiss: Number(consume_ld_miss),
      consumeLdTotal,
      consumeLdHitPct:
        consumeLdTotal ? Number(consume_ld_hit) * 100 / consumeLdTotal : 0,
      consumeStEnter: Number(consume_st_enter),
      consumeStHit: Number(consume_st_hit),
      consumeStMiss: Number(consume_st_miss),
      consumeStTotal,
      consumeStHitPct:
        consumeStTotal ? Number(consume_st_hit) * 100 / consumeStTotal : 0,
      workunitGateEnter: Number(workunit_gate_enter),
      workunitGateHitTrap: Number(workunit_gate_hit_trap),
      workunitGateHitPassthrough: Number(workunit_gate_hit_passthrough),
      workunitGateMissBypass: Number(workunit_gate_miss_bypass),
      workunitGateForceMiss: Number(workunit_gate_force_miss),
      workunitShadowMemEnter: Number(workunit_shadow_mem_enter),
      workunitShadowMemSlice: Number(workunit_shadow_mem_slice),
      workunitShadowVecEnter: Number(workunit_shadow_vec_enter),
      workunitShadowVecSlice: Number(workunit_shadow_vec_slice),
      workunitShadowMidEnter: Number(workunit_shadow_mid_enter),
      workunitShadowMidSlice: Number(workunit_shadow_mid_slice),
      workunitShadowTailEnter: Number(workunit_shadow_tail_enter),
      workunitShadowTailSlice: Number(workunit_shadow_tail_slice),
      workunitAuthoritativeEnter: Number(workunit_authoritative_enter),
      workunitAuthoritativeStore: Number(workunit_authoritative_store),
      workunitAuthoritativeTakenExit: Number(workunit_authoritative_taken_exit),
      workunitAuthoritativeTakenResumeCurrent:
        Number(workunit_authoritative_taken_resume_current),
      workunitAuthoritativeTakenDirectLoop:
        Number(workunit_authoritative_taken_direct_loop),
      workunitAuthoritativeFallthroughExit:
        Number(workunit_authoritative_fallthrough_exit),
      workunitLocalV128Enter: Number(workunit_local_v128_enter),
      workunitLocalV128Packed: Number(workunit_local_v128_packed),
      workunitLocalV128BatchEnter: Number(workunit_local_v128_batch_enter),
      workunitLocalV128BatchPacked: Number(workunit_local_v128_batch_packed),
      otherTargetScaffoldEnter: Number(other_target_scaffold_enter),
      otherTargetScaffoldPassthrough:
        Number(other_target_scaffold_passthrough),
      otherTargetPreprobeEnter: Number(other_target_preprobe_enter),
      otherTargetPreprobeAllHit: Number(other_target_preprobe_all_hit),
      otherTargetPreprobeMiss: Number(other_target_preprobe_miss),
      otherTargetPreprobeTotal,
      otherTargetPreprobeAllHitPct: otherTargetPreprobeTotal ?
        Number(other_target_preprobe_all_hit) * 100 /
        otherTargetPreprobeTotal : 0,
      otherTargetShadowLoadEnter: Number(other_target_shadow_load_enter),
      otherTargetShadowLoadSlice: Number(other_target_shadow_load_slice),
      otherTargetStoreStateEnter: Number(other_target_store_state_enter),
      otherTargetStoreStateSlice: Number(other_target_store_state_slice),
      otherTargetStoreStateStore: Number(other_target_store_state_store),
      otherTargetStoreStateTakenExit:
        Number(other_target_store_state_taken_exit),
      otherTargetStoreStateTakenResumeCurrent:
        Number(other_target_store_state_taken_resume_current),
      otherTargetStoreStateTakenDirectLoop:
        Number(other_target_store_state_taken_direct_loop),
      otherTargetStoreStateFallthroughExit:
        Number(other_target_store_state_fallthrough_exit),
      otherTargetStoreStateGuardFallback:
        Number(other_target_store_state_guard_fallback),
      updatedAt: Date.now(),
    };
  });
EM_JS_PRE(void, wasm64_postdiff_workunit_stats_js_sync,
          (double enter, double pc0_5b10eb, double pc1_5b1120,
           double pc2_5510e0), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    stats.postdiffWorkunit = {
      enabled: true,
      enter: Number(enter),
      pc5b10eb: Number(pc0_5b10eb),
      pc5b1120: Number(pc1_5b1120),
      pc5510e0: Number(pc2_5510e0),
      updatedAt: Date.now(),
    };
  });
EM_JS_PRE(void, wasm64_postdiff_exact_probe_stats_js_sync,
          (double pc0_5b10eb_enter, double pc1_5b1120_enter,
           double pc1_5b1120_all_hit, double pc1_5b1120_miss,
           double pc2_5510e0_enter, double pc2_5510e0_all_hit,
           double pc2_5510e0_miss, double pc3_5b11dd_enter,
           double pc3_5b11dd_all_hit, double pc3_5b11dd_miss), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const pc1Total = Number(pc1_5b1120_all_hit) + Number(pc1_5b1120_miss);
    const pc2Total = Number(pc2_5510e0_all_hit) + Number(pc2_5510e0_miss);
    const pc3Total = Number(pc3_5b11dd_all_hit) + Number(pc3_5b11dd_miss);
    const now = Date.now();
    const exactSnapshot = {
      enabled: true,
      pc5b10ebEnter: Number(pc0_5b10eb_enter),
      pc5b1120Enter: Number(pc1_5b1120_enter),
      pc5b1120AllHit: Number(pc1_5b1120_all_hit),
      pc5b1120Miss: Number(pc1_5b1120_miss),
      pc5b1120Total: pc1Total,
      pc5b1120AllHitPct:
        pc1Total ? Number(pc1_5b1120_all_hit) * 100 / pc1Total : 0,
      pc5510e0Enter: Number(pc2_5510e0_enter),
      pc5510e0AllHit: Number(pc2_5510e0_all_hit),
      pc5510e0Miss: Number(pc2_5510e0_miss),
      pc5510e0Total: pc2Total,
      pc5510e0AllHitPct:
        pc2Total ? Number(pc2_5510e0_all_hit) * 100 / pc2Total : 0,
      pc5b11ddEnter: Number(pc3_5b11dd_enter),
      pc5b11ddAllHit: Number(pc3_5b11dd_all_hit),
      pc5b11ddMiss: Number(pc3_5b11dd_miss),
      pc5b11ddTotal: pc3Total,
      pc5b11ddAllHitPct:
        pc3Total ? Number(pc3_5b11dd_all_hit) * 100 / pc3Total : 0,
      updatedAt: now,
    };
    stats.postdiffExactProbe = exactSnapshot;

    const env = globalThis.__qemuWasm64Env || {};
    const edgeEnabled = /^(1|true|on|yes)$/i.test(String(
      env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_STATS || ""));
    if (!edgeEnabled) {
      return;
    }

    const compactExact = {
      pc5510e0: exactSnapshot.pc5510e0Enter,
      pc5b1120: exactSnapshot.pc5b1120Enter,
      pc5b11dd: exactSnapshot.pc5b11ddEnter,
    };
    const edge = stats.postdiffExactEdgeStats ||
      (stats.postdiffExactEdgeStats = {
        enabled: true,
        samples: 0,
        increases: 0,
        recent: [],
        milestones: {},
      });
    const previous = edge.lastExact || null;
    const previousPc5b11dd = previous ? Number(previous.pc5b11dd || 0) : 0;
    const currentPc5b11dd = compactExact.pc5b11dd;
    const compactSelectedPc = (selected, key) => {
      const item = selected && selected.byPc ? selected.byPc[key] : null;
      if (!item) {
        return null;
      }
      return {
        returns: Number(item.returns || 0),
        iterations: Number(item.iterations || 0),
        lastLoops: Number(item.lastLoops || 0),
        firstExact: item.firstExact || null,
        lastExact: item.lastExact || null,
        lastAt: Number(item.lastAt || 0),
      };
    };
    const makeContext = () => {
      const tcg = globalThis.__qemuWasm64TcgStats || {};
      const selected = tcg.selectedPcLoopStats || {};
      const guard = (tcg.pc56867d0PhaseSameTbBudget || {})
        .twoStageHandoffPcGuard || {};
      const hpet = globalThis.__qemuWasm64HpetStats || {};
      const selectedLast = selected.last ? {
        key: selected.last.key,
        guestPc: selected.last.guestPc,
        route: Number(selected.last.route || 0),
        loops: Number(selected.last.loops || 0),
        exact: selected.last.exact || null,
        at: Number(selected.last.at || 0),
      } : null;
      return {
        tcg: {
          entries: Number(tcg.entries || 0),
          schedules: Number(tcg.schedules || 0),
          guestTimerProgress: Number(tcg.guestTimerProgress || 0),
        },
        hpet: {
          minPeriodOverrideCallbackDelta:
            Number(hpet.minPeriodOverrideCallbackDelta || 0),
        },
        selectedLast,
        selectedByPc: {
          pc5b1120: compactSelectedPc(selected, "pc5b1120"),
          pc5510e0: compactSelectedPc(selected, "pc5510e0"),
          pc30dd19c0: compactSelectedPc(selected, "pc30dd19c0"),
          pc56867d0: compactSelectedPc(selected, "pc56867d0"),
        },
        lowBasin873EntryAssist: {
          checks: Number(guard.lowBasin873EntryAssistChecks || 0),
          windowHits: Number(guard.lowBasin873EntryAssistWindowHits || 0),
          hits: Number(guard.lowBasin873EntryAssistHits || 0),
          lastWindowGuestPc:
            guard.lowBasin873EntryAssistLastWindowGuestPc || null,
          lastWindowExact:
            guard.lowBasin873EntryAssistLastWindowExact || null,
          maxSeenExact: guard.lowBasin873EntryAssistMaxSeenExact || null,
          maxSeenGuestPc: guard.lowBasin873EntryAssistMaxSeenGuestPc || null,
          firstAboveWindowExact:
            guard.lowBasin873EntryAssistFirstAboveWindowExact || null,
          firstAboveWindowGuestPc:
            guard.lowBasin873EntryAssistFirstAboveWindowGuestPc || null,
        },
        guard: {
          lastReason: guard.lastReason || null,
          lastBudget: Number(guard.lastBudget || 0),
          waitReason:
            guard.postInputStateBoundaryNoGuestTimerSkipWaitReason || null,
          releaseWindowExact: guard.releaseWindowExact || null,
        },
      };
    };
    const pushRecent = sample => {
      edge.recent.push(sample);
      const maxRecent = Math.max(1, Math.min(256,
        Number(env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_RECENT_MAX || 64) || 64));
      while (edge.recent.length > maxRecent) {
        edge.recent.shift();
        edge.recentDropped = (edge.recentDropped || 0) + 1;
      }
    };
    edge.samples++;
    if (!edge.firstExact) {
      edge.firstExact = compactExact;
      edge.firstAt = now;
    }
    if (currentPc5b11dd > previousPc5b11dd) {
      const sample = {
        at: now,
        from: previous,
        to: compactExact,
        deltaPc5b11dd: currentPc5b11dd - previousPc5b11dd,
        context: makeContext(),
      };
      edge.increases++;
      edge.lastIncrease = sample;
      pushRecent(sample);
    }
    const rawThresholds = String(
      env.QEMU_WASM64_POSTDIFF_EXACT_EDGE_THRESHOLDS ||
      "874,900,1000,1136,1399");
    for (const part of rawThresholds.split(",")) {
      const threshold = Number(part.trim());
      if (!Number.isFinite(threshold) || threshold <= 0) {
        continue;
      }
      const key = String(Math.trunc(threshold));
      if (currentPc5b11dd >= threshold &&
          previousPc5b11dd < threshold &&
          !edge.milestones[key]) {
        edge.milestones[key] = {
          at: now,
          threshold,
          from: previous,
          to: compactExact,
          context: makeContext(),
        };
      }
    }
    if (!edge.maxExact ||
        currentPc5b11dd > Number(edge.maxExact.pc5b11dd || 0)) {
      edge.maxExact = compactExact;
      edge.maxAt = now;
    }
    edge.lastExact = compactExact;
    edge.lastAt = now;
  });
EM_JS_PRE(void, wasm64_postdiff_state_contract_js_sample,
          (uint32_t stage, uint64_t guest_pc, uint64_t rip, uint64_t rax,
           uint64_t rcx, uint64_t rdx, uint64_t rbp, uint64_t cc_dst,
           uint64_t cc_src, uint32_t cc_op, uint32_t env_neg16,
           int32_t env_neg20, uint64_t exact_pc5510e0,
           uint64_t exact_pc5b1120, uint64_t exact_pc5b11dd,
           uint64_t exact_pc5b1120_all_hit,
           uint64_t exact_pc5b1120_miss,
           uint64_t exact_pc5b11dd_all_hit,
           uint64_t exact_pc5b11dd_miss,
           uint64_t wu_authoritative_enter,
           uint64_t wu_authoritative_store,
           uint64_t wu_authoritative_taken_exit,
           uint64_t wu_authoritative_direct_loop,
           uint64_t wu_authoritative_fallthrough_exit,
           uint64_t wu_local_v128_enter,
           uint64_t wu_local_v128_packed,
           uint64_t wu_pc1_5b1120_enter,
           uint64_t wu_pc1_5b1120_store,
           uint64_t wu_pc1_5b1120_taken_exit,
           uint64_t wu_pc1_5b1120_taken_direct_loop,
           uint64_t wu_pc1_5b1120_fallthrough_exit,
           uint64_t wu_pc4_5b11ba_enter,
           uint64_t wu_pc4_5b11ba_store,
           uint64_t wu_pc4_5b11ba_fallthrough_exit,
           uint64_t wu_pc3_5b11dd_direct_enter,
           uint64_t wu_pc3_5b11dd_store,
           uint64_t wu_pc3_5b11dd_taken_exit,
           uint64_t wu_pc3_5b11dd_fallthrough_exit), {
    const toU64 = value => {
      if (typeof value === "bigint") {
        return BigInt.asUintN(64, value);
      }
      const raw = BigInt(Math.trunc(Number(value) || 0));
      return BigInt.asUintN(64, raw);
    };
    const hex = value => "0x" + toU64(value).toString(16);
    const stageName = {
      1: "entry",
      2: "after",
      101: "pc2-clone-enter",
      102: "pc2-clone-after-loads",
      103: "pc2-clone-after-simd",
      104: "pc2-clone-after-store",
      105: "pc2-clone-exit-taken",
      106: "pc2-clone-exit-fallthrough",
      107: "pc2-clone-resume-current-taken",
      108: "pc2-clone-direct-loop-taken",
    }[Number(stage)] || `stage-${Number(stage)}`;
    const pcHex = hex(guest_pc);
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.postdiffStateContract ||
      (stats.postdiffStateContract = {
        enabled: true,
        total: 0,
        byPc: {},
        byStage: {},
        recent: [],
      });
    const sample = {
      seq: root.total + 1,
      stage: stageName,
      pc: pcHex,
      rip: hex(rip),
      rax: hex(rax),
      rcx: hex(rcx),
      rdx: hex(rdx),
      rbp: hex(rbp),
      ccDst: hex(cc_dst),
      ccSrc: hex(cc_src),
      ccOp: Number(cc_op) >>> 0,
      envNeg16: Number(env_neg16) >>> 0,
      envNeg20: Number(env_neg20) | 0,
      exact: {
        pc5510e0: Number(exact_pc5510e0),
        pc5b1120: Number(exact_pc5b1120),
        pc5b11dd: Number(exact_pc5b11dd),
        pc5b1120AllHit: Number(exact_pc5b1120_all_hit),
        pc5b1120Miss: Number(exact_pc5b1120_miss),
        pc5b11ddAllHit: Number(exact_pc5b11dd_all_hit),
        pc5b11ddMiss: Number(exact_pc5b11dd_miss),
      },
      workunit: {
        authoritativeEnter: Number(wu_authoritative_enter),
        authoritativeStore: Number(wu_authoritative_store),
        authoritativeTakenExit: Number(wu_authoritative_taken_exit),
        authoritativeTakenDirectLoop: Number(wu_authoritative_direct_loop),
        authoritativeFallthroughExit:
          Number(wu_authoritative_fallthrough_exit),
        localV128Enter: Number(wu_local_v128_enter),
        localV128Packed: Number(wu_local_v128_packed),
        perPc: {
          pc5b1120: {
            enter: Number(wu_pc1_5b1120_enter),
            store: Number(wu_pc1_5b1120_store),
            takenExit: Number(wu_pc1_5b1120_taken_exit),
            takenDirectLoop: Number(wu_pc1_5b1120_taken_direct_loop),
            fallthroughExit: Number(wu_pc1_5b1120_fallthrough_exit),
          },
          pc5b11ba: {
            enter: Number(wu_pc4_5b11ba_enter),
            store: Number(wu_pc4_5b11ba_store),
            fallthroughExit: Number(wu_pc4_5b11ba_fallthrough_exit),
          },
          pc5b11dd: {
            directEnter: Number(wu_pc3_5b11dd_direct_enter),
            store: Number(wu_pc3_5b11dd_store),
            takenExit: Number(wu_pc3_5b11dd_taken_exit),
            fallthroughExit: Number(wu_pc3_5b11dd_fallthrough_exit),
          },
        },
      },
      at: Date.now(),
    };
    sample.exactKey =
      `${sample.exact.pc5510e0}/${sample.exact.pc5b1120}/` +
      `${sample.exact.pc5b11dd}`;
    root.enabled = true;
    root.total++;
    root.byPc[pcHex] = (root.byPc[pcHex] || 0) + 1;
    root.byStage[stageName] = (root.byStage[stageName] || 0) + 1;
    const key = `${pcHex}:${stageName}`;
    const first = root.first || (root.first = {});
    if (!first[key]) {
      first[key] = sample;
    }
    const lastByPcStage = root.lastByPcStage || (root.lastByPcStage = {});
    lastByPcStage[key] = sample;
    const early = root.early || (root.early = []);
    if (early.length < 256) {
      early.push(sample);
    }
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 256) {
      root.recent.shift();
    }
    root.updatedAt = Date.now();
  });
EM_JS_PRE(void, wasm64_qemu_ldst_pc_stats_js_sync,
          (uint64_t pc_low, uint64_t pc_high, double ld_hit, double ld_miss,
           double st_hit, double st_miss, uint64_t shape_pc,
           uint32_t wasm_size, uint32_t qemu_ld_count,
           uint32_t qemu_st_count, uint32_t qemu_ld_size_mask,
           uint32_t qemu_st_size_mask, void *qemu_ldst_sig_ptr,
           uint32_t qemu_ldst_sig_len, uint32_t qemu_ldst_sig_truncated), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const memory = new DataView(HEAP8.buffer);
    const qemuLdstSig = [];
    const sigBase = qemu_ldst_sig_ptr ? DEC_PTR(qemu_ldst_sig_ptr) : 0;
    const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16);
    const qemuSizeNames = ['8', '16', '32', '64', '128'];
    for (let i = 0; i < sigLen; i++) {
      const raw = memory.getBigUint64(sigBase + i * 8, true);
      const kind = Number(raw & 0xffn);
      const mop = Number((raw >> 8n) & 0xffn);
      const addrReg = Number((raw >> 16n) & 0xffn);
      const auxReg = Number((raw >> 24n) & 0xffn);
      const offset = Number((raw >> 32n) & 0xffffffffn);
      const size = mop & 7;
      qemuLdstSig.push({
        kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`,
        mop,
        size,
        sizeBits: qemuSizeNames[size] || String(size),
        addrReg,
        auxReg,
        offset,
      });
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const totalLd = Number(ld_hit) + Number(ld_miss);
    const totalSt = Number(st_hit) + Number(st_miss);
    const total = totalLd + totalSt;
    stats.qemuLdstPc = {
      enabled: true,
      pcLow: toHex(pc_low),
      pcHigh: toHex(pc_high),
      ldHit: Number(ld_hit),
      ldMiss: Number(ld_miss),
      stHit: Number(st_hit),
      stMiss: Number(st_miss),
      totalLd,
      totalSt,
      total,
      ldHitPct: totalLd ? Number(ld_hit) * 100 / totalLd : 0,
      stHitPct: totalSt ? Number(st_hit) * 100 / totalSt : 0,
      hitPct: total ? (Number(ld_hit) + Number(st_hit)) * 100 / total : 0,
      shapePc: toHex(shape_pc),
      wasmSize: Number(wasm_size) >>> 0,
      qemuLdCount: Number(qemu_ld_count) >>> 0,
      qemuStCount: Number(qemu_st_count) >>> 0,
      qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0,
      qemuStSizeMask: Number(qemu_st_size_mask) >>> 0,
      qemuLdstSig,
      qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated),
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_qemu_ldst_pc_split_stats_js_sync,
          (uint64_t pc_low, uint64_t pc_high, void *pc_ptr,
           void *stats_ptr, uint32_t count, uint32_t max_count,
           double overflow_count), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const memory = new DataView(HEAP8.buffer);
    const pcBase = pc_ptr ? DEC_PTR(pc_ptr) : 0;
    const statsBase = stats_ptr ? DEC_PTR(stats_ptr) : 0;
    const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0);
    const statCount = 4;
    const byPc = {};
    const rows = [];
    for (let i = 0; i < n; i++) {
      const pc = memory.getBigUint64(pcBase + i * 8, true);
      const base = statsBase + i * statCount * 8;
      const ldHit = Number(memory.getBigUint64(base + 0, true));
      const ldMiss = Number(memory.getBigUint64(base + 8, true));
      const stHit = Number(memory.getBigUint64(base + 16, true));
      const stMiss = Number(memory.getBigUint64(base + 24, true));
      const totalLd = ldHit + ldMiss;
      const totalSt = stHit + stMiss;
      const total = totalLd + totalSt;
      const row = {
        pc: toHex(pc),
        ldHit,
        ldMiss,
        stHit,
        stMiss,
        totalLd,
        totalSt,
        total,
        ldHitPct: totalLd ? ldHit * 100 / totalLd : 0,
        stHitPct: totalSt ? stHit * 100 / totalSt : 0,
        hitPct: total ? (ldHit + stHit) * 100 / total : 0,
      };
      rows.push(row);
      byPc[row.pc] = row;
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    stats.qemuLdstPcSplit = {
      enabled: true,
      pcLow: toHex(pc_low),
      pcHigh: toHex(pc_high),
      count: n,
      maxCount: Number(max_count) >>> 0,
      overflowCount: Number(overflow_count),
      rows,
      byPc,
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_qemu_ldst_pc_ordinal_stats_js_sync,
          (uint64_t pc_low, uint64_t pc_high, void *pc_ptr,
           void *stats_ptr, uint32_t count, uint32_t max_count,
           uint32_t ordinal_max, double overflow_count), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const memory = new DataView(HEAP8.buffer);
    const pcBase = pc_ptr ? DEC_PTR(pc_ptr) : 0;
    const statsBase = stats_ptr ? DEC_PTR(stats_ptr) : 0;
    const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0);
    const ordinalCount = Number(ordinal_max) >>> 0;
    const statCount = 4;
    const byPc = {};
    const rows = [];
    for (let i = 0; i < n; i++) {
      const pc = memory.getBigUint64(pcBase + i * 8, true);
      const pcRow = {
        pc: toHex(pc),
        ordinals: [],
        byOrdinal: {},
        ldHit: 0,
        ldMiss: 0,
        stHit: 0,
        stMiss: 0,
      };
      for (let ordinal = 0; ordinal < ordinalCount; ordinal++) {
        const base = statsBase +
          ((i * ordinalCount + ordinal) * statCount) * 8;
        const ldHit = Number(memory.getBigUint64(base + 0, true));
        const ldMiss = Number(memory.getBigUint64(base + 8, true));
        const stHit = Number(memory.getBigUint64(base + 16, true));
        const stMiss = Number(memory.getBigUint64(base + 24, true));
        const totalLd = ldHit + ldMiss;
        const totalSt = stHit + stMiss;
        const total = totalLd + totalSt;
        if (!total) {
          continue;
        }
        const row = {
          ordinal,
          ldHit,
          ldMiss,
          stHit,
          stMiss,
          totalLd,
          totalSt,
          total,
          ldHitPct: totalLd ? ldHit * 100 / totalLd : 0,
          stHitPct: totalSt ? stHit * 100 / totalSt : 0,
          hitPct: total ? (ldHit + stHit) * 100 / total : 0,
        };
        pcRow.ordinals.push(row);
        pcRow.byOrdinal[String(ordinal)] = row;
        pcRow.ldHit += ldHit;
        pcRow.ldMiss += ldMiss;
        pcRow.stHit += stHit;
        pcRow.stMiss += stMiss;
      }
      pcRow.totalLd = pcRow.ldHit + pcRow.ldMiss;
      pcRow.totalSt = pcRow.stHit + pcRow.stMiss;
      pcRow.total = pcRow.totalLd + pcRow.totalSt;
      pcRow.ldHitPct = pcRow.totalLd ?
        pcRow.ldHit * 100 / pcRow.totalLd : 0;
      pcRow.stHitPct = pcRow.totalSt ?
        pcRow.stHit * 100 / pcRow.totalSt : 0;
      pcRow.hitPct = pcRow.total ?
        (pcRow.ldHit + pcRow.stHit) * 100 / pcRow.total : 0;
      rows.push(pcRow);
      byPc[pcRow.pc] = pcRow;
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    stats.qemuLdstPcOrdinal = {
      enabled: true,
      pcLow: toHex(pc_low),
      pcHigh: toHex(pc_high),
      count: n,
      maxCount: Number(max_count) >>> 0,
      ordinalMax: ordinalCount,
      overflowCount: Number(overflow_count),
      rows,
      byPc,
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_qemu_ldst_pc_ordinal_detail_js_sync,
          (uint64_t pc_low, uint64_t pc_high, void *pc_ptr,
           void *stats_ptr, void *addr_ptr, void *oi_ptr, uint32_t count,
           uint32_t max_count, uint32_t ordinal_max), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const statNames = ['ldHit', 'ldMiss', 'stHit', 'stMiss'];
    const memory = new DataView(HEAP8.buffer);
    const pcBase = pc_ptr ? DEC_PTR(pc_ptr) : 0;
    const statsBase = stats_ptr ? DEC_PTR(stats_ptr) : 0;
    const addrBase = addr_ptr ? DEC_PTR(addr_ptr) : 0;
    const oiBase = oi_ptr ? DEC_PTR(oi_ptr) : 0;
    const n = Math.min(Number(count) >>> 0, Number(max_count) >>> 0);
    const ordinalCount = Number(ordinal_max) >>> 0;
    const statCount = 4;
    const byPc = {};
    const rows = [];
    for (let i = 0; i < n; i++) {
      const pc = memory.getBigUint64(pcBase + i * 8, true);
      const pcHex = toHex(pc);
      const pcRow = {
        pc: pcHex,
        ordinals: [],
        byOrdinal: {},
      };
      for (let ordinal = 0; ordinal < ordinalCount; ordinal++) {
        const ordinalRow = { ordinal, stats: {} };
        let total = 0;
        for (let stat = 0; stat < statCount; stat++) {
          const statOffset = ((i * ordinalCount + ordinal) * statCount +
                              stat) * 8;
          const countValue = Number(memory.getBigUint64(
            statsBase + statOffset, true));
          if (!countValue) {
            continue;
          }
          const lastAddr = memory.getBigUint64(addrBase + statOffset, true);
          const lastOi = Number(memory.getBigUint64(oiBase + statOffset, true));
          ordinalRow.stats[statNames[stat]] = {
            count: countValue,
            lastGuestAddr: toHex(lastAddr),
            lastOi,
          };
          total += countValue;
        }
        if (!total) {
          continue;
        }
        ordinalRow.total = total;
        pcRow.ordinals.push(ordinalRow);
        pcRow.byOrdinal[String(ordinal)] = ordinalRow;
      }
      rows.push(pcRow);
      byPc[pcHex] = pcRow;
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    stats.qemuLdstPcOrdinalDetail = {
      enabled: true,
      pcLow: toHex(pc_low),
      pcHigh: toHex(pc_high),
      count: n,
      maxCount: Number(max_count) >>> 0,
      ordinalMax: ordinalCount,
      rows,
      byPc,
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_qemu_ldst_pc_ordinal_event_js_sync,
          (void *index_ptr, void *pc_ptr, void *ordinal_ptr,
           void *stat_ptr, void *addr_ptr, void *oi_ptr,
           void *count_before_ptr, void *pc5510e0_ptr,
           void *pc5b1120_ptr, void *pc5b11dd_ptr,
           double total_count, uint32_t max_count), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const statNames = ['ldHit', 'ldMiss', 'stHit', 'stMiss'];
    const memory = new DataView(HEAP8.buffer);
    const bases = {
      index: index_ptr ? DEC_PTR(index_ptr) : 0,
      pc: pc_ptr ? DEC_PTR(pc_ptr) : 0,
      ordinal: ordinal_ptr ? DEC_PTR(ordinal_ptr) : 0,
      stat: stat_ptr ? DEC_PTR(stat_ptr) : 0,
      addr: addr_ptr ? DEC_PTR(addr_ptr) : 0,
      oi: oi_ptr ? DEC_PTR(oi_ptr) : 0,
      countBefore: count_before_ptr ? DEC_PTR(count_before_ptr) : 0,
      pc5510e0: pc5510e0_ptr ? DEC_PTR(pc5510e0_ptr) : 0,
      pc5b1120: pc5b1120_ptr ? DEC_PTR(pc5b1120_ptr) : 0,
      pc5b11dd: pc5b11dd_ptr ? DEC_PTR(pc5b11dd_ptr) : 0,
    };
    const read = (base, slot) => memory.getBigUint64(base + slot * 8, true);
    const total = Math.max(0, Math.trunc(Number(total_count) || 0));
    const maxCount = Number(max_count) >>> 0;
    const keep = maxCount ? Math.min(total, maxCount) : 0;
    const first = total - keep;
    const rows = [];
    const byOrdinal = {};
    const byStat = {};
    for (let seq = first; seq < total; seq++) {
      const slot = seq % maxCount;
      const ordinal = Number(read(bases.ordinal, slot));
      const stat = Number(read(bases.stat, slot));
      const exact = {
        pc5510e0: Number(read(bases.pc5510e0, slot)),
        pc5b1120: Number(read(bases.pc5b1120, slot)),
        pc5b11dd: Number(read(bases.pc5b11dd, slot)),
      };
      const row = {
        seq,
        slot,
        eventIndex: Number(read(bases.index, slot)),
        pc: toHex(read(bases.pc, slot)),
        ordinal,
        stat,
        statName: statNames[stat] || String(stat),
        guestAddr: toHex(read(bases.addr, slot)),
        oi: Number(read(bases.oi, slot)),
        countBefore: Number(read(bases.countBefore, slot)),
        exact,
        exactKey: `${exact.pc5510e0}/${exact.pc5b1120}/${exact.pc5b11dd}`,
      };
      rows.push(row);
      const ordinalKey = String(ordinal);
      const statKey = row.statName;
      (byOrdinal[ordinalKey] || (byOrdinal[ordinalKey] = [])).push(row);
      (byStat[statKey] || (byStat[statKey] = [])).push(row);
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    stats.qemuLdstPcOrdinalEvents = {
      enabled: true,
      totalCount: total,
      maxCount,
      retained: rows.length,
      rows,
      byOrdinal,
      byStat,
      updatedAt: Date.now(),
    };
});
EM_JS_PRE(void, wasm64_qemu_ldst_pc_shape_js_record_raw,
          (uint64_t pc_low, uint64_t pc_high, uint64_t shape_pc,
           uint32_t wasm_size, uint32_t qemu_ld_count,
           uint32_t qemu_st_count, uint32_t qemu_ld_size_mask,
           uint32_t qemu_st_size_mask, void *qemu_ldst_sig_ptr,
           uint32_t qemu_ldst_sig_len, uint32_t qemu_ldst_sig_truncated,
           void *import_name_vec_ptr, uint32_t import_name_vec_size,
           void *op_ids_ptr, void *op_counts_ptr, void *op_name_vec_ptr,
           uint32_t op_stats_len, uint32_t op_stats_truncated,
           void *op_trace_ids_ptr, void *op_trace_name_vec_ptr,
           uint32_t op_trace_len, uint32_t op_trace_truncated,
           void *op_arg_trace_format_ptr, void *op_arg_trace_argc_ptr,
           void *op_arg_trace_args_ptr, uint32_t op_arg_trace_len,
           uint32_t op_arg_trace_arg_max,
           uint32_t op_arg_trace_truncated), {
    const toHex = value => {
      const raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(Number(value) || 0));
      return "0x" + raw.toString(16);
    };
    const memory = new DataView(HEAP8.buffer);
    const qemuLdstSig = [];
    const sigBase = qemu_ldst_sig_ptr ? DEC_PTR(qemu_ldst_sig_ptr) : 0;
    const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16);
    const qemuSizeNames = ['8', '16', '32', '64', '128'];
    for (let i = 0; i < sigLen; i++) {
      const raw = memory.getBigUint64(sigBase + i * 8, true);
      const kind = Number(raw & 0xffn);
      const mop = Number((raw >> 8n) & 0xffn);
      const addrReg = Number((raw >> 16n) & 0xffn);
      const auxReg = Number((raw >> 24n) & 0xffn);
      const offset = Number((raw >> 32n) & 0xffffffffn);
      const size = mop & 7;
      qemuLdstSig.push({
        kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`,
        mop,
        size,
        sizeBits: qemuSizeNames[size] || String(size),
        addrReg,
        auxReg,
        offset,
      });
    }
    const helperNames = [];
    const helperNameBase = import_name_vec_ptr ? DEC_PTR(import_name_vec_ptr) : 0;
    const helperNameCount = Math.floor(Number(import_name_vec_size || 0) / 8);
    const helperNameLimit = Math.min(helperNameCount, 32);
    for (let i = 0; i < helperNameLimit; i++) {
      const namePtr = memory.getBigUint64(helperNameBase + i * 8, true);
      helperNames.push(namePtr ? UTF8ToString(DEC_PTR(namePtr)) : null);
    }
    const opStats = [];
    const opIdsBase = op_ids_ptr ? DEC_PTR(op_ids_ptr) : 0;
    const opCountsBase = op_counts_ptr ? DEC_PTR(op_counts_ptr) : 0;
    const opNamesBase = op_name_vec_ptr ? DEC_PTR(op_name_vec_ptr) : 0;
    const opStatsLen = Math.min(Number(op_stats_len) >>> 0, 256);
    let opCountTotal = 0;
    for (let i = 0; i < opStatsLen; i++) {
      const op = memory.getUint8(opIdsBase + i);
      const count = memory.getUint32(opCountsBase + i * 4, true);
      const namePtr = memory.getBigUint64(opNamesBase + i * 8, true);
      opCountTotal += count;
      opStats.push({
        op,
        name: namePtr ? UTF8ToString(DEC_PTR(namePtr)) : null,
        count,
      });
    }
    const opTrace = [];
    const opTraceIdsBase = op_trace_ids_ptr ? DEC_PTR(op_trace_ids_ptr) : 0;
    const opTraceNamesBase = op_trace_name_vec_ptr ?
      DEC_PTR(op_trace_name_vec_ptr) : 0;
    const opTraceLen = Math.min(Number(op_trace_len) >>> 0, 512);
    for (let i = 0; i < opTraceLen; i++) {
      const op = memory.getUint8(opTraceIdsBase + i);
      const namePtr = memory.getBigUint64(opTraceNamesBase + i * 8, true);
      opTrace.push({
        index: i,
        op,
        name: namePtr ? UTF8ToString(DEC_PTR(namePtr)) : null,
      });
    }
    const opArgFormatNames = [
      'unknown',
      'l',
      'p',
      'r',
      'v',
      'ri',
      'rl',
      'rr',
      'rrm',
      'rrr',
      'rrrr',
      'rrrs',
      'rrs',
      'rrbb',
      'rrrb',
      'rrrbb',
      'rrrc',
      'rrrrrc',
      'call',
    ];
    const opArgCallModes = [
      'helper',
      'inline-xmm',
      'inline-gvec-no-fallback',
      'inline-gvec-fallback',
    ];
    const opArgFormatBase = op_arg_trace_format_ptr ?
      DEC_PTR(op_arg_trace_format_ptr) : 0;
    const opArgArgcBase = op_arg_trace_argc_ptr ?
      DEC_PTR(op_arg_trace_argc_ptr) : 0;
    const opArgArgsBase = op_arg_trace_args_ptr ?
      DEC_PTR(op_arg_trace_args_ptr) : 0;
    const opArgMax = Math.min(
      Math.max(Number(op_arg_trace_arg_max) >>> 0, 0), 16);
    const opArgTraceLen = opArgFormatBase && opArgArgcBase &&
      opArgArgsBase && opArgMax ?
        Math.min(Number(op_arg_trace_len) >>> 0, opTrace.length, 512) : 0;
    for (let i = 0; i < opArgTraceLen; i++) {
      const format = memory.getUint8(opArgFormatBase + i);
      const argc = Math.min(memory.getUint8(opArgArgcBase + i), opArgMax);
      const rawArgs = [];
      const args = [];
      const argsHex = [];
      const formatName = opArgFormatNames[format] || `format-${format}`;
      for (let j = 0; j < argc; j++) {
        const raw = memory.getBigUint64(
          opArgArgsBase + (i * opArgMax + j) * 8, true);
        rawArgs.push(raw);
        const signed = BigInt.asIntN(64, raw);
        args.push(
          signed >= -2147483648n && signed <= 2147483647n ?
            Number(signed) : toHex(raw));
        argsHex.push(toHex(raw));
      }
      opTrace[i].format = formatName;
      opTrace[i].argc = argc;
      opTrace[i].args = args;
      opTrace[i].argsHex = argsHex;
      if (formatName === 'call') {
        const rawFuncIdx = rawArgs[0] || 0n;
        const rawNamePtr = rawArgs[1] || 0n;
        const rawMode = rawArgs[2] || 0n;
        const funcIdxSigned = BigInt.asIntN(64, rawFuncIdx);
        const mode = Number(rawMode);

        opTrace[i].callFuncIdx = funcIdxSigned >= 0n &&
          funcIdxSigned <= 2147483647n ? Number(funcIdxSigned) : null;
        opTrace[i].callHelperName = rawNamePtr ?
          UTF8ToString(DEC_PTR(rawNamePtr)) : null;
        opTrace[i].callMode = opArgCallModes[mode] || `mode-${mode}`;
      }
    }
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.qemuLdstPcShapes || (stats.qemuLdstPcShapes = {
      enabled: true,
      byPc: {},
      recent: [],
      totalCodegen: 0,
    });
    const pcKey = toHex(shape_pc);
    const now = Date.now();
    const entry = root.byPc[pcKey] || (root.byPc[pcKey] = {
      codegenCount: 0,
      firstAt: now,
    });
    entry.codegenCount++;
    entry.wasmSize = Number(wasm_size) >>> 0;
    entry.qemuLdCount = Number(qemu_ld_count) >>> 0;
    entry.qemuStCount = Number(qemu_st_count) >>> 0;
    entry.qemuLdSizeMask = Number(qemu_ld_size_mask) >>> 0;
    entry.qemuStSizeMask = Number(qemu_st_size_mask) >>> 0;
    entry.qemuLdstSig = qemuLdstSig;
    entry.qemuLdstSigTruncated = !!Number(qemu_ldst_sig_truncated);
    entry.helperCount = helperNameCount;
    entry.helperNames = helperNames;
    entry.helperNamesTruncated = helperNameCount > helperNameLimit;
    entry.opUniqueCount = opStats.length;
    entry.opCountTotal = opCountTotal;
    entry.opStats = opStats;
    entry.opStatsTruncated = !!Number(op_stats_truncated);
    entry.opTraceLen = opTrace.length;
    entry.opTrace = opTrace;
    entry.opTraceTruncated = !!Number(op_trace_truncated);
    entry.opArgTraceLen = opArgTraceLen;
    entry.opArgTraceArgMax = opArgMax;
    entry.opArgTraceTruncated = !!Number(op_arg_trace_truncated);
    entry.updatedAt = now;
    root.enabled = true;
    root.pcLow = toHex(pc_low);
    root.pcHigh = toHex(pc_high);
    root.totalCodegen++;
    root.uniquePcCount = Object.keys(root.byPc).length;
    root.last = {
      pc: pcKey,
      wasmSize: entry.wasmSize,
      qemuLdCount: entry.qemuLdCount,
      qemuStCount: entry.qemuStCount,
      helperCount: entry.helperCount,
      opUniqueCount: entry.opUniqueCount,
      opCountTotal: entry.opCountTotal,
      opTraceLen: entry.opTraceLen,
      opArgTraceLen: entry.opArgTraceLen,
      codegenCount: entry.codegenCount,
      at: now,
    };
    root.recent.push(root.last);
    while (root.recent.length > 32) {
      root.recent.shift();
    }
    root.updatedAt = now;
});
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
    uint32_t op_arg_trace_truncated)
{
    uint8_t op_ids[NB_OPS];
    uint32_t op_counts[NB_OPS];
    intptr_t op_name_ptrs[NB_OPS];
    intptr_t op_trace_name_ptrs[512];
    struct WasmTBOpStat *op_stats = op_stats_ptr;
    uint8_t *op_trace = op_trace_ptr;
    uint32_t n = op_stats ? op_stats_len : 0;
    uint32_t trace_n = op_trace ? op_trace_len : 0;

    if (n > NB_OPS) {
        n = NB_OPS;
    }
    if (trace_n > 512) {
        trace_n = 512;
    }
    for (uint32_t i = 0; i < n; i++) {
        uint8_t op = op_stats[i].op;

        op_ids[i] = op;
        op_counts[i] = op_stats[i].count;
        op_name_ptrs[i] = op < tcg_op_defs_max ?
            (intptr_t)tcg_op_defs[op].name : 0;
    }
    for (uint32_t i = 0; i < trace_n; i++) {
        uint8_t op = op_trace[i];

        op_trace_name_ptrs[i] = op < tcg_op_defs_max ?
            (intptr_t)tcg_op_defs[op].name : 0;
    }

    wasm64_qemu_ldst_pc_shape_js_record_raw(
        pc_low, pc_high, shape_pc, wasm_size, qemu_ld_count, qemu_st_count,
        qemu_ld_size_mask, qemu_st_size_mask, qemu_ldst_sig_ptr,
        qemu_ldst_sig_len, qemu_ldst_sig_truncated, import_name_vec_ptr,
        import_name_vec_size, op_ids, op_counts, op_name_ptrs, n,
        op_stats_len > n, op_trace, op_trace_name_ptrs, trace_n,
        op_trace_truncated || op_trace_len > trace_n,
        op_arg_trace_format_ptr, op_arg_trace_argc_ptr,
        op_arg_trace_args_ptr, op_arg_trace_len, op_arg_trace_arg_max,
        op_arg_trace_truncated);
}
#if !defined(__EMSCRIPTEN_PTHREADS__)
EM_JS_PRE(uint32_t, wasm64_get_host_event_seq, (void), {
    const events = globalThis.__qemuWasm64HostEvents || {};
    return (Number(events.seq) || 0) >>> 0;
});
EM_JS_PRE(void, wasm64_host_event_js_stats, (uint32_t seq), {
    const stats = globalThis.__qemuWasm64HostEventTcgStats ||
      (globalThis.__qemuWasm64HostEventTcgStats = {
        exits: 0,
      });
    stats.exits++;
    stats.lastSeq = Number(seq) >>> 0;
    stats.updatedAt = Date.now();
});
EM_JS_PRE(void, wasm64_tcg_exit_reason_js_stats, (int reason), {
    const names = [
      'budget',
      'host-event',
      'timer',
      'interrupt',
      'helper',
      'goto',
      'exception',
      'invalidation',
    ];
    const name = names[Number(reason) | 0] || 'unknown';
    const stats = globalThis.__qemuWasm64TcgExitReasonStats ||
      (globalThis.__qemuWasm64TcgExitReasonStats = {
        total: 0,
        byReason: {},
        recent: [],
      });
    stats.total++;
    stats.byReason[name] = (stats.byReason[name] || 0) + 1;
    stats.last = { reason: name, at: Date.now() };
    stats.recent.push(stats.last);
    if (stats.recent.length > 128) {
      stats.recent.shift();
    }
    stats.updatedAt = Date.now();
});
EM_JS_PRE(uint32_t, wasm64_get_post_input_runtime_tb_budget,
          (uint32_t fallback_budget), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
        return Number(fallback_budget) >>> 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const hpetDeltaBudget = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_RUNTIME_TB_BUDGET || 0);
    if (Number.isFinite(hpetDeltaBudget) && hpetDeltaBudget > 0) {
        const hpet = globalThis.__qemuWasm64HpetStats || {};
        const hpetDelta =
          Number(hpet.minPeriodOverrideCallbackDelta || 0);
        const thresholdRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_RUNTIME_TB_THRESHOLD || 20);
        const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
          ? thresholdRaw
          : 20;
        if (hpetDelta >= threshold) {
            const cappedBudget =
              Math.min(hpetDeltaBudget, 0x7fffffff) >>> 0;
            const stats = globalThis.__qemuWasm64TcgStats ||
              (globalThis.__qemuWasm64TcgStats = {});
            stats.postInputHpetDeltaRuntimeTbBudgetActive = true;
            stats.postInputHpetDeltaRuntimeTbBudgetLast = cappedBudget;
            stats.postInputHpetDeltaRuntimeTbBudgetThreshold = threshold;
            stats.postInputHpetDeltaRuntimeTbBudgetDelta = hpetDelta;
            stats.postInputHpetDeltaRuntimeTbBudgetUses =
              (stats.postInputHpetDeltaRuntimeTbBudgetUses || 0) + 1;
            stats.postInputHpetDeltaRuntimeTbBudgetAt = Date.now();
            return cappedBudget;
        }
    }
    const budget =
      Number(globalThis.__qemuWasm64TcgPostInputRuntimeTbBudget ||
        env.QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET || 0);
    if (!Number.isFinite(budget) || budget <= 0) {
        return Number(fallback_budget) >>> 0;
    }
    return Math.min(budget, 0x7fffffff) >>> 0;
});
EM_JS_PRE(uint32_t, wasm64_get_post_input_same_tb_loop_budget,
          (uint32_t fallback_budget), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
        return Number(fallback_budget) >>> 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const hpetDeltaBudget = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_SAME_TB_LOOP_BUDGET || 0);
    if (Number.isFinite(hpetDeltaBudget) && hpetDeltaBudget > 0) {
        const hpet = globalThis.__qemuWasm64HpetStats || {};
        const hpetDelta =
          Number(hpet.minPeriodOverrideCallbackDelta || 0);
        const thresholdRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_SAME_TB_LOOP_THRESHOLD || 19);
        const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
          ? thresholdRaw
          : 19;
        if (hpetDelta >= threshold) {
            const cappedBudget = Math.min(hpetDeltaBudget, 1000000) >>> 0;
            const stats = globalThis.__qemuWasm64TcgStats ||
              (globalThis.__qemuWasm64TcgStats = {});
            stats.postInputHpetDeltaSameTbLoopBudgetActive = true;
            stats.postInputHpetDeltaSameTbLoopBudgetLast = cappedBudget;
            stats.postInputHpetDeltaSameTbLoopBudgetThreshold = threshold;
            stats.postInputHpetDeltaSameTbLoopBudgetDelta = hpetDelta;
            stats.postInputHpetDeltaSameTbLoopBudgetUses =
              (stats.postInputHpetDeltaSameTbLoopBudgetUses || 0) + 1;
            stats.postInputHpetDeltaSameTbLoopBudgetAt = Date.now();
            return cappedBudget;
        }
    }
    const budget = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_SAME_TB_LOOP_BUDGET || 0);
    if (!Number.isFinite(budget) || budget <= 0) {
        return Number(fallback_budget) >>> 0;
    }
    return Math.min(budget, 1000000) >>> 0;
});
EM_JS_PRE(uint32_t, wasm64_get_post_input_pc_same_tb_loop_budget,
          (uint32_t fallback_budget, uint64_t guest_pc), {
    const env = globalThis.__qemuWasm64Env || {};
    const spec =
      env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_LOOP_BUDGET_RANGES || "";
    const phaseEnabled = /^(1|true|on|yes)$/i.test(String(
      env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BUDGET || ""));
    const bootstrapEnabled = /^(1|true|on|yes)$/i.test(String(
      env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP || ""));
    const twoStagePcGuardEnabled = /^(1|true|on|yes)$/i.test(String(
      env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD ||
      ""));
    if (!spec && !phaseEnabled && !bootstrapEnabled && !twoStagePcGuardEnabled) {
        return Number(fallback_budget) >>> 0;
    }
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    if (!until || now > until) {
        return Number(fallback_budget) >>> 0;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_LOOP_BUDGET_HPET_DELTA_THRESHOLD ||
      18);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 18;
    const bootstrapThresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_HPET_DELTA_THRESHOLD ||
      threshold);
    const bootstrapThreshold =
      Number.isFinite(bootstrapThresholdRaw) && bootstrapThresholdRaw > 0
        ? bootstrapThresholdRaw
        : threshold;
    const hpetBelowBudgetThreshold = hpetDelta < threshold;
    const hpetBelowBootstrapThreshold = hpetDelta < bootstrapThreshold;
    if (hpetBelowBudgetThreshold &&
        (!bootstrapEnabled || hpetBelowBootstrapThreshold)) {
        return Number(fallback_budget) >>> 0;
    }
    const toU64 = value => {
      if (typeof value === 'bigint') {
        return BigInt.asUintN(64, value);
      }
      const n = Number(value);
      if (!Number.isFinite(n)) {
        return 0n;
      }
      return BigInt.asUintN(64, BigInt(Math.trunc(n)));
    };
    const parseU64 = text => {
      const s = String(text || "").trim();
      if (!s) {
        return null;
      }
      try {
        return BigInt.asUintN(64, BigInt(s));
      } catch {
        return null;
      }
    };
    if (bootstrapEnabled) {
      const pc = toU64(guest_pc);
      const target = parseU64(
        env.QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_PC ||
        "0x7df4495b1120");
      if (target !== null && pc === target) {
        const numberEnv = (name, fallback) => {
          const raw = Number(env[name]);
          return Number.isFinite(raw) ? raw : fallback;
        };
        const budget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_BUDGET",
          0))));
        const minPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5510E0",
          0));
        const maxPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5510E0",
          12000));
        const minPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5B1120",
          30000));
        const maxPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5B1120",
          160000));
        const minPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MIN_PC5B11DD",
          800));
        const maxPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_POST_INPUT_PC_SAME_TB_BOOTSTRAP_MAX_PC5B11DD",
          1136));
        const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
        const exact = wasmTb.postdiffExactProbe || {};
        const pc5510e0 = Number(exact.pc5510e0Enter || 0);
        const pc5b1120 = Number(exact.pc5b1120Enter || 0);
        const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
        const stats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        const root = stats.postInputPcSameTbBootstrapBudget ||
          (stats.postInputPcSameTbBootstrapBudget = {
            checks: 0,
            hits: 0,
            misses: 0,
            byReason: {},
            byBudget: {},
          });
        const note = reason => {
          root.misses++;
          root.lastReason = reason;
          root.byReason[reason] = (root.byReason[reason] || 0) + 1;
        };
        root.checks++;
        root.lastGuestPc = "0x" + pc.toString(16);
        root.lastHpetDelta = hpetDelta;
        root.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
        root.lastConfig = {
          budget,
          minPc5510e0,
          maxPc5510e0,
          minPc5b1120,
          maxPc5b1120,
          minPc5b11dd,
          maxPc5b11dd,
        };
        if (pc5510e0 < minPc5510e0) {
          note("pc5510e0-min");
        } else if (maxPc5510e0 && pc5510e0 > maxPc5510e0) {
          note("pc5510e0-max");
        } else if (pc5b1120 < minPc5b1120) {
          note("pc5b1120-min");
        } else if (maxPc5b1120 && pc5b1120 > maxPc5b1120) {
          note("pc5b1120-max");
        } else if (pc5b11dd < minPc5b11dd) {
          note("pc5b11dd-min");
        } else if (maxPc5b11dd && pc5b11dd > maxPc5b11dd) {
          note("pc5b11dd-max");
        } else {
          const budgetKey = String(budget >>> 0);
          root.hits++;
          root.active = true;
          root.lastReason = "bootstrap";
          root.lastBudget = budget >>> 0;
          root.lastAt = now;
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          const pcGuardLatchEnabled = /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH ||
            ""));
          if (pcGuardLatchEnabled && /^(1|true|on|yes)$/i.test(String(
              env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD ||
              ""))) {
            const latchMinPc5b1120 = Math.max(0, numberEnv(
              "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B1120",
              60000));
            const latchMinPc5b11dd = Math.max(0, numberEnv(
              "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B11DD",
              maxPc5b11dd));
            const latchMaxPc5b11dd = Math.max(latchMinPc5b11dd, numberEnv(
              "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MAX_PC5B11DD",
              1399));
            if (pc5b1120 >= latchMinPc5b1120 &&
                pc5b11dd >= latchMinPc5b11dd &&
                pc5b11dd <= latchMaxPc5b11dd) {
              const phaseStats = globalThis.__qemuWasm64TcgStats ||
                (globalThis.__qemuWasm64TcgStats = {});
              const phaseRoot = phaseStats.pc56867d0PhaseSameTbBudget ||
                (phaseStats.pc56867d0PhaseSameTbBudget = {
                  checks: 0,
                  hits: 0,
                  misses: 0,
                  byReason: {},
                  byBudget: {},
                });
              const guardRoot = phaseRoot.twoStageHandoffPcGuard ||
                (phaseRoot.twoStageHandoffPcGuard = {
                  checks: 0,
                  hits: 0,
                  misses: 0,
                  byReason: {},
                  byBudget: {},
                  byPc: {},
                });
              const targetBasinLatchLockoutEnabled =
                /^(1|true|on|yes)$/i.test(String(
                  env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT ||
                  ""));
              const targetBasinLatchLockoutActive =
                targetBasinLatchLockoutEnabled &&
                Number(guardRoot.targetBasinDrainLatchLockoutUntil || 0) > now;
              if (targetBasinLatchLockoutActive) {
                guardRoot.targetBasinDrainLatchLockoutBootstrapBlocks =
                  (guardRoot.targetBasinDrainLatchLockoutBootstrapBlocks || 0) + 1;
                guardRoot.targetBasinDrainLatchLockoutLastBlockedAt = now;
                guardRoot.targetBasinDrainLatchLockoutLastBlockedExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
                guardRoot.targetBasinDrainLatchLockoutLastBlockedReason =
                  "bootstrap-latch";
              } else {
                if (!phaseRoot.twoStageHandoffActive) {
                  phaseRoot.twoStageHandoffActive = true;
                  phaseRoot.twoStageHandoffStage = "pcguard-bootstrap";
                  phaseRoot.twoStageHandoffAt = now;
                  phaseRoot.twoStageHandoffExact =
                    { pc5510e0, pc5b1120, pc5b11dd };
                  phaseRoot.twoStageHandoffReturns =
                    Number(phaseRoot.returns || 0);
                  phaseRoot.twoStageHandoffPcGuardLatchHits =
                    (phaseRoot.twoStageHandoffPcGuardLatchHits || 0) + 1;
                }
                guardRoot.latchHits = (guardRoot.latchHits || 0) + 1;
                guardRoot.lastLatchAt = now;
                guardRoot.lastLatchExact = { pc5510e0, pc5b1120, pc5b11dd };
                guardRoot.lastReason = "pc5b1120-bootstrap-latch";
                guardRoot.byReason["pc5b1120-bootstrap-latch"] =
                  (guardRoot.byReason["pc5b1120-bootstrap-latch"] || 0) + 1;
                guardRoot.byPc["0x" + pc.toString(16)] =
                  (guardRoot.byPc["0x" + pc.toString(16)] || 0) + 1;
              }
            }
          }
          return budget >>> 0;
        }
      }
    }
    if (hpetBelowBudgetThreshold) {
      return Number(fallback_budget) >>> 0;
    }
    if (twoStagePcGuardEnabled) {
      const pc = toU64(guest_pc);
      const stats = globalThis.__qemuWasm64TcgStats ||
        (globalThis.__qemuWasm64TcgStats = {});
      const pcGuardLatchEnabled = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH ||
        ""));
      const phaseRoot = stats.pc56867d0PhaseSameTbBudget ||
        (pcGuardLatchEnabled
          ? (stats.pc56867d0PhaseSameTbBudget = {
              checks: 0,
              hits: 0,
              misses: 0,
              byReason: {},
              byBudget: {},
            })
          : null);
      if (phaseRoot && (phaseRoot.twoStageHandoffActive || pcGuardLatchEnabled)) {
        const numberEnv = (name, fallback, minValue, maxValue) => {
          const raw = Number(env[name]);
          const value = Number.isFinite(raw) ? raw : fallback;
          return Math.min(Math.max(value, minValue), maxValue);
        };
        const guardPc5b1120 = parseU64(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PC5B1120 ||
          "0x7df4495b1120");
        const guardPc5b11dd = parseU64(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PC5B11DD ||
          "0x7df4495b11dd");
        const guardMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const guardMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MAX_PC5B1120",
          90000, 0, 0x7fffffff);
        const guardMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_MAX_PC5B11DD",
          1399, guardMinPc5b11dd, 0x7fffffff);
        const guardStopMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STOP_MIN_PC5B11DD",
          guardMaxPc5b11dd, guardMinPc5b11dd, 0x7fffffff);
        const guardLatchMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B1120",
          60000, 0, 0x7fffffff);
        const guardLatchMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MIN_PC5B11DD",
          guardMinPc5b11dd, 0, 0x7fffffff);
        const guardLatchMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LATCH_MAX_PC5B11DD",
          guardStopMinPc5b11dd, guardLatchMinPc5b11dd, 0x7fffffff);
        const guardBudget = Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_BUDGET",
          0, 0, 1000000))));
        const guardReleaseWindowEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW ||
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW ||
          ""));
        const guardReleaseMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5B1120",
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B1120",
            280000, 0, 0x7fffffff),
          0, 0x7fffffff);
        const guardReleaseMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5B1120",
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B1120",
            350000, guardReleaseMinPc5b1120, 0x7fffffff),
          guardReleaseMinPc5b1120, 0x7fffffff);
        const guardReleaseMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5B11DD",
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B11DD",
            guardStopMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff),
          guardMinPc5b11dd, 0x7fffffff);
        const guardReleaseMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5B11DD",
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B11DD",
            guardMaxPc5b11dd, guardReleaseMinPc5b11dd, 0x7fffffff),
          guardReleaseMinPc5b11dd, 0x7fffffff);
        const guardReleaseMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardReleaseMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_MAX_PC5510E0",
          0, 0, 0x7fffffff);
        const guardReleaseWindowStateful = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL ||
          ""));
        const guardReleaseStatefulMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MAX_PC5B1120",
          650000, guardReleaseMinPc5b1120, 0x7fffffff);
        const guardReleaseStatefulMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MIN_PC5B11DD",
          guardMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff);
        const guardReleaseStatefulMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_RELEASE_WINDOW_STATEFUL_MAX_PC5B11DD",
          guardReleaseMaxPc5b11dd, guardReleaseStatefulMinPc5b11dd,
          0x7fffffff);
        const guardProgressCarryEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY ||
          ""));
        const guardProgressCarryBudget = Math.min(1000000, Math.max(0,
          Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_BUDGET",
            guardBudget || 1, 0, 1000000))));
        const guardProgressCarryProgressSensitive =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_PROGRESS_SENSITIVE ||
            ""));
        const guardProgressCarryBurstLimit = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_BURST_LIMIT",
          32, 0, 1000000);
        const guardProgressCarryPcOnly = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PROGRESS_CARRY_PC_ONLY ||
          ""));
        const guardPostStatefulReleasePulseEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE ||
            ""));
        const guardPostStatefulReleasePulseBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_BUDGET",
            guardProgressCarryBudget || guardBudget || 1, 0, 1000000))));
        const guardPostStatefulReleasePulseChecks =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_CHECKS",
            64, 0, 1000000))));
        const guardPostStatefulReleasePulseMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5510E0",
          guardReleaseMinPc5510e0, 0, 0x7fffffff);
        const guardPostStatefulReleasePulseMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5510E0",
          guardReleaseMaxPc5510e0 || 42000,
          guardPostStatefulReleasePulseMinPc5510e0, 0x7fffffff);
        const guardPostStatefulReleasePulseMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5B1120",
          guardReleaseMinPc5b1120, 0, 0x7fffffff);
        const guardPostStatefulReleasePulseMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5B1120",
          guardReleaseStatefulMaxPc5b1120,
          guardPostStatefulReleasePulseMinPc5b1120, 0x7fffffff);
        const guardPostStatefulReleasePulseMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MIN_PC5B11DD",
          guardReleaseStatefulMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff);
        const guardPostStatefulReleasePulseMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_PULSE_MAX_PC5B11DD",
          guardReleaseStatefulMaxPc5b11dd,
          guardPostStatefulReleasePulseMinPc5b11dd, 0x7fffffff);
        const guardPostStatefulReleaseDrainEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN ||
            ""));
        const guardPostStatefulReleaseDrainChecks =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_CHECKS",
            512, 0, 1000000))));
        const guardPostStatefulReleaseDrainSticky =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_STICKY ||
            ""));
        const guardPostStatefulReleaseDrainMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5510E0",
          guardReleaseMinPc5510e0, 0, 0x7fffffff);
        const guardPostStatefulReleaseDrainMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5510E0",
          guardReleaseMaxPc5510e0 || 42000,
          guardPostStatefulReleaseDrainMinPc5510e0, 0x7fffffff);
        const guardPostStatefulReleaseDrainMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5B1120",
          guardReleaseMinPc5b1120, 0, 0x7fffffff);
        const guardPostStatefulReleaseDrainMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5B1120",
          900000, guardPostStatefulReleaseDrainMinPc5b1120, 0x7fffffff);
        const guardPostStatefulReleaseDrainMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MIN_PC5B11DD",
          guardReleaseStatefulMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff);
        const guardPostStatefulReleaseDrainMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_STATEFUL_RELEASE_DRAIN_MAX_PC5B11DD",
          2000, guardPostStatefulReleaseDrainMinPc5b11dd, 0x7fffffff);
        const guardTargetBasinDrainEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN ||
            ""));
        const guardTargetBasinDrainChecks =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_CHECKS",
            1024, 0, 1000000))));
        const guardTargetBasinDrainSticky =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_STICKY ||
            ""));
        const guardTargetBasinDrainReleaseActive =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_RELEASE_ACTIVE ||
            ""));
        const guardTargetBasinDrainRearmInWindow =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_REARM_IN_WINDOW ||
            ""));
        const guardTargetBasinDrainLatchLockout =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT ||
            ""));
        const guardTargetBasinDrainLatchLockoutMs =
          Math.min(600000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_LATCH_LOCKOUT_MS",
            60000, 0, 600000))));
        const guardTargetBasinDrainMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5510E0",
          20000, 0, 0x7fffffff);
        const guardTargetBasinDrainMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5510E0",
          42000, guardTargetBasinDrainMinPc5510e0, 0x7fffffff);
        const guardTargetBasinDrainMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5B1120",
          480000, 0, 0x7fffffff);
        const guardTargetBasinDrainMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5B1120",
          900000, guardTargetBasinDrainMinPc5b1120, 0x7fffffff);
        const guardTargetBasinDrainMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const guardTargetBasinDrainMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_TARGET_BASIN_DRAIN_MAX_PC5B11DD",
          1136, guardTargetBasinDrainMinPc5b11dd, 0x7fffffff);
        const guardPc5b11ddPriorityCarryEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY ||
            ""));
        const guardPc5b11ddPriorityBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_BUDGET",
            guardProgressCarryBudget || guardBudget || 2, 0, 1000000))));
        const guardPc5b11ddPriorityMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_HITS",
            4096, 0, 1000000))));
        const guardPc5b11ddPriorityMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPc5b11ddPriorityMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5510E0",
          42000, guardPc5b11ddPriorityMinPc5510e0, 0x7fffffff);
        const guardPc5b11ddPriorityMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5B1120",
          240000, 0, 0x7fffffff);
        const guardPc5b11ddPriorityMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5B1120",
          650000, guardPc5b11ddPriorityMinPc5b1120, 0x7fffffff);
        const guardPc5b11ddPriorityMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const guardPc5b11ddPriorityMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_MAX_PC5B11DD",
          1136, guardPc5b11ddPriorityMinPc5b11dd, 0x7fffffff);
        const guardPc5b11ddPriorityRequireActive =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_PRIORITY_CARRY_REQUIRE_ACTIVE ||
            "1"));
        const guardPc5b11ddTransitionAssistEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST ||
            ""));
        const guardPc5b11ddTransitionAssistBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_BUDGET",
            guardPc5b11ddPriorityBudget || guardProgressCarryBudget || guardBudget || 4,
            0, 1000000))));
        const guardPc5b11ddTransitionAssistMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_HITS",
            4096, 0, 1000000))));
        const guardPc5b11ddTransitionAssistMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPc5b11ddTransitionAssistMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5510E0",
          60000, guardPc5b11ddTransitionAssistMinPc5510e0, 0x7fffffff);
        const guardPc5b11ddTransitionAssistMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5B1120",
          60000, 0, 0x7fffffff);
        const guardPc5b11ddTransitionAssistMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5B1120",
          900000, guardPc5b11ddTransitionAssistMinPc5b1120, 0x7fffffff);
        const guardPc5b11ddTransitionAssistMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MIN_PC5B11DD",
          800, 0, 0x7fffffff);
        const guardPc5b11ddTransitionAssistMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_MAX_PC5B11DD",
          1398, guardPc5b11ddTransitionAssistMinPc5b11dd, 0x7fffffff);
        const guardPc5b11ddTransitionAssistRequireActive =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_REQUIRE_ACTIVE ||
            "1"));
        const guardPc5b11ddTransitionAssistPcOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_PC_ONLY ||
            "1"));
        const guardPc5b11ddTransitionAssistSuppressStage1CapDrive =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_SUPPRESS_STAGE1_CAP_DRIVE ||
            ""));
        const guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_ALLOW_STAGE1_RELEASE_CONTINUE ||
            ""));
        const guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_5B11DD_TRANSITION_ASSIST_STAGE1_RELEASE_TARGET_DRAIN_ONLY ||
            "1"));
        const guardLowBasin873EntryAssistEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST ||
            ""));
        const guardLowBasin873EntryAssistBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_BUDGET",
            guardPc5b11ddTransitionAssistBudget || guardProgressCarryBudget ||
            guardBudget || 16, 0, 1000000))));
        const guardLowBasin873EntryAssistMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_HITS",
            65536, 0, 1000000))));
        const guardLowBasin873EntryAssistPcOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_PC_ONLY ||
            "1"));
        const guardLowBasin873EntryAssistPc = parseU64(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_PC ||
          "0xfffff80030dd19c0");
        const guardLowBasin873EntryAssistMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardLowBasin873EntryAssistMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5510E0",
          2000, guardLowBasin873EntryAssistMinPc5510e0, 0x7fffffff);
        const guardLowBasin873EntryAssistMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5B1120",
          36000, 0, 0x7fffffff);
        const guardLowBasin873EntryAssistMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5B1120",
          45000, guardLowBasin873EntryAssistMinPc5b1120, 0x7fffffff);
        const guardLowBasin873EntryAssistMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MIN_PC5B11DD",
          872, 0, 0x7fffffff);
        const guardLowBasin873EntryAssistMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_LOW_BASIN_873_ENTRY_ASSIST_MAX_PC5B11DD",
          873, guardLowBasin873EntryAssistMinPc5b11dd, 0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST ||
            ""));
        const guardPost1136Pc5b11ddExactAssistBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_BUDGET",
            guardPc5b11ddTransitionAssistBudget ||
            guardPc5b11ddPriorityBudget || guardProgressCarryBudget ||
            guardBudget || 4, 0, 1000000))));
        const guardPost1136Pc5b11ddExactAssistMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_HITS",
            4096, 0, 1000000))));
        const guardPost1136Pc5b11ddExactAssistMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5510E0",
          60000, guardPost1136Pc5b11ddExactAssistMinPc5510e0,
          0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5B1120",
          60000, 0, 0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5B1120",
          500000, guardPost1136Pc5b11ddExactAssistMinPc5b1120,
          0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_MAX_PC5B11DD",
          1398, guardPost1136Pc5b11ddExactAssistMinPc5b11dd,
          0x7fffffff);
        const guardPost1136Pc5b11ddExactAssistRequireActive =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B11DD_EXACT_ASSIST_REQUIRE_ACTIVE ||
            "1"));
        const guardPost1136Pc5b1120RouteAssistEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST ||
            ""));
        const guardPost1136Pc5b1120RouteAssistBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_BUDGET",
            guardPost1136Pc5b11ddExactAssistBudget ||
            guardPc5b11ddTransitionAssistBudget || guardBudget || 8,
            0, 1000000))));
        const guardPost1136Pc5b1120RouteAssistMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_HITS",
            16384, 0, 1000000))));
        const guardPost1136Pc5b1120RouteAssistMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5510E0",
          60000, guardPost1136Pc5b1120RouteAssistMinPc5510e0,
          0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5B1120",
          60000, 0, 0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5B1120",
          500000, guardPost1136Pc5b1120RouteAssistMinPc5b1120,
          0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_MAX_PC5B11DD",
          1398, guardPost1136Pc5b1120RouteAssistMinPc5b11dd,
          0x7fffffff);
        const guardPost1136Pc5b1120RouteAssistRequireActive =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_REQUIRE_ACTIVE ||
            "1"));
        const guardPost1136Pc5b1120RouteAssistPcOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_1136_PC5B1120_ROUTE_ASSIST_PC_ONLY ||
            "1"));
        const handoffStage1MaxSkips = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MAX_SKIPS",
          512, 0, 0x7fffffff);
        const guardStage1CapDriveEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE ||
            ""));
        const guardStage1CapDriveBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_BUDGET",
            guardBudget || 16, 0, 1000000))));
        const guardStage1CapDriveMinSkips = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_SKIPS",
          handoffStage1MaxSkips, 0, 0x7fffffff);
        const guardStage1CapDriveMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_PC5B1120",
          guardLatchMinPc5b1120, 0, 0x7fffffff);
        const guardStage1CapDriveTargetPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_TARGET_PC5B1120",
          650000, guardStage1CapDriveMinPc5b1120, 0x7fffffff);
        const guardStage1CapDriveMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MIN_PC5B11DD",
          guardMinPc5b11dd, 0, 0x7fffffff);
        const guardStage1CapDriveMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_MAX_PC5B11DD",
          guardStopMinPc5b11dd - 1, guardStage1CapDriveMinPc5b11dd,
          0x7fffffff);
        const guardStage1CapDrivePcOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_PC_ONLY ||
            "1"));
        const guardStage1CapDriveAllowStage1ReleaseContinue =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_ALLOW_STAGE1_RELEASE_CONTINUE ||
            ""));
        const guardStage1CapDriveStage1ReleaseTargetDrainOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_STAGE1_CAP_DRIVE_STAGE1_RELEASE_TARGET_DRAIN_ONLY ||
            "1"));
        const guardPostTransitionCapDriveEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE ||
            ""));
        const guardPostTransitionCapDriveBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_BUDGET",
            guardStage1CapDriveBudget || guardBudget || 16, 0, 1000000))));
        const guardPostTransitionCapDrivePcOnly =
          !/^(0|false|off|no)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_PC_ONLY ||
            "1"));
        const guardPostTransitionCapDriveMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPostTransitionCapDriveMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MAX_PC5510E0",
          60000, guardPostTransitionCapDriveMinPc5510e0, 0x7fffffff);
        const guardPostTransitionCapDriveMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5B1120",
          240000, 0, 0x7fffffff);
        const guardPostTransitionCapDriveTargetPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_TARGET_PC5B1120",
          guardStage1CapDriveTargetPc5b1120,
          guardPostTransitionCapDriveMinPc5b1120, 0x7fffffff);
        const guardPostTransitionCapDriveMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MIN_PC5B11DD",
          1399, 0, 0x7fffffff);
        const guardPostTransitionCapDriveMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_TRANSITION_CAP_DRIVE_MAX_PC5B11DD",
          2000, guardPostTransitionCapDriveMinPc5b11dd, 0x7fffffff);
        const guardPost873EdgeTraceEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE ||
            ""));
        const guardPost873EdgeTraceRecentMax =
          Math.min(256, Math.max(1, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_RECENT_MAX",
            96, 1, 256))));
        const guardPost873EdgeTraceMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPost873EdgeTraceMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5510E0",
          2000, guardPost873EdgeTraceMinPc5510e0, 0x7fffffff);
        const guardPost873EdgeTraceMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5B1120",
          36000, 0, 0x7fffffff);
        const guardPost873EdgeTraceMaxPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5B1120",
          0, 0, 0x7fffffff);
        const guardPost873EdgeTraceMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MIN_PC5B11DD",
          873, 0, 0x7fffffff);
        const guardPost873EdgeTraceMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_EDGE_TRACE_MAX_PC5B11DD",
          0, 0, 0x7fffffff);
        const guardPost873Pc5b1120ContinueEnabled =
          /^(1|true|on|yes)$/i.test(String(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE ||
            ""));
        const guardPost873Pc5b1120ContinueBudget =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_BUDGET",
            guardBudget || 32, 0, 1000000))));
        const guardPost873Pc5b1120ContinueMaxHits =
          Math.min(1000000, Math.max(0, Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_HITS",
            65536, 0, 1000000))));
        const guardPost873Pc5b1120ContinueMinPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const guardPost873Pc5b1120ContinueMaxPc5510e0 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_PC5510E0",
          2000, guardPost873Pc5b1120ContinueMinPc5510e0, 0x7fffffff);
        const guardPost873Pc5b1120ContinueMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5B1120",
          36000, 0, 0x7fffffff);
        const guardPost873Pc5b1120ContinueTargetPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_TARGET_PC5B1120",
          160000, guardPost873Pc5b1120ContinueMinPc5b1120, 0x7fffffff);
        const guardPost873Pc5b1120ContinueMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MIN_PC5B11DD",
          860, 0, 0x7fffffff);
        const guardPost873Pc5b1120ContinueMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_POST_873_PC5B1120_STREAM_CONTINUE_MAX_PC5B11DD",
          873, guardPost873Pc5b1120ContinueMinPc5b11dd, 0x7fffffff);
        const guardPreLatchProgressMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MIN_PC5B1120",
          30000, 0, 0x7fffffff);
        const guardPreLatchProgressTargetPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_TARGET_PC5B1120",
          guardLatchMinPc5b1120, guardPreLatchProgressMinPc5b1120,
          0x7fffffff);
        const guardPreLatchProgressMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MIN_PC5B11DD",
          800, 0, 0x7fffffff);
        const guardPreLatchProgressMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_PRELATCH_PROGRESS_MAX_PC5B11DD",
          guardLatchMaxPc5b11dd, guardPreLatchProgressMinPc5b11dd,
          0x7fffffff);
        const guardActiveProgressMinPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MIN_PC5B1120",
          240000, 0, 0x7fffffff);
        const guardActiveProgressTargetPc5b1120 = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_TARGET_PC5B1120",
          guardReleaseMinPc5b1120, guardActiveProgressMinPc5b1120,
          0x7fffffff);
        const guardActiveProgressMinPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MIN_PC5B11DD",
          guardMinPc5b11dd, guardMinPc5b11dd, 0x7fffffff);
        const guardActiveProgressMaxPc5b11dd = numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_PC_GUARD_ACTIVE_PROGRESS_MAX_PC5B11DD",
          guardReleaseMaxPc5b11dd, guardActiveProgressMinPc5b11dd,
          0x7fffffff);
        const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
        const exact = wasmTb.postdiffExactProbe || {};
        const pc5510e0 = Number(exact.pc5510e0Enter || 0);
        const pc5b1120 = Number(exact.pc5b1120Enter || 0);
        const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
        const root = phaseRoot.twoStageHandoffPcGuard ||
          (phaseRoot.twoStageHandoffPcGuard = {
            checks: 0,
            hits: 0,
            misses: 0,
            byReason: {},
            byBudget: {},
            byPc: {},
          });
        const pcKey = "0x" + pc.toString(16);
        const note = reason => {
          root.misses++;
          root.lastReason = reason;
          root.byReason[reason] = (root.byReason[reason] || 0) + 1;
        };
        root.checks++;
        root.lastGuestPc = pcKey;
        root.lastHpetDelta = hpetDelta;
        root.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
        root.lastConfig = {
          guardMinPc5b11dd,
          guardMaxPc5b1120,
          guardMaxPc5b11dd,
          guardStopMinPc5b11dd,
          guardLatchMinPc5b1120,
          guardLatchMinPc5b11dd,
          guardLatchMaxPc5b11dd,
          guardBudget,
          guardReleaseWindowEnabled,
          guardReleaseMinPc5b1120,
          guardReleaseMaxPc5b1120,
          guardReleaseMinPc5b11dd,
          guardReleaseMaxPc5b11dd,
          guardReleaseMinPc5510e0,
          guardReleaseMaxPc5510e0,
          guardReleaseWindowStateful,
          guardReleaseStatefulMaxPc5b1120,
          guardReleaseStatefulMinPc5b11dd,
          guardReleaseStatefulMaxPc5b11dd,
          guardProgressCarryEnabled,
          guardProgressCarryBudget,
          guardProgressCarryProgressSensitive,
          guardProgressCarryBurstLimit,
          guardProgressCarryPcOnly,
          guardPostStatefulReleasePulseEnabled,
          guardPostStatefulReleasePulseBudget,
          guardPostStatefulReleasePulseChecks,
          guardPostStatefulReleasePulseMinPc5510e0,
          guardPostStatefulReleasePulseMaxPc5510e0,
          guardPostStatefulReleasePulseMinPc5b1120,
          guardPostStatefulReleasePulseMaxPc5b1120,
          guardPostStatefulReleasePulseMinPc5b11dd,
          guardPostStatefulReleasePulseMaxPc5b11dd,
          guardPostStatefulReleaseDrainEnabled,
          guardPostStatefulReleaseDrainChecks,
          guardPostStatefulReleaseDrainSticky,
          guardPostStatefulReleaseDrainMinPc5510e0,
          guardPostStatefulReleaseDrainMaxPc5510e0,
          guardPostStatefulReleaseDrainMinPc5b1120,
          guardPostStatefulReleaseDrainMaxPc5b1120,
          guardPostStatefulReleaseDrainMinPc5b11dd,
          guardPostStatefulReleaseDrainMaxPc5b11dd,
          guardTargetBasinDrainEnabled,
          guardTargetBasinDrainChecks,
          guardTargetBasinDrainSticky,
          guardTargetBasinDrainReleaseActive,
          guardTargetBasinDrainRearmInWindow,
          guardTargetBasinDrainLatchLockout,
          guardTargetBasinDrainLatchLockoutMs,
          guardTargetBasinDrainMinPc5510e0,
          guardTargetBasinDrainMaxPc5510e0,
          guardTargetBasinDrainMinPc5b1120,
          guardTargetBasinDrainMaxPc5b1120,
          guardTargetBasinDrainMinPc5b11dd,
          guardTargetBasinDrainMaxPc5b11dd,
          guardPc5b11ddPriorityCarryEnabled,
          guardPc5b11ddPriorityBudget,
          guardPc5b11ddPriorityMaxHits,
          guardPc5b11ddPriorityMinPc5510e0,
          guardPc5b11ddPriorityMaxPc5510e0,
          guardPc5b11ddPriorityMinPc5b1120,
          guardPc5b11ddPriorityMaxPc5b1120,
          guardPc5b11ddPriorityMinPc5b11dd,
          guardPc5b11ddPriorityMaxPc5b11dd,
          guardPc5b11ddPriorityRequireActive,
          guardPc5b11ddTransitionAssistEnabled,
          guardPc5b11ddTransitionAssistBudget,
          guardPc5b11ddTransitionAssistMaxHits,
          guardPc5b11ddTransitionAssistMinPc5510e0,
          guardPc5b11ddTransitionAssistMaxPc5510e0,
          guardPc5b11ddTransitionAssistMinPc5b1120,
          guardPc5b11ddTransitionAssistMaxPc5b1120,
          guardPc5b11ddTransitionAssistMinPc5b11dd,
          guardPc5b11ddTransitionAssistMaxPc5b11dd,
          guardPc5b11ddTransitionAssistRequireActive,
          guardPc5b11ddTransitionAssistPcOnly,
          guardPc5b11ddTransitionAssistSuppressStage1CapDrive,
          guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue,
          guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly,
          guardLowBasin873EntryAssistEnabled,
          guardLowBasin873EntryAssistBudget,
          guardLowBasin873EntryAssistMaxHits,
          guardLowBasin873EntryAssistPcOnly,
          guardLowBasin873EntryAssistMinPc5510e0,
          guardLowBasin873EntryAssistMaxPc5510e0,
          guardLowBasin873EntryAssistMinPc5b1120,
          guardLowBasin873EntryAssistMaxPc5b1120,
          guardLowBasin873EntryAssistMinPc5b11dd,
          guardLowBasin873EntryAssistMaxPc5b11dd,
          guardPost1136Pc5b11ddExactAssistEnabled,
          guardPost1136Pc5b11ddExactAssistBudget,
          guardPost1136Pc5b11ddExactAssistMaxHits,
          guardPost1136Pc5b11ddExactAssistMinPc5510e0,
          guardPost1136Pc5b11ddExactAssistMaxPc5510e0,
          guardPost1136Pc5b11ddExactAssistMinPc5b1120,
          guardPost1136Pc5b11ddExactAssistMaxPc5b1120,
          guardPost1136Pc5b11ddExactAssistMinPc5b11dd,
          guardPost1136Pc5b11ddExactAssistMaxPc5b11dd,
          guardPost1136Pc5b11ddExactAssistRequireActive,
          guardPost1136Pc5b1120RouteAssistEnabled,
          guardPost1136Pc5b1120RouteAssistBudget,
          guardPost1136Pc5b1120RouteAssistMaxHits,
          guardPost1136Pc5b1120RouteAssistMinPc5510e0,
          guardPost1136Pc5b1120RouteAssistMaxPc5510e0,
          guardPost1136Pc5b1120RouteAssistMinPc5b1120,
          guardPost1136Pc5b1120RouteAssistMaxPc5b1120,
          guardPost1136Pc5b1120RouteAssistMinPc5b11dd,
          guardPost1136Pc5b1120RouteAssistMaxPc5b11dd,
          guardPost1136Pc5b1120RouteAssistRequireActive,
          guardPost1136Pc5b1120RouteAssistPcOnly,
          handoffStage1MaxSkips,
          guardStage1CapDriveEnabled,
          guardStage1CapDriveBudget,
          guardStage1CapDriveMinSkips,
          guardStage1CapDriveMinPc5b1120,
          guardStage1CapDriveTargetPc5b1120,
          guardStage1CapDriveMinPc5b11dd,
          guardStage1CapDriveMaxPc5b11dd,
          guardStage1CapDrivePcOnly,
          guardStage1CapDriveAllowStage1ReleaseContinue,
          guardStage1CapDriveStage1ReleaseTargetDrainOnly,
          guardPostTransitionCapDriveEnabled,
          guardPostTransitionCapDriveBudget,
          guardPostTransitionCapDrivePcOnly,
          guardPostTransitionCapDriveMinPc5510e0,
          guardPostTransitionCapDriveMaxPc5510e0,
          guardPostTransitionCapDriveMinPc5b1120,
          guardPostTransitionCapDriveTargetPc5b1120,
          guardPostTransitionCapDriveMinPc5b11dd,
          guardPostTransitionCapDriveMaxPc5b11dd,
          guardPost873EdgeTraceEnabled,
          guardPost873EdgeTraceRecentMax,
          guardPost873EdgeTraceMinPc5510e0,
          guardPost873EdgeTraceMaxPc5510e0,
          guardPost873EdgeTraceMinPc5b1120,
          guardPost873EdgeTraceMaxPc5b1120,
          guardPost873EdgeTraceMinPc5b11dd,
          guardPost873EdgeTraceMaxPc5b11dd,
          guardPost873Pc5b1120ContinueEnabled,
          guardPost873Pc5b1120ContinueBudget,
          guardPost873Pc5b1120ContinueMaxHits,
          guardPost873Pc5b1120ContinueMinPc5510e0,
          guardPost873Pc5b1120ContinueMaxPc5510e0,
          guardPost873Pc5b1120ContinueMinPc5b1120,
          guardPost873Pc5b1120ContinueTargetPc5b1120,
          guardPost873Pc5b1120ContinueMinPc5b11dd,
          guardPost873Pc5b1120ContinueMaxPc5b11dd,
          guardPreLatchProgressMinPc5b1120,
          guardPreLatchProgressTargetPc5b1120,
          guardPreLatchProgressMinPc5b11dd,
          guardPreLatchProgressMaxPc5b11dd,
          guardActiveProgressMinPc5b1120,
          guardActiveProgressTargetPc5b1120,
          guardActiveProgressMinPc5b11dd,
          guardActiveProgressMaxPc5b11dd,
        };
        const post873TraceCounterWindow =
          pc5510e0 >= guardPost873EdgeTraceMinPc5510e0 &&
          (!guardPost873EdgeTraceMaxPc5510e0 ||
           pc5510e0 <= guardPost873EdgeTraceMaxPc5510e0) &&
          pc5b1120 >= guardPost873EdgeTraceMinPc5b1120 &&
          (!guardPost873EdgeTraceMaxPc5b1120 ||
           pc5b1120 <= guardPost873EdgeTraceMaxPc5b1120) &&
          pc5b11dd >= guardPost873EdgeTraceMinPc5b11dd &&
          (!guardPost873EdgeTraceMaxPc5b11dd ||
           pc5b11dd <= guardPost873EdgeTraceMaxPc5b11dd);
        if (guardPost873EdgeTraceEnabled) {
          const trace = root.post873EdgeTrace ||
            (root.post873EdgeTrace = {
              checks: 0,
              byPc: {},
              byPcUnique: 0,
              recent: [],
            });
          if (post873TraceCounterWindow && !trace.armed) {
            trace.armed = true;
            trace.armedAt = now;
            trace.armedExact = { pc5510e0, pc5b1120, pc5b11dd };
            trace.armedGuestPc = pcKey;
          }
          if (trace.armed) {
            const selected = stats.selectedPcLoopStats || {};
            const selectedLast = selected.last ? {
              key: selected.last.key,
              guestPc: selected.last.guestPc,
              route: Number(selected.last.route || 0),
              loops: Number(selected.last.loops || 0),
              exact: selected.last.exact || null,
              at: Number(selected.last.at || 0),
            } : null;
            const tracePc5b1120Exact =
              guardPc5b1120 !== null && pc === guardPc5b1120;
            trace.checks++;
            trace.lastAt = now;
            trace.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
            trace.lastGuestPc = pcKey;
            trace.lastSelected = selectedLast;
            if (trace.byPc[pcKey] !== undefined) {
              trace.byPc[pcKey]++;
            } else if (trace.byPcUnique < 256) {
              trace.byPc[pcKey] = 1;
              trace.byPcUnique++;
            } else {
              trace.byPcOverflow = (trace.byPcOverflow || 0) + 1;
              trace.lastOverflowGuestPc = pcKey;
            }
            if (tracePc5b1120Exact) {
              trace.pc5b1120Checks = (trace.pc5b1120Checks || 0) + 1;
              trace.lastPc5b1120At = now;
              trace.lastPc5b1120Exact = { pc5510e0, pc5b1120, pc5b11dd };
            } else {
              trace.nonPc5b1120Checks =
                (trace.nonPc5b1120Checks || 0) + 1;
              if (!trace.firstNonPc5b1120) {
                trace.firstNonPc5b1120 = {
                  at: now,
                  guestPc: pcKey,
                  exact: { pc5510e0, pc5b1120, pc5b11dd },
                  selectedLast,
                  hpetDelta,
                };
              }
              trace.lastNonPc5b1120 = {
                at: now,
                guestPc: pcKey,
                exact: { pc5510e0, pc5b1120, pc5b11dd },
                selectedLast,
                hpetDelta,
              };
            }
            const traceArmedExact = trace.armedExact || {};
            if (pc5b11dd > Number(traceArmedExact.pc5b11dd || 0) &&
                !trace.firstAboveArmedPc5b11dd) {
              trace.firstAboveArmedPc5b11dd = {
                at: now,
                guestPc: pcKey,
                exact: { pc5510e0, pc5b1120, pc5b11dd },
                selectedLast,
                hpetDelta,
              };
            }
            if (!trace.maxExact ||
                pc5b11dd > Number(trace.maxExact.pc5b11dd || 0) ||
                pc5b1120 > Number(trace.maxExact.pc5b1120 || 0)) {
              trace.maxExact = { pc5510e0, pc5b1120, pc5b11dd };
              trace.maxExactAt = now;
              trace.maxExactGuestPc = pcKey;
            }
            const shouldRecordRecent =
              trace.recent.length < guardPost873EdgeTraceRecentMax ||
              trace.lastRecentGuestPc !== pcKey ||
              now - Number(trace.lastRecentAt || 0) >= 250;
            if (shouldRecordRecent) {
              trace.recent.push({
                at: now,
                guestPc: pcKey,
                exact: { pc5510e0, pc5b1120, pc5b11dd },
                selectedLast,
                hpetDelta,
              });
              trace.lastRecentGuestPc = pcKey;
              trace.lastRecentAt = now;
              while (trace.recent.length > guardPost873EdgeTraceRecentMax) {
                trace.recent.shift();
                trace.recentDropped = (trace.recentDropped || 0) + 1;
              }
            }
          }
        }
        const postStatefulReleasePulseInWindow = () =>
          pc5510e0 >= guardPostStatefulReleasePulseMinPc5510e0 &&
          pc5510e0 <= guardPostStatefulReleasePulseMaxPc5510e0 &&
          pc5b1120 >= guardPostStatefulReleasePulseMinPc5b1120 &&
          pc5b1120 <= guardPostStatefulReleasePulseMaxPc5b1120 &&
          pc5b11dd >= guardPostStatefulReleasePulseMinPc5b11dd &&
          pc5b11dd <= guardPostStatefulReleasePulseMaxPc5b11dd;
        const postStatefulReleaseDrainInWindow = () =>
          pc5510e0 >= guardPostStatefulReleaseDrainMinPc5510e0 &&
          pc5510e0 <= guardPostStatefulReleaseDrainMaxPc5510e0 &&
          pc5b1120 >= guardPostStatefulReleaseDrainMinPc5b1120 &&
          pc5b1120 <= guardPostStatefulReleaseDrainMaxPc5b1120 &&
          pc5b11dd >= guardPostStatefulReleaseDrainMinPc5b11dd &&
          pc5b11dd <= guardPostStatefulReleaseDrainMaxPc5b11dd;
        const targetBasinDrainInWindow = () =>
          pc5510e0 >= guardTargetBasinDrainMinPc5510e0 &&
          pc5510e0 <= guardTargetBasinDrainMaxPc5510e0 &&
          pc5b1120 >= guardTargetBasinDrainMinPc5b1120 &&
          pc5b1120 <= guardTargetBasinDrainMaxPc5b1120 &&
          pc5b11dd >= guardTargetBasinDrainMinPc5b11dd &&
          pc5b11dd <= guardTargetBasinDrainMaxPc5b11dd;
        const recordTargetBasinDrainHit = immediate => {
          const budgetKey = "0";
          root.targetBasinDrainHits =
            (root.targetBasinDrainHits || 0) + 1;
          if (immediate) {
            root.targetBasinDrainImmediateHits =
              (root.targetBasinDrainImmediateHits || 0) + 1;
          }
          root.targetBasinDrainLastHitAt = now;
          root.targetBasinDrainLastHitExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.targetBasinDrainLastHitGuestPc = pcKey;
          if (guardTargetBasinDrainReleaseActive) {
            phaseRoot.twoStageHandoffActive = false;
            if (guardTargetBasinDrainLatchLockout &&
                guardTargetBasinDrainLatchLockoutMs > 0) {
              root.targetBasinDrainLatchLockoutUntil =
                now + guardTargetBasinDrainLatchLockoutMs;
              root.targetBasinDrainLatchLockoutMs =
                guardTargetBasinDrainLatchLockoutMs;
              root.targetBasinDrainLatchLockoutArms =
                (root.targetBasinDrainLatchLockoutArms || 0) + 1;
              root.targetBasinDrainLatchLockoutArmedAt = now;
              root.targetBasinDrainLatchLockoutArmedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              root.targetBasinDrainLatchLockoutArmedGuestPc = pcKey;
            }
          }
          phaseRoot.twoStageHandoffStage = "pcguard-target-basin-drain";
          phaseRoot.twoStageHandoffPcGuardTargetBasinDrainAt = now;
          phaseRoot.twoStageHandoffPcGuardTargetBasinDrainExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          phaseRoot.twoStageHandoffPcGuardTargetBasinDrainGuestPc = pcKey;
          root.lastReason = "pcguard-target-basin-drain";
          root.lastBudget = 0;
          root.byReason["pcguard-target-basin-drain"] =
            (root.byReason["pcguard-target-basin-drain"] || 0) + 1;
          root.byBudget[budgetKey] =
            (root.byBudget[budgetKey] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
          return 0;
        };
        const targetBasinDrainWindow = targetBasinDrainInWindow();
        const targetBasinDrainActive =
          guardTargetBasinDrainEnabled &&
          (Number(root.targetBasinDrainUntilCheck || 0) >= root.checks ||
           (guardTargetBasinDrainSticky &&
            !!root.targetBasinDrainStickyActive));
        if (guardTargetBasinDrainEnabled &&
            !guardTargetBasinDrainRearmInWindow &&
            !targetBasinDrainActive &&
            Number(root.targetBasinDrainUntilCheck || 0) > 0 &&
            Number(root.targetBasinDrainUntilCheck || 0) < root.checks) {
          root.targetBasinDrainUntilCheck = 0;
          if (targetBasinDrainWindow) {
            root.targetBasinDrainSuppressUntilExit = true;
            root.targetBasinDrainSuppressArms =
              (root.targetBasinDrainSuppressArms || 0) + 1;
            root.targetBasinDrainSuppressStartAt = now;
            root.targetBasinDrainSuppressStartExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.targetBasinDrainSuppressStartGuestPc = pcKey;
          } else {
            root.targetBasinDrainSuppressUntilExit = false;
          }
        }
        if (root.targetBasinDrainSuppressUntilExit) {
          if (targetBasinDrainWindow) {
            root.targetBasinDrainSuppressedChecks =
              (root.targetBasinDrainSuppressedChecks || 0) + 1;
            root.targetBasinDrainLastSuppressedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.targetBasinDrainLastSuppressedGuestPc = pcKey;
          } else {
            root.targetBasinDrainSuppressUntilExit = false;
            root.targetBasinDrainSuppressExits =
              (root.targetBasinDrainSuppressExits || 0) + 1;
            root.targetBasinDrainSuppressExitAt = now;
            root.targetBasinDrainSuppressExitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.targetBasinDrainSuppressExitGuestPc = pcKey;
          }
        }
        if (targetBasinDrainActive && !root.targetBasinDrainSuppressUntilExit) {
          root.targetBasinDrainChecks =
            (root.targetBasinDrainChecks || 0) + 1;
          root.targetBasinDrainLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.targetBasinDrainLastGuestPc = pcKey;
          if (targetBasinDrainWindow) {
            return recordTargetBasinDrainHit(false);
          }
          root.targetBasinDrainDisarms =
            (root.targetBasinDrainDisarms || 0) + 1;
          root.targetBasinDrainUntilCheck = 0;
          root.targetBasinDrainStickyActive = false;
          root.targetBasinDrainLastExitAt = now;
          root.targetBasinDrainLastExitExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.targetBasinDrainLastExitGuestPc = pcKey;
        }
        if (guardTargetBasinDrainEnabled &&
            !root.targetBasinDrainSuppressUntilExit &&
            targetBasinDrainWindow &&
            (guardTargetBasinDrainChecks > 0 ||
             guardTargetBasinDrainSticky)) {
          root.targetBasinDrainArms =
            (root.targetBasinDrainArms || 0) + 1;
          root.targetBasinDrainUntilCheck =
            root.checks + guardTargetBasinDrainChecks;
          root.targetBasinDrainStickyActive =
            !!guardTargetBasinDrainSticky;
          root.targetBasinDrainArmedAt = now;
          root.targetBasinDrainArmedExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.targetBasinDrainArmedGuestPc = pcKey;
          phaseRoot.twoStageHandoffPcGuardTargetBasinDrainArmedAt = now;
          phaseRoot.twoStageHandoffPcGuardTargetBasinDrainArmedExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          return recordTargetBasinDrainHit(true);
        }
        const postStatefulReleaseDrainActive =
          guardPostStatefulReleaseDrainEnabled &&
          (Number(root.postStatefulReleaseDrainUntilCheck || 0) >= root.checks ||
           (guardPostStatefulReleaseDrainSticky &&
            !!root.postStatefulReleaseDrainStickyActive));
        if (postStatefulReleaseDrainActive) {
          root.postStatefulReleaseDrainChecks =
            (root.postStatefulReleaseDrainChecks || 0) + 1;
          root.postStatefulReleaseDrainLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postStatefulReleaseDrainLastGuestPc = pcKey;
          if (postStatefulReleaseDrainInWindow()) {
            const budgetKey = "0";
            root.postStatefulReleaseDrainHits =
              (root.postStatefulReleaseDrainHits || 0) + 1;
            root.postStatefulReleaseDrainLastHitAt = now;
            root.postStatefulReleaseDrainLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.postStatefulReleaseDrainLastHitGuestPc = pcKey;
            root.lastReason = "pcguard-post-stateful-release-drain";
            root.lastBudget = 0;
            root.byReason["pcguard-post-stateful-release-drain"] =
              (root.byReason["pcguard-post-stateful-release-drain"] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            return 0;
          }
          root.postStatefulReleaseDrainDisarms =
            (root.postStatefulReleaseDrainDisarms || 0) + 1;
          root.postStatefulReleaseDrainUntilCheck = 0;
          root.postStatefulReleaseDrainStickyActive = false;
          root.postStatefulReleaseDrainLastExitAt = now;
          root.postStatefulReleaseDrainLastExitExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postStatefulReleaseDrainLastExitGuestPc = pcKey;
        }
        const postStatefulReleasePulseActive =
          guardPostStatefulReleasePulseEnabled &&
          guardPostStatefulReleasePulseBudget > 0 &&
          Number(root.postStatefulReleasePulseUntilCheck || 0) >= root.checks;
        if (postStatefulReleasePulseActive) {
          root.postStatefulReleasePulseChecks =
            (root.postStatefulReleasePulseChecks || 0) + 1;
          root.postStatefulReleasePulseLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postStatefulReleasePulseLastGuestPc = pcKey;
          if (postStatefulReleasePulseInWindow()) {
            const budgetKey =
              String(guardPostStatefulReleasePulseBudget >>> 0);
            root.postStatefulReleasePulseHits =
              (root.postStatefulReleasePulseHits || 0) + 1;
            root.postStatefulReleasePulseLastHitAt = now;
            root.postStatefulReleasePulseLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.postStatefulReleasePulseLastHitGuestPc = pcKey;
            root.lastReason = "pcguard-post-stateful-release-pulse";
            root.lastBudget = guardPostStatefulReleasePulseBudget >>> 0;
            root.byReason["pcguard-post-stateful-release-pulse"] =
              (root.byReason["pcguard-post-stateful-release-pulse"] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            return guardPostStatefulReleasePulseBudget >>> 0;
          }
          root.postStatefulReleasePulseDisarms =
            (root.postStatefulReleasePulseDisarms || 0) + 1;
          root.postStatefulReleasePulseUntilCheck = 0;
          root.postStatefulReleasePulseLastExitAt = now;
          root.postStatefulReleasePulseLastExitExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postStatefulReleasePulseLastExitGuestPc = pcKey;
        }
        const targetBasinLatchLockoutActive =
          guardTargetBasinDrainLatchLockout &&
          Number(root.targetBasinDrainLatchLockoutUntil || 0) > now;
        const canLatchByCounters =
          pcGuardLatchEnabled &&
          !phaseRoot.twoStageHandoffActive &&
          guardPc5b1120 !== null &&
          pc === guardPc5b1120 &&
          pc5b1120 >= guardLatchMinPc5b1120 &&
          pc5b11dd >= guardLatchMinPc5b11dd &&
          pc5b11dd <= guardLatchMaxPc5b11dd;
        if (targetBasinLatchLockoutActive && canLatchByCounters) {
          root.targetBasinDrainLatchLockoutBlocks =
            (root.targetBasinDrainLatchLockoutBlocks || 0) + 1;
          root.targetBasinDrainLatchLockoutLastBlockedAt = now;
          root.targetBasinDrainLatchLockoutLastBlockedExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.targetBasinDrainLatchLockoutLastBlockedGuestPc = pcKey;
          root.targetBasinDrainLatchLockoutLastBlockedReason =
            "pcguard-latch";
        }
        const canLatch = canLatchByCounters && !targetBasinLatchLockoutActive;
        if (canLatch) {
          phaseRoot.twoStageHandoffActive = true;
          phaseRoot.twoStageHandoffStage = "pcguard-release";
          phaseRoot.twoStageHandoffAt = now;
          phaseRoot.twoStageHandoffExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          phaseRoot.twoStageHandoffReturns =
            Number(phaseRoot.returns || 0);
          phaseRoot.twoStageHandoffPcGuardLatchHits =
            (phaseRoot.twoStageHandoffPcGuardLatchHits || 0) + 1;
          root.latchHits = (root.latchHits || 0) + 1;
          root.lastLatchAt = now;
          root.lastLatchExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.lastReason = "pc5b1120-latch";
          root.byReason["pc5b1120-latch"] =
            (root.byReason["pc5b1120-latch"] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
        }
        let reason = "";
        if (guardPc5b1120 !== null && pc === guardPc5b1120) {
          if (pc5b11dd < guardMinPc5b11dd) {
            reason = "pc5b11dd-min";
          } else if (pc5b11dd < guardStopMinPc5b11dd) {
            reason = phaseRoot.twoStageHandoffActive
              ? "pc5b1120-handoff-open"
              : "pc5b1120-open";
          } else if (guardMaxPc5b1120 && pc5b1120 >= guardMaxPc5b1120) {
            reason = "pc5b1120-guard";
          } else {
            reason = "pc5b1120-below-guard";
          }
        } else if (guardPc5b11dd !== null && pc === guardPc5b11dd) {
          if (pc5b11dd >= guardMaxPc5b11dd) {
            reason = "pc5b11dd-guard";
          } else {
            reason = "pc5b11dd-open";
          }
        } else {
          reason = "pc-miss";
        }
        const inReleaseCounterWindow =
          pc5b1120 >= guardReleaseMinPc5b1120 &&
          pc5b1120 <= guardReleaseMaxPc5b1120 &&
          pc5b11dd >= guardReleaseMinPc5b11dd &&
          pc5b11dd <= guardReleaseMaxPc5b11dd;
        const inReleasePc5510e0Window =
          pc5510e0 >= guardReleaseMinPc5510e0 &&
          (!guardReleaseMaxPc5510e0 ||
           pc5510e0 <= guardReleaseMaxPc5510e0);
        const stage1ReleaseContinueForTransitionAssist =
          phaseRoot.twoStageHandoffStage1ReleaseContinue || null;
        const transitionAssistStage1ReleaseAllowed =
          guardPc5b11ddTransitionAssistAllowStage1ReleaseContinue &&
          !!stage1ReleaseContinueForTransitionAssist &&
          !!stage1ReleaseContinueForTransitionAssist.active &&
          (!guardPc5b11ddTransitionAssistStage1ReleaseTargetDrainOnly ||
           !!stage1ReleaseContinueForTransitionAssist.lastTargetDrainActive ||
           !!stage1ReleaseContinueForTransitionAssist.targetDrainLatched);
        const post1136Pc5b11ddExactAssistPcExact =
          guardPc5b11dd !== null && pc === guardPc5b11dd;
        const post1136Pc5b11ddExactAssistReleaseObserved =
          phaseRoot.twoStageHandoffStage ===
            "stage1-release-continue-1136-release" ||
          !!phaseRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout;
        const post1136Pc5b11ddExactAssistActiveAllowed =
          !guardPost1136Pc5b11ddExactAssistRequireActive ||
          !!phaseRoot.twoStageHandoffActive;
        if (guardPost1136Pc5b11ddExactAssistEnabled &&
            guardPost1136Pc5b11ddExactAssistBudget > 0) {
          root.post1136Pc5b11ddExactAssistChecks =
            (root.post1136Pc5b11ddExactAssistChecks || 0) + 1;
          root.post1136Pc5b11ddExactAssistLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.post1136Pc5b11ddExactAssistLastGuestPc = pcKey;
          root.post1136Pc5b11ddExactAssistLastReleaseObserved =
            post1136Pc5b11ddExactAssistReleaseObserved;
          root.post1136Pc5b11ddExactAssistLastActiveAllowed =
            post1136Pc5b11ddExactAssistActiveAllowed;
          if (post1136Pc5b11ddExactAssistPcExact) {
            root.post1136Pc5b11ddExactAssistExactSeen =
              (root.post1136Pc5b11ddExactAssistExactSeen || 0) + 1;
            root.post1136Pc5b11ddExactAssistLastExactSeenAt = now;
            root.post1136Pc5b11ddExactAssistLastExactSeenExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            if (post1136Pc5b11ddExactAssistReleaseObserved) {
              root.post1136Pc5b11ddExactAssistPostReleaseExactSeen =
                (root.post1136Pc5b11ddExactAssistPostReleaseExactSeen || 0) + 1;
              root.post1136Pc5b11ddExactAssistLastPostReleaseExact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
            if (pc5b11dd > 1136 &&
                !root.post1136Pc5b11ddExactAssistFirstAbove1136Exact) {
              root.post1136Pc5b11ddExactAssistFirstAbove1136At = now;
              root.post1136Pc5b11ddExactAssistFirstAbove1136Exact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
            if (pc5b11dd >= 1399 &&
                !root.post1136Pc5b11ddExactAssistFirstGe1399Exact) {
              root.post1136Pc5b11ddExactAssistFirstGe1399At = now;
              root.post1136Pc5b11ddExactAssistFirstGe1399Exact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
          }
          const post1136Pc5b11ddExactAssistWindow =
            pc5510e0 >= guardPost1136Pc5b11ddExactAssistMinPc5510e0 &&
            (!guardPost1136Pc5b11ddExactAssistMaxPc5510e0 ||
             pc5510e0 <= guardPost1136Pc5b11ddExactAssistMaxPc5510e0) &&
            pc5b1120 >= guardPost1136Pc5b11ddExactAssistMinPc5b1120 &&
            (!guardPost1136Pc5b11ddExactAssistMaxPc5b1120 ||
             pc5b1120 <= guardPost1136Pc5b11ddExactAssistMaxPc5b1120) &&
            pc5b11dd >= guardPost1136Pc5b11ddExactAssistMinPc5b11dd &&
            (!guardPost1136Pc5b11ddExactAssistMaxPc5b11dd ||
             pc5b11dd <= guardPost1136Pc5b11ddExactAssistMaxPc5b11dd);
          const post1136Pc5b11ddExactAssistHitLimitOpen =
            !guardPost1136Pc5b11ddExactAssistMaxHits ||
            Number(root.post1136Pc5b11ddExactAssistHits || 0) <
              guardPost1136Pc5b11ddExactAssistMaxHits;
          root.post1136Pc5b11ddExactAssistLastWindow =
            post1136Pc5b11ddExactAssistWindow;
          if (post1136Pc5b11ddExactAssistPcExact &&
              post1136Pc5b11ddExactAssistReleaseObserved &&
              post1136Pc5b11ddExactAssistActiveAllowed &&
              post1136Pc5b11ddExactAssistWindow &&
              post1136Pc5b11ddExactAssistHitLimitOpen) {
            const assistReason =
              "pcguard-post-1136-pc5b11dd-exact-assist";
            const budgetKey =
              String(guardPost1136Pc5b11ddExactAssistBudget >>> 0);
            root.post1136Pc5b11ddExactAssistHits =
              (root.post1136Pc5b11ddExactAssistHits || 0) + 1;
            root.post1136Pc5b11ddExactAssistLastHitAt = now;
            root.post1136Pc5b11ddExactAssistLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b11ddExactAssistLastHitGuestPc = pcKey;
            root.lastReason = assistReason;
            root.lastBudget = guardPost1136Pc5b11ddExactAssistBudget >>> 0;
            root.byReason[assistReason] =
              (root.byReason[assistReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffStage =
              "post-1136-pc5b11dd-exact-assist";
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistAt =
              now;
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b11ddExactAssistGuestPc =
              pcKey;
            return guardPost1136Pc5b11ddExactAssistBudget >>> 0;
          }
          if (post1136Pc5b11ddExactAssistPcExact ||
              post1136Pc5b11ddExactAssistReleaseObserved) {
            let blockedReason = "max-hits";
            if (!post1136Pc5b11ddExactAssistPcExact) {
              blockedReason = "pc-miss";
            } else if (!post1136Pc5b11ddExactAssistReleaseObserved) {
              blockedReason = "pre-release";
            } else if (!post1136Pc5b11ddExactAssistActiveAllowed) {
              blockedReason = "inactive";
            } else if (pc5510e0 <
                       guardPost1136Pc5b11ddExactAssistMinPc5510e0) {
              blockedReason = "pc5510e0-min";
            } else if (guardPost1136Pc5b11ddExactAssistMaxPc5510e0 &&
                       pc5510e0 >
                       guardPost1136Pc5b11ddExactAssistMaxPc5510e0) {
              blockedReason = "pc5510e0-max";
            } else if (pc5b1120 <
                       guardPost1136Pc5b11ddExactAssistMinPc5b1120) {
              blockedReason = "pc5b1120-min";
            } else if (guardPost1136Pc5b11ddExactAssistMaxPc5b1120 &&
                       pc5b1120 >
                       guardPost1136Pc5b11ddExactAssistMaxPc5b1120) {
              blockedReason = "pc5b1120-max";
            } else if (pc5b11dd <
                       guardPost1136Pc5b11ddExactAssistMinPc5b11dd) {
              blockedReason = "pc5b11dd-min";
            } else if (guardPost1136Pc5b11ddExactAssistMaxPc5b11dd &&
                       pc5b11dd >
                       guardPost1136Pc5b11ddExactAssistMaxPc5b11dd) {
              blockedReason = "pc5b11dd-max";
            }
            root.post1136Pc5b11ddExactAssistBlocked =
              (root.post1136Pc5b11ddExactAssistBlocked || 0) + 1;
            root.post1136Pc5b11ddExactAssistLastBlockedAt = now;
            root.post1136Pc5b11ddExactAssistLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b11ddExactAssistLastBlockedGuestPc = pcKey;
            root.post1136Pc5b11ddExactAssistLastBlockedReason =
              blockedReason;
            const byBlocked =
              root.post1136Pc5b11ddExactAssistBlockedByReason ||
              (root.post1136Pc5b11ddExactAssistBlockedByReason = {});
            byBlocked[blockedReason] =
              (byBlocked[blockedReason] || 0) + 1;
          }
        }
        if (guardPost1136Pc5b1120RouteAssistEnabled) {
          const routeAssistPcExact =
            guardPc5b1120 !== null && pc === guardPc5b1120;
          const routeAssistPcAllowed =
            !guardPost1136Pc5b1120RouteAssistPcOnly ||
            routeAssistPcExact;
          const routeAssistReleaseObserved =
            post1136Pc5b11ddExactAssistReleaseObserved;
          const routeAssistActiveAllowed =
            !guardPost1136Pc5b1120RouteAssistRequireActive ||
            !!phaseRoot.twoStageHandoffActive;
          const routeAssistWindow =
            pc5510e0 >= guardPost1136Pc5b1120RouteAssistMinPc5510e0 &&
            (!guardPost1136Pc5b1120RouteAssistMaxPc5510e0 ||
             pc5510e0 <= guardPost1136Pc5b1120RouteAssistMaxPc5510e0) &&
            pc5b1120 >= guardPost1136Pc5b1120RouteAssistMinPc5b1120 &&
            (!guardPost1136Pc5b1120RouteAssistMaxPc5b1120 ||
             pc5b1120 <= guardPost1136Pc5b1120RouteAssistMaxPc5b1120) &&
            pc5b11dd >= guardPost1136Pc5b1120RouteAssistMinPc5b11dd &&
            (!guardPost1136Pc5b1120RouteAssistMaxPc5b11dd ||
             pc5b11dd <= guardPost1136Pc5b1120RouteAssistMaxPc5b11dd);
          const routeAssistHitLimitOpen =
            !guardPost1136Pc5b1120RouteAssistMaxHits ||
            Number(root.post1136Pc5b1120RouteAssistHits || 0) <
              guardPost1136Pc5b1120RouteAssistMaxHits;
          root.post1136Pc5b1120RouteAssistChecks =
            (root.post1136Pc5b1120RouteAssistChecks || 0) + 1;
          root.post1136Pc5b1120RouteAssistLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.post1136Pc5b1120RouteAssistLastGuestPc = pcKey;
          root.post1136Pc5b1120RouteAssistLastPcAllowed =
            routeAssistPcAllowed;
          root.post1136Pc5b1120RouteAssistLastReleaseObserved =
            routeAssistReleaseObserved;
          root.post1136Pc5b1120RouteAssistLastActiveAllowed =
            routeAssistActiveAllowed;
          root.post1136Pc5b1120RouteAssistLastWindow =
            routeAssistWindow;
          if (routeAssistPcExact) {
            root.post1136Pc5b1120RouteAssistPc5b1120Seen =
              (root.post1136Pc5b1120RouteAssistPc5b1120Seen || 0) + 1;
            root.post1136Pc5b1120RouteAssistLastPc5b1120SeenAt = now;
            root.post1136Pc5b1120RouteAssistLastPc5b1120SeenExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            if (routeAssistReleaseObserved) {
              root.post1136Pc5b1120RouteAssistPostReleasePc5b1120Seen =
                (root.post1136Pc5b1120RouteAssistPostReleasePc5b1120Seen || 0) + 1;
              root.post1136Pc5b1120RouteAssistLastPostReleasePc5b1120Exact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
          }
          if (pc5b11dd > 1136 &&
              !root.post1136Pc5b1120RouteAssistFirstAbove1136Exact) {
            root.post1136Pc5b1120RouteAssistFirstAbove1136At = now;
            root.post1136Pc5b1120RouteAssistFirstAbove1136Exact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b1120RouteAssistFirstAbove1136GuestPc = pcKey;
          }
          if (pc5b11dd >= 1399 &&
              !root.post1136Pc5b1120RouteAssistFirstGe1399Exact) {
            root.post1136Pc5b1120RouteAssistFirstGe1399At = now;
            root.post1136Pc5b1120RouteAssistFirstGe1399Exact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b1120RouteAssistFirstGe1399GuestPc = pcKey;
          }
          if (routeAssistPcAllowed &&
              routeAssistReleaseObserved &&
              routeAssistActiveAllowed &&
              routeAssistWindow &&
              routeAssistHitLimitOpen &&
              guardPost1136Pc5b1120RouteAssistBudget > 0) {
            const assistReason =
              routeAssistPcExact
              ? "pcguard-post-1136-pc5b1120-route-assist"
              : "pcguard-post-1136-pc5b1120-route-assist-pc-any";
            const budgetKey =
              String(guardPost1136Pc5b1120RouteAssistBudget >>> 0);
            root.post1136Pc5b1120RouteAssistHits =
              (root.post1136Pc5b1120RouteAssistHits || 0) + 1;
            root.post1136Pc5b1120RouteAssistLastHitAt = now;
            root.post1136Pc5b1120RouteAssistLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b1120RouteAssistLastHitGuestPc = pcKey;
            root.lastReason = assistReason;
            root.lastBudget = guardPost1136Pc5b1120RouteAssistBudget >>> 0;
            root.byReason[assistReason] =
              (root.byReason[assistReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffStage =
              "post-1136-pc5b1120-route-assist";
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistAt =
              now;
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardPost1136Pc5b1120RouteAssistGuestPc =
              pcKey;
            return guardPost1136Pc5b1120RouteAssistBudget >>> 0;
          }
          if (routeAssistPcExact || (routeAssistReleaseObserved && routeAssistWindow)) {
            let blockedReason = "max-hits";
            if (!routeAssistPcAllowed) {
              blockedReason = "pc-miss";
            } else if (!routeAssistReleaseObserved) {
              blockedReason = "pre-release";
            } else if (!routeAssistActiveAllowed) {
              blockedReason = "inactive";
            } else if (pc5510e0 <
                       guardPost1136Pc5b1120RouteAssistMinPc5510e0) {
              blockedReason = "pc5510e0-min";
            } else if (guardPost1136Pc5b1120RouteAssistMaxPc5510e0 &&
                       pc5510e0 >
                       guardPost1136Pc5b1120RouteAssistMaxPc5510e0) {
              blockedReason = "pc5510e0-max";
            } else if (pc5b1120 <
                       guardPost1136Pc5b1120RouteAssistMinPc5b1120) {
              blockedReason = "pc5b1120-min";
            } else if (guardPost1136Pc5b1120RouteAssistMaxPc5b1120 &&
                       pc5b1120 >
                       guardPost1136Pc5b1120RouteAssistMaxPc5b1120) {
              blockedReason = "pc5b1120-max";
            } else if (pc5b11dd <
                       guardPost1136Pc5b1120RouteAssistMinPc5b11dd) {
              blockedReason = "pc5b11dd-min";
            } else if (guardPost1136Pc5b1120RouteAssistMaxPc5b11dd &&
                       pc5b11dd >
                       guardPost1136Pc5b1120RouteAssistMaxPc5b11dd) {
              blockedReason = "pc5b11dd-max";
            } else if (guardPost1136Pc5b1120RouteAssistBudget <= 0) {
              blockedReason = "budget-zero";
            }
            root.post1136Pc5b1120RouteAssistBlocked =
              (root.post1136Pc5b1120RouteAssistBlocked || 0) + 1;
            root.post1136Pc5b1120RouteAssistLastBlockedAt = now;
            root.post1136Pc5b1120RouteAssistLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post1136Pc5b1120RouteAssistLastBlockedGuestPc = pcKey;
            root.post1136Pc5b1120RouteAssistLastBlockedReason =
              blockedReason;
            const routeAssistBlockedByReason =
              root.post1136Pc5b1120RouteAssistBlockedByReason ||
              (root.post1136Pc5b1120RouteAssistBlockedByReason = {});
            routeAssistBlockedByReason[blockedReason] =
              (routeAssistBlockedByReason[blockedReason] || 0) + 1;
          }
        }
        if (guardPc5b11ddTransitionAssistEnabled &&
            guardPc5b11ddTransitionAssistBudget > 0) {
          root.pc5b11ddTransitionAssistChecks =
            (root.pc5b11ddTransitionAssistChecks || 0) + 1;
          root.pc5b11ddTransitionAssistLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.pc5b11ddTransitionAssistLastGuestPc = pcKey;
          const transitionAssistPcExact =
            guardPc5b11dd !== null && pc === guardPc5b11dd;
          const transitionAssistPcAllowed =
            !guardPc5b11ddTransitionAssistPcOnly ||
            transitionAssistPcExact;
          const transitionAssistActiveAllowed =
            !guardPc5b11ddTransitionAssistRequireActive ||
            phaseRoot.twoStageHandoffActive ||
            transitionAssistStage1ReleaseAllowed;
          const transitionAssistWindow =
            pc5510e0 >= guardPc5b11ddTransitionAssistMinPc5510e0 &&
            (!guardPc5b11ddTransitionAssistMaxPc5510e0 ||
             pc5510e0 <= guardPc5b11ddTransitionAssistMaxPc5510e0) &&
            pc5b1120 >= guardPc5b11ddTransitionAssistMinPc5b1120 &&
            (!guardPc5b11ddTransitionAssistMaxPc5b1120 ||
             pc5b1120 <= guardPc5b11ddTransitionAssistMaxPc5b1120) &&
            pc5b11dd >= guardPc5b11ddTransitionAssistMinPc5b11dd &&
            (!guardPc5b11ddTransitionAssistMaxPc5b11dd ||
             pc5b11dd <= guardPc5b11ddTransitionAssistMaxPc5b11dd);
          const transitionAssistHitLimitOpen =
            !guardPc5b11ddTransitionAssistMaxHits ||
            Number(root.pc5b11ddTransitionAssistHits || 0) <
              guardPc5b11ddTransitionAssistMaxHits;
          root.pc5b11ddTransitionAssistLastWindow =
            transitionAssistWindow;
          root.pc5b11ddTransitionAssistLastActiveAllowed =
            transitionAssistActiveAllowed;
          root.pc5b11ddTransitionAssistLastStage1ReleaseAllowed =
            transitionAssistStage1ReleaseAllowed;
          if (transitionAssistStage1ReleaseAllowed) {
            root.pc5b11ddTransitionAssistStage1ReleaseAllows =
              (root.pc5b11ddTransitionAssistStage1ReleaseAllows || 0) + 1;
            root.pc5b11ddTransitionAssistStage1ReleaseLastExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddTransitionAssistStage1ReleaseLastGuestPc = pcKey;
          }
          if (pc5b11dd >
              guardPc5b11ddTransitionAssistMaxPc5b11dd &&
              !root.pc5b11ddTransitionAssistFirstAboveWindowExact) {
            root.pc5b11ddTransitionAssistFirstAboveWindowAt = now;
            root.pc5b11ddTransitionAssistFirstAboveWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddTransitionAssistFirstAboveWindowGuestPc = pcKey;
          }
          if (transitionAssistPcAllowed &&
              transitionAssistActiveAllowed &&
              transitionAssistWindow &&
              transitionAssistHitLimitOpen) {
            const assistReason =
              transitionAssistStage1ReleaseAllowed &&
              !phaseRoot.twoStageHandoffActive
              ? (transitionAssistPcExact
                 ? "pcguard-5b11dd-transition-assist-stage1-release"
                 : "pcguard-5b11dd-transition-assist-stage1-release-pc-any")
              : (transitionAssistPcExact
                 ? "pcguard-5b11dd-transition-assist"
                 : "pcguard-5b11dd-transition-assist-pc-any");
            const budgetKey =
              String(guardPc5b11ddTransitionAssistBudget >>> 0);
            root.pc5b11ddTransitionAssistHits =
              (root.pc5b11ddTransitionAssistHits || 0) + 1;
            root.pc5b11ddTransitionAssistLastHitAt = now;
            root.pc5b11ddTransitionAssistLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddTransitionAssistLastHitGuestPc = pcKey;
            root.lastReason = assistReason;
            root.lastBudget = guardPc5b11ddTransitionAssistBudget >>> 0;
            root.byReason[assistReason] =
              (root.byReason[assistReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistAt = now;
            phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuard5b11ddTransitionAssistGuestPc =
              pcKey;
            return guardPc5b11ddTransitionAssistBudget >>> 0;
          }
          if (transitionAssistPcExact || transitionAssistWindow) {
            let blockedReason = "max-hits";
            if (!transitionAssistPcAllowed) {
              blockedReason = "pc-miss";
            } else if (!transitionAssistActiveAllowed) {
              blockedReason = "inactive";
            } else if (pc5510e0 <
                       guardPc5b11ddTransitionAssistMinPc5510e0) {
              blockedReason = "pc5510e0-min";
            } else if (guardPc5b11ddTransitionAssistMaxPc5510e0 &&
                       pc5510e0 >
                       guardPc5b11ddTransitionAssistMaxPc5510e0) {
              blockedReason = "pc5510e0-max";
            } else if (pc5b1120 <
                       guardPc5b11ddTransitionAssistMinPc5b1120) {
              blockedReason = "pc5b1120-min";
            } else if (guardPc5b11ddTransitionAssistMaxPc5b1120 &&
                       pc5b1120 >
                       guardPc5b11ddTransitionAssistMaxPc5b1120) {
              blockedReason = "pc5b1120-max";
            } else if (pc5b11dd <
                       guardPc5b11ddTransitionAssistMinPc5b11dd) {
              blockedReason = "pc5b11dd-min";
            } else if (guardPc5b11ddTransitionAssistMaxPc5b11dd &&
                       pc5b11dd >
                       guardPc5b11ddTransitionAssistMaxPc5b11dd) {
              blockedReason = "pc5b11dd-max";
            }
            root.pc5b11ddTransitionAssistBlocked =
              (root.pc5b11ddTransitionAssistBlocked || 0) + 1;
            root.pc5b11ddTransitionAssistLastBlockedAt = now;
            root.pc5b11ddTransitionAssistLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddTransitionAssistLastBlockedGuestPc = pcKey;
            root.pc5b11ddTransitionAssistLastBlockedReason = blockedReason;
            const byBlocked = root.pc5b11ddTransitionAssistBlockedByReason ||
              (root.pc5b11ddTransitionAssistBlockedByReason = {});
            byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1;
          }
        }
        if (guardPost873Pc5b1120ContinueEnabled &&
            guardPost873Pc5b1120ContinueBudget > 0) {
          const continuePcExact =
            guardPc5b1120 !== null && pc === guardPc5b1120;
          const continueWindow =
            pc5510e0 >= guardPost873Pc5b1120ContinueMinPc5510e0 &&
            (!guardPost873Pc5b1120ContinueMaxPc5510e0 ||
             pc5510e0 <= guardPost873Pc5b1120ContinueMaxPc5510e0) &&
            pc5b1120 >= guardPost873Pc5b1120ContinueMinPc5b1120 &&
            pc5b1120 < guardPost873Pc5b1120ContinueTargetPc5b1120 &&
            pc5b11dd >= guardPost873Pc5b1120ContinueMinPc5b11dd &&
            pc5b11dd <= guardPost873Pc5b1120ContinueMaxPc5b11dd;
          const continueHitLimitOpen =
            !guardPost873Pc5b1120ContinueMaxHits ||
            Number(root.post873Pc5b1120ContinueHits || 0) <
              guardPost873Pc5b1120ContinueMaxHits;
          root.post873Pc5b1120ContinueChecks =
            (root.post873Pc5b1120ContinueChecks || 0) + 1;
          root.post873Pc5b1120ContinueLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.post873Pc5b1120ContinueLastGuestPc = pcKey;
          root.post873Pc5b1120ContinueLastWindow = continueWindow;
          root.post873Pc5b1120ContinueLastPcExact = continuePcExact;
          if (continuePcExact) {
            root.post873Pc5b1120ContinuePc5b1120Seen =
              (root.post873Pc5b1120ContinuePc5b1120Seen || 0) + 1;
            root.post873Pc5b1120ContinueLastPc5b1120SeenAt = now;
            root.post873Pc5b1120ContinueLastPc5b1120SeenExact =
              { pc5510e0, pc5b1120, pc5b11dd };
          }
          if (pc5b11dd > guardPost873Pc5b1120ContinueMaxPc5b11dd &&
              !root.post873Pc5b1120ContinueFirstAboveWindowExact) {
            root.post873Pc5b1120ContinueFirstAboveWindowAt = now;
            root.post873Pc5b1120ContinueFirstAboveWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post873Pc5b1120ContinueFirstAboveWindowGuestPc = pcKey;
          }
          if (continuePcExact && continueWindow && continueHitLimitOpen) {
            const continueReason = "pcguard-post-873-pc5b1120-continue";
            const budgetKey =
              String(guardPost873Pc5b1120ContinueBudget >>> 0);
            root.post873Pc5b1120ContinueHits =
              (root.post873Pc5b1120ContinueHits || 0) + 1;
            root.post873Pc5b1120ContinueLastHitAt = now;
            root.post873Pc5b1120ContinueLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post873Pc5b1120ContinueLastHitGuestPc = pcKey;
            root.lastReason = continueReason;
            root.lastBudget = guardPost873Pc5b1120ContinueBudget >>> 0;
            root.byReason[continueReason] =
              (root.byReason[continueReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueAt = now;
            phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardPost873Pc5b1120ContinueGuestPc =
              pcKey;
            return guardPost873Pc5b1120ContinueBudget >>> 0;
          }
          if (continuePcExact || continueWindow) {
            let blockedReason = "max-hits";
            if (!continuePcExact) {
              blockedReason = "pc-miss";
            } else if (pc5510e0 <
                       guardPost873Pc5b1120ContinueMinPc5510e0) {
              blockedReason = "pc5510e0-min";
            } else if (guardPost873Pc5b1120ContinueMaxPc5510e0 &&
                       pc5510e0 >
                       guardPost873Pc5b1120ContinueMaxPc5510e0) {
              blockedReason = "pc5510e0-max";
            } else if (pc5b1120 <
                       guardPost873Pc5b1120ContinueMinPc5b1120) {
              blockedReason = "pc5b1120-min";
            } else if (pc5b1120 >=
                       guardPost873Pc5b1120ContinueTargetPc5b1120) {
              blockedReason = "target";
            } else if (pc5b11dd <
                       guardPost873Pc5b1120ContinueMinPc5b11dd) {
              blockedReason = "pc5b11dd-min";
            } else if (pc5b11dd >
                       guardPost873Pc5b1120ContinueMaxPc5b11dd) {
              blockedReason = "pc5b11dd-max";
            }
            root.post873Pc5b1120ContinueBlocked =
              (root.post873Pc5b1120ContinueBlocked || 0) + 1;
            root.post873Pc5b1120ContinueLastBlockedAt = now;
            root.post873Pc5b1120ContinueLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.post873Pc5b1120ContinueLastBlockedGuestPc = pcKey;
            root.post873Pc5b1120ContinueLastBlockedReason =
              blockedReason;
            const byBlocked =
              root.post873Pc5b1120ContinueBlockedByReason ||
              (root.post873Pc5b1120ContinueBlockedByReason = {});
            byBlocked[blockedReason] =
              (byBlocked[blockedReason] || 0) + 1;
          }
        }
        if (guardLowBasin873EntryAssistEnabled &&
            guardLowBasin873EntryAssistBudget > 0) {
          root.lowBasin873EntryAssistChecks =
            (root.lowBasin873EntryAssistChecks || 0) + 1;
          root.lowBasin873EntryAssistLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.lowBasin873EntryAssistLastGuestPc = pcKey;
          const lowBasinWindow =
            pc5510e0 >= guardLowBasin873EntryAssistMinPc5510e0 &&
            (!guardLowBasin873EntryAssistMaxPc5510e0 ||
             pc5510e0 <= guardLowBasin873EntryAssistMaxPc5510e0) &&
            pc5b1120 >= guardLowBasin873EntryAssistMinPc5b1120 &&
            pc5b1120 <= guardLowBasin873EntryAssistMaxPc5b1120 &&
            pc5b11dd >= guardLowBasin873EntryAssistMinPc5b11dd &&
            pc5b11dd <= guardLowBasin873EntryAssistMaxPc5b11dd;
          const lowBasinPcExact =
            guardLowBasin873EntryAssistPc !== null &&
            pc === guardLowBasin873EntryAssistPc;
          const lowBasinPcAllowed =
            !guardLowBasin873EntryAssistPcOnly ||
            lowBasinPcExact ||
            (guardPc5b1120 !== null && pc === guardPc5b1120) ||
            (guardPc5b11dd !== null && pc === guardPc5b11dd);
          const lowBasinHitLimitOpen =
            !guardLowBasin873EntryAssistMaxHits ||
            Number(root.lowBasin873EntryAssistHits || 0) <
              guardLowBasin873EntryAssistMaxHits;
          root.lowBasin873EntryAssistLastWindow = lowBasinWindow;
          root.lowBasin873EntryAssistLastPcAllowed = lowBasinPcAllowed;
          root.lowBasin873EntryAssistLastPcExact = lowBasinPcExact;
          if (lowBasinWindow) {
            root.lowBasin873EntryAssistWindowHits =
              (root.lowBasin873EntryAssistWindowHits || 0) + 1;
            root.lowBasin873EntryAssistLastWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.lowBasin873EntryAssistLastWindowGuestPc = pcKey;
            const byLowBasinPc = root.lowBasin873EntryAssistWindowByPc ||
              (root.lowBasin873EntryAssistWindowByPc = {});
            byLowBasinPc[pcKey] = (byLowBasinPc[pcKey] || 0) + 1;
            if (!root.lowBasin873EntryAssistFirstWindowExact) {
              root.lowBasin873EntryAssistFirstWindowAt = now;
              root.lowBasin873EntryAssistFirstWindowExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              root.lowBasin873EntryAssistFirstWindowGuestPc = pcKey;
            }
            const maxSeenPc5b1120 =
              Number(root.lowBasin873EntryAssistMaxSeenPc5b1120 || 0);
            if (pc5b1120 > maxSeenPc5b1120) {
              root.lowBasin873EntryAssistMaxSeenPc5b1120 = pc5b1120;
              root.lowBasin873EntryAssistMaxSeenExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              root.lowBasin873EntryAssistMaxSeenGuestPc = pcKey;
            }
          }
          if (pc5b11dd > guardLowBasin873EntryAssistMaxPc5b11dd &&
              !root.lowBasin873EntryAssistFirstAboveWindowExact) {
            root.lowBasin873EntryAssistFirstAboveWindowAt = now;
            root.lowBasin873EntryAssistFirstAboveWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.lowBasin873EntryAssistFirstAboveWindowGuestPc = pcKey;
          }
          if (lowBasinPcAllowed && lowBasinWindow && lowBasinHitLimitOpen) {
            const assistReason = lowBasinPcExact ?
              "pcguard-low-basin-873-entry-assist" :
              "pcguard-low-basin-873-entry-assist-target-pc";
            const budgetKey =
              String(guardLowBasin873EntryAssistBudget >>> 0);
            root.lowBasin873EntryAssistHits =
              (root.lowBasin873EntryAssistHits || 0) + 1;
            root.lowBasin873EntryAssistLastHitAt = now;
            root.lowBasin873EntryAssistLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.lowBasin873EntryAssistLastHitGuestPc = pcKey;
            root.lastReason = assistReason;
            root.lastBudget = guardLowBasin873EntryAssistBudget >>> 0;
            root.byReason[assistReason] =
              (root.byReason[assistReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistAt = now;
            phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardLowBasin873EntryAssistGuestPc =
              pcKey;
            return guardLowBasin873EntryAssistBudget >>> 0;
          }
          if (lowBasinWindow || lowBasinPcAllowed) {
            let blockedReason = "max-hits";
            if (!lowBasinPcAllowed) {
              blockedReason = "pc-miss";
            } else if (!lowBasinWindow) {
              blockedReason = "window";
            }
            root.lowBasin873EntryAssistBlocked =
              (root.lowBasin873EntryAssistBlocked || 0) + 1;
            root.lowBasin873EntryAssistLastBlockedAt = now;
            root.lowBasin873EntryAssistLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.lowBasin873EntryAssistLastBlockedGuestPc = pcKey;
            root.lowBasin873EntryAssistLastBlockedReason = blockedReason;
            const byBlocked = root.lowBasin873EntryAssistBlockedByReason ||
              (root.lowBasin873EntryAssistBlockedByReason = {});
            byBlocked[blockedReason] = (byBlocked[blockedReason] || 0) + 1;
          }
        }
        if (guardPc5b11ddPriorityCarryEnabled &&
            guardPc5b11ddPriorityBudget > 0) {
          root.pc5b11ddPriorityChecks =
            (root.pc5b11ddPriorityChecks || 0) + 1;
          root.pc5b11ddPriorityLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.pc5b11ddPriorityLastGuestPc = pcKey;
          const pc5b11ddPriorityPcAllowed =
            guardPc5b11dd !== null && pc === guardPc5b11dd;
          const pc5b11ddPriorityActiveAllowed =
            !guardPc5b11ddPriorityRequireActive ||
            phaseRoot.twoStageHandoffActive;
          const pc5b11ddPriorityWindow =
            pc5510e0 >= guardPc5b11ddPriorityMinPc5510e0 &&
            (!guardPc5b11ddPriorityMaxPc5510e0 ||
             pc5510e0 <= guardPc5b11ddPriorityMaxPc5510e0) &&
            pc5b1120 >= guardPc5b11ddPriorityMinPc5b1120 &&
            (!guardPc5b11ddPriorityMaxPc5b1120 ||
             pc5b1120 <= guardPc5b11ddPriorityMaxPc5b1120) &&
            pc5b11dd >= guardPc5b11ddPriorityMinPc5b11dd &&
            (!guardPc5b11ddPriorityMaxPc5b11dd ||
             pc5b11dd <= guardPc5b11ddPriorityMaxPc5b11dd);
          const pc5b11ddPriorityHitLimitOpen =
            !guardPc5b11ddPriorityMaxHits ||
            Number(root.pc5b11ddPriorityHits || 0) <
              guardPc5b11ddPriorityMaxHits;
          root.pc5b11ddPriorityLastWindow = pc5b11ddPriorityWindow;
          root.pc5b11ddPriorityLastActiveAllowed =
            pc5b11ddPriorityActiveAllowed;
          if (pc5b11ddPriorityPcAllowed &&
              pc5b11ddPriorityActiveAllowed &&
              pc5b11ddPriorityWindow &&
              pc5b11ddPriorityHitLimitOpen) {
            const priorityReason = "pcguard-5b11dd-priority-carry";
            const budgetKey =
              String(guardPc5b11ddPriorityBudget >>> 0);
            root.pc5b11ddPriorityHits =
              (root.pc5b11ddPriorityHits || 0) + 1;
            root.pc5b11ddPriorityLastHitAt = now;
            root.pc5b11ddPriorityLastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddPriorityLastHitGuestPc = pcKey;
            root.lastReason = priorityReason;
            root.lastBudget = guardPc5b11ddPriorityBudget >>> 0;
            root.byReason[priorityReason] =
              (root.byReason[priorityReason] || 0) + 1;
            root.byBudget[budgetKey] =
              (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffPcGuard5b11ddPriorityAt = now;
            phaseRoot.twoStageHandoffPcGuard5b11ddPriorityExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuard5b11ddPriorityGuestPc = pcKey;
            return guardPc5b11ddPriorityBudget >>> 0;
          }
          if (pc5b11ddPriorityPcAllowed || pc5b11ddPriorityWindow) {
            root.pc5b11ddPriorityBlocked =
              (root.pc5b11ddPriorityBlocked || 0) + 1;
            root.pc5b11ddPriorityLastBlockedAt = now;
            root.pc5b11ddPriorityLastBlockedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.pc5b11ddPriorityLastBlockedGuestPc = pcKey;
            root.pc5b11ddPriorityLastBlockedReason =
              !pc5b11ddPriorityPcAllowed ? "pc-miss" :
              !pc5b11ddPriorityActiveAllowed ? "inactive" :
              !pc5b11ddPriorityWindow ? "window" : "max-hits";
          }
        }
        const stage1CapDrivePcAllowed =
          !guardStage1CapDrivePcOnly ||
          (guardPc5b1120 !== null && pc === guardPc5b1120);
        const stage1CapDriveStage1ReleaseAllowed =
          guardStage1CapDriveAllowStage1ReleaseContinue &&
          !!stage1ReleaseContinueForTransitionAssist &&
          !!stage1ReleaseContinueForTransitionAssist.active &&
          (!guardStage1CapDriveStage1ReleaseTargetDrainOnly ||
           !!stage1ReleaseContinueForTransitionAssist.lastTargetDrainActive ||
           !!stage1ReleaseContinueForTransitionAssist.targetDrainLatched);
        const postTransitionRunForCapDrive =
          phaseRoot.twoStageHandoffStage1ReleasePostTransitionRun;
        const postTransitionCapDrivePcAllowed =
          !guardPostTransitionCapDrivePcOnly ||
          (guardPc5b1120 !== null && pc === guardPc5b1120);
        const postTransitionCapDriveAllowed =
          guardPostTransitionCapDriveEnabled &&
          !!postTransitionRunForCapDrive &&
          !!postTransitionRunForCapDrive.active &&
          postTransitionRunForCapDrive.lastInWindow !== false;
        const postTransitionCapDriveObserved =
          guardPostTransitionCapDriveEnabled &&
          !!postTransitionRunForCapDrive;
        if (postTransitionCapDriveObserved) {
          root.postTransitionCapDriveChecks =
            (root.postTransitionCapDriveChecks || 0) + 1;
          root.postTransitionCapDriveLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postTransitionCapDriveLastGuestPc = pcKey;
          root.postTransitionCapDriveLastActive =
            postTransitionCapDriveAllowed;
        }
        const transitionAssistSuppressesStage1CapDrive =
          guardPc5b11ddTransitionAssistEnabled &&
          guardPc5b11ddTransitionAssistSuppressStage1CapDrive &&
          (phaseRoot.twoStageHandoffActive ||
           transitionAssistStage1ReleaseAllowed) &&
          pc5510e0 >= guardPc5b11ddTransitionAssistMinPc5510e0 &&
          (!guardPc5b11ddTransitionAssistMaxPc5510e0 ||
           pc5510e0 <= guardPc5b11ddTransitionAssistMaxPc5510e0) &&
          pc5b1120 >= guardPc5b11ddTransitionAssistMinPc5b1120 &&
          (!guardPc5b11ddTransitionAssistMaxPc5b1120 ||
           pc5b1120 <= guardPc5b11ddTransitionAssistMaxPc5b1120) &&
          pc5b11dd >= guardPc5b11ddTransitionAssistMinPc5b11dd &&
          (!guardPc5b11ddTransitionAssistMaxPc5b11dd ||
           pc5b11dd <= guardPc5b11ddTransitionAssistMaxPc5b11dd);
        if (transitionAssistSuppressesStage1CapDrive &&
            stage1CapDrivePcAllowed) {
          root.stage1CapDriveSuppressedBy5b11ddTransition =
            (root.stage1CapDriveSuppressedBy5b11ddTransition || 0) + 1;
          root.stage1CapDriveSuppressedBy5b11ddTransitionExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.stage1CapDriveSuppressedBy5b11ddTransitionGuestPc = pcKey;
        }
        if (guardStage1CapDriveEnabled &&
            guardStage1CapDriveBudget > 0 &&
            !transitionAssistSuppressesStage1CapDrive &&
            (phaseRoot.twoStageHandoffActive ||
             stage1CapDriveStage1ReleaseAllowed) &&
            Number(phaseRoot.twoStageHandoffStage1Skips || 0) >=
              guardStage1CapDriveMinSkips &&
            stage1CapDrivePcAllowed &&
            pc5b1120 >= guardStage1CapDriveMinPc5b1120 &&
            pc5b1120 < guardStage1CapDriveTargetPc5b1120 &&
            pc5b11dd >= guardStage1CapDriveMinPc5b11dd &&
            pc5b11dd <= guardStage1CapDriveMaxPc5b11dd) {
          const driveReason = "pcguard-stage1-cap-drive";
          const budgetKey = String(guardStage1CapDriveBudget >>> 0);
          root.stage1CapDriveHits =
            (root.stage1CapDriveHits || 0) + 1;
          if (stage1CapDriveStage1ReleaseAllowed &&
              !phaseRoot.twoStageHandoffActive) {
            root.stage1CapDriveStage1ReleaseHits =
              (root.stage1CapDriveStage1ReleaseHits || 0) + 1;
            root.stage1CapDriveStage1ReleaseLastExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.stage1CapDriveStage1ReleaseLastGuestPc = pcKey;
          }
          root.stage1CapDriveLastAt = now;
          root.stage1CapDriveLastExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.stage1CapDriveLastGuestPc = pcKey;
          root.lastReason = driveReason;
          root.lastBudget = guardStage1CapDriveBudget >>> 0;
          root.byReason[driveReason] =
            (root.byReason[driveReason] || 0) + 1;
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
          phaseRoot.twoStageHandoffStage = driveReason;
          phaseRoot.twoStageHandoffPcGuardStage1CapDriveAt = now;
          phaseRoot.twoStageHandoffPcGuardStage1CapDriveExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          phaseRoot.twoStageHandoffPcGuardStage1CapDriveGuestPc = pcKey;
          return guardStage1CapDriveBudget >>> 0;
        }
        if (guardPostTransitionCapDriveEnabled &&
            guardPostTransitionCapDriveBudget > 0 &&
            postTransitionCapDriveAllowed &&
            postTransitionCapDrivePcAllowed &&
            pc5510e0 >= guardPostTransitionCapDriveMinPc5510e0 &&
            (!guardPostTransitionCapDriveMaxPc5510e0 ||
             pc5510e0 <= guardPostTransitionCapDriveMaxPc5510e0) &&
            pc5b1120 >= guardPostTransitionCapDriveMinPc5b1120 &&
            pc5b1120 < guardPostTransitionCapDriveTargetPc5b1120 &&
            pc5b11dd >= guardPostTransitionCapDriveMinPc5b11dd &&
            pc5b11dd <= guardPostTransitionCapDriveMaxPc5b11dd) {
          const driveReason = "pcguard-post-transition-cap-drive";
          const budgetKey = String(guardPostTransitionCapDriveBudget >>> 0);
          root.postTransitionCapDriveHits =
            (root.postTransitionCapDriveHits || 0) + 1;
          root.postTransitionCapDriveLastAt = now;
          root.postTransitionCapDriveLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postTransitionCapDriveLastGuestPc = pcKey;
          root.lastReason = driveReason;
          root.lastBudget = guardPostTransitionCapDriveBudget >>> 0;
          root.byReason[driveReason] =
            (root.byReason[driveReason] || 0) + 1;
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
          phaseRoot.twoStageHandoffStage = driveReason;
          phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveAt = now;
          phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          phaseRoot.twoStageHandoffPcGuardPostTransitionCapDriveGuestPc =
            pcKey;
          return guardPostTransitionCapDriveBudget >>> 0;
        } else if (postTransitionCapDriveObserved &&
                   (postTransitionCapDriveAllowed ||
                    postTransitionCapDrivePcAllowed)) {
          root.postTransitionCapDriveBlocked =
            (root.postTransitionCapDriveBlocked || 0) + 1;
          root.postTransitionCapDriveLastBlockedAt = now;
          root.postTransitionCapDriveLastBlockedExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.postTransitionCapDriveLastBlockedGuestPc = pcKey;
          root.postTransitionCapDriveLastBlockedReason =
            !postTransitionCapDriveAllowed ? "inactive" :
            !postTransitionCapDrivePcAllowed ? "pc-miss" :
            pc5510e0 < guardPostTransitionCapDriveMinPc5510e0 ? "pc5510e0-min" :
            (guardPostTransitionCapDriveMaxPc5510e0 &&
             pc5510e0 > guardPostTransitionCapDriveMaxPc5510e0) ? "pc5510e0-max" :
            pc5b1120 < guardPostTransitionCapDriveMinPc5b1120 ? "pc5b1120-min" :
            pc5b1120 >= guardPostTransitionCapDriveTargetPc5b1120 ? "target" :
            pc5b11dd < guardPostTransitionCapDriveMinPc5b11dd ? "pc5b11dd-min" :
            pc5b11dd > guardPostTransitionCapDriveMaxPc5b11dd ? "pc5b11dd-max" :
            "window";
        }
        if (guardProgressCarryEnabled && guardProgressCarryBudget > 0) {
          root.progressCarryChecks = (root.progressCarryChecks || 0) + 1;
          root.progressCarryLastExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.progressCarryLastReason = reason;
          const preLatchProgress =
            !phaseRoot.twoStageHandoffActive &&
            pc5b1120 >= guardPreLatchProgressMinPc5b1120 &&
            pc5b1120 < guardPreLatchProgressTargetPc5b1120 &&
            pc5b11dd >= guardPreLatchProgressMinPc5b11dd &&
            pc5b11dd <= guardPreLatchProgressMaxPc5b11dd;
          const activeProgress =
            phaseRoot.twoStageHandoffActive &&
            pc5b1120 >= guardActiveProgressMinPc5b1120 &&
            pc5b1120 < guardActiveProgressTargetPc5b1120 &&
            pc5b11dd >= guardActiveProgressMinPc5b11dd &&
            pc5b11dd <= guardActiveProgressMaxPc5b11dd;
          const carryPcAllowed =
            !guardProgressCarryPcOnly ||
            (guardPc5b1120 !== null && pc === guardPc5b1120) ||
            (guardPc5b11dd !== null && pc === guardPc5b11dd);
          if ((preLatchProgress || activeProgress) && carryPcAllowed) {
            const progressReason = preLatchProgress
              ? "pcguard-prelatch-progress-carry"
              : "pcguard-active-progress-carry";
            let carryAllowedByFiniteState = true;
            if (guardProgressCarryProgressSensitive) {
              const stateKey = preLatchProgress
                ? "progressCarryPreLatchState"
                : "progressCarryActiveState";
              const state = root[stateKey] || (root[stateKey] = {
                remaining: 0,
              });
              const lastExact = state.lastExact || null;
              const progressed =
                !lastExact ||
                pc5b1120 > Number(lastExact.pc5b1120 || 0) ||
                pc5b11dd > Number(lastExact.pc5b11dd || 0);
              if (progressed) {
                state.progressHits = (state.progressHits || 0) + 1;
                state.remaining = Math.max(0, guardProgressCarryBurstLimit - 1);
                state.lastProgressAt = now;
                state.lastProgressExact = { pc5510e0, pc5b1120, pc5b11dd };
              } else if (Number(state.remaining || 0) > 0) {
                state.remaining = Number(state.remaining || 0) - 1;
                state.repeatCarryHits = (state.repeatCarryHits || 0) + 1;
              } else {
                carryAllowedByFiniteState = false;
                state.blockedHits = (state.blockedHits || 0) + 1;
                state.lastBlockedAt = now;
                state.lastBlockedExact = { pc5510e0, pc5b1120, pc5b11dd };
                state.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
                root.progressCarryFiniteBlocked =
                  (root.progressCarryFiniteBlocked || 0) + 1;
                root.progressCarryFiniteLastBlockedReason = progressReason;
                root.progressCarryFiniteLastBlockedExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
                root.progressCarryFiniteLastBlockedGuestPc = pcKey;
              }
              state.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
              root.progressCarryFiniteLastState = {
                phase: preLatchProgress ? "pre-latch" : "active",
                progressed,
                remaining: Number(state.remaining || 0),
                exact: { pc5510e0, pc5b1120, pc5b11dd },
              };
            }
            if (!carryAllowedByFiniteState) {
              root.progressCarryFiniteBypass =
                (root.progressCarryFiniteBypass || 0) + 1;
            } else {
            const budgetKey = String(guardProgressCarryBudget >>> 0);
            root.progressCarryHits = (root.progressCarryHits || 0) + 1;
            if (preLatchProgress) {
              root.preLatchProgressCarryHits =
                (root.preLatchProgressCarryHits || 0) + 1;
            } else {
              root.activeProgressCarryHits =
                (root.activeProgressCarryHits || 0) + 1;
            }
            root.lastReason = progressReason;
            root.lastBudget = guardProgressCarryBudget >>> 0;
            root.progressCarryLastHitAt = now;
            root.progressCarryLastHitExact = { pc5510e0, pc5b1120, pc5b11dd };
            root.progressCarryLastHitGuestPc = pcKey;
            root.progressCarryLastHitReason = reason;
            root.byReason[progressReason] =
              (root.byReason[progressReason] || 0) + 1;
            root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffPcGuardProgressCarryAt = now;
            phaseRoot.twoStageHandoffPcGuardProgressCarryExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardProgressCarryReason =
              progressReason;
            phaseRoot.twoStageHandoffPcGuardProgressCarryGuestPc = pcKey;
            return guardProgressCarryBudget >>> 0;
            }
          }
        }
        if (phaseRoot.twoStageHandoffActive && guardReleaseWindowEnabled &&
            guardReleaseWindowStateful) {
          root.releaseWindowStatefulChecks =
            (root.releaseWindowStatefulChecks || 0) + 1;
          if (inReleaseCounterWindow && !root.releaseWindowStatefulArmed) {
            root.releaseWindowStatefulArmed = true;
            root.releaseWindowStatefulArmedAt = now;
            root.releaseWindowStatefulArmedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.releaseWindowStatefulArmedGuestPc = pcKey;
            root.releaseWindowStatefulArmedReason = reason;
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseArmedAt = now;
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseArmedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
          } else if (inReleaseCounterWindow) {
            root.releaseWindowStatefulLastArmedWindowAt = now;
            root.releaseWindowStatefulLastArmedWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
          }
          const armedExact = root.releaseWindowStatefulArmedExact || null;
          const armedPc5b1120 = armedExact
            ? Number(armedExact.pc5b1120 || 0)
            : guardReleaseMinPc5b1120;
          const statefulCanRelease =
            root.releaseWindowStatefulArmed &&
            inReleasePc5510e0Window &&
            pc5b1120 >= armedPc5b1120 &&
            pc5b1120 <= guardReleaseStatefulMaxPc5b1120 &&
            pc5b11dd >= guardReleaseStatefulMinPc5b11dd &&
            pc5b11dd <= guardReleaseStatefulMaxPc5b11dd;
          if (statefulCanRelease) {
            root.releaseWindowStatefulHits =
              (root.releaseWindowStatefulHits || 0) + 1;
            root.releaseWindowStatefulAt = now;
            root.releaseWindowStatefulExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.releaseWindowStatefulGuestPc = pcKey;
            root.releaseWindowStatefulReason = reason;
            root.releaseWindowStatefulReleasedFromExact = armedExact;
            root.lastReason = "pcguard-stateful-release-window";
            root.byReason["pcguard-stateful-release-window"] =
              (root.byReason["pcguard-stateful-release-window"] || 0) + 1;
            root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
            phaseRoot.twoStageHandoffActive = false;
            phaseRoot.twoStageHandoffStage =
              "pcguard-stateful-release-window";
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowAt = now;
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowFromExact =
              armedExact;
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowReason =
              reason;
            phaseRoot.twoStageHandoffPcGuardStatefulReleaseWindowGuestPc =
              pcKey;
            if (guardPostStatefulReleaseDrainEnabled &&
                (guardPostStatefulReleaseDrainChecks > 0 ||
                 guardPostStatefulReleaseDrainSticky)) {
              root.postStatefulReleaseDrainArms =
                (root.postStatefulReleaseDrainArms || 0) + 1;
              root.postStatefulReleaseDrainUntilCheck =
                root.checks + guardPostStatefulReleaseDrainChecks;
              root.postStatefulReleaseDrainStickyActive =
                !!guardPostStatefulReleaseDrainSticky;
              root.postStatefulReleaseDrainArmedAt = now;
              root.postStatefulReleaseDrainArmedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              root.postStatefulReleaseDrainArmedGuestPc = pcKey;
              root.postStatefulReleaseDrainReleasedFromExact = armedExact;
              phaseRoot.twoStageHandoffPcGuardPostStatefulReleaseDrainArmedAt =
                now;
              phaseRoot.twoStageHandoffPcGuardPostStatefulReleaseDrainArmedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              if (postStatefulReleaseDrainInWindow()) {
                const budgetKey = "0";
                root.postStatefulReleaseDrainHits =
                  (root.postStatefulReleaseDrainHits || 0) + 1;
                root.postStatefulReleaseDrainImmediateHits =
                  (root.postStatefulReleaseDrainImmediateHits || 0) + 1;
                root.postStatefulReleaseDrainLastHitAt = now;
                root.postStatefulReleaseDrainLastHitExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
                root.postStatefulReleaseDrainLastHitGuestPc = pcKey;
                root.lastReason =
                  "pcguard-post-stateful-release-drain";
                root.lastBudget = 0;
                root.byReason["pcguard-post-stateful-release-drain"] =
                  (root.byReason["pcguard-post-stateful-release-drain"] || 0) + 1;
                root.byBudget[budgetKey] =
                  (root.byBudget[budgetKey] || 0) + 1;
                root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
                return 0;
              }
            }
            if (guardPostStatefulReleasePulseEnabled &&
                guardPostStatefulReleasePulseBudget > 0 &&
                guardPostStatefulReleasePulseChecks > 0) {
              root.postStatefulReleasePulseArms =
                (root.postStatefulReleasePulseArms || 0) + 1;
              root.postStatefulReleasePulseUntilCheck =
                root.checks + guardPostStatefulReleasePulseChecks;
              root.postStatefulReleasePulseArmedAt = now;
              root.postStatefulReleasePulseArmedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              root.postStatefulReleasePulseArmedGuestPc = pcKey;
              root.postStatefulReleasePulseReleasedFromExact = armedExact;
              phaseRoot.twoStageHandoffPcGuardPostStatefulReleasePulseArmedAt =
                now;
              phaseRoot.twoStageHandoffPcGuardPostStatefulReleasePulseArmedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              if (postStatefulReleasePulseInWindow()) {
                const budgetKey =
                  String(guardPostStatefulReleasePulseBudget >>> 0);
                root.postStatefulReleasePulseHits =
                  (root.postStatefulReleasePulseHits || 0) + 1;
                root.postStatefulReleasePulseImmediateHits =
                  (root.postStatefulReleasePulseImmediateHits || 0) + 1;
                root.postStatefulReleasePulseLastHitAt = now;
                root.postStatefulReleasePulseLastHitExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
                root.postStatefulReleasePulseLastHitGuestPc = pcKey;
                root.lastReason =
                  "pcguard-post-stateful-release-pulse";
                root.lastBudget = guardPostStatefulReleasePulseBudget >>> 0;
                root.byReason["pcguard-post-stateful-release-pulse"] =
                  (root.byReason["pcguard-post-stateful-release-pulse"] || 0) + 1;
                root.byBudget[budgetKey] =
                  (root.byBudget[budgetKey] || 0) + 1;
                root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
                return guardPostStatefulReleasePulseBudget >>> 0;
              }
            }
            return 0;
          }
          root.releaseWindowStatefulLastMissAt = now;
          root.releaseWindowStatefulLastMissExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          root.releaseWindowStatefulLastMissReason = reason;
        }
        if (phaseRoot.twoStageHandoffActive && guardReleaseWindowEnabled &&
            inReleasePc5510e0Window &&
            inReleaseCounterWindow) {
          root.releaseWindowChecks = (root.releaseWindowChecks || 0) + 1;
          root.releaseWindowHits = (root.releaseWindowHits || 0) + 1;
          root.releaseWindowAt = now;
          root.releaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.releaseWindowGuestPc = pcKey;
          root.releaseWindowReason = reason;
          root.lastReason = "pcguard-release-window";
          root.byReason["pcguard-release-window"] =
            (root.byReason["pcguard-release-window"] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
          phaseRoot.twoStageHandoffActive = false;
          phaseRoot.twoStageHandoffStage = "pcguard-release-window";
          phaseRoot.twoStageHandoffPcGuardReleaseWindowAt = now;
          phaseRoot.twoStageHandoffPcGuardReleaseWindowExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          phaseRoot.twoStageHandoffPcGuardReleaseWindowReason = reason;
          phaseRoot.twoStageHandoffPcGuardReleaseWindowGuestPc = pcKey;
          return 0;
        } else if (guardReleaseWindowEnabled) {
          root.releaseWindowChecks = (root.releaseWindowChecks || 0) + 1;
          root.releaseWindowLastMissAt = now;
          root.releaseWindowLastMissExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.releaseWindowLastMissReason = reason;
        }
        if (phaseRoot.twoStageHandoffActive &&
            (reason === "pc5b1120-guard" || reason === "pc5b11dd-guard")) {
          const budgetKey = String(guardBudget >>> 0);
          root.hits++;
          root.lastReason = reason;
          root.lastBudget = guardBudget >>> 0;
          root.lastAt = now;
          root.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.byReason[reason] = (root.byReason[reason] || 0) + 1;
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          root.byPc[pcKey] = (root.byPc[pcKey] || 0) + 1;
          return guardBudget >>> 0;
        }
        note(reason);
      }
    }
    if (phaseEnabled) {
      const pc = toU64(guest_pc);
      const target = parseU64(
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PC ||
        "0x7ff8856867d0");
      const stats = globalThis.__qemuWasm64TcgStats ||
        (globalThis.__qemuWasm64TcgStats = {});
      const root = stats.pc56867d0PhaseSameTbBudget ||
        (stats.pc56867d0PhaseSameTbBudget = {
          checks: 0,
          hits: 0,
          misses: 0,
          byReason: {},
          byBudget: {},
        });
      const note = reason => {
        root.misses++;
        root.lastReason = reason;
        root.byReason[reason] = (root.byReason[reason] || 0) + 1;
      };
      if (target !== null && pc === target) {
        const numberEnv = (name, fallback) => {
          const raw = Number(env[name]);
          return Number.isFinite(raw) ? raw : fallback;
        };
        const minReturns = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_RETURNS",
          2048));
        const maxReturns = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_RETURNS",
          4096));
        const minPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5510E0",
          0));
        const maxPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5510E0",
          0));
        const minPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5B1120",
          30000));
        const maxPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5B1120",
          0));
        const minPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MIN_PC5B11DD",
          800));
        const maxPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_MAX_PC5B11DD",
          1398));
        const phaseThreshold = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_HPET_DELTA_THRESHOLD",
          threshold));
        const phaseBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BUDGET",
            1))));
        const releaseBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_BUDGET",
            0))));
        const releaseMinReturns = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_RETURNS",
          4096));
        const releaseMinPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5510E0",
          0));
        const releaseMaxPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5510E0",
          42000));
        const releaseMinPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B1120",
          60000));
        const releaseMaxPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B1120",
          0));
        const releaseMinPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MIN_PC5B11DD",
          1136));
        const releaseMaxPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_MAX_PC5B11DD",
          1399));
        const releaseCooldownChecks = Math.max(0, Math.trunc(numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_CHECKS",
          0)));
        const releaseCooldownMs = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_MS",
          0));
        const releaseCooldownBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_BUDGET",
            phaseBudget))));
        const releaseCooldownRecheckWindow = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_RECHECK_WINDOW ||
          ""));
        const releaseCooldownExitBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_RELEASE_COOLDOWN_EXIT_BUDGET",
            0))));
        const progressBandEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_BAND ||
          ""));
        const progressMinPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5510E0",
          0));
        const progressMaxPc5510e0 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MAX_PC5510E0",
          releaseMaxPc5510e0));
        const progressMinPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5B1120",
          350000));
        const progressTargetPc5b1120 = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_PC5B1120",
          650000));
        const progressMinPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MIN_PC5B11DD",
          releaseMaxPc5b11dd));
        const progressMaxPc5b11dd = Math.max(0, numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_MAX_PC5B11DD",
          releaseMaxPc5b11dd));
        const progressBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_BUDGET",
            releaseBudget))));
        const progressCooldownBudget = Math.min(1000000, Math.max(0, Math.trunc(
          numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_COOLDOWN_BUDGET",
            progressBudget || releaseCooldownBudget))));
        const progressCooldownChecks = Math.max(0, Math.trunc(numberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_COOLDOWN_CHECKS",
          releaseCooldownChecks)));
        const progressTargetClampEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_CLAMP ||
          ""));
        const progressTargetHoldEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD ||
          ""));
        const twoStageHandoffEnabled = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF ||
          ""));
        const twoStageHandoffOnRelease = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_ON_RELEASE ||
          ""));
        const progressTargetClampBudget = Math.min(1000000, Math.max(0,
          Math.trunc(numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_CLAMP_BUDGET",
            Number(fallback_budget) >>> 0))));
        const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
        const exact = wasmTb.postdiffExactProbe || {};
        const selected = stats.selectedPcLoopStats || {};
        const byPc = selected.byPc || {};
        const pc56 = byPc.pc56867d0 || {};
        const returns = Number(pc56.returns || 0);
        const pc5510e0 = Number(exact.pc5510e0Enter || 0);
        const pc5b1120 = Number(exact.pc5b1120Enter || 0);
        const pc5b11dd = Number(exact.pc5b11ddEnter || 0);

        root.checks++;
        root.lastGuestPc = "0x" + pc.toString(16);
        root.lastHpetDelta = hpetDelta;
        root.lastReturns = returns;
        root.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
        root.lastConfig = {
          minReturns,
          maxReturns,
          minPc5510e0,
          maxPc5510e0,
          minPc5b1120,
          maxPc5b1120,
          minPc5b11dd,
          maxPc5b11dd,
          phaseThreshold,
          phaseBudget,
          releaseBudget,
          releaseMinReturns,
          releaseMinPc5510e0,
          releaseMaxPc5510e0,
          releaseMinPc5b1120,
          releaseMaxPc5b1120,
          releaseMinPc5b11dd,
          releaseMaxPc5b11dd,
          releaseCooldownChecks,
          releaseCooldownMs,
          releaseCooldownBudget,
          releaseCooldownRecheckWindow,
          releaseCooldownExitBudget,
          progressBandEnabled,
          progressMinPc5510e0,
          progressMaxPc5510e0,
          progressMinPc5b1120,
          progressTargetPc5b1120,
          progressMinPc5b11dd,
          progressMaxPc5b11dd,
          progressBudget,
          progressCooldownBudget,
          progressCooldownChecks,
          progressTargetClampEnabled,
          progressTargetHoldEnabled,
          twoStageHandoffEnabled,
          twoStageHandoffOnRelease,
          progressTargetClampBudget,
        };

        const releaseWindowExitReason = () => {
          if (returns < releaseMinReturns) {
            return "returns-min";
          }
          if (pc5510e0 < releaseMinPc5510e0) {
            return "pc5510e0-min";
          }
          if (releaseMaxPc5510e0 && pc5510e0 > releaseMaxPc5510e0) {
            return "pc5510e0-max";
          }
          if (pc5b1120 < releaseMinPc5b1120) {
            return "pc5b1120-min";
          }
          if (releaseMaxPc5b1120 && pc5b1120 > releaseMaxPc5b1120) {
            return "pc5b1120-max";
          }
          if (pc5b11dd < releaseMinPc5b11dd) {
            return "pc5b11dd-min";
          }
          if (releaseMaxPc5b11dd && pc5b11dd > releaseMaxPc5b11dd) {
            return "pc5b11dd-max";
          }
          return "";
        };
        const releaseExitReason = releaseWindowExitReason();
        const boundaryWindowSync = /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BOUNDARY_WINDOW_SYNC ||
          ""));
        const boundaryReleaseBlocked =
          boundaryWindowSync && !!root.boundaryReleaseBlocked;
        const effectiveReleaseExitReason = boundaryReleaseBlocked
          ? `boundary-${String(root.boundaryReleaseBlockedReason || "blocked")}`
          : releaseExitReason;
        root.boundaryWindowSync = boundaryWindowSync;
        root.lastBoundaryReleaseBlocked = boundaryReleaseBlocked;
        const progressBandActive = progressBandEnabled &&
          !effectiveReleaseExitReason &&
          pc5510e0 >= progressMinPc5510e0 &&
          (!progressMaxPc5510e0 || pc5510e0 <= progressMaxPc5510e0) &&
          pc5b1120 >= progressMinPc5b1120 &&
          (!progressTargetPc5b1120 || pc5b1120 < progressTargetPc5b1120) &&
          pc5b11dd >= progressMinPc5b11dd &&
          (!progressMaxPc5b11dd || pc5b11dd <= progressMaxPc5b11dd);
        const progressTargetClampActive = progressTargetClampEnabled &&
          !effectiveReleaseExitReason &&
          progressTargetPc5b1120 > 0 &&
          pc5510e0 >= progressMinPc5510e0 &&
          (!progressMaxPc5510e0 || pc5510e0 <= progressMaxPc5510e0) &&
          pc5b1120 >= progressTargetPc5b1120 &&
          pc5b11dd >= progressMinPc5b11dd &&
          (!progressMaxPc5b11dd || pc5b11dd <= progressMaxPc5b11dd);
        if (progressBandEnabled) {
          root.progressBandChecks = (root.progressBandChecks || 0) + 1;
          root.progressBandLastExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.progressBandLastReturns = returns;
          root.progressBandLastActive = progressBandActive;
          if (progressBandActive) {
            root.progressBandActive =
              (root.progressBandActive || 0) + 1;
          }
        }
        if (progressTargetClampEnabled) {
          root.progressTargetClampChecks =
            (root.progressTargetClampChecks || 0) + 1;
          root.progressTargetClampLastExact = { pc5510e0, pc5b1120, pc5b11dd };
          root.progressTargetClampLastReturns = returns;
          root.progressTargetClampLastActive = progressTargetClampActive;
        }
        if (progressTargetClampActive) {
          const budgetKey = String(progressTargetClampBudget >>> 0);
          root.progressTargetClampHits =
            (root.progressTargetClampHits || 0) + 1;
          root.releaseCooldownUntilCheck = 0;
          root.releaseCooldownUntilMs = 0;
          root.progressTargetClampDisarms =
            (root.progressTargetClampDisarms || 0) + 1;
          root.active = true;
          root.lastReason = "progress-target-clamp";
          root.lastBudget = progressTargetClampBudget >>> 0;
          root.lastAt = now;
          root.lastProgressTargetClampExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          if (progressTargetHoldEnabled) {
            root.progressTargetHoldActive = true;
            root.progressTargetHoldAt = now;
            root.progressTargetHoldExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.progressTargetHoldReturns = returns;
            root.progressTargetHoldHits =
              (root.progressTargetHoldHits || 0) + 1;
          }
          if (twoStageHandoffEnabled) {
            root.twoStageHandoffActive = true;
            root.twoStageHandoffStage = "target";
            root.twoStageHandoffAt = now;
            root.twoStageHandoffExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.twoStageHandoffReturns = returns;
            root.twoStageHandoffTargetHits =
              (root.twoStageHandoffTargetHits || 0) + 1;
          }
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          return progressTargetClampBudget >>> 0;
        }
        const cooldownActive = releaseBudget > 0 && releaseCooldownBudget > 0 &&
          ((Number(root.releaseCooldownUntilCheck || 0) >= root.checks) ||
           (Number(root.releaseCooldownUntilMs || 0) > now));
        if (cooldownActive) {
          if (releaseCooldownRecheckWindow && effectiveReleaseExitReason) {
            root.releaseCooldownDisarms =
              (root.releaseCooldownDisarms || 0) + 1;
            root.releaseCooldownUntilCheck = 0;
            root.releaseCooldownUntilMs = 0;
            root.lastReason = "release-cooldown-window-exit";
            root.lastCooldownExitReason = effectiveReleaseExitReason;
            root.lastCooldownExitExact = { pc5510e0, pc5b1120, pc5b11dd };
            root.lastAt = now;
            if (releaseCooldownExitBudget > 0) {
              const budgetKey = String(releaseCooldownExitBudget >>> 0);
              root.cooldownExitBudgetHits =
                (root.cooldownExitBudgetHits || 0) + 1;
              root.active = true;
              root.lastBudget = releaseCooldownExitBudget >>> 0;
              root.byBudget[budgetKey] =
                (root.byBudget[budgetKey] || 0) + 1;
              return releaseCooldownExitBudget >>> 0;
            }
          } else {
            const cooldownBudget =
              progressBandActive && progressCooldownBudget > 0
                ? progressCooldownBudget
                : releaseCooldownBudget;
            const budgetKey = String(cooldownBudget >>> 0);
            root.cooldownHits = (root.cooldownHits || 0) + 1;
            root.active = true;
            root.lastReason = progressBandActive
              ? "progress-band-cooldown"
              : "release-cooldown";
            root.lastBudget = cooldownBudget >>> 0;
            root.lastAt = now;
            root.lastCooldownExact = { pc5510e0, pc5b1120, pc5b11dd };
            root.lastCooldownUntilCheck =
              Number(root.releaseCooldownUntilCheck || 0);
            root.lastCooldownUntilMs =
              Number(root.releaseCooldownUntilMs || 0);
            if (progressBandActive) {
              root.progressBandCooldownHits =
                (root.progressBandCooldownHits || 0) + 1;
              root.lastProgressBandCooldownExact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
            root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
            return cooldownBudget >>> 0;
          }
        }

        const releaseEnabled =
          releaseBudget > 0 && !effectiveReleaseExitReason;

        if (releaseEnabled) {
          const activeReleaseBudget =
            progressBandActive && progressBudget > 0
              ? progressBudget
              : releaseBudget;
          const budgetKey = String(activeReleaseBudget >>> 0);
          root.releaseHits = (root.releaseHits || 0) + 1;
          root.active = true;
          root.lastReason = progressBandActive ? "progress-band" : "release";
          root.lastBudget = activeReleaseBudget >>> 0;
          root.lastAt = now;
          root.lastReleaseExact = { pc5510e0, pc5b1120, pc5b11dd };
          if (twoStageHandoffEnabled && twoStageHandoffOnRelease &&
              !root.twoStageHandoffActive) {
            root.twoStageHandoffActive = true;
            root.twoStageHandoffStage = progressBandActive
              ? "progress-band-release"
              : "release";
            root.twoStageHandoffAt = now;
            root.twoStageHandoffExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            root.twoStageHandoffReturns = returns;
            root.twoStageHandoffReleaseHits =
              (root.twoStageHandoffReleaseHits || 0) + 1;
          }
          if (progressBandActive) {
            root.progressBandHits = (root.progressBandHits || 0) + 1;
            root.lastProgressBandExact = { pc5510e0, pc5b1120, pc5b11dd };
          }
          const activeCooldownChecks =
            progressBandActive && progressCooldownChecks > 0
              ? progressCooldownChecks
              : releaseCooldownChecks;
          if (activeCooldownChecks > 0) {
            root.releaseCooldownUntilCheck =
              root.checks + activeCooldownChecks;
          }
          if (releaseCooldownMs > 0) {
            root.releaseCooldownUntilMs = now + releaseCooldownMs;
          }
          if (activeCooldownChecks > 0 || releaseCooldownMs > 0) {
            root.releaseCooldownArms =
              (root.releaseCooldownArms || 0) + 1;
          }
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          return activeReleaseBudget >>> 0;
        }

        if (!phaseBudget) {
          note("budget-zero");
        } else if (hpetDelta < phaseThreshold) {
          note("hpet");
        } else if (returns < minReturns) {
          note("returns-min");
        } else if (maxReturns && returns > maxReturns) {
          note("returns-max");
        } else if (pc5510e0 < minPc5510e0) {
          note("pc5510e0-min");
        } else if (maxPc5510e0 && pc5510e0 > maxPc5510e0) {
          note("pc5510e0-max");
        } else if (pc5b1120 < minPc5b1120) {
          note("pc5b1120-min");
        } else if (maxPc5b1120 && pc5b1120 > maxPc5b1120) {
          note("pc5b1120-max");
        } else if (pc5b11dd < minPc5b11dd) {
          note("pc5b11dd-min");
        } else if (maxPc5b11dd && pc5b11dd > maxPc5b11dd) {
          note("pc5b11dd-max");
        } else {
          const budgetKey = String(phaseBudget >>> 0);
          root.hits++;
          root.active = true;
          root.lastReason = "hit";
          root.lastBudget = phaseBudget >>> 0;
          root.lastAt = now;
          root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
          return phaseBudget >>> 0;
        }
      }
    }
    if (!spec) {
        return Number(fallback_budget) >>> 0;
    }
    let ranges = globalThis.__qemuWasm64TcgPcSameTbLoopBudgetRanges;
    if (!ranges || ranges.spec !== String(spec)) {
      const parsed = [];
      for (const token of String(spec).split(/[;,]/)) {
        const part = token.trim();
        if (!part) {
          continue;
        }
        const pieces = part.split(":");
        if (pieces.length !== 2) {
          continue;
        }
        const rangeText = pieces[0].trim();
        const budgetNum = Number(pieces[1].trim());
        if (!Number.isFinite(budgetNum) ||
            budgetNum < 0 || budgetNum > 1000000) {
          continue;
        }
        const dots = rangeText.split("..");
        const low = parseU64(dots[0]);
        const high = parseU64(dots.length > 1 ? dots[1] : dots[0]);
        if (low === null || high === null || high < low) {
          continue;
        }
        parsed.push({
          low,
          high,
          budget: Math.trunc(budgetNum) >>> 0,
          label: `${dots[0].trim()}..${(dots.length > 1 ? dots[1] : dots[0]).trim()}`,
        });
      }
      ranges = { spec: String(spec), parsed };
      globalThis.__qemuWasm64TcgPcSameTbLoopBudgetRanges = ranges;
    }
    if (!ranges.parsed.length) {
        return Number(fallback_budget) >>> 0;
    }
    const pc = toU64(guest_pc);
    for (const range of ranges.parsed) {
      if (pc < range.low || pc > range.high) {
        continue;
      }
      const stats = globalThis.__qemuWasm64TcgStats ||
        (globalThis.__qemuWasm64TcgStats = {});
      const root = stats.postInputPcSameTbLoopBudget ||
        (stats.postInputPcSameTbLoopBudget = {
          hits: 0,
          byRange: {},
          byBudget: {},
        });
      const budgetKey = String(range.budget >>> 0);
      root.hits++;
      root.active = true;
      root.threshold = threshold;
      root.lastHpetDelta = hpetDelta;
      root.lastGuestPc = "0x" + pc.toString(16);
      root.lastBudget = range.budget >>> 0;
      root.lastRange = range.label;
      root.lastAt = now;
      root.byRange[range.label] = (root.byRange[range.label] || 0) + 1;
      root.byBudget[budgetKey] = (root.byBudget[budgetKey] || 0) + 1;
      return range.budget >>> 0;
    }
    return Number(fallback_budget) >>> 0;
});
EM_JS_PRE(int, wasm64_post_input_pc_force_tci_active, (uint64_t guest_pc), {
    const env = globalThis.__qemuWasm64Env || {};
    const spec = env.QEMU_WASM64_TCG_POST_INPUT_PC_FORCE_TCI_RANGES || "";
    if (!spec) {
        return 0;
    }
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    if (!until || now > until) {
        return 0;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_PC_FORCE_TCI_HPET_DELTA_THRESHOLD || 18);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 18;
    if (hpetDelta < threshold) {
        return 0;
    }
    const toU64 = value => {
      if (typeof value === 'bigint') {
        return BigInt.asUintN(64, value);
      }
      const n = Number(value);
      if (!Number.isFinite(n)) {
        return 0n;
      }
      return BigInt.asUintN(64, BigInt(Math.trunc(n)));
    };
    const parseU64 = text => {
      const s = String(text || "").trim();
      if (!s) {
        return null;
      }
      try {
        return BigInt.asUintN(64, BigInt(s));
      } catch {
        return null;
      }
    };
    let ranges = globalThis.__qemuWasm64TcgPostInputPcForceTciRanges;
    if (!ranges || ranges.spec !== String(spec)) {
      const parsed = [];
      for (const token of String(spec).split(/[;,]/)) {
        const part = token.trim();
        if (!part) {
          continue;
        }
        const dots = part.split("..");
        const low = parseU64(dots[0]);
        const high = parseU64(dots.length > 1 ? dots[1] : dots[0]);
        if (low === null || high === null || high < low) {
          continue;
        }
        parsed.push({
          low,
          high,
          label: `${dots[0].trim()}..${(dots.length > 1 ? dots[1] : dots[0]).trim()}`,
        });
      }
      ranges = { spec: String(spec), parsed };
      globalThis.__qemuWasm64TcgPostInputPcForceTciRanges = ranges;
    }
    if (!ranges.parsed.length) {
        return 0;
    }
    const pc = toU64(guest_pc);
    for (const range of ranges.parsed) {
      if (pc < range.low || pc > range.high) {
        continue;
      }
      const stats = globalThis.__qemuWasm64TcgStats ||
        (globalThis.__qemuWasm64TcgStats = {});
      const root = stats.postInputPcForceTci ||
        (stats.postInputPcForceTci = {
          hits: 0,
          byRange: {},
        });
      root.hits++;
      root.active = true;
      root.threshold = threshold;
      root.lastHpetDelta = hpetDelta;
      root.lastGuestPc = "0x" + pc.toString(16);
      root.lastRange = range.label;
      root.lastAt = now;
      root.byRange[range.label] = (root.byRange[range.label] || 0) + 1;
      return 1;
    }
    return 0;
});
EM_JS_PRE(void, wasm64_late_route_bucket_js_stats,
          (void *tb_ptr, uint64_t guest_pc, uint32_t route,
           uint32_t header_flags, uint32_t helper_flags, int32_t counter,
           uint32_t has_instance, uint64_t observed_count,
           uint32_t sample_stride), {
    let enabled = globalThis.__qemuWasm64TcgLateRouteBucketsEnabled;
    if (enabled === undefined) {
      const env = globalThis.__qemuWasm64Env || {};
      enabled = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS || ""));
      globalThis.__qemuWasm64TcgLateRouteBucketsEnabled = !!enabled;
      const thresholdRaw = Number(
        env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_HPET_DELTA_THRESHOLD || 18);
      globalThis.__qemuWasm64TcgLateRouteBucketsThreshold =
        Number.isFinite(thresholdRaw) && thresholdRaw > 0
          ? thresholdRaw
          : 18;
      const pageBitsRaw = Number(
        env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_PAGE_BITS || 12);
      globalThis.__qemuWasm64TcgLateRouteBucketsPageBits =
        Number.isFinite(pageBitsRaw) && pageBitsRaw >= 8 && pageBitsRaw <= 20
          ? pageBitsRaw | 0
          : 12;
      const limitRaw = Number(
        env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_LIMIT || 256);
      globalThis.__qemuWasm64TcgLateRouteBucketsLimit =
        Number.isFinite(limitRaw) && limitRaw > 0
          ? Math.min(limitRaw | 0, 4096)
          : 256;
      const recentLimitRaw = Number(
        env.QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_RECENT_LIMIT || 96);
      globalThis.__qemuWasm64TcgLateRouteBucketsRecentLimit =
        Number.isFinite(recentLimitRaw) && recentLimitRaw >= 0
          ? Math.min(recentLimitRaw | 0, 2048)
          : 96;
    }
    if (!enabled) {
      return;
    }
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    if (!until || now > until) {
      return;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const threshold =
      Number(globalThis.__qemuWasm64TcgLateRouteBucketsThreshold || 18);
    if (hpetDelta < threshold) {
      return;
    }

    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = stats.lateRouteBuckets || (stats.lateRouteBuckets = {
      enabled: true,
      observed: 0,
      sampled: 0,
      byRoute: {},
      byGuestPage: {},
      byRoutePage: {},
      byGuestPc: {},
      byRouteGuestPc: {},
      byHelperClass: {},
      byRouteHelperClass: {},
      byHeaderFlags: {},
      byCounterBucket: {},
      byHasInstance: {},
      byHpetDelta: {},
      recent: [],
    });
    const routeNames = [
      'unknown',
      'force-tci',
      'wasm-instance',
      'tci-counter',
      'tci-gc',
      'instantiate-wasm',
      'superblock',
      'trace-runtime',
      'tci-inner-force',
      'tci-inner-counter',
      'tci-inner-wasm-exit',
      'tci-inner-trace-exit',
    ];
    const helperAccessClassFromFlags = flags => {
      const value = Number(flags) >>> 0;
      if (!value) {
        return 'helper-free';
      }
      const hasLoad = (value & 2) !== 0;
      const hasStore = (value & 4) !== 0;
      const hasOther = (value & 8) !== 0;
      if (hasLoad && !hasStore && !hasOther) {
        return 'load-mmu-only';
      }
      if (hasStore && !hasLoad && !hasOther) {
        return 'store-mmu-only';
      }
      if ((hasLoad || hasStore) && !hasOther) {
        return 'load-store-mmu-only';
      }
      return 'mixed-or-other';
    };
    const toRawU64 = value => {
      if (typeof value === 'bigint') {
        return BigInt.asUintN(64, value);
      }
      const n = Number(value);
      if (!Number.isFinite(n)) {
        return 0n;
      }
      return BigInt.asUintN(64, BigInt(Math.trunc(n)));
    };
    const toHex = value => '0x' + toRawU64(value).toString(16);
    const pageBits =
      Number(globalThis.__qemuWasm64TcgLateRouteBucketsPageBits || 12) | 0;
    const pageMaskBits = BigInt(pageBits);
    const pageHex = value => {
      const raw = toRawU64(value);
      return '0x' + ((raw >> pageMaskBits) << pageMaskBits).toString(16);
    };
    const inc = (obj, key, limit) => {
      if (obj[key] === undefined && Object.keys(obj).length >= limit) {
        obj.__other__ = (obj.__other__ || 0) + 1;
        return;
      }
      obj[key] = (obj[key] || 0) + 1;
    };
    const counterBucket = value => {
      const n = Number(value) | 0;
      if (n < 0) {
        return 'negative';
      }
      if (n < 16) {
        return '0-15';
      }
      if (n < 64) {
        return '16-63';
      }
      if (n < 256) {
        return '64-255';
      }
      return '256+';
    };

    const limit =
      Number(globalThis.__qemuWasm64TcgLateRouteBucketsLimit || 256) | 0;
    const observedRaw = typeof observed_count === 'bigint'
      ? Number(observed_count)
      : Number(observed_count);
    const stride = Number(sample_stride) >>> 0 || 1;
    const routeId = Number(route) >>> 0;
    const routeName = routeNames[routeId] || `route-${routeId}`;
    const pcHex = toHex(guest_pc);
    const page = pageHex(guest_pc);
    const helperClass = helperAccessClassFromFlags(helper_flags);
    const headerKey = String(Number(header_flags) >>> 0);
    const counterKey = counterBucket(counter);
    const instanceKey = has_instance ? 'instance-present' : 'no-instance';

    root.observed = Number.isFinite(observedRaw)
      ? Math.max(Number(root.observed || 0), observedRaw)
      : Number(root.observed || 0);
    root.sampled++;
    root.threshold = threshold;
    root.pageBits = pageBits;
    root.stride = stride;
    root.lastAt = now;
    root.lastHpetDelta = hpetDelta;
    inc(root.byRoute, routeName, limit);
    inc(root.byGuestPage, page, limit);
    inc(root.byRoutePage, `${routeName}|${page}`, limit);
    inc(root.byGuestPc, pcHex, limit);
    inc(root.byRouteGuestPc, `${routeName}|${pcHex}`, limit);
    inc(root.byHelperClass, helperClass, limit);
    inc(root.byRouteHelperClass, `${routeName}|${helperClass}`, limit);
    inc(root.byHeaderFlags, headerKey, limit);
    inc(root.byCounterBucket, counterKey, limit);
    inc(root.byHasInstance, instanceKey, limit);
    inc(root.byHpetDelta, String(hpetDelta), limit);
    root.last = {
      route: routeName,
      routeId,
      guestPc: pcHex,
      guestPage: page,
      tbPtr: toHex(tb_ptr),
      helperAccessFlags: Number(helper_flags) >>> 0,
      helperAccessClass: helperClass,
      headerFlags: Number(header_flags) >>> 0,
      counter: Number(counter) | 0,
      hasInstance: !!has_instance,
      hpetDelta,
      at: now,
    };
    const recentLimit =
      Number(globalThis.__qemuWasm64TcgLateRouteBucketsRecentLimit || 96) | 0;
    if (recentLimit > 0) {
      const tcg = globalThis.__qemuWasm64TcgStats || {};
      root.recent.push({
        ...root.last,
        entries: Number(tcg.entries || 0),
        exits: Number(tcg.exits || 0),
        schedules: Number(tcg.schedules || 0),
        timerProgress: Number(tcg.timerProgress || 0),
        guestTimerProgress: Number(tcg.guestTimerProgress || 0),
      });
      while (root.recent.length > recentLimit) {
        root.recent.shift();
      }
    }
    root.updatedAt = now;
});
EM_JS_PRE(int, wasm64_late_route_cstats_js_active,
          (uint64_t observed_count), {
    let enabled = globalThis.__qemuWasm64TcgLateRouteCStatsEnabled;
    if (enabled === undefined) {
      const env = globalThis.__qemuWasm64Env || {};
      enabled = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_LATE_ROUTE_CSTATS || ""));
      globalThis.__qemuWasm64TcgLateRouteCStatsEnabled = !!enabled;
      const thresholdRaw = Number(
        env.QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_HPET_DELTA_THRESHOLD || 18);
      globalThis.__qemuWasm64TcgLateRouteCStatsThreshold =
        Number.isFinite(thresholdRaw) && thresholdRaw > 0
          ? thresholdRaw
          : 18;
    }
    if (!enabled) {
      return 0;
    }
    const observedRaw = typeof observed_count === 'bigint'
      ? Number(observed_count)
      : Number(observed_count);
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = stats.lateRouteCStats || (stats.lateRouteCStats = {
      enabled: true,
      observed: 0,
      activeRecords: 0,
      flushedRecords: 0,
      flushes: 0,
      checks: 0,
      byRoute: {},
      byRouteHelperClass: {},
      byHasInstance: {},
      byCounterBucket: {},
      byHpetDelta: {},
    });
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const threshold =
      Number(globalThis.__qemuWasm64TcgLateRouteCStatsThreshold || 18);
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    const active = !!until && now <= until && hpetDelta >= threshold;

    root.enabled = true;
    root.observed = Number.isFinite(observedRaw)
      ? Math.max(Number(root.observed || 0), observedRaw)
      : Number(root.observed || 0);
    root.checks = Number(root.checks || 0) + 1;
    root.threshold = threshold;
    root.lastHpetDelta = hpetDelta;
    root.active = active;
    root.lastCheckAt = now;
    return active ? 1 : 0;
});
EM_JS_PRE(void, wasm64_late_route_cstats_js_flush,
          (uint64_t observed_count, uint64_t active_records,
           uint64_t flush_count, uint32_t flush_interval, void *counts_ptr), {
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = stats.lateRouteCStats || (stats.lateRouteCStats = {
      enabled: true,
      observed: 0,
      activeRecords: 0,
      flushedRecords: 0,
      flushes: 0,
      checks: 0,
      byRoute: {},
      byRouteHelperClass: {},
      byHasInstance: {},
      byCounterBucket: {},
      byHpetDelta: {},
    });
    const routeNames = [
      'unknown',
      'force-tci',
      'wasm-instance',
      'tci-counter',
      'tci-gc',
      'instantiate-wasm',
      'superblock',
      'trace-runtime',
      'tci-inner-force',
      'tci-inner-counter',
      'tci-inner-wasm-exit',
      'tci-inner-trace-exit',
    ];
    const helperNames = [
      'helper-free',
      'load-mmu-only',
      'store-mmu-only',
      'load-store-mmu-only',
      'mixed-or-other',
    ];
    const counterNames = [
      'negative',
      '0-15',
      '16-63',
      '64-255',
      '256+',
    ];
    const add = (obj, key, value) => {
      const n = Number(value) >>> 0;
      if (!n) {
        return;
      }
      obj[key] = (obj[key] || 0) + n;
    };
    const observedRaw = typeof observed_count === 'bigint'
      ? Number(observed_count)
      : Number(observed_count);
    const activeRaw = typeof active_records === 'bigint'
      ? Number(active_records)
      : Number(active_records);
    const flushRaw = typeof flush_count === 'bigint'
      ? Number(flush_count)
      : Number(flush_count);
    const base = Number(counts_ptr) >>> 2;
    const routeCount = routeNames.length;
    const helperCount = helperNames.length;
    let cursor = base;
    const version = HEAPU32[cursor++];
    let flushed = 0;

    for (let route = 0; route < routeCount; route++) {
      const count = HEAPU32[cursor++];
      flushed += count;
      add(root.byRoute, routeNames[route] || `route-${route}`, count);
    }
    for (let route = 0; route < routeCount; route++) {
      for (let helper = 0; helper < helperCount; helper++) {
        const count = HEAPU32[cursor++];
        add(root.byRouteHelperClass,
            `${routeNames[route] || `route-${route}`}|${helperNames[helper]}`,
            count);
      }
    }
    add(root.byHasInstance, 'no-instance', HEAPU32[cursor++]);
    add(root.byHasInstance, 'instance-present', HEAPU32[cursor++]);
    for (let i = 0; i < counterNames.length; i++) {
      add(root.byCounterBucket, counterNames[i], HEAPU32[cursor++]);
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    add(root.byHpetDelta, String(hpetDelta), flushed);
    root.enabled = true;
    root.version = version;
    root.observed = Number.isFinite(observedRaw)
      ? Math.max(Number(root.observed || 0), observedRaw)
      : Number(root.observed || 0);
    root.activeRecords = Number.isFinite(activeRaw)
      ? Math.max(Number(root.activeRecords || 0), activeRaw)
      : Number(root.activeRecords || 0);
    root.flushedRecords = Number(root.flushedRecords || 0) + flushed;
    root.flushes = Number.isFinite(flushRaw)
      ? Math.max(Number(root.flushes || 0), flushRaw)
      : Number(root.flushes || 0) + 1;
    root.flushInterval = Number(flush_interval) >>> 0;
    root.lastFlushed = flushed;
    root.lastHpetDelta = hpetDelta;
    root.lastFlushAt = Date.now();
});
EM_JS_PRE(void, wasm64_late_route_top_tb_js_stats,
          (void *tb_ptr, uint64_t guest_pc, uint32_t count, uint32_t route,
           uint32_t helper_class, uint32_t helper_flags, int32_t counter,
           uint32_t requires_wasm, uint32_t load_count, uint32_t store_count,
           uint32_t other_count, uint32_t first_kind, uint32_t last_kind,
           uint64_t active_records, uint64_t records, uint64_t flush_count,
           uint32_t capacity, void *import_name_ptr, uint32_t import_name_size,
           uint32_t wasm_size, uint32_t qemu_ld_count,
           uint32_t qemu_st_count, uint32_t qemu_ld_size_mask,
           uint32_t qemu_st_size_mask, void *qemu_ldst_sig_ptr,
           uint32_t qemu_ldst_sig_len, uint32_t qemu_ldst_sig_truncated),
{
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = stats.lateRouteTopTB || (stats.lateRouteTopTB = {
      enabled: true,
      byTb: {},
      byPc: {},
      recent: [],
    });
    const ptrHex = value => {
      const raw = typeof value === 'bigint' ? value :
        BigInt(Math.trunc(Number(value) || 0));
      return `0x${BigInt.asUintN(64, raw).toString(16)}`;
    };
    const routeNames = [
      'unknown',
      'force-tci',
      'wasm-instance',
      'tci-counter',
      'tci-gc',
      'instantiate-wasm',
      'superblock',
      'trace-runtime',
      'tci-inner-force',
      'tci-inner-counter',
      'tci-inner-wasm-exit',
      'tci-inner-trace-exit',
    ];
    const helperNames = [
      'helper-free',
      'load-mmu-only',
      'store-mmu-only',
      'load-store-mmu-only',
      'mixed-or-other',
    ];
    const helperKindNames = [
      'none',
      'load-mmu',
      'store-mmu',
      'other',
    ];
    const memory = new DataView(HEAP8.buffer);
    const nameBase = import_name_ptr ? DEC_PTR(import_name_ptr) : 0;
    const nameCount = import_name_ptr ?
      Math.max(0, Math.floor((Number(import_name_size) >>> 0) / 8)) : 0;
    const helperImportNames = [];
    const nameLimit = Math.min(nameCount, 16);
    for (let i = 0; i < nameLimit; i++) {
      const namePtr = memory.getBigInt64(nameBase + i * 8, true);
      helperImportNames.push(namePtr ? UTF8ToString(DEC_PTR(namePtr)) : "");
    }
    const helperNameSignature = helperImportNames.join('+') +
      (nameCount > nameLimit ? `+...${nameCount - nameLimit}` : "");
    const qemuLdstSig = [];
    const sigBase = qemu_ldst_sig_ptr ? DEC_PTR(qemu_ldst_sig_ptr) : 0;
    const sigLen = Math.min(Number(qemu_ldst_sig_len) >>> 0, 16);
    const qemuSizeNames = ['8', '16', '32', '64', '128'];
    for (let i = 0; i < sigLen; i++) {
      const raw = memory.getBigUint64(sigBase + i * 8, true);
      const kind = Number(raw & 0xffn);
      const mop = Number((raw >> 8n) & 0xffn);
      const addrReg = Number((raw >> 16n) & 0xffn);
      const auxReg = Number((raw >> 24n) & 0xffn);
      const offset = Number((raw >> 32n) & 0xffffffffn);
      const size = mop & 7;
      qemuLdstSig.push({
        kind: kind === 1 ? 'ld' : kind === 2 ? 'st' : `kind-${kind}`,
        mop,
        size,
        sizeBits: qemuSizeNames[size] || String(size),
        addrReg,
        auxReg,
        offset,
      });
    }
    const tbKey = ptrHex(tb_ptr);
    const pcKey = ptrHex(guest_pc);
    const hits = Number(count) >>> 0;
    const now = Date.now();
    const routeName = routeNames[Number(route) >>> 0] ||
      `route-${Number(route) >>> 0}`;
    const helperName = helperNames[Number(helper_class) >>> 0] ||
      `helper-${Number(helper_class) >>> 0}`;
    const update = (map, key) => {
      const entry = map[key] || (map[key] = {
        count: 0,
        route: routeName,
        helperClass: helperName,
        helperAccessFlags: Number(helper_flags) >>> 0,
        requiresWasm: !!Number(requires_wasm),
        loadHelpers: Number(load_count) >>> 0,
        storeHelpers: Number(store_count) >>> 0,
        otherHelpers: Number(other_count) >>> 0,
        firstHelperKind: helperKindNames[Number(first_kind) >>> 0] ||
          `kind-${Number(first_kind) >>> 0}`,
        lastHelperKind: helperKindNames[Number(last_kind) >>> 0] ||
          `kind-${Number(last_kind) >>> 0}`,
        helperNameCount: nameCount,
        helperNames: helperImportNames,
        helperNameSignature,
        wasmSize: Number(wasm_size) >>> 0,
        qemuLdCount: Number(qemu_ld_count) >>> 0,
        qemuStCount: Number(qemu_st_count) >>> 0,
        qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0,
        qemuStSizeMask: Number(qemu_st_size_mask) >>> 0,
        qemuLdstSig,
        qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated),
      });
      entry.count += hits;
      entry.lastCount = hits;
      entry.helperNameCount = nameCount;
      entry.helperNames = helperImportNames;
      entry.helperNameSignature = helperNameSignature;
      entry.wasmSize = Number(wasm_size) >>> 0;
      entry.qemuLdCount = Number(qemu_ld_count) >>> 0;
      entry.qemuStCount = Number(qemu_st_count) >>> 0;
      entry.qemuLdSizeMask = Number(qemu_ld_size_mask) >>> 0;
      entry.qemuStSizeMask = Number(qemu_st_size_mask) >>> 0;
      entry.qemuLdstSig = qemuLdstSig;
      entry.qemuLdstSigTruncated = !!Number(qemu_ldst_sig_truncated);
      entry.counter = Number(counter) | 0;
      entry.updatedAt = now;
      return entry;
    };
    const tbEntry = update(root.byTb, tbKey);
    const pcEntry = update(root.byPc, pcKey);
    root.enabled = true;
    root.route = routeName;
    root.helperClass = helperName;
    root.capacity = Number(capacity) >>> 0;
    root.records = typeof records === 'bigint' ? Number(records) :
      Number(records);
    root.activeRecords = typeof active_records === 'bigint'
      ? Number(active_records) : Number(active_records);
    root.flushes = typeof flush_count === 'bigint'
      ? Number(flush_count) : Number(flush_count);
    root.last = {
      tb: tbKey,
      pc: pcKey,
      count: hits,
      route: routeName,
      helperClass: helperName,
      requiresWasm: !!Number(requires_wasm),
      loadHelpers: Number(load_count) >>> 0,
      storeHelpers: Number(store_count) >>> 0,
      otherHelpers: Number(other_count) >>> 0,
      firstHelperKind: tbEntry.firstHelperKind,
      lastHelperKind: pcEntry.lastHelperKind,
      helperNameCount: nameCount,
      helperNames: helperImportNames,
      helperNameSignature,
      wasmSize: Number(wasm_size) >>> 0,
      qemuLdCount: Number(qemu_ld_count) >>> 0,
      qemuStCount: Number(qemu_st_count) >>> 0,
      qemuLdSizeMask: Number(qemu_ld_size_mask) >>> 0,
      qemuStSizeMask: Number(qemu_st_size_mask) >>> 0,
      qemuLdstSig,
      qemuLdstSigTruncated: !!Number(qemu_ldst_sig_truncated),
      activeRecords: root.activeRecords,
      at: now,
    };
    root.recent.push(root.last);
    while (root.recent.length > 64) {
      root.recent.shift();
    }
    root.updatedAt = now;
});
EM_JS_PRE(void, wasm64_late_route_control_js_stats,
          (uint32_t route, uint32_t helper_class, uint64_t active_records,
           uint64_t exits, uint32_t min_active_records,
           uint32_t exit_interval), {
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = stats.lateRouteControl || (stats.lateRouteControl = {
      enabled: true,
      exits: 0,
      byRoute: {},
      byHelperClass: {},
      recent: [],
    });
    const routeNames = [
      'unknown',
      'force-tci',
      'wasm-instance',
      'tci-counter',
      'tci-gc',
      'instantiate-wasm',
      'superblock',
      'trace-runtime',
      'tci-inner-force',
      'tci-inner-counter',
      'tci-inner-wasm-exit',
      'tci-inner-trace-exit',
    ];
    const helperNames = [
      'helper-free',
      'load-mmu-only',
      'store-mmu-only',
      'load-store-mmu-only',
      'mixed-or-other',
    ];
    const routeName = routeNames[Number(route) >>> 0] ||
      `route-${Number(route) >>> 0}`;
    const helperName = helperNames[Number(helper_class) >>> 0] ||
      `helper-${Number(helper_class) >>> 0}`;
    const activeRaw = typeof active_records === 'bigint'
      ? Number(active_records)
      : Number(active_records);
    const exitsRaw = typeof exits === 'bigint' ? Number(exits) : Number(exits);
    const now = Date.now();

    root.enabled = true;
    root.exits++;
    root.totalExits = Number.isFinite(exitsRaw)
      ? Math.max(Number(root.totalExits || 0), exitsRaw)
      : Number(root.totalExits || 0);
    root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1;
    root.byHelperClass[helperName] =
      (root.byHelperClass[helperName] || 0) + 1;
    root.minActiveRecords = Number(min_active_records) >>> 0;
    root.exitInterval = Number(exit_interval) >>> 0;
    root.last = {
      route: routeName,
      helperClass: helperName,
      activeRecords: activeRaw,
      exits: exitsRaw,
      at: now,
    };
    root.recent.push(root.last);
    while (root.recent.length > 64) {
      root.recent.shift();
    }
    root.updatedAt = now;
});
EM_JS_PRE(void, wasm64_same_tb_loop_js_stats,
          (void *tb_ptr, uint32_t count, uint32_t route, uint64_t guest_pc,
           uint32_t helper_flags), {
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const loops = Number(count) >>> 0;
    stats.sameTbLoopReturns = (stats.sameTbLoopReturns || 0) + 1;
    stats.sameTbLoopIterations = (stats.sameTbLoopIterations || 0) + loops;
    stats.sameTbLoopLast = loops;
    stats.sameTbLoopAt = Date.now();
    const env = globalThis.__qemuWasm64Env || {};
    if (!Number(env.QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS || 0)) {
        return;
    }
    const ptrHex = value => {
      const raw = typeof value === 'bigint' ? value :
        BigInt(Math.trunc(Number(value) || 0));
      const bigint = BigInt.asUintN(64, raw);
      return `0x${bigint.toString(16)}`;
    };
    const helperAccessClassFromFlags = flags => {
      const value = Number(flags) >>> 0;
      if (!value) {
        return 'helper-free';
      }
      const hasLoad = (value & 2) !== 0;
      const hasStore = (value & 4) !== 0;
      const hasOther = (value & 8) !== 0;
      if (hasLoad && !hasStore && !hasOther) {
        return 'load-mmu-only';
      }
      if (hasStore && !hasLoad && !hasOther) {
        return 'store-mmu-only';
      }
      if ((hasLoad || hasStore) && !hasOther) {
        return 'load-store-mmu-only';
      }
      return 'mixed-or-other';
    };
    const root = stats.sameTbLoopPcStats ||
      (stats.sameTbLoopPcStats = {
        enabled: true,
        samples: 0,
        returns: 0,
        iterations: 0,
        unique: 0,
        droppedNewPc: 0,
        byGuestPc: {},
        recent: [],
      });
    const limitRaw = Number(
      env.QEMU_WASM64_TCG_SAME_TB_LOOP_PC_STATS_LIMIT || 64);
    const limit = Number.isFinite(limitRaw) && limitRaw > 0 ? limitRaw : 64;
    const guestPcHex = ptrHex(guest_pc);
    let entry = root.byGuestPc[guestPcHex];
    if (!entry) {
      if (root.unique >= limit) {
        root.droppedNewPc = (root.droppedNewPc || 0) + 1;
      } else {
        entry = root.byGuestPc[guestPcHex] = {
          returns: 0,
          iterations: 0,
          maxLoops: 0,
          helperAccessFlags: Number(helper_flags) >>> 0,
          helperAccessClass: helperAccessClassFromFlags(helper_flags),
          tbPtr: ptrHex(tb_ptr),
          route: Number(route) >>> 0,
        };
        root.unique++;
      }
    }
    root.samples++;
    root.returns++;
    root.iterations += loops;
    root.last = {
      guestPc: guestPcHex,
      tbPtr: ptrHex(tb_ptr),
      route: Number(route) >>> 0,
      loops,
      helperAccessFlags: Number(helper_flags) >>> 0,
      helperAccessClass: helperAccessClassFromFlags(helper_flags),
      at: Date.now(),
    };
    if (entry) {
      entry.returns++;
      entry.iterations += loops;
      entry.maxLoops = Math.max(entry.maxLoops || 0, loops);
      entry.lastRoute = Number(route) >>> 0;
      entry.lastAt = root.last.at;
      entry.lastLoops = loops;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const tcg = globalThis.__qemuWasm64TcgStats || {};
    root.recent.push({
      guestPc: guestPcHex,
      route: Number(route) >>> 0,
      loops,
      hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0),
      entries: Number(tcg.entries || 0),
      schedules: Number(tcg.schedules || 0),
      guestTimerProgress: Number(tcg.guestTimerProgress || 0),
      at: root.last.at,
    });
    if (root.recent.length > 128) {
      root.recent.shift();
    }
    root.updatedAt = root.last.at;
});
EM_JS_PRE(void, wasm64_selected_pc_loop_js_stats,
          (uint32_t count, uint32_t route, uint64_t guest_pc,
           uint32_t helper_flags, void *tb_ptr, uint32_t header_flags,
           int32_t counter, uint32_t wasm_size, uint32_t import_size,
           void *import_name_ptr, uint32_t import_name_size,
           uint32_t trace_exec_count, uint32_t trace_direct_goto_count,
           uint32_t trace_hot_count, uint64_t trace_last_next_pc,
           uint32_t superblock_chain_len, uint32_t superblock_helper_flags,
           uint32_t superblock_entry_call_count,
           uint32_t load_imports, uint32_t store_imports,
           uint32_t other_imports, uint32_t first_import_kind,
           uint32_t last_import_kind), {
    const pcRaw = typeof guest_pc === 'bigint' ? guest_pc :
      BigInt(Math.trunc(Number(guest_pc) || 0));
    const pc = BigInt.asUintN(64, pcRaw);
    let key = null;
    let hex = null;
    if (pc === 0x7df4495510e0n) {
        key = 'pc5510e0';
        hex = '0x7df4495510e0';
    } else if (pc === 0x7df4495b1120n) {
        key = 'pc5b1120';
        hex = '0x7df4495b1120';
    } else if (pc === 0x7df4495b11ban) {
        key = 'pc5b11ba';
        hex = '0x7df4495b11ba';
    } else if (pc === 0x7df4495b11cfn) {
        key = 'pc5b11cf';
        hex = '0x7df4495b11cf';
    } else if (pc === 0x7df4495b11ddn) {
        key = 'pc5b11dd';
        hex = '0x7df4495b11dd';
    } else if (pc === 0x7df4495b1210n) {
        key = 'pc5b1210';
        hex = '0x7df4495b1210';
    } else if (pc === 0x7df4495b1265n) {
        key = 'pc5b1265';
        hex = '0x7df4495b1265';
    } else if (pc === 0xfffff80030dd19c0n) {
        key = 'pc30dd19c0';
        hex = '0xfffff80030dd19c0';
    } else if (pc === 0x7ff8856867d0n) {
        key = 'pc56867d0';
        hex = '0x7ff8856867d0';
    }
    if (!key) {
        return;
    }

    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const env = globalThis.__qemuWasm64Env || {};
    const ptrHex = value => {
        const raw = typeof value === 'bigint' ? value :
          BigInt(Math.trunc(Number(value) || 0));
        return '0x' + BigInt.asUintN(64, raw).toString(16);
    };
    const helperAccessClassFromFlags = flags => {
        const value = Number(flags) >>> 0;
        if (!value) {
            return 'helper-free';
        }
        const hasLoad = (value & 2) !== 0;
        const hasStore = (value & 4) !== 0;
        const hasOther = (value & 8) !== 0;
        if (hasLoad && !hasStore && !hasOther) {
            return 'load-mmu-only';
        }
        if (hasStore && !hasLoad && !hasOther) {
            return 'store-mmu-only';
        }
        if ((hasLoad || hasStore) && !hasOther) {
            return 'load-store-mmu-only';
        }
        return 'mixed-or-other';
    };
    const importKindName = kind => {
        switch (Number(kind) >>> 0) {
        case 0:
            return 'none';
        case 1:
            return 'load-mmu';
        case 2:
            return 'store-mmu';
        case 3:
            return 'other';
        default:
            return `kind-${Number(kind) >>> 0}`;
        }
    };
    const tbFingerprintEnabled = /^(1|true|on|yes)$/i.test(String(
      env.QEMU_WASM64_TCG_SELECTED_PC_TB_FINGERPRINT || ""));
    const readImportNamesSample = () => {
        if (!tbFingerprintEnabled) {
            return undefined;
        }
        const bytes = Number(import_name_size) >>> 0;
        if (!import_name_ptr || !bytes) {
            return [];
        }
        const memory = new DataView(HEAP8.buffer);
        const count = Math.min(Math.floor(bytes / 8), 8);
        const base = DEC_PTR(import_name_ptr);
        const names = [];
        for (let i = 0; i < count; i++) {
            const namePtr = memory.getBigInt64(base + i * 8, true);
            names.push(namePtr ? UTF8ToString(DEC_PTR(namePtr)) : null);
        }
        return names;
    };
    const makeTbFingerprint = () => {
        if (!tbFingerprintEnabled) {
            return null;
        }
        return {
          tbPtr: ptrHex(tb_ptr),
          headerFlags: Number(header_flags) >>> 0,
          counter: Number(counter) | 0,
          wasmSize: Number(wasm_size) >>> 0,
          importSize: Number(import_size) >>> 0,
          importNameSize: Number(import_name_size) >>> 0,
          helperAccessClass: helperAccessClassFromFlags(helper_flags),
          importCounts: {
            loadMmu: Number(load_imports) >>> 0,
            storeMmu: Number(store_imports) >>> 0,
            other: Number(other_imports) >>> 0,
          },
          importKinds: {
            first: importKindName(first_import_kind),
            last: importKindName(last_import_kind),
          },
          importNamesSample: readImportNamesSample(),
          trace: {
            execCount: Number(trace_exec_count) >>> 0,
            directGotoCount: Number(trace_direct_goto_count) >>> 0,
            hotCount: Number(trace_hot_count) >>> 0,
            lastNextPc: ptrHex(trace_last_next_pc),
          },
          superblock: {
            chainLen: Number(superblock_chain_len) >>> 0,
            helperAccessFlags: Number(superblock_helper_flags) >>> 0,
            helperAccessClass:
              helperAccessClassFromFlags(superblock_helper_flags),
            entryCallCount: Number(superblock_entry_call_count) >>> 0,
          },
        };
    };
    const makeExactSnapshot = () => {
        const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
        const exact = wasmTb.postdiffExactProbe || {};
        return {
          pc5510e0: Number(exact.pc5510e0Enter || 0),
          pc5b1120: Number(exact.pc5b1120Enter || 0),
          pc5b11dd: Number(exact.pc5b11ddEnter || 0),
        };
    };
    const loops = Number(count) >>> 0;
    const now = Date.now();
    const tbFingerprint = makeTbFingerprint();
    const exactSnapshot = makeExactSnapshot();
    const root = stats.selectedPcLoopStats ||
      (stats.selectedPcLoopStats = {
        enabled: true,
        samples: 0,
        returns: 0,
        iterations: 0,
        byPc: {},
        trackedPcs: [],
        trail: [],
      });
    if (!root.trackedPcs) {
        root.trackedPcs = [];
    }
    if (root.trackedPcs.indexOf(key) < 0) {
        root.trackedPcs.push(key);
    }
    let entry = root.byPc[key];
    if (!entry) {
        entry = root.byPc[key] = {
          guestPc: hex,
          returns: 0,
          iterations: 0,
          maxLoops: 0,
        };
    }
    if (!root.firstAt) {
        root.firstAt = now;
    }
    if (!entry.firstAt) {
        entry.firstAt = now;
        entry.firstRoute = Number(route) >>> 0;
        entry.firstLoops = loops;
        entry.firstExact = exactSnapshot;
        if (tbFingerprint) {
            entry.firstTb = tbFingerprint;
        }
    }
    root.samples++;
    root.returns++;
    root.iterations += loops;
    root.last = {
      key,
      guestPc: hex,
      route: Number(route) >>> 0,
      loops,
      helperAccessFlags: Number(helper_flags) >>> 0,
      exact: exactSnapshot,
      at: now,
    };
    if (tbFingerprint) {
        root.last.tb = tbFingerprint;
    }
    root.updatedAt = now;
    root.lastAt = now;
    entry.returns++;
    entry.iterations += loops;
    entry.maxLoops = Math.max(entry.maxLoops || 0, loops);
    entry.lastRoute = Number(route) >>> 0;
    entry.lastLoops = loops;
    entry.lastAt = now;
    entry.lastExact = exactSnapshot;
    entry.helperAccessFlags = Number(helper_flags) >>> 0;
    if (tbFingerprint) {
        entry.lastTb = tbFingerprint;
        root.tbFingerprintEnabled = true;
    }
    if (key === 'pc56867d0' &&
        /^(1|true|on|yes)$/i.test(String(
          env.QEMU_WASM64_TCG_SELECTED_PC56867D0_CROSSING_STATS || ""))) {
        const parseThresholds = value => {
            const raw = String(value || "512,1024,1536,2048,4096");
            const out = [];
            for (const part of raw.split(',')) {
                const item = Number(part.trim());
                if (Number.isFinite(item) && item > 0) {
                    out.push(Math.min(item, 0x7fffffff) >>> 0);
                }
            }
            return out.length ? [...new Set(out)].sort((a, b) => a - b) :
              [512, 1024, 1536, 2048, 4096];
        };
        const crossings = root.pc56867d0Crossings ||
          (root.pc56867d0Crossings = {});
        const thresholds = parseThresholds(
          env.QEMU_WASM64_TCG_SELECTED_PC56867D0_CROSSING_THRESHOLDS);
        const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
        const exact = wasmTb.postdiffExactProbe || {};
        const state = wasmTb.postdiffStateContract || {};
        const hpet = globalThis.__qemuWasm64HpetStats || {};
        const selectedLastAt = Number(root.lastAt || 0);
        const stateLastAt = Number((state.last && state.last.at) ||
          state.updatedAt || 0);
        const tailLastAt = Math.max(selectedLastAt, stateLastAt);
        const adaptive =
          globalThis.__qemuWasm64StateBoundaryAdaptiveBurst || {};
        for (const threshold of thresholds) {
            const thresholdKey = String(threshold);
            if (entry.returns >= threshold && !crossings[thresholdKey]) {
                crossings[thresholdKey] = {
                  at: now,
                  threshold,
                  returns: entry.returns,
                  iterations: entry.iterations,
                  route: Number(route) >>> 0,
                  loops,
                  helperAccessFlags: Number(helper_flags) >>> 0,
                  entries: Number(stats.entries || 0),
                  schedules: Number(stats.schedules || 0),
                  guestTimerProgress: Number(stats.guestTimerProgress || 0),
                  hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0),
                  exact: {
                    pc5510e0Enter: Number(exact.pc5510e0Enter || 0),
                    pc5b1120Enter: Number(exact.pc5b1120Enter || 0),
                    pc5b11ddEnter: Number(exact.pc5b11ddEnter || 0),
                  },
                  tb: tbFingerprint,
                  tail: {
                    selectedLastAt,
                    stateLastAt,
                    tailLastAt,
                    tailIdleMs: tailLastAt > 0 ? now - tailLastAt : 0,
                  },
                  adaptive: {
                    phase: String(adaptive.phase || ""),
                    used: Number(adaptive.used || 0),
                    totalUsed: Number(adaptive.totalUsed || 0),
                    cooldown: Number(adaptive.cooldown || 0),
                    cycles: Number(adaptive.cycles || 0),
                    seenWindow: !!adaptive.seenWindow,
                    firstPc5510e0: Number(adaptive.firstPc5510e0 || 0),
                    firstPc5b1120: Number(adaptive.firstPc5b1120 || 0),
                    firstPc5b11dd: Number(adaptive.firstPc5b11dd || 0),
                  },
                };
                root.pc56867d0CrossingLast = crossings[thresholdKey];
            }
        }
    }
    const intervalRaw = Number(
      env.QEMU_WASM64_TCG_SELECTED_PC_LOOP_TRAIL_INTERVAL_MS || 1000);
    const trailIntervalMs =
      Number.isFinite(intervalRaw) && intervalRaw >= 0 ? intervalRaw : 1000;
    const maxRaw = Number(
      env.QEMU_WASM64_TCG_SELECTED_PC_LOOP_TRAIL_MAX || 96);
    const trailMax =
      Math.max(1, Math.min(512, Number.isFinite(maxRaw) ? maxRaw : 96));
    if (!root.lastTrailAt || now - root.lastTrailAt >= trailIntervalMs) {
        const compact = name => {
            const item = root.byPc[name];
            return item ? {
              returns: item.returns,
              iterations: item.iterations,
              lastAt: item.lastAt,
              lastLoops: item.lastLoops,
              firstExact: item.firstExact,
              lastExact: item.lastExact,
              lastTb: item.lastTb ? {
                tbPtr: item.lastTb.tbPtr,
                counter: item.lastTb.counter,
                helperAccessClass: item.lastTb.helperAccessClass,
                importCounts: item.lastTb.importCounts,
                trace: item.lastTb.trace,
              } : undefined,
            } : null;
        };
        const trailByPc = {};
        for (const name of [
          'pc5510e0', 'pc5b1120', 'pc5b11ba', 'pc5b11cf', 'pc5b11dd',
          'pc5b1210', 'pc5b1265', 'pc30dd19c0', 'pc56867d0'
        ]) {
            trailByPc[name] = compact(name);
        }
        root.trail.push({
          at: now,
          key,
          route: Number(route) >>> 0,
          loops,
          returns: root.returns,
          iterations: root.iterations,
          entries: Number(stats.entries || 0),
          schedules: Number(stats.schedules || 0),
          guestTimerProgress: Number(stats.guestTimerProgress || 0),
          exact: exactSnapshot,
          byPc: trailByPc,
        });
        root.lastTrailAt = now;
        while (root.trail.length > trailMax) {
            root.trail.shift();
            root.trailDropped = (root.trailDropped || 0) + 1;
        }
    }
});
EM_JS_PRE(void, wasm64_trace_js_stats,
          (void *from_tb, void *to_tb, uint32_t source, uint32_t hits,
           uint32_t exec_count, uint32_t direct_count, uint32_t flags,
           uint32_t min_hits), {
    const env = globalThis.__qemuWasm64Env || {};
    const sourceNames = [
      'unknown',
      'tci-goto-tb',
      'tci-goto-ptr',
      'wasm-next',
    ];
    const ptrHex = value => {
      const bigint = typeof value === 'bigint' ? value :
        BigInt(Math.trunc(Number(value) || 0));
      return '0x' + bigint.toString(16);
    };
    const maxChains = Math.max(16, Math.min(4096,
      Number(env.QEMU_WASM64_TRACE_STATS_MAX_CHAINS || 256) || 256));
    const sourceName = sourceNames[Number(source) >>> 0] || 'unknown';
    const fromHex = ptrHex(from_tb);
    const toHex = ptrHex(to_tb);
    const stats = globalThis.__qemuWasm64TraceStats ||
      (globalThis.__qemuWasm64TraceStats = {
        enabled: true,
        samples: 0,
        hotSamples: 0,
        droppedChains: 0,
        maxHotCount: 0,
        minHits: Number(min_hits) >>> 0,
        bySource: {},
        chains: {},
        chainKeys: [],
        recent: [],
      });
    const sample = {
      from: fromHex,
      to: toHex,
      source: sourceName,
      hits: Number(hits) >>> 0,
      execCount: Number(exec_count) >>> 0,
      directGotoCount: Number(direct_count) >>> 0,
      flags: Number(flags) >>> 0,
      helperBoundary: !!((Number(flags) >>> 0) & 2),
      at: Date.now(),
    };
    const key = fromHex + '>' + toHex;
    let chain = stats.chains[key];

    stats.samples++;
    stats.minHits = Number(min_hits) >>> 0;
    stats.bySource[sourceName] = (stats.bySource[sourceName] || 0) + 1;
    if (sample.hits >= stats.minHits) {
      stats.hotSamples++;
    }
    stats.maxHotCount = Math.max(stats.maxHotCount || 0, sample.hits);
    if (!chain) {
      if (stats.chainKeys.length < maxChains) {
        chain = stats.chains[key] = {
          from: fromHex,
          to: toHex,
          source: sourceName,
          samples: 0,
        };
        stats.chainKeys.push(key);
      } else {
        stats.droppedChains++;
      }
    }
    if (chain) {
      chain.samples++;
      chain.hits = sample.hits;
      chain.execCount = sample.execCount;
      chain.directGotoCount = sample.directGotoCount;
      chain.flags = sample.flags;
      chain.helperBoundary = sample.helperBoundary;
      chain.updatedAt = sample.at;
    }
    stats.last = sample;
    stats.recent.push(sample);
    if (stats.recent.length > 128) {
      stats.recent.shift();
    }
    stats.updatedAt = sample.at;
});
EM_JS_PRE(void, wasm64_trace_dispatch_js_stats,
          (uint32_t tbs, uint32_t reason), {
    const reasonNames = [
      'unknown',
      'max-tbs',
      'no-instance',
      'helper-boundary',
      'host-event',
      'exit',
      'cold-chain',
      'max-us',
    ];
    const stats = globalThis.__qemuWasm64TraceStats ||
      (globalThis.__qemuWasm64TraceStats = {
        enabled: true,
        samples: 0,
        hotSamples: 0,
        droppedChains: 0,
        maxHotCount: 0,
        bySource: {},
        chains: {},
        chainKeys: [],
        recent: [],
      });
    const name = reasonNames[Number(reason) >>> 0] || 'unknown';
    const count = Number(tbs) >>> 0;
    stats.dispatches = (stats.dispatches || 0) + 1;
    stats.dispatchedTbs = (stats.dispatchedTbs || 0) + count;
    stats.maxDispatchTbs = Math.max(stats.maxDispatchTbs || 0, count);
    stats.dispatchByReason = stats.dispatchByReason || {};
    stats.dispatchByReason[name] = (stats.dispatchByReason[name] || 0) + 1;
    stats.lastDispatch = { tbs: count, reason: name, at: Date.now() };
    stats.updatedAt = stats.lastDispatch.at;
});

EM_JS_PRE(void, wasm64_trace_runtime_probe_js_stats,
          (uint32_t reason, uint32_t flags, uint32_t hits,
           uint32_t has_instance), {
    const reasonNames = [
      'unknown',
      'disabled',
      'no-tb',
      'helper-boundary-entry',
      'cold-entry',
      'no-next-entry',
      'max-tbs-disabled',
      'no-instance-entry',
      'start',
      'instantiated',
      'post-input-disabled',
    ];
    const stats = globalThis.__qemuWasm64TraceStats ||
      (globalThis.__qemuWasm64TraceStats = {
        enabled: true,
        samples: 0,
        hotSamples: 0,
        droppedChains: 0,
        maxHotCount: 0,
        bySource: {},
        chains: {},
        chainKeys: [],
        recent: [],
      });
    const name = reasonNames[Number(reason) >>> 0] || 'unknown';
    stats.runtimeProbeTotal = (stats.runtimeProbeTotal || 0) + 1;
    stats.runtimeProbeByReason = stats.runtimeProbeByReason || {};
    stats.runtimeProbeByReason[name] =
      (stats.runtimeProbeByReason[name] || 0) + 1;
    stats.runtimeLastProbe = {
      reason: name,
      flags: Number(flags) >>> 0,
      hits: Number(hits) >>> 0,
      hasInstance: !!Number(has_instance),
      at: Date.now(),
    };
    stats.updatedAt = stats.runtimeLastProbe.at;
});

EM_JS_PRE(void, wasm64_superblock_candidate_js_stats,
          (uint32_t reason, uint32_t source, uint32_t chain_len,
           uint32_t helper_tb_count, uint32_t import_tb_count,
           uint32_t instantiated_tb_count, uint32_t missing_instance_count,
           uint32_t total_imports, uint32_t unique_helpers,
           uint32_t helper_overflow, uint32_t wasm_bytes,
           uint32_t entry_hits, uint32_t min_hits, uint32_t flags_mask), {
    const reasonNames = [
      'unknown',
      'max-tbs',
      'no-next',
      'cold-chain',
      'cycle',
      'no-tb',
    ];
    const sourceNames = [
      'unknown',
      'tci-goto-tb',
      'tci-goto-ptr',
      'wasm-next',
    ];
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockCandidates ||
      (stats.superblockCandidates = {
        enabled: true,
        samples: 0,
        totalTbs: 0,
        totalWasmBytes: 0,
        totalImports: 0,
        totalUniqueHelpers: 0,
        totalHelperBoundaryTbs: 0,
        totalImportTbs: 0,
        totalInstantiatedTbs: 0,
        totalMissingInstanceTbs: 0,
        maxTbs: 0,
        maxUniqueHelpers: 0,
        maxImports: 0,
        byReason: {},
        bySource: {},
        byLength: {},
        byUniqueHelpers: {},
        byHelperTbCount: {},
        byImportTbCount: {},
        recent: [],
      });
    const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown';
    const sourceName = sourceNames[Number(source) >>> 0] || 'unknown';
    const len = Number(chain_len) >>> 0;
    const imports = Number(total_imports) >>> 0;
    const unique = Number(unique_helpers) >>> 0;
    const helperTbs = Number(helper_tb_count) >>> 0;
    const importTbs = Number(import_tb_count) >>> 0;
    const sample = {
      reason: reasonName,
      source: sourceName,
      tbs: len,
      helperTbs,
      noHelperTbs: len >= helperTbs ? len - helperTbs : 0,
      importTbs,
      noImportTbs: len >= importTbs ? len - importTbs : 0,
      instantiatedTbs: Number(instantiated_tb_count) >>> 0,
      missingInstanceTbs: Number(missing_instance_count) >>> 0,
      imports,
      uniqueHelpers: unique,
      helperOverflow: Number(helper_overflow) >>> 0,
      wasmBytes: Number(wasm_bytes) >>> 0,
      entryHits: Number(entry_hits) >>> 0,
      minHits: Number(min_hits) >>> 0,
      flagsMask: Number(flags_mask) >>> 0,
      at: Date.now(),
    };
    const lengthKey = String(len);
    const uniqueKey = unique <= 4 ? String(unique) :
      unique <= 8 ? '5-8' :
      unique <= 16 ? '9-16' :
      unique <= 32 ? '17-32' : '33+';
    const helperKey = String(helperTbs);
    const importTbKey = String(importTbs);
    const lengthEntry = root.byLength[lengthKey] ||
      (root.byLength[lengthKey] = { samples: 0 });
    const uniqueEntry = root.byUniqueHelpers[uniqueKey] ||
      (root.byUniqueHelpers[uniqueKey] = { samples: 0 });
    const helperEntry = root.byHelperTbCount[helperKey] ||
      (root.byHelperTbCount[helperKey] = { samples: 0 });
    const importTbEntry = root.byImportTbCount[importTbKey] ||
      (root.byImportTbCount[importTbKey] = { samples: 0 });

    root.samples++;
    root.totalTbs += len;
    root.totalWasmBytes += sample.wasmBytes;
    root.totalImports += imports;
    root.totalUniqueHelpers += unique;
    root.totalHelperBoundaryTbs += helperTbs;
    root.totalImportTbs += importTbs;
    root.totalInstantiatedTbs += sample.instantiatedTbs;
    root.totalMissingInstanceTbs += sample.missingInstanceTbs;
    root.maxTbs = Math.max(root.maxTbs || 0, len);
    root.maxUniqueHelpers = Math.max(root.maxUniqueHelpers || 0, unique);
    root.maxImports = Math.max(root.maxImports || 0, imports);
    root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1;
    root.bySource[sourceName] = (root.bySource[sourceName] || 0) + 1;
    lengthEntry.samples++;
    lengthEntry.imports = (lengthEntry.imports || 0) + imports;
    lengthEntry.uniqueHelpers = (lengthEntry.uniqueHelpers || 0) + unique;
    lengthEntry.wasmBytes = (lengthEntry.wasmBytes || 0) + sample.wasmBytes;
    uniqueEntry.samples++;
    uniqueEntry.tbs = (uniqueEntry.tbs || 0) + len;
    uniqueEntry.imports = (uniqueEntry.imports || 0) + imports;
    helperEntry.samples++;
    helperEntry.tbs = (helperEntry.tbs || 0) + len;
    helperEntry.uniqueHelpers = (helperEntry.uniqueHelpers || 0) + unique;
    importTbEntry.samples++;
    importTbEntry.tbs = (importTbEntry.tbs || 0) + len;
    importTbEntry.uniqueHelpers = (importTbEntry.uniqueHelpers || 0) + unique;
    importTbEntry.imports = (importTbEntry.imports || 0) + imports;
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 64) {
      root.recent.shift();
    }
    root.updatedAt = sample.at;
});

EM_JS_PRE(void, wasm64_superblock_plan_js_stats,
          (uint32_t reason, uint32_t source, uint32_t chain_len,
           uint32_t import_tb_count, uint32_t instantiated_tb_count,
           uint32_t missing_instance_count, uint32_t total_imports,
           uint32_t unique_helpers, uint32_t helper_overflow,
           uint32_t wasm_bytes, uint32_t entry_hits, uint32_t min_hits,
           uint32_t max_tbs, uint32_t max_unique_helpers,
           uint32_t max_missing_tbs, uint32_t max_imports,
           uint32_t max_wasm_bytes), {
    const reasonNames = [
      'unknown',
      'max-tbs',
      'no-next',
      'cold-chain',
      'cycle',
      'no-tb',
      'unique-limit',
      'missing-limit',
      'import-limit',
      'bytes-limit',
      'store-helper-split',
      'unknown-missing-helper-split',
      'non-store-helper-split',
      'store-helper-needs-checkpoint',
      'store-helper-chain-limit',
    ];
    const sourceNames = [
      'unknown',
      'tci-goto-tb',
      'tci-goto-ptr',
      'wasm-next',
    ];
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockPlans ||
      (stats.superblockPlans = {
        enabled: true,
        samples: 0,
        multiTbSamples: 0,
        singleTbSamples: 0,
        emptySamples: 0,
        totalTbs: 0,
        totalWasmBytes: 0,
        totalImports: 0,
        totalUniqueHelpers: 0,
        totalImportTbs: 0,
        totalInstantiatedTbs: 0,
        totalMissingInstanceTbs: 0,
        maxObservedTbs: 0,
        maxObservedUniqueHelpers: 0,
        maxObservedImports: 0,
        byReason: {},
        bySource: {},
        byLength: {},
        byUniqueHelpers: {},
        byMissingTbs: {},
        byImportTbCount: {},
        recent: [],
      });
    const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown';
    const sourceName = sourceNames[Number(source) >>> 0] || 'unknown';
    const len = Number(chain_len) >>> 0;
    const imports = Number(total_imports) >>> 0;
    const unique = Number(unique_helpers) >>> 0;
    const missing = Number(missing_instance_count) >>> 0;
    const importTbs = Number(import_tb_count) >>> 0;
    const sample = {
      reason: reasonName,
      source: sourceName,
      tbs: len,
      importTbs,
      noImportTbs: len >= importTbs ? len - importTbs : 0,
      instantiatedTbs: Number(instantiated_tb_count) >>> 0,
      missingInstanceTbs: missing,
      imports,
      uniqueHelpers: unique,
      helperOverflow: Number(helper_overflow) >>> 0,
      wasmBytes: Number(wasm_bytes) >>> 0,
      entryHits: Number(entry_hits) >>> 0,
      minHits: Number(min_hits) >>> 0,
      limits: {
        maxTbs: Number(max_tbs) >>> 0,
        maxUniqueHelpers: Number(max_unique_helpers) >>> 0,
        maxMissingTbs: Number(max_missing_tbs) >>> 0,
        maxImports: Number(max_imports) >>> 0,
        maxWasmBytes: Number(max_wasm_bytes) >>> 0,
      },
      at: Date.now(),
    };
    const lengthKey = String(len);
    const uniqueKey = unique <= 4 ? String(unique) :
      unique <= 8 ? '5-8' :
      unique <= 16 ? '9-16' :
      unique <= 32 ? '17-32' : '33+';
    const missingKey = String(missing);
    const importTbKey = String(importTbs);
    const lengthEntry = root.byLength[lengthKey] ||
      (root.byLength[lengthKey] = { samples: 0 });
    const uniqueEntry = root.byUniqueHelpers[uniqueKey] ||
      (root.byUniqueHelpers[uniqueKey] = { samples: 0 });
    const missingEntry = root.byMissingTbs[missingKey] ||
      (root.byMissingTbs[missingKey] = { samples: 0 });
    const importTbEntry = root.byImportTbCount[importTbKey] ||
      (root.byImportTbCount[importTbKey] = { samples: 0 });

    root.samples++;
    if (len >= 2) {
      root.multiTbSamples++;
    } else if (len === 1) {
      root.singleTbSamples++;
    } else {
      root.emptySamples++;
    }
    root.totalTbs += len;
    root.totalWasmBytes += sample.wasmBytes;
    root.totalImports += imports;
    root.totalUniqueHelpers += unique;
    root.totalImportTbs += importTbs;
    root.totalInstantiatedTbs += sample.instantiatedTbs;
    root.totalMissingInstanceTbs += missing;
    root.maxObservedTbs = Math.max(root.maxObservedTbs || 0, len);
    root.maxObservedUniqueHelpers =
      Math.max(root.maxObservedUniqueHelpers || 0, unique);
    root.maxObservedImports = Math.max(root.maxObservedImports || 0, imports);
    root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1;
    root.bySource[sourceName] = (root.bySource[sourceName] || 0) + 1;
    lengthEntry.samples++;
    lengthEntry.imports = (lengthEntry.imports || 0) + imports;
    lengthEntry.uniqueHelpers = (lengthEntry.uniqueHelpers || 0) + unique;
    lengthEntry.missingTbs = (lengthEntry.missingTbs || 0) + missing;
    lengthEntry.wasmBytes = (lengthEntry.wasmBytes || 0) + sample.wasmBytes;
    uniqueEntry.samples++;
    uniqueEntry.tbs = (uniqueEntry.tbs || 0) + len;
    uniqueEntry.imports = (uniqueEntry.imports || 0) + imports;
    uniqueEntry.missingTbs = (uniqueEntry.missingTbs || 0) + missing;
    missingEntry.samples++;
    missingEntry.tbs = (missingEntry.tbs || 0) + len;
    missingEntry.imports = (missingEntry.imports || 0) + imports;
    importTbEntry.samples++;
    importTbEntry.tbs = (importTbEntry.tbs || 0) + len;
    importTbEntry.uniqueHelpers = (importTbEntry.uniqueHelpers || 0) + unique;
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 64) {
      root.recent.shift();
    }
    root.updatedAt = sample.at;
});

EM_JS_PRE(void*, wasm64_superblock_build_js,
          (uint32_t reason, uint32_t source, uint32_t chain_len,
           void *tb_ptrs_begin, void *wasm_ptrs_begin,
           void *wasm_sizes_begin, void *guest_pcs_begin,
           void *import_ptrs_begin, void *import_sizes_begin,
           void *import_name_ptrs_begin, void *import_name_sizes_begin,
           uint32_t missing_instance_count, uint32_t total_imports,
           uint32_t unique_helpers, uint32_t wasm_bytes,
           uint32_t entry_hits, uint32_t min_hits, uint32_t lookup_only,
           uint32_t run_tbs_offset), {
    const reasonNames = [
      'unknown',
      'max-tbs',
      'no-next',
      'cold-chain',
      'cycle',
      'no-tb',
      'unique-limit',
      'missing-limit',
      'import-limit',
      'bytes-limit',
      'store-helper-split',
      'unknown-missing-helper-split',
      'non-store-helper-split',
      'store-helper-needs-checkpoint',
      'store-helper-chain-limit',
    ];
    const sourceNames = [
      'unknown',
      'tci-goto-tb',
      'tci-goto-ptr',
      'wasm-next',
    ];
    const env = globalThis.__qemuWasm64Env || {};
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockBuilds ||
      (stats.superblockBuilds = {
        enabled: true,
        candidates: 0,
        attempted: 0,
        cacheHits: 0,
        skippedTooShort: 0,
        skippedAttemptLimit: 0,
        parseFail: 0,
        validateOk: 0,
        validateFail: 0,
        compileOk: 0,
        compileFail: 0,
        instantiateOk: 0,
        instantiateFail: 0,
        totalTbs: 0,
        totalInputWasmBytes: 0,
        totalFusedBytes: 0,
        totalValidateMs: 0,
        totalCompileMs: 0,
        totalInstantiateMs: 0,
        maxFusedBytes: 0,
        byOutcome: {},
        byReason: {},
        byLength: {},
        recent: [],
      });
    if (!root._cache) {
      Object.defineProperty(root, '_cache', {
        value: new Map(),
        enumerable: false,
      });
    }
    if (!root._funcMeta) {
      Object.defineProperty(root, '_funcMeta', {
        value: new Map(),
        enumerable: false,
      });
    }

    function asBool(value, fallback) {
      if (value === undefined || value === null || value === "") {
        return fallback;
      }
      return !/^(0|false|off|no)$/i.test(String(value));
    }

    function parsePcRanges(raw) {
      const ranges = [];
      if (raw === undefined || raw === null || String(raw).trim() === "") {
        return ranges;
      }
      for (const part of String(raw).split(/[;,]/)) {
        const text = part.trim();
        if (!text) {
          continue;
        }
        let pieces = text.split("..");
        if (pieces.length !== 2) {
          pieces = text.split("-");
        }
        if (pieces.length !== 2) {
          continue;
        }
        let low;
        let high;
        try {
          low = BigInt(pieces[0].trim());
          high = BigInt(pieces[1].trim());
        } catch {
          continue;
        }
        if (low <= high) {
          ranges.push({ low, high, text });
        }
      }
      return ranges;
    }

    function findPcRangeMatch(pc, ranges) {
      if (!pc || !ranges.length) {
        return null;
      }
      let value;
      try {
        value = BigInt(pc);
      } catch {
        return null;
      }
      for (const range of ranges) {
        if (value >= range.low && value <= range.high) {
          return range;
        }
      }
      return null;
    }

    function normalizeGuestPcText(pc) {
      if (pc === undefined || pc === null || String(pc).trim() === "") {
        return "0x0";
      }
      try {
        return `0x${BigInt(String(pc).trim()).toString(16)}`;
      } catch {
        return String(pc).trim().toLowerCase();
      }
    }

    function moduleGuestPcSignature(pcs) {
      return (pcs || []).map(normalizeGuestPcText).join(">");
    }

    function parseChainSignatures(raw) {
      const signatures = new Set();
      if (raw === undefined || raw === null || String(raw).trim() === "") {
        return signatures;
      }
      for (const part of String(raw).split(";")) {
        const text = part.trim();
        if (!text) {
          continue;
        }
        const pcs = text.split(/[>|,]/).map(item => item.trim())
          .filter(Boolean);
        const signature = moduleGuestPcSignature(pcs);
        if (signature) {
          signatures.add(signature);
        }
      }
      return signatures;
    }

    const helperWeightStats = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS, false);
    const helperTraceEnabled = asBool(
      env.QEMU_WASM64_SUPERBLOCK_HELPER_TRACE, false);
    const inlineCheckpointStatsEnabled = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_CHECKPOINT_STATS, false);
    const storeSafeOnly = asBool(
      env.QEMU_WASM64_SUPERBLOCK_EXEC_STORE_SAFE_ONLY, false);
    const allowLoadMmuOnlyHelpers = asBool(
      env.QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_LOAD_MMU_ONLY_HELPERS, false);
    const userLoadMmuOnlyCallLimit = Math.max(0, Math.min(1000000,
      Number(env.QEMU_WASM64_SUPERBLOCK_EXEC_USER_LOAD_MMU_ONLY_CALL_LIMIT ||
             0) || 0));
    const denyModulePcRanges = parsePcRanges(
      env.QEMU_WASM64_SUPERBLOCK_EXEC_DENY_MODULE_PC_RANGES);
    const allowChainSignatures = parseChainSignatures(
      env.QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_CHAIN_SIGNATURES);
    const storeHelperCheckpoint =
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL, false) ||
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL, false);
    const disableAfterStoreHelper = asBool(
      env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_STORE_HELPER, false);
    const exitAfterStoreHelper = asBool(
      env.QEMU_WASM64_SUPERBLOCK_EXIT_AFTER_STORE_HELPER, false);

    function limitedKey(rootObj, key) {
      const maxKeys = Math.max(1, Math.min(2048,
        Number(env.QEMU_WASM64_SUPERBLOCK_BUILD_HELPER_STATS_MAX_KEYS || 256)
          || 256));
      if (rootObj[key] || Object.keys(rootObj).length < maxKeys) {
        return key;
      }
      return '__overflow__';
    }

    function bumpWeighted(rootObj, key, sample) {
      key = limitedKey(rootObj, key || 'unknown');
      const entry = rootObj[key] || (rootObj[key] = {
        samples: 0,
        totalTbs: 0,
        totalImports: 0,
        totalUniqueHelpers: 0,
        totalWasmBytes: 0,
        totalEntryHits: 0,
        byOutcome: {},
        byLength: {},
      });
      const outcome = sample.outcome || 'unknown';
      const lengthKey = String(sample.tbs || 0);
      entry.samples++;
      entry.totalTbs += sample.tbs || 0;
      entry.totalImports += sample.imports || 0;
      entry.totalUniqueHelpers += sample.uniqueHelpers || 0;
      entry.totalWasmBytes += sample.wasmBytes || 0;
      entry.totalEntryHits += sample.entryHits || 0;
      entry.byOutcome[outcome] = (entry.byOutcome[outcome] || 0) + 1;
      entry.byLength[lengthKey] = (entry.byLength[lengthKey] || 0) + 1;
      entry.last = {
        outcome,
        tbs: sample.tbs || 0,
        imports: sample.imports || 0,
        uniqueHelpers: sample.uniqueHelpers || 0,
        entryHits: sample.entryHits || 0,
        at: sample.at,
      };
    }

    function summarizeHelpers(modules) {
      const unique = new Map();
      let totalHelperImports = 0;
      let helperTbCount = 0;
      let mmu = 0;
      let cc = 0;
      let simd = 0;
      let loadMmu = 0;
      let storeMmu = 0;
      let nonStore = 0;
      for (const mod of modules) {
        let tbHasHelper = false;
        for (const rawName of mod.helperNames || []) {
          const name = rawName || 'unknown';
          if (!name) {
            continue;
          }
          totalHelperImports++;
          tbHasHelper = true;
          unique.set(name, (unique.get(name) || 0) + 1);
          const isStoreMmu = /^helper_st.*_mmu$/.test(name);
          const isLoadMmu = /^helper_ld.*_mmu$/.test(name);
          if (isStoreMmu) {
            storeMmu++;
          } else {
            nonStore++;
          }
          if (isLoadMmu) {
            loadMmu++;
          }
          if (/_mmu$|_mmu_|mmu/i.test(name)) {
            mmu++;
          } else if (/^cc_|cc_compute/i.test(name)) {
            cc++;
          } else if (/gvec|xmm|sse|mmx|pshuf|pack|punpck/i.test(name)) {
            simd++;
          }
        }
        if (tbHasHelper) {
          helperTbCount++;
        }
      }
      const names = Array.from(unique.keys()).sort();
      const classes = [];
      if (mmu) {
        classes.push('mmu');
      }
      if (cc) {
        classes.push('cc');
      }
      if (simd) {
        classes.push('simd');
      }
      if (classes.length === 0 && names.length) {
        classes.push('helper');
      }
      let helperAccessClass = 'none';
      if (names.length) {
        if (storeMmu && !nonStore) {
          helperAccessClass = 'store-mmu-only';
        } else if (loadMmu && !storeMmu && nonStore === loadMmu) {
          helperAccessClass = 'load-mmu-only';
        } else if (loadMmu && storeMmu) {
          helperAccessClass = 'load+store-mmu';
        } else if (storeMmu) {
          helperAccessClass = 'store-mixed';
        } else if (loadMmu) {
          helperAccessClass = 'load-mixed';
        } else {
          helperAccessClass = classes.join('+') || 'helper';
        }
      }
      return {
        helperClass: classes.join('+') || 'none',
        helperAccessClass,
        helperTbCount,
        totalHelperImports,
        mmuHelpers: mmu,
        loadMmuHelpers: loadMmu,
        storeMmuHelpers: storeMmu,
        nonStoreHelpers: nonStore,
        ccHelpers: cc,
        simdHelpers: simd,
        helperNames: names.slice(0, 8),
        helperNameOverflow: Math.max(0, names.length - 8),
        helperChainKey: names.slice(0, 8).join('|') || 'none',
      };
    }

    function recordHelperWeights(sample) {
      if (!helperWeightStats || !sample.helperNames) {
        return;
      }
      const weights = root.helperWeights || (root.helperWeights = {
        byClass: {},
        byHelper: {},
        byChain: {},
      });
      bumpWeighted(weights.byClass, sample.helperClass || 'none', sample);
      bumpWeighted(weights.byChain, sample.helperChainKey || 'none', sample);
      for (const name of sample.helperNames) {
        bumpWeighted(weights.byHelper, name || 'unknown', sample);
      }
      if (sample.helperNameOverflow) {
        bumpWeighted(weights.byHelper, '__helper_name_overflow__', sample);
      }
    }

    function timingAggregate(map, key, totalMs, phases) {
      const entry = map[key] || (map[key] = {
        samples: 0,
        totalMs: 0,
        maxMs: 0,
        phases: {},
      });
      entry.samples++;
      entry.totalMs += totalMs;
      entry.maxMs = Math.max(entry.maxMs || 0, totalMs);
      for (const [name, ms] of Object.entries(phases)) {
        entry.phases[name] = (entry.phases[name] || 0) + ms;
      }
      return entry;
    }

    function recordTimingDetail(sample) {
      if (!timingDetailEnabled) {
        return;
      }
      timingMark('finalize');
      const totalMs = performance.now() - timingStart;
      const phases = {};
      for (const [name, ms] of Object.entries(timingPhases)) {
        phases[name] = Math.round(ms * 1000) / 1000;
      }
      sample.timingTotalMs = Math.round(totalMs * 1000) / 1000;
      sample.timingDetailMs = phases;
      const detail = root.timingDetail || (root.timingDetail = {
        enabled: true,
        samples: 0,
        totalMs: 0,
        maxMs: 0,
        phases: {},
        byOutcome: {},
        byReason: {},
        byLength: {},
        recent: [],
      });
      detail.samples++;
      detail.totalMs += totalMs;
      detail.maxMs = Math.max(detail.maxMs || 0, totalMs);
      for (const [name, ms] of Object.entries(timingPhases)) {
        detail.phases[name] = (detail.phases[name] || 0) + ms;
      }
      timingAggregate(detail.byOutcome, sample.outcome || 'unknown',
                      totalMs, timingPhases);
      timingAggregate(detail.byReason, sample.reason || 'unknown',
                      totalMs, timingPhases);
      timingAggregate(detail.byLength, String(sample.tbs || 0),
                      totalMs, timingPhases);
      detail.last = {
        outcome: sample.outcome || 'unknown',
        reason: sample.reason || 'unknown',
        tbs: sample.tbs || 0,
        totalMs: sample.timingTotalMs,
        phases,
        at: sample.at,
      };
      detail.recent.push(detail.last);
      if (detail.recent.length > 32) {
        detail.recent.shift();
      }
    }

    function asyncifyStateName(state) {
      if (state === Asyncify.State.Normal) {
        return 'normal';
      }
      if (state === Asyncify.State.Unwinding) {
        return 'unwinding';
      }
      if (state === Asyncify.State.Rewinding) {
        return 'rewinding';
      }
      return String(state);
    }

    function bumpCount(map, key) {
      map[key] = (map[key] || 0) + 1;
    }

    function createHelperTrace(sample) {
      if (!helperTraceEnabled) {
        return null;
      }
      return {
        key: sample.key || null,
        calls: 0,
        throws: 0,
        uChecks: 0,
        uZero: 0,
        uNonZero: 0,
	        helperStopChecks: 0,
	        helperStopHits: 0,
	        retaddrMapped: 0,
	        retaddrUnmapped: 0,
	        ctxSnapshots: 0,
	        ctxMissing: 0,
	        ctxTbPtrChanged: 0,
	        ctxDoInitChanged: 0,
	        ctxRunTbsChanged: 0,
	        byName: {},
	        asyncBefore: {},
	        asyncAfter: {},
	        byRetaddrTb: {},
	        byRetaddrWasmTb: {},
	        byCtxDoInitBefore: {},
	        byCtxDoInitAfter: {},
	        recent: [],
	      };
	    }

    function traceHelperEvent(trace, event) {
      if (!trace) {
        return;
      }
      trace.recent.push(event);
      if (trace.recent.length > 32) {
        trace.recent.shift();
      }
      trace.updatedAt = Date.now();
    }

    function snapshotHelperTrace(trace) {
      if (!trace) {
        return null;
      }
      return {
        key: trace.key,
        calls: trace.calls,
        throws: trace.throws,
        uChecks: trace.uChecks,
        uZero: trace.uZero,
        uNonZero: trace.uNonZero,
	        helperStopChecks: trace.helperStopChecks || 0,
	        helperStopHits: trace.helperStopHits || 0,
	        retaddrMapped: trace.retaddrMapped || 0,
	        retaddrUnmapped: trace.retaddrUnmapped || 0,
	        ctxSnapshots: trace.ctxSnapshots || 0,
	        ctxMissing: trace.ctxMissing || 0,
	        ctxTbPtrChanged: trace.ctxTbPtrChanged || 0,
	        ctxDoInitChanged: trace.ctxDoInitChanged || 0,
	        ctxRunTbsChanged: trace.ctxRunTbsChanged || 0,
	        byName: { ...trace.byName },
	        asyncBefore: { ...trace.asyncBefore },
	        asyncAfter: { ...trace.asyncAfter },
	        byRetaddrTb: { ...trace.byRetaddrTb },
	        byRetaddrWasmTb: { ...trace.byRetaddrWasmTb },
	        byCtxDoInitBefore: { ...trace.byCtxDoInitBefore },
	        byCtxDoInitAfter: { ...trace.byCtxDoInitAfter },
	        recent: trace.recent.slice(-16),
	        updatedAt: trace.updatedAt || null,
	      };
	    }

    function u32(value) {
      const out = [];
      let v = Number(value) >>> 0;
      do {
        let b = v & 0x7f;
        v >>>= 7;
        if (v) {
          b |= 0x80;
        }
        out.push(b);
      } while (v);
      return out;
    }

    function i64(value) {
      const out = [];
      let v = BigInt(value);
      for (;;) {
        let b = Number(v & 0x7fn);
        v >>= 7n;
        const sign = (b & 0x40) !== 0;
        const done = (v === 0n && !sign) || (v === -1n && sign);
        if (!done) {
          b |= 0x80;
        }
        out.push(b);
        if (done) {
          return out;
        }
      }
    }

    function str(value) {
      const out = [];
      value = String(value);
      for (let i = 0; i < value.length; i++) {
        const c = value.charCodeAt(i);
        if (c < 0x80) {
          out.push(c);
        } else if (c < 0x800) {
          out.push(0xc0 | (c >> 6), 0x80 | (c & 0x3f));
        } else {
          out.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 0x3f),
                   0x80 | (c & 0x3f));
        }
      }
      return [...u32(out.length), ...out];
    }

    function section(id, payload) {
      return [id, ...u32(payload.length), ...payload];
    }

    function vec(items) {
      const out = [...u32(items.length)];
      for (const item of items) {
        out.push(...item);
      }
      return out;
    }

    function readU32(bytes, offset) {
      let value = 0;
      let shift = 0;
      let pos = offset;
      for (;;) {
        if (pos >= bytes.length) {
          throw new Error('truncated leb');
        }
        const b = bytes[pos++];
        value += (b & 0x7f) * Math.pow(2, shift);
        if ((b & 0x80) === 0) {
          return { value: value >>> 0, offset: pos };
        }
        shift += 7;
      }
    }

    function copyLeb(body, state, out) {
      for (;;) {
        if (state.pos >= body.length) {
          throw new Error('truncated immediate');
        }
        const b = body[state.pos++];
        out.push(b);
        if ((b & 0x80) === 0) {
          return;
        }
      }
    }

    function copyMemarg(body, state, out) {
      copyLeb(body, state, out);
      copyLeb(body, state, out);
    }

    function typeKey(type) {
      return type.join(',');
    }

    function readAscii(bytes, start, size) {
      let out = "";
      for (let i = 0; i < size; i++) {
        out += String.fromCharCode(bytes[start + i]);
      }
      return out;
    }

    function parseTypeEntry(bytes, offset) {
      let pos = offset;
      if (bytes[pos++] !== 0x60) {
        throw new Error('unsupported type form');
      }
      let r = readU32(bytes, pos);
      pos = r.offset + r.value;
      r = readU32(bytes, pos);
      pos = r.offset + r.value;
      return pos;
    }

    function parseImportEntry(bytes, offset) {
      let pos = offset;
      let r = readU32(bytes, pos);
      const moduleStart = r.offset;
      pos = moduleStart + r.value;
      const module = readAscii(bytes, moduleStart, r.value);
      r = readU32(bytes, pos);
      const nameStart = r.offset;
      pos = nameStart + r.value;
      const name = readAscii(bytes, nameStart, r.value);
      const kind = bytes[pos++];
      let typeIndex = null;
      if (kind === 0) {
        r = readU32(bytes, pos);
        typeIndex = r.value;
        pos = r.offset;
      } else if (kind === 2) {
        r = readU32(bytes, pos);
        const flags = r.value;
        pos = r.offset;
        r = readU32(bytes, pos);
        pos = r.offset;
        if (flags & 1) {
          r = readU32(bytes, pos);
          pos = r.offset;
        }
      } else {
        throw new Error(`unsupported import kind ${kind}`);
      }
      return { offset: pos, module, name, kind, typeIndex };
    }

    function skipConstExpr(bytes, offset) {
      const state = { pos: offset };
      for (;;) {
        if (state.pos >= bytes.length) {
          throw new Error('truncated const expr');
        }
        const op = bytes[state.pos++];
        if (op === 0x0b) {
          return state.pos;
        } else if (op === 0x23 || op === 0x41 || op === 0x42 ||
                   op === 0xd0) {
          const tmp = [];
          copyLeb(bytes, state, tmp);
        } else if (op === 0x43) {
          state.pos += 4;
        } else if (op === 0x44) {
          state.pos += 8;
        } else {
          throw new Error(`unsupported const expr opcode ${op}`);
        }
      }
    }

    function parseGlobalEntry(bytes, offset) {
      let pos = offset;
      pos += 2;
      return skipConstExpr(bytes, pos);
    }

    function parseModule(bytes) {
      const b = Array.from(bytes, byte => byte & 0xff);
      if (b.slice(0, 8).join(',') !== '0,97,115,109,1,0,0,0') {
        throw new Error('not a wasm module');
      }
      const sections = new Map();
      let pos = 8;
      while (pos < b.length) {
        const id = b[pos++];
        const size = readU32(b, pos);
        const start = size.offset;
        const end = start + size.value;
        if (end > b.length) {
          throw new Error('section exceeds module');
        }
        if (id !== 0) {
          sections.set(id, b.slice(start, end));
        }
        pos = end;
      }
      if (!sections.has(1) || !sections.has(2) || !sections.has(3) ||
          !sections.has(10)) {
        throw new Error('missing required section');
      }

      const typePayload = sections.get(1);
      let r = readU32(typePayload, 0);
      pos = r.offset;
      const types = [];
      for (let i = 0; i < r.value; i++) {
        const start = pos;
        pos = parseTypeEntry(typePayload, pos);
        types.push(typePayload.slice(start, pos));
      }

      const importPayload = sections.get(2);
      r = readU32(importPayload, 0);
      pos = r.offset;
      const imports = [];
      let funcIndex = 0;
      let helperOrdinal = 0;
      for (let i = 0; i < r.value; i++) {
        const start = pos;
        const parsed = parseImportEntry(importPayload, pos);
        pos = parsed.offset;
        const entry = { ...parsed, raw: importPayload.slice(start, pos) };
        if (entry.kind === 0) {
          entry.funcIndex = funcIndex++;
          if (!(entry.module === 'helper' && entry.name === 'u')) {
            entry.helperOrdinal = helperOrdinal++;
          }
        }
        imports.push(entry);
      }

      const functionPayload = sections.get(3);
      r = readU32(functionPayload, 0);
      pos = r.offset;
      const functions = [];
      for (let i = 0; i < r.value; i++) {
        const typeIndex = readU32(functionPayload, pos);
        functions.push(typeIndex.value);
        pos = typeIndex.offset;
      }

      const codePayload = sections.get(10);
      r = readU32(codePayload, 0);
      pos = r.offset;
      const codes = [];
      for (let i = 0; i < r.value; i++) {
        const bodySize = readU32(codePayload, pos);
        const start = bodySize.offset;
        const end = start + bodySize.value;
        if (end > codePayload.length) {
          throw new Error('code body exceeds section');
        }
        codes.push(codePayload.slice(start, end));
        pos = end;
      }
      if (functions.length !== codes.length) {
        throw new Error('function/code count mismatch');
      }

      const globals = [];
      if (sections.has(6)) {
        const globalPayload = sections.get(6);
        r = readU32(globalPayload, 0);
        pos = r.offset;
        for (let i = 0; i < r.value; i++) {
          const start = pos;
          pos = parseGlobalEntry(globalPayload, pos);
          globals.push(globalPayload.slice(start, pos));
        }
      }

      return {
        types, imports, functions, codes, globals,
        funcImportCount: funcIndex,
      };
    }

    function rewriteCodeBody(body, mapCall, mapGlobal) {
      const out = [];
      let pos = 0;
      let r = readU32(body, pos);
      out.push(...u32(r.value));
      pos = r.offset;
      for (let i = 0; i < r.value; i++) {
        const count = readU32(body, pos);
        out.push(...body.slice(pos, count.offset));
        out.push(body[count.offset]);
        pos = count.offset + 1;
      }
      const state = { pos };
      while (state.pos < body.length) {
        const op = body[state.pos++];
        out.push(op);
        if (op === 0x02 || op === 0x03 || op === 0x04) {
          out.push(body[state.pos++]);
        } else if (op === 0x0c || op === 0x0d) {
          copyLeb(body, state, out);
        } else if (op === 0x0e) {
          const count = readU32(body, state.pos);
          out.push(...u32(count.value));
          state.pos = count.offset;
          for (let i = 0; i <= count.value; i++) {
            copyLeb(body, state, out);
          }
        } else if (op === 0x10 || op === 0x12) {
          const old = readU32(body, state.pos);
          out.push(...u32(mapCall(old.value)));
          state.pos = old.offset;
        } else if (op === 0x11 || op === 0x13) {
          copyLeb(body, state, out);
          copyLeb(body, state, out);
        } else if (op >= 0x20 && op <= 0x22) {
          copyLeb(body, state, out);
        } else if (op === 0x23 || op === 0x24) {
          const old = readU32(body, state.pos);
          out.push(...u32(mapGlobal(old.value)));
          state.pos = old.offset;
        } else if (op === 0x25 || op === 0x26) {
          copyLeb(body, state, out);
        } else if (op >= 0x28 && op <= 0x3e) {
          copyMemarg(body, state, out);
        } else if (op === 0x3f || op === 0x40) {
          copyLeb(body, state, out);
        } else if (op === 0x41 || op === 0x42) {
          copyLeb(body, state, out);
        } else if (op === 0x43) {
          out.push(...body.slice(state.pos, state.pos + 4));
          state.pos += 4;
        } else if (op === 0x44) {
          out.push(...body.slice(state.pos, state.pos + 8));
          state.pos += 8;
        } else if (op === 0xd0) {
          copyLeb(body, state, out);
        } else if (op === 0xd2) {
          const old = readU32(body, state.pos);
          out.push(...u32(mapCall(old.value)));
          state.pos = old.offset;
        } else if (op === 0xfc) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          if (sub.value === 8 || sub.value === 10) {
            copyLeb(body, state, out);
            copyLeb(body, state, out);
          } else if (sub.value === 9 || sub.value === 11 ||
                     (sub.value >= 15 && sub.value <= 17)) {
            copyLeb(body, state, out);
          } else if (sub.value === 12 || sub.value === 14) {
            copyLeb(body, state, out);
            copyLeb(body, state, out);
          } else if (sub.value === 13) {
            copyLeb(body, state, out);
          }
        } else if (op === 0xfd) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          if (sub.value <= 11 || sub.value === 92 || sub.value === 93) {
            copyMemarg(body, state, out);
          } else if (sub.value >= 84 && sub.value <= 91) {
            copyMemarg(body, state, out);
            out.push(body[state.pos++]);
          } else if (sub.value === 12) {
            out.push(...body.slice(state.pos, state.pos + 16));
            state.pos += 16;
          } else if (sub.value === 13) {
            out.push(...body.slice(state.pos, state.pos + 16));
            state.pos += 16;
          } else if ((sub.value >= 21 && sub.value <= 34) ||
                     (sub.value >= 94 && sub.value <= 98)) {
            out.push(body[state.pos++]);
          }
        } else if (op === 0xfe) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          copyMemarg(body, state, out);
        }
      }
      return out;
    }

    function parseBodyLocals(body) {
      let pos = 0;
      const localCount = readU32(body, pos);
      pos = localCount.offset;
      const groups = [];
      let total = 0;
      for (let i = 0; i < localCount.value; i++) {
        const count = readU32(body, pos);
        const type = body[count.offset];
        if (type === undefined) {
          throw new Error('truncated local decl');
        }
        groups.push({ count: count.value, type });
        total += count.value;
        pos = count.offset + 1;
      }
      if (body[body.length - 1] !== 0x0b) {
        throw new Error('missing function end');
      }
      return { groups, total, codeStart: pos, codeEnd: body.length - 1 };
    }

    function localGroupsKey(groups) {
      return groups.map(group => `${group.count}:${group.type}`).join(',');
    }

    function encodeLocalGroups(groups) {
      const out = [...u32(groups.length)];
      for (const group of groups) {
        out.push(...u32(group.count), group.type);
      }
      return out;
    }

    function rewriteInlineBodyCode(body, mapCall, mapGlobal, resultLocalIndex) {
      const locals = parseBodyLocals(body);
      const out = [];
      const state = { pos: locals.codeStart };
      let depth = 0;
      while (state.pos < locals.codeEnd) {
        const opPos = state.pos;
        const op = body[state.pos++];
        if (op === 0x0f) {
          out.push(0x21, ...u32(resultLocalIndex),
                   0x0c, ...u32(depth));
          continue;
        }
        out.push(op);
        if (op === 0x02 || op === 0x03 || op === 0x04) {
          out.push(body[state.pos++]);
          depth++;
        } else if (op === 0x05) {
          /* else has no immediate and keeps the same control depth. */
        } else if (op === 0x0b) {
          if (depth === 0) {
            throw new Error(`unbalanced inline end pos ${opPos}`);
          }
          depth--;
        } else if (op === 0x0c || op === 0x0d) {
          copyLeb(body, state, out);
        } else if (op === 0x0e) {
          const count = readU32(body, state.pos);
          out.push(...u32(count.value));
          state.pos = count.offset;
          for (let i = 0; i <= count.value; i++) {
            copyLeb(body, state, out);
          }
        } else if (op === 0x10) {
          const old = readU32(body, state.pos);
          out.push(...u32(mapCall(old.value)));
          state.pos = old.offset;
        } else if (op === 0x12 || op === 0xd2) {
          throw new Error(`unsupported inline opcode ${op} pos ${opPos}`);
        } else if (op === 0x11 || op === 0x13) {
          copyLeb(body, state, out);
          copyLeb(body, state, out);
        } else if (op >= 0x20 && op <= 0x22) {
          copyLeb(body, state, out);
        } else if (op === 0x23 || op === 0x24) {
          const old = readU32(body, state.pos);
          out.push(...u32(mapGlobal(old.value)));
          state.pos = old.offset;
        } else if (op === 0x25 || op === 0x26) {
          copyLeb(body, state, out);
        } else if (op >= 0x28 && op <= 0x3e) {
          copyMemarg(body, state, out);
        } else if (op === 0x3f || op === 0x40) {
          copyLeb(body, state, out);
        } else if (op === 0x41 || op === 0x42) {
          copyLeb(body, state, out);
        } else if (op === 0x43) {
          out.push(...body.slice(state.pos, state.pos + 4));
          state.pos += 4;
        } else if (op === 0x44) {
          out.push(...body.slice(state.pos, state.pos + 8));
          state.pos += 8;
        } else if (op === 0xd0) {
          copyLeb(body, state, out);
        } else if (op === 0xfc) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          if (sub.value === 8 || sub.value === 10) {
            copyLeb(body, state, out);
            copyLeb(body, state, out);
          } else if (sub.value === 9 || sub.value === 11 ||
                     (sub.value >= 15 && sub.value <= 17)) {
            copyLeb(body, state, out);
          } else if (sub.value === 12 || sub.value === 14) {
            copyLeb(body, state, out);
            copyLeb(body, state, out);
          } else if (sub.value === 13) {
            copyLeb(body, state, out);
          }
        } else if (op === 0xfd) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          if (sub.value <= 11 || sub.value === 92 || sub.value === 93) {
            copyMemarg(body, state, out);
          } else if (sub.value >= 84 && sub.value <= 91) {
            copyMemarg(body, state, out);
            out.push(body[state.pos++]);
          } else if (sub.value === 12 || sub.value === 13) {
            out.push(...body.slice(state.pos, state.pos + 16));
            state.pos += 16;
          } else if ((sub.value >= 21 && sub.value <= 34) ||
                     (sub.value >= 94 && sub.value <= 98)) {
            out.push(body[state.pos++]);
          }
        } else if (op === 0xfe) {
          const sub = readU32(body, state.pos);
          out.push(...u32(sub.value));
          state.pos = sub.offset;
          copyMemarg(body, state, out);
        }
      }
      if (depth !== 0) {
        throw new Error(`unbalanced inline body depth ${depth}`);
      }
      return out;
    }

    function bodyWithSize(body) {
      return [...u32(body.length), ...body];
    }

	    function makeDispatcherBody(functionIndices, expectedNextPtrs,
	                                ctxDoInitOffset, ctxRunTbsOffset,
	                                dispatcherOptions) {
	      const directBlockInit = dispatcherOptions.directBlockInit === true;
	      const blockGlobalIndices = dispatcherOptions.blockGlobalIndices || [];
	      const helperCheckIndex = dispatcherOptions.helperCheckIndex ?? null;
	      const ctxCaptureIndex = dispatcherOptions.ctxCaptureIndex ?? null;
	      const body = [0x01, 0x01, 0x7e];
      const storeDoInit = value => {
        if (!ctxDoInitOffset) {
          return;
        }
        body.push(
          0x20, 0x00,
          0x41, Number(value) & 1,
          0x36, 0x02, ...u32(ctxDoInitOffset),
        );
      };
      if (directBlockInit && blockGlobalIndices.length !== functionIndices.length) {
        throw new Error('missing block global indices');
      }
	      if (directBlockInit) {
	        storeDoInit(0);
	      }
	      if (ctxCaptureIndex !== null) {
	        body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex));
	      }
	      for (let i = 0; i < functionIndices.length; i++) {
        if (directBlockInit) {
          body.push(0x42, 0x00, 0x24, ...u32(blockGlobalIndices[i]));
        }
        body.push(0x20, 0x00, 0x10, ...u32(functionIndices[i]), 0x21, 0x01);
        if (ctxRunTbsOffset) {
          body.push(
            0x20, 0x00,
            0x20, 0x00,
            0x28, 0x02, ...u32(ctxRunTbsOffset),
            0x41, 0x01,
            0x6a,
            0x36, 0x02, ...u32(ctxRunTbsOffset),
          );
        }
        if (ctxCaptureIndex !== null) {
          body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex));
        }
        if (helperCheckIndex !== null) {
          body.push(
            0x10, ...u32(helperCheckIndex),
            0x04, 0x40,
            0x20, 0x01,
            0x0f,
            0x0b,
          );
        }
        if (i + 1 < functionIndices.length) {
          body.push(
            0x20, 0x00,
            0x29, 0x00, 0x00,
            0x42, ...i64(expectedNextPtrs[i]),
            0x52,
            0x04, 0x40,
            ...(directBlockInit ? [
              0x20, 0x00,
              0x41, 0x01,
              0x36, 0x02, ...u32(ctxDoInitOffset),
            ] : []),
            0x20, 0x01,
            0x0f,
            0x0b,
          );
          if (!directBlockInit) {
            storeDoInit(1);
          }
        }
      }
      if (directBlockInit) {
        storeDoInit(1);
      }
      body.push(0x20, 0x01, 0x0b);
      return body;
    }

	    function makeInlineDispatcherBody(inlineCodes, localGroups,
	                                      resultLocalIndex, expectedNextPtrs,
	                                      ctxDoInitOffset, ctxRunTbsOffset,
	                                      dispatcherOptions) {
	      const directBlockInit = dispatcherOptions.directBlockInit === true;
	      const blockGlobalIndices = dispatcherOptions.blockGlobalIndices || [];
	      const helperCheckIndex = dispatcherOptions.helperCheckIndex ?? null;
	      const ctxCaptureIndex = dispatcherOptions.ctxCaptureIndex ?? null;
	      const returnOnResumeCurrent =
	        dispatcherOptions.returnOnResumeCurrent === true;
	      const checkpointStatsIndex =
	        dispatcherOptions.checkpointStatsIndex ?? null;
	      const advanceResumeCurrentToNextTb =
	        returnOnResumeCurrent &&
	        dispatcherOptions.advanceResumeCurrentToNextTb === true;
	      const advanceResumeCurrentClearResult =
	        advanceResumeCurrentToNextTb &&
	        dispatcherOptions.advanceResumeCurrentClearResult === true;
	      const consumeResumeCurrent =
	        dispatcherOptions.consumeResumeCurrent === true;
	      const consumeResumeCurrentMax = Math.max(1, Math.min(64,
	        Number(dispatcherOptions.consumeResumeCurrentMax || 8) || 8));
	      const consumeResumeCurrentRequireSameTb =
	        consumeResumeCurrent &&
	        dispatcherOptions.consumeResumeCurrentRequireSameTb === true;
	      const consumeResumeCurrentResetDoInit =
	        consumeResumeCurrent &&
	        dispatcherOptions.consumeResumeCurrentResetDoInit === true;
	      const currentTbPtrs = dispatcherOptions.currentTbPtrs || [];
	      const resumeCountLocalIndex = resultLocalIndex + 1;
	      const extraLocals = [{ count: 1, type: 0x7e }];
	      if (consumeResumeCurrent) {
	        extraLocals.push({ count: 1, type: 0x7f });
	      }
	      const body = encodeLocalGroups([...localGroups, ...extraLocals]);
      const storeDoInit = value => {
        if (!ctxDoInitOffset) {
          return;
        }
        body.push(
          0x20, 0x00,
          0x41, Number(value) & 1,
          0x36, 0x02, ...u32(ctxDoInitOffset),
        );
      };
      const bumpRunTbs = () => {
        if (!ctxRunTbsOffset) {
          return;
        }
        body.push(
          0x20, 0x00,
          0x20, 0x00,
          0x28, 0x02, ...u32(ctxRunTbsOffset),
          0x41, 0x01,
          0x6a,
          0x36, 0x02, ...u32(ctxRunTbsOffset),
        );
      };
      const returnIfResumeCurrent = expectedNextPtr => {
        if (!returnOnResumeCurrent) {
          return;
        }
        body.push(
          0x20, ...u32(resultLocalIndex),
          0x42, ...i64(-1n),
          0x51,
          0x04, 0x40,
          ...(advanceResumeCurrentToNextTb && expectedNextPtr !== null ? [
            0x20, 0x00,
            0x29, 0x00, 0x00,
            0x42, ...i64(expectedNextPtr),
            0x52,
            0x04, 0x40,
          ] : []),
          0x20, ...u32(resultLocalIndex),
          0x0f,
          ...(advanceResumeCurrentToNextTb && expectedNextPtr !== null ? [
            0x0b,
            ...(advanceResumeCurrentClearResult ? [
              0x42, 0x00,
              0x21, ...u32(resultLocalIndex),
            ] : []),
          ] : []),
          0x0b,
        );
      };
      const reportResumeCheckpoint = moduleIndex => {
        if (checkpointStatsIndex === null) {
          return;
        }
        const currentPtr = currentTbPtrs[moduleIndex] || 0n;
        const nextPtr = moduleIndex + 1 < currentTbPtrs.length ?
          currentTbPtrs[moduleIndex + 1] : 0n;
        body.push(
          0x20, ...u32(resultLocalIndex),
          0x42, ...i64(-1n),
          0x51,
          0x04, 0x40,
          0x20, 0x00,
          0x41, ...u32(moduleIndex),
          0x42, ...i64(currentPtr),
          0x42, ...i64(nextPtr),
          0x23, ...u32(blockGlobalIndices[moduleIndex]),
          0x20, ...u32(resultLocalIndex),
          0x10, ...u32(checkpointStatsIndex),
          0x0b,
        );
      };
      const emitInlineBody = inlineCode => {
        body.push(0x02, 0x40, ...inlineCode, 0x0b);
      };
      const emitInlineBodyWithResumeConsume = (inlineCode, currentTbPtr) => {
        if (!consumeResumeCurrent) {
          emitInlineBody(inlineCode);
          return;
        }
        body.push(
          0x41, 0x00,
          0x21, ...u32(resumeCountLocalIndex),
          0x02, 0x40,
          0x03, 0x40,
        );
        emitInlineBody(inlineCode);
        body.push(
          0x20, ...u32(resultLocalIndex),
          0x42, ...i64(-1n),
          0x51,
          0x04, 0x40,
          ...(consumeResumeCurrentRequireSameTb ? [
            0x20, 0x00,
            0x29, 0x00, 0x00,
            0x42, ...i64(currentTbPtr),
            0x52,
            0x04, 0x40,
            0x0c, ...u32(3),
            0x0b,
          ] : []),
          0x20, ...u32(resumeCountLocalIndex),
          0x41, 0x01,
          0x6a,
          0x22, ...u32(resumeCountLocalIndex),
          0x41, ...u32(consumeResumeCurrentMax),
          0x4f,
          0x04, 0x40,
          0x0c, ...u32(3),
          0x0b,
          ...(consumeResumeCurrentResetDoInit ? [
            0x20, 0x00,
            0x41, 0x01,
            0x36, 0x02, ...u32(ctxDoInitOffset),
          ] : []),
          0x0c, ...u32(1),
          0x0b,
          0x0c, ...u32(1),
          0x0b,
          0x0b,
        );
      };
      if (directBlockInit && blockGlobalIndices.length !== inlineCodes.length) {
        throw new Error('missing inline block global indices');
      }
      if (checkpointStatsIndex !== null &&
          blockGlobalIndices.length !== inlineCodes.length) {
        throw new Error('missing checkpoint block global indices');
      }
      if (consumeResumeCurrentRequireSameTb &&
          currentTbPtrs.length !== inlineCodes.length) {
        throw new Error('missing inline current TB pointers');
      }
	      if (directBlockInit) {
	        storeDoInit(0);
	      }
	      if (ctxCaptureIndex !== null) {
	        body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex));
	      }
      for (let i = 0; i < inlineCodes.length; i++) {
        if (directBlockInit) {
          body.push(0x42, 0x00, 0x24, ...u32(blockGlobalIndices[i]));
        }
        emitInlineBodyWithResumeConsume(inlineCodes[i], currentTbPtrs[i]);
        reportResumeCheckpoint(i);
        returnIfResumeCurrent(
          i + 1 < inlineCodes.length ? expectedNextPtrs[i] : null);
        bumpRunTbs();
        if (ctxCaptureIndex !== null) {
          body.push(0x20, 0x00, 0x10, ...u32(ctxCaptureIndex));
        }
        if (helperCheckIndex !== null) {
          body.push(
            0x10, ...u32(helperCheckIndex),
            0x04, 0x40,
            0x20, ...u32(resultLocalIndex),
            0x0f,
            0x0b,
          );
        }
        if (i + 1 < inlineCodes.length) {
          body.push(
            0x20, 0x00,
            0x29, 0x00, 0x00,
            0x42, ...i64(expectedNextPtrs[i]),
            0x52,
            0x04, 0x40,
            ...(directBlockInit ? [
              0x20, 0x00,
              0x41, 0x01,
              0x36, 0x02, ...u32(ctxDoInitOffset),
            ] : []),
            0x20, ...u32(resultLocalIndex),
            0x0f,
            0x0b,
          );
          if (!directBlockInit) {
            storeDoInit(1);
          }
        }
      }
      if (directBlockInit) {
        storeDoInit(1);
      }
      body.push(0x20, ...u32(resultLocalIndex), 0x0b);
      return body;
    }

    function importFuncRaw(module, name, typeIndex) {
      return [...str(module), ...str(name), 0x00, ...u32(typeIndex)];
    }

    function fuseModules(modules, options) {
      const types = [];
      const typeMap = new Map();
      const imports = [];
      const globals = [];
      const globalOffsets = [];
      const helperImportMap = new Map();
      const importMaps = modules.map(() => new Map());
      const fusedHelperPtrs = [];
      const fusedHelperNames = [];
      const dedupeHelpers = options.dedupeHelpers;
      let memoryAdded = false;
      let importFunctionCount = 0;
      let helperImportCount = 0;
      let dedupedHelperImports = 0;

      function addType(raw) {
        const key = typeKey(raw);
        if (typeMap.has(key)) {
          return typeMap.get(key);
        }
        const idx = types.length;
        types.push(raw);
        typeMap.set(key, idx);
        return idx;
      }

      for (const mod of modules) {
        const memoryImport = mod.parsed.imports.find(item => item.kind === 2);
        if (memoryImport && !memoryAdded) {
          imports.push(memoryImport.raw);
          memoryAdded = true;
        }
      }
      if (!memoryAdded) {
        throw new Error('no memory import');
      }

      for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) {
        const mod = modules[moduleIndex];
        for (const imp of mod.parsed.imports) {
          if (imp.kind !== 0) {
            continue;
          }
          const rawType = mod.parsed.types[imp.typeIndex];
          const mappedType = addType(rawType);
          const tKey = typeKey(rawType);
          let key;
          let importName;
          let helperPtr = null;
          let helperName = null;
          if (imp.module === 'helper' && imp.name === 'u') {
            key = `u:${tKey}`;
            importName = 'u';
          } else {
            const ordinal = Number(imp.helperOrdinal || 0);
            helperPtr = mod.helperPtrs[ordinal] || 'missing';
            helperName = mod.helperNames[ordinal] || `helper#${ordinal}`;
            key = dedupeHelpers ?
              `h:${helperPtr}:${tKey}` :
              `h:${moduleIndex}:${imp.funcIndex}:${helperPtr}:${tKey}`;
            importName = String(helperImportCount);
          }
          if (helperImportMap.has(key)) {
            importMaps[moduleIndex].set(imp.funcIndex, helperImportMap.get(key));
            if (!(imp.module === 'helper' && imp.name === 'u')) {
              dedupedHelperImports++;
            }
            continue;
          }
          const fusedIndex = importFunctionCount++;
          helperImportMap.set(key, fusedIndex);
          importMaps[moduleIndex].set(imp.funcIndex, fusedIndex);
          imports.push(importFuncRaw('helper', importName, mappedType));
          if (!(imp.module === 'helper' && imp.name === 'u')) {
            fusedHelperPtrs.push(helperPtr);
            fusedHelperNames.push(helperName || importName);
            helperImportCount++;
          }
        }
      }

      for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) {
        globalOffsets[moduleIndex] = globals.length;
        globals.push(...modules[moduleIndex].parsed.globals);
      }

      const functionTypes = [];
      const remappedBodies = [];
      const moduleStartIndices = [];
      const dispatcherType = addType(
        modules[0].parsed.types[modules[0].parsed.functions[0]]);
      const expectedNextPtrs = modules.slice(1).map(mod => BigInt(mod.tbPtr));
      const currentTbPtrs = modules.map(mod => BigInt(mod.tbPtr));
      const ctxDoInitOffset = Number(
        (globalThis.__qemuWasm64CtxOffsets || {}).doInit || 40);
      const ctxRunTbsOffset = Number(options.ctxRunTbsOffset || 0) >>> 0;
	      const directBlockInit = options.directBlockInit === true;
	      const stopAfterHelper = options.stopAfterHelper === true;
	      const inlineBody = options.inlineBody === true;
	      const traceCtx = options.traceCtx === true;
	      const inlineCheckpointStats = options.inlineCheckpointStats === true;
	      const returnOnResumeCurrent =
	        options.returnOnResumeCurrent === true;
	      const advanceResumeCurrentToNextTb =
	        inlineBody && returnOnResumeCurrent &&
	        options.advanceResumeCurrentToNextTb === true;
	      const advanceResumeCurrentClearResult =
	        advanceResumeCurrentToNextTb &&
	        options.advanceResumeCurrentClearResult === true;
	      const consumeResumeCurrent =
	        inlineBody && options.consumeResumeCurrent === true;
	      const consumeResumeCurrentMax = Math.max(1, Math.min(64,
	        Number(options.consumeResumeCurrentMax || 8) || 8));
	      const consumeResumeCurrentRequireSameTb =
	        consumeResumeCurrent &&
	        options.consumeResumeCurrentRequireSameTb === true;
	      const consumeResumeCurrentResetDoInit =
	        consumeResumeCurrent &&
	        options.consumeResumeCurrentResetDoInit === true;
	      let helperCheckIndex = null;
	      let ctxCaptureIndex = null;
	      let checkpointStatsIndex = null;
	      if (traceCtx) {
	        const ctxCaptureType = addType([0x60, 0x01, 0x7e, 0x00]);
	        ctxCaptureIndex = importFunctionCount++;
	        imports.push(importFuncRaw('helper', 'c', ctxCaptureType));
	      }
	      if (inlineCheckpointStats) {
	        const checkpointStatsType = addType([
	          0x60, 0x06, 0x7e, 0x7f, 0x7e, 0x7e, 0x7e, 0x7e, 0x00,
	        ]);
	        checkpointStatsIndex = importFunctionCount++;
	        imports.push(importFuncRaw('helper', 'p', checkpointStatsType));
	      }
	      if (stopAfterHelper) {
	        const helperCheckType = addType([0x60, 0x00, 0x01, 0x7f]);
        helperCheckIndex = importFunctionCount++;
        imports.push(importFuncRaw('helper', 'h', helperCheckType));
      }
      const blockGlobalIndices = modules.map((mod, index) => {
        if (directBlockInit && mod.parsed.globals.length <= 16) {
          throw new Error('missing BLOCK_IDX global');
        }
        return globalOffsets[index] + 16;
      });
      let dispatcherIndex;
      if (inlineBody) {
        let localGroups = null;
        let localKey = null;
        let resultLocalIndex = 0;
        const inlineCodes = [];
        for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) {
          const mod = modules[moduleIndex];
          if (mod.parsed.functions.length !== 1 || mod.parsed.codes.length !== 1) {
            throw new Error('inline body requires single-function TB modules');
          }
          const oldIndex = mod.parsed.funcImportCount;
          const locals = parseBodyLocals(mod.parsed.codes[0]);
          const key = localGroupsKey(locals.groups);
          if (!localGroups) {
            localGroups = locals.groups;
            localKey = key;
            resultLocalIndex = 1 + locals.total;
          } else if (key !== localKey) {
            throw new Error('inline body local layout mismatch');
          }
          importMaps[moduleIndex].set(oldIndex, null);
          inlineCodes.push(rewriteInlineBodyCode(mod.parsed.codes[0],
            callIndex => {
              const mapped = importMaps[moduleIndex].get(callIndex);
              if (mapped === undefined || mapped === null) {
                throw new Error(`unsupported inline call ${callIndex}`);
              }
              return mapped;
            },
            oldGlobalIndex => {
              if (oldGlobalIndex >= mod.parsed.globals.length) {
                throw new Error(`unmapped global ${oldGlobalIndex}`);
              }
              return globalOffsets[moduleIndex] + oldGlobalIndex;
            },
            resultLocalIndex));
        }
        functionTypes.push(dispatcherType);
        dispatcherIndex = importFunctionCount + functionTypes.length - 1;
        remappedBodies.push(makeInlineDispatcherBody(
          inlineCodes, localGroups || [], resultLocalIndex, expectedNextPtrs,
          ctxDoInitOffset, ctxRunTbsOffset, {
	            directBlockInit,
	            blockGlobalIndices,
	            helperCheckIndex,
	            ctxCaptureIndex,
	            checkpointStatsIndex,
	            returnOnResumeCurrent,
	            advanceResumeCurrentToNextTb,
	            advanceResumeCurrentClearResult,
	            consumeResumeCurrent,
	            consumeResumeCurrentMax,
	            consumeResumeCurrentRequireSameTb,
	            consumeResumeCurrentResetDoInit,
	            currentTbPtrs,
	          }));
      } else {
        for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) {
          const mod = modules[moduleIndex];
          moduleStartIndices[moduleIndex] = null;
          for (let i = 0; i < mod.parsed.functions.length; i++) {
            const oldIndex = mod.parsed.funcImportCount + i;
            const mappedType =
              addType(mod.parsed.types[mod.parsed.functions[i]]);
            const newIndex = importFunctionCount + functionTypes.length;
            importMaps[moduleIndex].set(oldIndex, newIndex);
            functionTypes.push(mappedType);
            if (i === 0) {
              moduleStartIndices[moduleIndex] = newIndex;
            }
          }
        }
        for (let moduleIndex = 0; moduleIndex < modules.length; moduleIndex++) {
          const mod = modules[moduleIndex];
          for (const body of mod.parsed.codes) {
            remappedBodies.push(rewriteCodeBody(body, oldIndex => {
              const mapped = importMaps[moduleIndex].get(oldIndex);
              if (mapped === undefined) {
                throw new Error(`unmapped call ${oldIndex}`);
              }
              return mapped;
            }, oldIndex => {
              if (oldIndex >= mod.parsed.globals.length) {
                throw new Error(`unmapped global ${oldIndex}`);
              }
              return globalOffsets[moduleIndex] + oldIndex;
            }));
          }
        }
        if (!functionTypes.length) {
          throw new Error('no defined function');
        }
        if (moduleStartIndices.some(index => index === null)) {
          throw new Error('missing module start function');
        }
        dispatcherIndex = importFunctionCount + functionTypes.length;
        functionTypes.push(dispatcherType);
        remappedBodies.push(makeDispatcherBody(moduleStartIndices,
                                               expectedNextPtrs,
                                               ctxDoInitOffset,
                                               ctxRunTbsOffset,
                                               {
	                                                 directBlockInit,
	                                                 blockGlobalIndices,
	                                                 helperCheckIndex,
	                                                 ctxCaptureIndex,
	                                               }));
      }
      const fused = [
        0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
        ...section(1, vec(types)),
        ...section(2, vec(imports)),
        ...section(3, vec(functionTypes.map(typeIndex => u32(typeIndex)))),
        ...(globals.length ? section(6, vec(globals)) : []),
        ...section(7, vec([[...str('start'), 0x00, ...u32(dispatcherIndex)]])),
        ...section(10, vec(remappedBodies.map(bodyWithSize))),
      ];
      const moduleHelperSummaries = modules.map(mod => summarizeHelpers([mod]));
      options.metadata.helperImportCount = helperImportCount;
      options.metadata.dedupedHelperImports = dedupedHelperImports;
      options.metadata.typeCount = types.length;
      options.metadata.globalCount = globals.length;
      options.metadata.functionCount = functionTypes.length;
      options.metadata.helperPtrs = fusedHelperPtrs;
      options.metadata.helperImportNames = fusedHelperNames;
      options.metadata.moduleTbPtrs = modules.map(mod => String(mod.tbPtr));
      options.metadata.moduleGuestPcs =
        modules.map(mod => String(mod.guestPc || '0x0'));
      options.metadata.moduleWasmSizes =
        modules.map(mod => Number(mod.wasmSize || 0) >>> 0);
      options.metadata.moduleHelperClasses =
        moduleHelperSummaries.map(summary => summary.helperClass || 'none');
      options.metadata.moduleHelperAccessClasses =
        moduleHelperSummaries.map(summary =>
          summary.helperAccessClass || 'none');
      options.metadata.moduleHelperNames =
        modules.map(mod => (mod.helperNames || []).slice(0, 8));
      options.metadata.moduleHelperNameOverflows =
        modules.map(mod => Math.max(0, (mod.helperNames || []).length - 8));
      options.metadata.ctxDoInitOffset = ctxDoInitOffset;
      options.metadata.ctxRunTbsOffset = ctxRunTbsOffset;
	      options.metadata.directBlockInit = directBlockInit;
      options.metadata.stopAfterHelper = stopAfterHelper;
      options.metadata.inlineBody = inlineBody;
      options.metadata.traceCtx = traceCtx;
      options.metadata.inlineCheckpointStats = inlineCheckpointStats;
      options.metadata.returnOnResumeCurrent = returnOnResumeCurrent;
      options.metadata.advanceResumeCurrentToNextTb =
        advanceResumeCurrentToNextTb;
      options.metadata.advanceResumeCurrentClearResult =
        advanceResumeCurrentClearResult;
      options.metadata.consumeResumeCurrent = consumeResumeCurrent;
      options.metadata.consumeResumeCurrentMax = consumeResumeCurrentMax;
      options.metadata.consumeResumeCurrentRequireSameTb =
        consumeResumeCurrentRequireSameTb;
      options.metadata.consumeResumeCurrentResetDoInit =
        consumeResumeCurrentResetDoInit;
      options.metadata.dispatcher = !inlineBody;
      return new Uint8Array(fused);
    }

    function record(sample) {
      const outcome = sample.outcome || 'unknown';
      const reasonName = sample.reason || 'unknown';
      const lengthKey = String(sample.tbs || 0);
      const lengthEntry = root.byLength[lengthKey] ||
        (root.byLength[lengthKey] = { samples: 0 });

      recordTimingDetail(sample);
      root.candidates++;
      root.totalTbs += sample.tbs || 0;
      root.totalInputWasmBytes += sample.wasmBytes || 0;
      root.totalFusedBytes += sample.fusedBytes || 0;
      root.totalValidateMs += sample.validateMs || 0;
      root.totalCompileMs += sample.compileMs || 0;
      root.totalInstantiateMs += sample.instantiateMs || 0;
      root.maxFusedBytes = Math.max(root.maxFusedBytes || 0,
                                    sample.fusedBytes || 0);
      root.byOutcome[outcome] = (root.byOutcome[outcome] || 0) + 1;
      root.byReason[reasonName] = (root.byReason[reasonName] || 0) + 1;
      lengthEntry.samples++;
      lengthEntry[outcome] = (lengthEntry[outcome] || 0) + 1;
      recordHelperWeights(sample);
      if (outcome === 'parse-fail' || outcome === 'validate-fail' ||
          outcome === 'compile-fail' || outcome === 'instantiate-fail') {
        root.lastFailure = sample;
        root.failureRecent = root.failureRecent || [];
        root.failureRecent.push(sample);
        if (root.failureRecent.length > 32) {
          root.failureRecent.shift();
        }
      }
      root.last = sample;
      root.recent.push(sample);
      if (root.recent.length > 64) {
        root.recent.shift();
      }
      root.updatedAt = sample.at;
      stats.updatedAt = sample.at;
    }

    const timingDetailEnabled = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_TIMING_DETAIL, false);
    const timingStart = timingDetailEnabled ? performance.now() : 0;
    let timingLast = timingStart;
    const timingPhases = {};

    function timingMark(name) {
      if (!timingDetailEnabled) {
        return;
      }
      const now = performance.now();
      const delta = now - timingLast;
      if (delta >= 0) {
        timingPhases[name] = (timingPhases[name] || 0) + delta;
      }
      timingLast = now;
    }

    const memory = new DataView(HEAP8.buffer);
    const len = Number(chain_len) >>> 0;
    const reasonName = reasonNames[Number(reason) >>> 0] || 'unknown';
    const sourceName = sourceNames[Number(source) >>> 0] || 'unknown';
    const maxAttempts = Math.max(1, Math.min(10000,
      Number(env.QEMU_WASM64_SUPERBLOCK_BUILD_MAX_ATTEMPTS || 512) || 512));
    const dedupeHelpers = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_DEDUPE_HELPERS, true);
    const instantiateFused = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_INSTANTIATE, false) ||
      asBool(env.QEMU_WASM64_SUPERBLOCK_EXEC, false);
    const executeFused = asBool(env.QEMU_WASM64_SUPERBLOCK_EXEC, false);
    const directBlockInit = asBool(
      env.QEMU_WASM64_SUPERBLOCK_DIRECT_BLOCK_INIT, false);
    const stopAfterHelper = asBool(
      env.QEMU_WASM64_SUPERBLOCK_STOP_AFTER_HELPER, false);
    const inlineBody = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_BODY, false);
    const returnOnResumeCurrent = asBool(
      env.QEMU_WASM64_SUPERBLOCK_RETURN_ON_RESUME_CURRENT,
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL, false) ||
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL, false) ||
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_LOAD_HELPER_GLOBAL_IN_MISS, false) ||
      asBool(env.QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL, false));
    const advanceResumeCurrentToNextTb = inlineBody && returnOnResumeCurrent &&
      asBool(env.QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_NEXT_TB,
             false);
    const advanceResumeCurrentClearResult =
      advanceResumeCurrentToNextTb && asBool(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_RESUME_CURRENT_ADVANCE_CLEAR_RESULT,
        false);
    const consumeResumeCurrent = inlineBody && asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT, false);
    const consumeResumeCurrentMax = Math.max(1, Math.min(64,
      Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_MAX || 8)
      || 8));
    const consumeResumeCurrentRequireSameTb =
      consumeResumeCurrent && asBool(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_REQUIRE_SAME_TB,
        false);
    const consumeResumeCurrentResetDoInit =
      consumeResumeCurrent && asBool(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_CONSUME_RESUME_CURRENT_RESET_DO_INIT,
        false);
    const inlineCheckpointStats = inlineBody && asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_CHECKPOINT_STATS, false);
    const rejectUnknownSourceHelpers = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_SOURCE, false);
    const rejectUnknownMissingSourceHelpers = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE,
      false);
    const rejectUnknownMissingSourceHelpersUntilBudget = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_MISSING_SOURCE_UNTIL_BUDGET,
      false);
    const rejectUnknownAllMissingLdqHelpers = asBool(
      env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REJECT_UNKNOWN_ALL_MISSING_LDQ,
      false);
    const inlineHelperUnknownMissingBudget = Math.max(0, Math.min(1000000,
      Number(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET ||
        0) || 0));
    const allowSingleton = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_SINGLETON, false);
    const allowLoadMmuOnlySingleton = asBool(
      env.QEMU_WASM64_SUPERBLOCK_BUILD_ALLOW_LOAD_MMU_ONLY_SINGLETON, false);
    const lookupOnly = Number(lookup_only) !== 0;
    const sample = {
      reason: reasonName,
      source: sourceName,
      tbs: len,
      missingInstanceTbs: Number(missing_instance_count) >>> 0,
      imports: Number(total_imports) >>> 0,
      uniqueHelpers: Number(unique_helpers) >>> 0,
      wasmBytes: Number(wasm_bytes) >>> 0,
      entryHits: Number(entry_hits) >>> 0,
      minHits: Number(min_hits) >>> 0,
      maxAttempts,
      dedupeHelpers,
      instantiateFused,
      directBlockInit,
      stopAfterHelper,
      inlineBody,
      returnOnResumeCurrent,
      advanceResumeCurrentToNextTb,
      advanceResumeCurrentClearResult,
      consumeResumeCurrent,
      consumeResumeCurrentMax,
      consumeResumeCurrentRequireSameTb,
      consumeResumeCurrentResetDoInit,
      inlineCheckpointStats,
      allowSingleton,
      allowLoadMmuOnlySingleton,
      lookupOnly,
      at: Date.now(),
    };
    timingMark('setup');

    if (len < 2 && !allowSingleton && !allowLoadMmuOnlySingleton) {
      root.skippedTooShort++;
      sample.outcome = 'skipped-too-short';
      timingMark('too-short');
      record(sample);
      return ENC_PTR(0);
    }

    const ptrSize = 8;
    const tbBase = DEC_PTR(tb_ptrs_begin);
    const wasmPtrBase = DEC_PTR(wasm_ptrs_begin);
    const wasmSizeBase = DEC_PTR(wasm_sizes_begin);
    const guestPcBase = DEC_PTR(guest_pcs_begin);
    const importPtrBase = DEC_PTR(import_ptrs_begin);
    const importSizeBase = DEC_PTR(import_sizes_begin);
    const importNamePtrBase = DEC_PTR(import_name_ptrs_begin);
    const importNameSizeBase = DEC_PTR(import_name_sizes_begin);
    const modules = [];
    const keyParts = [];
    try {
      for (let i = 0; i < len; i++) {
        const tbPtr = memory.getBigInt64(tbBase + i * ptrSize, true);
        const wasmPtr = memory.getBigInt64(wasmPtrBase + i * ptrSize, true);
        const wasmSize = memory.getUint32(wasmSizeBase + i * 4, true);
        const guestPc = memory.getBigUint64(guestPcBase + i * 8, true);
        const importPtr = memory.getBigInt64(importPtrBase + i * ptrSize, true);
        const importSize = memory.getUint32(importSizeBase + i * 4, true);
        const importNamePtr =
          memory.getBigInt64(importNamePtrBase + i * ptrSize, true);
        const importNameSize = memory.getUint32(importNameSizeBase + i * 4,
                                                true);
        const helperPtrs = [];
        const helperNames = [];
        const importCount = Math.floor(importSize / ptrSize);
        const importBase = importPtr ? DEC_PTR(importPtr) : 0;
        for (let j = 0; j < importCount; j++) {
          helperPtrs.push(memory.getBigInt64(importBase + j * ptrSize, true)
                          .toString());
        }
        const nameCount = Math.floor(importNameSize / ptrSize);
        const nameBase = importNamePtr ? DEC_PTR(importNamePtr) : 0;
        for (let j = 0; j < nameCount; j++) {
          const namePtr = memory.getBigInt64(nameBase + j * ptrSize, true);
          helperNames.push(namePtr ? UTF8ToString(DEC_PTR(namePtr)) : "");
        }
        const wasmBytes = HEAP8.subarray(DEC_PTR(wasmPtr),
                                         DEC_PTR(wasmPtr) + wasmSize);
	        modules.push({
	          tbPtr: tbPtr.toString(),
            guestPc: `0x${guestPc.toString(16)}`,
	          wasmPtr: wasmPtr.toString(),
	          wasmSize,
	          helperPtrs,
	          helperNames,
	          wasmBytes,
        });
        keyParts.push(`${tbPtr.toString(16)}:${wasmSize}`);
      }
      sample.key = `${inlineBody ? 'inline-body' : 'dispatcher'}|` +
        `${directBlockInit ? 'direct-block-init' : 'do-init'}|` +
        `${stopAfterHelper ? 'stop-after-helper' : 'continue-helper'}|` +
        `${helperTraceEnabled ? 'trace-ctx' : 'no-trace-ctx'}|` +
        `${inlineCheckpointStats ? 'checkpoint-stats' : 'no-checkpoint-stats'}|` +
        keyParts.join('|');
      timingMark('read-modules');
      Object.assign(sample, summarizeHelpers(modules));
      sample.moduleGuestPcs = modules.map(mod => String(mod.guestPc || '0x0'));
      sample.moduleGuestPcSignature =
        moduleGuestPcSignature(sample.moduleGuestPcs);
      timingMark('summarize-helpers');
    } catch (e) {
      root.parseFail++;
      sample.outcome = 'parse-fail';
      sample.error = String(e && e.message || e).slice(0, 400);
      timingMark('read-modules');
      record(sample);
      return ENC_PTR(0);
    }

    if (denyModulePcRanges.length) {
      for (const pc of sample.moduleGuestPcs || []) {
        const range = findPcRangeMatch(pc, denyModulePcRanges);
        if (range) {
          root.deniedModulePcRangeRejects =
            (root.deniedModulePcRangeRejects || 0) + 1;
          sample.outcome = 'denied-module-pc-range';
          sample.deniedModulePc = pc;
          sample.deniedModulePcRange = range.text;
          timingMark('deny-module-pc-range');
          record(sample);
          return ENC_PTR(0);
        }
      }
    }

    if (allowChainSignatures.size &&
        !allowChainSignatures.has(sample.moduleGuestPcSignature)) {
      root.allowChainSignatureRejects =
        (root.allowChainSignatureRejects || 0) + 1;
      sample.outcome = 'chain-signature-not-allowed';
      timingMark('chain-signature-allowlist');
      record(sample);
      return ENC_PTR(0);
    }

    if (len < 2 && !allowSingleton &&
        !(allowLoadMmuOnlySingleton &&
          sample.helperAccessClass === 'load-mmu-only')) {
      root.skippedTooShort++;
      sample.outcome = 'skipped-too-short';
      timingMark('too-short');
      record(sample);
      return ENC_PTR(0);
    }

    if (storeSafeOnly && sample.helperAccessClass !== 'none') {
      const loadMmuOnlyAllowed =
        allowLoadMmuOnlyHelpers &&
        sample.helperAccessClass === 'load-mmu-only';
      if (sample.helperAccessClass !== 'store-mmu-only' &&
          !loadMmuOnlyAllowed) {
        root.inlineHelperNonStoreSafeRejects =
          (root.inlineHelperNonStoreSafeRejects || 0) + 1;
        sample.outcome = 'inline-helper-non-store-safe';
        record(sample);
        return ENC_PTR(0);
      }
      if (sample.helperAccessClass === 'store-mmu-only' &&
          !storeHelperCheckpoint) {
        root.inlineStoreHelperNeedsCheckpointRejects =
          (root.inlineStoreHelperNeedsCheckpointRejects || 0) + 1;
        sample.outcome = 'inline-store-helper-needs-checkpoint';
        record(sample);
        return ENC_PTR(0);
      }
    }

    if (userLoadMmuOnlyCallLimit > 0 &&
        sample.helperAccessClass === 'load-mmu-only') {
      const execRoot = stats.superblockExec || {};
      const byPc = execRoot.byModuleGuestPc || {};
      const userPcs = (sample.moduleGuestPcs || []).filter(pc =>
        /^0x[0-7]/i.test(String(pc || "")));
      let userCalls = 0;
      for (const pc of userPcs) {
        userCalls += Number((byPc[pc] && byPc[pc].calls) || 0) || 0;
      }
      sample.userLoadMmuOnlyCallLimit = userLoadMmuOnlyCallLimit;
      sample.userLoadMmuOnlyCallsBefore = userCalls;
      if (userPcs.length && userCalls >= userLoadMmuOnlyCallLimit) {
        root.userLoadMmuOnlyPcBudgetRejects =
          (root.userLoadMmuOnlyPcBudgetRejects || 0) + 1;
        sample.outcome = 'load-mmu-user-pc-budget';
        record(sample);
        return ENC_PTR(0);
      }
    }

    if (sample.inlineBody && sample.source === 'unknown' &&
        sample.helperClass && sample.helperClass !== 'none') {
      const execRoot = stats.superblockExec || {};
      const missingSource = sample.missingInstanceTbs > 0;
      const budgetSeen = Boolean(execRoot.inlineHelperBudgetLast ||
                                 execRoot.inlineHelperBudgetRearms);
      const rejectUnknownMissingUntilBudget =
        rejectUnknownMissingSourceHelpersUntilBudget && missingSource &&
        !budgetSeen;
      const rejectUnknownMissing =
        rejectUnknownMissingSourceHelpers && missingSource;
      const rejectUnknownAllMissingLdq =
        rejectUnknownAllMissingLdqHelpers && missingSource &&
        sample.missingInstanceTbs === sample.tbs &&
        sample.helperChainKey === 'helper_ldq_mmu';
      const shouldReject =
        rejectUnknownSourceHelpers || rejectUnknownMissing ||
        rejectUnknownMissingUntilBudget || rejectUnknownAllMissingLdq;
      if (shouldReject) {
        const outcome = rejectUnknownSourceHelpers ?
          'inline-helper-unknown-source' :
          (rejectUnknownMissingUntilBudget ?
           'inline-helper-unknown-missing-prebudget' :
           (rejectUnknownAllMissingLdq ?
            'inline-helper-unknown-all-missing-ldq' :
            'inline-helper-unknown-missing-source'));
        if (rejectUnknownSourceHelpers) {
          root.inlineHelperUnknownSourceRejects =
            (root.inlineHelperUnknownSourceRejects || 0) + 1;
        } else if (rejectUnknownMissingUntilBudget) {
          root.inlineHelperUnknownMissingPreBudgetRejects =
            (root.inlineHelperUnknownMissingPreBudgetRejects || 0) + 1;
        } else if (rejectUnknownAllMissingLdq) {
          root.inlineHelperUnknownAllMissingLdqRejects =
            (root.inlineHelperUnknownAllMissingLdqRejects || 0) + 1;
        } else {
          root.inlineHelperUnknownMissingSourceRejects =
            (root.inlineHelperUnknownMissingSourceRejects || 0) + 1;
        }
        sample.outcome = outcome;
        record(sample);
        return ENC_PTR(0);
      }
    }

    if (inlineHelperUnknownMissingBudget > 0 && sample.inlineBody &&
        sample.source === 'unknown' && sample.missingInstanceTbs > 0 &&
        sample.helperClass && sample.helperClass !== 'none') {
      const execRoot = stats.superblockExec || {};
      if (execRoot.inlineHelperUnknownMissingBudgetExhausted) {
        root.inlineHelperUnknownMissingBudgetRejects =
          (root.inlineHelperUnknownMissingBudgetRejects || 0) + 1;
        sample.outcome = 'inline-helper-unknown-missing-budget';
        sample.inlineHelperUnknownMissingBudget =
          execRoot.inlineHelperUnknownMissingBudgetConfigured || 0;
        sample.inlineHelperUnknownMissingChainCalls =
          execRoot.inlineHelperUnknownMissingChainCalls || 0;
        record(sample);
        return ENC_PTR(0);
      }
    }
    if (inlineHelperUnknownMissingBudget > 0 &&
        asBool(
          env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET,
          false) &&
        sample.inlineBody && sample.source !== 'unknown' &&
        sample.missingInstanceTbs > 0 &&
        sample.helperClass && sample.helperClass !== 'none') {
      const execRoot = stats.superblockExec || {};
      if (execRoot.inlineHelperUnknownMissingBudgetExhausted) {
        root.inlineHelperMissingAfterUnknownBudgetRejects =
          (root.inlineHelperMissingAfterUnknownBudgetRejects || 0) + 1;
        sample.outcome = 'inline-helper-missing-after-unknown-budget';
        sample.inlineHelperUnknownMissingBudget =
          execRoot.inlineHelperUnknownMissingBudgetConfigured || 0;
        sample.inlineHelperUnknownMissingChainCalls =
          execRoot.inlineHelperUnknownMissingChainCalls || 0;
        record(sample);
        return ENC_PTR(0);
      }
    }

    if (sample.inlineBody && sample.helperClass && sample.helperClass !== 'none') {
      const execRoot = stats.superblockExec || {};
      if (execRoot.inlineHelperBudgetExhausted) {
        const rearmRejects = Math.max(0, Math.min(1000000,
          Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_REJECTS || 0) ||
          0));
        let rearmed = false;
        if (rearmRejects > 0) {
          execRoot.inlineHelperBudgetRearmRejects =
            (execRoot.inlineHelperBudgetRearmRejects || 0) + 1;
          sample.inlineHelperBudgetRearmRejects =
            execRoot.inlineHelperBudgetRearmRejects;
          sample.inlineHelperBudgetRearmRejectLimit = rearmRejects;
          if (execRoot.inlineHelperBudgetRearmRejects >= rearmRejects) {
            const rearmBudget = Math.max(0, Math.min(1000000,
              Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET ||
                     execRoot.inlineHelperBudgetConfigured || 0) || 0));
            execRoot.inlineHelperBudgetExhausted = false;
            execRoot.inlineHelperChainCalls = 0;
            execRoot.inlineHelperBudgetRearmRejects = 0;
            if (rearmBudget > 0) {
              execRoot.inlineHelperBudgetCurrentLimit = rearmBudget;
            }
            execRoot.inlineHelperBudgetRearms =
              (execRoot.inlineHelperBudgetRearms || 0) + 1;
            execRoot.inlineHelperBudgetLastRearm = {
              at: sample.at,
              helperClass: sample.helperClass,
              key: sample.key || null,
              rearmRejects,
              rearmBudget,
              rearms: execRoot.inlineHelperBudgetRearms,
            };
            sample.inlineHelperBudgetRearmed = true;
            rearmed = true;
          }
        }
        if (!rearmed) {
          root.inlineHelperBudgetRejects =
            (root.inlineHelperBudgetRejects || 0) + 1;
          sample.outcome = 'inline-helper-budget';
          sample.inlineHelperBudget =
            execRoot.inlineHelperBudgetConfigured || 0;
          sample.inlineHelperChainCalls =
            execRoot.inlineHelperChainCalls || 0;
          record(sample);
          return ENC_PTR(0);
        }
      }
    }

    timingMark('admission');
    const cacheHit = root._cache.has(sample.key);
    const cached = cacheHit ? root._cache.get(sample.key) : null;
    timingMark('cache-lookup');
    if (cacheHit) {
      root.cacheHits++;
      sample.outcome = 'cache-hit';
      record(sample);
      return ENC_PTR(executeFused && cached.funcPtr ? cached.funcPtr : 0);
    }
    if (lookupOnly) {
      root.lookupMisses = (root.lookupMisses || 0) + 1;
      sample.outcome = 'lookup-miss';
      timingMark('lookup-only');
      if (asBool(env.QEMU_WASM64_SUPERBLOCK_BUILD_RECORD_LOOKUP_MISS,
                 false)) {
        record(sample);
      }
      return ENC_PTR(0);
    }
    if (root.attempted >= maxAttempts) {
      root.skippedAttemptLimit++;
      sample.outcome = 'skipped-attempt-limit';
      timingMark('attempt-limit');
      record(sample);
      return ENC_PTR(0);
    }

    try {
      for (const mod of modules) {
        mod.parsed = parseModule(mod.wasmBytes);
        delete mod.wasmBytes;
      }
      timingMark('parse-modules');
    } catch (e) {
      root.parseFail++;
      sample.outcome = 'parse-fail';
      sample.error = String(e && e.message || e).slice(0, 400);
      timingMark('parse-modules');
      record(sample);
      return ENC_PTR(0);
    }

    root.attempted++;
    let fused;
    const metadata = {};
    let helperPtrs = [];
    let helperImportNames = [];
    try {
      fused = fuseModules(modules, {
        dedupeHelpers,
        metadata,
        ctxRunTbsOffset: Number(run_tbs_offset) >>> 0,
	        directBlockInit,
	        stopAfterHelper,
	        inlineBody,
	        returnOnResumeCurrent,
	        advanceResumeCurrentToNextTb,
	        advanceResumeCurrentClearResult,
	        consumeResumeCurrent,
	        consumeResumeCurrentMax,
	        consumeResumeCurrentRequireSameTb,
	        consumeResumeCurrentResetDoInit,
	        inlineCheckpointStats,
	        traceCtx: helperTraceEnabled,
	      });
      sample.fusedBytes = fused.length;
      sample.helperImports = metadata.helperImportCount || 0;
      sample.dedupedHelperImports = metadata.dedupedHelperImports || 0;
      sample.typeCount = metadata.typeCount || 0;
      sample.globalCount = metadata.globalCount || 0;
      sample.functionCount = metadata.functionCount || 0;
      sample.ctxDoInitOffset = metadata.ctxDoInitOffset || 0;
      sample.ctxRunTbsOffset = metadata.ctxRunTbsOffset || 0;
      sample.directBlockInit = metadata.directBlockInit === true;
	      sample.stopAfterHelper = metadata.stopAfterHelper === true;
	      sample.inlineBody = metadata.inlineBody === true;
	      sample.traceCtx = metadata.traceCtx === true;
	      sample.inlineCheckpointStats =
	        metadata.inlineCheckpointStats === true;
	      sample.returnOnResumeCurrent =
	        metadata.returnOnResumeCurrent === true;
	      sample.advanceResumeCurrentToNextTb =
	        metadata.advanceResumeCurrentToNextTb === true;
	      sample.advanceResumeCurrentClearResult =
	        metadata.advanceResumeCurrentClearResult === true;
	      sample.consumeResumeCurrent =
	        metadata.consumeResumeCurrent === true;
	      sample.consumeResumeCurrentMax =
	        metadata.consumeResumeCurrentMax || 0;
	      sample.consumeResumeCurrentRequireSameTb =
	        metadata.consumeResumeCurrentRequireSameTb === true;
	      sample.consumeResumeCurrentResetDoInit =
	        metadata.consumeResumeCurrentResetDoInit === true;
	      sample.dispatcher = metadata.dispatcher === true;
      helperPtrs = metadata.helperPtrs || [];
      helperImportNames = metadata.helperImportNames || [];
      sample.helperImportNames = helperImportNames.slice(0, 8);
      sample.helperImportNameOverflow =
        Math.max(0, helperImportNames.length - sample.helperImportNames.length);
      sample.moduleTbPtrs = metadata.moduleTbPtrs || [];
      sample.moduleGuestPcs = metadata.moduleGuestPcs || [];
      sample.moduleGuestPcSignature =
        metadata.moduleGuestPcSignature || moduleGuestPcSignature(
          sample.moduleGuestPcs);
      sample.moduleWasmSizes = metadata.moduleWasmSizes || [];
      sample.moduleHelperClasses = metadata.moduleHelperClasses || [];
      sample.moduleHelperAccessClasses =
        metadata.moduleHelperAccessClasses || [];
      sample.moduleHelperNames = metadata.moduleHelperNames || [];
      sample.moduleHelperNameOverflows =
        metadata.moduleHelperNameOverflows || [];
      timingMark('fuse');
    } catch (e) {
      root.parseFail++;
      sample.outcome = 'parse-fail';
      sample.error = String(e && e.message || e).slice(0, 400);
      timingMark('fuse');
      record(sample);
      return ENC_PTR(0);
    }

    const validateStarted = performance.now();
    const valid = WebAssembly.validate(fused);
    sample.validateMs = performance.now() - validateStarted;
    timingMark('validate');
    if (!valid) {
      root.validateFail++;
      sample.outcome = 'validate-fail';
      try {
        new WebAssembly.Module(fused);
      } catch (e) {
        sample.error = String(e && e.message || e).slice(0, 200);
      }
      record(sample);
      return ENC_PTR(0);
    }
    root.validateOk++;

    const compileStarted = performance.now();
    try {
      const module = new WebAssembly.Module(fused);
      sample.compileMs = performance.now() - compileStarted;
      timingMark('compile');
      root.compileOk++;
      sample.outcome = 'compile-ok';
      const cacheEntry = {
        module,
        bytes: fused.length,
        helperImports: sample.helperImports,
        tbs: len,
      };
      let cacheable = true;
      if (instantiateFused) {
        const instantiateStarted = performance.now();
	        try {
		          const helperTrace = createHelperTrace(sample);
		          let helperCalled = false;
		          let currentCtxPtr = 0;
		          const ptrToBigInt = value => {
		            if (typeof value === 'bigint') {
		              return BigInt.asUintN(64, value);
		            }
		            return BigInt(Number(value) >>> 0);
		          };
		          const low32 = value =>
		            Number(ptrToBigInt(value) & 0xffffffffn) >>> 0;
		          const ctxDoInitOffset = Number(sample.ctxDoInitOffset || 40) >>> 0;
		          const ctxRunTbsOffset = Number(sample.ctxRunTbsOffset || 0) >>> 0;
		          const mapCtxTbPtr = tbPtr => {
		            for (let modIndex = 0; modIndex < modules.length; modIndex++) {
		              if (tbPtr === BigInt(modules[modIndex].tbPtr)) {
		                return modIndex;
		              }
		            }
		            return null;
		          };
		          const readCtxSnapshot = () => {
		            if (!helperTrace || !currentCtxPtr) {
		              return null;
		            }
		            try {
		              const base = DEC_PTR(currentCtxPtr);
		              const tbPtr = memory.getBigInt64(base, true);
		              const out = {
		                ctxPtrLow: low32(currentCtxPtr),
		                tbPtrLow: low32(tbPtr),
		              };
		              const tbIndex = mapCtxTbPtr(tbPtr);
		              if (tbIndex !== null) {
		                out.tbIndex = tbIndex;
		              }
		              if (ctxDoInitOffset) {
		                out.doInit = memory.getUint32(base + ctxDoInitOffset, true);
		              }
		              if (ctxRunTbsOffset) {
		                out.runTbs = memory.getUint32(base + ctxRunTbsOffset, true);
		              }
		              return out;
		            } catch (e) {
		              return {
		                error: String(e && e.message || e).slice(0, 80),
		              };
		            }
		          };
		          const recordCtxSnapshot = (beforeCtx, afterCtx) => {
		            if (!helperTrace) {
		              return;
		            }
		            if (!beforeCtx || !afterCtx || beforeCtx.error || afterCtx.error) {
		              helperTrace.ctxMissing++;
		              return;
		            }
		            helperTrace.ctxSnapshots++;
		            if (beforeCtx.tbPtrLow !== afterCtx.tbPtrLow) {
		              helperTrace.ctxTbPtrChanged++;
		            }
		            if (beforeCtx.doInit !== afterCtx.doInit) {
		              helperTrace.ctxDoInitChanged++;
		            }
		            if (beforeCtx.runTbs !== afterCtx.runTbs) {
		              helperTrace.ctxRunTbsChanged++;
		            }
		            if (beforeCtx.doInit !== undefined) {
		              bumpCount(helperTrace.byCtxDoInitBefore,
		                        String(beforeCtx.doInit));
		            }
		            if (afterCtx.doInit !== undefined) {
		              bumpCount(helperTrace.byCtxDoInitAfter,
		                        String(afterCtx.doInit));
		            }
		          };
		          const helperUsesRetaddr = name =>
		            /(^helper_(ld|st).*_mmu$)|(_mmu$)/.test(String(name || ""));
	          const mapHelperRetaddr = (name, args) => {
	            if (!args.length) {
	              return { retaddrKind: 'mmu', retaddrLow: 0, mapped: false };
	            }
	            const retaddr = ptrToBigInt(args[args.length - 1]);
	            const retaddrLow = Number(retaddr & 0xffffffffn) >>> 0;
	            const info = { retaddrKind: 'mmu', retaddrLow, mapped: false };
	            const isStore = /^helper_st/.test(String(name || ""));
	            if (args.length > 1) {
	              info.addrLow = low32(args[1]);
	            }
	            const oiIndex = isStore ? 3 : 2;
	            if (args.length > oiIndex) {
	              info.oi = low32(args[oiIndex]);
	            }
	            if (isStore && args.length > 2) {
	              const value = ptrToBigInt(args[2]);
	              info.valueLow = Number(value & 0xffffffffn) >>> 0;
	              info.valueHigh = Number((value >> 32n) & 0xffffffffn) >>> 0;
	            }
	            for (let modIndex = 0; modIndex < modules.length; modIndex++) {
	              const mod = modules[modIndex];
	              const tbPtr = BigInt(mod.tbPtr);
	              const wasmPtr = BigInt(mod.wasmPtr);
	              const wasmEnd = wasmPtr + BigInt(mod.wasmSize || 0);
	              const nextTbPtr = modIndex + 1 < modules.length ?
	                BigInt(modules[modIndex + 1].tbPtr) : null;
	              if (info.tbIndex === undefined && retaddr >= tbPtr &&
	                  (!nextTbPtr || retaddr < nextTbPtr)) {
	                info.tbIndex = modIndex;
	                info.offsetFromTb = Number(retaddr - tbPtr);
	                info.mapped = true;
	              }
	              if (info.wasmTbIndex === undefined && retaddr >= wasmPtr &&
	                  retaddr < wasmEnd) {
	                info.wasmTbIndex = modIndex;
	                info.offsetFromWasm = Number(retaddr - wasmPtr);
	                info.mapped = true;
	              }
	            }
	            return info;
	          };
		          const helper = {
		            c: ctxPtr => {
		              currentCtxPtr = ctxPtr;
		              if (helperTrace) {
		                traceHelperEvent(helperTrace, {
		                  type: 'ctx-capture',
		                  ctx: readCtxSnapshot(),
		                });
		              }
		            },
		            u: () => {
	              const state = asyncifyStateName(Asyncify.state);
              const ok = (Asyncify.state != Asyncify.State.Unwinding) ? 1 : 0;
              if (helperTrace) {
                helperTrace.uChecks++;
                if (ok) {
                  helperTrace.uNonZero++;
                } else {
                  helperTrace.uZero++;
                }
                traceHelperEvent(helperTrace, { type: 'u', state, ok });
              }
              return ok;
            },
            h: () => {
              const called = helperCalled ? 1 : 0;
              helperCalled = false;
              if (helperTrace) {
                helperTrace.helperStopChecks++;
                if (called) {
                  helperTrace.helperStopHits++;
                }
                traceHelperEvent(helperTrace, {
                  type: 'helper-stop-check',
                  called,
                });
              }
              return called;
            },
            p: (ctxPtr, moduleIndex, currentTbPtr, expectedNextPtr,
                blockIdx, result) => {
              if (!inlineCheckpointStatsEnabled) {
                return;
              }
              const rootStats = stats.superblockInlineCheckpoints ||
                (stats.superblockInlineCheckpoints = {
                  enabled: true,
                  samples: 0,
                  byModuleIndex: {},
                  byCtxRelation: {},
                  byModuleHelperAccessClass: {},
                  byBlockIndex: {},
                  recent: [],
                });
              const at = Date.now();
              const moduleIdx = Number(moduleIndex) >>> 0;
              const current = ptrToBigInt(currentTbPtr);
              const expected = ptrToBigInt(expectedNextPtr);
              const resultValue = ptrToBigInt(result);
              let ctxTbPtr = 0n;
              let doInit = null;
              let runTbs = null;
              try {
                const base = DEC_PTR(ctxPtr);
                ctxTbPtr = memory.getBigInt64(base, true);
                if (ctxDoInitOffset) {
                  doInit = memory.getUint32(base + ctxDoInitOffset, true);
                }
                if (ctxRunTbsOffset) {
                  runTbs = memory.getUint32(base + ctxRunTbsOffset, true);
                }
              } catch (e) {
                ctxTbPtr = 0n;
              }
              let relation = 'other';
              if (ctxTbPtr === 0n) {
                relation = 'none';
              } else if (ctxTbPtr === current) {
                relation = 'current';
              } else if (expected !== 0n && ctxTbPtr === expected) {
                relation = 'expected-next';
              }
              const moduleHelperAccessClass =
                (sample.moduleHelperAccessClasses || [])[moduleIdx] || 'unknown';
              const blockKey = String(Number(blockIdx) >>> 0);
              const moduleKey = String(moduleIdx);
              rootStats.samples++;
              rootStats.byModuleIndex[moduleKey] =
                (rootStats.byModuleIndex[moduleKey] || 0) + 1;
              rootStats.byCtxRelation[relation] =
                (rootStats.byCtxRelation[relation] || 0) + 1;
              rootStats.byModuleHelperAccessClass[moduleHelperAccessClass] =
                (rootStats.byModuleHelperAccessClass[moduleHelperAccessClass] || 0) + 1;
              rootStats.byBlockIndex[blockKey] =
                (rootStats.byBlockIndex[blockKey] || 0) + 1;
              const checkpointSample = {
                key: sample.key || null,
                moduleIndex: moduleIdx,
                moduleHelperAccessClass,
                relation,
                blockIndex: Number(blockIdx) >>> 0,
                ctxTbPtrLow: low32(ctxTbPtr),
                currentTbPtrLow: low32(current),
                expectedNextTbPtrLow: low32(expected),
                resultLow: low32(resultValue),
                doInit,
                runTbs,
                at,
              };
              rootStats.last = checkpointSample;
              rootStats.recent.push(checkpointSample);
              if (rootStats.recent.length > 64) {
                rootStats.recent.shift();
              }
              rootStats.updatedAt = at;
              stats.updatedAt = at;
            },
          };
          for (let i = 0; i < helperPtrs.length; i++) {
            const target =
              wasmTable.get(ENC_WASM_TABLE_IDX(BigInt(helperPtrs[i])));
            if (!helperTrace && !stopAfterHelper &&
                !disableAfterStoreHelper && !exitAfterStoreHelper) {
              helper[String(i)] = target;
              continue;
            }
            const name = helperImportNames[i] || `helper#${i}`;
            helper[String(i)] = (...args) => {
              const before = asyncifyStateName(Asyncify.state);
              helperCalled = true;
              if (helperTrace) {
                helperTrace.calls++;
                bumpCount(helperTrace.byName, name);
                bumpCount(helperTrace.asyncBefore, before);
	              }
              try {
		                const retaddrInfo =
                  (helperTrace || disableAfterStoreHelper ||
                   exitAfterStoreHelper) && helperUsesRetaddr(name) ?
		                  mapHelperRetaddr(name, args) :
		                  { retaddrKind: 'not-applicable' };
		                const ctxBefore = helperTrace ? readCtxSnapshot() : null;
                const ret = target(...args);
                const after = asyncifyStateName(Asyncify.state);
                const ctxAfter = helperTrace ? readCtxSnapshot() : null;
                if ((disableAfterStoreHelper || exitAfterStoreHelper) &&
                    /^helper_st.*_mmu$/.test(String(name || ""))) {
                  const execRoot = stats.superblockExec ||
                    (stats.superblockExec = {
                      enabled: true,
                      samples: 0,
                      calls: 0,
                      totalTbs: 0,
                      totalActualTbs: 0,
                      byOutcome: {},
                      byLength: {},
                      byActualLength: {},
                      byResult: {},
                      byState: {},
                      recent: [],
                    });
                  const storeHelperLast = {
                    name,
                    key: sample.key || null,
                    retaddrLow: retaddrInfo.retaddrLow,
                    addrLow: retaddrInfo.addrLow,
                    oi: retaddrInfo.oi,
                    valueLow: retaddrInfo.valueLow,
                    tbIndex: retaddrInfo.tbIndex,
                    wasmTbIndex: retaddrInfo.wasmTbIndex,
                    offsetFromTb: retaddrInfo.offsetFromTb,
                    offsetFromWasm: retaddrInfo.offsetFromWasm,
                    moduleHelperAccessClasses:
                      sample.moduleHelperAccessClasses || [],
                    moduleHelperNames: sample.moduleHelperNames || [],
                    moduleWasmSizes: sample.moduleWasmSizes || [],
                    at: Date.now(),
                  };
                  execRoot.storeHelperLast = storeHelperLast;
                  if (disableAfterStoreHelper) {
                    execRoot.disableAfterStoreHelperTriggered = true;
                    execRoot.disableAfterStoreHelperLast = storeHelperLast;
                  }
                  if (exitAfterStoreHelper) {
                    execRoot.exitAfterStoreHelperTriggered = true;
                    execRoot.exitAfterStoreHelperPending = true;
                    execRoot.exitAfterStoreHelperLast = storeHelperLast;
                  }
                }
                if (helperTrace) {
		                  recordCtxSnapshot(ctxBefore, ctxAfter);
		                  bumpCount(helperTrace.asyncAfter, after);
		                  if (retaddrInfo.retaddrKind === 'mmu') {
	                    if (retaddrInfo.mapped) {
	                      helperTrace.retaddrMapped++;
	                    } else {
	                      helperTrace.retaddrUnmapped++;
	                    }
	                    if (retaddrInfo.tbIndex !== undefined) {
	                      bumpCount(helperTrace.byRetaddrTb,
	                                String(retaddrInfo.tbIndex));
	                    }
	                    if (retaddrInfo.wasmTbIndex !== undefined) {
	                      bumpCount(helperTrace.byRetaddrWasmTb,
	                                String(retaddrInfo.wasmTbIndex));
	                    }
	                  }
	                  traceHelperEvent(helperTrace, {
	                    type: 'helper',
	                    name,
		                    before,
		                    after,
		                    argc: args.length,
		                    ctxBefore,
		                    ctxAfter,
		                    ...retaddrInfo,
		                  });
	                }
	                return ret;
		              } catch (e) {
		                const after = asyncifyStateName(Asyncify.state);
		                if (helperTrace) {
		                  const retaddrInfo = helperUsesRetaddr(name) ?
		                    mapHelperRetaddr(name, args) :
		                    { retaddrKind: 'not-applicable' };
		                  const ctxAfter = readCtxSnapshot();
		                  recordCtxSnapshot(null, ctxAfter);
		                  helperTrace.throws++;
		                  bumpCount(helperTrace.asyncAfter, after);
	                  traceHelperEvent(helperTrace, {
	                    type: 'throw',
		                    name,
		                    before,
		                    after,
		                    ctxAfter,
		                    ...retaddrInfo,
		                    message: String(e && e.message || e).slice(0, 120),
	                  });
                }
                throw e;
              }
            };
          }
          const inst = new WebAssembly.Instance(module, {
            env: { memory: wasmMemory },
            helper,
          });
	          sample.instantiateMs = performance.now() - instantiateStarted;
	          timingMark('instantiate');
	          root.instantiateOk++;
	          cacheEntry.instance = inst;
	          cacheEntry.helperTrace = helperTrace;
	          cacheEntry.funcPtr = addFunction(inst.exports.start, 'ii');
	          root._funcMeta.set(String(cacheEntry.funcPtr), {
            key: sample.key,
            reason: sample.reason,
            source: sample.source,
            tbs: sample.tbs,
            missingInstanceTbs: sample.missingInstanceTbs,
            imports: sample.imports,
            uniqueHelpers: sample.uniqueHelpers,
            helperImports: sample.helperImports,
            wasmBytes: sample.wasmBytes,
            fusedBytes: sample.fusedBytes,
            directBlockInit: sample.directBlockInit,
            stopAfterHelper: sample.stopAfterHelper,
            inlineBody: sample.inlineBody,
            inlineCheckpointStats: sample.inlineCheckpointStats,
            returnOnResumeCurrent: sample.returnOnResumeCurrent,
            advanceResumeCurrentToNextTb:
              sample.advanceResumeCurrentToNextTb,
            advanceResumeCurrentClearResult:
              sample.advanceResumeCurrentClearResult,
            consumeResumeCurrent: sample.consumeResumeCurrent,
            consumeResumeCurrentMax: sample.consumeResumeCurrentMax,
            consumeResumeCurrentRequireSameTb:
              sample.consumeResumeCurrentRequireSameTb,
            consumeResumeCurrentResetDoInit:
              sample.consumeResumeCurrentResetDoInit,
            dispatcher: sample.dispatcher,
            helperClass: sample.helperClass || null,
            helperAccessClass: sample.helperAccessClass || null,
            helperNames: sample.helperNames || null,
            helperChainKey: sample.helperChainKey || null,
            helperImportNames: sample.helperImportNames || null,
            helperImportNameOverflow: sample.helperImportNameOverflow || 0,
            moduleTbPtrs: sample.moduleTbPtrs || [],
            moduleGuestPcs: sample.moduleGuestPcs || [],
            moduleGuestPcSignature: sample.moduleGuestPcSignature || null,
            moduleWasmSizes: sample.moduleWasmSizes || [],
            moduleHelperClasses: sample.moduleHelperClasses || [],
            moduleHelperAccessClasses:
              sample.moduleHelperAccessClasses || [],
            moduleHelperNames: sample.moduleHelperNames || [],
            moduleHelperNameOverflows:
              sample.moduleHelperNameOverflows || [],
            helperTrace,
          });
          Module.__wasm_tb.inst_gc_registry.register(inst, "tbinstance");
        } catch (e) {
          sample.instantiateMs = performance.now() - instantiateStarted;
          timingMark('instantiate');
          root.instantiateFail++;
          sample.outcome = 'instantiate-fail';
          sample.error = String(e && e.message || e).slice(0, 200);
          cacheable = false;
        }
      }
      if (cacheable) {
        root._cache.set(sample.key, cacheEntry);
      }
    } catch (e) {
      sample.compileMs = performance.now() - compileStarted;
      timingMark('compile');
      root.compileFail++;
      sample.outcome = 'compile-fail';
      sample.error = String(e && e.message || e).slice(0, 160);
    }
    timingMark('cache-store');
    record(sample);
    return ENC_PTR(executeFused && root._cache.has(sample.key) ?
                   (root._cache.get(sample.key).funcPtr || 0) : 0);
});

EM_JS_PRE(int, wasm64_superblock_store_helper_disable_triggered, (void), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const root = stats.superblockExec || {};
    return root.disableAfterStoreHelperTriggered ? 1 : 0;
});

EM_JS_PRE(int, wasm64_superblock_helper_chain_disable_triggered, (void), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const root = stats.superblockExec || {};
    return root.disableAfterHelperChainTriggered ? 1 : 0;
});

EM_JS_PRE(int, wasm64_superblock_helper_chain_skip_consume, (void), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const root = stats.superblockExec || {};
    const pending = Number(root.skipAfterHelperChainPending || 0);
    if (pending <= 0) {
      return 0;
    }
    root.skipAfterHelperChainPending = pending - 1;
    root.skipAfterHelperChainSkips = (root.skipAfterHelperChainSkips || 0) + 1;
    root.updatedAt = Date.now();
    stats.updatedAt = root.updatedAt;
    return 1;
});

EM_JS_PRE(int, wasm64_superblock_store_helper_exit_triggered, (void), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const root = stats.superblockExec || {};
    if (!root.exitAfterStoreHelperPending) {
      return 0;
    }
    root.exitAfterStoreHelperPending = false;
    return 1;
});

EM_JS_PRE(void, wasm64_superblock_background_build_guard_js_stats,
          (uint32_t probes, uint32_t skips, uint32_t max_probes), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockBackgroundBuildGuard ||
      (stats.superblockBackgroundBuildGuard = {
        enabled: true,
        reports: 0,
      });
    const at = Date.now();
    root.reports++;
    root.probes = Number(probes) >>> 0;
    root.skips = Number(skips) >>> 0;
    root.maxProbes = Number(max_probes) >>> 0;
    root.last = {
      probes: root.probes,
      skips: root.skips,
      maxProbes: root.maxProbes,
      at,
    };
    root.updatedAt = at;
    stats.updatedAt = at;
});

EM_JS_PRE(void, wasm64_partial_resume_js_stats,
          (uint32_t route, void *from_tb, void *to_tb, void *func_ptr,
           uint32_t primary, uint32_t secondary, uint32_t calls,
           uint32_t max_calls, uint32_t res_low, uint32_t state_flags,
           uint32_t helper_flags), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.partialResume ||
      (stats.partialResume = {
        enabled: true,
        samples: 0,
        byRoute: {},
	        byState: {},
	        byTransition: {},
	        byResult: {},
	        byHelperAccessClass: {},
	        recent: [],
	      });
    const routeNames = [
      'unknown',
      'superblock',
      'trace-runtime',
      'normal-force-tci',
      'normal-wasm-instance',
      'normal-tci-counter',
      'normal-tci-gc',
      'normal-instantiate',
    ];
    const ptrHex = value => {
      const bigint = typeof value === 'bigint' ? value :
        BigInt(Math.trunc(Number(value) || 0));
      return '0x' + bigint.toString(16);
    };
	    const flags = Number(state_flags) >>> 0;
	    const helperFlags = Number(helper_flags) >>> 0;
	    const stateNames = [];
    if (flags & 1) {
      stateNames.push('tb-null');
    }
    if (flags & 2) {
      stateNames.push('same-tb');
    }
    if (flags & 4) {
      stateNames.push('changed-tb');
    }
    if (flags & 8) {
      stateNames.push('resume-current');
    }
    if (flags & 16) {
      stateNames.push('do-init');
    }
    if (flags & 32) {
      stateNames.push('store-helper-exit');
    }
    if (flags & 64) {
      stateNames.push('called-wasm');
    }
    if (flags & 128) {
      stateNames.push('resume-next-match');
    }
    if (flags & 256) {
      stateNames.push('resume-next-miss');
    }
	    const fromHex = ptrHex(from_tb);
	    const toHex = ptrHex(to_tb);
	    const funcKey = String(func_ptr || 0);
	    const routeName = routeNames[Number(route) >>> 0] || 'unknown';
	    const stateKey = stateNames.join('+') || 'none';
	    const helperAccessClassFromFlags = flags => {
	      const any = (flags & 1) !== 0;
	      const loadMmu = (flags & 2) !== 0;
	      const storeMmu = (flags & 4) !== 0;
	      const other = (flags & 8) !== 0;
	      if (!any) {
	        return 'none';
	      }
	      if (storeMmu && !loadMmu && !other) {
	        return 'store-mmu-only';
	      }
	      if (loadMmu && !storeMmu && !other) {
	        return 'load-mmu-only';
	      }
	      if (loadMmu && storeMmu) {
	        return 'load+store-mmu';
	      }
	      if (storeMmu) {
	        return 'store-mixed';
	      }
	      if (loadMmu) {
	        return 'load-mixed';
	      }
	      return 'helper';
	    };
	    const tbHelperAccessClass =
	      helperAccessClassFromFlags(helperFlags);
	    const transitionKey = !to_tb ? 'tb-null' :
	      (fromHex === toHex ? 'same-tb' : 'changed-tb');
	    const sample = {
      route: routeName,
      from: fromHex,
      to: toHex,
      transition: transitionKey,
      primary: Number(primary) >>> 0,
      secondary: Number(secondary) >>> 0,
      calls: Number(calls) >>> 0,
      maxCalls: Number(max_calls) >>> 0,
      funcPtr: funcKey,
	      resLow: Number(res_low) >>> 0,
	      stateFlags: flags,
	      state: stateKey,
	      helperAccessFlags: helperFlags,
	      tbHelperAccessClass,
	      at: Date.now(),
	    };
    const buildRoot = stats.superblockBuilds || {};
    const funcMeta = buildRoot._funcMeta ?
      buildRoot._funcMeta.get(funcKey) || null : null;
    if (funcMeta) {
      sample.buildReason = funcMeta.reason;
      sample.buildSource = funcMeta.source;
      sample.buildKey = funcMeta.key;
      sample.tbs = funcMeta.tbs;
      sample.missingInstanceTbs = funcMeta.missingInstanceTbs;
	      sample.helperClass = funcMeta.helperClass;
	      sample.helperAccessClass = funcMeta.helperAccessClass;
      sample.helperChainKey = funcMeta.helperChainKey;
      sample.helperImportNames = funcMeta.helperImportNames || [];
	      sample.inlineBody = funcMeta.inlineBody;
	      sample.inlineCheckpointStats = funcMeta.inlineCheckpointStats;
	      sample.returnOnResumeCurrent = funcMeta.returnOnResumeCurrent;
	      sample.advanceResumeCurrentToNextTb =
	        funcMeta.advanceResumeCurrentToNextTb;
	      sample.advanceResumeCurrentClearResult =
	        funcMeta.advanceResumeCurrentClearResult;
	      sample.consumeResumeCurrent = funcMeta.consumeResumeCurrent;
	      sample.consumeResumeCurrentMax = funcMeta.consumeResumeCurrentMax;
	      sample.consumeResumeCurrentRequireSameTb =
	        funcMeta.consumeResumeCurrentRequireSameTb;
	      sample.consumeResumeCurrentResetDoInit =
	        funcMeta.consumeResumeCurrentResetDoInit;
	    }
	    if (!sample.helperAccessClass) {
	      sample.helperAccessClass = tbHelperAccessClass;
	    }
	    root.samples++;
    root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1;
    root.byState[stateKey] = (root.byState[stateKey] || 0) + 1;
    root.byTransition[transitionKey] =
      (root.byTransition[transitionKey] || 0) + 1;
	    root.byResult[String(sample.resLow)] =
	      (root.byResult[String(sample.resLow)] || 0) + 1;
	    root.byHelperAccessClass[sample.helperAccessClass] =
	      (root.byHelperAccessClass[sample.helperAccessClass] || 0) + 1;
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 128) {
      root.recent.shift();
    }
    root.updatedAt = sample.at;
    stats.updatedAt = sample.at;
});

EM_JS_PRE(void, wasm64_tcg_boundary_trace_js_stats,
          (uint32_t route, uint32_t route_flags, void *from_tb, void *to_tb,
           void *expected_next_tb, void *func_ptr, uint32_t res_low,
           uint32_t state_flags, uint32_t helper_flags,
           uint32_t to_helper_flags, uint64_t entry_pc, uint64_t to_pc,
           uint64_t expected_next_pc, uint64_t final_pc), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.tcgBoundaryTrace ||
      (stats.tcgBoundaryTrace = {
        enabled: true,
        samples: 0,
        byRoute: {},
        byState: {},
        byTransition: {},
        byHelperAccessClass: {},
        byToHelperAccessClass: {},
        byRouteAndState: {},
        byExpectedNext: {},
        byEntryPc: {},
        byToPc: {},
        byFinalPc: {},
        byPcEdge: {},
        byHpetDelta: {},
        recent: [],
      });
    const routeNames = [
      'unknown',
      'superblock',
      'trace-runtime',
      'normal-force-tci',
      'normal-wasm-instance',
      'normal-tci-counter',
      'normal-tci-gc',
      'normal-instantiate',
      'runtime-budget',
      'instantiate-budget',
    ];
    const ptrBig = value => typeof value === 'bigint' ?
      BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0));
    const ptrHex = value => '0x' + ptrBig(value).toString(16);
    const ptrZero = value => ptrBig(value) === 0n;
    const ptrEq = (a, b) => ptrBig(a) === ptrBig(b);
    const u64Hex = value => {
      const raw = typeof value === 'bigint' ?
        BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0));
      return '0x' + raw.toString(16);
    };
    const bump = (obj, key) => {
      obj[key] = (obj[key] || 0) + 1;
    };
    const helperAccessClassFromFlags = flags => {
      flags = Number(flags) >>> 0;
      const any = (flags & 1) !== 0;
      const loadMmu = (flags & 2) !== 0;
      const storeMmu = (flags & 4) !== 0;
      const other = (flags & 8) !== 0;
      if (!any) {
        return 'none';
      }
      if (storeMmu && !loadMmu && !other) {
        return 'store-mmu-only';
      }
      if (loadMmu && !storeMmu && !other) {
        return 'load-mmu-only';
      }
      if (loadMmu && storeMmu) {
        return 'load+store-mmu';
      }
      if (storeMmu) {
        return 'store-mixed';
      }
      if (loadMmu) {
        return 'load-mixed';
      }
      return 'helper';
    };
    const stateKeyFromFlags = flags => {
      const names = [];
      flags = Number(flags) >>> 0;
      if (flags & 1) {
        names.push('tb-null');
      }
      if (flags & 2) {
        names.push('same-tb');
      }
      if (flags & 4) {
        names.push('changed-tb');
      }
      if (flags & 8) {
        names.push('resume-current');
      }
      if (flags & 16) {
        names.push('do-init');
      }
      if (flags & 32) {
        names.push('store-helper-exit');
      }
      if (flags & 64) {
        names.push('called-wasm');
      }
      if (flags & 128) {
        names.push('resume-next-match');
      }
      if (flags & 256) {
        names.push('resume-next-miss');
      }
      return names.join('+') || 'none';
    };
    const routeId = Number(route) >>> 0;
    const routeName = routeNames[routeId] || 'unknown';
    const stateKey = stateKeyFromFlags(state_flags);
    const helperClass = helperAccessClassFromFlags(helper_flags);
    const toHelperClass = helperAccessClassFromFlags(to_helper_flags);
    let transition = 'tb-null';
    let expectedNext = 'none';
    if (!ptrZero(to_tb)) {
      if (ptrEq(to_tb, from_tb)) {
        transition = 'same-tb';
      } else if (!ptrZero(expected_next_tb) && ptrEq(to_tb, expected_next_tb)) {
        transition = 'expected-next';
      } else {
        transition = 'changed-tb';
      }
    }
    if (!ptrZero(expected_next_tb)) {
      expectedNext = ptrEq(to_tb, expected_next_tb) ? 'match' : 'miss';
    }
    const entryPcHex = u64Hex(entry_pc);
    const toPcHex = u64Hex(to_pc);
    const expectedNextPcHex = u64Hex(expected_next_pc);
    const finalPcHex = u64Hex(final_pc);
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const tcg = globalThis.__qemuWasm64TcgStats || {};
    const sample = {
      route: routeName,
      routeId,
      routeFlags: Number(route_flags) >>> 0,
      traceDispatched: (Number(route_flags) & 2) !== 0,
      superblockDispatched: (Number(route_flags) & 4) !== 0,
      normalTbExecuted: (Number(route_flags) & 8) !== 0,
      calledWasm: (Number(route_flags) & 16) !== 0,
      transition,
      expectedNext,
      from: ptrHex(from_tb),
      to: ptrHex(to_tb),
      expectedNextTb: ptrHex(expected_next_tb),
      funcPtr: ptrHex(func_ptr),
      entryPc: entryPcHex,
      toPc: toPcHex,
      expectedNextPc: expectedNextPcHex,
      finalPc: finalPcHex,
      resLow: Number(res_low) >>> 0,
      stateFlags: Number(state_flags) >>> 0,
      state: stateKey,
      helperAccessFlags: Number(helper_flags) >>> 0,
      helperAccessClass: helperClass,
      toHelperAccessFlags: Number(to_helper_flags) >>> 0,
      toHelperAccessClass: toHelperClass,
      hpetDelta,
      entries: Number(tcg.entries || 0),
      exits: Number(tcg.exits || 0),
      schedules: Number(tcg.schedules || 0),
      guestTimerProgress: Number(tcg.guestTimerProgress || 0),
      at: Date.now(),
    };

    root.samples++;
    bump(root.byRoute, routeName);
    bump(root.byState, stateKey);
    bump(root.byTransition, transition);
    bump(root.byHelperAccessClass, helperClass);
    bump(root.byToHelperAccessClass, toHelperClass);
    bump(root.byRouteAndState, `${routeName}|${stateKey}`);
    bump(root.byExpectedNext, expectedNext);
    bump(root.byEntryPc, entryPcHex);
    bump(root.byToPc, toPcHex);
    bump(root.byFinalPc, finalPcHex);
    bump(root.byPcEdge, `${entryPcHex}>${toPcHex}`);
    bump(root.byHpetDelta, String(hpetDelta));
    root.last = sample;
    root.recent.push(sample);
    let limit = 512;
    const env = globalThis.__qemuWasm64Env || {};
    const limitRaw = Number(env.QEMU_WASM64_TCG_BOUNDARY_TRACE_LIMIT || 512);
    if (Number.isFinite(limitRaw) && limitRaw > 0) {
      limit = Math.min(Math.trunc(limitRaw), 32768);
    }
    while (root.recent.length > limit) {
      root.recent.shift();
    }
    root.updatedAt = sample.at;
    stats.updatedAt = sample.at;
});

EM_JS_PRE(void, wasm64_post873_tb_exit_edge_js_stats,
          (uint32_t route, uint32_t route_flags, void *from_tb, void *to_tb,
           void *expected_next_tb, void *func_ptr, uint32_t res_low,
           uint32_t loop_count, uint32_t loop_budget, uint32_t helper_flags,
           uint32_t to_helper_flags, int32_t from_counter, int32_t to_counter,
           uint32_t from_wasm_size, uint32_t to_wasm_size, uint64_t entry_pc,
           uint64_t to_pc, uint64_t expected_next_pc, uint64_t final_pc), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const env = globalThis.__qemuWasm64Env || {};
    const exactRoot = stats.postdiffExactProbe || {};
    const pc5510e0 = Number(exactRoot.pc5510e0Enter || 0);
    const pc5b1120 = Number(exactRoot.pc5b1120Enter || 0);
    const pc5b11dd = Number(exactRoot.pc5b11ddEnter || 0);
    const cfg = (name, fallback) => {
      const raw = Number(env[name]);
      return Number.isFinite(raw) ? Math.trunc(raw) : fallback;
    };
    const minPc5510e0 = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5510E0', 0);
    const maxPc5510e0 = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5510E0', 2000);
    const minPc5b1120 = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5B1120', 36000);
    const maxPc5b1120 = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5B1120', 0);
    const minPc5b11dd = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MIN_PC5B11DD', 860);
    const maxPc5b11dd = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_MAX_PC5B11DD', 900);
    const inWindow =
      pc5510e0 >= minPc5510e0 &&
      (!maxPc5510e0 || pc5510e0 <= maxPc5510e0) &&
      pc5b1120 >= minPc5b1120 &&
      (!maxPc5b1120 || pc5b1120 <= maxPc5b1120) &&
      pc5b11dd >= minPc5b11dd &&
      (!maxPc5b11dd || pc5b11dd <= maxPc5b11dd);
    const root = stats.post873TbExitEdgeTrace ||
      (stats.post873TbExitEdgeTrace = {
        enabled: true,
        considered: 0,
        samples: 0,
        outsideWindow: 0,
        byFromPc: {},
        byToPc: {},
        byFinalPc: {},
        byEdge: {},
        byExact: {},
        byTransition: {},
        byExpectedNext: {},
        byHelperAccessClass: {},
        recent: [],
      });
    const ptrBig = value => typeof value === 'bigint' ?
      BigInt.asUintN(64, value) : BigInt.asUintN(64,
        BigInt(Math.trunc(Number(value) || 0)));
    const ptrHex = value => '0x' + ptrBig(value).toString(16);
    const pcHex = value => ptrHex(value);
    const pcName = value => {
      const pc = ptrBig(value);
      if (pc === 0x7df4495510e0n) {
        return 'pc5510e0';
      }
      if (pc === 0x7df4495b10ebn) {
        return 'pc5b10eb';
      }
      if (pc === 0x7df4495b1120n) {
        return 'pc5b1120';
      }
      if (pc === 0x7df4495b11ban) {
        return 'pc5b11ba';
      }
      if (pc === 0x7df4495b11ddn) {
        return 'pc5b11dd';
      }
      if (pc === 0x7df4495b1210n) {
        return 'pc5b1210';
      }
      if (pc === 0xfffff80030dd19c0n) {
        return 'pc30dd19c0';
      }
      if (pc === 0xfffff8002e2dc455n) {
        return 'pc2e2dc455';
      }
      if (pc === 0n) {
        return 'zero';
      }
      return pcHex(value);
    };
    const bump = (obj, key) => {
      obj[key] = (obj[key] || 0) + 1;
    };
    const helperAccessClassFromFlags = flags => {
      flags = Number(flags) >>> 0;
      const any = (flags & 1) !== 0;
      const loadMmu = (flags & 2) !== 0;
      const storeMmu = (flags & 4) !== 0;
      const other = (flags & 8) !== 0;
      if (!any) {
        return 'none';
      }
      if (storeMmu && !loadMmu && !other) {
        return 'store-mmu-only';
      }
      if (loadMmu && !storeMmu && !other) {
        return 'load-mmu-only';
      }
      if (loadMmu && storeMmu && !other) {
        return 'load-store-mmu-only';
      }
      return 'mixed-or-other';
    };
    const routeNames = [
      'unknown',
      'superblock',
      'trace-runtime',
      'normal-force-tci',
      'normal-wasm-instance',
      'normal-tci-counter',
      'normal-tci-gc',
      'normal-instantiate',
      'runtime-budget',
      'instantiate-budget',
    ];
    const routeName = routeNames[Number(route) >>> 0] || 'unknown';
    const fromPcName = pcName(entry_pc);
    const toPcName = pcName(to_pc);
    const finalPcName = pcName(final_pc);
    const expectedNextPcName = pcName(expected_next_pc);
    const fromPtr = ptrHex(from_tb);
    const toPtr = ptrHex(to_tb);
    const expectedPtr = ptrHex(expected_next_tb);
    const transition = ptrBig(to_tb) === 0n ? 'tb-null' :
      (ptrBig(from_tb) === ptrBig(to_tb) ? 'same-tb' :
       (ptrBig(expected_next_tb) !== 0n &&
        ptrBig(to_tb) === ptrBig(expected_next_tb) ?
        'expected-next' : 'changed-tb'));
    const expectedNext = ptrBig(expected_next_tb) === 0n ? 'none' :
      (ptrBig(to_tb) === ptrBig(expected_next_tb) ? 'match' : 'miss');
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const tcg = globalThis.__qemuWasm64TcgStats || {};
    const selected = tcg.selectedPcLoopStats || {};
    const selectedLast = selected.last ? {
      key: selected.last.key || null,
      guestPc: selected.last.guestPc || null,
      loops: Number(selected.last.loops || 0),
      route: Number(selected.last.route || 0),
      helperAccessClass: selected.last.helperAccessClass || null,
    } : null;
    const exact = { pc5510e0, pc5b1120, pc5b11dd };
    const exactKey = `${pc5510e0}/${pc5b1120}/${pc5b11dd}`;
    const now = Date.now();

    root.considered++;
    if (!inWindow) {
      root.outsideWindow++;
      root.lastOutside = {
        exact,
        fromPc: fromPcName,
        toPc: toPcName,
        finalPc: finalPcName,
        at: now,
      };
      root.updatedAt = now;
      stats.updatedAt = now;
      return;
    }

    const sample = {
      route: routeName,
      routeId: Number(route) >>> 0,
      routeFlags: Number(route_flags) >>> 0,
      traceDispatched: (Number(route_flags) & 2) !== 0,
      superblockDispatched: (Number(route_flags) & 4) !== 0,
      normalTbExecuted: (Number(route_flags) & 8) !== 0,
      calledWasm: (Number(route_flags) & 16) !== 0,
      transition,
      expectedNext,
      from: fromPtr,
      to: toPtr,
      expectedNextTb: expectedPtr,
      funcPtr: ptrHex(func_ptr),
      fromPc: fromPcName,
      toPc: toPcName,
      expectedNextPc: expectedNextPcName,
      finalPc: finalPcName,
      entryPc: pcHex(entry_pc),
      toPcHex: pcHex(to_pc),
      expectedNextPcHex: pcHex(expected_next_pc),
      finalPcHex: pcHex(final_pc),
      resLow: Number(res_low) >>> 0,
      loopCount: Number(loop_count) >>> 0,
      loopBudget: Number(loop_budget) >>> 0,
      fromCounter: Number(from_counter) | 0,
      toCounter: Number(to_counter) | 0,
      fromWasmSize: Number(from_wasm_size) >>> 0,
      toWasmSize: Number(to_wasm_size) >>> 0,
      helperAccessFlags: Number(helper_flags) >>> 0,
      helperAccessClass: helperAccessClassFromFlags(helper_flags),
      toHelperAccessFlags: Number(to_helper_flags) >>> 0,
      toHelperAccessClass: helperAccessClassFromFlags(to_helper_flags),
      exact,
      exactKey,
      hpetDelta: Number(hpet.minPeriodOverrideCallbackDelta || 0),
      entries: Number(tcg.entries || 0),
      exits: Number(tcg.exits || 0),
      schedules: Number(tcg.schedules || 0),
      guestTimerProgress: Number(tcg.guestTimerProgress || 0),
      selectedLast,
      at: now,
    };

    root.samples++;
    bump(root.byFromPc, fromPcName);
    bump(root.byToPc, toPcName);
    bump(root.byFinalPc, finalPcName);
    bump(root.byEdge, `${fromPcName}>${toPcName}`);
    bump(root.byExact, exactKey);
    bump(root.byTransition, transition);
    bump(root.byExpectedNext, expectedNext);
    bump(root.byHelperAccessClass, sample.helperAccessClass);
    root.last = sample;
    if (pc5b11dd < 873 && fromPcName === 'pc5b1120') {
      root.lastBefore873Pc5b1120Exit = sample;
    }
    if (pc5b11dd >= 873 && fromPcName === 'pc5b1120') {
      root.lastAtOrAfter873Pc5b1120Exit = sample;
      if (!root.firstAtOrAfter873Pc5b1120Exit) {
        root.firstAtOrAfter873Pc5b1120Exit = sample;
      }
    }
    if (pc5b11dd >= 873 && fromPcName !== 'pc5b1120') {
      root.lastAtOrAfter873NonPc5b1120Exit = sample;
      if (!root.firstAtOrAfter873NonPc5b1120Exit) {
        root.firstAtOrAfter873NonPc5b1120Exit = sample;
      }
    }
    if (pc5b11dd >= 872 && finalPcName === 'pc5b11ba') {
      root.lastFinalPc5b11ba = sample;
      if (!root.firstFinalPc5b11ba) {
        root.firstFinalPc5b11ba = sample;
      }
    }
    if (pc5b11dd >= 873 && fromPcName === 'pc5b11ba') {
      root.lastAtOrAfter873Pc5b11baExit = sample;
      if (!root.firstAtOrAfter873Pc5b11baExit) {
        root.firstAtOrAfter873Pc5b11baExit = sample;
      }
    }
    if (pc5b11dd >= 873 && finalPcName === 'pc5b1210') {
      root.lastFinalPc5b1210 = sample;
      if (!root.firstFinalPc5b1210) {
        root.firstFinalPc5b1210 = sample;
      }
    }
    if (pc5b11dd >= 873 && fromPcName === 'pc5b1210') {
      root.lastAtOrAfter873Pc5b1210Exit = sample;
      if (!root.firstAtOrAfter873Pc5b1210Exit) {
        root.firstAtOrAfter873Pc5b1210Exit = sample;
      }
    }
    root.recent.push(sample);
    let limit = cfg(
      'QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE_RECENT_MAX', 192);
    if (!Number.isFinite(limit) || limit <= 0) {
      limit = 192;
    }
    limit = Math.min(limit, 4096);
    while (root.recent.length > limit) {
      root.recent.shift();
    }
    root.updatedAt = now;
    stats.updatedAt = now;
});

EM_JS_PRE(void, wasm64_superblock_resume_followup_js_stats,
          (void *prev_from_tb, void *resume_tb, void *entry_tb, void *to_tb,
           void *func_ptr, uint32_t route, uint32_t route_flags,
           uint32_t prev_chain_len, uint32_t prev_actual_tbs,
           uint32_t res_low, uint32_t state_flags, uint32_t prev_state_flags,
           uint32_t prev_helper_flags, uint32_t entry_helper_flags,
           void *entry_next_tb, void *entry_instance_func,
           void *entry_superblock_func, uint32_t entry_trace_hot_count,
           int32_t entry_counter, uint32_t entry_header_flags,
           uint32_t entry_superblock_chain_len,
           uint32_t entry_superblock_helper_flags,
           uint32_t entry_superblock_negative_until_hot_count,
           uint32_t entry_min_hits, uint32_t entry_min_exec_tbs,
           void *entry_next_next_tb, void *entry_next_instance_func,
           uint32_t entry_next_trace_hot_count,
           uint32_t entry_next_header_flags,
           uint32_t entry_next_helper_flags,
           uint32_t entry_next_load_helper_count,
           uint32_t entry_next_store_helper_count,
           uint32_t entry_next_other_helper_count,
           uint32_t entry_next_first_helper_kind,
           uint32_t entry_next_last_helper_kind,
           uint64_t entry_pc, uint64_t final_pc), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockResumeFollowups ||
      (stats.superblockResumeFollowups = {
        enabled: true,
        samples: 0,
        byRoute: {},
        byEntryRelation: {},
        byFinalRelation: {},
        byState: {},
        byPrevState: {},
        byPrevHelperAccessClass: {},
        byEntryHelperAccessClass: {},
        byEntryHasNextTb: {},
        byEntryHotEnough: {},
        byEntryHasInstance: {},
        byEntryHasSuperblockFunc: {},
        byEntrySuperblockChainLen: {},
        byEntryNegativeCacheActive: {},
        byEntryNextHotEnough: {},
        byEntryNextHelperAccessClass: {},
        byEntryNextFirstHelperKind: {},
        byEntryNextLastHelperKind: {},
        byEntryNextHelperShape: {},
        byEntryPc: {},
        byFinalPc: {},
        recent: [],
      });
    const routeNames = [
      'unknown',
      'superblock',
      'trace-runtime',
      'normal-force-tci',
      'normal-wasm-instance',
      'normal-tci-counter',
      'normal-tci-gc',
      'normal-instantiate',
      'runtime-budget',
      'instantiate-budget',
    ];
    const ptrBig = value => typeof value === 'bigint' ?
      BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0));
    const ptrHex = value => '0x' + ptrBig(value).toString(16);
    const ptrLow = value => Number(ptrBig(value) & 0xffffffffn) >>> 0;
    const ptrEq = (a, b) => ptrBig(a) === ptrBig(b);
    const ptrZero = value => ptrBig(value) === 0n;
    const stateKeyFromFlags = flags => {
      const names = [];
      flags = Number(flags) >>> 0;
      if (flags & 1) {
        names.push('tb-null');
      }
      if (flags & 2) {
        names.push('same-tb');
      }
      if (flags & 4) {
        names.push('changed-tb');
      }
      if (flags & 8) {
        names.push('resume-current');
      }
      if (flags & 16) {
        names.push('do-init');
      }
      if (flags & 32) {
        names.push('store-helper-exit');
      }
      if (flags & 64) {
        names.push('called-wasm');
      }
      if (flags & 128) {
        names.push('resume-next-match');
      }
      if (flags & 256) {
        names.push('resume-next-miss');
      }
      return names.join('+') || 'none';
    };
    const helperAccessClassFromFlags = flags => {
      flags = Number(flags) >>> 0;
      const any = (flags & 1) !== 0;
      const loadMmu = (flags & 2) !== 0;
      const storeMmu = (flags & 4) !== 0;
      const other = (flags & 8) !== 0;
      if (!any) {
        return 'none';
      }
      if (storeMmu && !loadMmu && !other) {
        return 'store-mmu-only';
      }
      if (loadMmu && !storeMmu && !other) {
        return 'load-mmu-only';
      }
      if (loadMmu && storeMmu) {
        return 'load+store-mmu';
      }
      if (storeMmu) {
        return 'store-mixed';
      }
      if (loadMmu) {
        return 'load-mixed';
      }
      return 'helper';
    };
    const helperKindName = kind => {
      switch (Number(kind) >>> 0) {
      case 1:
        return 'load-mmu';
      case 2:
        return 'store-mmu';
      case 3:
        return 'other';
      default:
        return 'none';
      }
    };
    const routeId = Number(route) >>> 0;
    const routeName = routeNames[routeId] || 'unknown';
    const flags = Number(route_flags) >>> 0;
    const entryRelation = ptrEq(entry_tb, resume_tb) ? 'resume-entry' :
      'other-entry';
    let finalRelation = 'tb-null';
    if (!ptrZero(to_tb)) {
      if (ptrEq(to_tb, entry_tb)) {
        finalRelation = 'same-entry';
      } else if (ptrEq(to_tb, resume_tb)) {
        finalRelation = 'same-resume';
      } else {
        finalRelation = 'changed';
      }
    }
    const stateKey = stateKeyFromFlags(state_flags);
    const prevStateKey = stateKeyFromFlags(prev_state_flags);
    const prevHelperAccessClass =
      helperAccessClassFromFlags(prev_helper_flags);
    const entryHelperAccessClass =
      helperAccessClassFromFlags(entry_helper_flags);
    const at = Date.now();
    const sample = {
      route: routeName,
      routeId,
      entryRelation,
      finalRelation,
      prevFrom: ptrHex(prev_from_tb),
      resumeTb: ptrHex(resume_tb),
      entryTb: ptrHex(entry_tb),
      toTb: ptrHex(to_tb),
      funcPtr: ptrHex(func_ptr),
      entryNextTb: ptrHex(entry_next_tb),
      entryNextNextTb: ptrHex(entry_next_next_tb),
      entryInstanceFunc: ptrHex(entry_instance_func),
      entryNextInstanceFunc: ptrHex(entry_next_instance_func),
      entrySuperblockFunc: ptrHex(entry_superblock_func),
      prevFromLow: ptrLow(prev_from_tb),
      resumeTbLow: ptrLow(resume_tb),
      entryTbLow: ptrLow(entry_tb),
      toTbLow: ptrLow(to_tb),
      entryNextTbLow: ptrLow(entry_next_tb),
      entryNextNextTbLow: ptrLow(entry_next_next_tb),
      prevChainLen: Number(prev_chain_len) >>> 0,
      prevActualTbs: Number(prev_actual_tbs) >>> 0,
      resLow: Number(res_low) >>> 0,
      stateFlags: Number(state_flags) >>> 0,
      state: stateKey,
      prevStateFlags: Number(prev_state_flags) >>> 0,
      prevState: prevStateKey,
      prevHelperAccessClass,
      entryHelperAccessClass,
      routeFlags: flags,
      matchedEntry: (flags & 1) !== 0,
      traceDispatched: (flags & 2) !== 0,
      superblockDispatched: (flags & 4) !== 0,
      normalTbExecuted: (flags & 8) !== 0,
      calledWasm: (flags & 16) !== 0,
      entryTraceHotCount: Number(entry_trace_hot_count) >>> 0,
      entryCounter: Number(entry_counter) | 0,
      entryHeaderFlags: Number(entry_header_flags) >>> 0,
      entryHasCall: ((Number(entry_header_flags) >>> 0) & 1) !== 0,
      entryHelperBoundary:
        ((Number(entry_header_flags) >>> 0) & 2) !== 0,
      entryHasNextTb: !ptrZero(entry_next_tb),
      entryNextHasNextTb: !ptrZero(entry_next_next_tb),
      entryHasInstance: !ptrZero(entry_instance_func),
      entryNextHasInstance: !ptrZero(entry_next_instance_func),
      entryHasSuperblockFunc: !ptrZero(entry_superblock_func),
      entrySuperblockChainLen: Number(entry_superblock_chain_len) >>> 0,
      entrySuperblockHelperAccessClass:
        helperAccessClassFromFlags(entry_superblock_helper_flags),
      entrySuperblockNegativeUntilHotCount:
        Number(entry_superblock_negative_until_hot_count) >>> 0,
      entryMinHits: Number(entry_min_hits) >>> 0,
      entryMinExecTbs: Number(entry_min_exec_tbs) >>> 0,
      entryHotEnough:
        (Number(entry_trace_hot_count) >>> 0) >=
        (Number(entry_min_hits) >>> 0),
      entryNegativeCacheActive:
        (Number(entry_superblock_negative_until_hot_count) >>> 0) >
        (Number(entry_trace_hot_count) >>> 0),
      entryNextTraceHotCount: Number(entry_next_trace_hot_count) >>> 0,
      entryNextHeaderFlags: Number(entry_next_header_flags) >>> 0,
      entryNextHelperBoundary:
        ((Number(entry_next_header_flags) >>> 0) & 2) !== 0,
      entryNextHelperAccessClass:
        helperAccessClassFromFlags(entry_next_helper_flags),
      entryNextLoadHelperCount:
        Number(entry_next_load_helper_count) >>> 0,
      entryNextStoreHelperCount:
        Number(entry_next_store_helper_count) >>> 0,
      entryNextOtherHelperCount:
        Number(entry_next_other_helper_count) >>> 0,
      entryNextFirstHelperKind:
        helperKindName(entry_next_first_helper_kind),
      entryNextLastHelperKind:
        helperKindName(entry_next_last_helper_kind),
      entryNextHotEnough:
        (Number(entry_next_trace_hot_count) >>> 0) >=
        (Number(entry_min_hits) >>> 0),
      entryPc: ptrLow(entry_pc),
      finalPc: ptrLow(final_pc),
      at,
    };
    sample.entryPcHex = ptrHex(entry_pc);
    sample.finalPcHex = ptrHex(final_pc);
    sample.entryNextHelperShape =
      `${sample.entryNextFirstHelperKind}->${sample.entryNextLastHelperKind}` +
      `|ld${sample.entryNextLoadHelperCount}` +
      `|st${sample.entryNextStoreHelperCount}` +
      `|oth${sample.entryNextOtherHelperCount}`;
    root.samples++;
    root.byRoute[routeName] = (root.byRoute[routeName] || 0) + 1;
    root.byEntryRelation[entryRelation] =
      (root.byEntryRelation[entryRelation] || 0) + 1;
    root.byFinalRelation[finalRelation] =
      (root.byFinalRelation[finalRelation] || 0) + 1;
    root.byState[stateKey] = (root.byState[stateKey] || 0) + 1;
    root.byPrevState[prevStateKey] =
      (root.byPrevState[prevStateKey] || 0) + 1;
    root.byPrevHelperAccessClass[prevHelperAccessClass] =
      (root.byPrevHelperAccessClass[prevHelperAccessClass] || 0) + 1;
    root.byEntryHelperAccessClass[entryHelperAccessClass] =
      (root.byEntryHelperAccessClass[entryHelperAccessClass] || 0) + 1;
    const countBool = (map, value) => {
      const key = value ? 'true' : 'false';
      map[key] = (map[key] || 0) + 1;
    };
    countBool(root.byEntryHasNextTb, sample.entryHasNextTb);
    countBool(root.byEntryHotEnough, sample.entryHotEnough);
    countBool(root.byEntryHasInstance, sample.entryHasInstance);
    countBool(root.byEntryHasSuperblockFunc,
              sample.entryHasSuperblockFunc);
    countBool(root.byEntryNegativeCacheActive,
              sample.entryNegativeCacheActive);
    countBool(root.byEntryNextHotEnough, sample.entryNextHotEnough);
    root.byEntrySuperblockChainLen[sample.entrySuperblockChainLen] =
      (root.byEntrySuperblockChainLen[sample.entrySuperblockChainLen] || 0) + 1;
    root.byEntryNextHelperAccessClass[sample.entryNextHelperAccessClass] =
      (root.byEntryNextHelperAccessClass[sample.entryNextHelperAccessClass] ||
       0) + 1;
    root.byEntryNextFirstHelperKind[sample.entryNextFirstHelperKind] =
      (root.byEntryNextFirstHelperKind[sample.entryNextFirstHelperKind] ||
       0) + 1;
    root.byEntryNextLastHelperKind[sample.entryNextLastHelperKind] =
      (root.byEntryNextLastHelperKind[sample.entryNextLastHelperKind] ||
       0) + 1;
    root.byEntryNextHelperShape[sample.entryNextHelperShape] =
      (root.byEntryNextHelperShape[sample.entryNextHelperShape] || 0) + 1;
    root.byEntryPc[sample.entryPcHex] =
      (root.byEntryPc[sample.entryPcHex] || 0) + 1;
    root.byFinalPc[sample.finalPcHex] =
      (root.byFinalPc[sample.finalPcHex] || 0) + 1;
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 128) {
      root.recent.shift();
    }
    root.updatedAt = at;
    stats.updatedAt = at;
});

EM_JS_PRE(void, wasm64_superblock_entry_pc_call_limit_js_stats,
          (uint64_t entry_pc, uint64_t range_low, uint64_t range_high,
           uint32_t limit, uint32_t call_count, uint32_t skip_count,
           uint32_t helper_flags, uint32_t phase,
           uint32_t pre_progress_seen, uint32_t pre_progress_disabled,
           uint32_t pre_progress_calls, uint32_t pre_progress_actual_tbs,
           uint32_t pre_progress_cap_progress_actual_tbs,
           uint32_t calls_at_progress), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockExec ||
      (stats.superblockExec = {
        enabled: true,
        samples: 0,
        calls: 0,
        totalTbs: 0,
        totalActualTbs: 0,
        byOutcome: {},
        byLength: {},
        byActualLength: {},
        byResult: {},
        byState: {},
        byHelperAccessClass: {},
        byStateAndHelperAccessClass: {},
        byFinalTbIndex: {},
        byStateAndFinalTbIndex: {},
        byFinalTbModuleHelperAccessClass: {},
        byFinalTbModuleGuestPc: {},
        byChainSignature: {},
        byModuleGuestPc: {},
        recent: [],
      });
    const ptrBig = value => typeof value === 'bigint' ?
      BigInt.asUintN(64, value) : BigInt(Math.trunc(Number(value) || 0));
    const ptrHex = value => '0x' + ptrBig(value).toString(16);
    const helperAccessClassFromFlags = flags => {
      flags = Number(flags) >>> 0;
      const any = (flags & 1) !== 0;
      const loadMmu = (flags & 2) !== 0;
      const storeMmu = (flags & 4) !== 0;
      const other = (flags & 8) !== 0;
      if (!any) {
        return 'none';
      }
      if (storeMmu && !loadMmu && !other) {
        return 'store-mmu-only';
      }
      if (loadMmu && !storeMmu && !other) {
        return 'load-mmu-only';
      }
      if (loadMmu && storeMmu) {
        return 'load+store-mmu';
      }
      if (storeMmu) {
        return 'store-mixed';
      }
      if (loadMmu) {
        return 'load-mixed';
      }
      return 'helper';
    };
    const rangeKey =
      `${ptrHex(range_low)}..${ptrHex(range_high)}:${Number(limit) >>> 0}`;
    const pcKey = ptrHex(entry_pc);
    const helperKey = helperAccessClassFromFlags(helper_flags);
    const phaseNames = ['none', 'pre-progress', 'post-progress', 'disabled',
      'post-input-pre-interrupt'];
    const phaseId = Number(phase) >>> 0;
    const phaseName = phaseNames[phaseId] || `unknown-${phaseId}`;
    const progressSample = {
      phase: phaseName,
      preProgressSeen: (Number(pre_progress_seen) >>> 0) !== 0,
      preProgressDisabled: (Number(pre_progress_disabled) >>> 0) !== 0,
      preProgressCalls: Number(pre_progress_calls) >>> 0,
      preProgressActualTbs: Number(pre_progress_actual_tbs) >>> 0,
      preProgressCapProgressActualTbs:
        Number(pre_progress_cap_progress_actual_tbs) >>> 0,
      callsAtLastProgress: Number(calls_at_progress) >>> 0,
    };
    const rangeRoot = root.byEntryPcCallLimitRange ||
      (root.byEntryPcCallLimitRange = {});
    const pcRoot = root.byEntryPcCallLimitPc ||
      (root.byEntryPcCallLimitPc = {});
    const rangeEntry = rangeRoot[rangeKey] ||
      (rangeRoot[rangeKey] = {
        reports: 0,
        rawSkips: 0,
        allowedCalls: 0,
        limit: Number(limit) >>> 0,
        byHelperAccessClass: {},
        byPhase: {},
        byEntryPc: {},
      });
    const pcEntry = pcRoot[pcKey] ||
      (pcRoot[pcKey] = {
        reports: 0,
        range: rangeKey,
        rawSkips: 0,
        byHelperAccessClass: {},
        byPhase: {},
      });
    const rawSkips = Number(skip_count) >>> 0;
    const allowedCalls = Number(call_count) >>> 0;
    rangeEntry.reports++;
    rangeEntry.rawSkips = Math.max(Number(rangeEntry.rawSkips || 0), rawSkips);
    rangeEntry.allowedCalls =
      Math.max(Number(rangeEntry.allowedCalls || 0), allowedCalls);
    rangeEntry.byHelperAccessClass[helperKey] =
      (rangeEntry.byHelperAccessClass[helperKey] || 0) + 1;
    rangeEntry.byPhase[phaseName] = (rangeEntry.byPhase[phaseName] || 0) + 1;
    rangeEntry.byEntryPc[pcKey] = (rangeEntry.byEntryPc[pcKey] || 0) + 1;
    rangeEntry.maxPreProgressCalls = Math.max(
      Number(rangeEntry.maxPreProgressCalls || 0),
      progressSample.preProgressCalls);
    rangeEntry.maxPreProgressActualTbs = Math.max(
      Number(rangeEntry.maxPreProgressActualTbs || 0),
      progressSample.preProgressActualTbs);
    rangeEntry.maxPreProgressCapProgressActualTbs = Math.max(
      Number(rangeEntry.maxPreProgressCapProgressActualTbs || 0),
      progressSample.preProgressCapProgressActualTbs);
    rangeEntry.maxCallsAtLastProgress = Math.max(
      Number(rangeEntry.maxCallsAtLastProgress || 0),
      progressSample.callsAtLastProgress);
    pcEntry.reports++;
    pcEntry.rawSkips = Math.max(Number(pcEntry.rawSkips || 0), rawSkips);
    pcEntry.byHelperAccessClass[helperKey] =
      (pcEntry.byHelperAccessClass[helperKey] || 0) + 1;
    pcEntry.byPhase[phaseName] = (pcEntry.byPhase[phaseName] || 0) + 1;
    pcEntry.maxPreProgressCalls = Math.max(
      Number(pcEntry.maxPreProgressCalls || 0),
      progressSample.preProgressCalls);
    pcEntry.maxPreProgressActualTbs = Math.max(
      Number(pcEntry.maxPreProgressActualTbs || 0),
      progressSample.preProgressActualTbs);
    pcEntry.maxPreProgressCapProgressActualTbs = Math.max(
      Number(pcEntry.maxPreProgressCapProgressActualTbs || 0),
      progressSample.preProgressCapProgressActualTbs);
    pcEntry.maxCallsAtLastProgress = Math.max(
      Number(pcEntry.maxCallsAtLastProgress || 0),
      progressSample.callsAtLastProgress);
    root.lastEntryPcCallLimit = {
      range: rangeKey,
      entryPc: pcKey,
      helperAccessClass: helperKey,
      limit: Number(limit) >>> 0,
      allowedCalls,
      rawSkips,
      progress: progressSample,
      at: Date.now(),
    };
    stats.updatedAt = root.lastEntryPcCallLimit.at;
});

EM_JS_PRE(void, wasm64_superblock_exec_js_stats,
          (uint32_t tbs, uint32_t actual_tbs, uint32_t outcome,
           uint32_t calls, uint32_t max_calls, void *func_ptr,
           void *final_tb_ptr, uint32_t res_low, uint32_t state_flags), {
    const outcomeNames = [
      'unknown',
      'called',
      'disabled',
      'not-hot',
      'no-func',
      'call-limit',
      'host-event',
      'too-short',
      'actual-tb-limit',
      'helper-free-actual-tb-limit',
	      'store-mmu-actual-tb-limit',
	      'entry-pc-call-limit',
	      'entry-pc-call-limit-cooldown',
	      'helper-free-store-ratio-limit',
	    ];
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockExec ||
      (stats.superblockExec = {
        enabled: true,
        samples: 0,
        calls: 0,
        totalTbs: 0,
        totalActualTbs: 0,
        byOutcome: {},
        byLength: {},
        byActualLength: {},
        byResult: {},
        byState: {},
        byHelperAccessClass: {},
        byStateAndHelperAccessClass: {},
        byFinalTbIndex: {},
        byStateAndFinalTbIndex: {},
        byFinalTbModuleHelperAccessClass: {},
        byFinalTbModuleGuestPc: {},
        byChainSignature: {},
        byModuleGuestPc: {},
        recent: [],
      });
    root.byHelperAccessClass = root.byHelperAccessClass || {};
    root.byStateAndHelperAccessClass =
      root.byStateAndHelperAccessClass || {};
    root.byFinalTbIndex = root.byFinalTbIndex || {};
    root.byStateAndFinalTbIndex = root.byStateAndFinalTbIndex || {};
    root.byFinalTbModuleHelperAccessClass =
      root.byFinalTbModuleHelperAccessClass || {};
    root.byFinalTbModuleGuestPc = root.byFinalTbModuleGuestPc || {};
    root.byChainSignature = root.byChainSignature || {};
    root.byModuleGuestPc = root.byModuleGuestPc || {};
    const outcomeName = outcomeNames[Number(outcome) >>> 0] || 'unknown';
    const len = Number(tbs) >>> 0;
    const actualLen = Number(actual_tbs) >>> 0;
    const funcKey = String(func_ptr || 0);
    const finalTbPtrKey = String(final_tb_ptr || 0);
    const buildRoot = stats.superblockBuilds || {};
    const funcMeta = buildRoot._funcMeta ?
      buildRoot._funcMeta.get(funcKey) || null : null;
    const resultKey = String(Number(res_low) >>> 0);
    const stateNames = [];
    const flags = Number(state_flags) >>> 0;
    function snapshotHelperTrace(trace) {
      if (!trace) {
        return null;
      }
      return {
        key: trace.key,
        calls: trace.calls,
        throws: trace.throws,
        uChecks: trace.uChecks,
        uZero: trace.uZero,
	        uNonZero: trace.uNonZero,
	        helperStopChecks: trace.helperStopChecks || 0,
	        helperStopHits: trace.helperStopHits || 0,
	        retaddrMapped: trace.retaddrMapped || 0,
	        retaddrUnmapped: trace.retaddrUnmapped || 0,
	        ctxSnapshots: trace.ctxSnapshots || 0,
	        ctxMissing: trace.ctxMissing || 0,
	        ctxTbPtrChanged: trace.ctxTbPtrChanged || 0,
	        ctxDoInitChanged: trace.ctxDoInitChanged || 0,
	        ctxRunTbsChanged: trace.ctxRunTbsChanged || 0,
	        byName: { ...trace.byName },
	        asyncBefore: { ...trace.asyncBefore },
	        asyncAfter: { ...trace.asyncAfter },
	        byRetaddrTb: { ...trace.byRetaddrTb },
	        byRetaddrWasmTb: { ...trace.byRetaddrWasmTb },
	        byCtxDoInitBefore: { ...trace.byCtxDoInitBefore },
	        byCtxDoInitAfter: { ...trace.byCtxDoInitAfter },
	        recent: trace.recent.slice(-16),
	        updatedAt: trace.updatedAt || null,
	      };
    }
    if (flags & 1) {
      stateNames.push('tb-null');
    }
    if (flags & 2) {
      stateNames.push('same-tb');
    }
    if (flags & 4) {
      stateNames.push('changed-tb');
    }
    if (flags & 8) {
      stateNames.push('resume-current');
    }
    if (flags & 16) {
      stateNames.push('do-init');
    }
    if (flags & 32) {
      stateNames.push('store-helper-exit');
    }
    if (flags & 128) {
      stateNames.push('resume-next-match');
    }
    if (flags & 256) {
      stateNames.push('resume-next-miss');
    }
    const stateKey = stateNames.join('+') || 'none';
    const sample = {
      outcome: outcomeName,
      tbs: len,
      actualTbs: actualLen,
      calls: Number(calls) >>> 0,
      maxCalls: Number(max_calls) >>> 0,
      funcPtr: funcKey,
      resLow: Number(res_low) >>> 0,
      stateFlags: flags,
      state: stateKey,
      at: Date.now(),
    };
    if (funcMeta) {
      sample.buildReason = funcMeta.reason;
      sample.buildSource = funcMeta.source;
      sample.buildKey = funcMeta.key;
      sample.missingInstanceTbs = funcMeta.missingInstanceTbs;
      sample.imports = funcMeta.imports;
      sample.uniqueHelpers = funcMeta.uniqueHelpers;
      sample.helperImports = funcMeta.helperImports;
      sample.wasmBytes = funcMeta.wasmBytes;
      sample.fusedBytes = funcMeta.fusedBytes;
      sample.directBlockInit = funcMeta.directBlockInit;
      sample.stopAfterHelper = funcMeta.stopAfterHelper;
      sample.inlineBody = funcMeta.inlineBody;
      sample.inlineCheckpointStats = funcMeta.inlineCheckpointStats;
      sample.returnOnResumeCurrent = funcMeta.returnOnResumeCurrent;
      sample.advanceResumeCurrentToNextTb =
        funcMeta.advanceResumeCurrentToNextTb;
      sample.advanceResumeCurrentClearResult =
        funcMeta.advanceResumeCurrentClearResult;
      sample.consumeResumeCurrent = funcMeta.consumeResumeCurrent;
      sample.consumeResumeCurrentMax = funcMeta.consumeResumeCurrentMax;
      sample.consumeResumeCurrentRequireSameTb =
        funcMeta.consumeResumeCurrentRequireSameTb;
      sample.consumeResumeCurrentResetDoInit =
        funcMeta.consumeResumeCurrentResetDoInit;
      sample.dispatcher = funcMeta.dispatcher;
      sample.helperClass = funcMeta.helperClass;
      sample.helperAccessClass = funcMeta.helperAccessClass;
      sample.helperNames = funcMeta.helperNames;
      sample.helperChainKey = funcMeta.helperChainKey;
      sample.helperImportNames = funcMeta.helperImportNames;
      sample.helperImportNameOverflow = funcMeta.helperImportNameOverflow;
      sample.moduleTbPtrs = funcMeta.moduleTbPtrs || [];
      sample.moduleGuestPcs = funcMeta.moduleGuestPcs || [];
      sample.moduleGuestPcSignature =
        funcMeta.moduleGuestPcSignature ||
        (sample.moduleGuestPcs || []).join('>');
      sample.moduleWasmSizes = funcMeta.moduleWasmSizes || [];
      sample.moduleHelperClasses = funcMeta.moduleHelperClasses || [];
      sample.moduleHelperAccessClasses =
        funcMeta.moduleHelperAccessClasses || [];
      sample.moduleHelperNames = funcMeta.moduleHelperNames || [];
      sample.moduleHelperNameOverflows =
        funcMeta.moduleHelperNameOverflows || [];
      sample.helperTrace = snapshotHelperTrace(funcMeta.helperTrace);
    }
    sample.helperAccessClass = sample.helperAccessClass || 'unknown';
    let finalTbIndexKey = finalTbPtrKey === '0' ? 'none' : 'external';
    if (finalTbPtrKey !== '0') {
      sample.finalTbPtr = finalTbPtrKey;
    }
    if (funcMeta && Array.isArray(funcMeta.moduleTbPtrs)) {
      const finalTbIndex = funcMeta.moduleTbPtrs.indexOf(finalTbPtrKey);
      if (finalTbIndex >= 0) {
        finalTbIndexKey = String(finalTbIndex);
        sample.finalTbIndex = finalTbIndex;
        sample.finalTbModuleWasmSize =
          (funcMeta.moduleWasmSizes || [])[finalTbIndex] || 0;
        sample.finalTbModuleHelperClass =
          (funcMeta.moduleHelperClasses || [])[finalTbIndex] || 'none';
        sample.finalTbModuleHelperAccessClass =
          (funcMeta.moduleHelperAccessClasses || [])[finalTbIndex] || 'none';
        sample.finalTbModuleGuestPc =
          (funcMeta.moduleGuestPcs || [])[finalTbIndex] || null;
        sample.finalTbModuleHelperNames =
          (funcMeta.moduleHelperNames || [])[finalTbIndex] || [];
        sample.finalTbModuleHelperNameOverflow =
          (funcMeta.moduleHelperNameOverflows || [])[finalTbIndex] || 0;
      }
    }
    sample.finalTbIndexKey = finalTbIndexKey;
    const lengthKey = String(len);
    const actualLengthKey = String(actualLen);
    const lengthEntry = root.byLength[lengthKey] ||
      (root.byLength[lengthKey] = { samples: 0 });
    const actualLengthEntry = root.byActualLength[actualLengthKey] ||
      (root.byActualLength[actualLengthKey] = { samples: 0 });
    const helperAccessKey = sample.helperAccessClass;
    const helperAccessEntry = root.byHelperAccessClass[helperAccessKey] ||
      (root.byHelperAccessClass[helperAccessKey] = {
        samples: 0,
        calls: 0,
        totalTbs: 0,
        totalActualTbs: 0,
        byOutcome: {},
        byState: {},
        byLength: {},
        byActualLength: {},
        byFinalTbIndex: {},
        byFinalTbModuleHelperAccessClass: {},
      });
    helperAccessEntry.byFinalTbIndex =
      helperAccessEntry.byFinalTbIndex || {};
    helperAccessEntry.byFinalTbModuleHelperAccessClass =
      helperAccessEntry.byFinalTbModuleHelperAccessClass || {};
    const stateHelperKey = `${stateKey}|${helperAccessKey}`;
    const stateFinalTbKey = `${stateKey}|${finalTbIndexKey}`;
    const finalModuleHelperAccessKey =
      sample.finalTbModuleHelperAccessClass || 'none';
    const finalModuleGuestPcKey =
      sample.finalTbModuleGuestPc || 'none';
    root.samples++;
    root.byOutcome[outcomeName] = (root.byOutcome[outcomeName] || 0) + 1;
    root.byResult[resultKey] = (root.byResult[resultKey] || 0) + 1;
    root.byState[stateKey] = (root.byState[stateKey] || 0) + 1;
    root.byStateAndHelperAccessClass[stateHelperKey] =
      (root.byStateAndHelperAccessClass[stateHelperKey] || 0) + 1;
    root.byFinalTbIndex[finalTbIndexKey] =
      (root.byFinalTbIndex[finalTbIndexKey] || 0) + 1;
    root.byStateAndFinalTbIndex[stateFinalTbKey] =
      (root.byStateAndFinalTbIndex[stateFinalTbKey] || 0) + 1;
    root.byFinalTbModuleHelperAccessClass[finalModuleHelperAccessKey] =
      (root.byFinalTbModuleHelperAccessClass[finalModuleHelperAccessKey] ||
       0) + 1;
    root.byFinalTbModuleGuestPc[finalModuleGuestPcKey] =
      (root.byFinalTbModuleGuestPc[finalModuleGuestPcKey] || 0) + 1;
    lengthEntry.samples++;
    lengthEntry[outcomeName] = (lengthEntry[outcomeName] || 0) + 1;
    actualLengthEntry.samples++;
    actualLengthEntry[outcomeName] =
      (actualLengthEntry[outcomeName] || 0) + 1;
    helperAccessEntry.samples++;
    helperAccessEntry.byOutcome[outcomeName] =
      (helperAccessEntry.byOutcome[outcomeName] || 0) + 1;
    helperAccessEntry.byState[stateKey] =
      (helperAccessEntry.byState[stateKey] || 0) + 1;
    helperAccessEntry.byLength[lengthKey] =
      (helperAccessEntry.byLength[lengthKey] || 0) + 1;
    helperAccessEntry.byActualLength[actualLengthKey] =
      (helperAccessEntry.byActualLength[actualLengthKey] || 0) + 1;
    helperAccessEntry.byFinalTbIndex[finalTbIndexKey] =
      (helperAccessEntry.byFinalTbIndex[finalTbIndexKey] || 0) + 1;
    helperAccessEntry.byFinalTbModuleHelperAccessClass[
      finalModuleHelperAccessKey] =
      (helperAccessEntry.byFinalTbModuleHelperAccessClass[
        finalModuleHelperAccessKey] || 0) + 1;
    if (outcomeName === 'called') {
      root.calls++;
      root.totalTbs += len;
      root.totalActualTbs += actualLen;
      helperAccessEntry.calls++;
      helperAccessEntry.totalTbs += len;
      helperAccessEntry.totalActualTbs += actualLen;
      const moduleGuestPcs = sample.moduleGuestPcs || [];
      const moduleTbPtrs = sample.moduleTbPtrs || [];
      const moduleHelperAccessClasses =
        sample.moduleHelperAccessClasses || [];
      const moduleHelperNames = sample.moduleHelperNames || [];
      const chainSignatureKey = sample.moduleGuestPcSignature || 'none';
      const chainEntry = root.byChainSignature[chainSignatureKey] ||
        (root.byChainSignature[chainSignatureKey] = {
          calls: 0,
          totalTbs: 0,
          totalActualTbs: 0,
          byHelperAccessClass: {},
          byOutcome: {},
        });
      chainEntry.calls++;
      chainEntry.totalTbs += len;
      chainEntry.totalActualTbs += actualLen;
      chainEntry.byHelperAccessClass[helperAccessKey] =
        (chainEntry.byHelperAccessClass[helperAccessKey] || 0) + 1;
      chainEntry.byOutcome[outcomeName] =
        (chainEntry.byOutcome[outcomeName] || 0) + 1;
      for (let i = 0; i < moduleGuestPcs.length; i++) {
        const pcKey = moduleGuestPcs[i] || 'unknown';
        const moduleEntry = root.byModuleGuestPc[pcKey] ||
          (root.byModuleGuestPc[pcKey] = {
            calls: 0,
            byHelperAccessClass: {},
            byModuleHelperAccessClass: {},
            byTbPtr: {},
            byHelperNames: {},
          });
        const moduleAccessKey =
          moduleHelperAccessClasses[i] || helperAccessKey || 'unknown';
        const tbKey = moduleTbPtrs[i] || 'unknown';
        const helperNames = Array.isArray(moduleHelperNames[i]) ?
          moduleHelperNames[i] : [];
        const helperNamesKey = helperNames.length ?
          helperNames.join('+') : (sample.helperChainKey || 'none');
        moduleEntry.calls++;
        moduleEntry.byHelperAccessClass[helperAccessKey] =
          (moduleEntry.byHelperAccessClass[helperAccessKey] || 0) + 1;
        moduleEntry.byModuleHelperAccessClass[moduleAccessKey] =
          (moduleEntry.byModuleHelperAccessClass[moduleAccessKey] || 0) + 1;
        moduleEntry.byTbPtr[tbKey] = (moduleEntry.byTbPtr[tbKey] || 0) + 1;
        moduleEntry.byHelperNames[helperNamesKey] =
          (moduleEntry.byHelperNames[helperNamesKey] || 0) + 1;
      }
      const env = globalThis.__qemuWasm64Env || {};
      const disableAfterHelperChain =
        env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN &&
        !/^(0|false|off|no)$/i.test(String(
          env.QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN));
      const skipAfterHelperChain =
        env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN &&
        !/^(0|false|off|no)$/i.test(String(
          env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN));
      const skipAfterHelperChainCount = Math.max(1, Math.min(1024,
        Number(env.QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN_COUNT || 2) ||
        2));
      const inlineHelperBudget = Math.max(0, Math.min(1000000,
        Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_CALL_BUDGET || 0) ||
        0));
      const inlineHelperUnknownMissingBudget = Math.max(0, Math.min(1000000,
        Number(
          env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET ||
          0) || 0));
      function epochSnapshot() {
        const ml = globalThis.__qemuWasm64MainLoopEpoch || {};
        const host = globalThis.__qemuWasm64HostEvents || {};
        return {
          mainLoopSeq: Number(ml.seq || 0) || 0,
          timerSeq: Number(ml.timerSeq || 0) || 0,
          hostEventSeq: Number(host.seq || 0) || 0,
          at: Date.now(),
        };
      }
      if (disableAfterHelperChain &&
          sample.helperClass && sample.helperClass !== 'none') {
        const helperChainLast = {
          calls: Number(calls) >>> 0,
          helperClass: sample.helperClass,
          helperImportNames: sample.helperImportNames || [],
          key: sample.buildKey || null,
          tbs: len,
          actualTbs: actualLen,
          at: sample.at,
        };
        root.helperChainLast = helperChainLast;
        root.disableAfterHelperChainTriggered = true;
        root.disableAfterHelperChainLast = helperChainLast;
      }
      if (skipAfterHelperChain &&
          sample.helperClass && sample.helperClass !== 'none') {
        const helperChainLast = {
          calls: Number(calls) >>> 0,
          helperClass: sample.helperClass,
          helperImportNames: sample.helperImportNames || [],
          key: sample.buildKey || null,
          tbs: len,
          actualTbs: actualLen,
          at: sample.at,
        };
        root.helperChainLast = helperChainLast;
        root.skipAfterHelperChainPending = Math.max(
          Number(root.skipAfterHelperChainPending || 0),
          skipAfterHelperChainCount);
        root.skipAfterHelperChainLast = helperChainLast;
        root.skipAfterHelperChainConfiguredSkips = skipAfterHelperChainCount;
        root.skipAfterHelperChainTriggers =
          (root.skipAfterHelperChainTriggers || 0) + 1;
      }
      if (sample.inlineBody &&
          sample.helperClass && sample.helperClass !== 'none') {
        if (inlineHelperUnknownMissingBudget > 0 &&
            sample.buildSource === 'unknown' &&
            Number(sample.missingInstanceTbs || 0) > 0) {
          root.inlineHelperUnknownMissingBudgetConfigured =
            inlineHelperUnknownMissingBudget;
          root.inlineHelperUnknownMissingChainCalls =
            (root.inlineHelperUnknownMissingChainCalls || 0) + 1;
          sample.inlineHelperUnknownMissingChainCalls =
            root.inlineHelperUnknownMissingChainCalls;
          sample.inlineHelperUnknownMissingBudget =
            inlineHelperUnknownMissingBudget;
          if (root.inlineHelperUnknownMissingChainCalls >=
              inlineHelperUnknownMissingBudget) {
            root.inlineHelperUnknownMissingBudgetExhausted = true;
            root.inlineHelperUnknownMissingBudgetLast = {
              calls: Number(calls) >>> 0,
              helperClass: sample.helperClass,
              helperImportNames: sample.helperImportNames || [],
              key: sample.buildKey || null,
              tbs: len,
              actualTbs: actualLen,
              missingInstanceTbs: sample.missingInstanceTbs || 0,
              budget: inlineHelperUnknownMissingBudget,
              at: sample.at,
            };
          }
        }
        root.inlineHelperChainCalls =
          (root.inlineHelperChainCalls || 0) + 1;
        sample.inlineHelperChainCalls = root.inlineHelperChainCalls;
        if (inlineHelperBudget > 0) {
          root.inlineHelperBudgetConfigured = inlineHelperBudget;
          const inlineHelperCurrentLimit = Math.max(1, Math.min(1000000,
            Number(root.inlineHelperBudgetCurrentLimit || inlineHelperBudget) ||
            inlineHelperBudget));
          root.inlineHelperBudgetCurrentLimit = inlineHelperCurrentLimit;
          sample.inlineHelperBudgetCurrentLimit = inlineHelperCurrentLimit;
          if (root.inlineHelperChainCalls >= inlineHelperCurrentLimit) {
            const inlineHelperLast = {
              calls: Number(calls) >>> 0,
              helperClass: sample.helperClass,
              helperImportNames: sample.helperImportNames || [],
              key: sample.buildKey || null,
              tbs: len,
              actualTbs: actualLen,
              budget: inlineHelperCurrentLimit,
              at: sample.at,
            };
            root.inlineHelperBudgetExhausted = true;
            root.inlineHelperBudgetEpochBaseline = epochSnapshot();
            inlineHelperLast.epochBaseline =
              root.inlineHelperBudgetEpochBaseline;
            root.inlineHelperBudgetLast = inlineHelperLast;
          }
        }
      }
    }
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 64) {
      root.recent.shift();
    }
    root.updatedAt = sample.at;
    stats.updatedAt = sample.at;
});

EM_JS_PRE(void, wasm64_superblock_boundary_epoch_js_stats,
          (uint32_t phase, uint32_t state_flags, uint32_t helper_flags,
           uint32_t calls, uint32_t max_calls, uint32_t chain_len,
           uint32_t actual_tbs, void *from_tb, void *final_tb,
           void *func_ptr), {
    const stats = globalThis.__qemuWasm64WasmTbStats ||
      (globalThis.__qemuWasm64WasmTbStats = {});
    const root = stats.superblockBoundaryEpochs ||
      (stats.superblockBoundaryEpochs = {
        enabled: true,
        samples: 0,
        byPhase: {},
        byState: {},
        byHelperAccessClass: {},
        byPrevPhase: {},
        recent: [],
      });
    function ptrHex(value) {
      const bigint = typeof value === 'bigint' ? value :
        BigInt(Math.trunc(Number(value) || 0));
      return '0x' + bigint.toString(16);
    }
    function helperAccessClassFromFlags(flags) {
      const any = (flags & 1) !== 0;
      const loadMmu = (flags & 2) !== 0;
      const storeMmu = (flags & 4) !== 0;
      const other = (flags & 8) !== 0;
      if (!any) {
        return 'none';
      }
      if (storeMmu && !loadMmu && !other) {
        return 'store-mmu-only';
      }
      if (loadMmu && !storeMmu && !other) {
        return 'load-mmu-only';
      }
      if (loadMmu && storeMmu) {
        return 'load+store-mmu';
      }
      if (storeMmu) {
        return 'store-mixed';
      }
      if (loadMmu) {
        return 'load-mixed';
      }
      return 'helper';
    }
    function epochSnapshot() {
      const ml = globalThis.__qemuWasm64MainLoopEpoch || {};
      const host = globalThis.__qemuWasm64HostEvents || {};
      return {
        mainLoopSeq: Number(ml.seq || 0) || 0,
        timerSeq: Number(ml.timerSeq || 0) || 0,
        hostEventSeq: Number(host.seq || 0) || 0,
        at: Date.now(),
      };
    }
    function epochDelta(prev, current) {
      if (!prev) {
        return { mainLoopSeq: 0, timerSeq: 0, hostEventSeq: 0 };
      }
      return {
        mainLoopSeq: Math.max(0, current.mainLoopSeq - prev.mainLoopSeq),
        timerSeq: Math.max(0, current.timerSeq - prev.timerSeq),
        hostEventSeq: Math.max(0, current.hostEventSeq - prev.hostEventSeq),
      };
    }
    function bumpDelta(agg, delta) {
      agg.samples = (agg.samples || 0) + 1;
      agg.mainLoopSeq = (agg.mainLoopSeq || 0) + delta.mainLoopSeq;
      agg.timerSeq = (agg.timerSeq || 0) + delta.timerSeq;
      agg.hostEventSeq = (agg.hostEventSeq || 0) + delta.hostEventSeq;
      if (delta.mainLoopSeq || delta.timerSeq || delta.hostEventSeq) {
        agg.nonzero = (agg.nonzero || 0) + 1;
      } else {
        agg.zero = (agg.zero || 0) + 1;
      }
      const timerKey = delta.timerSeq <= 4 ? String(delta.timerSeq) : '5+';
      const mainKey = delta.mainLoopSeq <= 4 ? String(delta.mainLoopSeq) : '5+';
      const hostKey = delta.hostEventSeq <= 4 ? String(delta.hostEventSeq) : '5+';
      agg.byTimerDelta = agg.byTimerDelta || {};
      agg.byMainLoopDelta = agg.byMainLoopDelta || {};
      agg.byHostEventDelta = agg.byHostEventDelta || {};
      agg.byTimerDelta[timerKey] = (agg.byTimerDelta[timerKey] || 0) + 1;
      agg.byMainLoopDelta[mainKey] = (agg.byMainLoopDelta[mainKey] || 0) + 1;
      agg.byHostEventDelta[hostKey] =
        (agg.byHostEventDelta[hostKey] || 0) + 1;
    }
    const phaseNames = ['unknown', 'entry', 'exit'];
    const phaseName = phaseNames[Number(phase) >>> 0] || 'unknown';
    const flags = Number(state_flags) >>> 0;
    const stateNames = [];
    if (flags & 1) {
      stateNames.push('tb-null');
    }
    if (flags & 2) {
      stateNames.push('same-tb');
    }
    if (flags & 4) {
      stateNames.push('changed-tb');
    }
    if (flags & 8) {
      stateNames.push('resume-current');
    }
    if (flags & 16) {
      stateNames.push('do-init');
    }
    if (flags & 32) {
      stateNames.push('store-helper-exit');
    }
    if (flags & 128) {
      stateNames.push('resume-next-match');
    }
    if (flags & 256) {
      stateNames.push('resume-next-miss');
    }
    const stateKey = stateNames.join('+') || 'none';
    const funcKey = String(func_ptr || 0);
    const buildRoot = stats.superblockBuilds || {};
    const meta = buildRoot._funcMeta ?
      buildRoot._funcMeta.get(funcKey) || null : null;
    const helperAccessClass = meta && meta.helperAccessClass ?
      meta.helperAccessClass :
      helperAccessClassFromFlags(Number(helper_flags) >>> 0);
    const epoch = epochSnapshot();
    const prevEpoch = root._lastEpoch || null;
    const delta = epochDelta(prevEpoch, epoch);
    const prevPhase = root._lastPhase || 'none';
    const prevWasStoreCheckpoint = !!root._lastWasStoreCheckpoint;
    const isStoreCheckpointExit = phaseName === 'exit' &&
      (flags & 8) && helperAccessClass === 'store-mmu-only';
    const sample = {
      phase: phaseName,
      prevPhase,
      prevWasStoreCheckpoint,
      state: stateKey,
      helperAccessClass,
      calls: Number(calls) >>> 0,
      maxCalls: Number(max_calls) >>> 0,
      tbs: Number(chain_len) >>> 0,
      actualTbs: Number(actual_tbs) >>> 0,
      from: ptrHex(from_tb),
      finalTb: ptrHex(final_tb),
      funcPtr: funcKey,
      epoch,
      delta,
      storeCheckpointExit: !!isStoreCheckpointExit,
    };
    if (meta) {
      sample.buildReason = meta.reason;
      sample.buildSource = meta.source;
      sample.buildKey = meta.key;
      sample.inlineBody = meta.inlineBody;
      sample.moduleHelperAccessClasses = meta.moduleHelperAccessClasses || [];
      sample.moduleHelperNames = meta.moduleHelperNames || [];
    }
    root.samples++;
    root.byPhase[phaseName] = (root.byPhase[phaseName] || 0) + 1;
    root.byState[stateKey] = (root.byState[stateKey] || 0) + 1;
    root.byHelperAccessClass[helperAccessClass] =
      (root.byHelperAccessClass[helperAccessClass] || 0) + 1;
    root.byPrevPhase[prevPhase] = (root.byPrevPhase[prevPhase] || 0) + 1;
    root.deltaByPhase = root.deltaByPhase || {};
    bumpDelta(root.deltaByPhase[phaseName] ||
              (root.deltaByPhase[phaseName] = {}), delta);
    if (prevWasStoreCheckpoint && phaseName === 'entry') {
      root.afterStoreCheckpointEntries =
        (root.afterStoreCheckpointEntries || 0) + 1;
      root.afterStoreCheckpointEntryDelta =
        root.afterStoreCheckpointEntryDelta || {};
      bumpDelta(root.afterStoreCheckpointEntryDelta, delta);
    }
    if (isStoreCheckpointExit) {
      root.storeCheckpointExits = (root.storeCheckpointExits || 0) + 1;
      root.storeCheckpointExitDelta = root.storeCheckpointExitDelta || {};
      bumpDelta(root.storeCheckpointExitDelta, delta);
    }
    root.last = sample;
    root.recent.push(sample);
    if (root.recent.length > 128) {
      root.recent.shift();
    }
    root._lastEpoch = epoch;
    root._lastPhase = phaseName;
    root._lastWasStoreCheckpoint = !!isStoreCheckpointExit;
    root.updatedAt = epoch.at;
    stats.updatedAt = epoch.at;
});

EM_JS_PRE(int, wasm64_superblock_unknown_missing_budget_admission_blocked,
          (void *func_ptr), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const execRoot = stats.superblockExec || {};
    if (!execRoot.inlineHelperUnknownMissingBudgetExhausted) {
      return 0;
    }

    const env = globalThis.__qemuWasm64Env || {};
    const blockAnyMissing =
      env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET &&
      !/^(0|false|off|no)$/i.test(String(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET));
    const funcKey = String(func_ptr || 0);
    const buildRoot = stats.superblockBuilds || {};
    const meta = buildRoot._funcMeta ?
      buildRoot._funcMeta.get(funcKey) || null : null;
    if (!meta || !meta.inlineBody ||
        !(Number(meta.missingInstanceTbs || 0) > 0) ||
        !meta.helperClass || meta.helperClass === 'none') {
      return 0;
    }
    const unknownMissing = meta.source === 'unknown';
    if (!unknownMissing && !blockAnyMissing) {
      return 0;
    }

    const at = Date.now();
    const counterName = unknownMissing ?
      'inlineHelperUnknownMissingBudgetExecSkips' :
      'inlineHelperMissingAfterUnknownBudgetExecSkips';
    const lastName = unknownMissing ?
      'inlineHelperUnknownMissingBudgetExecSkipLast' :
      'inlineHelperMissingAfterUnknownBudgetExecSkipLast';
    execRoot[counterName] = (execRoot[counterName] || 0) + 1;
    execRoot[lastName] = {
      funcPtr: funcKey,
      key: meta.key || null,
      source: meta.source || null,
      helperClass: meta.helperClass || null,
      helperImportNames: meta.helperImportNames || [],
      missingInstanceTbs: Number(meta.missingInstanceTbs || 0) || 0,
      at,
    };
    execRoot.updatedAt = at;
    stats.updatedAt = at;
    return 1;
});

EM_JS_PRE(int, wasm64_superblock_inline_helper_budget_admission_blocked,
          (void *func_ptr), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const execRoot = stats.superblockExec || {};
    if (!execRoot.inlineHelperBudgetExhausted) {
      return 0;
    }

    const funcKey = String(func_ptr || 0);
    const buildRoot = stats.superblockBuilds || {};
    const meta = buildRoot._funcMeta ?
      buildRoot._funcMeta.get(funcKey) || null : null;
    if (!meta || !meta.inlineBody ||
        !meta.helperClass || meta.helperClass === 'none') {
      return 0;
    }

    const at = Date.now();
    execRoot.inlineHelperBudgetExecSkips =
      (execRoot.inlineHelperBudgetExecSkips || 0) + 1;
    execRoot.inlineHelperBudgetExecSkipLast = {
      funcPtr: funcKey,
      key: meta.key || null,
      source: meta.source || null,
      helperClass: meta.helperClass || null,
      helperAccessClass: meta.helperAccessClass || null,
      helperImportNames: meta.helperImportNames || [],
      budget: execRoot.inlineHelperBudgetConfigured || 0,
      chainCalls: execRoot.inlineHelperChainCalls || 0,
      at,
    };
    execRoot.updatedAt = at;
    stats.updatedAt = at;
    return 1;
});

EM_JS_PRE(int, wasm64_superblock_unknown_missing_budget_exhausted, (void), {
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const execRoot = stats.superblockExec || {};
    return execRoot.inlineHelperUnknownMissingBudgetExhausted ? 1 : 0;
});

EM_JS_PRE(void, wasm64_superblock_inline_helper_revalidation_boundary,
          (uint32_t kind, uint32_t state_flags), {
    const env = globalThis.__qemuWasm64Env || {};
    const normalTbTarget = Math.max(0, Math.min(1000000,
      Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_TBS || 0) ||
      0));
    const normalExitTarget = Math.max(0, Math.min(1000000,
      Number(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_EXITS || 0) ||
      0));
    const mainLoopTarget = Math.max(0, Math.min(1000000,
      Number(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_MAINLOOP_EPOCHS || 0) ||
      0));
    const timerTarget = Math.max(0, Math.min(1000000,
      Number(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_TIMER_EPOCHS || 0) ||
      0));
    const hostEventTarget = Math.max(0, Math.min(1000000,
      Number(
        env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_HOST_EVENT_EPOCHS ||
        0) || 0));
    if (normalTbTarget <= 0 && normalExitTarget <= 0 &&
        mainLoopTarget <= 0 && timerTarget <= 0 && hostEventTarget <= 0) {
      return;
    }
    const stats = globalThis.__qemuWasm64WasmTbStats || {};
    const root = stats.superblockExec || null;
    if (!root || !root.inlineHelperBudgetExhausted) {
      return;
    }
    const at = Date.now();
    const flags = Number(state_flags) >>> 0;
    let rearmReason = null;
    let rearmTarget = 0;
    const epochTargeted =
      mainLoopTarget > 0 || timerTarget > 0 || hostEventTarget > 0;
    function epochSnapshot() {
      const ml = globalThis.__qemuWasm64MainLoopEpoch || {};
      const host = globalThis.__qemuWasm64HostEvents || {};
      return {
        mainLoopSeq: Number(ml.seq || 0) || 0,
        timerSeq: Number(ml.timerSeq || 0) || 0,
        hostEventSeq: Number(host.seq || 0) || 0,
        at: Date.now(),
      };
    }
    function epochDeltas(base, current) {
      return {
        mainLoopSeq: Math.max(0,
          (Number(current.mainLoopSeq) || 0) -
          (Number(base.mainLoopSeq) || 0)),
        timerSeq: Math.max(0,
          (Number(current.timerSeq) || 0) - (Number(base.timerSeq) || 0)),
        hostEventSeq: Math.max(0,
          (Number(current.hostEventSeq) || 0) -
          (Number(base.hostEventSeq) || 0)),
      };
    }
    const epochCurrent = epochTargeted ? epochSnapshot() : null;
    const epochBaseline = epochTargeted ?
      (root.inlineHelperBudgetEpochBaseline || epochCurrent) : null;
    const epochDelta = epochTargeted ?
      epochDeltas(epochBaseline, epochCurrent) : null;
    root.inlineHelperBudgetNormalTbLast = {
      kind: Number(kind) >>> 0,
      stateFlags: flags,
      at,
    };
    if (normalTbTarget > 0) {
      root.inlineHelperBudgetNormalTbBoundaries =
        (root.inlineHelperBudgetNormalTbBoundaries || 0) + 1;
      root.inlineHelperBudgetNormalTbBoundaryTarget = normalTbTarget;
      if (!epochTargeted &&
          root.inlineHelperBudgetNormalTbBoundaries >= normalTbTarget) {
        rearmReason = 'normal-tb';
        rearmTarget = normalTbTarget;
      }
    }
    if (!rearmReason && normalExitTarget > 0 && (flags & 1)) {
      root.inlineHelperBudgetNormalExitBoundaries =
        (root.inlineHelperBudgetNormalExitBoundaries || 0) + 1;
      root.inlineHelperBudgetNormalExitBoundaryTarget = normalExitTarget;
      root.inlineHelperBudgetNormalExitLast = {
        kind: Number(kind) >>> 0,
        stateFlags: flags,
        at,
      };
      if (!epochTargeted &&
          root.inlineHelperBudgetNormalExitBoundaries >= normalExitTarget) {
        rearmReason = 'normal-exit';
        rearmTarget = normalExitTarget;
      }
    }
    if (!rearmReason && epochTargeted) {
      root.inlineHelperBudgetEpochLast = {
        kind: Number(kind) >>> 0,
        stateFlags: flags,
        baseline: epochBaseline,
        current: epochCurrent,
        deltas: epochDelta,
        targets: {
          mainLoopSeq: mainLoopTarget,
          timerSeq: timerTarget,
          hostEventSeq: hostEventTarget,
        },
        at,
      };
      if ((mainLoopTarget <= 0 || epochDelta.mainLoopSeq >= mainLoopTarget) &&
          (timerTarget <= 0 || epochDelta.timerSeq >= timerTarget) &&
          (hostEventTarget <= 0 ||
           epochDelta.hostEventSeq >= hostEventTarget)) {
        rearmReason = 'epoch';
      }
    }
    if (rearmReason) {
      const rearmBudget = Math.max(0, Math.min(1000000,
        Number(env.QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_BUDGET ||
               root.inlineHelperBudgetConfigured || 0) || 0));
      root.inlineHelperBudgetExhausted = false;
      root.inlineHelperChainCalls = 0;
      root.inlineHelperBudgetNormalTbBoundaries = 0;
      root.inlineHelperBudgetNormalExitBoundaries = 0;
      root.inlineHelperBudgetEpochBaseline = null;
      root.inlineHelperBudgetRearmRejects = 0;
      if (rearmBudget > 0) {
        root.inlineHelperBudgetCurrentLimit = rearmBudget;
      }
      root.inlineHelperBudgetRearms =
        (root.inlineHelperBudgetRearms || 0) + 1;
      root.inlineHelperBudgetLastRearm = {
        at,
        kind: Number(kind) >>> 0,
        stateFlags: flags,
        reason: rearmReason,
        target: rearmTarget,
        rearmNormalTbs: normalTbTarget,
        rearmNormalExits: normalExitTarget,
        epochTargets: {
          mainLoopSeq: mainLoopTarget,
          timerSeq: timerTarget,
          hostEventSeq: hostEventTarget,
        },
        epochBaseline,
        epochCurrent,
        epochDeltas: epochDelta,
        rearmBudget,
        rearms: root.inlineHelperBudgetRearms,
      };
    }
    root.updatedAt = at;
    stats.updatedAt = at;
});

EM_JS_PRE(int, wasm64_post_input_force_tci_active, (int cpl), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputTciUntil || 0);
    if (until && Date.now() <= until) {
        return 1;
    }
    const cpl3Until =
      Number(globalThis.__qemuWasm64TcgPostInputTciCpl3Until || 0);
    return (Number(cpl) | 0) === 3 && cpl3Until &&
      Date.now() <= cpl3Until ? 1 : 0;
});
EM_JS_PRE(int, wasm64_trace_post_input_active, (void), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    return until && Date.now() <= until ? 1 : 0;
});
EM_JS_PRE(int, wasm64_superblock_post_input_block_active,
          (uint32_t block_ms), {
    const blockMs = Number(block_ms) >>> 0;
    if (!blockMs) {
      return 0;
    }
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    if (!until || now > until) {
      return 0;
    }
    if (globalThis.__qemuWasm64SuperblockPostInputBlockBoostUntil !== until) {
      globalThis.__qemuWasm64SuperblockPostInputBlockBoostUntil = until;
      globalThis.__qemuWasm64SuperblockPostInputBlockUntil =
        now + Math.min(blockMs, 120000);
    }
    const blockUntil =
      Number(globalThis.__qemuWasm64SuperblockPostInputBlockUntil || 0);
    return blockUntil && now <= blockUntil ? 1 : 0;
});
EM_JS_PRE(int, wasm64_superblock_post_input_interrupt_pending,
          (uint32_t max_ms), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    const now = Date.now();
    if (!until || now > until) {
      return 0;
    }
    const stats = globalThis.__qemuWasm64TcgInterruptStats || {};
    if (globalThis.__qemuWasm64SuperblockPreInterruptGateBoostUntil !==
        until) {
      globalThis.__qemuWasm64SuperblockPreInterruptGateBoostUntil = until;
      globalThis.__qemuWasm64SuperblockPreInterruptGateStartedAt = now;
      globalThis.__qemuWasm64SuperblockPreInterruptGateBaseline =
        Number(stats.targetHandled || 0) >>> 0;
      globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch =
        (Number(globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch || 0) +
         1) >>> 0;
    }
    const maxMs = Number(max_ms) >>> 0;
    if (maxMs) {
      const startedAt = Number(
        globalThis.__qemuWasm64SuperblockPreInterruptGateStartedAt || now);
      if (now > startedAt + maxMs) {
        return 0;
      }
    }
    const baseline = Number(
      globalThis.__qemuWasm64SuperblockPreInterruptGateBaseline || 0) >>> 0;
    const handled = Number(stats.targetHandled || 0) >>> 0;
    return handled <= baseline ? 1 : 0;
});
EM_JS_PRE(uint32_t, wasm64_superblock_post_input_interrupt_epoch, (void), {
    return Number(
      globalThis.__qemuWasm64SuperblockPreInterruptGateEpoch || 0) >>> 0;
});
#endif
#else
static int32_t wasm64_get_js_instantiate_num(void)
{
    return -1;
}

static int32_t wasm64_get_js_int_env(const char *name)
{
    return -1;
}

static uint32_t wasm64_get_js_uint32_env(const char *name)
{
    return UINT32_MAX;
}

static int wasm64_get_js_string_env(const char *name, char *out, int out_size)
{
    (void)name;
    (void)out;
    (void)out_size;
    return 0;
}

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
    uint32_t op_arg_trace_truncated)
{
    (void)pc_low;
    (void)pc_high;
    (void)shape_pc;
    (void)wasm_size;
    (void)qemu_ld_count;
    (void)qemu_st_count;
    (void)qemu_ld_size_mask;
    (void)qemu_st_size_mask;
    (void)qemu_ldst_sig_ptr;
    (void)qemu_ldst_sig_len;
    (void)qemu_ldst_sig_truncated;
    (void)import_name_vec_ptr;
    (void)import_name_vec_size;
    (void)op_stats_ptr;
    (void)op_stats_len;
    (void)op_trace_ptr;
    (void)op_trace_len;
    (void)op_trace_truncated;
    (void)op_arg_trace_format_ptr;
    (void)op_arg_trace_argc_ptr;
    (void)op_arg_trace_args_ptr;
    (void)op_arg_trace_len;
    (void)op_arg_trace_arg_max;
    (void)op_arg_trace_truncated;
}
#endif

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
static bool wasm64_tci_pc_range_enabled(CPUArchState *env)
{
    static int initialized;
    static uint32_t low;
    static uint32_t high;
    static uint32_t max_hits;
    static uint32_t hits;
    static bool enabled;
    uint32_t pc;

    if (!env) {
        return false;
    }
    if (!initialized) {
        initialized = 1;
        low = wasm64_get_js_uint32_env("QEMU_WASM64_TCI_PC_LOW");
        high = wasm64_get_js_uint32_env("QEMU_WASM64_TCI_PC_HIGH");
        if (low != UINT32_MAX) {
            if (high == UINT32_MAX || high < low) {
                high = low;
            }
            max_hits = wasm64_get_js_uint32_env(
                "QEMU_WASM64_TCI_PC_MAX_HITS");
            if (max_hits == UINT32_MAX) {
                max_hits = 0;
            }
            enabled = true;
        }
    }
    pc = wasm64_i386_pc(env);
    if (!enabled || pc < low || pc > high) {
        return false;
    }
    if (max_hits && hits >= max_hits) {
        return false;
    }
    hits++;
    return true;
}
#else
static bool wasm64_tci_pc_range_enabled(CPUArchState *env)
{
    return false;
}
#endif

#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
static uint32_t wasm64_get_host_event_seq(void)
{
    return 0;
}

static void wasm64_host_event_js_stats(uint32_t seq)
{
}

static uint32_t wasm64_get_post_input_runtime_tb_budget(uint32_t fallback_budget)
{
    return fallback_budget;
}

static uint32_t wasm64_get_post_input_same_tb_loop_budget(
    uint32_t fallback_budget)
{
    return fallback_budget;
}

static uint32_t wasm64_get_post_input_pc_same_tb_loop_budget(
    uint32_t fallback_budget, uint64_t guest_pc)
{
    (void)guest_pc;
    return fallback_budget;
}

static int wasm64_post_input_pc_force_tci_active(uint64_t guest_pc)
{
    (void)guest_pc;
    return 0;
}

static void wasm64_late_route_bucket_js_stats(void *tb_ptr, uint64_t guest_pc,
                                              uint32_t route,
                                              uint32_t header_flags,
                                              uint32_t helper_flags,
                                              int32_t counter,
                                              uint32_t has_instance,
                                              uint64_t observed_count,
                                              uint32_t sample_stride)
{
    (void)tb_ptr;
    (void)guest_pc;
    (void)route;
    (void)header_flags;
    (void)helper_flags;
    (void)counter;
    (void)has_instance;
    (void)observed_count;
    (void)sample_stride;
}

static int wasm64_late_route_cstats_js_active(uint64_t observed_count)
{
    (void)observed_count;
    return 0;
}

static void wasm64_late_route_cstats_js_flush(uint64_t observed_count,
                                              uint64_t active_records,
                                              uint64_t flush_count,
                                              uint32_t flush_interval,
                                              void *counts_ptr)
{
    (void)observed_count;
    (void)active_records;
    (void)flush_count;
    (void)flush_interval;
    (void)counts_ptr;
}

static void wasm64_late_route_top_tb_js_stats(void *tb_ptr, uint64_t guest_pc,
                                              uint32_t count, uint32_t route,
                                              uint32_t helper_class,
                                              uint32_t helper_flags,
                                              int32_t counter,
                                              uint32_t requires_wasm,
                                              uint32_t load_count,
                                              uint32_t store_count,
                                              uint32_t other_count,
                                              uint32_t first_kind,
                                              uint32_t last_kind,
                                              uint64_t active_records,
                                              uint64_t records,
                                              uint64_t flush_count,
                                              uint32_t capacity,
                                              void *import_name_ptr,
                                              uint32_t import_name_size)
{
    (void)tb_ptr;
    (void)guest_pc;
    (void)count;
    (void)route;
    (void)helper_class;
    (void)helper_flags;
    (void)counter;
    (void)requires_wasm;
    (void)load_count;
    (void)store_count;
    (void)other_count;
    (void)first_kind;
    (void)last_kind;
    (void)active_records;
    (void)records;
    (void)flush_count;
    (void)capacity;
    (void)import_name_ptr;
    (void)import_name_size;
}

static void wasm64_late_route_control_js_stats(uint32_t route,
                                               uint32_t helper_class,
                                               uint64_t active_records,
                                               uint64_t exits,
                                               uint32_t min_active_records,
                                               uint32_t exit_interval)
{
    (void)route;
    (void)helper_class;
    (void)active_records;
    (void)exits;
    (void)min_active_records;
    (void)exit_interval;
}

static void wasm64_same_tb_loop_js_stats(void *tb_ptr, uint32_t count,
                                         uint32_t route, uint64_t guest_pc,
                                         uint32_t helper_flags)
{
}

static void wasm64_trace_js_stats(void *from_tb, void *to_tb, uint32_t source,
                                  uint32_t hits, uint32_t exec_count,
                                  uint32_t direct_count, uint32_t flags,
                                  uint32_t min_hits)
{
}

static void wasm64_trace_dispatch_js_stats(uint32_t tbs, uint32_t reason)
{
}

static void wasm64_trace_runtime_probe_js_stats(uint32_t reason,
                                                uint32_t flags,
                                                uint32_t hits,
                                                uint32_t has_instance)
{
}

static int wasm64_post_input_force_tci_active(int cpl)
{
    return 0;
}

static int wasm64_trace_post_input_active(void)
{
    return 0;
}

static int wasm64_superblock_post_input_block_active(uint32_t block_ms)
{
    (void)block_ms;
    return 0;
}

static int wasm64_superblock_post_input_interrupt_pending(uint32_t max_ms)
{
    (void)max_ms;
    return 0;
}

static uint32_t wasm64_superblock_post_input_interrupt_epoch(void)
{
    return 0;
}
#endif

static void tcg_wasm64_op_stats_emit(const char *line)
{
    fprintf(stderr, "%s\n", line);
#ifdef __EMSCRIPTEN__
    emscripten_console_log(line);
#endif
}

static void tcg_wasm64_op_stats_dump(void)
{
    if (!tcg_wasm64_op_stats_enabled()) {
        return;
    }

    tcg_wasm64_op_stats_emit("[wasm64-op-stats] begin");
    for (int i = 0; i < NB_OPS; i++) {
        uint64_t gen = qatomic_read(&wasm64_op_gen_count[i]);
        uint64_t tci = qatomic_read(&wasm64_op_tci_exec_count[i]);
        uint64_t wasm = qatomic_read(&wasm64_op_wasm_exec_count[i]);

        if (gen || tci || wasm) {
            g_autofree char *line =
                g_strdup_printf("[wasm64-op-stats] op=%s gen=%" PRIu64
                                " tci_exec=%" PRIu64 " wasm_exec=%" PRIu64,
                                tcg_op_defs[i].name, gen, tci, wasm);
            tcg_wasm64_op_stats_emit(line);
        }
    }
    tcg_wasm64_op_stats_emit("[wasm64-op-stats] end");
}

bool tcg_wasm64_op_stats_enabled(void)
{
    const char *env;
    int32_t js_value;
    char js_env[64];

    if (wasm64_op_stats_enabled >= 0) {
        return wasm64_op_stats_enabled;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_OP_STATS");
    if (js_value >= 0) {
        wasm64_op_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_TCG_OP_STATS");
        wasm64_op_stats_enabled = env && *env && !g_str_equal(env, "0");
    }
    if (wasm64_op_stats_enabled && !wasm64_op_stats_atexit_registered) {
        const char *interval = getenv("QEMU_WASM64_TCG_OP_STATS_INTERVAL");
        const char *max_dumps = getenv("QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS");

        if (wasm64_get_js_string_env("QEMU_WASM64_TCG_OP_STATS_INTERVAL",
                                     js_env, sizeof(js_env)) > 0) {
            qemu_strtou64(js_env, NULL, 0, &wasm64_op_stats_interval);
        } else if (interval && *interval) {
            qemu_strtou64(interval, NULL, 0, &wasm64_op_stats_interval);
        }

        if (wasm64_get_js_string_env("QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS",
                                     js_env, sizeof(js_env)) > 0) {
            qemu_strtou64(js_env, NULL, 0, &wasm64_op_stats_max_dumps);
        } else if (max_dumps && *max_dumps) {
            qemu_strtou64(max_dumps, NULL, 0, &wasm64_op_stats_max_dumps);
        }
        atexit(tcg_wasm64_op_stats_dump);
        wasm64_op_stats_atexit_registered = true;
    }
    return wasm64_op_stats_enabled;
}

static bool wasm64_qemu_ldst_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_stats_enabled >= 0) {
        return wasm64_qemu_ldst_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_QEMU_LDST_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_stats_enabled = js_value != 0;
        return wasm64_qemu_ldst_stats_enabled != 0;
    }
    env = getenv("QEMU_WASM64_QEMU_LDST_STATS");
    wasm64_qemu_ldst_stats_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_qemu_ldst_stats_enabled != 0;
}

static bool wasm64_read_u64_js_or_env(const char *name, uint64_t *value)
{
    const char *env;
    char js_value[64];

    if (wasm64_get_js_string_env(name, js_value, sizeof(js_value)) > 0 &&
        qemu_strtou64(js_value, NULL, 0, value) == 0) {
        return true;
    }

    env = getenv(name);
    return env && *env && qemu_strtou64(env, NULL, 0, value) == 0;
}

static bool wasm64_qemu_ldst_pc_stats_is_enabled(void)
{
    const char *env;
    uint64_t pc, low, high;
    int32_t js_value;
    bool has_range;

    if (wasm64_qemu_ldst_pc_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_QEMU_LDST_PC_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_STATS");
        wasm64_qemu_ldst_pc_stats_enabled = env && *env &&
            !g_regex_match_simple("^(0|false|off|no)$", env,
                                  G_REGEX_CASELESS, 0);
    }
    if (!wasm64_qemu_ldst_pc_stats_enabled) {
        return false;
    }

    if (wasm64_read_u64_js_or_env("QEMU_WASM64_QEMU_LDST_PC_STATS_PC",
                                  &pc)) {
        low = pc;
        high = pc;
        has_range = true;
    } else {
        low = 0;
        high = 0;
        has_range = wasm64_read_u64_js_or_env(
            "QEMU_WASM64_QEMU_LDST_PC_STATS_PC_LOW", &low);
        if (!wasm64_read_u64_js_or_env(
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

static bool wasm64_qemu_ldst_pc_split_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_pc_split_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_split_stats_enabled != 0 &&
            wasm64_qemu_ldst_pc_stats_is_enabled();
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_split_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS");
        wasm64_qemu_ldst_pc_split_stats_enabled = env && *env &&
            !g_regex_match_simple("^(0|false|off|no)$", env,
                                  G_REGEX_CASELESS, 0);
    }

    return wasm64_qemu_ldst_pc_split_stats_enabled != 0 &&
        wasm64_qemu_ldst_pc_stats_is_enabled();
}

static bool wasm64_qemu_ldst_pc_ordinal_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_qemu_ldst_pc_ordinal_stats_enabled >= 0) {
        return wasm64_qemu_ldst_pc_ordinal_stats_enabled != 0 &&
            wasm64_qemu_ldst_pc_stats_is_enabled();
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS");
    if (js_value >= 0) {
        wasm64_qemu_ldst_pc_ordinal_stats_enabled = js_value != 0;
    } else {
        env = getenv("QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS");
        wasm64_qemu_ldst_pc_ordinal_stats_enabled = env && *env &&
            !g_regex_match_simple("^(0|false|off|no)$", env,
                                  G_REGEX_CASELESS, 0);
    }

    return wasm64_qemu_ldst_pc_ordinal_stats_enabled != 0 &&
        wasm64_qemu_ldst_pc_stats_is_enabled();
}

static bool wasm64_exact_preprobe_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_exact_preprobe_stats_enabled >= 0) {
        return wasm64_exact_preprobe_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS");
    if (js_value >= 0) {
        wasm64_exact_preprobe_stats_enabled = js_value != 0;
        return wasm64_exact_preprobe_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS");
    wasm64_exact_preprobe_stats_enabled = env && *env &&
        strcmp(env, "0") != 0;
    return wasm64_exact_preprobe_stats_enabled != 0;
}

static bool wasm64_postdiff_workunit_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_workunit_stats_enabled >= 0) {
        return wasm64_postdiff_workunit_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_POSTDIFF_WORKUNIT_STATS");
    if (js_value >= 0) {
        wasm64_postdiff_workunit_stats_enabled = js_value != 0;
        return wasm64_postdiff_workunit_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_WORKUNIT_STATS");
    wasm64_postdiff_workunit_stats_enabled = env && *env &&
        strcmp(env, "0") != 0;
    return wasm64_postdiff_workunit_stats_enabled != 0;
}

static bool wasm64_postdiff_exact_probe_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_exact_probe_stats_enabled >= 0) {
        return wasm64_postdiff_exact_probe_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_PROBE");
    if (js_value > 0) {
        wasm64_postdiff_exact_probe_stats_enabled = 1;
        return true;
    }
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH");
    if (js_value >= 0) {
        wasm64_postdiff_exact_probe_stats_enabled = js_value != 0;
        return wasm64_postdiff_exact_probe_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_PROBE");
    wasm64_postdiff_exact_probe_stats_enabled = env && *env &&
        strcmp(env, "0") != 0;
    if (!wasm64_postdiff_exact_probe_stats_enabled) {
        env = getenv("QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH");
        wasm64_postdiff_exact_probe_stats_enabled = env && *env &&
            strcmp(env, "0") != 0;
    }
    return wasm64_postdiff_exact_probe_stats_enabled != 0;
}

static bool wasm64_postdiff_state_contract_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_postdiff_state_contract_stats_enabled >= 0) {
        return wasm64_postdiff_state_contract_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_POSTDIFF_STATE_CONTRACT_STATS");
    if (js_value >= 0) {
        wasm64_postdiff_state_contract_stats_enabled = js_value != 0;
        return wasm64_postdiff_state_contract_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_POSTDIFF_STATE_CONTRACT_STATS");
    wasm64_postdiff_state_contract_stats_enabled = env && *env &&
        strcmp(env, "0") != 0;
    return wasm64_postdiff_state_contract_stats_enabled != 0;
}

static bool wasm64_selected_pc_loop_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_selected_pc_loop_stats_enabled >= 0) {
        return wasm64_selected_pc_loop_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_SELECTED_PC_LOOP_STATS");
    if (js_value >= 0) {
        wasm64_selected_pc_loop_stats_enabled = js_value != 0;
        return wasm64_selected_pc_loop_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_TCG_SELECTED_PC_LOOP_STATS");
    wasm64_selected_pc_loop_stats_enabled = env && *env &&
        strcmp(env, "0") != 0;
    return wasm64_selected_pc_loop_stats_enabled != 0;
}

static uint64_t wasm64_load_u64_env_snapshot(CPUArchState *env,
                                             intptr_t offset)
{
    uint64_t value;

    memcpy(&value, (const uint8_t *)env + offset, sizeof(value));
    return value;
}

static uint32_t wasm64_load_u32_env_snapshot(CPUArchState *env,
                                             intptr_t offset)
{
    uint32_t value;

    memcpy(&value, (const uint8_t *)env + offset, sizeof(value));
    return value;
}

static int32_t wasm64_load_i32_env_snapshot(CPUArchState *env,
                                            intptr_t offset)
{
    int32_t value;

    memcpy(&value, (const uint8_t *)env + offset, sizeof(value));
    return value;
}

static uint8_t wasm64_load_u8_env_snapshot(CPUArchState *env, intptr_t offset)
{
    uint8_t value;

    memcpy(&value, (const uint8_t *)env + offset, sizeof(value));
    return value;
}

static void wasm64_postdiff_state_contract_sample(CPUArchState *env,
                                                  void *tb_ptr,
                                                  uint32_t stage)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
    struct WasmTBHeader *header = tb_ptr;
    uint64_t pc;

    if (!env || !header ||
        !wasm64_postdiff_state_contract_stats_is_enabled()) {
        return;
    }

    pc = header->guest_pc;
    if (pc != 0x7df4495b1120ULL &&
        pc != 0x7df4495b11baULL &&
        pc != 0x7df4495b11ddULL &&
        pc != 0x7df449551000ULL &&
        pc != 0x7df4495510a1ULL &&
        pc != 0x7df4495510c3ULL &&
        pc != 0x7df4495510e0ULL) {
        return;
    }

    wasm64_postdiff_state_contract_js_sample(
        stage, pc,
        wasm64_load_u64_env_snapshot(env, 0x100),
        wasm64_load_u64_env_snapshot(env, 0),
        wasm64_load_u64_env_snapshot(env, 8),
        wasm64_load_u64_env_snapshot(env, 16),
        wasm64_load_u64_env_snapshot(env, 40),
        wasm64_load_u64_env_snapshot(env, 0x110),
        wasm64_load_u64_env_snapshot(env, 0x118),
        wasm64_load_u32_env_snapshot(env, 0x128),
        wasm64_load_u8_env_snapshot(env, -16),
        wasm64_load_i32_env_snapshot(env, -20),
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ALL_HIT],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_MISS],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ALL_HIT],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_MISS],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_PACKED],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_DIRECT_LOOP],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_DIRECT_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_FALLTHROUGH_EXIT]);
#else
    (void)env;
    (void)tb_ptr;
    (void)stage;
#endif
}

void wasm64_postdiff_pc2_clone_progress(CPUArchState *env, uint32_t stage)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
    if (!env || !wasm64_postdiff_state_contract_stats_is_enabled()) {
        return;
    }

    wasm64_postdiff_state_contract_js_sample(
        stage, 0x7df4495510e0ULL,
        wasm64_load_u64_env_snapshot(env, 0x100),
        wasm64_load_u64_env_snapshot(env, 0),
        wasm64_load_u64_env_snapshot(env, 8),
        wasm64_load_u64_env_snapshot(env, 16),
        wasm64_load_u64_env_snapshot(env, 40),
        wasm64_load_u64_env_snapshot(env, 0x110),
        wasm64_load_u64_env_snapshot(env, 0x118),
        wasm64_load_u32_env_snapshot(env, 0x128),
        wasm64_load_u8_env_snapshot(env, -16),
        wasm64_load_i32_env_snapshot(env, -20),
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ALL_HIT],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_MISS],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ALL_HIT],
        wasm64_postdiff_exact_probe_stats[
            WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_MISS],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_PACKED],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_TAKEN_DIRECT_LOOP],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC1_5B1120_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC4_5B11BA_FALLTHROUGH_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_DIRECT_ENTER],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_STORE],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_TAKEN_EXIT],
        wasm64_exact_preprobe_stats[
            WASM64_EXACT_PREPROBE_WORKUNIT_PC3_5B11DD_FALLTHROUGH_EXIT]);
#else
    (void)env;
    (void)stage;
#endif
}

static void wasm64_qemu_ldst_stats_sync(void)
{
#if defined(__EMSCRIPTEN__)
    if (wasm64_qemu_ldst_stats_is_enabled()) {
        wasm64_qemu_ldst_stats_js_sync(
            (double)wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_LD_HIT],
            (double)wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_LD_MISS],
            (double)wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_ST_HIT],
            (double)wasm64_qemu_ldst_stats[WASM64_QEMU_LDST_ST_MISS]);
    }

    if (wasm64_qemu_ldst_pc_stats_is_enabled()) {
        wasm64_qemu_ldst_pc_stats_js_sync(
            wasm64_qemu_ldst_pc_stats_low,
            wasm64_qemu_ldst_pc_stats_high,
            (double)wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_LD_HIT],
            (double)wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_LD_MISS],
            (double)wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_ST_HIT],
            (double)wasm64_qemu_ldst_pc_stats[WASM64_QEMU_LDST_ST_MISS],
            wasm64_qemu_ldst_pc_shape.guest_pc,
            wasm64_qemu_ldst_pc_shape.wasm_size,
            wasm64_qemu_ldst_pc_shape.qemu_ld_count,
            wasm64_qemu_ldst_pc_shape.qemu_st_count,
            wasm64_qemu_ldst_pc_shape.qemu_ld_size_mask,
            wasm64_qemu_ldst_pc_shape.qemu_st_size_mask,
            wasm64_qemu_ldst_pc_shape.qemu_ldst_sig,
            wasm64_qemu_ldst_pc_shape.qemu_ldst_sig_len,
            wasm64_qemu_ldst_pc_shape.qemu_ldst_sig_truncated);
    }

    if (wasm64_qemu_ldst_pc_split_stats_is_enabled()) {
        wasm64_qemu_ldst_pc_split_stats_js_sync(
            wasm64_qemu_ldst_pc_stats_low,
            wasm64_qemu_ldst_pc_stats_high,
            wasm64_qemu_ldst_pc_split_pcs,
            wasm64_qemu_ldst_pc_split_stats,
            wasm64_qemu_ldst_pc_split_count,
            WASM64_QEMU_LDST_PC_SPLIT_MAX,
            (double)wasm64_qemu_ldst_pc_split_overflow_count);
    }

    if (wasm64_qemu_ldst_pc_ordinal_stats_is_enabled()) {
        wasm64_qemu_ldst_pc_ordinal_stats_js_sync(
            wasm64_qemu_ldst_pc_stats_low,
            wasm64_qemu_ldst_pc_stats_high,
            wasm64_qemu_ldst_pc_split_pcs,
            wasm64_qemu_ldst_pc_ordinal_stats,
            wasm64_qemu_ldst_pc_split_count,
            WASM64_QEMU_LDST_PC_SPLIT_MAX,
            WASM64_QEMU_LDST_ORDINAL_MAX,
            (double)wasm64_qemu_ldst_pc_ordinal_overflow_count);
        wasm64_qemu_ldst_pc_ordinal_detail_js_sync(
            wasm64_qemu_ldst_pc_stats_low,
            wasm64_qemu_ldst_pc_stats_high,
            wasm64_qemu_ldst_pc_split_pcs,
            wasm64_qemu_ldst_pc_ordinal_stats,
            wasm64_qemu_ldst_pc_ordinal_last_guest_addr,
            wasm64_qemu_ldst_pc_ordinal_last_oi,
            wasm64_qemu_ldst_pc_split_count,
            WASM64_QEMU_LDST_PC_SPLIT_MAX,
            WASM64_QEMU_LDST_ORDINAL_MAX);
        wasm64_qemu_ldst_pc_ordinal_event_js_sync(
            wasm64_qemu_ldst_pc_ordinal_event_index,
            wasm64_qemu_ldst_pc_ordinal_event_pc,
            wasm64_qemu_ldst_pc_ordinal_event_ordinal,
            wasm64_qemu_ldst_pc_ordinal_event_stat,
            wasm64_qemu_ldst_pc_ordinal_event_guest_addr,
            wasm64_qemu_ldst_pc_ordinal_event_oi,
            wasm64_qemu_ldst_pc_ordinal_event_count_before,
            wasm64_qemu_ldst_pc_ordinal_event_exact_pc5510e0,
            wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b1120,
            wasm64_qemu_ldst_pc_ordinal_event_exact_pc5b11dd,
            (double)wasm64_qemu_ldst_pc_ordinal_event_count,
            WASM64_QEMU_LDST_PC_ORDINAL_EVENT_MAX);
    }

    if (wasm64_exact_preprobe_stats_is_enabled()) {
        wasm64_exact_preprobe_stats_js_sync(
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_ALL_HIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_COMPARE_MATCH],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_COMPARE_MISMATCH],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_COMPARE_FRESH_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_COMPARE_PRE_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_LD_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_LD_HIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_LD_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_ST_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_ST_HIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_CONSUME_ST_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_GATE_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_TRAP],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_GATE_HIT_PASSTHROUGH],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_GATE_MISS_BYPASS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_GATE_FORCE_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MEM_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_VEC_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_MID_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_SHADOW_TAIL_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_STORE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_EXIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_RESUME_CURRENT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_TAKEN_DIRECT_LOOP],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_AUTHORITATIVE_FALLTHROUGH_EXIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_PACKED],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_WORKUNIT_LOCAL_V128_BATCH_PACKED],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_SCAFFOLD_PASSTHROUGH],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_ALL_HIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_PREPROBE_MISS],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_SHADOW_LOAD_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_ENTER],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_SLICE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_STORE],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_EXIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_RESUME_CURRENT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_TAKEN_DIRECT_LOOP],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_FALLTHROUGH_EXIT],
            (double)wasm64_exact_preprobe_stats[
                WASM64_EXACT_PREPROBE_OTHER_TARGET_STORE_STATE_GUARD_FALLBACK]);
    }

    if (wasm64_postdiff_workunit_stats_is_enabled()) {
        wasm64_postdiff_workunit_stats_js_sync(
            (double)wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_ENTER],
            (double)wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC0_5B10EB],
            (double)wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC1_5B1120],
            (double)wasm64_postdiff_workunit_stats[
                WASM64_POSTDIFF_WORKUNIT_PC2_5510E0]);
    }

    if (wasm64_postdiff_exact_probe_stats_is_enabled()) {
        wasm64_postdiff_exact_probe_stats_js_sync(
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC0_5B10EB_ENTER],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ENTER],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_ALL_HIT],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC1_5B1120_MISS],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ENTER],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_ALL_HIT],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC2_5510E0_MISS],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ENTER],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_ALL_HIT],
            (double)wasm64_postdiff_exact_probe_stats[
                WASM64_POSTDIFF_EXACT_PROBE_PC3_5B11DD_MISS]);
    }
#endif
}

static void tcg_wasm64_op_stats_sync_env(void)
{
    /*
     * Emscripten can evaluate some host-side code before the proxied pthread
     * has the final Module.ENV view.  If the first probe cached "disabled",
     * re-read the environment once the wasm TCG execution thread starts.
     */
    if (wasm64_op_stats_enabled <= 0) {
        wasm64_op_stats_enabled = -1;
        tcg_wasm64_op_stats_enabled();
    }
}

static void tcg_wasm64_op_stats_maybe_dump(void)
{
    uint64_t total;

    if (!wasm64_op_stats_interval) {
        return;
    }
    if (wasm64_op_stats_max_dumps &&
        qatomic_read(&wasm64_op_stats_dump_count) >=
        wasm64_op_stats_max_dumps) {
        return;
    }

    total = qatomic_fetch_inc(&wasm64_op_stats_exec_total) + 1;
    if (total % wasm64_op_stats_interval == 0) {
        qatomic_inc(&wasm64_op_stats_dump_count);
        tcg_wasm64_op_stats_dump();
    }
}

void tcg_wasm64_op_stats_gen(uint8_t op)
{
    if (tcg_wasm64_op_stats_enabled()) {
        qatomic_inc(&wasm64_op_gen_count[op]);
    }
}

void tcg_wasm64_op_stats_tci_exec(uint8_t op)
{
    if (tcg_wasm64_op_stats_enabled()) {
        qatomic_inc(&wasm64_op_tci_exec_count[op]);
        tcg_wasm64_op_stats_maybe_dump();
    }
}

void tcg_wasm64_op_stats_wasm_exec(void *tb_ptr)
{
    struct WasmTBHeader *h;

    if (!tcg_wasm64_op_stats_enabled()) {
        return;
    }

    h = tb_ptr;
    for (int i = 0; i < h->op_stats_len; i++) {
        qatomic_add(&wasm64_op_wasm_exec_count[h->op_stats_ptr[i].op],
                    h->op_stats_ptr[i].count);
    }
    tcg_wasm64_op_stats_maybe_dump();
}


enum {
    WASM64_TRACE_SOURCE_UNKNOWN = 0,
    WASM64_TRACE_SOURCE_TCI_GOTO_TB = 1,
    WASM64_TRACE_SOURCE_TCI_GOTO_PTR = 2,
    WASM64_TRACE_SOURCE_WASM_NEXT = 3,
};

static bool wasm64_trace_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_trace_stats_enabled >= 0) {
        return wasm64_trace_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_STATS");
    if (js_value >= 0) {
        wasm64_trace_stats_enabled = js_value != 0;
        return wasm64_trace_stats_enabled != 0;
    }
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_RUNTIME_STATS");
    if (js_value >= 0) {
        wasm64_trace_stats_enabled = js_value != 0;
        return wasm64_trace_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_TRACE_STATS");
    if (!env || !*env) {
        env = getenv("QEMU_WASM64_TRACE_RUNTIME_STATS");
    }
    wasm64_trace_stats_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_trace_stats_enabled != 0;
}

static uint32_t wasm64_trace_configured_min_hits(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_trace_min_hits_initialized) {
        return wasm64_trace_min_hits;
    }

    wasm64_trace_min_hits_initialized = 1;
    wasm64_trace_min_hits = 64;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_MIN_HITS");
    if (js_value > 0) {
        wasm64_trace_min_hits = js_value;
        return wasm64_trace_min_hits;
    }
    env = getenv("QEMU_WASM64_TRACE_MIN_HITS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0 && parsed <= UINT32_MAX) {
        wasm64_trace_min_hits = parsed;
    }
    return wasm64_trace_min_hits;
}

static bool wasm64_trace_runtime_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_trace_runtime_enabled >= 0) {
        return wasm64_trace_runtime_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_RUNTIME");
    if (js_value >= 0) {
        wasm64_trace_runtime_enabled = js_value != 0;
        return wasm64_trace_runtime_enabled != 0;
    }

    env = getenv("QEMU_WASM64_TRACE_RUNTIME");
    wasm64_trace_runtime_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_trace_runtime_enabled != 0;
}

static bool wasm64_trace_compile_missing_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_trace_compile_missing_enabled >= 0) {
        return wasm64_trace_compile_missing_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_COMPILE_MISSING");
    if (js_value >= 0) {
        wasm64_trace_compile_missing_enabled = js_value != 0;
        return wasm64_trace_compile_missing_enabled != 0;
    }

    env = getenv("QEMU_WASM64_TRACE_COMPILE_MISSING");
    wasm64_trace_compile_missing_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_trace_compile_missing_enabled != 0;
}

static bool wasm64_trace_post_input_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_trace_post_input_enabled >= 0) {
        return wasm64_trace_post_input_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_POST_INPUT");
    if (js_value >= 0) {
        wasm64_trace_post_input_enabled = js_value != 0;
        return wasm64_trace_post_input_enabled != 0;
    }

    env = getenv("QEMU_WASM64_TRACE_POST_INPUT");
    wasm64_trace_post_input_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_trace_post_input_enabled != 0;
}

static uint32_t wasm64_trace_configured_max_tbs(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_trace_max_tbs_initialized) {
        return wasm64_trace_max_tbs;
    }

    wasm64_trace_max_tbs_initialized = 1;
    wasm64_trace_max_tbs = 8;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_MAX_TBS");
    if (js_value > 0) {
        wasm64_trace_max_tbs = MIN((uint32_t)js_value, 1024u);
        return wasm64_trace_max_tbs;
    }
    env = getenv("QEMU_WASM64_TRACE_MAX_TBS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_trace_max_tbs = parsed > 1024 ? 1024 : (uint32_t)parsed;
    }
    return wasm64_trace_max_tbs;
}

static uint32_t wasm64_trace_configured_max_us(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_trace_max_us_initialized) {
        return wasm64_trace_max_us;
    }

    wasm64_trace_max_us_initialized = 1;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TRACE_MAX_US");
    if (js_value >= 0) {
        wasm64_trace_max_us = js_value;
        return wasm64_trace_max_us;
    }
    env = getenv("QEMU_WASM64_TRACE_MAX_US");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed <= UINT32_MAX) {
        wasm64_trace_max_us = parsed;
    }
    return wasm64_trace_max_us;
}

static bool wasm64_superblock_candidate_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_superblock_candidate_stats_enabled >= 0) {
        return wasm64_superblock_candidate_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_SUPERBLOCK_CANDIDATE_STATS");
    if (js_value >= 0) {
        wasm64_superblock_candidate_stats_enabled = js_value != 0;
        return wasm64_superblock_candidate_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_SUPERBLOCK_CANDIDATE_STATS");
    wasm64_superblock_candidate_stats_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_superblock_candidate_stats_enabled != 0;
}

static uint32_t wasm64_superblock_candidate_configured_max_tbs(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_superblock_candidate_max_tbs_initialized) {
        return wasm64_superblock_candidate_max_tbs;
    }

    wasm64_superblock_candidate_max_tbs_initialized = 1;
    wasm64_superblock_candidate_max_tbs = 16;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_SUPERBLOCK_CANDIDATE_MAX_TBS");
    if (js_value > 0) {
        wasm64_superblock_candidate_max_tbs = MIN((uint32_t)js_value, 64u);
        return wasm64_superblock_candidate_max_tbs;
    }
    env = getenv("QEMU_WASM64_SUPERBLOCK_CANDIDATE_MAX_TBS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_superblock_candidate_max_tbs =
            parsed > 64 ? 64 : (uint32_t)parsed;
    }
    return wasm64_superblock_candidate_max_tbs;
}

static bool wasm64_superblock_plan_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_superblock_plan_stats_enabled >= 0) {
        return wasm64_superblock_plan_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_SUPERBLOCK_PLAN_STATS");
    if (js_value >= 0) {
        wasm64_superblock_plan_stats_enabled = js_value != 0;
        return wasm64_superblock_plan_stats_enabled != 0;
    }

    env = getenv("QEMU_WASM64_SUPERBLOCK_PLAN_STATS");
    wasm64_superblock_plan_stats_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_superblock_plan_stats_enabled != 0;
}

static uint32_t wasm64_superblock_plan_config_u32(const char *name,
                                                  uint32_t fallback,
                                                  uint32_t max_value)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    js_value = wasm64_get_js_int_env(name);
    if (js_value >= 0) {
        return MIN((uint32_t)js_value, max_value);
    }
    env = getenv(name);
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0) {
        return parsed > max_value ? max_value : (uint32_t)parsed;
    }
    return fallback;
}

static uint32_t wasm64_superblock_plan_configured_max_tbs(void)
{
    if (!wasm64_superblock_plan_max_tbs_initialized) {
        wasm64_superblock_plan_max_tbs_initialized = 1;
        wasm64_superblock_plan_max_tbs = wasm64_superblock_plan_config_u32(
            "QEMU_WASM64_SUPERBLOCK_PLAN_MAX_TBS", 8, 64);
    }
    return wasm64_superblock_plan_max_tbs;
}

static uint32_t wasm64_superblock_plan_configured_max_unique_helpers(void)
{
    if (!wasm64_superblock_plan_max_unique_helpers_initialized) {
        wasm64_superblock_plan_max_unique_helpers_initialized = 1;
        wasm64_superblock_plan_max_unique_helpers =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_PLAN_MAX_UNIQUE_HELPERS", 4, 128);
    }
    return wasm64_superblock_plan_max_unique_helpers;
}

static uint32_t wasm64_superblock_plan_configured_max_missing_tbs(void)
{
    if (!wasm64_superblock_plan_max_missing_tbs_initialized) {
        wasm64_superblock_plan_max_missing_tbs_initialized = 1;
        wasm64_superblock_plan_max_missing_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_PLAN_MAX_MISSING_TBS", 4, 64);
    }
    return wasm64_superblock_plan_max_missing_tbs;
}

static uint32_t wasm64_superblock_plan_configured_max_imports(void)
{
    if (!wasm64_superblock_plan_max_imports_initialized) {
        wasm64_superblock_plan_max_imports_initialized = 1;
        wasm64_superblock_plan_max_imports = wasm64_superblock_plan_config_u32(
            "QEMU_WASM64_SUPERBLOCK_PLAN_MAX_IMPORTS", 16, 256);
    }
    return wasm64_superblock_plan_max_imports;
}

static uint32_t wasm64_superblock_plan_configured_max_wasm_bytes(void)
{
    if (!wasm64_superblock_plan_max_wasm_bytes_initialized) {
        wasm64_superblock_plan_max_wasm_bytes_initialized = 1;
        wasm64_superblock_plan_max_wasm_bytes =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_PLAN_MAX_WASM_BYTES", 65536,
                UINT32_MAX);
    }
    return wasm64_superblock_plan_max_wasm_bytes;
}

static uint32_t wasm64_superblock_configured_store_helper_max_chain_tbs(void)
{
    if (!wasm64_superblock_store_helper_max_chain_tbs_initialized) {
        wasm64_superblock_store_helper_max_chain_tbs_initialized = 1;
        wasm64_superblock_store_helper_max_chain_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_STORE_HELPER_MAX_CHAIN_TBS", 0, 16);
    }
    return wasm64_superblock_store_helper_max_chain_tbs;
}

static uint32_t
wasm64_superblock_background_build_configured_max_probes(void)
{
    if (!wasm64_superblock_background_build_max_probes_initialized) {
        wasm64_superblock_background_build_max_probes_initialized = 1;
        wasm64_superblock_background_build_max_probes =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_BACKGROUND_BUILD_MAX_PROBES",
                0, 10000000);
    }
    return wasm64_superblock_background_build_max_probes;
}

static bool wasm64_superblock_build_stats_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_superblock_build_stats_enabled >= 0) {
        return wasm64_superblock_build_stats_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_SUPERBLOCK_BUILD_STATS");
    if (js_value >= 0) {
        wasm64_superblock_build_stats_enabled = js_value != 0;
        return wasm64_superblock_build_stats_enabled != 0;
    }
    js_value = wasm64_get_js_int_env("QEMU_WASM64_SUPERBLOCK_EXEC");
    if (js_value > 0) {
        wasm64_superblock_build_stats_enabled = 1;
        return true;
    }

    env = getenv("QEMU_WASM64_SUPERBLOCK_BUILD_STATS");
    if (!env || !*env) {
        env = getenv("QEMU_WASM64_SUPERBLOCK_EXEC");
    }
    wasm64_superblock_build_stats_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_superblock_build_stats_enabled != 0;
}

static uint32_t wasm64_superblock_build_configured_max_tbs(void)
{
    if (!wasm64_superblock_build_max_tbs_initialized) {
        wasm64_superblock_build_max_tbs_initialized = 1;
        wasm64_superblock_build_max_tbs = wasm64_superblock_plan_config_u32(
            "QEMU_WASM64_SUPERBLOCK_BUILD_MAX_TBS", 4, 16);
    }
    return wasm64_superblock_build_max_tbs;
}

static uint32_t wasm64_superblock_negative_cache_configured_hot_delta(void)
{
    if (!wasm64_superblock_negative_cache_hot_delta_initialized) {
        wasm64_superblock_negative_cache_hot_delta_initialized = 1;
        wasm64_superblock_negative_cache_hot_delta =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_NEGATIVE_CACHE_HOT_DELTA", 0,
                1000000);
    }
    return wasm64_superblock_negative_cache_hot_delta;
}

static bool wasm64_superblock_exec_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_superblock_exec_enabled >= 0) {
        return wasm64_superblock_exec_enabled != 0;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_SUPERBLOCK_EXEC");
    if (js_value >= 0) {
        wasm64_superblock_exec_enabled = js_value != 0;
        return wasm64_superblock_exec_enabled != 0;
    }

    env = getenv("QEMU_WASM64_SUPERBLOCK_EXEC");
    wasm64_superblock_exec_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_superblock_exec_enabled != 0;
}

static uint32_t wasm64_superblock_exec_post_input_block_ms_configured(void)
{
    if (!wasm64_superblock_exec_post_input_block_ms_initialized) {
        const char *env;
        uint64_t parsed = 0;
        uint32_t js_value;

        wasm64_superblock_exec_post_input_block_ms_initialized = 1;
        js_value = wasm64_get_js_uint32_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_BLOCK_MS");
        if (js_value != UINT32_MAX) {
            wasm64_superblock_exec_post_input_block_ms =
                MIN(js_value, 120000u);
            return wasm64_superblock_exec_post_input_block_ms;
        }
        env = getenv("QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_BLOCK_MS");
        if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0) {
            wasm64_superblock_exec_post_input_block_ms =
                parsed > 120000 ? 120000 : (uint32_t)parsed;
        }
    }
    return wasm64_superblock_exec_post_input_block_ms;
}

static bool wasm64_superblock_exec_post_input_block_active(void)
{
    uint32_t block_ms =
        wasm64_superblock_exec_post_input_block_ms_configured();

    return block_ms &&
           wasm64_superblock_post_input_block_active(block_ms) != 0;
}

static uint32_t
wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_configured(void)
{
    if (!wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_initialized) {
        const char *env;
        uint64_t parsed = 0;
        uint32_t js_value;

        wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_initialized =
            1;
        js_value = wasm64_get_js_uint32_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ACTUAL_TBS");
        if (js_value != UINT32_MAX) {
            wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs =
                js_value;
            return
                wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs;
        }
        env = getenv(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ACTUAL_TBS");
        if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
            parsed <= UINT32_MAX) {
            wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs =
                (uint32_t)parsed;
        }
    }
    return wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs;
}

static uint32_t
wasm64_superblock_exec_post_input_pre_interrupt_max_ms_configured(void)
{
    if (!wasm64_superblock_exec_post_input_pre_interrupt_max_ms_initialized) {
        const char *env;
        uint64_t parsed = 0;
        uint32_t js_value;

        wasm64_superblock_exec_post_input_pre_interrupt_max_ms_initialized = 1;
        js_value = wasm64_get_js_uint32_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_MAX_MS");
        if (js_value != UINT32_MAX) {
            wasm64_superblock_exec_post_input_pre_interrupt_max_ms =
                MIN(js_value, 120000u);
            return wasm64_superblock_exec_post_input_pre_interrupt_max_ms;
        }
        env = getenv(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_MAX_MS");
        if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0) {
            wasm64_superblock_exec_post_input_pre_interrupt_max_ms =
                parsed > 120000 ? 120000 : (uint32_t)parsed;
        }
    }
    return wasm64_superblock_exec_post_input_pre_interrupt_max_ms;
}

static bool
wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_exhausted(void)
{
    uint32_t limit =
        wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_configured();
    uint32_t max_ms;
    uint32_t epoch;
    uint32_t delta;

    if (!limit) {
        return false;
    }
    max_ms =
        wasm64_superblock_exec_post_input_pre_interrupt_max_ms_configured();
    if (!wasm64_superblock_post_input_interrupt_pending(max_ms)) {
        return false;
    }
    epoch = wasm64_superblock_post_input_interrupt_epoch();
    if (epoch &&
        epoch !=
        wasm64_superblock_exec_post_input_pre_interrupt_epoch_seen) {
        wasm64_superblock_exec_post_input_pre_interrupt_epoch_seen = epoch;
        wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_baseline =
            wasm64_superblock_exec_actual_tbs_total;
    }
    delta =
        wasm64_superblock_exec_actual_tbs_total -
        wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_baseline;
    return delta >= limit;
}

static bool
wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_add_range(
    uint64_t low, uint64_t high, uint32_t limit)
{
    size_t i;

    if (!low || !high) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i <
         wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count;
         i++) {
        if (wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                i].low == low &&
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                i].high == high) {
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                i].limit = limit;
            return true;
        }
    }
    if (wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count >=
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX) {
        return false;
    }
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count].
        low = low;
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count].
        high = high;
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count].
        limit = limit;
    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count++;
    return true;
}

static void
wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t limit = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &limit) < 0 ||
            limit > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_add_range(
            low, high, (uint32_t)limit);
    }
}

static size_t
wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_configured(
    void)
{
    if (!wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ENTRY_PC_CALL_LIMIT_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_POST_INPUT_PRE_INTERRUPT_ENTRY_PC_CALL_LIMIT_RANGES");
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_ranges_parse(
                env);
        }
    }
    return
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_count;
}

static int
wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_index(
    uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_configured();

    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                i].low &&
            pc <=
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                i].high) {
            return i;
        }
    }
    return -1;
}

static bool
wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_active(void)
{
    uint32_t max_ms;
    uint32_t epoch;

    if (!wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_configured()) {
        return false;
    }
    max_ms =
        wasm64_superblock_exec_post_input_pre_interrupt_max_ms_configured();
    if (!wasm64_superblock_post_input_interrupt_pending(max_ms)) {
        return false;
    }
    epoch = wasm64_superblock_post_input_interrupt_epoch();
    if (epoch &&
        epoch !=
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_epoch_seen) {
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_epoch_seen =
            epoch;
        memset(
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls,
            0,
            sizeof(
                wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls));
        memset(
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips,
            0,
            sizeof(
                wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips));
    }
    return true;
}

static bool wasm64_superblock_exec_cache_only_is_enabled(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_superblock_exec_cache_only_enabled >= 0) {
        return wasm64_superblock_exec_cache_only_enabled != 0;
    }

    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_CACHE_ONLY");
    if (js_value >= 0) {
        wasm64_superblock_exec_cache_only_enabled = js_value != 0;
        return wasm64_superblock_exec_cache_only_enabled != 0;
    }

    env = getenv("QEMU_WASM64_SUPERBLOCK_EXEC_CACHE_ONLY");
    wasm64_superblock_exec_cache_only_enabled = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return wasm64_superblock_exec_cache_only_enabled != 0;
}

static bool wasm64_superblock_cached_bool_env(const char *name, int *cache)
{
    const char *env;
    int32_t js_value;

    if (*cache >= 0) {
        return *cache != 0;
    }

    js_value = wasm64_get_js_int_env(name);
    if (js_value >= 0) {
        *cache = js_value != 0;
        return *cache != 0;
    }

    env = getenv(name);
    *cache = env && *env &&
        !g_regex_match_simple("^(0|false|off|no)$", env,
                              G_REGEX_CASELESS, 0);
    return *cache != 0;
}

static bool wasm64_late_route_buckets_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS",
        &wasm64_late_route_buckets_enabled);
}

static uint32_t wasm64_late_route_buckets_configured_stride(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_buckets_stride_initialized) {
        return wasm64_late_route_buckets_stride;
    }

    wasm64_late_route_buckets_stride_initialized = 1;
    wasm64_late_route_buckets_stride = 64;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_STRIDE");
    if (js_value > 0) {
        wasm64_late_route_buckets_stride = MIN((uint32_t)js_value, 65536u);
        return wasm64_late_route_buckets_stride;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_BUCKETS_STRIDE");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_buckets_stride = MIN((uint32_t)parsed, 65536u);
    }
    return wasm64_late_route_buckets_stride;
}

static bool wasm64_late_route_cstats_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CSTATS",
        &wasm64_late_route_cstats_enabled);
}

static uint32_t wasm64_late_route_cstats_configured_check_interval(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_cstats_check_interval_initialized) {
        return wasm64_late_route_cstats_check_interval;
    }

    wasm64_late_route_cstats_check_interval_initialized = 1;
    wasm64_late_route_cstats_check_interval = 1024;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_CHECK_INTERVAL");
    if (js_value > 0) {
        wasm64_late_route_cstats_check_interval =
            MIN((uint32_t)js_value, 1048576u);
        return wasm64_late_route_cstats_check_interval;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_CHECK_INTERVAL");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_cstats_check_interval =
            MIN((uint32_t)parsed, 1048576u);
    }
    return wasm64_late_route_cstats_check_interval;
}

static uint32_t wasm64_late_route_cstats_configured_flush_interval(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_cstats_flush_interval_initialized) {
        return wasm64_late_route_cstats_flush_interval;
    }

    wasm64_late_route_cstats_flush_interval_initialized = 1;
    wasm64_late_route_cstats_flush_interval = 4096;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_FLUSH_INTERVAL");
    if (js_value > 0) {
        wasm64_late_route_cstats_flush_interval =
            MIN((uint32_t)js_value, 1048576u);
        return wasm64_late_route_cstats_flush_interval;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_CSTATS_FLUSH_INTERVAL");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_cstats_flush_interval =
            MIN((uint32_t)parsed, 1048576u);
    }
    return wasm64_late_route_cstats_flush_interval;
}

static bool wasm64_late_route_top_tb_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB",
        &wasm64_late_route_top_tb_enabled);
}

static uint32_t wasm64_late_route_top_tb_configured_route(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_top_tb_route_initialized) {
        return wasm64_late_route_top_tb_route;
    }

    wasm64_late_route_top_tb_route_initialized = 1;
    wasm64_late_route_top_tb_route = 2;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_ROUTE");
    if (js_value >= 0 && js_value < WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT) {
        wasm64_late_route_top_tb_route = js_value;
        return wasm64_late_route_top_tb_route;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_ROUTE");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed < WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT) {
        wasm64_late_route_top_tb_route = parsed;
    }
    return wasm64_late_route_top_tb_route;
}

static int32_t wasm64_late_route_top_tb_configured_helper_class(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_top_tb_helper_class_initialized) {
        return wasm64_late_route_top_tb_helper_class;
    }

    wasm64_late_route_top_tb_helper_class_initialized = 1;
    wasm64_late_route_top_tb_helper_class = 4;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_HELPER_CLASS");
    if (js_value >= -1 && js_value <
        WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_top_tb_helper_class = js_value;
        return wasm64_late_route_top_tb_helper_class;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_HELPER_CLASS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed < WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_top_tb_helper_class = parsed;
    }
    return wasm64_late_route_top_tb_helper_class;
}

static uint32_t wasm64_late_route_top_tb_configured_min_active_records(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_top_tb_min_active_records_initialized) {
        return wasm64_late_route_top_tb_min_active_records;
    }

    wasm64_late_route_top_tb_min_active_records_initialized = 1;
    wasm64_late_route_top_tb_min_active_records = 262144;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_MIN_ACTIVE_RECORDS");
    if (js_value > 0) {
        wasm64_late_route_top_tb_min_active_records =
            MIN((uint32_t)js_value, 1000000000u);
        return wasm64_late_route_top_tb_min_active_records;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_MIN_ACTIVE_RECORDS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_top_tb_min_active_records =
            MIN((uint32_t)parsed, 1000000000u);
    }
    return wasm64_late_route_top_tb_min_active_records;
}

static bool wasm64_late_route_top_tb_configured_requires_wasm(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_late_route_top_tb_requires_wasm_initialized) {
        return wasm64_late_route_top_tb_requires_wasm != 0;
    }

    wasm64_late_route_top_tb_requires_wasm_initialized = 1;
    wasm64_late_route_top_tb_requires_wasm = 1;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_REQUIRES_WASM");
    if (js_value >= 0) {
        wasm64_late_route_top_tb_requires_wasm = js_value != 0;
        return wasm64_late_route_top_tb_requires_wasm != 0;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_REQUIRES_WASM");
    if (env && *env) {
        wasm64_late_route_top_tb_requires_wasm =
            !g_regex_match_simple("^(0|false|off|no)$", env,
                                  G_REGEX_CASELESS, 0);
    }
    return wasm64_late_route_top_tb_requires_wasm != 0;
}

static uint32_t wasm64_late_route_top_tb_configured_flush_interval(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_top_tb_flush_interval_initialized) {
        return wasm64_late_route_top_tb_flush_interval;
    }

    wasm64_late_route_top_tb_flush_interval_initialized = 1;
    wasm64_late_route_top_tb_flush_interval = 32768;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_FLUSH_INTERVAL");
    if (js_value > 0) {
        wasm64_late_route_top_tb_flush_interval =
            MIN((uint32_t)js_value, 1048576u);
        return wasm64_late_route_top_tb_flush_interval;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_TOP_TB_FLUSH_INTERVAL");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_top_tb_flush_interval =
            MIN((uint32_t)parsed, 1048576u);
    }
    return wasm64_late_route_top_tb_flush_interval;
}

static bool wasm64_late_route_control_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CONTROL",
        &wasm64_late_route_control_enabled);
}

static uint32_t wasm64_late_route_control_configured_min_active_records(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_control_min_active_records_initialized) {
        return wasm64_late_route_control_min_active_records;
    }

    wasm64_late_route_control_min_active_records_initialized = 1;
    wasm64_late_route_control_min_active_records = 262144;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_MIN_ACTIVE_RECORDS");
    if (js_value > 0) {
        wasm64_late_route_control_min_active_records =
            MIN((uint32_t)js_value, 1000000000u);
        return wasm64_late_route_control_min_active_records;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_MIN_ACTIVE_RECORDS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_control_min_active_records =
            MIN((uint32_t)parsed, 1000000000u);
    }
    return wasm64_late_route_control_min_active_records;
}

static uint32_t wasm64_late_route_control_configured_exit_interval(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_control_exit_interval_initialized) {
        return wasm64_late_route_control_exit_interval;
    }

    wasm64_late_route_control_exit_interval_initialized = 1;
    wasm64_late_route_control_exit_interval = 65536;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_EXIT_INTERVAL");
    if (js_value > 0) {
        wasm64_late_route_control_exit_interval =
            MIN((uint32_t)js_value, 1000000000u);
        return wasm64_late_route_control_exit_interval;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_EXIT_INTERVAL");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_control_exit_interval =
            MIN((uint32_t)parsed, 1000000000u);
    }
    return wasm64_late_route_control_exit_interval;
}

static int32_t wasm64_late_route_control_configured_helper_class(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_control_helper_class_initialized) {
        return wasm64_late_route_control_helper_class;
    }

    wasm64_late_route_control_helper_class_initialized = 1;
    wasm64_late_route_control_helper_class = 4;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_HELPER_CLASS");
    if (js_value >= -1 && js_value <
        WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_control_helper_class = js_value;
        return wasm64_late_route_control_helper_class;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_CONTROL_HELPER_CLASS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed < WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_control_helper_class = parsed;
    }
    return wasm64_late_route_control_helper_class;
}

static bool wasm64_late_route_force_tci_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_FORCE_TCI",
        &wasm64_late_route_force_tci_enabled);
}

static uint32_t wasm64_late_route_force_tci_configured_min_active_records(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_force_tci_min_active_records_initialized) {
        return wasm64_late_route_force_tci_min_active_records;
    }

    wasm64_late_route_force_tci_min_active_records_initialized = 1;
    wasm64_late_route_force_tci_min_active_records = 262144;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_FORCE_TCI_MIN_ACTIVE_RECORDS");
    if (js_value > 0) {
        wasm64_late_route_force_tci_min_active_records =
            MIN((uint32_t)js_value, 1000000000u);
        return wasm64_late_route_force_tci_min_active_records;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_FORCE_TCI_MIN_ACTIVE_RECORDS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_force_tci_min_active_records =
            MIN((uint32_t)parsed, 1000000000u);
    }
    return wasm64_late_route_force_tci_min_active_records;
}

static int32_t wasm64_late_route_force_tci_configured_helper_class(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_force_tci_helper_class_initialized) {
        return wasm64_late_route_force_tci_helper_class;
    }

    wasm64_late_route_force_tci_helper_class_initialized = 1;
    wasm64_late_route_force_tci_helper_class = 4;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_FORCE_TCI_HELPER_CLASS");
    if (js_value >= -1 && js_value <
        WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_force_tci_helper_class = js_value;
        return wasm64_late_route_force_tci_helper_class;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_FORCE_TCI_HELPER_CLASS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed < WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT) {
        wasm64_late_route_force_tci_helper_class = parsed;
    }
    return wasm64_late_route_force_tci_helper_class;
}

static uint64_t wasm64_late_route_bulk_budget_configured(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_late_route_bulk_budget_initialized) {
        return wasm64_late_route_bulk_budget;
    }

    wasm64_late_route_bulk_budget_initialized = 1;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_BULK_BUDGET");
    if (js_value > 0) {
        wasm64_late_route_bulk_budget = js_value;
        return wasm64_late_route_bulk_budget;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_BULK_BUDGET");
    if (env && *env) {
        qemu_strtou64(env, NULL, 0, &wasm64_late_route_bulk_budget);
    }
    return wasm64_late_route_bulk_budget;
}

static uint32_t
wasm64_late_route_bulk_budget_configured_min_active_records(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (wasm64_late_route_bulk_budget_min_active_records_initialized) {
        return wasm64_late_route_bulk_budget_min_active_records;
    }

    wasm64_late_route_bulk_budget_min_active_records_initialized = 1;
    wasm64_late_route_bulk_budget_min_active_records = 262144;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_LATE_ROUTE_BULK_BUDGET_MIN_ACTIVE_RECORDS");
    if (js_value > 0) {
        wasm64_late_route_bulk_budget_min_active_records =
            MIN((uint32_t)js_value, 1000000000u);
        return wasm64_late_route_bulk_budget_min_active_records;
    }
    env = getenv("QEMU_WASM64_TCG_LATE_ROUTE_BULK_BUDGET_MIN_ACTIVE_RECORDS");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0) {
        wasm64_late_route_bulk_budget_min_active_records =
            MIN((uint32_t)parsed, 1000000000u);
    }
    return wasm64_late_route_bulk_budget_min_active_records;
}

static bool wasm64_superblock_exec_use_header_cache_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_USE_HEADER_CACHE",
        &wasm64_superblock_exec_use_header_cache_enabled);
}

static bool wasm64_superblock_require_mmu_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_REQUIRE_MMU",
        &wasm64_superblock_require_mmu_enabled);
}

static bool wasm64_superblock_exec_allow_helpers_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_HELPERS",
        &wasm64_superblock_exec_allow_helpers_enabled);
}

static bool wasm64_superblock_exec_allow_load_mmu_only_helpers_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_LOAD_MMU_ONLY_HELPERS",
        &wasm64_superblock_exec_allow_load_mmu_only_helpers_enabled);
}

static bool wasm64_superblock_exec_reject_store_helpers_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_REJECT_STORE_HELPERS",
        &wasm64_superblock_exec_reject_store_helpers_enabled);
}

static bool wasm64_superblock_exec_project_class_budget_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_PROJECT_CLASS_BUDGET",
        &wasm64_superblock_exec_project_class_budget_enabled);
}

static bool wasm64_superblock_stop_background_after_class_budget_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_STOP_BACKGROUND_AFTER_CLASS_BUDGET",
        &wasm64_superblock_stop_background_after_class_budget_enabled);
}

static bool wasm64_superblock_disable_after_class_budgets_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_CLASS_BUDGETS",
        &wasm64_superblock_disable_after_class_budgets_enabled);
}

static bool wasm64_superblock_exec_allow_store_helpers_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_STORE_HELPERS",
        &wasm64_superblock_exec_allow_store_helpers_enabled);
}

static bool wasm64_superblock_exec_allow_store_only_helpers_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_STORE_ONLY_HELPERS",
        &wasm64_superblock_exec_allow_store_only_helpers_enabled);
}

static bool wasm64_superblock_exec_store_safe_only_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_STORE_SAFE_ONLY",
        &wasm64_superblock_exec_store_safe_only_enabled);
}

static bool wasm64_tcg_store_helper_checkpoint_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_EXIT_AFTER_STORE_HELPER_CALL",
        &wasm64_tcg_store_helper_checkpoint_enabled) ||
        wasm64_superblock_cached_bool_env(
            "QEMU_WASM64_TCG_EXIT_AFTER_HELPER_CALL",
            &wasm64_tcg_all_helper_checkpoint_enabled);
}

static bool wasm64_superblock_disable_after_helper_chain_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_HELPER_CHAIN",
        &wasm64_superblock_disable_after_helper_chain_enabled);
}

static bool wasm64_superblock_skip_after_helper_chain_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_SKIP_AFTER_HELPER_CHAIN",
        &wasm64_superblock_skip_after_helper_chain_enabled);
}

static bool wasm64_superblock_disable_after_store_helper_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_DISABLE_AFTER_STORE_HELPER",
        &wasm64_superblock_disable_after_store_helper_enabled);
}

static bool
wasm64_superblock_exec_pre_progress_disable_on_entry_pc_call_limit_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_DISABLE_ON_ENTRY_PC_CALL_LIMIT",
        &wasm64_superblock_exec_pre_progress_disable_on_entry_pc_call_limit_enabled);
}

static bool wasm64_superblock_exit_after_store_helper_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXIT_AFTER_STORE_HELPER",
        &wasm64_superblock_exit_after_store_helper_enabled);
}

static bool wasm64_superblock_boundary_epoch_stats_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_BOUNDARY_EPOCH_STATS",
        &wasm64_superblock_boundary_epoch_stats_enabled);
}

static bool wasm64_superblock_resume_followup_stats_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_RESUME_FOLLOWUP_STATS",
        &wasm64_superblock_resume_followup_stats_enabled);
}

static uint32_t
wasm64_superblock_boundary_epoch_configured_sample_interval(void)
{
    if (!wasm64_superblock_boundary_epoch_sample_interval_initialized) {
        wasm64_superblock_boundary_epoch_sample_interval_initialized = 1;
        wasm64_superblock_boundary_epoch_sample_interval =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_BOUNDARY_EPOCH_SAMPLE_INTERVAL",
                1, 1000000);
        if (!wasm64_superblock_boundary_epoch_sample_interval) {
            wasm64_superblock_boundary_epoch_sample_interval = 1;
        }
    }
    return wasm64_superblock_boundary_epoch_sample_interval;
}

static bool
wasm64_superblock_split_unknown_missing_helper_after_budget_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_SPLIT_UNKNOWN_MISSING_HELPER_AFTER_BUDGET",
        &wasm64_superblock_split_unknown_missing_helper_after_budget_enabled);
}

static bool
wasm64_superblock_block_any_missing_helper_after_unknown_budget_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_BLOCK_ANY_MISSING_AFTER_UNKNOWN_BUDGET",
        &wasm64_superblock_block_any_missing_helper_after_unknown_budget_enabled);
}

static bool wasm64_partial_resume_stats_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_PARTIAL_RESUME_STATS",
        &wasm64_partial_resume_stats_enabled);
}

static bool wasm64_tcg_boundary_trace_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_BOUNDARY_TRACE",
        &wasm64_tcg_boundary_trace_enabled);
}

static uint32_t wasm64_tcg_boundary_trace_configured_interval(void)
{
    const char *env;
    uint64_t parsed = 0;
    int32_t js_value;

    if (wasm64_tcg_boundary_trace_interval_initialized) {
        return wasm64_tcg_boundary_trace_interval;
    }
    wasm64_tcg_boundary_trace_interval_initialized = 1;
    wasm64_tcg_boundary_trace_interval = 1024;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_BOUNDARY_TRACE_INTERVAL");
    if (js_value > 0) {
        wasm64_tcg_boundary_trace_interval = js_value;
        return wasm64_tcg_boundary_trace_interval;
    }
    env = getenv("QEMU_WASM64_TCG_BOUNDARY_TRACE_INTERVAL");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0 && parsed <= UINT32_MAX) {
        wasm64_tcg_boundary_trace_interval = parsed;
    }
    return wasm64_tcg_boundary_trace_interval;
}

static uint32_t wasm64_tcg_boundary_trace_configured_max_samples(void)
{
    const char *env;
    uint64_t parsed = 0;
    int32_t js_value;

    if (wasm64_tcg_boundary_trace_max_samples_initialized) {
        return wasm64_tcg_boundary_trace_max_samples;
    }
    wasm64_tcg_boundary_trace_max_samples_initialized = 1;
    wasm64_tcg_boundary_trace_max_samples = 8192;
    js_value =
        wasm64_get_js_int_env("QEMU_WASM64_TCG_BOUNDARY_TRACE_MAX_SAMPLES");
    if (js_value >= 0) {
        wasm64_tcg_boundary_trace_max_samples = js_value;
        return wasm64_tcg_boundary_trace_max_samples;
    }
    env = getenv("QEMU_WASM64_TCG_BOUNDARY_TRACE_MAX_SAMPLES");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed <= UINT32_MAX) {
        wasm64_tcg_boundary_trace_max_samples = parsed;
    }
    return wasm64_tcg_boundary_trace_max_samples;
}

static bool wasm64_tcg_boundary_trace_should_sample(void)
{
    uint32_t interval;
    uint32_t max_samples;

    if (!wasm64_tcg_boundary_trace_is_enabled()) {
        return false;
    }
    max_samples = wasm64_tcg_boundary_trace_configured_max_samples();
    if (max_samples && wasm64_tcg_boundary_trace_samples >= max_samples) {
        return false;
    }
    interval = wasm64_tcg_boundary_trace_configured_interval();
    if (interval > 1) {
        wasm64_tcg_boundary_trace_counter++;
        if (wasm64_tcg_boundary_trace_counter < interval) {
            return false;
        }
        wasm64_tcg_boundary_trace_counter = 0;
    }
    wasm64_tcg_boundary_trace_samples++;
    return true;
}

static bool wasm64_post873_tb_exit_edge_trace_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_TCG_POST873_TB_EXIT_EDGE_TRACE",
        &wasm64_post873_tb_exit_edge_trace_enabled);
}

static bool wasm64_superblock_require_ldq_mmu_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_REQUIRE_LDQ_MMU",
        &wasm64_superblock_require_ldq_mmu_enabled);
}

static bool wasm64_superblock_require_store_mmu_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_REQUIRE_STORE_MMU",
        &wasm64_superblock_require_store_mmu_enabled);
}

static bool wasm64_superblock_require_stq_mmu_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_REQUIRE_STQ_MMU",
        &wasm64_superblock_require_stq_mmu_enabled);
}

static uint32_t wasm64_superblock_exec_configured_max_calls(void)
{
    if (!wasm64_superblock_exec_max_calls_initialized) {
        wasm64_superblock_exec_max_calls_initialized = 1;
        wasm64_superblock_exec_max_calls = wasm64_superblock_plan_config_u32(
            "QEMU_WASM64_SUPERBLOCK_EXEC_MAX_CALLS", 64, 1000000);
    }
    return wasm64_superblock_exec_max_calls;
}

static uint32_t wasm64_superblock_exec_configured_max_actual_tbs(void)
{
    if (!wasm64_superblock_exec_max_actual_tbs_initialized) {
        wasm64_superblock_exec_max_actual_tbs_initialized = 1;
        wasm64_superblock_exec_max_actual_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_MAX_ACTUAL_TBS", 0, 10000000);
    }
    return wasm64_superblock_exec_max_actual_tbs;
}

static uint32_t
wasm64_superblock_exec_configured_max_helper_free_actual_tbs(void)
{
    if (!wasm64_superblock_exec_max_helper_free_actual_tbs_initialized) {
        wasm64_superblock_exec_max_helper_free_actual_tbs_initialized = 1;
        wasm64_superblock_exec_max_helper_free_actual_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_MAX_HELPER_FREE_ACTUAL_TBS",
                0, 10000000);
    }
    return wasm64_superblock_exec_max_helper_free_actual_tbs;
}

static uint32_t
wasm64_superblock_exec_configured_helper_free_store_ratio_num(void)
{
    if (!wasm64_superblock_exec_helper_free_store_ratio_num_initialized) {
        wasm64_superblock_exec_helper_free_store_ratio_num_initialized = 1;
        wasm64_superblock_exec_helper_free_store_ratio_num =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_NUM",
                0, 1000000);
    }
    return wasm64_superblock_exec_helper_free_store_ratio_num;
}

static uint32_t
wasm64_superblock_exec_configured_helper_free_store_ratio_den(void)
{
    if (!wasm64_superblock_exec_helper_free_store_ratio_den_initialized) {
        wasm64_superblock_exec_helper_free_store_ratio_den_initialized = 1;
        wasm64_superblock_exec_helper_free_store_ratio_den =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_DEN",
                1, 1000000);
        if (!wasm64_superblock_exec_helper_free_store_ratio_den) {
            wasm64_superblock_exec_helper_free_store_ratio_den = 1;
        }
    }
    return wasm64_superblock_exec_helper_free_store_ratio_den;
}

static uint32_t
wasm64_superblock_exec_configured_helper_free_store_ratio_headroom(void)
{
    if (!wasm64_superblock_exec_helper_free_store_ratio_headroom_initialized) {
        wasm64_superblock_exec_helper_free_store_ratio_headroom_initialized = 1;
        wasm64_superblock_exec_helper_free_store_ratio_headroom =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_HEADROOM_ACTUAL_TBS",
                0, 10000000);
    }
    return wasm64_superblock_exec_helper_free_store_ratio_headroom;
}

static uint32_t
wasm64_superblock_exec_configured_max_store_mmu_actual_tbs(void)
{
    if (!wasm64_superblock_exec_max_store_mmu_actual_tbs_initialized) {
        wasm64_superblock_exec_max_store_mmu_actual_tbs_initialized = 1;
        wasm64_superblock_exec_max_store_mmu_actual_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_MAX_STORE_MMU_ACTUAL_TBS",
                0, 10000000);
    }
    return wasm64_superblock_exec_max_store_mmu_actual_tbs;
}

static uint32_t
wasm64_superblock_exec_pre_progress_exit_calls_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_exit_calls_initialized) {
        wasm64_superblock_exec_pre_progress_exit_calls_initialized = 1;
        wasm64_superblock_exec_pre_progress_exit_calls =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_EXIT_CALLS",
                1, 1000000);
    }
    return wasm64_superblock_exec_pre_progress_exit_calls;
}

static uint32_t
wasm64_superblock_exec_pre_progress_exit_actual_tbs_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_exit_actual_tbs_initialized) {
        wasm64_superblock_exec_pre_progress_exit_actual_tbs_initialized = 1;
        wasm64_superblock_exec_pre_progress_exit_actual_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_EXIT_ACTUAL_TBS",
                0, 10000000);
    }
    return wasm64_superblock_exec_pre_progress_exit_actual_tbs;
}

static uint32_t
wasm64_superblock_exec_pre_progress_call_limit_progress_num_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num_initialized) {
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num_initialized =
            1;
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_NUM",
                0, 1000000);
    }
    return wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_num;
}

static uint32_t
wasm64_superblock_exec_pre_progress_call_limit_progress_den_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den_initialized) {
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den_initialized =
            1;
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_DEN",
                1, 1000000);
        if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den) {
            wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den =
                1;
        }
    }
    return wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_den;
}

static uint32_t
wasm64_superblock_exec_pre_progress_call_limit_progress_headroom_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom_initialized) {
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom_initialized =
            1;
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_HEADROOM",
                0, 1000000);
    }
    return
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_progress_headroom;
}

static uint32_t
wasm64_superblock_exec_pre_progress_call_limit_recent_progress_headroom_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom_initialized) {
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom_initialized =
            1;
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_HEADROOM",
                0, 1000000);
    }
    return
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_recent_progress_headroom;
}

static uint64_t
wasm64_superblock_plan_config_u64_pc(const char *full_name,
                                     const char *low_name,
                                     const char *high_name);

static uint32_t
wasm64_superblock_exec_user_load_mmu_only_call_limit_configured(void)
{
    if (!wasm64_superblock_exec_user_load_mmu_only_call_limit_initialized) {
        wasm64_superblock_exec_user_load_mmu_only_call_limit_initialized = 1;
        wasm64_superblock_exec_user_load_mmu_only_call_limit =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_USER_LOAD_MMU_ONLY_CALL_LIMIT",
                0, 1000000);
    }
    return wasm64_superblock_exec_user_load_mmu_only_call_limit;
}

static uint64_t
wasm64_superblock_exec_entry_pc_call_limit_pc_configured(void)
{
    if (!wasm64_superblock_exec_entry_pc_call_limit_pc_initialized) {
        wasm64_superblock_exec_entry_pc_call_limit_pc_initialized = 1;
        wasm64_superblock_exec_entry_pc_call_limit_pc =
            wasm64_superblock_plan_config_u64_pc(
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_PC",
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_PC_LOW",
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_PC_HIGH");
    }
    return wasm64_superblock_exec_entry_pc_call_limit_pc;
}

static uint32_t
wasm64_superblock_exec_entry_pc_call_limit_configured(void)
{
    if (!wasm64_superblock_exec_entry_pc_call_limit_initialized) {
        wasm64_superblock_exec_entry_pc_call_limit_initialized = 1;
        wasm64_superblock_exec_entry_pc_call_limit =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT",
                0, 1000000);
    }
    return wasm64_superblock_exec_entry_pc_call_limit;
}

static uint32_t
wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits_configured(void)
{
    if (!wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits_initialized) {
        wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits_initialized =
            1;
        wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_COOLDOWN_HITS",
                0, 1000000);
    }
    return wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits;
}

static uint32_t
wasm64_superblock_exec_protected_min_hits_configured(void)
{
    if (!wasm64_superblock_exec_protected_min_hits_initialized) {
        wasm64_superblock_exec_protected_min_hits_initialized = 1;
        wasm64_superblock_exec_protected_min_hits =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_MIN_HITS", 0,
                1000000);
    }
    return wasm64_superblock_exec_protected_min_hits;
}

static bool wasm64_superblock_exec_entry_pc_call_limit_add_range(uint64_t low,
                                                                 uint64_t high,
                                                                 uint32_t limit)
{
    size_t i;

    if (!low || !high || !limit) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0; i < wasm64_superblock_exec_entry_pc_call_limits_count; i++) {
        if (wasm64_superblock_exec_entry_pc_call_limits[i].low == low &&
            wasm64_superblock_exec_entry_pc_call_limits[i].high == high) {
            wasm64_superblock_exec_entry_pc_call_limits[i].limit = limit;
            return true;
        }
    }
    if (wasm64_superblock_exec_entry_pc_call_limits_count >=
        WASM64_SUPERBLOCK_ENTRY_PC_CALL_LIMIT_MAX) {
        return false;
    }
    wasm64_superblock_exec_entry_pc_call_limits[
        wasm64_superblock_exec_entry_pc_call_limits_count].low = low;
    wasm64_superblock_exec_entry_pc_call_limits[
        wasm64_superblock_exec_entry_pc_call_limits_count].high = high;
    wasm64_superblock_exec_entry_pc_call_limits[
        wasm64_superblock_exec_entry_pc_call_limits_count].limit = limit;
    wasm64_superblock_exec_entry_pc_call_limits_count++;
    return true;
}

static bool wasm64_superblock_exec_entry_pc_call_limit_add(uint64_t pc,
                                                           uint32_t limit)
{
    return wasm64_superblock_exec_entry_pc_call_limit_add_range(pc, pc,
                                                                limit);
}

static void wasm64_superblock_exec_entry_pc_call_limits_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        uint64_t pc = 0;
        uint64_t limit = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        if (qemu_strtou64(g_strstrip(part), NULL, 0, &pc) < 0 ||
            qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &limit) < 0 ||
            limit > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_entry_pc_call_limit_add(pc, (uint32_t)limit);
    }
}

static void
wasm64_superblock_exec_entry_pc_call_limit_ranges_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t limit = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &limit) < 0 ||
            limit > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_entry_pc_call_limit_add_range(
            low, high, (uint32_t)limit);
    }
}

static size_t wasm64_superblock_exec_entry_pc_call_limits_configured(void)
{
    if (!wasm64_superblock_exec_entry_pc_call_limits_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;
        uint64_t single_pc;
        uint32_t single_limit;

        wasm64_superblock_exec_entry_pc_call_limits_initialized = 1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMITS",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_entry_pc_call_limits_parse(js_buf);
        } else {
            env = getenv("QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMITS");
            wasm64_superblock_exec_entry_pc_call_limits_parse(env);
        }
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_entry_pc_call_limit_ranges_parse(js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_RANGES");
            wasm64_superblock_exec_entry_pc_call_limit_ranges_parse(env);
        }
        single_pc =
            wasm64_superblock_exec_entry_pc_call_limit_pc_configured();
        single_limit =
            wasm64_superblock_exec_entry_pc_call_limit_configured();
        wasm64_superblock_exec_entry_pc_call_limit_add(single_pc,
                                                       single_limit);
    }
    return wasm64_superblock_exec_entry_pc_call_limits_count;
}

static int wasm64_superblock_exec_entry_pc_call_limit_index(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_entry_pc_call_limits_configured();

    for (i = 0; i < count; i++) {
        if (pc >= wasm64_superblock_exec_entry_pc_call_limits[i].low &&
            pc <= wasm64_superblock_exec_entry_pc_call_limits[i].high) {
            return i;
        }
    }
    return -1;
}

static bool
wasm64_superblock_exec_pre_progress_entry_pc_range_add(uint64_t low,
                                                       uint64_t high)
{
    size_t i;

    if (!low || !high) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0; i < wasm64_superblock_exec_pre_progress_entry_pc_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_entry_pc_ranges[i].low == low &&
            wasm64_superblock_exec_pre_progress_entry_pc_ranges[i].high == high) {
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_entry_pc_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_entry_pc_ranges[
        wasm64_superblock_exec_pre_progress_entry_pc_ranges_count].low = low;
    wasm64_superblock_exec_pre_progress_entry_pc_ranges[
        wasm64_superblock_exec_pre_progress_entry_pc_ranges_count].high = high;
    wasm64_superblock_exec_pre_progress_entry_pc_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_entry_pc_ranges_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;

        if (!*part) {
            continue;
        }
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        wasm64_superblock_exec_pre_progress_entry_pc_range_add(low, high);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_entry_pc_ranges_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_entry_pc_ranges_initialized = 1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_entry_pc_ranges_parse(js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_RANGES");
            wasm64_superblock_exec_pre_progress_entry_pc_ranges_parse(env);
        }
    }
    return wasm64_superblock_exec_pre_progress_entry_pc_ranges_count;
}

static bool
wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_range_add(
    uint64_t low, uint64_t high)
{
    size_t i;

    if (!low || !high) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i <
         wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
                i].low == low &&
            wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
                i].high == high) {
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count].
        low = low;
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count].
        high = high;
    wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;

        if (!*part) {
            continue;
        }
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_range_add(
            low, high);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_RANGES");
            wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_parse(
                env);
        }
    }
    return
        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_count;
}

static bool wasm64_superblock_exec_entry_pc_is_pre_progress(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_entry_pc_ranges_configured();

    for (i = 0; i < count; i++) {
        if (pc >= wasm64_superblock_exec_pre_progress_entry_pc_ranges[i].low &&
            pc <= wasm64_superblock_exec_pre_progress_entry_pc_ranges[i].high) {
            return true;
        }
    }
    return false;
}

static bool
wasm64_superblock_exec_entry_pc_is_pre_progress_cap_progress(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges_configured();

    if (!count) {
        return wasm64_superblock_exec_entry_pc_is_pre_progress(pc);
    }
    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
                i].low &&
            pc <=
            wasm64_superblock_exec_pre_progress_cap_progress_entry_pc_ranges[
                i].high) {
            return true;
        }
    }
    return false;
}

static bool
wasm64_superblock_exec_pre_progress_cap_progress_weight_range_add(
    uint64_t low, uint64_t high, uint32_t num, uint32_t den)
{
    size_t i;

    if (!low || !high || !num) {
        return false;
    }
    if (!den) {
        den = 1;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i <
         wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                i].low == low &&
            wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                i].high == high) {
            wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                i].num = num;
            wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                i].den = den;
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_PROGRESS_CAP_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count].
        low = low;
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count].
        high = high;
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count].
        num = num;
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count].
        den = den;
    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep1;
        char *sep2;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t num = 0;
        uint64_t den = 0;

        if (!*part) {
            continue;
        }
        sep1 = strchr(part, ':');
        if (!sep1) {
            sep1 = strchr(part, '=');
        }
        if (!sep1) {
            continue;
        }
        *sep1 = '\0';
        sep2 = strchr(sep1 + 1, ':');
        if (!sep2) {
            continue;
        }
        *sep2 = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep1 + 1), NULL, 0, &num) < 0 ||
            qemu_strtou64(g_strstrip(sep2 + 1), NULL, 0, &den) < 0 ||
            num > UINT32_MAX || den > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_pre_progress_cap_progress_weight_range_add(
            low, high, (uint32_t)num, (uint32_t)den);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_WEIGHT_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_CAP_PROGRESS_ENTRY_PC_WEIGHT_RANGES");
            wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_parse(
                env);
        }
    }
    return
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_count;
}

static bool
wasm64_superblock_exec_pre_progress_cap_progress_weight_for_pc(uint64_t pc,
                                                               uint32_t *num,
                                                               uint32_t *den)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges_configured();

    if (count) {
        for (i = 0; i < count; i++) {
            if (pc >=
                wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                    i].low &&
                pc <=
                wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                    i].high) {
                *num =
                    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                        i].num;
                *den =
                    wasm64_superblock_exec_pre_progress_cap_progress_weight_ranges[
                        i].den;
                return true;
            }
        }
        return false;
    }
    if (!wasm64_superblock_exec_entry_pc_is_pre_progress_cap_progress(pc)) {
        return false;
    }
    *num = 1;
    *den = 1;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_add_cap_progress_actual_tbs(
    uint32_t actual_tbs, uint32_t num, uint32_t den)
{
    uint64_t units;
    uint64_t adjusted;

    if (!actual_tbs || !num) {
        return;
    }
    if (!den) {
        den = 1;
    }
    units =
        (uint64_t)actual_tbs *
        WASM64_SUPERBLOCK_CAP_PROGRESS_WEIGHT_SCALE;
    if (num != 1) {
        if (units > UINT64_MAX / num) {
            units = UINT64_MAX;
        } else {
            units *= num;
        }
    }
    if (den > 1 && units != UINT64_MAX) {
        units /= den;
    }
    if (wasm64_superblock_exec_pre_progress_cap_progress_actual_tb_units >
        UINT64_MAX - units) {
        wasm64_superblock_exec_pre_progress_cap_progress_actual_tb_units =
            UINT64_MAX;
    } else {
        wasm64_superblock_exec_pre_progress_cap_progress_actual_tb_units +=
            units;
    }
    adjusted =
        wasm64_superblock_exec_pre_progress_cap_progress_actual_tb_units /
        WASM64_SUPERBLOCK_CAP_PROGRESS_WEIGHT_SCALE;
    wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs =
        adjusted > UINT32_MAX ? UINT32_MAX : (uint32_t)adjusted;
}

static bool wasm64_superblock_exec_pre_progress_phase_active(void)
{
    return !wasm64_superblock_exec_pre_progress_seen &&
           wasm64_superblock_exec_pre_progress_entry_pc_ranges_configured();
}

static uint32_t wasm64_superblock_exec_pre_progress_phase_code(void)
{
    if (wasm64_superblock_exec_pre_progress_disabled) {
        return 3;
    }
    if (wasm64_superblock_exec_pre_progress_phase_active()) {
        return 1;
    }
    if (wasm64_superblock_exec_pre_progress_seen) {
        return 2;
    }
    return 0;
}

static void
wasm64_superblock_exec_pre_progress_note_recent_progress(void)
{
    size_t i;
    size_t count = wasm64_superblock_exec_entry_pc_call_limits_configured();

    for (i = 0; i < count; i++) {
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
            i] = wasm64_superblock_exec_entry_pc_call_limit_calls[i];
    }
}

static void
wasm64_superblock_exec_pre_progress_note(uint64_t pc, uint32_t actual_tbs)
{
    uint32_t exit_calls;
    uint32_t exit_actual_tbs;
    uint32_t cap_progress_num = 0;
    uint32_t cap_progress_den = 1;
    bool calls_ready;
    bool actual_ready;

    if (!wasm64_superblock_exec_pre_progress_phase_active() ||
        !wasm64_superblock_exec_entry_pc_is_pre_progress(pc)) {
        return;
    }
    if (wasm64_superblock_exec_pre_progress_calls < UINT32_MAX) {
        wasm64_superblock_exec_pre_progress_calls++;
    }
    if (wasm64_superblock_exec_pre_progress_actual_tbs >
        UINT32_MAX - actual_tbs) {
        wasm64_superblock_exec_pre_progress_actual_tbs = UINT32_MAX;
    } else {
        wasm64_superblock_exec_pre_progress_actual_tbs += actual_tbs;
    }
    if (wasm64_superblock_exec_pre_progress_cap_progress_weight_for_pc(
            pc, &cap_progress_num, &cap_progress_den)) {
        wasm64_superblock_exec_pre_progress_add_cap_progress_actual_tbs(
            actual_tbs, cap_progress_num, cap_progress_den);
    }
    wasm64_superblock_exec_pre_progress_note_recent_progress();
    exit_calls =
        wasm64_superblock_exec_pre_progress_exit_calls_configured();
    exit_actual_tbs =
        wasm64_superblock_exec_pre_progress_exit_actual_tbs_configured();
    calls_ready =
        !exit_calls || wasm64_superblock_exec_pre_progress_calls >= exit_calls;
    actual_ready =
        !exit_actual_tbs ||
        wasm64_superblock_exec_pre_progress_actual_tbs >= exit_actual_tbs;
    if (calls_ready && actual_ready) {
        wasm64_superblock_exec_pre_progress_seen = true;
    }
}

static bool
wasm64_superblock_exec_pre_progress_entry_pc_call_limit_add_range(uint64_t low,
                                                                  uint64_t high,
                                                                  uint32_t limit)
{
    size_t i;

    if (!low || !high || !limit) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i < wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_entry_pc_call_limits[i].low ==
            low &&
            wasm64_superblock_exec_pre_progress_entry_pc_call_limits[i].high ==
            high) {
            wasm64_superblock_exec_pre_progress_entry_pc_call_limits[i].limit =
                limit;
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits[
        wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count].low =
        low;
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits[
        wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count].high =
        high;
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits[
        wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count].limit =
        limit;
    wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_entry_pc_call_limit_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t limit = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &limit) < 0 ||
            limit > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_pre_progress_entry_pc_call_limit_add_range(
            low, high, (uint32_t)limit);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_entry_pc_call_limits_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_entry_pc_call_limits_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_entry_pc_call_limits_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_entry_pc_call_limit_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES");
            wasm64_superblock_exec_pre_progress_entry_pc_call_limit_ranges_parse(
                env);
        }
    }
    return wasm64_superblock_exec_pre_progress_entry_pc_call_limits_count;
}

static uint32_t
wasm64_superblock_exec_pre_progress_entry_pc_call_limit(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_entry_pc_call_limits_configured();

    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_pre_progress_entry_pc_call_limits[i].low &&
            pc <=
            wasm64_superblock_exec_pre_progress_entry_pc_call_limits[i].high) {
            return wasm64_superblock_exec_pre_progress_entry_pc_call_limits[
                i].limit;
        }
    }
    return 0;
}

static uint32_t
wasm64_superblock_exec_pre_progress_progress_adjusted_call_limit(
    uint32_t configured_limit, uint32_t normal_limit)
{
    uint32_t num =
        wasm64_superblock_exec_pre_progress_call_limit_progress_num_configured();
    uint32_t headroom =
        wasm64_superblock_exec_pre_progress_call_limit_progress_headroom_configured();
    uint32_t den;
    uint64_t adjusted;

    if (!num && !headroom) {
        return configured_limit;
    }
    den =
        wasm64_superblock_exec_pre_progress_call_limit_progress_den_configured();
    adjusted =
        ((uint64_t)wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs *
         num) /
        den;
    if (UINT64_MAX - adjusted < headroom) {
        adjusted = UINT64_MAX;
    } else {
        adjusted += headroom;
    }
    if (adjusted < normal_limit) {
        adjusted = normal_limit;
    }
    if (adjusted > configured_limit) {
        adjusted = configured_limit;
    }
    return adjusted > UINT32_MAX ? UINT32_MAX : (uint32_t)adjusted;
}

static bool
wasm64_superblock_exec_pre_progress_progress_cap_range_add(uint64_t low,
                                                           uint64_t high,
                                                           uint32_t num,
                                                           uint32_t den,
                                                           uint32_t headroom)
{
    size_t i;

    if (!low || !high || !num) {
        return false;
    }
    if (!den) {
        den = 1;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0; i < wasm64_superblock_exec_pre_progress_progress_cap_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_progress_cap_ranges[i].low ==
            low &&
            wasm64_superblock_exec_pre_progress_progress_cap_ranges[i].high ==
            high) {
            wasm64_superblock_exec_pre_progress_progress_cap_ranges[i].num =
                num;
            wasm64_superblock_exec_pre_progress_progress_cap_ranges[i].den =
                den;
            wasm64_superblock_exec_pre_progress_progress_cap_ranges[i].headroom =
                headroom;
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_progress_cap_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_PROGRESS_CAP_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_count].low =
        low;
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_count].high =
        high;
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_count].num =
        num;
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_count].den =
        den;
    wasm64_superblock_exec_pre_progress_progress_cap_ranges[
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_count].headroom =
        headroom;
    wasm64_superblock_exec_pre_progress_progress_cap_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_progress_cap_ranges_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep1;
        char *sep2;
        char *sep3;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t num = 0;
        uint64_t den = 0;
        uint64_t headroom = 0;

        if (!*part) {
            continue;
        }
        sep1 = strchr(part, ':');
        if (!sep1) {
            sep1 = strchr(part, '=');
        }
        if (!sep1) {
            continue;
        }
        *sep1 = '\0';
        sep2 = strchr(sep1 + 1, ':');
        if (!sep2) {
            continue;
        }
        *sep2 = '\0';
        sep3 = strchr(sep2 + 1, ':');
        if (!sep3) {
            continue;
        }
        *sep3 = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep1 + 1), NULL, 0, &num) < 0 ||
            qemu_strtou64(g_strstrip(sep2 + 1), NULL, 0, &den) < 0 ||
            qemu_strtou64(g_strstrip(sep3 + 1), NULL, 0, &headroom) < 0 ||
            num > UINT32_MAX || den > UINT32_MAX ||
            headroom > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_pre_progress_progress_cap_range_add(
            low, high, (uint32_t)num, (uint32_t)den, (uint32_t)headroom);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_progress_cap_ranges_configured(void)
{
    if (!wasm64_superblock_exec_pre_progress_progress_cap_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_progress_cap_ranges_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_progress_cap_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_PROGRESS_ACTUAL_TBS_RANGES");
            wasm64_superblock_exec_pre_progress_progress_cap_ranges_parse(env);
        }
    }
    return wasm64_superblock_exec_pre_progress_progress_cap_ranges_count;
}

static uint32_t
wasm64_superblock_exec_pre_progress_range_progress_adjusted_call_limit(
    uint64_t pc, uint32_t configured_limit, uint32_t normal_limit)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_progress_cap_ranges_configured();

    for (i = 0; i < count; i++) {
        Wasm64SuperblockProgressCapRange *range =
            &wasm64_superblock_exec_pre_progress_progress_cap_ranges[i];
        uint64_t adjusted;

        if (pc < range->low || pc > range->high) {
            continue;
        }
        adjusted =
            ((uint64_t)
             wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs *
             range->num) / range->den;
        if (UINT64_MAX - adjusted < range->headroom) {
            adjusted = UINT64_MAX;
        } else {
            adjusted += range->headroom;
        }
        if (adjusted < normal_limit) {
            adjusted = normal_limit;
        }
        if (adjusted > configured_limit) {
            adjusted = configured_limit;
        }
        return adjusted > UINT32_MAX ? UINT32_MAX : (uint32_t)adjusted;
    }
    return 0;
}

static bool
wasm64_superblock_exec_pre_progress_recent_progress_headroom_range_add(
    uint64_t low, uint64_t high, uint32_t headroom)
{
    size_t i;

    if (!low || !high || !headroom) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i <
         wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                i].low == low &&
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                i].high == high) {
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                i].limit = headroom;
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count].
        low = low;
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count].
        high = high;
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count].
        limit = headroom;
    wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t headroom = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &headroom) < 0 ||
            headroom > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_range_add(
            low, high, (uint32_t)headroom);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_configured(
    void)
{
    if (!wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_HEADROOM_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_HEADROOM_RANGES");
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_parse(
                env);
        }
    }
    return
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_count;
}

static uint32_t
wasm64_superblock_exec_pre_progress_recent_progress_headroom_for_pc(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges_configured();

    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                i].low &&
            pc <=
            wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                i].high) {
            return
                wasm64_superblock_exec_pre_progress_recent_progress_headroom_ranges[
                    i].limit;
        }
    }
    return
        wasm64_superblock_exec_pre_progress_call_limit_recent_progress_headroom_configured();
}

static bool
wasm64_superblock_exec_pre_progress_recent_progress_min_calls_range_add(
    uint64_t low, uint64_t high, uint32_t min_calls)
{
    size_t i;

    if (!low || !high || !min_calls) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i <
         wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count;
         i++) {
        if (wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                i].low == low &&
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                i].high == high) {
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                i].limit = min_calls;
            return true;
        }
    }
    if (wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count >=
        WASM64_SUPERBLOCK_PRE_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count].
        low = low;
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count].
        high = high;
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count].
        limit = min_calls;
    wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t min_calls = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &min_calls) < 0 ||
            min_calls > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_range_add(
            low, high, (uint32_t)min_calls);
    }
}

static size_t
wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_configured(
    void)
{
    if (!wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_MIN_CALLS_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PRE_PROGRESS_ENTRY_PC_CALL_LIMIT_RECENT_PROGRESS_MIN_CALLS_RANGES");
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_parse(
                env);
        }
    }
    return
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_count;
}

static uint32_t
wasm64_superblock_exec_pre_progress_recent_progress_min_calls_for_pc(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges_configured();

    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                i].low &&
            pc <=
            wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                i].high) {
            return
                wasm64_superblock_exec_pre_progress_recent_progress_min_calls_ranges[
                    i].limit;
        }
    }
    return 0;
}

static bool
wasm64_superblock_exec_pre_progress_recent_progress_min_calls_blocked(
    int index, uint64_t pc)
{
    uint32_t min_calls;

    if (!wasm64_superblock_exec_pre_progress_phase_active()) {
        return false;
    }
    min_calls =
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_for_pc(
            pc);
    return min_calls &&
           wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
               index] < min_calls;
}

static uint32_t
wasm64_superblock_exec_pre_progress_recent_progress_adjusted_call_limit(
    int index, uint64_t pc, uint32_t configured_limit, uint32_t normal_limit)
{
    uint32_t headroom =
        wasm64_superblock_exec_pre_progress_recent_progress_headroom_for_pc(pc);
    uint64_t adjusted;

    if (!headroom) {
        return configured_limit;
    }
    adjusted =
        (uint64_t)wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
            index] + headroom;
    if (adjusted < normal_limit) {
        adjusted = normal_limit;
    }
    if (adjusted > configured_limit) {
        adjusted = configured_limit;
    }
    return adjusted > UINT32_MAX ? UINT32_MAX : (uint32_t)adjusted;
}

static bool
wasm64_superblock_exec_post_progress_entry_pc_call_limit_add_range(uint64_t low,
                                                                   uint64_t high,
                                                                   uint32_t limit)
{
    size_t i;

    if (!low || !high || !limit) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0;
         i < wasm64_superblock_exec_post_progress_entry_pc_call_limits_count;
         i++) {
        if (wasm64_superblock_exec_post_progress_entry_pc_call_limits[i].low ==
            low &&
            wasm64_superblock_exec_post_progress_entry_pc_call_limits[i].high ==
            high) {
            wasm64_superblock_exec_post_progress_entry_pc_call_limits[i].limit =
                limit;
            return true;
        }
    }
    if (wasm64_superblock_exec_post_progress_entry_pc_call_limits_count >=
        WASM64_SUPERBLOCK_POST_PROGRESS_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_post_progress_entry_pc_call_limits[
        wasm64_superblock_exec_post_progress_entry_pc_call_limits_count].low =
        low;
    wasm64_superblock_exec_post_progress_entry_pc_call_limits[
        wasm64_superblock_exec_post_progress_entry_pc_call_limits_count].high =
        high;
    wasm64_superblock_exec_post_progress_entry_pc_call_limits[
        wasm64_superblock_exec_post_progress_entry_pc_call_limits_count].limit =
        limit;
    wasm64_superblock_exec_post_progress_entry_pc_call_limits_count++;
    return true;
}

static void
wasm64_superblock_exec_post_progress_entry_pc_call_limit_ranges_parse(
    const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t limit = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &limit) < 0 ||
            limit > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_post_progress_entry_pc_call_limit_add_range(
            low, high, (uint32_t)limit);
    }
}

static size_t
wasm64_superblock_exec_post_progress_entry_pc_call_limits_configured(void)
{
    if (!wasm64_superblock_exec_post_progress_entry_pc_call_limits_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_post_progress_entry_pc_call_limits_initialized =
            1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_POST_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_post_progress_entry_pc_call_limit_ranges_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_POST_PROGRESS_ENTRY_PC_CALL_LIMIT_RANGES");
            wasm64_superblock_exec_post_progress_entry_pc_call_limit_ranges_parse(
                env);
        }
    }
    return wasm64_superblock_exec_post_progress_entry_pc_call_limits_count;
}

static uint32_t
wasm64_superblock_exec_post_progress_entry_pc_call_limit(uint64_t pc)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_post_progress_entry_pc_call_limits_configured();

    for (i = 0; i < count; i++) {
        if (pc >=
            wasm64_superblock_exec_post_progress_entry_pc_call_limits[i].low &&
            pc <=
            wasm64_superblock_exec_post_progress_entry_pc_call_limits[i].high) {
            return wasm64_superblock_exec_post_progress_entry_pc_call_limits[
                i].limit;
        }
    }
    return 0;
}

static uint32_t
wasm64_superblock_exec_entry_pc_call_limit_effective_limit(int index,
                                                           uint64_t pc)
{
    uint32_t limit = wasm64_superblock_exec_entry_pc_call_limits[index].limit;
    uint32_t pre_progress_limit;
    uint32_t post_progress_limit;

    if (wasm64_superblock_exec_pre_progress_phase_active()) {
        pre_progress_limit =
            wasm64_superblock_exec_pre_progress_entry_pc_call_limit(pc);
        if (pre_progress_limit > limit) {
            uint32_t range_progress_limit =
                wasm64_superblock_exec_pre_progress_range_progress_adjusted_call_limit(
                    pc, pre_progress_limit, limit);

            if (range_progress_limit) {
                pre_progress_limit = range_progress_limit;
            } else {
                pre_progress_limit =
                    wasm64_superblock_exec_pre_progress_progress_adjusted_call_limit(
                        pre_progress_limit, limit);
            }
            pre_progress_limit =
                wasm64_superblock_exec_pre_progress_recent_progress_adjusted_call_limit(
                    index, pc, pre_progress_limit, limit);
        }
        return pre_progress_limit > limit ? pre_progress_limit : limit;
    }
    if (wasm64_superblock_exec_pre_progress_seen) {
        post_progress_limit =
            wasm64_superblock_exec_post_progress_entry_pc_call_limit(pc);
        return post_progress_limit > limit ? post_progress_limit : limit;
    }
    return limit;
}

static bool
wasm64_superblock_exec_protected_entry_pc_range_add(uint64_t low,
                                                    uint64_t high,
                                                    uint32_t min_hits)
{
    size_t i;

    if (!low || !high) {
        return false;
    }
    if (high < low) {
        uint64_t tmp = low;
        low = high;
        high = tmp;
    }
    for (i = 0; i < wasm64_superblock_exec_protected_entry_pc_ranges_count;
         i++) {
        if (wasm64_superblock_exec_protected_entry_pc_ranges[i].low == low &&
            wasm64_superblock_exec_protected_entry_pc_ranges[i].high == high) {
            if (min_hits) {
                wasm64_superblock_exec_protected_entry_pc_ranges[i].min_hits =
                    min_hits;
            }
            return true;
        }
    }
    if (wasm64_superblock_exec_protected_entry_pc_ranges_count >=
        WASM64_SUPERBLOCK_PROTECTED_ENTRY_PC_RANGE_MAX) {
        return false;
    }
    wasm64_superblock_exec_protected_entry_pc_ranges[
        wasm64_superblock_exec_protected_entry_pc_ranges_count].low = low;
    wasm64_superblock_exec_protected_entry_pc_ranges[
        wasm64_superblock_exec_protected_entry_pc_ranges_count].high = high;
    wasm64_superblock_exec_protected_entry_pc_ranges[
        wasm64_superblock_exec_protected_entry_pc_ranges_count].min_hits =
        min_hits;
    wasm64_superblock_exec_protected_entry_pc_ranges_count++;
    return true;
}

static void
wasm64_superblock_exec_protected_entry_pc_ranges_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;

        if (!*part) {
            continue;
        }
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(part, NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        wasm64_superblock_exec_protected_entry_pc_range_add(low, high, 0);
    }
}

static void
wasm64_superblock_exec_protected_entry_pc_range_min_hits_parse(const char *raw)
{
    g_autofree char *copy = NULL;
    char *saveptr = NULL;
    char *token;

    if (!raw || !*raw) {
        return;
    }
    copy = g_strdup(raw);
    for (token = strtok_r(copy, ";,", &saveptr); token;
         token = strtok_r(NULL, ";,", &saveptr)) {
        char *part = g_strstrip(token);
        char *sep;
        char *range_sep;
        uint64_t low = 0;
        uint64_t high = 0;
        uint64_t min_hits = 0;

        if (!*part) {
            continue;
        }
        sep = strchr(part, ':');
        if (!sep) {
            sep = strchr(part, '=');
        }
        if (!sep) {
            continue;
        }
        *sep = '\0';
        range_sep = strstr(part, "..");
        if (range_sep) {
            *range_sep = '\0';
            if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0 ||
                qemu_strtou64(g_strstrip(range_sep + 2), NULL, 0,
                              &high) < 0) {
                continue;
            }
        } else if (qemu_strtou64(g_strstrip(part), NULL, 0, &low) < 0) {
            continue;
        } else {
            high = low;
        }
        if (qemu_strtou64(g_strstrip(sep + 1), NULL, 0, &min_hits) < 0 ||
            min_hits > UINT32_MAX) {
            continue;
        }
        wasm64_superblock_exec_protected_entry_pc_range_add(
            low, high, (uint32_t)min_hits);
    }
}

static size_t
wasm64_superblock_exec_protected_entry_pc_ranges_configured(void)
{
    if (!wasm64_superblock_exec_protected_entry_pc_ranges_initialized) {
        char js_buf[2048];
        const char *env;
        int js_len;

        wasm64_superblock_exec_protected_entry_pc_ranges_initialized = 1;
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_protected_entry_pc_ranges_parse(js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGES");
            wasm64_superblock_exec_protected_entry_pc_ranges_parse(env);
        }
        js_len = wasm64_get_js_string_env(
            "QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGE_MIN_HITS",
            js_buf, sizeof(js_buf));
        if (js_len > 0) {
            wasm64_superblock_exec_protected_entry_pc_range_min_hits_parse(
                js_buf);
        } else {
            env = getenv(
                "QEMU_WASM64_SUPERBLOCK_EXEC_PROTECTED_ENTRY_PC_RANGE_MIN_HITS");
            wasm64_superblock_exec_protected_entry_pc_range_min_hits_parse(env);
        }
    }
    return wasm64_superblock_exec_protected_entry_pc_ranges_count;
}

static uint32_t
wasm64_superblock_exec_entry_pc_protected_min_hits(uint64_t pc,
                                                  uint32_t fallback_min_hits)
{
    size_t i;
    size_t count =
        wasm64_superblock_exec_protected_entry_pc_ranges_configured();

    for (i = 0; i < count; i++) {
        if (pc >= wasm64_superblock_exec_protected_entry_pc_ranges[i].low &&
            pc <= wasm64_superblock_exec_protected_entry_pc_ranges[i].high) {
            if (wasm64_superblock_exec_protected_entry_pc_ranges[i].min_hits) {
                return wasm64_superblock_exec_protected_entry_pc_ranges[
                    i].min_hits;
            }
            return fallback_min_hits;
        }
    }
    return 0;
}

static uint64_t
wasm64_superblock_plan_config_u64_pc(const char *full_name,
                                     const char *low_name,
                                     const char *high_name)
{
    const char *env;
    uint64_t parsed = 0;
    uint32_t low;
    uint32_t high;

    low = wasm64_get_js_uint32_env(low_name);
    high = wasm64_get_js_uint32_env(high_name);
    if (low != UINT32_MAX && high != UINT32_MAX) {
        return ((uint64_t)high << 32) | low;
    }

    env = getenv(full_name);
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0) {
        return parsed;
    }
    return 0;
}

static uint64_t
wasm64_superblock_exec_require_entry_pc_configured(void)
{
    if (!wasm64_superblock_exec_require_entry_pc_initialized) {
        wasm64_superblock_exec_require_entry_pc_initialized = 1;
        wasm64_superblock_exec_require_entry_pc =
            wasm64_superblock_plan_config_u64_pc(
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_ENTRY_PC",
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_ENTRY_PC_LOW",
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_ENTRY_PC_HIGH");
    }
    return wasm64_superblock_exec_require_entry_pc;
}

static uint64_t
wasm64_superblock_exec_require_next_pc_configured(void)
{
    if (!wasm64_superblock_exec_require_next_pc_initialized) {
        wasm64_superblock_exec_require_next_pc_initialized = 1;
        wasm64_superblock_exec_require_next_pc =
            wasm64_superblock_plan_config_u64_pc(
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_NEXT_PC",
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_NEXT_PC_LOW",
                "QEMU_WASM64_SUPERBLOCK_EXEC_REQUIRE_NEXT_PC_HIGH");
    }
    return wasm64_superblock_exec_require_next_pc;
}

static bool wasm64_superblock_exec_allow_cold_entry_pc_is_enabled(void)
{
    return wasm64_superblock_cached_bool_env(
        "QEMU_WASM64_SUPERBLOCK_EXEC_ALLOW_COLD_ENTRY_PC",
        &wasm64_superblock_exec_allow_cold_entry_pc_enabled);
}

static uint64_t
wasm64_superblock_exec_cold_entry_pc_configured(void)
{
    if (!wasm64_superblock_exec_cold_entry_pc_initialized) {
        wasm64_superblock_exec_cold_entry_pc_initialized = 1;
        wasm64_superblock_exec_cold_entry_pc =
            wasm64_superblock_plan_config_u64_pc(
                "QEMU_WASM64_SUPERBLOCK_EXEC_COLD_ENTRY_PC",
                "QEMU_WASM64_SUPERBLOCK_EXEC_COLD_ENTRY_PC_LOW",
                "QEMU_WASM64_SUPERBLOCK_EXEC_COLD_ENTRY_PC_HIGH");
    }
    return wasm64_superblock_exec_cold_entry_pc;
}

static uint64_t
wasm64_superblock_exec_load_mmu_only_entry_pc_configured(void)
{
    if (!wasm64_superblock_exec_load_mmu_only_entry_pc_initialized) {
        wasm64_superblock_exec_load_mmu_only_entry_pc_initialized = 1;
        wasm64_superblock_exec_load_mmu_only_entry_pc =
            wasm64_superblock_plan_config_u64_pc(
                "QEMU_WASM64_SUPERBLOCK_EXEC_LOAD_MMU_ONLY_ENTRY_PC",
                "QEMU_WASM64_SUPERBLOCK_EXEC_LOAD_MMU_ONLY_ENTRY_PC_LOW",
                "QEMU_WASM64_SUPERBLOCK_EXEC_LOAD_MMU_ONLY_ENTRY_PC_HIGH");
    }
    return wasm64_superblock_exec_load_mmu_only_entry_pc;
}

static uint32_t wasm64_superblock_exec_configured_min_tbs(void)
{
    if (!wasm64_superblock_exec_min_tbs_initialized) {
        wasm64_superblock_exec_min_tbs_initialized = 1;
        wasm64_superblock_exec_min_tbs = wasm64_superblock_plan_config_u32(
            "QEMU_WASM64_SUPERBLOCK_EXEC_MIN_TBS", 2, 16);
    }
    return wasm64_superblock_exec_min_tbs;
}

static uint32_t
wasm64_superblock_inline_helper_unknown_missing_call_budget_configured(void)
{
    if (!wasm64_superblock_inline_helper_unknown_missing_call_budget_initialized) {
        wasm64_superblock_inline_helper_unknown_missing_call_budget_initialized = 1;
        wasm64_superblock_inline_helper_unknown_missing_call_budget =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_UNKNOWN_MISSING_CALL_BUDGET",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_unknown_missing_call_budget;
}

static uint32_t wasm64_superblock_inline_helper_rearm_normal_tbs_configured(void)
{
    if (!wasm64_superblock_inline_helper_rearm_normal_tbs_initialized) {
        wasm64_superblock_inline_helper_rearm_normal_tbs_initialized = 1;
        wasm64_superblock_inline_helper_rearm_normal_tbs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_TBS",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_rearm_normal_tbs;
}

static uint32_t
wasm64_superblock_inline_helper_rearm_normal_exits_configured(void)
{
    if (!wasm64_superblock_inline_helper_rearm_normal_exits_initialized) {
        wasm64_superblock_inline_helper_rearm_normal_exits_initialized = 1;
        wasm64_superblock_inline_helper_rearm_normal_exits =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_NORMAL_EXITS",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_rearm_normal_exits;
}

static uint32_t
wasm64_superblock_inline_helper_rearm_mainloop_epochs_configured(void)
{
    if (!wasm64_superblock_inline_helper_rearm_mainloop_epochs_initialized) {
        wasm64_superblock_inline_helper_rearm_mainloop_epochs_initialized = 1;
        wasm64_superblock_inline_helper_rearm_mainloop_epochs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_MAINLOOP_EPOCHS",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_rearm_mainloop_epochs;
}

static uint32_t
wasm64_superblock_inline_helper_rearm_timer_epochs_configured(void)
{
    if (!wasm64_superblock_inline_helper_rearm_timer_epochs_initialized) {
        wasm64_superblock_inline_helper_rearm_timer_epochs_initialized = 1;
        wasm64_superblock_inline_helper_rearm_timer_epochs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_TIMER_EPOCHS",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_rearm_timer_epochs;
}

static uint32_t
wasm64_superblock_inline_helper_rearm_host_event_epochs_configured(void)
{
    if (!wasm64_superblock_inline_helper_rearm_host_event_epochs_initialized) {
        wasm64_superblock_inline_helper_rearm_host_event_epochs_initialized = 1;
        wasm64_superblock_inline_helper_rearm_host_event_epochs =
            wasm64_superblock_plan_config_u32(
                "QEMU_WASM64_SUPERBLOCK_INLINE_HELPER_REARM_HOST_EVENT_EPOCHS",
                0, 1000000);
    }
    return wasm64_superblock_inline_helper_rearm_host_event_epochs;
}

static bool wasm64_superblock_inline_helper_rearm_boundary_enabled(void)
{
    return wasm64_superblock_inline_helper_rearm_normal_tbs_configured() ||
           wasm64_superblock_inline_helper_rearm_normal_exits_configured() ||
           wasm64_superblock_inline_helper_rearm_mainloop_epochs_configured() ||
           wasm64_superblock_inline_helper_rearm_timer_epochs_configured() ||
           wasm64_superblock_inline_helper_rearm_host_event_epochs_configured();
}

static bool wasm64_trace_should_sample(uint32_t hits, uint32_t min_hits)
{
    if (hits <= 4 || hits == min_hits) {
        return true;
    }
    return hits > min_hits && (hits & (hits - 1)) == 0;
}

static bool wasm64_transition_metadata_is_enabled(void)
{
    if (wasm64_transition_metadata_enabled >= 0) {
        return wasm64_transition_metadata_enabled != 0;
    }

    wasm64_transition_metadata_enabled =
        wasm64_trace_runtime_is_enabled() ||
        wasm64_trace_stats_is_enabled() ||
        wasm64_superblock_candidate_stats_is_enabled() ||
        wasm64_superblock_plan_stats_is_enabled() ||
        wasm64_superblock_build_stats_is_enabled();
    return wasm64_transition_metadata_enabled != 0;
}

static void wasm64_superblock_candidate_probe(void *entry_tb, uint32_t source,
                                              uint32_t entry_hits);
static void wasm64_superblock_plan_probe(void *entry_tb, uint32_t source,
                                         uint32_t entry_hits);
static wasm_tb_func wasm64_superblock_build_probe(void *entry_tb,
                                                  uint32_t source,
                                                  uint32_t entry_hits,
                                                  uint32_t *chain_len_out,
                                                  uint32_t min_chain_len,
                                                  bool lookup_only,
                                                  uint32_t *helper_flags_out);

static bool wasm64_superblock_negative_cache_skip(
    struct WasmTBHeader *header, uint32_t hits)
{
    return wasm64_superblock_negative_cache_configured_hot_delta() > 0 &&
           header && !header->superblock_func &&
           header->superblock_negative_until_hot_count > hits;
}

static void wasm64_superblock_negative_cache_note(
    struct WasmTBHeader *header, uint32_t hits)
{
    uint32_t delta = wasm64_superblock_negative_cache_configured_hot_delta();

    if (!delta || !header) {
        return;
    }
    header->superblock_negative_until_hot_count = hits + delta;
    if (header->superblock_negative_until_hot_count < hits) {
        header->superblock_negative_until_hot_count = UINT32_MAX;
    }
}

static void wasm64_superblock_negative_cache_clear(
    struct WasmTBHeader *header)
{
    if (header) {
        header->superblock_negative_until_hot_count = 0;
    }
}

static void wasm64_trace_record_exec(void *tb_ptr)
{
    struct WasmTBHeader *header = tb_ptr;

    if (!tb_ptr ||
        (!wasm64_trace_runtime_is_enabled() &&
         !wasm64_trace_stats_is_enabled())) {
        return;
    }
    header->trace_exec_count++;
}

static void wasm64_trace_record_transition(void *from_tb, void *to_tb,
                                           uint32_t source)
{
    static __thread uint32_t background_build_probes;
    static __thread uint32_t background_build_guard_skips;
    struct WasmTBHeader *header = from_tb;
    uint32_t min_hits;
    uint32_t hits;
    uint32_t chain_len = 0;
    uint32_t background_build_max_probes;
    uint32_t helper_access_flags = 0;
    wasm_tb_func superblock_func;
    bool sample;

    if (!from_tb || !to_tb || !wasm64_transition_metadata_is_enabled()) {
        return;
    }

    header->trace_direct_goto_count++;
    if (header->trace_last_next_tb == to_tb) {
        header->trace_hot_count++;
    } else {
        header->trace_last_next_tb = to_tb;
        header->trace_hot_count = 1;
        header->superblock_func = NULL;
        header->superblock_chain_len = 0;
        header->superblock_helper_access_flags = 0;
        wasm64_superblock_negative_cache_clear(header);
        header->superblock_entry_limit_until_hot_count = 0;
    }

    min_hits = wasm64_trace_configured_min_hits();
    hits = header->trace_hot_count;
    sample = wasm64_trace_should_sample(hits, min_hits);
    if (!sample) {
        return;
    }

    if (hits >= min_hits && wasm64_superblock_candidate_stats_is_enabled()) {
        wasm64_superblock_candidate_probe(from_tb, source, hits);
    }
    if (hits >= min_hits && wasm64_superblock_plan_stats_is_enabled()) {
        wasm64_superblock_plan_probe(from_tb, source, hits);
    }
    if (hits >= min_hits && wasm64_superblock_build_stats_is_enabled() &&
        !(wasm64_superblock_exec_use_header_cache_is_enabled() &&
          header->superblock_func) &&
        !wasm64_superblock_negative_cache_skip(header, hits)) {
        if (wasm64_superblock_class_budget_blocked_seen &&
            wasm64_superblock_stop_background_after_class_budget_is_enabled()) {
            return;
        }
        background_build_max_probes =
            wasm64_superblock_background_build_configured_max_probes();
        if (background_build_max_probes &&
            background_build_probes >= background_build_max_probes) {
            background_build_guard_skips++;
            if (background_build_guard_skips <= 8 ||
                ((background_build_guard_skips & 1023u) == 0)) {
                wasm64_superblock_background_build_guard_js_stats(
                    background_build_probes, background_build_guard_skips,
                    background_build_max_probes);
            }
            return;
        }
        background_build_probes++;
        superblock_func = wasm64_superblock_build_probe(
            from_tb, source, hits, &chain_len, 0, false,
            &helper_access_flags);
        if (superblock_func) {
            header->superblock_func = superblock_func;
            header->superblock_chain_len = chain_len;
            header->superblock_helper_access_flags = helper_access_flags;
            wasm64_superblock_negative_cache_clear(header);
        } else {
            wasm64_superblock_negative_cache_note(header, hits);
        }
    }
    if (!wasm64_trace_stats_is_enabled()) {
        return;
    }

    wasm64_trace_js_stats(from_tb, to_tb, source, hits,
                          header->trace_exec_count,
                          header->trace_direct_goto_count,
                          header->flags, min_hits);
}

enum {
    WASM64_TRACE_RUNTIME_PROBE_DISABLED = 1,
    WASM64_TRACE_RUNTIME_PROBE_NO_TB = 2,
    WASM64_TRACE_RUNTIME_PROBE_HELPER_BOUNDARY = 3,
    WASM64_TRACE_RUNTIME_PROBE_COLD = 4,
    WASM64_TRACE_RUNTIME_PROBE_NO_NEXT = 5,
    WASM64_TRACE_RUNTIME_PROBE_MAX_TBS_DISABLED = 6,
    WASM64_TRACE_RUNTIME_PROBE_NO_INSTANCE = 7,
    WASM64_TRACE_RUNTIME_PROBE_START = 8,
    WASM64_TRACE_RUNTIME_PROBE_INSTANTIATED = 9,
    WASM64_TRACE_RUNTIME_PROBE_POST_INPUT_DISABLED = 10,
};

static bool wasm64_trace_tb_is_hot(struct WasmTBHeader *header)
{
    return header && !(header->flags & WASM_TB_FLAG_TRACE_HELPER_BOUNDARY) &&
           header->trace_hot_count >= wasm64_trace_configured_min_hits() &&
           header->trace_last_next_tb != NULL;
}

static void wasm64_trace_runtime_probe(uint32_t reason,
                                       struct WasmTBHeader *header,
                                       bool has_instance)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    if (!wasm64_trace_stats_is_enabled()) {
        return;
    }
    wasm64_trace_runtime_probe_js_stats(reason, header ? header->flags : 0,
                                        header ? header->trace_hot_count : 0,
                                        has_instance ? 1 : 0);
#else
    (void)reason;
    (void)header;
    (void)has_instance;
#endif
}

static bool wasm64_trace_runtime_post_input_allowed(void)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    return !wasm64_trace_post_input_active() ||
           wasm64_trace_post_input_is_enabled();
#else
    return true;
#endif
}


static int32_t get_instantiate_num(void)
{
    const char *env;
    const char *endptr;
    unsigned int value;
    int32_t js_value;

    if (wasm64_instantiate_num >= 0) {
        return wasm64_instantiate_num;
    }

    js_value = wasm64_get_js_int_env("QEMU_WASM64_DISABLE_WASM_TB");
    if (js_value > 0) {
        wasm64_instantiate_num = INT32_MAX;
        return wasm64_instantiate_num;
    }
    env = getenv("QEMU_WASM64_DISABLE_WASM_TB");
    if (env && *env && !g_str_equal(env, "0")) {
        wasm64_instantiate_num = INT32_MAX;
        return wasm64_instantiate_num;
    }

    js_value = wasm64_get_js_instantiate_num();
    if (js_value >= 0) {
        wasm64_instantiate_num = js_value;
        return wasm64_instantiate_num;
    }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    /*
     * The browser worker stable profile relies on immediate Wasm TB
     * instantiation for cooperative runtime-budget exits. Higher thresholds
     * are still available through QEMU_WASM64_INSTANTIATE_NUM.
     */
    wasm64_instantiate_num = 0;
#else
    wasm64_instantiate_num = DEFAULT_INSTANTIATE_NUM;
#endif
    env = getenv("QEMU_WASM64_INSTANTIATE_NUM");
    if (env && *env && !qemu_strtoui(env, &endptr, 0, &value)) {
        if (*endptr == '\0') {
            wasm64_instantiate_num = MIN(value, INT32_MAX);
        }
    }

    return wasm64_instantiate_num;
}

static uint64_t get_tcg_yield_interval(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tcg_yield_interval_initialized) {
        return wasm64_tcg_yield_interval;
    }

    wasm64_tcg_yield_interval_initialized = 1;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_YIELD_INTERVAL");
    if (js_value >= 0) {
        wasm64_tcg_yield_interval = js_value;
        return wasm64_tcg_yield_interval;
    }
    env = getenv("QEMU_WASM64_TCG_YIELD_INTERVAL");
    if (env && *env) {
        qemu_strtou64(env, NULL, 0, &wasm64_tcg_yield_interval);
    }
    return wasm64_tcg_yield_interval;
}

static bool tcg_yield_interval_reached(void)
{
    static __thread uint64_t yield_exec_cnt;
    uint64_t interval = get_tcg_yield_interval();

    if (!interval) {
        return false;
    }

    yield_exec_cnt++;
    if (yield_exec_cnt < interval) {
        return false;
    }

    yield_exec_cnt = 0;
    return true;
}

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static uint32_t get_tcg_host_event_check_interval(void);

static bool tcg_host_event_pending(void)
{
    static __thread uint32_t seen_seq;
    static __thread uint32_t check_count;
    uint32_t interval = get_tcg_host_event_check_interval();
    uint32_t seq;

    if (interval > 1) {
        check_count++;
        if (check_count < interval) {
            return false;
        }
        check_count = 0;
    }
    seq = wasm64_get_host_event_seq();
    if (seq == seen_seq) {
        return false;
    }

    seen_seq = seq;
    wasm64_host_event_js_stats(seq);
    return true;
}

static uint32_t get_tcg_host_event_check_interval(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tcg_host_event_check_interval_initialized) {
        return wasm64_tcg_host_event_check_interval;
    }

    wasm64_tcg_host_event_check_interval_initialized = 1;
    wasm64_tcg_host_event_check_interval = 1;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_HOST_EVENT_CHECK_INTERVAL");
    if (js_value > 0 && js_value <= 1000000) {
        wasm64_tcg_host_event_check_interval = js_value;
        return wasm64_tcg_host_event_check_interval;
    }
    env = getenv("QEMU_WASM64_TCG_HOST_EVENT_CHECK_INTERVAL");
    if (env && *env) {
        uint64_t parsed = 0;

        if (qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
            parsed > 0 && parsed <= 1000000) {
            wasm64_tcg_host_event_check_interval = parsed;
        }
    }
    return wasm64_tcg_host_event_check_interval;
}

static uint64_t get_tcg_runtime_tb_budget(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tcg_runtime_tb_budget_initialized) {
        return wasm64_tcg_runtime_tb_budget;
    }

    wasm64_tcg_runtime_tb_budget_initialized = 1;
    wasm64_tcg_runtime_tb_budget = 65536;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_RUNTIME_TB_BUDGET");
    if (js_value > 0) {
        wasm64_tcg_runtime_tb_budget = js_value;
        return wasm64_tcg_runtime_tb_budget;
    }
    env = getenv("QEMU_WASM64_TCG_RUNTIME_TB_BUDGET");
    if (env && *env) {
        uint64_t parsed = 0;
        if (qemu_strtou64(env, NULL, 0, &parsed) == 0 && parsed > 0) {
            wasm64_tcg_runtime_tb_budget = parsed;
        }
    }
    return wasm64_tcg_runtime_tb_budget;
}

static uint32_t get_tcg_same_tb_loop_budget(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tcg_same_tb_loop_budget_initialized) {
        return wasm64_tcg_same_tb_loop_budget;
    }

    wasm64_tcg_same_tb_loop_budget_initialized = 1;
    js_value = wasm64_get_js_int_env(
        "QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET");
    if (js_value >= 0 && js_value <= 1000000) {
        wasm64_tcg_same_tb_loop_budget = js_value;
        return wasm64_tcg_same_tb_loop_budget;
    }
    env = getenv("QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET");
    if (env && *env) {
        uint64_t parsed = 0;

        if (qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
            parsed <= 1000000) {
            wasm64_tcg_same_tb_loop_budget = parsed;
        }
    }
    return wasm64_tcg_same_tb_loop_budget;
}

static uint32_t get_effective_tcg_same_tb_loop_budget(void)
{
    return wasm64_get_post_input_same_tb_loop_budget(
        get_tcg_same_tb_loop_budget());
}

static uint32_t get_effective_tcg_same_tb_loop_budget_for_tb(void *tb_ptr)
{
    struct WasmTBHeader *header = tb_ptr;
    uint32_t budget = get_effective_tcg_same_tb_loop_budget();

    return wasm64_get_post_input_pc_same_tb_loop_budget(
        budget, header ? header->guest_pc : 0);
}

static bool wasm64_post_input_force_tci_for_tb(void *tb_ptr)
{
    struct WasmTBHeader *header = tb_ptr;

    return header && wasm64_post_input_pc_force_tci_active(header->guest_pc);
}

static bool tcg_runtime_tb_budget_reached(void)
{
    static __thread uint64_t runtime_tb_count;
    static __thread uint64_t cached_budget;
    uint64_t budget;
    uint64_t bulk_budget;
    uint32_t bulk_min_active_records;

    if (tcg_host_event_pending()) {
        runtime_tb_count = 0;
        cached_budget = wasm64_get_post_input_runtime_tb_budget(
            get_tcg_runtime_tb_budget());
        wasm64_tcg_exit_reason_js_stats(1);
        return true;
    }

    if (runtime_tb_count == 0 || cached_budget == 0) {
        cached_budget = wasm64_get_post_input_runtime_tb_budget(
            get_tcg_runtime_tb_budget());
    }
    budget = cached_budget;
    bulk_budget = wasm64_late_route_bulk_budget_configured();
    if (bulk_budget > budget && wasm64_late_route_cstats_active_cached) {
        bulk_min_active_records =
            wasm64_late_route_bulk_budget_configured_min_active_records();
        if (wasm64_late_route_cstats_active_records >=
            bulk_min_active_records) {
            budget = bulk_budget;
        }
    }

    runtime_tb_count++;
    if (runtime_tb_count < budget) {
        return false;
    }

    runtime_tb_count = 0;
    cached_budget = 0;
    wasm64_tcg_exit_reason_js_stats(0);
    return true;
}

static uintptr_t tcg_runtime_request_exit(CPUArchState *env, void *tb_ptr)
{
    CPUState *cpu = env_cpu(env);
    TranslationBlock *tb = tcg_tb_lookup((uintptr_t)tb_ptr);

    g_assert(tb != NULL);

    qatomic_set(&cpu->exit_request, true);
    return (uintptr_t)tcg_splitwx_to_rx(tb) | TB_EXIT_REQUESTED;
}

static uint64_t get_tcg_instantiate_budget(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tcg_instantiate_budget_initialized) {
        return wasm64_tcg_instantiate_budget;
    }

    wasm64_tcg_instantiate_budget_initialized = 1;
    wasm64_tcg_instantiate_budget = 1;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_INSTANTIATE_BUDGET");
    if (js_value >= 0) {
        wasm64_tcg_instantiate_budget = js_value;
        return wasm64_tcg_instantiate_budget;
    }
    env = getenv("QEMU_WASM64_TCG_INSTANTIATE_BUDGET");
    if (env && *env) {
        qemu_strtou64(env, NULL, 0, &wasm64_tcg_instantiate_budget);
    }
    return wasm64_tcg_instantiate_budget;
}

static bool tcg_instantiate_budget_reached(void)
{
    static __thread uint64_t instantiate_count;
    uint64_t budget = get_tcg_instantiate_budget();

    if (!budget) {
        return false;
    }

    instantiate_count++;
    if (instantiate_count <= budget) {
        return false;
    }

    instantiate_count = 0;
    wasm64_tcg_exit_reason_js_stats(0);
    return true;
}
#endif

static uint64_t get_tci_host_yield_interval(void)
{
    const char *env;
    int32_t js_value;

    if (wasm64_tci_host_yield_interval_initialized) {
        return wasm64_tci_host_yield_interval;
    }

    wasm64_tci_host_yield_interval_initialized = 1;
    wasm64_tci_host_yield_interval = 0;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCI_HOST_YIELD_INTERVAL");
    if (js_value > 0) {
        wasm64_tci_host_yield_interval = js_value;
        return wasm64_tci_host_yield_interval;
    }
    env = getenv("QEMU_WASM64_TCI_HOST_YIELD_INTERVAL");
    if (env && *env) {
        uint64_t parsed = 0;
        if (qemu_strtou64(env, NULL, 0, &parsed) == 0) {
            wasm64_tci_host_yield_interval = parsed;
        }
    }
    return wasm64_tci_host_yield_interval;
}

EM_JS_PRE(void, wasm64_tci_yield_js_stats, (void), {
    const stats = globalThis.__qemuWasm64TciYieldStats ||
      (globalThis.__qemuWasm64TciYieldStats = { yields: 0 });
    stats.yields++;
    stats.lastAt = Date.now();
});

static bool tci_host_yield_interval_reached(void)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    static __thread uint64_t op_count;
    uint64_t interval = get_tci_host_yield_interval();

    if (!interval) {
        return false;
    }
    op_count++;
    if (op_count < interval) {
        return false;
    }
    op_count = 0;
    return true;
#else
    return false;
#endif
}

__thread uintptr_t tci_tb_ptr;

static void tci_args_l(uint32_t insn, const void *tb_ptr, void **l0)
{
    int diff = sextract32(insn, 12, 20);
    *l0 = diff ? (void *)tb_ptr + diff : NULL;
}

static void tci_args_r(uint32_t insn, TCGReg *r0)
{
    *r0 = extract32(insn, 8, 4);
}

static void tci_args_nl(uint32_t insn, const void *tb_ptr,
                        uint8_t *n0, void **l1)
{
    *n0 = extract32(insn, 8, 4);
    *l1 = sextract32(insn, 12, 20) + (void *)tb_ptr;
}

static void tci_args_rl(uint32_t insn, const void *tb_ptr,
                        TCGReg *r0, void **l1)
{
    *r0 = extract32(insn, 8, 4);
    *l1 = sextract32(insn, 12, 20) + (void *)tb_ptr;
}

static void tci_args_rr(uint32_t insn, TCGReg *r0, TCGReg *r1)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
}

static void tci_args_ri(uint32_t insn, TCGReg *r0, tcg_target_ulong *i1)
{
    *r0 = extract32(insn, 8, 4);
    *i1 = sextract32(insn, 12, 20);
}

static void tci_args_rrm(uint32_t insn, TCGReg *r0,
                         TCGReg *r1, MemOpIdx *m2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *m2 = extract32(insn, 16, 16);
}

static void tci_args_rrr(uint32_t insn, TCGReg *r0, TCGReg *r1, TCGReg *r2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
}

static void tci_args_rrrs(uint32_t insn, TCGReg *r0, TCGReg *r1,
                          TCGReg *r2, int32_t *i3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *i3 = sextract32(insn, 20, 12);
}

static void tci_args_rrs(uint32_t insn, TCGReg *r0, TCGReg *r1, int32_t *i2)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *i2 = sextract32(insn, 16, 16);
}

static void tci_args_rrbb(uint32_t insn, TCGReg *r0, TCGReg *r1,
                          uint8_t *i2, uint8_t *i3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *i2 = extract32(insn, 16, 6);
    *i3 = extract32(insn, 22, 6);
}

static void tci_args_rrrb(uint32_t insn,
                          TCGReg *r0, TCGReg *r1, TCGReg *r2, uint8_t *i3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *i3 = extract32(insn, 20, 6);
}

static void tci_args_rrrr(uint32_t insn,
                          TCGReg *r0, TCGReg *r1,
                          TCGReg *r2, TCGReg *r3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *r3 = extract32(insn, 20, 4);
}

static void tci_args_rrrbb(uint32_t insn, TCGReg *r0, TCGReg *r1,
                           TCGReg *r2, uint8_t *i3, uint8_t *i4)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *i3 = extract32(insn, 20, 6);
    *i4 = extract32(insn, 26, 6);
}

static void tci_args_rrrc(uint32_t insn,
                          TCGReg *r0, TCGReg *r1, TCGReg *r2, TCGCond *c3)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *c3 = extract32(insn, 20, 4);
}

static void tci_args_rrrrrc(uint32_t insn, TCGReg *r0, TCGReg *r1,
                            TCGReg *r2, TCGReg *r3, TCGReg *r4, TCGCond *c5)
{
    *r0 = extract32(insn, 8, 4);
    *r1 = extract32(insn, 12, 4);
    *r2 = extract32(insn, 16, 4);
    *r3 = extract32(insn, 20, 4);
    *r4 = extract32(insn, 24, 4);
    *c5 = extract32(insn, 28, 4);
}

static bool tci_compare32(uint32_t u0, uint32_t u1, TCGCond condition)
{
    bool result = false;
    int32_t i0 = u0;
    int32_t i1 = u1;
    switch (condition) {
    case TCG_COND_EQ:
        result = (u0 == u1);
        break;
    case TCG_COND_NE:
        result = (u0 != u1);
        break;
    case TCG_COND_LT:
        result = (i0 < i1);
        break;
    case TCG_COND_GE:
        result = (i0 >= i1);
        break;
    case TCG_COND_LE:
        result = (i0 <= i1);
        break;
    case TCG_COND_GT:
        result = (i0 > i1);
        break;
    case TCG_COND_LTU:
        result = (u0 < u1);
        break;
    case TCG_COND_GEU:
        result = (u0 >= u1);
        break;
    case TCG_COND_LEU:
        result = (u0 <= u1);
        break;
    case TCG_COND_GTU:
        result = (u0 > u1);
        break;
    default:
        g_assert_not_reached();
    }
    return result;
}

static bool tci_compare64(uint64_t u0, uint64_t u1, TCGCond condition)
{
    bool result = false;
    int64_t i0 = u0;
    int64_t i1 = u1;
    switch (condition) {
    case TCG_COND_EQ:
        result = (u0 == u1);
        break;
    case TCG_COND_NE:
        result = (u0 != u1);
        break;
    case TCG_COND_LT:
        result = (i0 < i1);
        break;
    case TCG_COND_GE:
        result = (i0 >= i1);
        break;
    case TCG_COND_LE:
        result = (i0 <= i1);
        break;
    case TCG_COND_GT:
        result = (i0 > i1);
        break;
    case TCG_COND_LTU:
        result = (u0 < u1);
        break;
    case TCG_COND_GEU:
        result = (u0 >= u1);
        break;
    case TCG_COND_LEU:
        result = (u0 <= u1);
        break;
    case TCG_COND_GTU:
        result = (u0 > u1);
        break;
    default:
        g_assert_not_reached();
    }
    return result;
}

static uint64_t tci_qemu_ld(CPUArchState *env, uint64_t taddr,
                            MemOpIdx oi, const void *tb_ptr)
{
    MemOp mop = get_memop(oi);
    uintptr_t ra = (uintptr_t)tb_ptr;

    switch (mop & MO_SSIZE) {
    case MO_UB:
        return helper_ldub_mmu(env, taddr, oi, ra);
    case MO_SB:
        return helper_ldsb_mmu(env, taddr, oi, ra);
    case MO_UW:
        return helper_lduw_mmu(env, taddr, oi, ra);
    case MO_SW:
        return helper_ldsw_mmu(env, taddr, oi, ra);
    case MO_UL:
        return helper_ldul_mmu(env, taddr, oi, ra);
    case MO_SL:
        return helper_ldsl_mmu(env, taddr, oi, ra);
    case MO_UQ:
        return helper_ldq_mmu(env, taddr, oi, ra);
    default:
        g_assert_not_reached();
    }
}

static void tci_qemu_st(CPUArchState *env, uint64_t taddr, uint64_t val,
                        MemOpIdx oi, const void *tb_ptr)
{
    MemOp mop = get_memop(oi);
    uintptr_t ra = (uintptr_t)tb_ptr;

    switch (mop & MO_SIZE) {
    case MO_UB:
        helper_stb_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UW:
        helper_stw_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UL:
        helper_stl_mmu(env, taddr, val, oi, ra);
        break;
    case MO_UQ:
        helper_stq_mmu(env, taddr, val, oi, ra);
        break;
    default:
        g_assert_not_reached();
    }
}

static Int128 tci_qemu_ld16(CPUArchState *env, uint64_t taddr,
                            MemOpIdx oi, const void *tb_ptr)
{
    return helper_ld16_mmu(env, taddr, oi, (uintptr_t)tb_ptr);
}

static void tci_qemu_st16(CPUArchState *env, uint64_t taddr, Int128 val,
                          MemOpIdx oi, const void *tb_ptr)
{
    helper_st16_mmu(env, taddr, val, oi, (uintptr_t)tb_ptr);
}

static __thread int thread_idx;

static inline int32_t get_counter_local(void *tb_ptr)
{
    return get_counter(tb_ptr, thread_idx);
}

static inline void set_counter_local(void *tb_ptr, int v)
{
    set_counter(tb_ptr, thread_idx, v);
}

static inline struct WasmInstanceInfo *get_info_local(void *tb_ptr)
{
    return get_info(tb_ptr, thread_idx);
}

static inline void set_info_local(void *tb_ptr, struct WasmInstanceInfo *info)
{
    set_info(tb_ptr, thread_idx, info);
}

static bool wasm64_trace_tb_has_current_instance(void *tb_ptr)
{
    struct WasmInstanceInfo *info = get_info_local(tb_ptr);

    return info && info->tb_ptr == tb_ptr;
}

enum {
    WASM64_SUPERBLOCK_CANDIDATE_MAX_TBS = 1,
    WASM64_SUPERBLOCK_CANDIDATE_NO_NEXT = 2,
    WASM64_SUPERBLOCK_CANDIDATE_COLD = 3,
    WASM64_SUPERBLOCK_CANDIDATE_CYCLE = 4,
    WASM64_SUPERBLOCK_CANDIDATE_NO_TB = 5,
};

enum {
    WASM64_SUPERBLOCK_PLAN_MAX_TBS = 1,
    WASM64_SUPERBLOCK_PLAN_NO_NEXT = 2,
    WASM64_SUPERBLOCK_PLAN_COLD = 3,
    WASM64_SUPERBLOCK_PLAN_CYCLE = 4,
    WASM64_SUPERBLOCK_PLAN_NO_TB = 5,
    WASM64_SUPERBLOCK_PLAN_UNIQUE_LIMIT = 6,
    WASM64_SUPERBLOCK_PLAN_MISSING_LIMIT = 7,
    WASM64_SUPERBLOCK_PLAN_IMPORT_LIMIT = 8,
    WASM64_SUPERBLOCK_PLAN_BYTES_LIMIT = 9,
    WASM64_SUPERBLOCK_PLAN_STORE_HELPER_SPLIT = 10,
    WASM64_SUPERBLOCK_PLAN_UNKNOWN_MISSING_HELPER_SPLIT = 11,
    WASM64_SUPERBLOCK_PLAN_NON_STORE_HELPER_SPLIT = 12,
    WASM64_SUPERBLOCK_PLAN_STORE_HELPER_NEEDS_CHECKPOINT = 13,
    WASM64_SUPERBLOCK_PLAN_STORE_HELPER_CHAIN_LIMIT = 14,
};

enum {
    WASM64_TB_HELPER_ACCESS_ANY = 1 << 0,
    WASM64_TB_HELPER_ACCESS_LOAD_MMU = 1 << 1,
    WASM64_TB_HELPER_ACCESS_STORE_MMU = 1 << 2,
    WASM64_TB_HELPER_ACCESS_OTHER = 1 << 3,
};

static bool wasm64_helper_access_is_store_mmu_only(uint32_t flags)
{
    return (flags & WASM64_TB_HELPER_ACCESS_ANY) &&
           (flags & WASM64_TB_HELPER_ACCESS_STORE_MMU) &&
           !(flags & WASM64_TB_HELPER_ACCESS_LOAD_MMU) &&
           !(flags & WASM64_TB_HELPER_ACCESS_OTHER);
}

static bool wasm64_helper_access_is_load_mmu_only(uint32_t flags)
{
    return (flags & WASM64_TB_HELPER_ACCESS_ANY) &&
           (flags & WASM64_TB_HELPER_ACCESS_LOAD_MMU) &&
           !(flags & WASM64_TB_HELPER_ACCESS_STORE_MMU) &&
           !(flags & WASM64_TB_HELPER_ACCESS_OTHER);
}

static bool wasm64_guest_pc_is_user(vaddr pc)
{
    return pc > 0 && pc < (1ULL << 47);
}

static bool wasm64_superblock_budget_would_exceed(uint32_t total,
                                                  uint32_t projected,
                                                  uint32_t max)
{
    if (!max) {
        return false;
    }
    if (total >= max) {
        return true;
    }
    return projected > max - total;
}

static uint32_t wasm64_superblock_exec_projected_actual_tbs(uint32_t flags,
                                                            uint32_t chain_len)
{
    return wasm64_helper_access_is_store_mmu_only(flags) ? 1 : chain_len;
}

static bool wasm64_superblock_exec_helper_free_budget_exhausted(uint32_t flags)
{
    uint32_t max_helper_free_actual_tbs =
        wasm64_superblock_exec_configured_max_helper_free_actual_tbs();

    return !flags && max_helper_free_actual_tbs &&
           wasm64_superblock_exec_helper_free_actual_tbs_total >=
           max_helper_free_actual_tbs;
}

static bool wasm64_superblock_exec_store_mmu_budget_exhausted(uint32_t flags)
{
    uint32_t max_store_mmu_actual_tbs =
        wasm64_superblock_exec_configured_max_store_mmu_actual_tbs();

    return wasm64_helper_access_is_store_mmu_only(flags) &&
           max_store_mmu_actual_tbs &&
           wasm64_superblock_exec_store_mmu_actual_tbs_total >=
           max_store_mmu_actual_tbs;
}

static bool wasm64_superblock_exec_class_budget_exhausted(uint32_t flags)
{
    return wasm64_superblock_exec_helper_free_budget_exhausted(flags) ||
           wasm64_superblock_exec_store_mmu_budget_exhausted(flags);
}

static bool
wasm64_superblock_exec_helper_free_budget_projected_exhausted(uint32_t flags,
                                                              uint32_t chain_len)
{
    uint32_t max_helper_free_actual_tbs =
        wasm64_superblock_exec_configured_max_helper_free_actual_tbs();

    if (flags || !max_helper_free_actual_tbs ||
        !wasm64_superblock_exec_project_class_budget_is_enabled()) {
        return false;
    }
    return wasm64_superblock_budget_would_exceed(
        wasm64_superblock_exec_helper_free_actual_tbs_total,
        wasm64_superblock_exec_projected_actual_tbs(flags, chain_len),
        max_helper_free_actual_tbs);
}

static bool
wasm64_superblock_exec_helper_free_store_ratio_blocked(uint32_t flags,
                                                       uint32_t chain_len)
{
    uint32_t ratio_num =
        wasm64_superblock_exec_configured_helper_free_store_ratio_num();
    uint32_t ratio_den =
        wasm64_superblock_exec_configured_helper_free_store_ratio_den();
    uint32_t headroom =
        wasm64_superblock_exec_configured_helper_free_store_ratio_headroom();
    uint64_t projected;
    uint64_t allowed;

    if (flags || !ratio_num) {
        return false;
    }
    projected =
        (uint64_t)wasm64_superblock_exec_helper_free_actual_tbs_total +
        wasm64_superblock_exec_projected_actual_tbs(flags, chain_len);
    allowed =
        ((uint64_t)wasm64_superblock_exec_store_mmu_actual_tbs_total *
         ratio_num) / ratio_den;
    if (UINT64_MAX - allowed < headroom) {
        allowed = UINT64_MAX;
    } else {
        allowed += headroom;
    }
    return projected > allowed;
}

static bool
wasm64_superblock_exec_store_mmu_budget_projected_exhausted(uint32_t flags,
                                                            uint32_t chain_len)
{
    uint32_t max_store_mmu_actual_tbs =
        wasm64_superblock_exec_configured_max_store_mmu_actual_tbs();

    if (!wasm64_helper_access_is_store_mmu_only(flags) ||
        !max_store_mmu_actual_tbs ||
        !wasm64_superblock_exec_project_class_budget_is_enabled()) {
        return false;
    }
    return wasm64_superblock_budget_would_exceed(
        wasm64_superblock_exec_store_mmu_actual_tbs_total,
        wasm64_superblock_exec_projected_actual_tbs(flags, chain_len),
        max_store_mmu_actual_tbs);
}

static void wasm64_superblock_exec_note_class_budget_blocked(void)
{
    wasm64_superblock_class_budget_blocked_seen = true;
}

static bool wasm64_superblock_exec_class_budget_blocked(uint32_t flags,
                                                        uint32_t chain_len)
{
    bool blocked = wasm64_superblock_exec_class_budget_exhausted(flags) ||
        wasm64_superblock_exec_helper_free_budget_projected_exhausted(
            flags, chain_len) ||
        wasm64_superblock_exec_helper_free_store_ratio_blocked(
            flags, chain_len) ||
        wasm64_superblock_exec_store_mmu_budget_projected_exhausted(
            flags, chain_len);

    if (blocked) {
        wasm64_superblock_exec_note_class_budget_blocked();
    }
    return blocked;
}

static bool wasm64_superblock_configured_class_budgets_exhausted(void)
{
    uint32_t max_helper_free_actual_tbs =
        wasm64_superblock_exec_configured_max_helper_free_actual_tbs();
    uint32_t max_store_mmu_actual_tbs =
        wasm64_superblock_exec_configured_max_store_mmu_actual_tbs();

    if (!max_helper_free_actual_tbs && !max_store_mmu_actual_tbs) {
        return false;
    }
    if (max_helper_free_actual_tbs &&
        wasm64_superblock_exec_helper_free_actual_tbs_total <
        max_helper_free_actual_tbs) {
        return false;
    }
    if (max_store_mmu_actual_tbs &&
        wasm64_superblock_exec_store_mmu_actual_tbs_total <
        max_store_mmu_actual_tbs) {
        return false;
    }
    return true;
}

static void wasm64_superblock_candidate_probe(void *entry_tb, uint32_t source,
                                              uint32_t entry_hits)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    enum {
        HELPER_LIMIT = 128,
        SEEN_LIMIT = 64,
    };
    uintptr_t helpers[HELPER_LIMIT];
    struct WasmTBHeader *seen[SEEN_LIMIT];
    uint32_t max_tbs;
    uint32_t min_hits;
    uint32_t chain_len = 0;
    uint32_t helper_tb_count = 0;
    uint32_t import_tb_count = 0;
    uint32_t instantiated_tb_count = 0;
    uint32_t missing_instance_count = 0;
    uint32_t total_imports = 0;
    uint32_t unique_helpers = 0;
    uint32_t helper_overflow = 0;
    uint32_t wasm_bytes = 0;
    uint32_t flags_mask = 0;
    uint32_t reason = WASM64_SUPERBLOCK_CANDIDATE_MAX_TBS;
    void *tb = entry_tb;

    if (!wasm64_superblock_candidate_stats_is_enabled()) {
        return;
    }

    max_tbs = wasm64_superblock_candidate_configured_max_tbs();
    min_hits = wasm64_trace_configured_min_hits();
    if (max_tbs > SEEN_LIMIT) {
        max_tbs = SEEN_LIMIT;
    }

    while (chain_len < max_tbs) {
        struct WasmTBHeader *header;
        void *next_tb;
        uint32_t import_count;

        if (!tb) {
            reason = WASM64_SUPERBLOCK_CANDIDATE_NO_TB;
            break;
        }
        header = (struct WasmTBHeader *)tb;
        for (uint32_t i = 0; i < chain_len; i++) {
            if (seen[i] == header) {
                reason = WASM64_SUPERBLOCK_CANDIDATE_CYCLE;
                goto done;
            }
        }
        seen[chain_len] = header;
        chain_len++;

        flags_mask |= header->flags;
        if (header->flags & WASM_TB_FLAG_TRACE_HELPER_BOUNDARY) {
            helper_tb_count++;
        }
        if (wasm64_trace_tb_has_current_instance(header)) {
            instantiated_tb_count++;
        } else {
            missing_instance_count++;
        }
        if (header->wasm_size > 0 && wasm_bytes <= UINT32_MAX - header->wasm_size) {
            wasm_bytes += header->wasm_size;
        }

        import_count = header->import_size > 0 ?
            (uint32_t)header->import_size / 8 : 0;
        total_imports += import_count;
        if (import_count) {
            import_tb_count++;
        }
        if (header->import_ptr) {
            uintptr_t *imports = header->import_ptr;

            for (uint32_t i = 0; i < import_count; i++) {
                bool known = false;

                for (uint32_t j = 0; j < unique_helpers; j++) {
                    if (helpers[j] == imports[i]) {
                        known = true;
                        break;
                    }
                }
                if (known) {
                    continue;
                }
                if (unique_helpers < HELPER_LIMIT) {
                    helpers[unique_helpers++] = imports[i];
                } else {
                    helper_overflow++;
                }
            }
        }

        next_tb = header->trace_last_next_tb;
        if (!next_tb) {
            reason = WASM64_SUPERBLOCK_CANDIDATE_NO_NEXT;
            break;
        }
        header = (struct WasmTBHeader *)next_tb;
        if (header->trace_hot_count < min_hits) {
            reason = WASM64_SUPERBLOCK_CANDIDATE_COLD;
            break;
        }
        tb = next_tb;
    }

done:
    if (!chain_len) {
        return;
    }
    wasm64_superblock_candidate_js_stats(reason, source, chain_len,
                                         helper_tb_count, import_tb_count,
                                         instantiated_tb_count,
                                         missing_instance_count,
                                         total_imports, unique_helpers,
                                         helper_overflow, wasm_bytes,
                                         entry_hits, min_hits, flags_mask);
#else
    (void)entry_tb;
    (void)source;
    (void)entry_hits;
#endif
}

static void wasm64_superblock_plan_probe(void *entry_tb, uint32_t source,
                                         uint32_t entry_hits)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    enum {
        HELPER_LIMIT = 128,
        SEEN_LIMIT = 64,
    };
    uintptr_t helpers[HELPER_LIMIT];
    struct WasmTBHeader *seen[SEEN_LIMIT];
    uint32_t max_tbs;
    uint32_t max_unique_helpers;
    uint32_t max_missing_tbs;
    uint32_t max_imports;
    uint32_t max_wasm_bytes;
    uint32_t min_hits;
    uint32_t chain_len = 0;
    uint32_t import_tb_count = 0;
    uint32_t instantiated_tb_count = 0;
    uint32_t missing_instance_count = 0;
    uint32_t total_imports = 0;
    uint32_t unique_helpers = 0;
    uint32_t helper_overflow = 0;
    uint32_t wasm_bytes = 0;
    uint32_t reason = WASM64_SUPERBLOCK_PLAN_MAX_TBS;
    void *tb = entry_tb;

    if (!wasm64_superblock_plan_stats_is_enabled()) {
        return;
    }

    max_tbs = wasm64_superblock_plan_configured_max_tbs();
    max_unique_helpers =
        wasm64_superblock_plan_configured_max_unique_helpers();
    max_missing_tbs = wasm64_superblock_plan_configured_max_missing_tbs();
    max_imports = wasm64_superblock_plan_configured_max_imports();
    max_wasm_bytes = wasm64_superblock_plan_configured_max_wasm_bytes();
    min_hits = wasm64_trace_configured_min_hits();
    if (max_tbs > SEEN_LIMIT) {
        max_tbs = SEEN_LIMIT;
    }

    while (chain_len < max_tbs) {
        uintptr_t proposed_helpers[HELPER_LIMIT];
        struct WasmTBHeader *header;
        void *next_tb;
        uint32_t import_count;
        uint32_t proposed_unique_helpers;
        uint32_t proposed_helper_overflow;
        uint32_t proposed_missing_count;
        uint32_t proposed_total_imports;
        uint32_t proposed_wasm_bytes;
        bool has_instance;

        if (!tb) {
            reason = WASM64_SUPERBLOCK_PLAN_NO_TB;
            break;
        }
        header = (struct WasmTBHeader *)tb;
        for (uint32_t i = 0; i < chain_len; i++) {
            if (seen[i] == header) {
                reason = WASM64_SUPERBLOCK_PLAN_CYCLE;
                goto done;
            }
        }

        import_count = header->import_size > 0 ?
            (uint32_t)header->import_size / 8 : 0;
        proposed_total_imports = total_imports + import_count;
        if (proposed_total_imports > max_imports) {
            reason = WASM64_SUPERBLOCK_PLAN_IMPORT_LIMIT;
            break;
        }
        proposed_wasm_bytes = wasm_bytes;
        if (header->wasm_size > 0) {
            if (proposed_wasm_bytes > UINT32_MAX - header->wasm_size) {
                reason = WASM64_SUPERBLOCK_PLAN_BYTES_LIMIT;
                break;
            }
            proposed_wasm_bytes += header->wasm_size;
        }
        if (proposed_wasm_bytes > max_wasm_bytes) {
            reason = WASM64_SUPERBLOCK_PLAN_BYTES_LIMIT;
            break;
        }

        has_instance = wasm64_trace_tb_has_current_instance(header);
        proposed_missing_count = missing_instance_count + (has_instance ? 0 : 1);
        if (proposed_missing_count > max_missing_tbs) {
            reason = WASM64_SUPERBLOCK_PLAN_MISSING_LIMIT;
            break;
        }

        memcpy(proposed_helpers, helpers,
               unique_helpers * sizeof(proposed_helpers[0]));
        proposed_unique_helpers = unique_helpers;
        proposed_helper_overflow = helper_overflow;
        if (header->import_ptr) {
            uintptr_t *imports = header->import_ptr;

            for (uint32_t i = 0; i < import_count; i++) {
                bool known = false;

                for (uint32_t j = 0; j < proposed_unique_helpers; j++) {
                    if (proposed_helpers[j] == imports[i]) {
                        known = true;
                        break;
                    }
                }
                if (known) {
                    continue;
                }
                if (proposed_unique_helpers < HELPER_LIMIT) {
                    proposed_helpers[proposed_unique_helpers++] = imports[i];
                } else {
                    proposed_helper_overflow++;
                }
            }
        }
        if (proposed_unique_helpers > max_unique_helpers) {
            reason = WASM64_SUPERBLOCK_PLAN_UNIQUE_LIMIT;
            break;
        }

        memcpy(helpers, proposed_helpers,
               proposed_unique_helpers * sizeof(helpers[0]));
        unique_helpers = proposed_unique_helpers;
        helper_overflow = proposed_helper_overflow;
        total_imports = proposed_total_imports;
        wasm_bytes = proposed_wasm_bytes;
        missing_instance_count = proposed_missing_count;
        if (has_instance) {
            instantiated_tb_count++;
        }
        if (import_count) {
            import_tb_count++;
        }
        seen[chain_len] = header;
        chain_len++;

        next_tb = header->trace_last_next_tb;
        if (!next_tb) {
            reason = WASM64_SUPERBLOCK_PLAN_NO_NEXT;
            break;
        }
        header = (struct WasmTBHeader *)next_tb;
        if (header->trace_hot_count < min_hits) {
            reason = WASM64_SUPERBLOCK_PLAN_COLD;
            break;
        }
        tb = next_tb;
    }

done:
    wasm64_superblock_plan_js_stats(reason, source, chain_len,
                                    import_tb_count, instantiated_tb_count,
                                    missing_instance_count, total_imports,
                                    unique_helpers, helper_overflow,
                                    wasm_bytes, entry_hits, min_hits,
                                    max_tbs, max_unique_helpers,
                                    max_missing_tbs, max_imports,
                                    max_wasm_bytes);
#else
    (void)entry_tb;
    (void)source;
    (void)entry_hits;
#endif
}

static wasm_tb_func wasm64_superblock_build_probe(void *entry_tb,
                                                  uint32_t source,
                                                  uint32_t entry_hits,
                                                  uint32_t *chain_len_out,
                                                  uint32_t min_chain_len,
                                                  bool lookup_only,
                                                  uint32_t *helper_flags_out)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    enum {
        HELPER_LIMIT = 128,
        SEEN_LIMIT = 16,
    };
    uintptr_t helpers[HELPER_LIMIT];
    struct WasmTBHeader *seen[SEEN_LIMIT];
    void *tb_ptrs[SEEN_LIMIT];
    void *wasm_ptrs[SEEN_LIMIT];
    uint32_t wasm_sizes[SEEN_LIMIT];
    uint64_t guest_pcs[SEEN_LIMIT];
    void *import_ptrs[SEEN_LIMIT];
    uint32_t import_sizes[SEEN_LIMIT];
    void *import_name_ptrs[SEEN_LIMIT];
    uint32_t import_name_sizes[SEEN_LIMIT];
    uint32_t max_tbs;
    uint32_t max_unique_helpers;
    uint32_t max_missing_tbs;
    uint32_t max_imports;
    uint32_t max_wasm_bytes;
    uint32_t store_helper_max_chain_tbs;
    uint32_t min_hits;
    uint32_t chain_len = 0;
    uint32_t missing_instance_count = 0;
    uint32_t total_imports = 0;
    uint32_t unique_helpers = 0;
    uint32_t helper_overflow = 0;
    uint32_t wasm_bytes = 0;
    uint32_t helper_access_flags = 0;
    uint32_t reason = WASM64_SUPERBLOCK_PLAN_MAX_TBS;
    void *tb = entry_tb;
    bool require_mmu;
    bool require_ldq_mmu;
    bool require_store_mmu;
    bool require_stq_mmu;
    bool allow_helpers;
    bool allow_load_mmu_only_helpers;
    bool allow_helper_exec;
    bool allow_store_only_helpers;
    bool store_safe_only;
    bool store_helper_checkpoint;
    bool reject_store_helpers;
    bool split_unknown_missing_helper_after_budget;
    bool block_any_missing_helper_after_unknown_budget;
    bool has_mmu_helper = false;
    bool has_ldq_mmu_helper = false;
    bool has_store_helper = false;
    bool has_stq_mmu_helper = false;
    bool has_non_store_helper = false;

    if (!wasm64_superblock_build_stats_is_enabled()) {
        if (chain_len_out) {
            *chain_len_out = 0;
        }
        if (helper_flags_out) {
            *helper_flags_out = 0;
        }
        return NULL;
    }

    max_tbs = wasm64_superblock_build_configured_max_tbs();
    max_tbs = MIN(max_tbs, wasm64_superblock_plan_configured_max_tbs());
    max_unique_helpers =
        wasm64_superblock_plan_configured_max_unique_helpers();
    max_missing_tbs = wasm64_superblock_plan_configured_max_missing_tbs();
    max_imports = wasm64_superblock_plan_configured_max_imports();
    max_wasm_bytes = wasm64_superblock_plan_configured_max_wasm_bytes();
    store_helper_max_chain_tbs =
        wasm64_superblock_configured_store_helper_max_chain_tbs();
    min_hits = wasm64_trace_configured_min_hits();
    require_mmu = wasm64_superblock_require_mmu_is_enabled();
    require_ldq_mmu = wasm64_superblock_require_ldq_mmu_is_enabled();
    require_store_mmu = wasm64_superblock_require_store_mmu_is_enabled();
    require_stq_mmu = wasm64_superblock_require_stq_mmu_is_enabled();
    store_safe_only = wasm64_superblock_exec_store_safe_only_is_enabled();
    store_helper_checkpoint = wasm64_tcg_store_helper_checkpoint_is_enabled();
    allow_helpers = wasm64_superblock_exec_allow_helpers_is_enabled();
    allow_load_mmu_only_helpers =
        wasm64_superblock_exec_allow_load_mmu_only_helpers_is_enabled();
    allow_helper_exec = !wasm64_superblock_exec_is_enabled() ||
        allow_helpers || store_safe_only || allow_load_mmu_only_helpers;
    allow_store_only_helpers =
        wasm64_superblock_exec_allow_store_only_helpers_is_enabled() ||
        store_safe_only;
    reject_store_helpers =
        wasm64_superblock_exec_reject_store_helpers_is_enabled() ||
        (wasm64_superblock_exec_is_enabled() && allow_helpers &&
         !wasm64_superblock_exec_allow_store_helpers_is_enabled());
    block_any_missing_helper_after_unknown_budget =
        wasm64_superblock_block_any_missing_helper_after_unknown_budget_is_enabled();
    split_unknown_missing_helper_after_budget =
        (source == WASM64_TRACE_SOURCE_UNKNOWN ||
         block_any_missing_helper_after_unknown_budget) &&
        wasm64_superblock_inline_helper_unknown_missing_call_budget_configured() &&
        wasm64_superblock_split_unknown_missing_helper_after_budget_is_enabled() &&
        wasm64_superblock_unknown_missing_budget_exhausted();
    if (max_tbs > SEEN_LIMIT) {
        max_tbs = SEEN_LIMIT;
    }

    while (chain_len < max_tbs) {
        uintptr_t proposed_helpers[HELPER_LIMIT];
        struct WasmTBHeader *header;
        void *next_tb;
        uint32_t import_count;
        uint32_t proposed_unique_helpers;
        uint32_t proposed_helper_overflow;
        uint32_t proposed_missing_count;
        uint32_t proposed_total_imports;
        uint32_t proposed_wasm_bytes;
        bool has_instance;
        bool proposed_has_mmu_helper = has_mmu_helper;
        bool proposed_has_ldq_mmu_helper = has_ldq_mmu_helper;
        bool proposed_has_store_helper = has_store_helper;
        bool proposed_has_stq_mmu_helper = has_stq_mmu_helper;
        bool proposed_has_non_store_helper = has_non_store_helper;
        uint32_t proposed_helper_access_flags = helper_access_flags;

        if (!tb) {
            reason = WASM64_SUPERBLOCK_PLAN_NO_TB;
            break;
        }
        header = (struct WasmTBHeader *)tb;
        for (uint32_t i = 0; i < chain_len; i++) {
            if (seen[i] == header) {
                reason = WASM64_SUPERBLOCK_PLAN_CYCLE;
                goto done;
            }
        }

        import_count = header->import_size > 0 ?
            (uint32_t)header->import_size / 8 : 0;
        proposed_total_imports = total_imports + import_count;
        if ((!allow_helper_exec && proposed_total_imports > 0) ||
            proposed_total_imports > max_imports) {
            reason = WASM64_SUPERBLOCK_PLAN_IMPORT_LIMIT;
            break;
        }
        proposed_wasm_bytes = wasm_bytes;
        if (header->wasm_size > 0) {
            if (proposed_wasm_bytes > UINT32_MAX - header->wasm_size) {
                reason = WASM64_SUPERBLOCK_PLAN_BYTES_LIMIT;
                break;
            }
            proposed_wasm_bytes += header->wasm_size;
        }
        if (proposed_wasm_bytes > max_wasm_bytes) {
            reason = WASM64_SUPERBLOCK_PLAN_BYTES_LIMIT;
            break;
        }

        has_instance = wasm64_trace_tb_has_current_instance(header);
        if (split_unknown_missing_helper_after_budget &&
            !has_instance && import_count > 0) {
            reason = WASM64_SUPERBLOCK_PLAN_UNKNOWN_MISSING_HELPER_SPLIT;
            if (total_imports > 0) {
                chain_len = 0;
            }
            break;
        }
        proposed_missing_count = missing_instance_count + (has_instance ? 0 : 1);
        if (proposed_missing_count > max_missing_tbs) {
            reason = WASM64_SUPERBLOCK_PLAN_MISSING_LIMIT;
            break;
        }

        memcpy(proposed_helpers, helpers,
               unique_helpers * sizeof(proposed_helpers[0]));
        proposed_unique_helpers = unique_helpers;
        proposed_helper_overflow = helper_overflow;
        if (header->import_ptr) {
            uintptr_t *imports = header->import_ptr;

            for (uint32_t i = 0; i < import_count; i++) {
                bool known = false;

                for (uint32_t j = 0; j < proposed_unique_helpers; j++) {
                    if (proposed_helpers[j] == imports[i]) {
                        known = true;
                        break;
                    }
                }
                if (known) {
                    continue;
                }
                if (proposed_unique_helpers < HELPER_LIMIT) {
                    proposed_helpers[proposed_unique_helpers++] = imports[i];
                } else {
                    proposed_helper_overflow++;
                }
            }
        }
        if (proposed_unique_helpers > max_unique_helpers) {
            reason = WASM64_SUPERBLOCK_PLAN_UNIQUE_LIMIT;
            break;
        }

        if (header->import_name_ptr && header->import_name_size > 0) {
            const char **names = header->import_name_ptr;
            uint32_t name_count =
                (uint32_t)header->import_name_size / sizeof(void *);

            for (uint32_t i = 0; i < name_count; i++) {
                const char *name = names[i];
                bool is_load_mmu;
                bool is_store_mmu;

                if (!name) {
                    continue;
                }
                proposed_helper_access_flags |= WASM64_TB_HELPER_ACCESS_ANY;
                is_load_mmu = g_str_has_prefix(name, "helper_ld") &&
                    strstr(name, "_mmu");
                is_store_mmu = g_str_has_prefix(name, "helper_st") &&
                    strstr(name, "_mmu");
                if (is_load_mmu) {
                    proposed_helper_access_flags |=
                        WASM64_TB_HELPER_ACCESS_LOAD_MMU;
                } else if (is_store_mmu) {
                    proposed_helper_access_flags |=
                        WASM64_TB_HELPER_ACCESS_STORE_MMU;
                } else {
                    proposed_helper_access_flags |=
                        WASM64_TB_HELPER_ACCESS_OTHER;
                }
                if (strstr(name, "_mmu")) {
                    proposed_has_mmu_helper = true;
                }
                if (strcmp(name, "helper_ldq_mmu") == 0) {
                    proposed_has_ldq_mmu_helper = true;
                }
                if (is_store_mmu) {
                    proposed_has_store_helper = true;
                } else {
                    proposed_has_non_store_helper = true;
                }
                if (strcmp(name, "helper_stq_mmu") == 0) {
                    proposed_has_stq_mmu_helper = true;
                }
            }
        } else if (import_count > 0) {
            proposed_helper_access_flags |= WASM64_TB_HELPER_ACCESS_ANY;
            proposed_helper_access_flags |= WASM64_TB_HELPER_ACCESS_OTHER;
        }
        if (store_safe_only && proposed_has_non_store_helper &&
            !(allow_load_mmu_only_helpers &&
              wasm64_helper_access_is_load_mmu_only(
                  proposed_helper_access_flags))) {
            reason = WASM64_SUPERBLOCK_PLAN_NON_STORE_HELPER_SPLIT;
            break;
        }
        if (store_safe_only && proposed_has_store_helper &&
            !store_helper_checkpoint) {
            reason = WASM64_SUPERBLOCK_PLAN_STORE_HELPER_NEEDS_CHECKPOINT;
            break;
        }
        if (store_helper_max_chain_tbs > 0 && proposed_has_store_helper &&
            chain_len + 1 > store_helper_max_chain_tbs) {
            reason = WASM64_SUPERBLOCK_PLAN_STORE_HELPER_CHAIN_LIMIT;
            break;
        }
        if (reject_store_helpers && proposed_has_store_helper &&
            (!allow_store_only_helpers || proposed_has_non_store_helper)) {
            reason = WASM64_SUPERBLOCK_PLAN_STORE_HELPER_SPLIT;
            break;
        }

        memcpy(helpers, proposed_helpers,
               proposed_unique_helpers * sizeof(helpers[0]));
        unique_helpers = proposed_unique_helpers;
        helper_overflow = proposed_helper_overflow;
        total_imports = proposed_total_imports;
        wasm_bytes = proposed_wasm_bytes;
        missing_instance_count = proposed_missing_count;
        has_mmu_helper = proposed_has_mmu_helper;
        has_ldq_mmu_helper = proposed_has_ldq_mmu_helper;
        has_store_helper = proposed_has_store_helper;
        has_stq_mmu_helper = proposed_has_stq_mmu_helper;
        has_non_store_helper = proposed_has_non_store_helper;
        helper_access_flags = proposed_helper_access_flags;
        seen[chain_len] = header;
        tb_ptrs[chain_len] = header;
        wasm_ptrs[chain_len] = header->wasm_ptr;
        wasm_sizes[chain_len] = header->wasm_size > 0 ?
            (uint32_t)header->wasm_size : 0;
        guest_pcs[chain_len] = header->guest_pc;
        import_ptrs[chain_len] = header->import_ptr;
        import_sizes[chain_len] = header->import_size > 0 ?
            (uint32_t)header->import_size : 0;
        import_name_ptrs[chain_len] = header->import_name_ptr;
        import_name_sizes[chain_len] = header->import_name_size > 0 ?
            (uint32_t)header->import_name_size : 0;
        chain_len++;

        next_tb = header->trace_last_next_tb;
        if (!next_tb) {
            reason = WASM64_SUPERBLOCK_PLAN_NO_NEXT;
            break;
        }
        header = (struct WasmTBHeader *)next_tb;
        if (header->trace_hot_count < min_hits) {
            reason = WASM64_SUPERBLOCK_PLAN_COLD;
            break;
        }
        tb = next_tb;
    }

done:
    if (chain_len_out) {
        *chain_len_out = chain_len;
    }
    if (helper_flags_out) {
        *helper_flags_out = chain_len ? helper_access_flags : 0;
    }
    if (min_chain_len && chain_len < min_chain_len) {
        return NULL;
    }
    if ((require_mmu && !has_mmu_helper) ||
        (require_ldq_mmu && !has_ldq_mmu_helper) ||
        (require_store_mmu && !has_store_helper) ||
        (require_stq_mmu && !has_stq_mmu_helper)) {
        return NULL;
    }
    if (wasm64_superblock_exec_class_budget_blocked(helper_access_flags,
                                                      chain_len)) {
        return NULL;
    }
    return (wasm_tb_func)wasm64_superblock_build_js(
        reason, source, chain_len, tb_ptrs, wasm_ptrs, wasm_sizes, guest_pcs,
        import_ptrs, import_sizes, import_name_ptrs, import_name_sizes,
        missing_instance_count, total_imports, unique_helpers, wasm_bytes,
        entry_hits, min_hits, lookup_only ? 1 : 0,
        offsetof(struct WasmContext, superblock_run_tbs));
#else
    (void)entry_tb;
    (void)source;
    (void)entry_hits;
    (void)chain_len_out;
    (void)min_chain_len;
    (void)lookup_only;
    (void)helper_flags_out;
    return NULL;
#endif
}

enum {
    WASM64_SUPERBLOCK_EXEC_CALLED = 1,
    WASM64_SUPERBLOCK_EXEC_DISABLED = 2,
    WASM64_SUPERBLOCK_EXEC_NOT_HOT = 3,
    WASM64_SUPERBLOCK_EXEC_NO_FUNC = 4,
    WASM64_SUPERBLOCK_EXEC_CALL_LIMIT = 5,
    WASM64_SUPERBLOCK_EXEC_HOST_EVENT = 6,
    WASM64_SUPERBLOCK_EXEC_TOO_SHORT = 7,
    WASM64_SUPERBLOCK_EXEC_ACTUAL_TB_LIMIT = 8,
    WASM64_SUPERBLOCK_EXEC_HELPER_FREE_ACTUAL_TB_LIMIT = 9,
    WASM64_SUPERBLOCK_EXEC_STORE_MMU_ACTUAL_TB_LIMIT = 10,
    WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT = 11,
    WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_COOLDOWN = 12,
    WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_LIMIT = 13,
};

static uint32_t wasm64_superblock_exec_class_budget_outcome(uint32_t flags,
                                                            uint32_t chain_len)
{
    if (wasm64_superblock_exec_helper_free_store_ratio_blocked(flags,
                                                               chain_len)) {
        wasm64_superblock_exec_note_class_budget_blocked();
        return WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_LIMIT;
    }
    if (wasm64_superblock_exec_helper_free_budget_exhausted(flags) ||
        wasm64_superblock_exec_helper_free_budget_projected_exhausted(
            flags, chain_len)) {
        wasm64_superblock_exec_note_class_budget_blocked();
        return WASM64_SUPERBLOCK_EXEC_HELPER_FREE_ACTUAL_TB_LIMIT;
    }
    if (wasm64_superblock_exec_store_mmu_budget_exhausted(flags) ||
        wasm64_superblock_exec_store_mmu_budget_projected_exhausted(
            flags, chain_len)) {
        wasm64_superblock_exec_note_class_budget_blocked();
        return WASM64_SUPERBLOCK_EXEC_STORE_MMU_ACTUAL_TB_LIMIT;
    }
    return 0;
}

enum {
    WASM64_SUPERBLOCK_BOUNDARY_ENTRY = 1,
    WASM64_SUPERBLOCK_BOUNDARY_EXIT = 2,
};

enum {
    WASM64_PARTIAL_RESUME_ROUTE_SUPERBLOCK = 1,
    WASM64_PARTIAL_RESUME_ROUTE_TRACE_RUNTIME = 2,
    WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE = 2,
    WASM64_PARTIAL_RESUME_ROUTE_RUNTIME_BUDGET = 8,
    WASM64_PARTIAL_RESUME_ROUTE_INSTANTIATE_BUDGET = 9,
};

static bool wasm64_superblock_dispatch(CPUArchState *env, uintptr_t *res_out);

static bool wasm64_superblock_exec_report_sparse(uint32_t *counter)
{
    (*counter)++;
    return *counter <= 8 || ((*counter & 1023u) == 0);
}

static uint32_t wasm64_tcg_resume_state_flags(void *next_tb, void *called_tb,
                                              uintptr_t res, bool do_init)
{
    uint32_t state_flags = 0;

    if (!next_tb) {
        state_flags |= 1;
    } else if (next_tb == called_tb) {
        state_flags |= 2;
    } else {
        state_flags |= 4;
    }
    if (res == WASM64_TB_RESUME_CURRENT) {
        state_flags |= 8;
    }
    if (do_init) {
        state_flags |= 16;
    }
    return state_flags;
}

static uint32_t wasm64_tb_helper_access_flags(void *tb_ptr)
{
    struct WasmTBHeader *header = tb_ptr;
    uint32_t flags = 0;

    if (!header) {
        return 0;
    }
    if (header->import_name_ptr && header->import_name_size > 0) {
        const char **names = header->import_name_ptr;
        uint32_t name_count =
            (uint32_t)header->import_name_size / sizeof(void *);

        for (uint32_t i = 0; i < name_count; i++) {
            const char *name = names[i];
            bool is_load_mmu;
            bool is_store_mmu;

            if (!name) {
                continue;
            }
            flags |= WASM64_TB_HELPER_ACCESS_ANY;
            is_load_mmu = g_str_has_prefix(name, "helper_ld") &&
                strstr(name, "_mmu");
            is_store_mmu = g_str_has_prefix(name, "helper_st") &&
                strstr(name, "_mmu");
            if (is_load_mmu) {
                flags |= WASM64_TB_HELPER_ACCESS_LOAD_MMU;
            } else if (is_store_mmu) {
                flags |= WASM64_TB_HELPER_ACCESS_STORE_MMU;
            } else {
                flags |= WASM64_TB_HELPER_ACCESS_OTHER;
            }
        }
    } else if (header->import_size > 0) {
        flags |= WASM64_TB_HELPER_ACCESS_ANY;
        flags |= WASM64_TB_HELPER_ACCESS_OTHER;
    }
    return flags;
}

static void wasm64_tb_helper_import_summary(void *tb_ptr,
                                            uint32_t *load_count,
                                            uint32_t *store_count,
                                            uint32_t *other_count,
                                            uint32_t *first_kind,
                                            uint32_t *last_kind);

static void wasm64_report_same_tb_loop(void *tb_ptr, uint32_t count,
                                       uint32_t route)
{
    struct WasmTBHeader *header = tb_ptr;
    uint64_t guest_pc = header ? header->guest_pc : 0;
    uint32_t helper_flags = wasm64_tb_helper_access_flags(tb_ptr);
    uint64_t trace_last_next_pc = 0;
    uint32_t load_imports = 0;
    uint32_t store_imports = 0;
    uint32_t other_imports = 0;
    uint32_t first_import_kind = 0;
    uint32_t last_import_kind = 0;

    if (header && header->trace_last_next_tb) {
        trace_last_next_pc =
            ((struct WasmTBHeader *)header->trace_last_next_tb)->guest_pc;
    }
    wasm64_tb_helper_import_summary(
        tb_ptr, &load_imports, &store_imports, &other_imports,
        &first_import_kind, &last_import_kind);

    wasm64_same_tb_loop_js_stats(
        tb_ptr, count, route, guest_pc, helper_flags);
    if (wasm64_selected_pc_loop_stats_is_enabled()) {
        wasm64_selected_pc_loop_js_stats(
            count, route, guest_pc, helper_flags, tb_ptr,
            header ? header->flags : 0,
            header ? get_counter_local(tb_ptr) : -1,
            header ? (uint32_t)header->wasm_size : 0,
            header ? (uint32_t)header->import_size : 0,
            header ? header->import_name_ptr : NULL,
            header ? (uint32_t)header->import_name_size : 0,
            header ? header->trace_exec_count : 0,
            header ? header->trace_direct_goto_count : 0,
            header ? header->trace_hot_count : 0,
            trace_last_next_pc,
            header ? header->superblock_chain_len : 0,
            header ? header->superblock_helper_access_flags : 0,
            header ? header->superblock_entry_call_count : 0,
            load_imports, store_imports, other_imports,
            first_import_kind, last_import_kind);
    }
}

enum {
    WASM64_TB_HELPER_IMPORT_KIND_NONE = 0,
    WASM64_TB_HELPER_IMPORT_KIND_LOAD_MMU = 1,
    WASM64_TB_HELPER_IMPORT_KIND_STORE_MMU = 2,
    WASM64_TB_HELPER_IMPORT_KIND_OTHER = 3,
};

static uint32_t wasm64_tb_helper_import_kind(const char *name)
{
    if (!name) {
        return WASM64_TB_HELPER_IMPORT_KIND_OTHER;
    }
    if (g_str_has_prefix(name, "helper_ld") && strstr(name, "_mmu")) {
        return WASM64_TB_HELPER_IMPORT_KIND_LOAD_MMU;
    }
    if (g_str_has_prefix(name, "helper_st") && strstr(name, "_mmu")) {
        return WASM64_TB_HELPER_IMPORT_KIND_STORE_MMU;
    }
    return WASM64_TB_HELPER_IMPORT_KIND_OTHER;
}

static void wasm64_tb_helper_import_summary(void *tb_ptr,
                                            uint32_t *load_count,
                                            uint32_t *store_count,
                                            uint32_t *other_count,
                                            uint32_t *first_kind,
                                            uint32_t *last_kind)
{
    struct WasmTBHeader *header = tb_ptr;

    *load_count = 0;
    *store_count = 0;
    *other_count = 0;
    *first_kind = WASM64_TB_HELPER_IMPORT_KIND_NONE;
    *last_kind = WASM64_TB_HELPER_IMPORT_KIND_NONE;
    if (!header) {
        return;
    }
    if (header->import_name_ptr && header->import_name_size > 0) {
        const char **names = header->import_name_ptr;
        uint32_t name_count =
            (uint32_t)header->import_name_size / sizeof(void *);

        for (uint32_t i = 0; i < name_count; i++) {
            uint32_t kind = wasm64_tb_helper_import_kind(names[i]);

            if (*first_kind == WASM64_TB_HELPER_IMPORT_KIND_NONE) {
                *first_kind = kind;
            }
            *last_kind = kind;
            if (kind == WASM64_TB_HELPER_IMPORT_KIND_LOAD_MMU) {
                (*load_count)++;
            } else if (kind == WASM64_TB_HELPER_IMPORT_KIND_STORE_MMU) {
                (*store_count)++;
            } else {
                (*other_count)++;
            }
        }
    } else if (header->import_size > 0) {
        *other_count = (uint32_t)header->import_size / sizeof(void *);
        if (*other_count) {
            *first_kind = WASM64_TB_HELPER_IMPORT_KIND_OTHER;
            *last_kind = WASM64_TB_HELPER_IMPORT_KIND_OTHER;
        }
    }
}

static bool wasm64_post873_tb_exit_edge_trace_interesting_pc(uint64_t pc)
{
    return pc == 0x7df4495b10ebULL ||
           pc == 0x7df4495b1120ULL ||
           pc == 0x7df4495b11baULL ||
           pc == 0x7df4495b11ddULL ||
           pc == 0x7df4495b1210ULL ||
           pc == 0xfffff80030dd19c0ULL ||
           pc == 0xfffff8002e2dc455ULL;
}

static void wasm64_post873_tb_exit_edge_trace_sample(
    CPUArchState *env, void *called_tb_ptr, void *to_tb, void *func_ptr,
    uint32_t route, uint32_t route_flags, uintptr_t res,
    uint32_t same_tb_loop_count, uint32_t same_tb_loop_budget)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
    struct WasmTBHeader *from_header = called_tb_ptr;
    struct WasmTBHeader *to_header = to_tb;
    void *expected_next_tb = NULL;
    uint64_t entry_pc = 0;
    uint64_t to_pc = 0;
    uint64_t expected_next_pc = 0;
    uint64_t final_pc = 0;

    if (!env || !from_header ||
        !wasm64_post873_tb_exit_edge_trace_is_enabled()) {
        return;
    }

    entry_pc = from_header->guest_pc;
    if (to_header) {
        to_pc = to_header->guest_pc;
    }
    expected_next_tb = from_header->trace_last_next_tb;
    if (expected_next_tb) {
        expected_next_pc =
            ((struct WasmTBHeader *)expected_next_tb)->guest_pc;
    }
    final_pc = wasm64_i386_pc64(env);

    if (!wasm64_post873_tb_exit_edge_trace_interesting_pc(entry_pc) &&
        !wasm64_post873_tb_exit_edge_trace_interesting_pc(to_pc) &&
        !wasm64_post873_tb_exit_edge_trace_interesting_pc(expected_next_pc) &&
        !wasm64_post873_tb_exit_edge_trace_interesting_pc(final_pc)) {
        return;
    }

    wasm64_post873_tb_exit_edge_js_stats(
        route, route_flags, called_tb_ptr, to_tb, expected_next_tb, func_ptr,
        (uint32_t)res, same_tb_loop_count, same_tb_loop_budget,
        wasm64_tb_helper_access_flags(called_tb_ptr),
        wasm64_tb_helper_access_flags(to_tb),
        from_header ? get_counter_local(called_tb_ptr) : -1,
        to_header ? get_counter_local(to_tb) : -1,
        from_header ? (uint32_t)from_header->wasm_size : 0,
        to_header ? (uint32_t)to_header->wasm_size : 0,
        entry_pc, to_pc, expected_next_pc, final_pc);
#else
    (void)env;
    (void)called_tb_ptr;
    (void)to_tb;
    (void)func_ptr;
    (void)route;
    (void)route_flags;
    (void)res;
    (void)same_tb_loop_count;
    (void)same_tb_loop_budget;
#endif
}

static bool wasm64_trace_runtime_should_enter_outer(void *tb_ptr)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    if (!wasm64_trace_runtime_is_enabled() ||
        !wasm64_trace_runtime_post_input_allowed() ||
        !wasm64_trace_tb_is_hot((struct WasmTBHeader *)tb_ptr)) {
        return false;
    }
    return wasm64_trace_tb_has_current_instance(tb_ptr) ||
           wasm64_trace_compile_missing_is_enabled();
#else
    (void)tb_ptr;
    return false;
#endif
}

/*
 * inc_counter increments the execution counter in the specified TB.
 * If the counter reaches the limit, it returns true otherwise returns false.
 */
static inline bool inc_counter(void *tb_ptr)
{
    int32_t counter = get_counter_local(tb_ptr);
    int32_t limit = get_instantiate_num();

    if ((counter >= 0) && (counter < limit)) {
        set_counter_local(tb_ptr, counter + 1);
    } else {
        return true; /* enter to wasm TB */
    }
    return false;
}

static inline bool wasm64_tb_requires_wasm(void *tb_ptr)
{
    struct WasmTBHeader *header = tb_ptr;
    static int initialized;
    static bool force_helper_wasm;

    if (!initialized) {
        const char *env = getenv("QEMU_WASM64_FORCE_HELPER_WASM");
        int32_t js_value = wasm64_get_js_int_env(
            "QEMU_WASM64_FORCE_HELPER_WASM");

        initialized = 1;
        if (js_value >= 0) {
            force_helper_wasm = js_value != 0;
        } else if (env && *env) {
            force_helper_wasm =
                !g_regex_match_simple("^(0|false|off|no)$", env,
                                      G_REGEX_CASELESS, 0);
        }
    }

    return force_helper_wasm && (header->flags & WASM_TB_FLAG_HAS_CALL);
}

enum {
    WASM64_LATE_ROUTE_FORCE_TCI = 1,
    WASM64_LATE_ROUTE_WASM_INSTANCE = 2,
    WASM64_LATE_ROUTE_TCI_COUNTER = 3,
    WASM64_LATE_ROUTE_TCI_GC = 4,
    WASM64_LATE_ROUTE_INSTANTIATE_WASM = 5,
    WASM64_LATE_ROUTE_SUPERBLOCK = 6,
    WASM64_LATE_ROUTE_TRACE_RUNTIME = 7,
    WASM64_LATE_ROUTE_TCI_INNER_FORCE = 8,
    WASM64_LATE_ROUTE_TCI_INNER_COUNTER = 9,
    WASM64_LATE_ROUTE_TCI_INNER_WASM_EXIT = 10,
    WASM64_LATE_ROUTE_TCI_INNER_TRACE_EXIT = 11,
};

static uint32_t wasm64_late_route_cstats_helper_class(uint32_t helper_flags)
{
    bool has_load = (helper_flags & 2) != 0;
    bool has_store = (helper_flags & 4) != 0;
    bool has_other = (helper_flags & 8) != 0;

    if (!helper_flags) {
        return 0;
    }
    if (has_load && !has_store && !has_other) {
        return 1;
    }
    if (has_store && !has_load && !has_other) {
        return 2;
    }
    if ((has_load || has_store) && !has_other) {
        return 3;
    }
    return 4;
}

static uint32_t wasm64_late_route_cstats_counter_bucket(int32_t counter)
{
    if (counter < 0) {
        return 0;
    }
    if (counter < 16) {
        return 1;
    }
    if (counter < 64) {
        return 2;
    }
    if (counter < 256) {
        return 3;
    }
    return 4;
}

static void wasm64_late_route_top_tb_flush(void)
{
    uint32_t route = wasm64_late_route_top_tb_configured_route();

    if (!wasm64_late_route_top_tb_pending_records) {
        return;
    }
    wasm64_late_route_top_tb_flushes++;
    for (uint32_t i = 0; i < WASM64_LATE_ROUTE_TOP_TB_CAPACITY; i++) {
        Wasm64LateRouteTopTBEntry *entry =
            &wasm64_late_route_top_tb_entries[i];
        struct WasmTBHeader *header = entry->tb_ptr;

        if (!entry->count) {
            continue;
        }
        wasm64_late_route_top_tb_js_stats(
            entry->tb_ptr, entry->guest_pc, entry->count, route,
            entry->helper_class,
            entry->helper_flags, entry->counter, entry->requires_wasm,
            entry->load_count, entry->store_count, entry->other_count,
            entry->first_kind, entry->last_kind,
            wasm64_late_route_cstats_active_records,
            wasm64_late_route_top_tb_records,
            wasm64_late_route_top_tb_flushes,
            WASM64_LATE_ROUTE_TOP_TB_CAPACITY,
            header ? header->import_name_ptr : NULL,
            header ? (uint32_t)header->import_name_size : 0,
            header && header->wasm_size > 0 ? (uint32_t)header->wasm_size : 0,
            header ? header->qemu_ld_count : 0,
            header ? header->qemu_st_count : 0,
            header ? header->qemu_ld_size_mask : 0,
            header ? header->qemu_st_size_mask : 0,
            header ? header->qemu_ldst_sig : NULL,
            header ? header->qemu_ldst_sig_len : 0,
            header ? header->qemu_ldst_sig_truncated : 0);
    }
    memset(wasm64_late_route_top_tb_entries, 0,
           sizeof(wasm64_late_route_top_tb_entries));
    wasm64_late_route_top_tb_pending_records = 0;
}

static inline void wasm64_late_route_top_tb_record(void *tb_ptr,
                                                   uint32_t route,
                                                   uint32_t helper_flags,
                                                   uint32_t helper_class,
                                                   int32_t counter)
{
    struct WasmTBHeader *header = tb_ptr;
    uint32_t min_active_records;
    uint32_t flush_interval;
    int32_t configured_helper_class;
    bool requires_wasm;
    uint32_t empty_index = WASM64_LATE_ROUTE_TOP_TB_CAPACITY;

    if (!wasm64_late_route_top_tb_is_enabled() || !tb_ptr) {
        return;
    }
    if (route != wasm64_late_route_top_tb_configured_route()) {
        return;
    }
    min_active_records =
        wasm64_late_route_top_tb_configured_min_active_records();
    if (wasm64_late_route_cstats_active_records < min_active_records) {
        return;
    }
    configured_helper_class =
        wasm64_late_route_top_tb_configured_helper_class();
    if (configured_helper_class >= 0 &&
        helper_class != (uint32_t)configured_helper_class) {
        return;
    }
    requires_wasm = wasm64_tb_requires_wasm(tb_ptr);
    if (wasm64_late_route_top_tb_configured_requires_wasm() &&
        !requires_wasm) {
        return;
    }

    wasm64_late_route_top_tb_records++;
    wasm64_late_route_top_tb_pending_records++;
    for (uint32_t i = 0; i < WASM64_LATE_ROUTE_TOP_TB_CAPACITY; i++) {
        Wasm64LateRouteTopTBEntry *entry =
            &wasm64_late_route_top_tb_entries[i];

        if (entry->tb_ptr == tb_ptr) {
            if (entry->count < UINT32_MAX) {
                entry->count++;
            }
            entry->counter = counter;
            goto maybe_flush;
        }
        if (!entry->count && empty_index == WASM64_LATE_ROUTE_TOP_TB_CAPACITY) {
            empty_index = i;
        }
    }
    if (empty_index < WASM64_LATE_ROUTE_TOP_TB_CAPACITY) {
        Wasm64LateRouteTopTBEntry *entry =
            &wasm64_late_route_top_tb_entries[empty_index];

        entry->tb_ptr = tb_ptr;
        entry->guest_pc = header ? header->guest_pc : 0;
        entry->count = 1;
        entry->helper_class = helper_class;
        entry->helper_flags = helper_flags;
        entry->counter = counter;
        entry->requires_wasm = requires_wasm ? 1 : 0;
        wasm64_tb_helper_import_summary(
            tb_ptr, &entry->load_count, &entry->store_count,
            &entry->other_count, &entry->first_kind, &entry->last_kind);
    } else {
        for (uint32_t i = 0; i < WASM64_LATE_ROUTE_TOP_TB_CAPACITY; i++) {
            Wasm64LateRouteTopTBEntry *entry =
                &wasm64_late_route_top_tb_entries[i];

            if (entry->count > 0) {
                entry->count--;
            }
        }
    }

maybe_flush:
    flush_interval = wasm64_late_route_top_tb_configured_flush_interval();
    if (flush_interval > 0 &&
        wasm64_late_route_top_tb_pending_records >= flush_interval) {
        wasm64_late_route_top_tb_flush();
    }
}

static void wasm64_late_route_cstats_flush(void)
{
    uint32_t flush_interval =
        wasm64_late_route_cstats_configured_flush_interval();

    if (!wasm64_late_route_cstats_pending_records) {
        return;
    }
    wasm64_late_route_top_tb_flush();
    wasm64_late_route_cstats_pending.version = 1;
    wasm64_late_route_cstats_flushes++;
    wasm64_late_route_cstats_js_flush(
        wasm64_late_route_cstats_observed,
        wasm64_late_route_cstats_active_records,
        wasm64_late_route_cstats_flushes, flush_interval,
        &wasm64_late_route_cstats_pending);
    memset(&wasm64_late_route_cstats_pending, 0,
           sizeof(wasm64_late_route_cstats_pending));
    wasm64_late_route_cstats_pending_records = 0;
}

static inline void wasm64_late_route_cstats_record(void *tb_ptr,
                                                   uint32_t route)
{
    struct WasmInstanceInfo *info;
    uint32_t check_interval;
    uint32_t flush_interval;
    uint32_t helper_flags;
    uint32_t helper_class;
    uint32_t counter_bucket;
    uint32_t instance_index;
    int32_t counter;

    if (!wasm64_late_route_cstats_is_enabled()) {
        return;
    }

    wasm64_late_route_cstats_observed++;
    check_interval = wasm64_late_route_cstats_configured_check_interval();
    if (wasm64_late_route_cstats_observed == 1 ||
        (check_interval > 0 &&
         (wasm64_late_route_cstats_observed % check_interval) == 0)) {
        int active = wasm64_late_route_cstats_js_active(
            wasm64_late_route_cstats_observed);

        if (!active && wasm64_late_route_cstats_pending_records) {
            wasm64_late_route_cstats_flush();
        }
        wasm64_late_route_cstats_active_cached = active;
    }
    if (!wasm64_late_route_cstats_active_cached) {
        return;
    }

    if (route >= WASM64_LATE_ROUTE_CSTATS_ROUTE_COUNT) {
        route = 0;
    }
    helper_flags = tb_ptr ? wasm64_tb_helper_access_flags(tb_ptr) : 0;
    helper_class = wasm64_late_route_cstats_helper_class(helper_flags);
    counter = tb_ptr ? get_counter_local(tb_ptr) : -1;
    counter_bucket = wasm64_late_route_cstats_counter_bucket(counter);
    info = tb_ptr ? get_info_local(tb_ptr) : NULL;
    instance_index = info && info->tb_ptr == tb_ptr ? 1 : 0;

    if (wasm64_late_route_cstats_pending.by_route[route] < UINT32_MAX) {
        wasm64_late_route_cstats_pending.by_route[route]++;
    }
    if (wasm64_late_route_cstats_pending.by_route_helper[
            route * WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT +
            helper_class] < UINT32_MAX) {
        wasm64_late_route_cstats_pending.by_route_helper[
            route * WASM64_LATE_ROUTE_CSTATS_HELPER_CLASS_COUNT +
            helper_class]++;
    }
    if (wasm64_late_route_cstats_pending.by_has_instance[instance_index] <
        UINT32_MAX) {
        wasm64_late_route_cstats_pending.by_has_instance[instance_index]++;
    }
    if (wasm64_late_route_cstats_pending.by_counter_bucket[counter_bucket] <
        UINT32_MAX) {
        wasm64_late_route_cstats_pending.by_counter_bucket[counter_bucket]++;
    }
    wasm64_late_route_cstats_pending_records++;
    wasm64_late_route_cstats_active_records++;
    wasm64_late_route_top_tb_record(
        tb_ptr, route, helper_flags, helper_class, counter);
    flush_interval = wasm64_late_route_cstats_configured_flush_interval();
    if (flush_interval > 0 &&
        wasm64_late_route_cstats_pending_records >= flush_interval) {
        wasm64_late_route_cstats_flush();
    }
}

static inline bool wasm64_late_route_control_should_exit(void *tb_ptr,
                                                         uint32_t route)
{
    uint32_t min_active_records;
    uint32_t exit_interval;
    uint32_t helper_flags;
    uint32_t helper_class;
    int32_t configured_helper_class;

    if (!wasm64_late_route_control_is_enabled()) {
        return false;
    }
    if (!wasm64_late_route_cstats_active_cached) {
        return false;
    }
    if (route != WASM64_LATE_ROUTE_WASM_INSTANCE) {
        return false;
    }
    min_active_records =
        wasm64_late_route_control_configured_min_active_records();
    if (wasm64_late_route_cstats_active_records < min_active_records) {
        return false;
    }
    helper_flags = tb_ptr ? wasm64_tb_helper_access_flags(tb_ptr) : 0;
    helper_class = wasm64_late_route_cstats_helper_class(helper_flags);
    configured_helper_class =
        wasm64_late_route_control_configured_helper_class();
    if (configured_helper_class >= 0 &&
        helper_class != (uint32_t)configured_helper_class) {
        return false;
    }
    exit_interval = wasm64_late_route_control_configured_exit_interval();
    if (!exit_interval) {
        return false;
    }
    wasm64_late_route_control_seen++;
    if (wasm64_late_route_control_seen < exit_interval) {
        return false;
    }
    wasm64_late_route_control_seen = 0;
    wasm64_late_route_control_exits++;
    wasm64_late_route_cstats_flush();
    wasm64_late_route_control_js_stats(
        route, helper_class, wasm64_late_route_cstats_active_records,
        wasm64_late_route_control_exits, min_active_records, exit_interval);
    return true;
}

static inline bool wasm64_late_route_force_tci_should_force(void *tb_ptr,
                                                            uint32_t route)
{
    uint32_t min_active_records;
    uint32_t helper_flags;
    uint32_t helper_class;
    int32_t configured_helper_class;

    if (!wasm64_late_route_force_tci_is_enabled()) {
        return false;
    }
    if (!wasm64_late_route_cstats_active_cached) {
        return false;
    }
    if (route != WASM64_LATE_ROUTE_WASM_INSTANCE || !tb_ptr) {
        return false;
    }
    if (wasm64_tb_requires_wasm(tb_ptr)) {
        return false;
    }
    min_active_records =
        wasm64_late_route_force_tci_configured_min_active_records();
    if (wasm64_late_route_cstats_active_records < min_active_records) {
        return false;
    }
    helper_flags = wasm64_tb_helper_access_flags(tb_ptr);
    helper_class = wasm64_late_route_cstats_helper_class(helper_flags);
    configured_helper_class =
        wasm64_late_route_force_tci_configured_helper_class();
    if (configured_helper_class >= 0 &&
        helper_class != (uint32_t)configured_helper_class) {
        return false;
    }
    return true;
}

static inline void wasm64_late_route_bucket_record(void *tb_ptr,
                                                   uint32_t route)
{
    struct WasmTBHeader *header;
    struct WasmInstanceInfo *info;
    uint32_t stride;

    wasm64_late_route_cstats_record(tb_ptr, route);
    if (!wasm64_late_route_buckets_is_enabled()) {
        return;
    }
    stride = wasm64_late_route_buckets_configured_stride();
    wasm64_late_route_buckets_observed++;
    if (stride > 1 &&
        (wasm64_late_route_buckets_observed % stride) != 0) {
        return;
    }
    header = tb_ptr;
    info = tb_ptr ? get_info_local(tb_ptr) : NULL;
    wasm64_late_route_bucket_js_stats(
        tb_ptr, header ? header->guest_pc : 0, route,
        header ? header->flags : 0, wasm64_tb_helper_access_flags(tb_ptr),
        tb_ptr ? get_counter_local(tb_ptr) : -1,
        info && info->tb_ptr == tb_ptr ? 1 : 0,
        wasm64_late_route_buckets_observed, stride);
}

static __thread struct WasmContext ctx = {
    .tb_ptr = 0,
    .stack = NULL,
    .do_init = 1,
    .buf128 = NULL,
};

static bool wasm64_superblock_dispatch(CPUArchState *env, uintptr_t *res_out)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    static __thread uint32_t calls;
    static __thread uint32_t not_hot_reports;
    static __thread uint32_t no_func_reports;
    static __thread uint32_t too_short_reports;
    static __thread uint32_t skipped_after_helper_chain_reports;
    static __thread uint32_t disabled_after_helper_chain_reports;
    static __thread uint32_t disabled_after_store_reports;
    static __thread uint32_t disabled_after_class_budgets_reports;
    static __thread uint32_t disabled_after_unknown_missing_budget_reports;
    static __thread uint32_t disabled_after_user_load_mmu_budget_reports;
    static __thread uint32_t entry_pc_call_limit_reports;
    static __thread uint32_t entry_pc_call_limit_cooldown_reports;
    static __thread uint32_t entry_pc_filter_reports;
    static __thread uint32_t boundary_epoch_sample_counter;
    static __thread bool call_limit_reported;
    static __thread bool actual_tb_limit_reported;
    static __thread bool helper_free_actual_tb_limit_reported;
    static __thread bool helper_free_store_ratio_limit_reported;
    static __thread bool store_mmu_actual_tb_limit_reported;
    struct WasmTBHeader *entry_header;
    uint32_t max_calls;
    uint32_t max_actual_tbs;
    uint32_t max_helper_free_actual_tbs;
    uint32_t max_store_mmu_actual_tbs;
    uint32_t user_load_mmu_only_call_limit;
    uint32_t entry_pc_call_limit_cooldown_hits;
    uint32_t protected_min_hits;
    uint32_t entry_protected_min_hits;
    uint32_t entry_pc_call_limit_effective_limit;
    int entry_pc_call_limit_index = -1;
    int post_input_pre_interrupt_entry_pc_call_limit_index = -1;
    uint64_t require_entry_pc;
    uint64_t require_next_pc;
    uint64_t cold_entry_pc;
    uint64_t load_mmu_only_entry_pc;
    uint32_t min_exec_tbs;
    uint32_t min_hits;
    uint32_t chain_len = 0;
    wasm_tb_func tb_func;
    uintptr_t res;
    void *from_tb;
    uint32_t actual_tbs;
    uint32_t helper_access_flags = 0;
    bool cache_only;
    bool use_header_cache;
    bool cold_entry_pc_allowed;
    bool boundary_epoch_stats;
    bool boundary_epoch_sample = false;
    bool post_input_pre_interrupt_entry_pc_limit_active = false;

    if (!wasm64_superblock_exec_is_enabled()) {
        return false;
    }
    if (!ctx.tb_ptr) {
        return false;
    }
    if (wasm64_superblock_exec_post_input_block_active()) {
        return false;
    }
    if (wasm64_superblock_exec_pre_progress_disabled) {
        return false;
    }
    max_calls = wasm64_superblock_exec_configured_max_calls();
    max_actual_tbs = wasm64_superblock_exec_configured_max_actual_tbs();
    max_helper_free_actual_tbs =
        wasm64_superblock_exec_configured_max_helper_free_actual_tbs();
    max_store_mmu_actual_tbs =
        wasm64_superblock_exec_configured_max_store_mmu_actual_tbs();
    if (wasm64_superblock_exec_post_input_pre_interrupt_actual_tbs_exhausted()) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_class_budgets_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                ctx.tb_ptr, NULL, 0, 0);
        }
        return false;
    }
    user_load_mmu_only_call_limit =
        wasm64_superblock_exec_user_load_mmu_only_call_limit_configured();
    entry_pc_call_limit_cooldown_hits =
        wasm64_superblock_exec_entry_pc_call_limit_cooldown_hits_configured();
    protected_min_hits =
        wasm64_superblock_exec_protected_min_hits_configured();
    require_entry_pc =
        wasm64_superblock_exec_require_entry_pc_configured();
    require_next_pc =
        wasm64_superblock_exec_require_next_pc_configured();
    cold_entry_pc =
        wasm64_superblock_exec_cold_entry_pc_configured();
    load_mmu_only_entry_pc =
        wasm64_superblock_exec_load_mmu_only_entry_pc_configured();
    min_exec_tbs = wasm64_superblock_exec_configured_min_tbs();
    cache_only = wasm64_superblock_exec_cache_only_is_enabled();
    use_header_cache = wasm64_superblock_exec_use_header_cache_is_enabled();
    boundary_epoch_stats =
        wasm64_superblock_boundary_epoch_stats_is_enabled();
    if (boundary_epoch_stats) {
        uint32_t interval =
            wasm64_superblock_boundary_epoch_configured_sample_interval();

        boundary_epoch_sample_counter++;
        if (boundary_epoch_sample_counter >= interval) {
            boundary_epoch_sample_counter = 0;
            boundary_epoch_sample = true;
        }
    }
    if (wasm64_superblock_skip_after_helper_chain_is_enabled() &&
        wasm64_superblock_helper_chain_skip_consume()) {
        if (wasm64_superblock_exec_report_sparse(
                &skipped_after_helper_chain_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    if (wasm64_superblock_disable_after_helper_chain_is_enabled() &&
        wasm64_superblock_helper_chain_disable_triggered()) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_helper_chain_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    if (wasm64_superblock_disable_after_store_helper_is_enabled() &&
        wasm64_superblock_store_helper_disable_triggered()) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_store_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    if (calls >= max_calls) {
        if (!call_limit_reported) {
            call_limit_reported = true;
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_CALL_LIMIT, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    if (max_actual_tbs &&
        wasm64_superblock_exec_actual_tbs_total >= max_actual_tbs) {
        if (!actual_tb_limit_reported) {
            actual_tb_limit_reported = true;
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_ACTUAL_TB_LIMIT, calls,
                max_calls, NULL, NULL, 0, 0);
        }
        return false;
    }
    if (tcg_host_event_pending()) {
        wasm64_superblock_exec_js_stats(
            0, 0, WASM64_SUPERBLOCK_EXEC_HOST_EVENT, calls, max_calls,
            NULL, NULL, 0, 0);
        return false;
    }

    if (wasm64_superblock_disable_after_class_budgets_is_enabled() &&
        wasm64_superblock_configured_class_budgets_exhausted()) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_class_budgets_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }

    entry_header = (struct WasmTBHeader *)ctx.tb_ptr;
    min_hits = wasm64_trace_configured_min_hits();
    entry_protected_min_hits =
        wasm64_superblock_exec_entry_pc_protected_min_hits(
            entry_header->guest_pc, protected_min_hits);
    if (entry_protected_min_hits && entry_protected_min_hits < min_hits) {
        min_hits = entry_protected_min_hits;
    }
    if (entry_pc_call_limit_cooldown_hits &&
        entry_header->superblock_entry_limit_until_hot_count >
        entry_header->trace_hot_count) {
        if (wasm64_superblock_exec_report_sparse(
                &entry_pc_call_limit_cooldown_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT_COOLDOWN,
                calls, max_calls, NULL, NULL, 0, 0);
        }
        return false;
    }
    if ((require_entry_pc && entry_header->guest_pc != require_entry_pc) ||
        (require_next_pc &&
         (!entry_header->trace_last_next_tb ||
          ((struct WasmTBHeader *)entry_header->trace_last_next_tb)->guest_pc !=
          require_next_pc))) {
        if (wasm64_superblock_exec_report_sparse(&entry_pc_filter_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    cold_entry_pc_allowed =
        !require_next_pc &&
        ((wasm64_superblock_exec_allow_cold_entry_pc_is_enabled() &&
          require_entry_pc && entry_header->guest_pc == require_entry_pc) ||
         (cold_entry_pc && entry_header->guest_pc == cold_entry_pc));
    if ((!entry_header->trace_last_next_tb ||
         entry_header->trace_hot_count < min_hits) &&
        !cold_entry_pc_allowed) {
        if (wasm64_superblock_exec_report_sparse(&not_hot_reports)) {
            wasm64_superblock_exec_js_stats(
                0, 0, WASM64_SUPERBLOCK_EXEC_NOT_HOT, calls, max_calls,
                NULL, NULL, 0, 0);
        }
        return false;
    }
    post_input_pre_interrupt_entry_pc_limit_active =
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits_active();
    if (post_input_pre_interrupt_entry_pc_limit_active) {
        post_input_pre_interrupt_entry_pc_call_limit_index =
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_index(
                entry_header->guest_pc);
        if (post_input_pre_interrupt_entry_pc_call_limit_index >= 0 &&
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls[
                post_input_pre_interrupt_entry_pc_call_limit_index] >=
            wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                post_input_pre_interrupt_entry_pc_call_limit_index].limit) {
            if (wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips[
                    post_input_pre_interrupt_entry_pc_call_limit_index] <
                UINT32_MAX) {
                wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips[
                    post_input_pre_interrupt_entry_pc_call_limit_index]++;
            }
            if (wasm64_superblock_exec_report_sparse(
                    &entry_pc_call_limit_reports)) {
                wasm64_superblock_entry_pc_call_limit_js_stats(
                    entry_header->guest_pc,
                    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                        post_input_pre_interrupt_entry_pc_call_limit_index].low,
                    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                        post_input_pre_interrupt_entry_pc_call_limit_index].high,
                    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limits[
                        post_input_pre_interrupt_entry_pc_call_limit_index].limit,
                    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls[
                        post_input_pre_interrupt_entry_pc_call_limit_index],
                    wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_skips[
                        post_input_pre_interrupt_entry_pc_call_limit_index],
                    0, 4,
                    wasm64_superblock_exec_pre_progress_seen ? 1 : 0,
                    wasm64_superblock_exec_pre_progress_disabled ? 1 : 0,
                    wasm64_superblock_exec_pre_progress_calls,
                    wasm64_superblock_exec_pre_progress_actual_tbs,
                    wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs,
                    0);
                wasm64_superblock_exec_js_stats(
                    0, 0, WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT, calls,
                    max_calls, ctx.tb_ptr, NULL, 0, 0);
            }
            return false;
        }
    }

    if (cache_only ||
        (use_header_cache && entry_header->superblock_func &&
         entry_header->superblock_chain_len >= min_exec_tbs)) {
        chain_len = entry_header->superblock_chain_len;
        tb_func = entry_header->superblock_func;
        helper_access_flags = entry_header->superblock_helper_access_flags;
    } else {
        tb_func = wasm64_superblock_build_probe(
            ctx.tb_ptr, 0, entry_header->trace_hot_count, &chain_len,
            min_exec_tbs, false, &helper_access_flags);
        if (tb_func) {
            entry_header->superblock_func = tb_func;
            entry_header->superblock_chain_len = chain_len;
            entry_header->superblock_helper_access_flags =
                helper_access_flags;
            wasm64_superblock_negative_cache_clear(entry_header);
        } else {
            wasm64_superblock_negative_cache_note(
                entry_header, entry_header->trace_hot_count);
        }
    }
    if (!tb_func && chain_len == 0) {
        if (wasm64_superblock_exec_report_sparse(&no_func_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_NO_FUNC, calls,
                max_calls, NULL, NULL, 0, 0);
        }
        return false;
    }
    if (!tb_func) {
        uint32_t class_budget_outcome =
            wasm64_superblock_exec_class_budget_outcome(helper_access_flags,
                                                       chain_len);

        if (class_budget_outcome) {
            if (class_budget_outcome ==
                WASM64_SUPERBLOCK_EXEC_HELPER_FREE_ACTUAL_TB_LIMIT) {
                if (!helper_free_actual_tb_limit_reported) {
                    helper_free_actual_tb_limit_reported = true;
                    wasm64_superblock_exec_js_stats(
                        chain_len, 0, class_budget_outcome, calls,
                        max_calls, NULL, NULL, 0, 0);
                }
            } else if (class_budget_outcome ==
                       WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_LIMIT) {
                if (!helper_free_store_ratio_limit_reported) {
                    helper_free_store_ratio_limit_reported = true;
                    wasm64_superblock_exec_js_stats(
                        chain_len, 0, class_budget_outcome, calls,
                        max_calls, NULL, NULL, 0, 0);
                }
            } else if (!store_mmu_actual_tb_limit_reported) {
                store_mmu_actual_tb_limit_reported = true;
                wasm64_superblock_exec_js_stats(
                    chain_len, 0, class_budget_outcome, calls, max_calls,
                    NULL, NULL, 0, 0);
            }
            return false;
        }
    }
    if (chain_len < min_exec_tbs) {
        if (wasm64_superblock_exec_report_sparse(&too_short_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_TOO_SHORT, calls,
                max_calls, NULL, NULL, 0, 0);
        }
        return false;
    }
    if (!tb_func) {
        if (wasm64_superblock_exec_report_sparse(&no_func_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_NO_FUNC, calls,
                max_calls, NULL, NULL, 0, 0);
        }
        return false;
    }
    {
        uint32_t class_budget_outcome =
            wasm64_superblock_exec_class_budget_outcome(helper_access_flags,
                                                       chain_len);

        if (class_budget_outcome) {
            if (class_budget_outcome ==
                WASM64_SUPERBLOCK_EXEC_HELPER_FREE_ACTUAL_TB_LIMIT) {
                if (!helper_free_actual_tb_limit_reported) {
                    helper_free_actual_tb_limit_reported = true;
                    wasm64_superblock_exec_js_stats(
                        chain_len, 0, class_budget_outcome, calls,
                        max_calls, (void *)tb_func, NULL, 0, 0);
                }
            } else if (class_budget_outcome ==
                       WASM64_SUPERBLOCK_EXEC_HELPER_FREE_STORE_RATIO_LIMIT) {
                if (!helper_free_store_ratio_limit_reported) {
                    helper_free_store_ratio_limit_reported = true;
                    wasm64_superblock_exec_js_stats(
                        chain_len, 0, class_budget_outcome, calls,
                        max_calls, (void *)tb_func, NULL, 0, 0);
                }
            } else if (!store_mmu_actual_tb_limit_reported) {
                store_mmu_actual_tb_limit_reported = true;
                wasm64_superblock_exec_js_stats(
                    chain_len, 0, class_budget_outcome, calls, max_calls,
                    (void *)tb_func, NULL, 0, 0);
            }
            return false;
        }
    }
    entry_pc_call_limit_index =
        wasm64_superblock_exec_entry_pc_call_limit_index(
            entry_header->guest_pc);
    if (entry_pc_call_limit_index >= 0 &&
        wasm64_superblock_exec_pre_progress_recent_progress_min_calls_blocked(
            entry_pc_call_limit_index, entry_header->guest_pc)) {
        if (wasm64_superblock_exec_entry_pc_call_limit_skips[
                entry_pc_call_limit_index] < UINT32_MAX) {
            wasm64_superblock_exec_entry_pc_call_limit_skips[
                entry_pc_call_limit_index]++;
        }
        if (wasm64_superblock_exec_report_sparse(
                &entry_pc_call_limit_reports)) {
            wasm64_superblock_entry_pc_call_limit_js_stats(
                entry_header->guest_pc,
                wasm64_superblock_exec_entry_pc_call_limits[
                    entry_pc_call_limit_index].low,
                wasm64_superblock_exec_entry_pc_call_limits[
                    entry_pc_call_limit_index].high,
                0,
                wasm64_superblock_exec_entry_pc_call_limit_calls[
                    entry_pc_call_limit_index],
                wasm64_superblock_exec_entry_pc_call_limit_skips[
                    entry_pc_call_limit_index],
                helper_access_flags,
                wasm64_superblock_exec_pre_progress_phase_code(),
                wasm64_superblock_exec_pre_progress_seen ? 1 : 0,
                wasm64_superblock_exec_pre_progress_disabled ? 1 : 0,
                wasm64_superblock_exec_pre_progress_calls,
                wasm64_superblock_exec_pre_progress_actual_tbs,
                wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs,
                wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
                    entry_pc_call_limit_index]);
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT,
                calls, max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    entry_pc_call_limit_effective_limit =
        entry_pc_call_limit_index >= 0 ?
        wasm64_superblock_exec_entry_pc_call_limit_effective_limit(
            entry_pc_call_limit_index, entry_header->guest_pc) : 0;
    if (entry_pc_call_limit_index >= 0 &&
        wasm64_superblock_exec_entry_pc_call_limit_calls[
            entry_pc_call_limit_index] >=
        entry_pc_call_limit_effective_limit) {
        if (wasm64_superblock_exec_entry_pc_call_limit_skips[
                entry_pc_call_limit_index] < UINT32_MAX) {
            wasm64_superblock_exec_entry_pc_call_limit_skips[
                entry_pc_call_limit_index]++;
        }
        if (entry_pc_call_limit_cooldown_hits) {
            entry_header->superblock_entry_limit_until_hot_count =
                entry_header->trace_hot_count +
                entry_pc_call_limit_cooldown_hits;
            if (entry_header->superblock_entry_limit_until_hot_count <
                entry_header->trace_hot_count) {
                entry_header->superblock_entry_limit_until_hot_count =
                    UINT32_MAX;
            }
        }
        if (wasm64_superblock_exec_pre_progress_phase_active() &&
            wasm64_superblock_exec_pre_progress_disable_on_entry_pc_call_limit_is_enabled()) {
            wasm64_superblock_exec_pre_progress_disabled = true;
        }
        if (wasm64_superblock_exec_report_sparse(
                &entry_pc_call_limit_reports)) {
            wasm64_superblock_entry_pc_call_limit_js_stats(
                entry_header->guest_pc,
                wasm64_superblock_exec_entry_pc_call_limits[
                    entry_pc_call_limit_index].low,
                wasm64_superblock_exec_entry_pc_call_limits[
                    entry_pc_call_limit_index].high,
                entry_pc_call_limit_effective_limit,
                wasm64_superblock_exec_entry_pc_call_limit_calls[
                    entry_pc_call_limit_index],
                wasm64_superblock_exec_entry_pc_call_limit_skips[
                    entry_pc_call_limit_index],
                helper_access_flags,
                wasm64_superblock_exec_pre_progress_phase_code(),
                wasm64_superblock_exec_pre_progress_seen ? 1 : 0,
                wasm64_superblock_exec_pre_progress_disabled ? 1 : 0,
                wasm64_superblock_exec_pre_progress_calls,
                wasm64_superblock_exec_pre_progress_actual_tbs,
                wasm64_superblock_exec_pre_progress_cap_progress_actual_tbs,
                wasm64_superblock_exec_pre_progress_entry_pc_call_limit_calls_at_progress[
                    entry_pc_call_limit_index]);
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_ENTRY_PC_CALL_LIMIT,
                calls, max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (user_load_mmu_only_call_limit &&
        wasm64_helper_access_is_load_mmu_only(helper_access_flags) &&
        wasm64_guest_pc_is_user(entry_header->guest_pc) &&
        wasm64_superblock_exec_user_load_mmu_only_calls_total >=
        user_load_mmu_only_call_limit) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_user_load_mmu_budget_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls,
                max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (load_mmu_only_entry_pc &&
        wasm64_helper_access_is_load_mmu_only(helper_access_flags) &&
        entry_header->guest_pc != load_mmu_only_entry_pc) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_user_load_mmu_budget_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls,
                max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (wasm64_superblock_inline_helper_budget_admission_blocked(
            (void *)tb_func)) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_unknown_missing_budget_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls,
                max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (wasm64_superblock_inline_helper_unknown_missing_call_budget_configured() &&
        wasm64_superblock_unknown_missing_budget_admission_blocked(
            (void *)tb_func)) {
        if (wasm64_superblock_exec_report_sparse(
                &disabled_after_unknown_missing_budget_reports)) {
            wasm64_superblock_exec_js_stats(
                chain_len, 0, WASM64_SUPERBLOCK_EXEC_DISABLED, calls,
                max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (max_helper_free_actual_tbs && !helper_access_flags &&
        wasm64_superblock_exec_helper_free_actual_tbs_total >=
        max_helper_free_actual_tbs) {
        if (!helper_free_actual_tb_limit_reported) {
            helper_free_actual_tb_limit_reported = true;
            wasm64_superblock_exec_js_stats(
                chain_len, 0,
                WASM64_SUPERBLOCK_EXEC_HELPER_FREE_ACTUAL_TB_LIMIT,
                calls, max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }
    if (max_store_mmu_actual_tbs &&
        wasm64_helper_access_is_store_mmu_only(helper_access_flags) &&
        wasm64_superblock_exec_store_mmu_actual_tbs_total >=
        max_store_mmu_actual_tbs) {
        if (!store_mmu_actual_tb_limit_reported) {
            store_mmu_actual_tb_limit_reported = true;
            wasm64_superblock_exec_js_stats(
                chain_len, 0,
                WASM64_SUPERBLOCK_EXEC_STORE_MMU_ACTUAL_TB_LIMIT,
                calls, max_calls, (void *)tb_func, NULL, 0, 0);
        }
        return false;
    }

    from_tb = ctx.tb_ptr;
    if (boundary_epoch_sample) {
        wasm64_superblock_boundary_epoch_js_stats(
            WASM64_SUPERBLOCK_BOUNDARY_ENTRY, 0,
            wasm64_tb_helper_access_flags(from_tb), calls, max_calls,
            chain_len, 0, from_tb, ctx.tb_ptr, (void *)tb_func);
    }
    ctx.same_tb_loop_budget =
        get_effective_tcg_same_tb_loop_budget_for_tb(from_tb);
    ctx.same_tb_loop_count = 0;
    ctx.superblock_run_tbs = 0;
    ctx.do_init = 1;
    wasm64_trace_record_exec(from_tb);
    tcg_wasm64_op_stats_wasm_exec(from_tb);
    res = call_wasm_tb(tb_func, &ctx);
    wasm64_qemu_ldst_stats_sync();
    *res_out = res;
    actual_tbs = ctx.superblock_run_tbs;
    calls++;
    uint32_t state_flags = 0;

    if (ctx.same_tb_loop_count) {
        wasm64_report_same_tb_loop(
            from_tb, ctx.same_tb_loop_count,
            WASM64_PARTIAL_RESUME_ROUTE_SUPERBLOCK);
        ctx.same_tb_loop_count = 0;
    }
    state_flags = wasm64_tcg_resume_state_flags(
        ctx.tb_ptr, from_tb, res, ctx.do_init);
    if (res == WASM64_TB_RESUME_CURRENT && ctx.tb_ptr &&
        entry_header->trace_last_next_tb) {
        state_flags |=
            ctx.tb_ptr == entry_header->trace_last_next_tb ? 128 : 256;
    }
    if (ctx.tb_ptr &&
        wasm64_superblock_exit_after_store_helper_is_enabled() &&
        wasm64_superblock_store_helper_exit_triggered()) {
        state_flags |= 32;
        res = tcg_runtime_request_exit(env, ctx.tb_ptr);
        *res_out = res;
    }
    if (wasm64_superblock_exec_actual_tbs_total >
        UINT32_MAX - actual_tbs) {
        wasm64_superblock_exec_actual_tbs_total = UINT32_MAX;
    } else {
        wasm64_superblock_exec_actual_tbs_total += actual_tbs;
    }
    if (!helper_access_flags) {
        if (wasm64_superblock_exec_helper_free_actual_tbs_total >
            UINT32_MAX - actual_tbs) {
            wasm64_superblock_exec_helper_free_actual_tbs_total = UINT32_MAX;
        } else {
            wasm64_superblock_exec_helper_free_actual_tbs_total += actual_tbs;
        }
    }
    if (wasm64_helper_access_is_store_mmu_only(helper_access_flags)) {
        if (wasm64_superblock_exec_store_mmu_actual_tbs_total >
            UINT32_MAX - actual_tbs) {
            wasm64_superblock_exec_store_mmu_actual_tbs_total = UINT32_MAX;
        } else {
            wasm64_superblock_exec_store_mmu_actual_tbs_total += actual_tbs;
        }
    }
    if (wasm64_helper_access_is_load_mmu_only(helper_access_flags) &&
        wasm64_guest_pc_is_user(((struct WasmTBHeader *)from_tb)->guest_pc) &&
        wasm64_superblock_exec_user_load_mmu_only_calls_total < UINT32_MAX) {
        wasm64_superblock_exec_user_load_mmu_only_calls_total++;
    }
    if (((struct WasmTBHeader *)from_tb)->superblock_entry_call_count <
        UINT32_MAX) {
        ((struct WasmTBHeader *)from_tb)->superblock_entry_call_count++;
    }
    wasm64_superblock_exec_pre_progress_note(
        ((struct WasmTBHeader *)from_tb)->guest_pc, actual_tbs);
    entry_pc_call_limit_index =
        wasm64_superblock_exec_entry_pc_call_limit_index(
            ((struct WasmTBHeader *)from_tb)->guest_pc);
    if (entry_pc_call_limit_index >= 0 &&
        wasm64_superblock_exec_entry_pc_call_limit_calls[
            entry_pc_call_limit_index] < UINT32_MAX) {
        wasm64_superblock_exec_entry_pc_call_limit_calls[
            entry_pc_call_limit_index]++;
    }
    if (post_input_pre_interrupt_entry_pc_call_limit_index >= 0 &&
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls[
            post_input_pre_interrupt_entry_pc_call_limit_index] < UINT32_MAX) {
        wasm64_superblock_exec_post_input_pre_interrupt_entry_pc_call_limit_calls[
            post_input_pre_interrupt_entry_pc_call_limit_index]++;
    }
    if (boundary_epoch_sample) {
        wasm64_superblock_boundary_epoch_js_stats(
            WASM64_SUPERBLOCK_BOUNDARY_EXIT, state_flags,
            wasm64_tb_helper_access_flags(from_tb), calls, max_calls,
            chain_len, actual_tbs, from_tb, ctx.tb_ptr, (void *)tb_func);
    }
    if (res == WASM64_TB_RESUME_CURRENT &&
        wasm64_partial_resume_stats_is_enabled()) {
        wasm64_partial_resume_js_stats(
            WASM64_PARTIAL_RESUME_ROUTE_SUPERBLOCK, from_tb, ctx.tb_ptr,
            (void *)tb_func, chain_len, actual_tbs, calls, max_calls,
            (uint32_t)res, state_flags,
            wasm64_tb_helper_access_flags(from_tb));
    }
    if (res == WASM64_TB_RESUME_CURRENT && ctx.tb_ptr &&
        wasm64_superblock_resume_followup_stats_is_enabled()) {
        wasm64_superblock_resume_followup_pending = true;
        wasm64_superblock_resume_followup_from_tb = from_tb;
        wasm64_superblock_resume_followup_tb = ctx.tb_ptr;
        wasm64_superblock_resume_followup_func = (void *)tb_func;
        wasm64_superblock_resume_followup_chain_len = chain_len;
        wasm64_superblock_resume_followup_actual_tbs = actual_tbs;
        wasm64_superblock_resume_followup_state_flags = state_flags;
        wasm64_superblock_resume_followup_helper_flags = helper_access_flags;
    }
    if (ctx.tb_ptr && ctx.tb_ptr != from_tb) {
        wasm64_trace_record_transition(
            from_tb, ctx.tb_ptr, WASM64_TRACE_SOURCE_WASM_NEXT);
    }
    wasm64_superblock_exec_js_stats(
        chain_len, actual_tbs, WASM64_SUPERBLOCK_EXEC_CALLED, calls,
        max_calls, (void *)tb_func, ctx.tb_ptr, (uint32_t)res, state_flags);
    return true;
#else
    (void)env;
    (void)res_out;
    return false;
#endif
}

static uintptr_t tcg_qemu_tb_exec_tci(CPUArchState *env)
{
    uint32_t *tb_ptr = get_tci_ptr(ctx.tb_ptr);
    tcg_target_ulong regs[TCG_TARGET_NB_REGS];
    uint64_t stack[(TCG_STATIC_CALL_ARGS_SIZE + TCG_STATIC_FRAME_SIZE)
                   / sizeof(uint64_t)];
    bool carry = false;
    bool trace_tci = wasm64_tci_trace_enabled_for_tb(env);

    regs[TCG_AREG0] = (tcg_target_ulong)env;
    regs[TCG_REG_CALL_STACK] = (uintptr_t)stack;

    wasm64_tcg_debug_stage(20);
    for (;;) {
        uint32_t insn;
        TCGOpcode opc;
        TCGReg r0, r1, r2, r3, r4;
        tcg_target_ulong t1;
        uint8_t pos, len;
        TCGCond condition;
        uint32_t tmp32;
        uint64_t taddr;
        MemOpIdx oi;
        int32_t ofs;
        void *ptr;

        insn = *tb_ptr++;
        opc = extract32(insn, 0, 8);
        tcg_wasm64_op_stats_tci_exec(opc);
        if (env && tci_host_yield_interval_reached()) {
            wasm64_tci_yield_js_stats();
            emscripten_sleep(0);
        }
        if (trace_tci) {
            wasm64_tci_trace_event(env, 0, opc, 0, 0, 0, 0, 0, 0, 0, 0);
        }

        switch (opc) {
        case INDEX_op_call:
            {
                void *call_slots[MAX_CALL_IARGS];
                ffi_cif *cif;
                void *func;
                const char *helper_name;
                unsigned i, s, n;

                tci_args_nl(insn, tb_ptr, &len, &ptr);
                func = ((void **)ptr)[0];
                cif = ((void **)ptr)[1];
                helper_name = ((const char **)ptr)[2];

                n = cif->nargs;
                for (i = s = 0; i < n; ++i) {
                    ffi_type *t = cif->arg_types[i];
                    call_slots[i] = &stack[s];
                    s += DIV_ROUND_UP(t->size, 8);
                }

                /* Helper functions may need to access the "return address" */
                tci_tb_ptr = (uintptr_t)tb_ptr;
                if (trace_tci) {
                    wasm64_tci_trace_call_event(env, 2, opc, helper_name,
                                                (uintptr_t)func, len, n, s,
                                                0, 0, 0, (uintptr_t)cif);
                }
                ffi_call(cif, func, stack, call_slots);
                if (trace_tci) {
                    wasm64_tci_trace_call_event(env, 3, opc, helper_name,
                                                (uintptr_t)func, len, n, s,
                                                stack[0], stack[1], stack[2],
                                                (uintptr_t)cif);
                }
            }

            switch (len) {
            case 0: /* void */
                break;
            case 1: /* uint32_t */
                /*
                 * The result winds up "left-aligned" in the stack[0] slot.
                 * Note that libffi has an odd special case in that it will
                 * always widen an integral result to ffi_arg.
                 */
                if (sizeof(ffi_arg) == 8) {
                    regs[TCG_REG_R0] = (uint32_t)stack[0];
                } else {
                    regs[TCG_REG_R0] = *(uint32_t *)stack;
                }
                break;
            case 2: /* uint64_t */
                memcpy(&regs[TCG_REG_R0], stack, 8);
                break;
            case 3: /* Int128 */
                memcpy(&regs[TCG_REG_R0], stack, 16);
                break;
            default:
                g_assert_not_reached();
            }
            break;
        case INDEX_op_and:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] & regs[r2];
            break;
        case INDEX_op_or:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] | regs[r2];
            break;
        case INDEX_op_xor:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ^ regs[r2];
            break;
        case INDEX_op_not:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = ~regs[r1];
            break;
        case INDEX_op_andc:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] & ~regs[r2];
            break;
        case INDEX_op_orc:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] | ~regs[r2];
            break;
        case INDEX_op_eqv:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ~(regs[r1] ^ regs[r2]);
            break;
        case INDEX_op_nand:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ~(regs[r1] & regs[r2]);
            break;
        case INDEX_op_nor:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ~(regs[r1] | regs[r2]);
            break;
        case INDEX_op_add:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] + regs[r2];
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2], 0);
            }
            break;
        case INDEX_op_addco:
            tci_args_rrr(insn, &r0, &r1, &r2);
            t1 = regs[r1] + regs[r2];
            carry = t1 < regs[r1];
            regs[r0] = t1;
            break;
        case INDEX_op_addci:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] + regs[r2] + carry;
            break;
        case INDEX_op_addcio:
            tci_args_rrr(insn, &r0, &r1, &r2);
            t1 = regs[r1] + regs[r2];
            regs[r0] = t1 + carry;
            carry = t1 < regs[r1] || regs[r0] < t1;
            break;
        case INDEX_op_sub:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] - regs[r2];
            break;
        case INDEX_op_subbo:
            tci_args_rrr(insn, &r0, &r1, &r2);
            carry = regs[r1] < regs[r2];
            regs[r0] = regs[r1] - regs[r2];
            break;
        case INDEX_op_subbi:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] - regs[r2] - carry;
            break;
        case INDEX_op_subbio:
            tci_args_rrr(insn, &r0, &r1, &r2);
            t1 = regs[r1] - regs[r2];
            regs[r0] = t1 - carry;
            carry = regs[r1] < regs[r2] || t1 < carry;
            break;
        case INDEX_op_mul:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] * regs[r2];
            break;
        case INDEX_op_muls2:
            tci_args_rrrr(insn, &r0, &r1, &r2, &r3);
            muls64(&regs[r0], &regs[r1], regs[r2], regs[r3]);
            break;
        case INDEX_op_mulu2:
            tci_args_rrrr(insn, &r0, &r1, &r2, &r3);
            mulu64(&regs[r0], &regs[r1], regs[r2], regs[r3]);
            break;
        case INDEX_op_muluh:
            tci_args_rrr(insn, &r0, &r1, &r2);
            mulu64(&t1, &regs[r0], regs[r1], regs[r2]);
            break;
        case INDEX_op_mulsh:
            tci_args_rrr(insn, &r0, &r1, &r2);
            muls64(&t1, &regs[r0], regs[r1], regs[r2]);
            break;
        case INDEX_op_deposit:
            tci_args_rrrbb(insn, &r0, &r1, &r2, &pos, &len);
            regs[r0] = deposit64(regs[r1], pos, len, regs[r2]);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2],
                                       (pos << 8) | len);
            }
            break;
        case INDEX_op_extract:
            tci_args_rrbb(insn, &r0, &r1, &pos, &len);
            regs[r0] = extract64(regs[r1], pos, len);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, r1, 0,
                                       regs[r0], regs[r1], 0,
                                       (pos << 8) | len);
            }
            break;
        case INDEX_op_bswap16:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = bswap16(regs[r1]);
            break;
        case INDEX_op_bswap32:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = bswap32(regs[r1]);
            break;
        case INDEX_op_bswap64:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = bswap64(regs[r1]);
            break;
        case INDEX_op_sextract:
            tci_args_rrbb(insn, &r0, &r1, &pos, &len);
            regs[r0] = sextract64(regs[r1], pos, len);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, r1, 0,
                                       regs[r0], regs[r1], 0,
                                       (pos << 8) | len);
            }
            break;
        case INDEX_op_extract2:
            tci_args_rrrb(insn, &r0, &r1, &r2, &pos);
            regs[r0] = pos ? (regs[r1] >> pos) | (regs[r2] << (64 - pos))
                           : regs[r1];
            break;
        case INDEX_op_tci_extract2_i32:
            tci_args_rrrb(insn, &r0, &r1, &r2, &pos);
            regs[r0] = pos ? ((uint32_t)regs[r1] >> pos) |
                             ((uint32_t)regs[r2] << (32 - pos))
                           : (uint32_t)regs[r1];
            break;
        case INDEX_op_shl:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] << (regs[r2] % TCG_TARGET_REG_BITS);
            break;
        case INDEX_op_shr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] >> (regs[r2] % TCG_TARGET_REG_BITS);
            break;
        case INDEX_op_sar:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ((tcg_target_long)regs[r1]
                        >> (regs[r2] % TCG_TARGET_REG_BITS));
            break;
        case INDEX_op_neg:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = -regs[r1];
            break;
        case INDEX_op_setcond:
            tci_args_rrrc(insn, &r0, &r1, &r2, &condition);
            regs[r0] = tci_compare64(regs[r1], regs[r2], condition);
            break;
        case INDEX_op_movcond:
            tci_args_rrrrrc(insn, &r0, &r1, &r2, &r3, &r4, &condition);
            tmp32 = tci_compare64(regs[r1], regs[r2], condition);
            regs[r0] = regs[tmp32 ? r3 : r4];
            break;
        case INDEX_op_tci_setcond32:
            tci_args_rrrc(insn, &r0, &r1, &r2, &condition);
            regs[r0] = tci_compare32(regs[r1], regs[r2], condition);
            break;
        case INDEX_op_tci_movcond32:
            tci_args_rrrrrc(insn, &r0, &r1, &r2, &r3, &r4, &condition);
            tmp32 = tci_compare32(regs[r1], regs[r2], condition);
            regs[r0] = regs[tmp32 ? r3 : r4];
            break;
        case INDEX_op_mov:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = regs[r1];
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, r1, 0,
                                       regs[r0], regs[r1], 0, 0);
            }
            break;
        case INDEX_op_tci_movi:
            tci_args_ri(insn, &r0, &t1);
            regs[r0] = t1;
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, 0, 0,
                                       regs[r0], 0, 0, t1);
            }
            break;
        case INDEX_op_tci_movl:
            tci_args_rl(insn, tb_ptr, &r0, &ptr);
            regs[r0] = *(tcg_target_ulong *)ptr;
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, 0, r0, 0, 0,
                                       regs[r0], 0, 0, (uintptr_t)ptr);
            }
            break;
        case INDEX_op_tci_setcarry:
            carry = true;
            break;
        case INDEX_op_tci_addco32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = (uint32_t)regs[r1] + (uint32_t)regs[r2];
            carry = tmp32 < (uint32_t)regs[r1];
            regs[r0] = tmp32;
            break;
        case INDEX_op_tci_addci32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] + (uint32_t)regs[r2] + carry;
            break;
        case INDEX_op_tci_addcio32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = (uint32_t)regs[r1] + (uint32_t)regs[r2];
            regs[r0] = tmp32 + carry;
            carry = tmp32 < (uint32_t)regs[r1] ||
                    (uint32_t)regs[r0] < tmp32;
            regs[r0] = (uint32_t)regs[r0];
            break;
        case INDEX_op_tci_subbo32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            carry = (uint32_t)regs[r1] < (uint32_t)regs[r2];
            regs[r0] = (uint32_t)regs[r1] - (uint32_t)regs[r2];
            break;
        case INDEX_op_tci_subbi32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] - (uint32_t)regs[r2] - carry;
            regs[r0] = (uint32_t)regs[r0];
            break;
        case INDEX_op_tci_subbio32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = (uint32_t)regs[r1] - (uint32_t)regs[r2];
            regs[r0] = tmp32 - carry;
            carry = (uint32_t)regs[r1] < (uint32_t)regs[r2] ||
                    tmp32 < carry;
            regs[r0] = (uint32_t)regs[r0];
            break;
        case INDEX_op_ld:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(tcg_target_ulong *)ptr;
            break;
        case INDEX_op_ld8u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint8_t *)ptr;
            break;
        case INDEX_op_ld8s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int8_t *)ptr;
            break;
        case INDEX_op_ld16u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint16_t *)ptr;
            break;
        case INDEX_op_ld16s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int16_t *)ptr;
            break;
        case INDEX_op_st:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(tcg_target_ulong *)ptr = regs[r0];
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, (uintptr_t)ptr,
                                       r0, r1, 0, regs[r0], regs[r1], 0, ofs);
            }
            break;
        case INDEX_op_st8:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint8_t *)ptr = regs[r0];
            break;
        case INDEX_op_st16:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint16_t *)ptr = regs[r0];
            break;
        case INDEX_op_ld32u:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(uint32_t *)ptr;
            break;
        case INDEX_op_ld32s:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            regs[r0] = *(int32_t *)ptr;
            break;
        case INDEX_op_st32:
            tci_args_rrs(insn, &r0, &r1, &ofs);
            ptr = (void *)(regs[r1] + ofs);
            *(uint32_t *)ptr = regs[r0];
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, (uintptr_t)ptr,
                                       r0, r1, 0, regs[r0], regs[r1], 0, ofs);
            }
            break;
        case INDEX_op_divs:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int64_t)regs[r1] / (int64_t)regs[r2];
            break;
        case INDEX_op_divu:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint64_t)regs[r1] / (uint64_t)regs[r2];
            break;
        case INDEX_op_rems:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int64_t)regs[r1] % (int64_t)regs[r2];
            break;
        case INDEX_op_remu:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint64_t)regs[r1] % (uint64_t)regs[r2];
            break;
        case INDEX_op_tci_divs32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int32_t)regs[r1] / (int32_t)regs[r2];
            break;
        case INDEX_op_tci_divu32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] / (uint32_t)regs[r2];
            break;
        case INDEX_op_tci_rems32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (int32_t)regs[r1] % (int32_t)regs[r2];
            break;
        case INDEX_op_tci_remu32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = (uint32_t)regs[r1] % (uint32_t)regs[r2];
            break;
        case INDEX_op_ctpop:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = ctpop64(regs[r1]);
            break;
        case INDEX_op_tci_ctpop32:
            tci_args_rr(insn, &r0, &r1);
            regs[r0] = ctpop32(regs[r1]);
            break;
        case INDEX_op_clz:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ? clz64(regs[r1]) : regs[r2];
            break;
        case INDEX_op_ctz:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = regs[r1] ? ctz64(regs[r1]) : regs[r2];
            break;
        case INDEX_op_tci_clz32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = regs[r1];
            regs[r0] = tmp32 ? clz32(tmp32) : regs[r2];
            break;
        case INDEX_op_tci_ctz32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            tmp32 = regs[r1];
            regs[r0] = tmp32 ? ctz32(tmp32) : regs[r2];
            break;
        case INDEX_op_rotl:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = rol64(regs[r1], regs[r2] & 63);
            break;
        case INDEX_op_rotr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ror64(regs[r1], regs[r2] & 63);
            break;
        case INDEX_op_tci_rotl32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = rol32(regs[r1], regs[r2] & 31);
            break;
        case INDEX_op_tci_rotr32:
            tci_args_rrr(insn, &r0, &r1, &r2);
            regs[r0] = ror32(regs[r1], regs[r2] & 31);
            break;
        case INDEX_op_br:
            tci_args_l(insn, tb_ptr, &ptr);
            tb_ptr = ptr;
            continue;
        case INDEX_op_brcond:
            tci_args_rl(insn, tb_ptr, &r0, &ptr);
            if (regs[r0]) {
                tb_ptr = ptr;
            }
            break;
        case INDEX_op_exit_tb:
            tci_args_l(insn, tb_ptr, &ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 9, opc, 0, 0, 0, 0,
                                       0, 0, 0, (uintptr_t)ptr);
            }
            ctx.tb_ptr = 0;
            return (uintptr_t)ptr;
        case INDEX_op_goto_tb:
            tci_args_l(insn, tb_ptr, &ptr);
            if (tb_ptr != *(void **)ptr) {
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
                void *from_tb = ctx.tb_ptr;
                void *next_tb = *(void **)ptr;

                wasm64_trace_record_transition(
                    from_tb, next_tb, WASM64_TRACE_SOURCE_TCI_GOTO_TB);
                if (env && tcg_runtime_tb_budget_reached()) {
                    ctx.tb_ptr = next_tb;
                    return tcg_runtime_request_exit(env, next_tb);
                }
                tb_ptr = next_tb;
#else
                tb_ptr = *(void **)ptr;
#endif
                ctx.tb_ptr = tb_ptr;
                if (!wasm64_tb_requires_wasm(tb_ptr) &&
                    wasm64_post_input_force_tci_for_tb(tb_ptr)) {
                    wasm64_late_route_bucket_record(
                        tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_FORCE);
                    wasm64_trace_record_exec(tb_ptr);
                    tb_ptr = get_tci_ptr(tb_ptr);
                } else if (wasm64_trace_runtime_should_enter_outer(tb_ptr)) {
                    wasm64_late_route_bucket_record(
                        tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_TRACE_EXIT);
                    return 0; /* enter the trace runtime from the outer loop */
                } else if (wasm64_tb_requires_wasm(tb_ptr) ||
                           inc_counter(tb_ptr)) {
                    wasm64_late_route_bucket_record(
                        tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_WASM_EXIT);
                    return 0; /* enter to wasm TB */
                } else {
                    wasm64_late_route_bucket_record(
                        tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_COUNTER);
                    wasm64_trace_record_exec(tb_ptr);
                    tb_ptr = get_tci_ptr(tb_ptr);
                }
            }
            break;
        case INDEX_op_goto_ptr:
            tci_args_r(insn, &r0);
            ptr = (void *)regs[r0];
            if (!ptr) {
                ctx.tb_ptr = 0;
                return 0;
            }
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            wasm64_trace_record_transition(
                ctx.tb_ptr, ptr, WASM64_TRACE_SOURCE_TCI_GOTO_PTR);
#endif
            tb_ptr = ptr;
            ctx.tb_ptr = tb_ptr;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            if (env && tcg_runtime_tb_budget_reached()) {
                return tcg_runtime_request_exit(env, tb_ptr);
            }
#endif
            if (!wasm64_tb_requires_wasm(tb_ptr) &&
                wasm64_post_input_force_tci_for_tb(tb_ptr)) {
                wasm64_late_route_bucket_record(
                    tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_FORCE);
                wasm64_trace_record_exec(tb_ptr);
                tb_ptr = get_tci_ptr(tb_ptr);
            } else if (wasm64_trace_runtime_should_enter_outer(tb_ptr)) {
                wasm64_late_route_bucket_record(
                    tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_TRACE_EXIT);
                return 0; /* enter the trace runtime from the outer loop */
            } else if (wasm64_tb_requires_wasm(tb_ptr) || inc_counter(tb_ptr)) {
                wasm64_late_route_bucket_record(
                    tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_WASM_EXIT);
                return 0; /* enter to wasm TB */
            } else {
                wasm64_late_route_bucket_record(
                    tb_ptr, WASM64_LATE_ROUTE_TCI_INNER_COUNTER);
                wasm64_trace_record_exec(tb_ptr);
                tb_ptr = get_tci_ptr(tb_ptr);
            }
            break;
        case INDEX_op_qemu_ld:
            tci_args_rrm(insn, &r0, &r1, &oi);
            taddr = regs[r1];
            regs[r0] = tci_qemu_ld(env, taddr, oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, 0,
                                       regs[r0], regs[r1], 0, oi);
            }
            break;
        case INDEX_op_tci_qemu_ld_rrr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            taddr = regs[r1];
            oi = regs[r2];
            regs[r0] = tci_qemu_ld(env, taddr, oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2], oi);
            }
            break;
        case INDEX_op_tci_qemu_ld_rrrs:
            tci_args_rrrs(insn, &r0, &r1, &r2, &ofs);
            taddr = regs[r1] + ofs;
            oi = regs[r2];
            regs[r0] = tci_qemu_ld(env, taddr, oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2], oi);
            }
            break;
        case INDEX_op_qemu_st:
            tci_args_rrm(insn, &r0, &r1, &oi);
            taddr = regs[r1];
            tci_qemu_st(env, taddr, regs[r0], oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, 0,
                                       regs[r0], regs[r1], 0, oi);
            }
            break;
        case INDEX_op_tci_qemu_st_rrr:
            tci_args_rrr(insn, &r0, &r1, &r2);
            taddr = regs[r1];
            oi = regs[r2];
            tci_qemu_st(env, taddr, regs[r0], oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2], oi);
            }
            break;
        case INDEX_op_tci_qemu_st_rrrs:
            tci_args_rrrs(insn, &r0, &r1, &r2, &ofs);
            taddr = regs[r1] + ofs;
            oi = regs[r2];
            tci_qemu_st(env, taddr, regs[r0], oi, tb_ptr);
            if (trace_tci) {
                wasm64_tci_trace_event(env, 1, opc, taddr, r0, r1, r2,
                                       regs[r0], regs[r1], regs[r2], oi);
            }
            break;
        case INDEX_op_qemu_ld2:
            {
                Int128 v;

                tci_args_rrrr(insn, &r0, &r1, &r2, &r3);
                taddr = regs[r2];
                oi = regs[r3];
                v = tci_qemu_ld16(env, taddr, oi, tb_ptr);
                regs[r0] = int128_getlo(v);
                regs[r1] = int128_gethi(v);
            }
            break;
        case INDEX_op_qemu_st2:
            tci_args_rrrr(insn, &r0, &r1, &r2, &r3);
            taddr = regs[r2];
            oi = regs[r3];
            tci_qemu_st16(env, taddr, int128_make128(regs[r0], regs[r1]),
                          oi, tb_ptr);
            break;
        case INDEX_op_mb:
            /* Ensure ordering for all kinds */
            smp_mb();
            break;
        default:
            g_assert_not_reached();
        }
    }
}

typedef struct Wasm64OpSelfTestTB {
    struct WasmTBHeader header;
    uint32_t code[16];
    tcg_target_ulong pool[1];
    int32_t counter;
    struct WasmInstanceInfo *info;
} Wasm64OpSelfTestTB;

static uint32_t wasm64_selftest_op_ri(TCGOpcode op, TCGReg r0, int32_t i1)
{
    uint32_t insn = 0;

    g_assert_cmpint(i1, ==, sextract32(i1, 0, 20));
    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 20, i1);
    return insn;
}

static uint32_t wasm64_selftest_op_rrs(TCGOpcode op, TCGReg r0,
                                       TCGReg r1, int16_t i2)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 16, i2);
    return insn;
}

static uint32_t wasm64_selftest_op_rr(TCGOpcode op, TCGReg r0, TCGReg r1)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    return insn;
}

static uint32_t wasm64_selftest_op_rrr(TCGOpcode op, TCGReg r0,
                                       TCGReg r1, TCGReg r2)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    return insn;
}

static uint32_t wasm64_selftest_op_rrrr(TCGOpcode op, TCGReg r0, TCGReg r1,
                                        TCGReg r2, TCGReg r3)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 4, r3);
    return insn;
}

static uint32_t wasm64_selftest_op_rrrb(TCGOpcode op, TCGReg r0,
                                        TCGReg r1, TCGReg r2, uint8_t b3)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 6, b3);
    return insn;
}

static uint32_t wasm64_selftest_op_rrbb(TCGOpcode op, TCGReg r0,
                                        TCGReg r1, uint8_t b2, uint8_t b3)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 6, b2);
    insn = deposit32(insn, 22, 6, b3);
    return insn;
}

static uint32_t wasm64_selftest_op_rrrbb(TCGOpcode op, TCGReg r0,
                                         TCGReg r1, TCGReg r2,
                                         uint8_t b3, uint8_t b4)
{
    uint32_t insn = 0;

    insn = deposit32(insn, 0, 8, op);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 4, r1);
    insn = deposit32(insn, 16, 4, r2);
    insn = deposit32(insn, 20, 6, b3);
    insn = deposit32(insn, 26, 6, b4);
    return insn;
}

static uint32_t wasm64_selftest_op_movl(TCGReg r0, uint32_t *next_insn,
                                        tcg_target_ulong *pool)
{
    intptr_t diff = (void *)pool - (void *)next_insn;
    uint32_t insn = 0;

    g_assert_cmpint(diff, ==, sextract32(diff, 0, 20));
    insn = deposit32(insn, 0, 8, INDEX_op_tci_movl);
    insn = deposit32(insn, 8, 4, r0);
    insn = deposit32(insn, 12, 20, diff);
    return insn;
}

static void wasm64_selftest_store_result(Wasm64OpSelfTestTB *tb,
                                         int code_idx, TCGReg result_reg,
                                         tcg_target_ulong *result)
{
    tb->pool[0] = (tcg_target_ulong)result;
    tb->code[code_idx] =
        wasm64_selftest_op_movl(TCG_REG_R5, &tb->code[code_idx + 1],
                                &tb->pool[0]);
    tb->code[code_idx + 1] =
        wasm64_selftest_op_rrs(INDEX_op_st, result_reg, TCG_REG_R5, 0);
    tb->code[code_idx + 2] = INDEX_op_exit_tb;
}

static void wasm64_run_op_selftest(const char *name,
                                   Wasm64OpSelfTestTB *tb,
                                   tcg_target_ulong expected,
                                   tcg_target_ulong *result)
{
    (void)name;

    tb->header.tci_ptr = tb->code;
    tb->header.counter_ptr = &tb->counter;
    tb->header.info_ptr = &tb->info;
    ctx.tb_ptr = &tb->header;
    tcg_qemu_tb_exec_tci(NULL);
    g_assert_cmphex(*result, ==, expected);
}

static void wasm64_tcg_op_selftest(void)
{
    const char *env = getenv("QEMU_WASM64_TB_OP_SELFTEST");
    Wasm64OpSelfTestTB tb = { };
    tcg_target_ulong result = 0;

    if (!env || !*env || g_str_equal(env, "0")) {
        return;
    }

    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0x1200);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 0x3f);
    tb.code[2] = wasm64_selftest_op_rrrbb(INDEX_op_deposit, TCG_REG_R4,
                                          TCG_REG_R2, TCG_REG_R3, 4, 6);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("deposit", &tb, 0x13f0, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 0x3f);
    tb.code[2] = wasm64_selftest_op_rrrbb(INDEX_op_deposit, TCG_REG_R4,
                                          TCG_REG_R2, TCG_REG_R3, 4, 6);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("deposit-z", &tb, 0x3f0, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x12345);
    tb.code[1] = wasm64_selftest_op_rrbb(INDEX_op_extract, TCG_REG_R4,
                                         TCG_REG_R2, 4, 12);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("extract", &tb, 0x234, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0x12345);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 0x5a);
    tb.code[2] = wasm64_selftest_op_rrrb(INDEX_op_extract2, TCG_REG_R4,
                                         TCG_REG_R2, TCG_REG_R3, 8);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("extract2-i64", &tb, 0x5a00000000000123, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0x12345);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 0x5a);
    tb.code[2] = wasm64_selftest_op_rrrb(INDEX_op_tci_extract2_i32,
                                         TCG_REG_R4, TCG_REG_R2,
                                         TCG_REG_R3, 8);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("extract2-i32", &tb, 0x5a000123, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x12345);
    tb.code[1] = wasm64_selftest_op_rr(INDEX_op_not, TCG_REG_R4, TCG_REG_R2);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("not", &tb, ~0x12345ULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x1234);
    tb.code[1] = wasm64_selftest_op_rr(INDEX_op_bswap16, TCG_REG_R4,
                                       TCG_REG_R2);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("bswap16", &tb, 0x3412, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x12345);
    tb.code[1] = wasm64_selftest_op_rr(INDEX_op_bswap32, TCG_REG_R4,
                                       TCG_REG_R2);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("bswap32", &tb, 0x45230100, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x12345);
    tb.code[1] = wasm64_selftest_op_rr(INDEX_op_bswap64, TCG_REG_R4,
                                       TCG_REG_R2);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("bswap64", &tb, 0x4523010000000000ULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x0ff0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3,
                                       0x0330);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_andc, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("andc", &tb, 0x0cc0, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3,
                                       0x0330);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_orc, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("orc", &tb, 0xfffffffffffffccfULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x0ff0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3,
                                       0x0330);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_eqv, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("eqv", &tb, 0xfffffffffffff33fULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x0ff0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3,
                                       0x0330);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_nand, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("nand", &tb, 0xfffffffffffffccfULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2,
                                       0x0ff0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3,
                                       0x0330);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_nor, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("nor", &tb, 0xfffffffffffff00fULL, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -1);
    tb.code[1] = wasm64_selftest_op_rr(INDEX_op_tci_ctpop32, TCG_REG_R4,
                                       TCG_REG_R2);
    wasm64_selftest_store_result(&tb, 2, TCG_REG_R4, &result);
    wasm64_run_op_selftest("ctpop32", &tb, 32, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -1);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 1);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_addco, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    tb.code[3] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 5);
    tb.code[4] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 7);
    tb.code[5] = wasm64_selftest_op_rrr(INDEX_op_addci, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 6, TCG_REG_R4, &result);
    wasm64_run_op_selftest("addci-carry64", &tb, 13, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -1);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 1);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_tci_addco32, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    tb.code[3] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 5);
    tb.code[4] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 7);
    tb.code[5] = wasm64_selftest_op_rrr(INDEX_op_tci_addci32, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 6, TCG_REG_R4, &result);
    wasm64_run_op_selftest("addci-carry32", &tb, 13, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 1);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_subbo, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    tb.code[3] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 5);
    tb.code[4] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 3);
    tb.code[5] = wasm64_selftest_op_rrr(INDEX_op_subbi, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 6, TCG_REG_R4, &result);
    wasm64_run_op_selftest("subbi-borrow64", &tb, 1, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 0);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 1);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_tci_subbo32, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    tb.code[3] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, 5);
    tb.code[4] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 3);
    tb.code[5] = wasm64_selftest_op_rrr(INDEX_op_tci_subbi32, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 6, TCG_REG_R4, &result);
    wasm64_run_op_selftest("subbi-borrow32", &tb, 1, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -1);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 2);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_muluh, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("muluh", &tb, 1, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -2);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 3);
    tb.code[2] = wasm64_selftest_op_rrr(INDEX_op_mulsh, TCG_REG_R4,
                                        TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R4, &result);
    wasm64_run_op_selftest("mulsh", &tb, UINT64_MAX, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -1);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 2);
    tb.code[2] = wasm64_selftest_op_rrrr(INDEX_op_mulu2, TCG_REG_R4,
                                         TCG_REG_R6, TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R6, &result);
    wasm64_run_op_selftest("mulu2-high", &tb, 1, &result);

    memset(&tb, 0, sizeof(tb));
    result = 0;
    tb.code[0] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R2, -2);
    tb.code[1] = wasm64_selftest_op_ri(INDEX_op_tci_movi, TCG_REG_R3, 3);
    tb.code[2] = wasm64_selftest_op_rrrr(INDEX_op_muls2, TCG_REG_R4,
                                         TCG_REG_R6, TCG_REG_R2, TCG_REG_R3);
    wasm64_selftest_store_result(&tb, 3, TCG_REG_R6, &result);
    wasm64_run_op_selftest("muls2-high", &tb, UINT64_MAX, &result);

    fprintf(stderr, "[wasm64-tb-op-selftest] ok\n");
    ctx.tb_ptr = NULL;
}

/*
 * The maximum number of instances that can exist simultaneously
 *
 * If this limit is reached and a new instance is required, older instances are
 * removed to allow creation of new ones without exceeding the browser's limit.
 */
#define MAX_INSTANCES 500000
#define DEFAULT_MAX_INSTANCES 12000

static int instances_global;

/* Avoid overwrapping of begin/end pointers */
#define INSTANCES_BUF_MAX (MAX_INSTANCES + 1)

static __thread struct WasmInstanceInfo instances[INSTANCES_BUF_MAX];
static __thread int instances_begin;
static __thread int instances_end;
static uint32_t instances_limit;
static int instances_limit_initialized;

static uint32_t get_max_instances(void)
{
    const char *env;
    int32_t js_value;
    uint64_t parsed = 0;

    if (instances_limit_initialized) {
        return instances_limit;
    }

    instances_limit_initialized = 1;
    instances_limit = DEFAULT_MAX_INSTANCES;
    js_value = wasm64_get_js_int_env("QEMU_WASM64_TCG_MAX_INSTANCES");
    if (js_value > 0 && js_value <= MAX_INSTANCES) {
        instances_limit = js_value;
        return instances_limit;
    }

    env = getenv("QEMU_WASM64_TCG_MAX_INSTANCES");
    if (env && *env && qemu_strtou64(env, NULL, 0, &parsed) == 0 &&
        parsed > 0 && parsed <= MAX_INSTANCES) {
        instances_limit = parsed;
    }
    return instances_limit;
}

static void add_instance(wasm_tb_func tb_func, void *tb_ptr)
{
    instances[instances_end].tb_func = tb_func;
    instances[instances_end].tb_ptr = tb_ptr;
    set_info_local(tb_ptr, &(instances[instances_end]));
    instances_end  = (instances_end + 1) % INSTANCES_BUF_MAX;

    qatomic_inc(&instances_global);
}

static __thread int instance_pending_gc;
static __thread int instance_done_gc;

static void remove_old_instances(void)
{
    int num;
    if (instances_begin <= instances_end) {
        num = instances_end - instances_begin;
    } else {
        num = instances_end + (INSTANCES_BUF_MAX - instances_begin);
    }
    /* removes the half of the oldest instances in the buffer */
    num /= 2;
    for (int i = 0; i < num; i++) {
        EM_ASM({ removeFunction($0); }, instances[instances_begin].tb_func);
        instances[instances_begin].tb_ptr = NULL;
        instances_begin = (instances_begin + 1) % INSTANCES_BUF_MAX;
    }
    instance_pending_gc += num;
    qatomic_sub(&instances_global, num);
}

static bool can_add_instance(void)
{
    return qatomic_read(&instances_global) < get_max_instances();
}

static wasm_tb_func get_instance_from_tb(void *tb_ptr)
{
    struct WasmInstanceInfo *elm = get_info_local(tb_ptr);
    if (elm == NULL) {
        return NULL;
    }
    if (elm->tb_ptr != tb_ptr) {
        /*
         * This TB was instantiated before, but has been removed. Set counter to
         * the max value so that this will be instantiated.
         */
        set_counter_local(tb_ptr, get_instantiate_num());
        set_info_local(tb_ptr, NULL);
        return NULL;
    }
    return elm->tb_func;
}

enum {
    WASM64_TRACE_DISPATCH_MAX_TBS = 1,
    WASM64_TRACE_DISPATCH_NO_INSTANCE = 2,
    WASM64_TRACE_DISPATCH_HELPER_BOUNDARY = 3,
    WASM64_TRACE_DISPATCH_HOST_EVENT = 4,
    WASM64_TRACE_DISPATCH_EXIT = 5,
    WASM64_TRACE_DISPATCH_COLD_CHAIN = 6,
    WASM64_TRACE_DISPATCH_MAX_US = 7,
};

static bool wasm64_trace_runtime_dispatch(CPUArchState *env,
                                          uintptr_t *res_out)
{
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    (void)env;
    struct WasmTBHeader *entry_header;
    uint32_t min_hits;
    uint32_t max_tbs;
    uint32_t max_us;
    uint32_t ran = 0;
    uint32_t reason = WASM64_TRACE_DISPATCH_MAX_TBS;
    double started_ms = 0;

    if (!wasm64_trace_runtime_is_enabled()) {
        wasm64_trace_runtime_probe(WASM64_TRACE_RUNTIME_PROBE_DISABLED,
                                   NULL, false);
        return false;
    }
    if (!wasm64_trace_runtime_post_input_allowed()) {
        static __thread uint32_t post_input_probe_skip;

        if ((post_input_probe_skip++ & 1023) == 0) {
            wasm64_trace_runtime_probe(
                WASM64_TRACE_RUNTIME_PROBE_POST_INPUT_DISABLED, NULL, false);
        }
        return false;
    }
    if (!ctx.tb_ptr) {
        wasm64_trace_runtime_probe(WASM64_TRACE_RUNTIME_PROBE_NO_TB,
                                   NULL, false);
        return false;
    }

    entry_header = (struct WasmTBHeader *)ctx.tb_ptr;
    min_hits = wasm64_trace_configured_min_hits();
    if (entry_header->flags & WASM_TB_FLAG_TRACE_HELPER_BOUNDARY) {
        wasm64_trace_runtime_probe(
            WASM64_TRACE_RUNTIME_PROBE_HELPER_BOUNDARY, entry_header, false);
        return false;
    }
    if (!entry_header->trace_last_next_tb) {
        wasm64_trace_runtime_probe(WASM64_TRACE_RUNTIME_PROBE_NO_NEXT,
                                   entry_header, false);
        return false;
    }
    if (entry_header->trace_hot_count < min_hits) {
        wasm64_trace_runtime_probe(WASM64_TRACE_RUNTIME_PROBE_COLD,
                                   entry_header, false);
        return false;
    }

    max_tbs = wasm64_trace_configured_max_tbs();
    max_us = wasm64_trace_configured_max_us();
    if (max_tbs <= 1) {
        wasm64_trace_runtime_probe(
            WASM64_TRACE_RUNTIME_PROBE_MAX_TBS_DISABLED, entry_header, false);
        return false;
    }
    wasm64_trace_runtime_probe(WASM64_TRACE_RUNTIME_PROBE_START,
                               entry_header, false);
    if (max_us) {
        started_ms = emscripten_get_now();
    }

    while (ran < max_tbs) {
        void *from_tb = ctx.tb_ptr;
        struct WasmTBHeader *header = from_tb;
        wasm_tb_func tb_func;
        uintptr_t res;

        if (tcg_host_event_pending()) {
            reason = WASM64_TRACE_DISPATCH_HOST_EVENT;
            break;
        }
        if (header->flags & WASM_TB_FLAG_TRACE_HELPER_BOUNDARY) {
            reason = WASM64_TRACE_DISPATCH_HELPER_BOUNDARY;
            break;
        }
        tb_func = get_instance_from_tb(from_tb);
        if (!tb_func) {
            if (!wasm64_trace_compile_missing_is_enabled() ||
                !can_add_instance() || tcg_instantiate_budget_reached()) {
                reason = WASM64_TRACE_DISPATCH_NO_INSTANCE;
                wasm64_trace_runtime_probe(
                    WASM64_TRACE_RUNTIME_PROBE_NO_INSTANCE, header, false);
                break;
            }
            tb_func = (wasm_tb_func)instantiate_wasm(header->wasm_ptr,
                                                     header->wasm_size,
                                                     header->import_ptr,
                                                     header->import_size,
                                                     header->import_name_ptr,
                                                     header->import_name_size);
            add_instance(tb_func, from_tb);
            wasm64_trace_runtime_probe(
                WASM64_TRACE_RUNTIME_PROBE_INSTANTIATED, header, true);
        }

        ctx.same_tb_loop_budget =
            get_effective_tcg_same_tb_loop_budget_for_tb(from_tb);
        ctx.same_tb_loop_count = 0;
        ctx.do_init = 1;
        wasm64_trace_record_exec(from_tb);
        tcg_wasm64_op_stats_wasm_exec(from_tb);
        res = call_wasm_tb(tb_func, &ctx);
        wasm64_qemu_ldst_stats_sync();
        *res_out = res;
        ran++;

        if (ctx.same_tb_loop_count) {
            wasm64_report_same_tb_loop(
                from_tb, ctx.same_tb_loop_count,
                WASM64_PARTIAL_RESUME_ROUTE_TRACE_RUNTIME);
            ctx.same_tb_loop_count = 0;
        }
        if (res == WASM64_TB_RESUME_CURRENT &&
            wasm64_partial_resume_stats_is_enabled()) {
            uint32_t state_flags = wasm64_tcg_resume_state_flags(
                ctx.tb_ptr, from_tb, res, ctx.do_init);

            wasm64_partial_resume_js_stats(
                WASM64_PARTIAL_RESUME_ROUTE_TRACE_RUNTIME, from_tb,
                ctx.tb_ptr, (void *)tb_func, ran, max_tbs, 0, 0,
                (uint32_t)res, state_flags,
                wasm64_tb_helper_access_flags(from_tb));
        }
        if (!ctx.tb_ptr) {
            reason = WASM64_TRACE_DISPATCH_EXIT;
            *res_out = res;
            if (wasm64_trace_stats_is_enabled()) {
                wasm64_trace_dispatch_js_stats(ran, reason);
            }
            return true;
        }
        if (ctx.tb_ptr != from_tb) {
            wasm64_trace_record_transition(
                from_tb, ctx.tb_ptr, WASM64_TRACE_SOURCE_WASM_NEXT);
        }
        if (res == WASM64_TB_RESUME_CURRENT && ctx.tb_ptr == from_tb) {
            *res_out = res;
            continue;
        }
        if (!wasm64_trace_tb_is_hot((struct WasmTBHeader *)ctx.tb_ptr)) {
            reason = WASM64_TRACE_DISPATCH_COLD_CHAIN;
            break;
        }
        if (max_us && (emscripten_get_now() - started_ms) * 1000 >= max_us) {
            reason = WASM64_TRACE_DISPATCH_MAX_US;
            break;
        }
        *res_out = res;
    }

    if (!ran) {
        return false;
    }
    if (ran >= max_tbs) {
        reason = WASM64_TRACE_DISPATCH_MAX_TBS;
    }
    if (wasm64_trace_stats_is_enabled()) {
        wasm64_trace_dispatch_js_stats(ran, reason);
    }
    return true;
#else
    (void)env;
    (void)res_out;
    return false;
#endif
}

static void check_gc_completion(void)
{
    if (instance_done_gc > 0) {
        if (instance_done_gc <= instance_pending_gc) {
            instance_pending_gc -= instance_done_gc;
        } else {
            instance_pending_gc = 0;
        }
        instance_done_gc = 0;
    }
}

EM_JS_PRE(void, init_wasm_js, (void *instance_done_gc),
{
    Module.__wasm_tb = {
        inst_gc_registry: new FinalizationRegistry((i) => {
            if (i == "tbinstance") {
                const memory_v = new DataView(HEAP8.buffer);
                let v = memory_v.getInt32(DEC_PTR(instance_done_gc), true);
                memory_v.setInt32(DEC_PTR(instance_done_gc), v + 1, true);
            }
        })
    };
});

#define MAX_EXEC_NUM 50000
static __thread int exec_cnt = MAX_EXEC_NUM;
static inline void trysleep(void)
{
    /*
     * Even during running TBs continuously, try to return the control
     * to the browser periodically and allow browsers doing tasks.
     */
    if (tcg_yield_interval_reached()) {
        emscripten_sleep(0);
        check_gc_completion();
        return;
    }
    if (--exec_cnt == 0) {
        if (!can_add_instance()) {
            emscripten_sleep(0);
            check_gc_completion();
        }
        exec_cnt = MAX_EXEC_NUM;
    }
}

static int thread_idx_max;

static void init_wasm(void)
{
    thread_idx = qatomic_fetch_inc(&thread_idx_max);
    wasm64_instantiate_num = -1;
    tcg_wasm64_op_stats_sync_env();
    ctx.stack = g_malloc(TCG_STATIC_CALL_ARGS_SIZE + TCG_STATIC_FRAME_SIZE);
    ctx.buf128 = g_malloc(16);
    ctx.tci_tb_ptr = (uint32_t *)&tci_tb_ptr;
    init_wasm_js(&instance_done_gc);
    wasm64_tcg_op_selftest();
}

static __thread bool initdone;

uintptr_t tcg_qemu_tb_exec(CPUArchState *env, const void *v_tb_ptr)
{
    if (!initdone) {
        init_wasm();
        initdone = true;
    }
    wasm64_tcg_debug_stage(10);
    ctx.env = env;
    ctx.tb_ptr = (void *)v_tb_ptr;
    ctx.do_init = 1;
    while (true) {
        void *called_tb_ptr = ctx.tb_ptr;
        bool followup_pending = wasm64_superblock_resume_followup_pending;
        void *followup_prev_from_tb = wasm64_superblock_resume_followup_from_tb;
        void *followup_resume_tb = wasm64_superblock_resume_followup_tb;
        void *followup_prev_func = wasm64_superblock_resume_followup_func;
        uint32_t followup_prev_chain_len =
            wasm64_superblock_resume_followup_chain_len;
        uint32_t followup_prev_actual_tbs =
            wasm64_superblock_resume_followup_actual_tbs;
        uint32_t followup_prev_state_flags =
            wasm64_superblock_resume_followup_state_flags;
        uint32_t followup_prev_helper_flags =
            wasm64_superblock_resume_followup_helper_flags;
        uint32_t followup_route = 0;
        uint32_t followup_route_flags = 0;
        void *followup_entry_next_tb = NULL;
        void *followup_entry_instance_func = NULL;
        void *followup_entry_superblock_func = NULL;
        uint32_t followup_entry_trace_hot_count = 0;
        int32_t followup_entry_counter = 0;
        uint32_t followup_entry_header_flags = 0;
        uint32_t followup_entry_superblock_chain_len = 0;
        uint32_t followup_entry_superblock_helper_flags = 0;
        uint32_t followup_entry_superblock_negative_until_hot_count = 0;
        uint32_t followup_entry_min_hits = 0;
        uint32_t followup_entry_min_exec_tbs = 0;
        void *followup_entry_next_next_tb = NULL;
        void *followup_entry_next_instance_func = NULL;
        uint32_t followup_entry_next_trace_hot_count = 0;
        uint32_t followup_entry_next_header_flags = 0;
        uint32_t followup_entry_next_helper_flags = 0;
        uint32_t followup_entry_next_load_helper_count = 0;
        uint32_t followup_entry_next_store_helper_count = 0;
        uint32_t followup_entry_next_other_helper_count = 0;
        uint32_t followup_entry_next_first_helper_kind = 0;
        uint32_t followup_entry_next_last_helper_kind = 0;
        uint64_t followup_entry_pc = 0;
        uint64_t followup_final_pc = 0;
        bool followup_report = false;

        if (followup_pending) {
            wasm64_superblock_resume_followup_pending = false;
            followup_report =
                wasm64_superblock_resume_followup_stats_is_enabled();
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
            followup_entry_pc = wasm64_i386_pc64(env);
#endif
            if (followup_resume_tb == called_tb_ptr) {
                followup_route_flags |= 1;
            }
            if (followup_report && called_tb_ptr) {
                struct WasmTBHeader *followup_entry_header =
                    (struct WasmTBHeader *)called_tb_ptr;
                struct WasmInstanceInfo *followup_entry_info =
                    get_info_local(called_tb_ptr);

                followup_entry_next_tb =
                    followup_entry_header->trace_last_next_tb;
                if (followup_entry_info &&
                    followup_entry_info->tb_ptr == called_tb_ptr) {
                    followup_entry_instance_func =
                        (void *)followup_entry_info->tb_func;
                }
                followup_entry_superblock_func =
                    (void *)followup_entry_header->superblock_func;
                followup_entry_trace_hot_count =
                    followup_entry_header->trace_hot_count;
                followup_entry_counter = get_counter_local(called_tb_ptr);
                followup_entry_header_flags = followup_entry_header->flags;
                followup_entry_superblock_chain_len =
                    followup_entry_header->superblock_chain_len;
                followup_entry_superblock_helper_flags =
                    followup_entry_header->superblock_helper_access_flags;
                followup_entry_superblock_negative_until_hot_count =
                    followup_entry_header->superblock_negative_until_hot_count;
                followup_entry_min_hits = wasm64_trace_configured_min_hits();
                followup_entry_min_exec_tbs =
                    wasm64_superblock_exec_configured_min_tbs();
                if (followup_entry_next_tb) {
                    struct WasmTBHeader *followup_next_header =
                        (struct WasmTBHeader *)followup_entry_next_tb;
                    struct WasmInstanceInfo *followup_next_info =
                        get_info_local(followup_entry_next_tb);

                    followup_entry_next_next_tb =
                        followup_next_header->trace_last_next_tb;
                    if (followup_next_info &&
                        followup_next_info->tb_ptr == followup_entry_next_tb) {
                        followup_entry_next_instance_func =
                            (void *)followup_next_info->tb_func;
                    }
                    followup_entry_next_trace_hot_count =
                        followup_next_header->trace_hot_count;
                    followup_entry_next_header_flags =
                        followup_next_header->flags;
                    followup_entry_next_helper_flags =
                        wasm64_tb_helper_access_flags(followup_entry_next_tb);
                    wasm64_tb_helper_import_summary(
                        followup_entry_next_tb,
                        &followup_entry_next_load_helper_count,
                        &followup_entry_next_store_helper_count,
                        &followup_entry_next_other_helper_count,
                        &followup_entry_next_first_helper_kind,
                        &followup_entry_next_last_helper_kind);
                }
            }
        }

        trysleep();
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        if (tcg_runtime_tb_budget_reached()) {
            if (followup_report) {
                uint32_t followup_state_flags =
                    wasm64_tcg_resume_state_flags(ctx.tb_ptr, called_tb_ptr, 0,
                                                  ctx.do_init);

                wasm64_superblock_resume_followup_js_stats(
                    followup_prev_from_tb, followup_resume_tb, called_tb_ptr,
                    ctx.tb_ptr, followup_prev_func,
                    WASM64_PARTIAL_RESUME_ROUTE_RUNTIME_BUDGET,
                    followup_route_flags, followup_prev_chain_len,
                    followup_prev_actual_tbs, 0, followup_state_flags,
                    followup_prev_state_flags, followup_prev_helper_flags,
                    wasm64_tb_helper_access_flags(called_tb_ptr),
                    followup_entry_next_tb, followup_entry_instance_func,
                    followup_entry_superblock_func,
                    followup_entry_trace_hot_count, followup_entry_counter,
                    followup_entry_header_flags,
                    followup_entry_superblock_chain_len,
                    followup_entry_superblock_helper_flags,
                    followup_entry_superblock_negative_until_hot_count,
                    followup_entry_min_hits, followup_entry_min_exec_tbs,
                    followup_entry_next_next_tb,
                    followup_entry_next_instance_func,
                    followup_entry_next_trace_hot_count,
                    followup_entry_next_header_flags,
                    followup_entry_next_helper_flags,
                    followup_entry_next_load_helper_count,
                    followup_entry_next_store_helper_count,
                    followup_entry_next_other_helper_count,
                    followup_entry_next_first_helper_kind,
                    followup_entry_next_last_helper_kind,
                    followup_entry_pc, followup_entry_pc);
            }
            return tcg_runtime_request_exit(env, ctx.tb_ptr);
        }
#endif
        uintptr_t res;
        bool called_wasm = false;
        bool normal_tb_executed = false;
        bool trace_dispatched = false;
        bool superblock_dispatched = false;
        uint32_t normal_tb_kind = 0;
        int current_cpl = 0;
        void *route_entry_tb = ctx.tb_ptr;
        wasm64_postdiff_state_contract_sample(env, route_entry_tb, 1);
#if defined(TARGET_I386)
        current_cpl = env->hflags & HF_CPL_MASK;
#endif
        bool header_requires_wasm =
            wasm64_tb_requires_wasm(ctx.tb_ptr);
        bool force_tci = !header_requires_wasm &&
                         (wasm64_post_input_force_tci_active(current_cpl) ||
                          wasm64_post_input_force_tci_for_tb(ctx.tb_ptr) ||
                          wasm64_tci_pc_range_enabled(env));
        wasm_tb_func tb_func = force_tci ? NULL : get_instance_from_tb(ctx.tb_ptr);
        bool requires_wasm = !force_tci && header_requires_wasm;
        bool trace_entry = wasm64_tci_trace_enabled_for_tb(env);
        int32_t trace_counter = trace_entry ? get_counter_local(ctx.tb_ptr) : 0;

        ctx.same_tb_loop_budget =
            get_effective_tcg_same_tb_loop_budget_for_tb(ctx.tb_ptr);
        ctx.same_tb_loop_count = 0;
        if (!force_tci && wasm64_superblock_dispatch(env, &res)) {
            wasm64_late_route_bucket_record(
                route_entry_tb, WASM64_LATE_ROUTE_SUPERBLOCK);
            superblock_dispatched = true;
            trace_dispatched = true;
            followup_route = WASM64_PARTIAL_RESUME_ROUTE_SUPERBLOCK;
        } else if (!force_tci && wasm64_trace_runtime_dispatch(env, &res)) {
            /* Trace dispatcher executed one or more Wasm TBs. */
            wasm64_late_route_bucket_record(
                route_entry_tb, WASM64_LATE_ROUTE_TRACE_RUNTIME);
            trace_dispatched = true;
            followup_route = WASM64_PARTIAL_RESUME_ROUTE_TRACE_RUNTIME;
        } else if (force_tci) {
            if (trace_entry) {
                wasm64_tci_trace_event(env, 20, INDEX_op_call, 0, 0, 0, 0,
                                       trace_counter, 0, 0, 5);
            }
            wasm64_tcg_debug_stage(34);
            called_tb_ptr = ctx.tb_ptr;
            wasm64_late_route_bucket_record(
                called_tb_ptr, WASM64_LATE_ROUTE_FORCE_TCI);
            wasm64_trace_record_exec(ctx.tb_ptr);
            res = tcg_qemu_tb_exec_tci(env);
            normal_tb_executed = true;
            normal_tb_kind = 1;
            followup_route =
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
        } else if (tb_func) {
            /*
             * Call the Wasm instance
             */
            if (trace_entry) {
                wasm64_tci_trace_event(env, 20, INDEX_op_call, 0, 0, 0, 0,
                                       trace_counter, 0, 0, 2);
            }
            wasm64_tcg_debug_stage(30);
            tcg_wasm64_op_stats_wasm_exec(ctx.tb_ptr);
            called_tb_ptr = ctx.tb_ptr;
            wasm64_late_route_bucket_record(
                called_tb_ptr, WASM64_LATE_ROUTE_WASM_INSTANCE);
            if (wasm64_late_route_force_tci_should_force(
                    called_tb_ptr, WASM64_LATE_ROUTE_WASM_INSTANCE)) {
                wasm64_late_route_bucket_record(
                    called_tb_ptr, WASM64_LATE_ROUTE_FORCE_TCI);
                wasm64_trace_record_exec(ctx.tb_ptr);
                res = tcg_qemu_tb_exec_tci(env);
                normal_tb_executed = true;
                normal_tb_kind = 1;
                followup_route =
                    WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
                goto normal_tb_done;
            }
            if (wasm64_late_route_control_should_exit(
                    called_tb_ptr, WASM64_LATE_ROUTE_WASM_INSTANCE)) {
                return tcg_runtime_request_exit(env, ctx.tb_ptr);
            }
            wasm64_trace_record_exec(ctx.tb_ptr);
            called_wasm = true;
            res = call_wasm_tb(tb_func, &ctx);
            wasm64_qemu_ldst_stats_sync();
            normal_tb_executed = true;
            normal_tb_kind = 2;
            followup_route =
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
        } else if (!requires_wasm && !inc_counter(ctx.tb_ptr)) {
            /*
             * Run it on TCI because the counter value is small
             */
            if (trace_entry) {
                wasm64_tci_trace_event(env, 20, INDEX_op_call, 0, 0, 0, 0,
                                       trace_counter, 0, 0, 1);
            }
            wasm64_tcg_debug_stage(31);
            called_tb_ptr = ctx.tb_ptr;
            wasm64_late_route_bucket_record(
                called_tb_ptr, WASM64_LATE_ROUTE_TCI_COUNTER);
            wasm64_trace_record_exec(ctx.tb_ptr);
            res = tcg_qemu_tb_exec_tci(env);
            normal_tb_executed = true;
            normal_tb_kind = 3;
            followup_route =
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
        } else if (!can_add_instance() && !requires_wasm) {
            /*
             * Too many instances has been created, try removing older
             * instances and keep running this TB on TCI
             */
            remove_old_instances();
            check_gc_completion();
            if (trace_entry) {
                wasm64_tci_trace_event(env, 20, INDEX_op_call, 0, 0, 0, 0,
                                       trace_counter, 0, 0, 4);
            }
            wasm64_tcg_debug_stage(32);
            called_tb_ptr = ctx.tb_ptr;
            wasm64_late_route_bucket_record(
                called_tb_ptr, WASM64_LATE_ROUTE_TCI_GC);
            wasm64_trace_record_exec(ctx.tb_ptr);
            res = tcg_qemu_tb_exec_tci(env);
            normal_tb_executed = true;
            normal_tb_kind = 4;
            followup_route =
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
        } else {
            /*
             * Instantiate and run the Wasm module
             */
            struct WasmTBHeader *header = (struct WasmTBHeader *)ctx.tb_ptr;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            if (tcg_instantiate_budget_reached()) {
                if (followup_report) {
                    uint32_t followup_state_flags =
                        wasm64_tcg_resume_state_flags(ctx.tb_ptr, called_tb_ptr,
                                                      0, ctx.do_init);

                    wasm64_superblock_resume_followup_js_stats(
                        followup_prev_from_tb, followup_resume_tb,
                        called_tb_ptr, ctx.tb_ptr, followup_prev_func,
                        WASM64_PARTIAL_RESUME_ROUTE_INSTANTIATE_BUDGET,
                        followup_route_flags, followup_prev_chain_len,
                        followup_prev_actual_tbs, 0, followup_state_flags,
                        followup_prev_state_flags, followup_prev_helper_flags,
                        wasm64_tb_helper_access_flags(called_tb_ptr),
                        followup_entry_next_tb, followup_entry_instance_func,
                        followup_entry_superblock_func,
                        followup_entry_trace_hot_count, followup_entry_counter,
                        followup_entry_header_flags,
                        followup_entry_superblock_chain_len,
                        followup_entry_superblock_helper_flags,
                        followup_entry_superblock_negative_until_hot_count,
                        followup_entry_min_hits, followup_entry_min_exec_tbs,
                        followup_entry_next_next_tb,
                        followup_entry_next_instance_func,
                        followup_entry_next_trace_hot_count,
                        followup_entry_next_header_flags,
                        followup_entry_next_helper_flags,
                        followup_entry_next_load_helper_count,
                        followup_entry_next_store_helper_count,
                        followup_entry_next_other_helper_count,
                        followup_entry_next_first_helper_kind,
                        followup_entry_next_last_helper_kind,
                        followup_entry_pc, followup_entry_pc);
                }
                return tcg_runtime_request_exit(env, ctx.tb_ptr);
            }
#endif
            if (trace_entry) {
                wasm64_tci_trace_event(env, 20, INDEX_op_call, 0, 0, 0, 0,
                                       trace_counter, 0, 0, 3);
            }
            wasm64_late_route_bucket_record(
                ctx.tb_ptr, WASM64_LATE_ROUTE_INSTANTIATE_WASM);
            tb_func = (wasm_tb_func)instantiate_wasm(header->wasm_ptr,
                                                     header->wasm_size,
                                                     header->import_ptr,
                                                     header->import_size,
                                                     header->import_name_ptr,
                                                     header->import_name_size);
            add_instance(tb_func, ctx.tb_ptr);
            wasm64_tcg_debug_stage(33);
            tcg_wasm64_op_stats_wasm_exec(ctx.tb_ptr);
            called_tb_ptr = ctx.tb_ptr;
            wasm64_trace_record_exec(ctx.tb_ptr);
            called_wasm = true;
            res = call_wasm_tb(tb_func, &ctx);
            wasm64_qemu_ldst_stats_sync();
            normal_tb_executed = true;
            normal_tb_kind = 5;
            followup_route =
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind;
        }
normal_tb_done:
        wasm64_tcg_debug_stage(40);
        if (normal_tb_executed) {
            uint32_t post873_route_flags = 0;

            wasm64_postdiff_state_contract_sample(env, called_tb_ptr, 2);
            if (trace_dispatched) {
                post873_route_flags |= 2;
            }
            if (superblock_dispatched) {
                post873_route_flags |= 4;
            }
            post873_route_flags |= 8;
            if (called_wasm) {
                post873_route_flags |= 16;
            }
            wasm64_post873_tb_exit_edge_trace_sample(
                env, called_tb_ptr, ctx.tb_ptr,
                called_wasm ? (void *)tb_func : NULL, followup_route,
                post873_route_flags, res, ctx.same_tb_loop_count,
                ctx.same_tb_loop_budget);
        }
        if (ctx.same_tb_loop_count) {
            wasm64_report_same_tb_loop(
                called_tb_ptr, ctx.same_tb_loop_count, followup_route);
            ctx.same_tb_loop_count = 0;
        }
        if (normal_tb_executed && res == WASM64_TB_RESUME_CURRENT &&
            wasm64_partial_resume_stats_is_enabled()) {
            uint32_t normal_tb_flags = wasm64_tcg_resume_state_flags(
                ctx.tb_ptr, called_tb_ptr, res, ctx.do_init);

            if (called_wasm) {
                normal_tb_flags |= 64;
            }
            wasm64_partial_resume_js_stats(
                WASM64_PARTIAL_RESUME_ROUTE_NORMAL_BASE + normal_tb_kind,
                called_tb_ptr, ctx.tb_ptr, called_wasm ? (void *)tb_func : NULL,
                normal_tb_kind, 0, 0, 0, (uint32_t)res, normal_tb_flags,
                wasm64_tb_helper_access_flags(called_tb_ptr));
        }
        if (called_wasm && ctx.tb_ptr && ctx.tb_ptr != called_tb_ptr) {
            wasm64_trace_record_transition(
                called_tb_ptr, ctx.tb_ptr, WASM64_TRACE_SOURCE_WASM_NEXT);
            if (wasm64_trace_runtime_dispatch(env, &res)) {
                trace_dispatched = true;
            }
        }
        if (followup_report) {
            uint32_t followup_state_flags =
                wasm64_tcg_resume_state_flags(ctx.tb_ptr, called_tb_ptr, res,
                                              ctx.do_init);
            void *followup_func = called_wasm ? (void *)tb_func : NULL;

            if (trace_dispatched) {
                followup_route_flags |= 2;
            }
            if (superblock_dispatched) {
                followup_route_flags |= 4;
            }
            if (normal_tb_executed) {
                followup_route_flags |= 8;
            }
            if (called_wasm) {
                followup_route_flags |= 16;
                followup_state_flags |= 64;
            }
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && \
    defined(TARGET_I386)
            followup_final_pc = wasm64_i386_pc64(env);
#else
            followup_final_pc = followup_entry_pc;
#endif
            wasm64_superblock_resume_followup_js_stats(
                followup_prev_from_tb, followup_resume_tb, called_tb_ptr,
                ctx.tb_ptr, followup_func, followup_route,
                followup_route_flags, followup_prev_chain_len,
                followup_prev_actual_tbs, (uint32_t)res,
                followup_state_flags, followup_prev_state_flags,
                followup_prev_helper_flags,
                wasm64_tb_helper_access_flags(called_tb_ptr),
                followup_entry_next_tb, followup_entry_instance_func,
                followup_entry_superblock_func,
                followup_entry_trace_hot_count, followup_entry_counter,
                followup_entry_header_flags,
                followup_entry_superblock_chain_len,
                followup_entry_superblock_helper_flags,
                followup_entry_superblock_negative_until_hot_count,
                followup_entry_min_hits, followup_entry_min_exec_tbs,
                followup_entry_next_next_tb,
                followup_entry_next_instance_func,
                followup_entry_next_trace_hot_count,
                followup_entry_next_header_flags,
                followup_entry_next_helper_flags,
                followup_entry_next_load_helper_count,
                followup_entry_next_store_helper_count,
                followup_entry_next_other_helper_count,
                followup_entry_next_first_helper_kind,
                followup_entry_next_last_helper_kind,
                followup_entry_pc, followup_final_pc);
        }
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        if (wasm64_tcg_boundary_trace_should_sample()) {
            void *expected_next_tb = NULL;
            uint32_t boundary_route_flags = 0;
            uint32_t boundary_state_flags =
                wasm64_tcg_resume_state_flags(ctx.tb_ptr, called_tb_ptr, res,
                                              ctx.do_init);
            uint64_t boundary_entry_pc = 0;
            uint64_t boundary_to_pc = 0;
            uint64_t boundary_expected_next_pc = 0;
            uint64_t boundary_final_pc = 0;

            if (trace_dispatched) {
                boundary_route_flags |= 2;
            }
            if (superblock_dispatched) {
                boundary_route_flags |= 4;
            }
            if (normal_tb_executed) {
                boundary_route_flags |= 8;
            }
            if (called_wasm) {
                boundary_route_flags |= 16;
                boundary_state_flags |= 64;
            }
            if (called_tb_ptr) {
                struct WasmTBHeader *called_header =
                    (struct WasmTBHeader *)called_tb_ptr;

                boundary_entry_pc = called_header->guest_pc;
                expected_next_tb = called_header->trace_last_next_tb;
                if (expected_next_tb) {
                    boundary_expected_next_pc =
                        ((struct WasmTBHeader *)expected_next_tb)->guest_pc;
                }
            }
            if (ctx.tb_ptr) {
                boundary_to_pc = ((struct WasmTBHeader *)ctx.tb_ptr)->guest_pc;
            }
            if (res == WASM64_TB_RESUME_CURRENT && ctx.tb_ptr &&
                expected_next_tb) {
                boundary_state_flags |=
                    ctx.tb_ptr == expected_next_tb ? 128 : 256;
            }
#if defined(TARGET_I386)
            boundary_final_pc = wasm64_i386_pc64(env);
#else
            boundary_final_pc = boundary_to_pc;
#endif
            wasm64_tcg_boundary_trace_js_stats(
                followup_route, boundary_route_flags, called_tb_ptr,
                ctx.tb_ptr, expected_next_tb,
                called_wasm ? (void *)tb_func : NULL, (uint32_t)res,
                boundary_state_flags, wasm64_tb_helper_access_flags(called_tb_ptr),
                wasm64_tb_helper_access_flags(ctx.tb_ptr), boundary_entry_pc,
                boundary_to_pc, boundary_expected_next_pc, boundary_final_pc);
        }
        if (normal_tb_executed &&
            wasm64_superblock_inline_helper_rearm_boundary_enabled()) {
            uint32_t normal_tb_flags = 0;
            if (!ctx.tb_ptr) {
                normal_tb_flags |= 1;
            } else if (ctx.tb_ptr == called_tb_ptr) {
                normal_tb_flags |= 2;
            } else {
                normal_tb_flags |= 4;
            }
            if (res == WASM64_TB_RESUME_CURRENT) {
                normal_tb_flags |= 8;
            }
            if (ctx.do_init) {
                normal_tb_flags |= 16;
            }
            if (called_wasm) {
                normal_tb_flags |= 64;
            }
            wasm64_superblock_inline_helper_revalidation_boundary(
                normal_tb_kind, normal_tb_flags);
        }
#endif
        if (!ctx.tb_ptr) {
            return res;
        }
        if ((!trace_dispatched || superblock_dispatched) &&
            res == WASM64_TB_RESUME_CURRENT &&
            ctx.tb_ptr == called_tb_ptr) {
            continue;
        }
        ctx.do_init = 1;
    }
}
