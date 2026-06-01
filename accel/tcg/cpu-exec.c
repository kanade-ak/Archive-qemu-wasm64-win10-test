/*
 *  emulator main execution loop
 *
 *  Copyright (c) 2003-2005 Fabrice Bellard
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/qemu-print.h"
#include "qapi/error.h"
#include "qapi/type-helpers.h"
#include "hw/core/cpu.h"
#include "accel/tcg/cpu-ops.h"
#include "accel/tcg/helper-retaddr.h"
#include "trace.h"
#include "disas/disas.h"
#include "exec/cpu-common.h"
#include "exec/cpu-interrupt.h"
#include "exec/page-protection.h"
#include "exec/mmap-lock.h"
#include "exec/translation-block.h"
#include "tcg/tcg.h"
#include "qemu/atomic.h"
#include "qemu/rcu.h"
#include "exec/log.h"
#include "qemu/main-loop.h"
#include "exec/icount.h"
#include "exec/replay-core.h"
#include "system/tcg.h"
#include "exec/helper-proto-common.h"
#include "tcg-accel-ops.h"
#include "tb-jmp-cache.h"
#include "tb-hash.h"
#include "tb-context.h"
#include "tb-internal.h"
#include "internal-common.h"
static vaddr log_pc(CPUState *cpu, const TranslationBlock *tb);

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
#include <emscripten/em_js.h>

EM_JS(void, browser_tcg_exec_trace_stats,
      (int event, uint64_t start_pc, uint64_t tb_pc, uintptr_t tb_ptr,
       uintptr_t ret, uint64_t post_pc, int tb_exit), {
    const toNumber = value => typeof value === 'bigint' ? Number(value) : value;
    const toHex = (value, bits = 0) => {
      let raw = typeof value === 'bigint' ? value : BigInt(Number(value) >>> 0);
      if (bits > 0) {
        const mask = (1n << BigInt(bits)) - 1n;
        raw &= mask;
      }
      return '0x' + raw.toString(16);
    };
    const stats = globalThis.__qemuWasm64ExecTrace ||
      (globalThis.__qemuWasm64ExecTrace = {
        total: 0,
        events: [],
        last: [],
      });
    const sample = {
      event: Number(event) | 0,
      startPc: Number(toNumber(start_pc)) >>> 0,
      startPcHex: toHex(start_pc, 64),
      tbPc: Number(toNumber(tb_pc)) >>> 0,
      tbPcHex: toHex(tb_pc, 64),
      postPc: Number(toNumber(post_pc)) >>> 0,
      postPcHex: toHex(post_pc, 64),
      tbPtr: toHex(tb_ptr),
      ret: toHex(ret),
      tbExit: Number(tb_exit) | 0,
      at: Date.now(),
    };
    stats.total++;
    if (sample.event === 1) {
      stats.entryTotal = (stats.entryTotal || 0) + 1;
      const counts = stats.byStartPcHex || (stats.byStartPcHex = {});
      const unique = stats.uniqueStartPcHex || 0;
      if (counts[sample.startPcHex] !== undefined) {
        counts[sample.startPcHex]++;
      } else if (unique < 8192) {
        counts[sample.startPcHex] = 1;
        stats.uniqueStartPcHex = unique + 1;
      } else {
        stats.droppedUniqueStartPcHex =
          (stats.droppedUniqueStartPcHex || 0) + 1;
      }
    }
    if (stats.events.length < 512) {
      stats.events.push(sample);
    }
    stats.last.push(sample);
    if (stats.last.length > 256) {
      stats.last.shift();
    }
    if (!stats.firstBadPost &&
        sample.postPc >= 0x80000000 && sample.postPc < 0xff000000) {
      stats.firstBadPost = sample;
      stats.beforeFirstBadPost = stats.previous || null;
      stats.beforeFirstBadPostWindow = stats.last.slice();
    }
    stats.previous = sample;
});

EM_JS(int, browser_tcg_exec_trace_js_enabled, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env.QEMU_WASM64_EXEC_TRACE;
    return raw && !/^(0|false|off|no)$/i.test(String(raw)) ? 1 : 0;
});

EM_JS(int, browser_tcg_exec_trace_js_all_enabled, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env.QEMU_WASM64_EXEC_TRACE;
    return /^(all|full|2)$/i.test(String(raw || "")) ? 1 : 0;
});

EM_JS(int32_t, browser_tcg_exec_js_int_env, (const char *name), {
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

EM_JS(double, browser_tcg_exec_js_number_env, (const char *name), {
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
    return value;
});

EM_JS(int, browser_tcg_exec_js_string_env,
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

EM_JS(void, browser_tcg_short_pc_js_stats,
      (uint64_t pc, uint32_t old_cflags, uint32_t new_cflags,
       int max_insns, int source), {
    const toNumber = value => typeof value === 'bigint' ? Number(value) : value;
    const toHex = (value, bits = 0) => {
        let raw = typeof value === 'bigint' ? value : BigInt(Math.trunc(toNumber(value)));
        if (bits > 0) {
            const mask = (1n << BigInt(bits)) - 1n;
            raw &= mask;
        }
        return '0x' + raw.toString(16);
    };
    const stats = globalThis.__qemuWasm64ShortPcStats ||
        (globalThis.__qemuWasm64ShortPcStats = {
            total: 0,
            byPage: {},
            last: [],
        });
    const rawPc = typeof pc === 'bigint' ?
        BigInt.asUintN(64, pc) :
        BigInt.asUintN(64, BigInt(Math.trunc(toNumber(pc))));
    const page = '0x' + (rawPc & ~0xfffn).toString(16);
    stats.total++;
    stats.byPage[page] = (stats.byPage[page] || 0) + 1;
    stats.last.push({
        pc: toHex(pc, 64),
        page,
        oldCflags: Number(old_cflags) >>> 0,
        newCflags: Number(new_cflags) >>> 0,
        maxInsns: Number(max_insns) | 0,
        source: Number(source) | 0,
        at: Date.now(),
    });
    if (stats.last.length > 128) {
        stats.last.shift();
    }
});

EM_JS(void, browser_tcg_interrupt_js_stats,
      (int event, int mask, int handled, int exception_index), {
    const stats = globalThis.__qemuWasm64TcgInterruptStats ||
      (globalThis.__qemuWasm64TcgInterruptStats = {
        total: 0,
        pendingSeen: 0,
        targetCalls: 0,
        targetHandled: 0,
        targetIgnored: 0,
        recent: [],
      });
    const names = [
      'pendingSeen',
      'targetCalls',
      'targetHandled',
      'targetIgnored',
    ];
    const name = names[Number(event) | 0] || 'unknown';
    stats.total++;
    stats[name] = (stats[name] || 0) + 1;
    stats.last = {
      event: name,
      mask: Number(mask) | 0,
      handled: Number(handled) | 0,
      exceptionIndex: Number(exception_index) | 0,
      at: Date.now(),
    };
    const env = globalThis.__qemuWasm64Env || {};
    const recentTrace = /^(1|true|on|yes)$/i.test(
      String(env.QEMU_WASM64_INPUT_RECENT_TRACE || ""));
    stats.recent.push(stats.last);
    const maxRecent = recentTrace ? 4096 : 512;
    while (stats.recent.length > maxRecent) {
      stats.recent.shift();
    }
    if (!stats.byMask) {
      stats.byMask = {};
    }
    const key = String(Number(mask) | 0);
    stats.byMask[key] = (stats.byMask[key] || 0) + 1;
});

static void browser_tcg_interrupt_event(int event, int mask, int handled,
                                        CPUState *cpu)
{
    browser_tcg_interrupt_js_stats(event, mask, handled,
                                   cpu ? cpu->exception_index : 0);
}

#define BROWSER_TCG_SHORT_PC_MAX_RANGES 16

typedef struct BrowserTcgShortPcRange {
    vaddr low;
    vaddr high;
} BrowserTcgShortPcRange;

typedef struct BrowserTcgShortPcConfig {
    bool enabled;
    BrowserTcgShortPcRange ranges[BROWSER_TCG_SHORT_PC_MAX_RANGES];
    size_t nranges;
    int max_insns;
    bool has_no_goto;
    bool no_goto;
} BrowserTcgShortPcConfig;

#define BROWSER_TCG_AUTO_SHORT_PC_MAX 128

typedef struct BrowserTcgAutoShortPcConfig {
    int initialized;
    bool enabled;
    BrowserTcgShortPcRange learn_ranges[BROWSER_TCG_SHORT_PC_MAX_RANGES];
    size_t nlearn_ranges;
    vaddr pcs[BROWSER_TCG_AUTO_SHORT_PC_MAX];
    size_t npcs;
    int max_insns;
    bool no_goto;
    bool retry_on_learn;
} BrowserTcgAutoShortPcConfig;

static BrowserTcgAutoShortPcConfig browser_tcg_auto_short_pc;

void browser_tcg_auto_short_pc_note_load_first_mixed(vaddr pc);

static bool browser_tcg_parse_vaddr_env(const char *name, vaddr *out)
{
    const char *env;
    double js_value;
    uint64_t parsed;
    char js_buf[64];

    env = g_getenv(name);
    if (env && *env) {
        parsed = g_ascii_strtoull(env, NULL, 0);
        *out = (vaddr)parsed;
        return true;
    }

    if (browser_tcg_exec_js_string_env(name, js_buf, sizeof(js_buf)) > 0) {
        parsed = g_ascii_strtoull(js_buf, NULL, 0);
        *out = (vaddr)parsed;
        return true;
    }

    js_value = browser_tcg_exec_js_number_env(name);
    if (js_value >= 0) {
        *out = (vaddr)js_value;
        return true;
    }
    return false;
}

static bool browser_tcg_bool_env(const char *name, bool fallback)
{
    const char *env = g_getenv(name);
    int32_t js_value = browser_tcg_exec_js_int_env(name);

    if (js_value >= 0) {
        return js_value != 0;
    }
    if (env && *env) {
        return !g_regex_match_simple("^(0|false|off|no)$", env,
                                     G_REGEX_CASELESS, 0);
    }
    return fallback;
}

static void browser_tcg_short_pc_add_range(BrowserTcgShortPcConfig *config,
                                           vaddr low, vaddr high)
{
    if (low > high || config->nranges >= BROWSER_TCG_SHORT_PC_MAX_RANGES) {
        return;
    }
    config->ranges[config->nranges++] = (BrowserTcgShortPcRange) {
        .low = low,
        .high = high,
    };
    config->enabled = true;
}

static void browser_tcg_short_pc_parse_ranges(BrowserTcgShortPcConfig *config,
                                              const char *ranges)
{
    g_autofree char *copy = NULL;
    char *p;
    char *next;

    if (!ranges || !*ranges) {
        return;
    }

    copy = g_strdup(ranges);
    p = copy;
    while (p && *p) {
        char *sep;
        vaddr low;
        vaddr high;

        next = strpbrk(p, ",;");
        if (next) {
            *next++ = '\0';
        }
        while (*p && g_ascii_isspace(*p)) {
            p++;
        }
        sep = strstr(p, "..");
        if (sep) {
            *sep = '\0';
            sep += 2;
        } else {
            sep = strchr(p, '-');
            if (sep) {
                *sep++ = '\0';
            }
        }
        if (sep && *p && *sep) {
            low = (vaddr)g_ascii_strtoull(p, NULL, 0);
            high = (vaddr)g_ascii_strtoull(sep, NULL, 0);
            browser_tcg_short_pc_add_range(config, low, high);
        }
        p = next;
    }
}

static void browser_tcg_auto_short_pc_add_learn_range(
    BrowserTcgAutoShortPcConfig *config, vaddr low, vaddr high)
{
    if (low > high ||
        config->nlearn_ranges >= BROWSER_TCG_SHORT_PC_MAX_RANGES) {
        return;
    }
    config->learn_ranges[config->nlearn_ranges++] =
        (BrowserTcgShortPcRange) {
            .low = low,
            .high = high,
        };
}

static void browser_tcg_auto_short_pc_parse_learn_ranges(
    BrowserTcgAutoShortPcConfig *config, const char *ranges)
{
    BrowserTcgShortPcConfig parsed = { 0 };

    browser_tcg_short_pc_parse_ranges(&parsed, ranges);
    for (size_t i = 0; i < parsed.nranges; i++) {
        browser_tcg_auto_short_pc_add_learn_range(
            config, parsed.ranges[i].low, parsed.ranges[i].high);
    }
}

static bool browser_tcg_auto_short_pc_learn_range_allows(
    const BrowserTcgAutoShortPcConfig *config, vaddr pc)
{
    if (config->nlearn_ranges == 0) {
        return true;
    }
    for (size_t i = 0; i < config->nlearn_ranges; i++) {
        if (pc >= config->learn_ranges[i].low &&
            pc <= config->learn_ranges[i].high) {
            return true;
        }
    }
    return false;
}

static BrowserTcgShortPcConfig browser_tcg_short_pc_config(void)
{
    static gsize initialized;
    static BrowserTcgShortPcConfig config;

    if (g_once_init_enter(&initialized)) {
        vaddr low = 0;
        vaddr high = 0;
        int32_t max_insns;
        int32_t no_goto;
        const char *env;
        gint64 parsed;
        bool have_low;
        bool have_high;
        const char *ranges;
        char js_ranges[1024];

        have_low = browser_tcg_parse_vaddr_env(
            "QEMU_WASM64_TCG_SHORT_PC_LOW", &low);
        have_high = browser_tcg_parse_vaddr_env(
            "QEMU_WASM64_TCG_SHORT_PC_HIGH", &high);
        if (have_low && !have_high) {
            high = TARGET_PAGE_ALIGN(low + 1) - 1;
            have_high = true;
        }

        max_insns = browser_tcg_exec_js_int_env(
            "QEMU_WASM64_TCG_SHORT_PC_MAX_INSNS");
        env = g_getenv("QEMU_WASM64_TCG_SHORT_PC_MAX_INSNS");
        if (max_insns <= 0 && env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 0);
            if (parsed > 0 && parsed <= INT_MAX) {
                max_insns = parsed;
            }
        }
        if (max_insns <= 0) {
            max_insns = 1;
        } else if (max_insns > CF_COUNT_MASK) {
            max_insns = CF_COUNT_MASK;
        }

        no_goto = browser_tcg_exec_js_int_env(
            "QEMU_WASM64_TCG_SHORT_PC_NO_GOTO");
        env = g_getenv("QEMU_WASM64_TCG_SHORT_PC_NO_GOTO");
        if (no_goto < 0 && env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 0);
            if (parsed >= 0 && parsed <= INT_MAX) {
                no_goto = parsed;
            }
        }

        ranges = g_getenv("QEMU_WASM64_TCG_SHORT_PC_RANGES");
        browser_tcg_short_pc_parse_ranges(&config, ranges);
        if (!ranges || !*ranges) {
            if (browser_tcg_exec_js_string_env(
                    "QEMU_WASM64_TCG_SHORT_PC_RANGES", js_ranges,
                    sizeof(js_ranges)) > 0) {
                browser_tcg_short_pc_parse_ranges(&config, js_ranges);
            }
        }
        if (have_low && have_high) {
            browser_tcg_short_pc_add_range(&config, low, high);
        }
        config.max_insns = max_insns;
        config.has_no_goto = no_goto >= 0;
        config.no_goto = no_goto != 0;
        g_once_init_leave(&initialized, 1);
    }

    return config;
}

static BrowserTcgAutoShortPcConfig *browser_tcg_auto_short_pc_config(void)
{
    BrowserTcgAutoShortPcConfig *config = &browser_tcg_auto_short_pc;

    if (!config->initialized) {
        int32_t max_insns;
        const char *env;
        gint64 parsed;
        const char *learn_ranges;
        char js_learn_ranges[1024];

        config->initialized = 1;
        config->enabled = browser_tcg_bool_env(
            "QEMU_WASM64_TCG_AUTO_SHORT_LOAD_FIRST_MIXED", false);
        learn_ranges = g_getenv(
            "QEMU_WASM64_TCG_AUTO_SHORT_LEARN_RANGES");
        browser_tcg_auto_short_pc_parse_learn_ranges(config, learn_ranges);
        if (!learn_ranges || !*learn_ranges) {
            if (browser_tcg_exec_js_string_env(
                    "QEMU_WASM64_TCG_AUTO_SHORT_LEARN_RANGES",
                    js_learn_ranges, sizeof(js_learn_ranges)) > 0) {
                browser_tcg_auto_short_pc_parse_learn_ranges(
                    config, js_learn_ranges);
            }
        }
        max_insns = browser_tcg_exec_js_int_env(
            "QEMU_WASM64_TCG_AUTO_SHORT_MAX_INSNS");
        env = g_getenv("QEMU_WASM64_TCG_AUTO_SHORT_MAX_INSNS");
        if (max_insns <= 0 && env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 0);
            if (parsed > 0 && parsed <= INT_MAX) {
                max_insns = parsed;
            }
        }
        if (max_insns <= 0) {
            max_insns = 1;
        } else if (max_insns > CF_COUNT_MASK) {
            max_insns = CF_COUNT_MASK;
        }
        config->max_insns = max_insns;
        config->no_goto = browser_tcg_bool_env(
            "QEMU_WASM64_TCG_AUTO_SHORT_NO_GOTO", true);
        config->retry_on_learn = browser_tcg_bool_env(
            "QEMU_WASM64_TCG_AUTO_SHORT_RETRY_ON_LEARN", false);
    }
    return config;
}

static bool browser_tcg_auto_short_pc_retry_on_learn_enabled(void)
{
    BrowserTcgAutoShortPcConfig *config =
        browser_tcg_auto_short_pc_config();

    return config->enabled && config->retry_on_learn;
}

void browser_tcg_auto_short_pc_note_load_first_mixed(vaddr pc)
{
    BrowserTcgAutoShortPcConfig *config =
        browser_tcg_auto_short_pc_config();

    if (!config->enabled || !pc) {
        return;
    }
    if (!browser_tcg_auto_short_pc_learn_range_allows(config, pc)) {
        return;
    }
    for (size_t i = 0; i < config->npcs; i++) {
        if (config->pcs[i] == pc) {
            return;
        }
    }
    if (config->npcs >= BROWSER_TCG_AUTO_SHORT_PC_MAX) {
        return;
    }
    config->pcs[config->npcs++] = pc;
}

static void browser_tcg_short_pc_apply(vaddr pc, uint32_t *cflags, int source)
{
    BrowserTcgShortPcConfig config = browser_tcg_short_pc_config();
    uint32_t old_cflags;
    uint32_t new_cflags;
    bool matched = false;

    if (!config.enabled) {
        return;
    }
    for (size_t i = 0; i < config.nranges; i++) {
        if (pc >= config.ranges[i].low && pc <= config.ranges[i].high) {
            matched = true;
            break;
        }
    }
    if (!matched) {
        return;
    }

    old_cflags = *cflags;
    new_cflags = (old_cflags & ~CF_COUNT_MASK) | config.max_insns;
    if (config.has_no_goto) {
        if (config.no_goto) {
            new_cflags |= CF_NO_GOTO_TB | CF_NO_GOTO_PTR;
        } else {
            new_cflags &= ~(CF_NO_GOTO_TB | CF_NO_GOTO_PTR);
        }
    }
    *cflags = new_cflags;
    browser_tcg_short_pc_js_stats(pc, old_cflags, new_cflags,
                                  config.max_insns, source);
}

static bool browser_tcg_auto_short_pc_apply(vaddr pc, uint32_t *cflags,
                                            int source)
{
    BrowserTcgAutoShortPcConfig *config =
        browser_tcg_auto_short_pc_config();
    uint32_t old_cflags;
    uint32_t new_cflags;
    bool matched = false;

    if (!config->enabled) {
        return false;
    }
    for (size_t i = 0; i < config->npcs; i++) {
        if (config->pcs[i] == pc) {
            matched = true;
            break;
        }
    }
    if (!matched) {
        return false;
    }

    old_cflags = *cflags;
    new_cflags = (old_cflags & ~CF_COUNT_MASK) | config->max_insns;
    if (config->no_goto) {
        new_cflags |= CF_NO_GOTO_TB | CF_NO_GOTO_PTR;
    } else {
        new_cflags &= ~(CF_NO_GOTO_TB | CF_NO_GOTO_PTR);
    }
    *cflags = new_cflags;
    browser_tcg_short_pc_js_stats(pc, old_cflags, new_cflags,
                                  config->max_insns, source + 100);
    return new_cflags != old_cflags;
}

static bool browser_tcg_exec_trace_enabled(void)
{
    static int enabled = -1;
    const char *env;

    if (enabled >= 0) {
        return enabled;
    }

    enabled = browser_tcg_exec_trace_js_enabled();
    env = g_getenv("QEMU_WASM64_EXEC_TRACE");
    if (env && *env && !g_str_equal(env, "0")) {
        enabled = 1;
    }
    return enabled;
}

static bool browser_tcg_exec_trace_all_enabled(void)
{
    static int enabled = -1;
    const char *env;

    if (enabled >= 0) {
        return enabled;
    }

    enabled = browser_tcg_exec_trace_js_all_enabled();
    env = g_getenv("QEMU_WASM64_EXEC_TRACE");
    if (env && *env && g_regex_match_simple("^(all|full|2)$", env,
                                            G_REGEX_CASELESS, 0)) {
        enabled = 1;
    }
    return enabled;
}

static void browser_tcg_exec_trace_event(int event, CPUState *cpu,
                                         vaddr start_pc,
                                         const TranslationBlock *tb,
                                         uintptr_t ret, int tb_exit)
{
    vaddr post_pc;
    vaddr tb_pc;

    if (!browser_tcg_exec_trace_enabled()) {
        return;
    }

    post_pc = cpu->cc->get_pc ? cpu->cc->get_pc(cpu) : 0;
    tb_pc = tb ? log_pc(cpu, tb) : 0;

    if (browser_tcg_exec_trace_all_enabled() ||
        start_pc < 0x00100000 || start_pc >= 0x80000000 ||
        post_pc < 0x00100000 || post_pc >= 0x80000000) {
        browser_tcg_exec_trace_stats(event, start_pc, tb_pc,
                                     tb ? (uintptr_t)tb->tc.ptr : 0,
                                     ret, post_pc, tb_exit);
    }
}
#else
void browser_tcg_auto_short_pc_note_load_first_mixed(vaddr pc)
{
}

static bool browser_tcg_auto_short_pc_apply(vaddr pc, uint32_t *cflags,
                                            int source)
{
    return false;
}

static bool browser_tcg_auto_short_pc_retry_on_learn_enabled(void)
{
    return false;
}

static void browser_tcg_exec_trace_event(int event, CPUState *cpu,
                                         vaddr start_pc,
                                         const TranslationBlock *tb,
                                         uintptr_t ret, int tb_exit)
{
}

static void browser_tcg_interrupt_event(int event, int mask, int handled,
                                        CPUState *cpu)
{
}

static void browser_tcg_short_pc_apply(vaddr pc, uint32_t *cflags, int source)
{
}
#endif

/* -icount align implementation. */

typedef struct SyncClocks {
    int64_t diff_clk;
    int64_t last_cpu_icount;
    int64_t realtime_clock;
} SyncClocks;

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
static int browser_tcg_tb_budget(void)
{
    static gsize initialized;
    static int budget;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_TB_BUDGET");
        int32_t js_value = browser_tcg_exec_js_int_env(
            "QEMU_WASM64_TCG_TB_BUDGET");
        gint64 parsed = 0;

        if (js_value <= 0) {
            js_value = browser_tcg_exec_js_int_env(
                "QEMU_WASM64_TCG_RUNTIME_TB_BUDGET");
        }
        if (js_value <= 0 && (!env || !*env)) {
            env = g_getenv("QEMU_WASM64_TCG_RUNTIME_TB_BUDGET");
        }
        budget = 1024;
        if (js_value > 0) {
            budget = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed > 0 && parsed <= INT_MAX) {
                budget = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return budget;
}
#endif

#if !defined(CONFIG_USER_ONLY)
/* Allow the guest to have a max 3ms advance.
 * The difference between the 2 clocks could therefore
 * oscillate around 0.
 */
#define VM_CLOCK_ADVANCE 3000000
#define THRESHOLD_REDUCE 1.5
#define MAX_DELAY_PRINT_RATE 2000000000LL
#define MAX_NB_PRINTS 100

int64_t max_delay;
int64_t max_advance;

static void align_clocks(SyncClocks *sc, CPUState *cpu)
{
    int64_t cpu_icount;

    if (!icount_align_option) {
        return;
    }

    cpu_icount = cpu->icount_extra + cpu->neg.icount_decr.u16.low;
    sc->diff_clk += icount_to_ns(sc->last_cpu_icount - cpu_icount);
    sc->last_cpu_icount = cpu_icount;

    if (sc->diff_clk > VM_CLOCK_ADVANCE) {
#ifndef _WIN32
        struct timespec sleep_delay, rem_delay;
        sleep_delay.tv_sec = sc->diff_clk / 1000000000LL;
        sleep_delay.tv_nsec = sc->diff_clk % 1000000000LL;
        if (nanosleep(&sleep_delay, &rem_delay) < 0) {
            sc->diff_clk = rem_delay.tv_sec * 1000000000LL + rem_delay.tv_nsec;
        } else {
            sc->diff_clk = 0;
        }
#else
        Sleep(sc->diff_clk / SCALE_MS);
        sc->diff_clk = 0;
#endif
    }
}

static void print_delay(const SyncClocks *sc)
{
    static float threshold_delay;
    static int64_t last_realtime_clock;
    static int nb_prints;

    if (icount_align_option &&
        sc->realtime_clock - last_realtime_clock >= MAX_DELAY_PRINT_RATE &&
        nb_prints < MAX_NB_PRINTS) {
        if ((-sc->diff_clk / (float)1000000000LL > threshold_delay) ||
            (-sc->diff_clk / (float)1000000000LL <
             (threshold_delay - THRESHOLD_REDUCE))) {
            threshold_delay = (-sc->diff_clk / 1000000000LL) + 1;
            qemu_printf("Warning: The guest is now late by %.1f to %.1f seconds\n",
                        threshold_delay - 1,
                        threshold_delay);
            nb_prints++;
            last_realtime_clock = sc->realtime_clock;
        }
    }
}

static void init_delay_params(SyncClocks *sc, CPUState *cpu)
{
    if (!icount_align_option) {
        return;
    }
    sc->realtime_clock = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL_RT);
    sc->diff_clk = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - sc->realtime_clock;
    sc->last_cpu_icount
        = cpu->icount_extra + cpu->neg.icount_decr.u16.low;
    if (sc->diff_clk < max_delay) {
        max_delay = sc->diff_clk;
    }
    if (sc->diff_clk > max_advance) {
        max_advance = sc->diff_clk;
    }

    /* Print every 2s max if the guest is late. We limit the number
       of printed messages to NB_PRINT_MAX(currently 100) */
    print_delay(sc);
}
#else
static void align_clocks(SyncClocks *sc, const CPUState *cpu)
{
}

static void init_delay_params(SyncClocks *sc, const CPUState *cpu)
{
}
#endif /* CONFIG USER ONLY */

struct tb_desc {
    TCGTBCPUState s;
    CPUArchState *env;
    tb_page_addr_t page_addr0;
};

static bool tb_lookup_cmp(const void *p, const void *d)
{
    const TranslationBlock *tb = p;
    const struct tb_desc *desc = d;

    if ((tb_cflags(tb) & CF_PCREL || tb->pc == desc->s.pc) &&
        tb_page_addr0(tb) == desc->page_addr0 &&
        tb->cs_base == desc->s.cs_base &&
        tb->flags == desc->s.flags &&
        tb_cflags(tb) == desc->s.cflags) {
        /* check next page if needed */
        tb_page_addr_t tb_phys_page1 = tb_page_addr1(tb);
        if (tb_phys_page1 == -1) {
            return true;
        } else {
            tb_page_addr_t phys_page1;
            vaddr virt_page1;

            /*
             * We know that the first page matched, and an otherwise valid TB
             * encountered an incomplete instruction at the end of that page,
             * therefore we know that generating a new TB from the current PC
             * must also require reading from the next page -- even if the
             * second pages do not match, and therefore the resulting insn
             * is different for the new TB.  Therefore any exception raised
             * here by the faulting lookup is not premature.
             */
            virt_page1 = TARGET_PAGE_ALIGN(desc->s.pc);
            phys_page1 = get_page_addr_code(desc->env, virt_page1);
            if (tb_phys_page1 == phys_page1) {
                return true;
            }
        }
    }
    return false;
}

static TranslationBlock *tb_htable_lookup(CPUState *cpu, TCGTBCPUState s)
{
    tb_page_addr_t phys_pc;
    struct tb_desc desc;
    uint32_t h;

    desc.s = s;
    desc.env = cpu_env(cpu);
    phys_pc = get_page_addr_code(desc.env, s.pc);
    if (phys_pc == -1) {
        return NULL;
    }
    desc.page_addr0 = phys_pc;
    h = tb_hash_func(phys_pc, (s.cflags & CF_PCREL ? 0 : s.pc),
                     s.flags, s.cs_base, s.cflags);
    return qht_lookup_custom(&tb_ctx.htable, &desc, h, tb_lookup_cmp);
}

/**
 * tb_lookup:
 * @cpu: CPU that will execute the returned translation block
 * @pc: guest PC
 * @cs_base: arch-specific value associated with translation block
 * @flags: arch-specific translation block flags
 * @cflags: CF_* flags
 *
 * Look up a translation block inside the QHT using @pc, @cs_base, @flags and
 * @cflags. Uses @cpu's tb_jmp_cache. Might cause an exception, so have a
 * longjmp destination ready.
 *
 * Returns: an existing translation block or NULL.
 */
static inline TranslationBlock *tb_lookup(CPUState *cpu, TCGTBCPUState s)
{
    TranslationBlock *tb;
    CPUJumpCache *jc;
    uint32_t hash;

    /* we should never be trying to look up an INVALID tb */
    tcg_debug_assert(!(s.cflags & CF_INVALID));

    hash = tb_jmp_cache_hash_func(s.pc);
    jc = cpu->tb_jmp_cache;

    tb = qatomic_read(&jc->array[hash].tb);
    if (likely(tb &&
               jc->array[hash].pc == s.pc &&
               tb->cs_base == s.cs_base &&
               tb->flags == s.flags &&
               tb_cflags(tb) == s.cflags)) {
        goto hit;
    }

    tb = tb_htable_lookup(cpu, s);
    if (tb == NULL) {
        return NULL;
    }

    jc->array[hash].pc = s.pc;
    qatomic_set(&jc->array[hash].tb, tb);

hit:
    /*
     * As long as tb is not NULL, the contents are consistent.  Therefore,
     * the virtual PC has to match for non-CF_PCREL translations.
     */
    assert((tb_cflags(tb) & CF_PCREL) || tb->pc == s.pc);
    return tb;
}

static void log_cpu_exec(vaddr pc, CPUState *cpu,
                         const TranslationBlock *tb)
{
    if (qemu_log_in_addr_range(pc)) {
        qemu_log_mask(CPU_LOG_EXEC,
                      "Trace %d: %p [%08" PRIx64
                      "/%016" VADDR_PRIx "/%08x/%08x] %s\n",
                      cpu->cpu_index, tb->tc.ptr, tb->cs_base, pc,
                      tb->flags, tb->cflags, lookup_symbol(pc));

        if (qemu_loglevel_mask(CPU_LOG_TB_CPU)) {
            FILE *logfile = qemu_log_trylock();
            if (logfile) {
                int flags = CPU_DUMP_CCOP;

                if (qemu_loglevel_mask(CPU_LOG_TB_FPU)) {
                    flags |= CPU_DUMP_FPU;
                }
                if (qemu_loglevel_mask(CPU_LOG_TB_VPU)) {
                    flags |= CPU_DUMP_VPU;
                }
                cpu_dump_state(cpu, logfile, flags);
                qemu_log_unlock(logfile);
            }
        }
    }
}

static bool check_for_breakpoints_slow(CPUState *cpu, vaddr pc,
                                       uint32_t *cflags)
{
    CPUBreakpoint *bp;
    bool match_page = false;

    /*
     * Singlestep overrides breakpoints.
     * This requirement is visible in the record-replay tests, where
     * we would fail to make forward progress in reverse-continue.
     *
     * TODO: gdb singlestep should only override gdb breakpoints,
     * so that one could (gdb) singlestep into the guest kernel's
     * architectural breakpoint handler.
     */
    if (cpu->singlestep_enabled) {
        return false;
    }

    QTAILQ_FOREACH(bp, &cpu->breakpoints, entry) {
        /*
         * If we have an exact pc match, trigger the breakpoint.
         * Otherwise, note matches within the page.
         */
        if (pc == bp->pc) {
            bool match_bp = false;

            if (bp->flags & BP_GDB) {
                match_bp = true;
            } else if (bp->flags & BP_CPU) {
#ifdef CONFIG_USER_ONLY
                g_assert_not_reached();
#else
                const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
                assert(tcg_ops->debug_check_breakpoint);
                match_bp = tcg_ops->debug_check_breakpoint(cpu);
#endif
            }

            if (match_bp) {
                cpu->exception_index = EXCP_DEBUG;
                return true;
            }
        } else if (((pc ^ bp->pc) & TARGET_PAGE_MASK) == 0) {
            match_page = true;
        }
    }

    /*
     * Within the same page as a breakpoint, single-step,
     * returning to helper_lookup_tb_ptr after each insn looking
     * for the actual breakpoint.
     *
     * TODO: Perhaps better to record all of the TBs associated
     * with a given virtual page that contains a breakpoint, and
     * then invalidate them when a new overlapping breakpoint is
     * set on the page.  Non-overlapping TBs would not be
     * invalidated, nor would any TB need to be invalidated as
     * breakpoints are removed.
     */
    if (match_page) {
        *cflags = (*cflags & ~CF_COUNT_MASK) | CF_NO_GOTO_TB | CF_BP_PAGE | 1;
    }
    return false;
}

static inline bool check_for_breakpoints(CPUState *cpu, vaddr pc,
                                         uint32_t *cflags)
{
    return unlikely(!QTAILQ_EMPTY(&cpu->breakpoints)) &&
        check_for_breakpoints_slow(cpu, pc, cflags);
}

/**
 * helper_lookup_tb_ptr: quick check for next tb
 * @env: current cpu state
 *
 * Look for an existing TB matching the current cpu state.
 * If found, return the code pointer.  If not found, return
 * the tcg epilogue so that we return into cpu_tb_exec.
 */
const void *HELPER(lookup_tb_ptr)(CPUArchState *env)
{
    CPUState *cpu = env_cpu(env);
    TranslationBlock *tb;

    /*
     * By definition we've just finished a TB, so I/O is OK.
     * Avoid the possibility of calling cpu_io_recompile() if
     * a page table walk triggered by tb_lookup() calling
     * probe_access_internal() happens to touch an MMIO device.
     * The next TB, if we chain to it, will clear the flag again.
     */
    cpu->neg.can_do_io = true;

    TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
    s.cflags = curr_cflags(cpu);

    if (check_for_breakpoints(cpu, s.pc, &s.cflags)) {
        cpu_loop_exit(cpu);
    }
    browser_tcg_short_pc_apply(s.pc, &s.cflags, 1);
    browser_tcg_auto_short_pc_apply(s.pc, &s.cflags, 1);

    tb = tb_lookup(cpu, s);
    if (tb == NULL) {
        return tcg_code_gen_epilogue;
    }

    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        log_cpu_exec(s.pc, cpu, tb);
    }

    return tb->tc.ptr;
}

/* Return the current PC from CPU, which may be cached in TB. */
static vaddr log_pc(CPUState *cpu, const TranslationBlock *tb)
{
    if (tb_cflags(tb) & CF_PCREL) {
        return cpu->cc->get_pc(cpu);
    } else {
        return tb->pc;
    }
}

/* Execute a TB, and fix up the CPU state afterwards if necessary */
/*
 * Disable CFI checks.
 * TCG creates binary blobs at runtime, with the transformed code.
 * A TB is a blob of binary code, created at runtime and called with an
 * indirect function call. Since such function did not exist at compile time,
 * the CFI runtime has no way to verify its signature and would fail.
 * TCG is not considered a security-sensitive part of QEMU so this does not
 * affect the impact of CFI in environment with high security requirements
 */
static inline TranslationBlock * QEMU_DISABLE_CFI
cpu_tb_exec(CPUState *cpu, TranslationBlock *itb, int *tb_exit)
{
    uintptr_t ret;
    TranslationBlock *last_tb;
    const void *tb_ptr = itb->tc.ptr;
    vaddr start_pc = log_pc(cpu, itb);

    if (qemu_loglevel_mask(CPU_LOG_TB_CPU | CPU_LOG_EXEC)) {
        log_cpu_exec(start_pc, cpu, itb);
    }

    browser_tcg_exec_trace_event(1, cpu, start_pc, itb, 0, 0);
    qemu_thread_jit_execute();
    ret = tcg_qemu_tb_exec(cpu_env(cpu), tb_ptr);
    cpu->neg.can_do_io = true;
    qemu_plugin_disable_mem_helpers(cpu);
    /*
     * TODO: Delay swapping back to the read-write region of the TB
     * until we actually need to modify the TB.  The read-only copy,
     * coming from the rx region, shares the same host TLB entry as
     * the code that executed the exit_tb opcode that arrived here.
     * If we insist on touching both the RX and the RW pages, we
     * double the host TLB pressure.
     */
    last_tb = tcg_splitwx_to_rw((void *)(ret & ~TB_EXIT_MASK));
    *tb_exit = ret & TB_EXIT_MASK;
    browser_tcg_exec_trace_event(2, cpu, start_pc, last_tb, ret, *tb_exit);

    trace_exec_tb_exit(last_tb, *tb_exit);

    if (*tb_exit > TB_EXIT_IDX1) {
        /* We didn't start executing this TB (eg because the instruction
         * counter hit zero); we must restore the guest PC to the address
         * of the start of the TB.
         */
        CPUClass *cc = cpu->cc;
        const TCGCPUOps *tcg_ops = cc->tcg_ops;

        if (tcg_ops->synchronize_from_tb) {
            tcg_ops->synchronize_from_tb(cpu, last_tb);
        } else {
            tcg_debug_assert(!(tb_cflags(last_tb) & CF_PCREL));
            assert(cc->set_pc);
            cc->set_pc(cpu, last_tb->pc);
        }
        if (qemu_loglevel_mask(CPU_LOG_EXEC)) {
            vaddr pc = log_pc(cpu, last_tb);
            if (qemu_log_in_addr_range(pc)) {
                qemu_log("Stopped execution of TB chain before %p [%016"
                         VADDR_PRIx "] %s\n",
                         last_tb->tc.ptr, pc, lookup_symbol(pc));
            }
        }
    }

    /*
     * If gdb single-step, and we haven't raised another exception,
     * raise a debug exception.  Single-step with another exception
     * is handled in cpu_handle_exception.
     */
    if (unlikely(cpu->singlestep_enabled) && cpu->exception_index == -1) {
        cpu->exception_index = EXCP_DEBUG;
        cpu_loop_exit(cpu);
    }

    return last_tb;
}


static void cpu_exec_enter(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

    if (tcg_ops->cpu_exec_enter) {
        tcg_ops->cpu_exec_enter(cpu);
    }
}

static void cpu_exec_exit(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

    if (tcg_ops->cpu_exec_exit) {
        tcg_ops->cpu_exec_exit(cpu);
    }
}

static void cpu_exec_longjmp_cleanup(CPUState *cpu)
{
    /* Non-buggy compilers preserve this; assert the correct value. */
    g_assert(cpu == current_cpu);

#ifdef CONFIG_USER_ONLY
    clear_helper_retaddr();
    if (have_mmap_lock()) {
        mmap_unlock();
    }
#else
    /*
     * For softmmu, a tlb_fill fault during translation will land here,
     * and we need to release any page locks held.  In system mode we
     * have one tcg_ctx per thread, so we know it was this cpu doing
     * the translation.
     *
     * Alternative 1: Install a cleanup to be called via an exception
     * handling safe longjmp.  It seems plausible that all our hosts
     * support such a thing.  We'd have to properly register unwind info
     * for the JIT for EH, rather that just for GDB.
     *
     * Alternative 2: Set and restore cpu->jmp_env in tb_gen_code to
     * capture the cpu_loop_exit longjmp, perform the cleanup, and
     * jump again to arrive here.
     */
    if (tcg_ctx->gen_tb) {
        tb_unlock_pages(tcg_ctx->gen_tb);
        tcg_ctx->gen_tb = NULL;
    }
#endif
    if (bql_locked()) {
        bql_unlock();
    }
    assert_no_pages_locked();
}

void cpu_exec_step_atomic(CPUState *cpu)
{
    TranslationBlock *tb;
    int tb_exit;

    if (sigsetjmp(cpu->jmp_env, 0) == 0) {
        start_exclusive();
        g_assert(cpu == current_cpu);
        g_assert(!cpu->running);
        cpu->running = true;

        TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
        s.cflags = curr_cflags(cpu);

        /* Execute in a serial context. */
        s.cflags &= ~CF_PARALLEL;
        /* After 1 insn, return and release the exclusive lock. */
        s.cflags |= CF_NO_GOTO_TB | CF_NO_GOTO_PTR | 1;
        /*
         * No need to check_for_breakpoints here.
         * We only arrive in cpu_exec_step_atomic after beginning execution
         * of an insn that includes an atomic operation we can't handle.
         * Any breakpoint for this insn will have been recognized earlier.
         */

        tb = tb_lookup(cpu, s);
        if (tb == NULL) {
            mmap_lock();
            tb = tb_gen_code(cpu, s);
            mmap_unlock();
        }

        cpu_exec_enter(cpu);
        /* execute the generated code */
        trace_exec_tb(tb, s.pc);
        cpu_tb_exec(cpu, tb, &tb_exit);
        cpu_exec_exit(cpu);
    } else {
        cpu_exec_longjmp_cleanup(cpu);
    }

    /*
     * As we start the exclusive region before codegen we must still
     * be in the region if we longjump out of either the codegen or
     * the execution.
     */
    g_assert(cpu_in_exclusive_context(cpu));
    cpu->running = false;
    end_exclusive();
}

void tb_set_jmp_target(TranslationBlock *tb, int n, uintptr_t addr)
{
    /*
     * Get the rx view of the structure, from which we find the
     * executable code address, and tb_target_set_jmp_target can
     * produce a pc-relative displacement to jmp_target_addr[n].
     */
    const TranslationBlock *c_tb = tcg_splitwx_to_rx(tb);
    uintptr_t offset = tb->jmp_insn_offset[n];
    uintptr_t jmp_rx = (uintptr_t)tb->tc.ptr + offset;
    uintptr_t jmp_rw = jmp_rx - tcg_splitwx_diff;

    tb->jmp_target_addr[n] = addr;
    tb_target_set_jmp_target(c_tb, n, jmp_rx, jmp_rw);
}

static inline void tb_add_jump(TranslationBlock *tb, int n,
                               TranslationBlock *tb_next)
{
    uintptr_t old;

    qemu_thread_jit_write();
    assert(n < ARRAY_SIZE(tb->jmp_list_next));
    qemu_spin_lock(&tb_next->jmp_lock);

    /* make sure the destination TB is valid */
    if (tb_next->cflags & CF_INVALID) {
        goto out_unlock_next;
    }
    /* Atomically claim the jump destination slot only if it was NULL */
    old = qatomic_cmpxchg(&tb->jmp_dest[n], (uintptr_t)NULL,
                          (uintptr_t)tb_next);
    if (old) {
        goto out_unlock_next;
    }

    /* patch the native jump address */
    tb_set_jmp_target(tb, n, (uintptr_t)tb_next->tc.ptr);

    /* add in TB jmp list */
    tb->jmp_list_next[n] = tb_next->jmp_list_head;
    tb_next->jmp_list_head = (uintptr_t)tb | n;

    qemu_spin_unlock(&tb_next->jmp_lock);

    qemu_log_mask(CPU_LOG_EXEC, "Linking TBs %p index %d -> %p\n",
                  tb->tc.ptr, n, tb_next->tc.ptr);
    return;

 out_unlock_next:
    qemu_spin_unlock(&tb_next->jmp_lock);
}

static inline bool cpu_handle_halt(CPUState *cpu)
{
#ifndef CONFIG_USER_ONLY
    if (cpu->halted) {
        const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
        bool leave_halt = tcg_ops->cpu_exec_halt(cpu);

        if (!leave_halt) {
            return true;
        }

        cpu->halted = 0;
    }
#endif /* !CONFIG_USER_ONLY */

    return false;
}

static inline void cpu_handle_debug_exception(CPUState *cpu)
{
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
    CPUWatchpoint *wp;

    if (!cpu->watchpoint_hit) {
        QTAILQ_FOREACH(wp, &cpu->watchpoints, entry) {
            wp->flags &= ~BP_WATCHPOINT_HIT;
        }
    }

    if (tcg_ops->debug_excp_handler) {
        tcg_ops->debug_excp_handler(cpu);
    }
}

static inline bool cpu_handle_exception(CPUState *cpu, int *ret)
{
    if (cpu->exception_index < 0) {
#ifndef CONFIG_USER_ONLY
        if (replay_has_exception()
            && cpu->neg.icount_decr.u16.low + cpu->icount_extra == 0) {
            /* Execute just one insn to trigger exception pending in the log */
            cpu->cflags_next_tb = (curr_cflags(cpu) & ~CF_USE_ICOUNT)
                | CF_NOIRQ | 1;
        }
#endif
        return false;
    }

    if (cpu->exception_index >= EXCP_INTERRUPT) {
        /* exit request from the cpu execution loop */
        *ret = cpu->exception_index;
        if (*ret == EXCP_DEBUG) {
            cpu_handle_debug_exception(cpu);
        }
        cpu->exception_index = -1;
        return true;
    }

#if defined(CONFIG_USER_ONLY)
    /*
     * If user mode only, we simulate a fake exception which will be
     * handled outside the cpu execution loop.
     */
    const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
    if (tcg_ops->fake_user_interrupt) {
        tcg_ops->fake_user_interrupt(cpu);
    }
    *ret = cpu->exception_index;
    cpu->exception_index = -1;
    return true;
#else
    if (replay_exception()) {
        const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;

        bql_lock();
        tcg_ops->do_interrupt(cpu);
        bql_unlock();
        cpu->exception_index = -1;

        if (unlikely(cpu->singlestep_enabled)) {
            /*
             * After processing the exception, ensure an EXCP_DEBUG is
             * raised when single-stepping so that GDB doesn't miss the
             * next instruction.
             */
            *ret = EXCP_DEBUG;
            cpu_handle_debug_exception(cpu);
            return true;
        }
    } else if (!replay_has_interrupt()) {
        /* give a chance to iothread in replay mode */
        *ret = EXCP_INTERRUPT;
        return true;
    }
#endif

    return false;
}

void tcg_kick_vcpu_thread(CPUState *cpu)
{
    /*
     * Ensure cpu_exec will see the reason why the exit request was set.
     * FIXME: this is not always needed.  Other accelerators instead
     * read interrupt_request and set exit_request on demand from the
     * CPU thread; see kvm_arch_pre_run() for example.
     */
    qatomic_store_release(&cpu->exit_request, true);

    /* Ensure cpu_exec will see the exit request after TCG has exited.  */
    qatomic_store_release(&cpu->neg.icount_decr.u16.high, -1);
}

static inline bool icount_exit_request(CPUState *cpu)
{
    if (!icount_enabled()) {
        return false;
    }
    if (cpu->cflags_next_tb != -1 && !(cpu->cflags_next_tb & CF_USE_ICOUNT)) {
        return false;
    }
    return cpu->neg.icount_decr.u16.low + cpu->icount_extra == 0;
}

static inline bool cpu_handle_interrupt(CPUState *cpu,
                                        TranslationBlock **last_tb)
{
    /*
     * If we have requested custom cflags with CF_NOIRQ we should
     * skip checking here. Any pending interrupts will get picked up
     * by the next TB we execute under normal cflags.
     */
    if (cpu->cflags_next_tb != -1 && cpu->cflags_next_tb & CF_NOIRQ) {
        return false;
    }

    /* Clear the interrupt flag now since we're processing
     * cpu->interrupt_request and cpu->exit_request.
     * Ensure zeroing happens before reading cpu->exit_request or
     * cpu->interrupt_request (see also store-release in
     * tcg_kick_vcpu_thread())
     */
    qatomic_set_mb(&cpu->neg.icount_decr.u16.high, 0);

#ifdef CONFIG_USER_ONLY
    assert(!cpu_test_interrupt(cpu, ~0));
#else
    if (unlikely(cpu_test_interrupt(cpu, ~0))) {
        bql_lock();
        browser_tcg_interrupt_event(0, cpu->interrupt_request, 0, cpu);
        if (cpu_test_interrupt(cpu, CPU_INTERRUPT_DEBUG)) {
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_DEBUG);
            cpu->exception_index = EXCP_DEBUG;
            bql_unlock();
            return true;
        }
        if (replay_mode == REPLAY_MODE_PLAY && !replay_has_interrupt()) {
            /* Do nothing */
        } else if (cpu_test_interrupt(cpu, CPU_INTERRUPT_HALT)) {
            replay_interrupt();
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_HALT);
            cpu->halted = 1;
            cpu->exception_index = EXCP_HLT;
            bql_unlock();
            return true;
        } else {
            const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
            int interrupt_request = cpu->interrupt_request;

            if (cpu_test_interrupt(cpu, CPU_INTERRUPT_RESET)) {
                replay_interrupt();
                tcg_ops->cpu_exec_reset(cpu);
                bql_unlock();
                return true;
            }

            if (unlikely(cpu->singlestep_enabled & SSTEP_NOIRQ)) {
                /* Mask out external interrupts for this step. */
                interrupt_request &= ~CPU_INTERRUPT_SSTEP_MASK;
            }

            /*
             * The target hook has 3 exit conditions:
             * False when the interrupt isn't processed,
             * True when it is, and we should restart on a new TB,
             * and via longjmp via cpu_loop_exit.
             */
            bool handled;

            browser_tcg_interrupt_event(1, interrupt_request, 0, cpu);
            handled = tcg_ops->cpu_exec_interrupt(cpu, interrupt_request);
            browser_tcg_interrupt_event(handled ? 2 : 3, interrupt_request,
                                        handled, cpu);
            if (handled) {
                if (!tcg_ops->need_replay_interrupt ||
                    tcg_ops->need_replay_interrupt(interrupt_request)) {
                    replay_interrupt();
                }
                /*
                 * After processing the interrupt, ensure an EXCP_DEBUG is
                 * raised when single-stepping so that GDB doesn't miss the
                 * next instruction.
                 */
                if (unlikely(cpu->singlestep_enabled)) {
                    cpu->exception_index = EXCP_DEBUG;
                    bql_unlock();
                    return true;
                }
                cpu->exception_index = -1;
                *last_tb = NULL;
            }
        }
        if (cpu_test_interrupt(cpu, CPU_INTERRUPT_EXITTB)) {
            cpu_reset_interrupt(cpu, CPU_INTERRUPT_EXITTB);
            /* ensure that no TB jump will be modified as
               the program flow was changed */
            *last_tb = NULL;
        }

        /* If we exit via cpu_loop_exit/longjmp it is reset in cpu_exec */
        bql_unlock();
    }
#endif /* !CONFIG_USER_ONLY */

    /*
     * Finally, check if we need to exit to the main loop.
     * The corresponding store-release is in cpu_exit.
     */
    if (unlikely(qatomic_load_acquire(&cpu->exit_request)) || icount_exit_request(cpu)) {
        if (cpu->exception_index == -1) {
            cpu->exception_index = EXCP_INTERRUPT;
        }
        return true;
    }

    return false;
}

static inline void cpu_loop_exec_tb(CPUState *cpu, TranslationBlock *tb,
                                    vaddr pc, TranslationBlock **last_tb,
                                    int *tb_exit)
{
    trace_exec_tb(tb, pc);
    tb = cpu_tb_exec(cpu, tb, tb_exit);
    if (*tb_exit != TB_EXIT_REQUESTED) {
        *last_tb = tb;
        return;
    }

    *last_tb = NULL;
    if (cpu_loop_exit_requested(cpu)) {
        /* Something asked us to stop executing chained TBs; just
         * continue round the main loop. Whatever requested the exit
         * will also have set something else (eg exit_request or
         * interrupt_request) which will be handled by
         * cpu_handle_interrupt.  cpu_handle_interrupt will also
         * clear cpu->icount_decr.u16.high.
         */
        return;
    }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    /*
     * The wasm64 worker runtime can use TB_EXIT_REQUESTED as a cooperative
     * yield boundary even when the request was produced inside the wasm/TCI
     * dispatch loop rather than by another host thread.
     */
    qatomic_set(&cpu->exit_request, true);
    if (cpu->exception_index == -1) {
        cpu->exception_index = EXCP_INTERRUPT;
    }
    return;
#endif

    /* Instruction counter expired.  */
    assert(icount_enabled());
#ifndef CONFIG_USER_ONLY
    /* Ensure global icount has gone forward */
    icount_update(cpu);
    /* Refill decrementer and continue execution.  */
    int32_t insns_left = MIN(0xffff, cpu->icount_budget);
    cpu->neg.icount_decr.u16.low = insns_left;
    cpu->icount_extra = cpu->icount_budget - insns_left;

    /*
     * If the next tb has more instructions than we have left to
     * execute we need to ensure we find/generate a TB with exactly
     * insns_left instructions in it.
     */
    if (insns_left > 0 && insns_left < tb->icount)  {
        assert(insns_left <= CF_COUNT_MASK);
        assert(cpu->icount_extra == 0);
        cpu->cflags_next_tb = (tb->cflags & ~CF_COUNT_MASK) | insns_left;
    }
#endif
}

/* main execution loop */

static int __attribute__((noinline))
cpu_exec_loop(CPUState *cpu, SyncClocks *sc)
{
    int ret;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    int browser_tcg_tbs = 0;
    const int browser_tcg_budget = browser_tcg_tb_budget();
#endif

    /* if an exception is pending, we execute it here */
    while (!cpu_handle_exception(cpu, &ret)) {
        TranslationBlock *last_tb = NULL;
        int tb_exit = 0;

        while (!cpu_handle_interrupt(cpu, &last_tb)) {
            TranslationBlock *tb;
            TCGTBCPUState s = cpu->cc->tcg_ops->get_tb_cpu_state(cpu);
            s.cflags = cpu->cflags_next_tb;

            /*
             * When requested, use an exact setting for cflags for the next
             * execution.  This is used for icount, precise smc, and stop-
             * after-access watchpoints.  Since this request should never
             * have CF_INVALID set, -1 is a convenient invalid value that
             * does not require tcg headers for cpu_common_reset.
             */
            if (s.cflags == -1) {
                s.cflags = curr_cflags(cpu);
            } else {
                cpu->cflags_next_tb = -1;
            }

            if (check_for_breakpoints(cpu, s.pc, &s.cflags)) {
                break;
            }
            browser_tcg_short_pc_apply(s.pc, &s.cflags, 2);
            browser_tcg_auto_short_pc_apply(s.pc, &s.cflags, 2);

            tb = tb_lookup(cpu, s);
            if (tb == NULL) {
                CPUJumpCache *jc;
                uint32_t h;

                mmap_lock();
                tb = tb_gen_code(cpu, s);
                if (browser_tcg_auto_short_pc_retry_on_learn_enabled() &&
                    browser_tcg_auto_short_pc_apply(s.pc, &s.cflags, 3)) {
                    tb_phys_invalidate(tb, -1);
                    tb = tb_gen_code(cpu, s);
                }
                mmap_unlock();

                /*
                 * We add the TB in the virtual pc hash table
                 * for the fast lookup
                 */
                h = tb_jmp_cache_hash_func(s.pc);
                jc = cpu->tb_jmp_cache;
                jc->array[h].pc = s.pc;
                qatomic_set(&jc->array[h].tb, tb);
            }

#ifndef CONFIG_USER_ONLY
            /*
             * We don't take care of direct jumps when address mapping
             * changes in system emulation.  So it's not safe to make a
             * direct jump to a TB spanning two pages because the mapping
             * for the second page can change.
             */
            if (tb_page_addr1(tb) != -1) {
                last_tb = NULL;
            }
#endif
            /* See if we can patch the calling TB. */
            if (last_tb) {
                tb_add_jump(last_tb, tb_exit, tb);
            }

            cpu_loop_exec_tb(cpu, tb, s.pc, &last_tb, &tb_exit);

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            if (++browser_tcg_tbs >= browser_tcg_budget) {
                return EXCP_INTERRUPT;
            }
#endif

            /* Try to align the host and virtual clocks
               if the guest is in advance */
            align_clocks(sc, cpu);
        }
    }
    return ret;
}

static int cpu_exec_setjmp(CPUState *cpu, SyncClocks *sc)
{
    /* Prepare setjmp context for exception handling. */
    if (unlikely(sigsetjmp(cpu->jmp_env, 0) != 0)) {
        cpu_exec_longjmp_cleanup(cpu);
    }

    return cpu_exec_loop(cpu, sc);
}

int cpu_exec(CPUState *cpu)
{
    int ret;
    SyncClocks sc = { 0 };

    /* replay_interrupt may need current_cpu */
    current_cpu = cpu;

    if (cpu_handle_halt(cpu)) {
        return EXCP_HALTED;
    }

    RCU_READ_LOCK_GUARD();
    cpu_exec_enter(cpu);

    /*
     * Calculate difference between guest clock and host clock.
     * This delay includes the delay of the last cycle, so
     * what we have to do is sleep until it is 0. As for the
     * advance/delay we gain here, we try to fix it next time.
     */
    init_delay_params(&sc, cpu);

    ret = cpu_exec_setjmp(cpu, &sc);

    cpu_exec_exit(cpu);
    return ret;
}

bool tcg_exec_realizefn(CPUState *cpu, Error **errp)
{
    static bool tcg_target_initialized;

    if (!tcg_target_initialized) {
        /* Check mandatory TCGCPUOps handlers */
        const TCGCPUOps *tcg_ops = cpu->cc->tcg_ops;
#ifndef CONFIG_USER_ONLY
        assert(tcg_ops->cpu_exec_halt);
        assert(tcg_ops->cpu_exec_interrupt);
        assert(tcg_ops->cpu_exec_reset);
        assert(tcg_ops->pointer_wrap);
#endif /* !CONFIG_USER_ONLY */
        assert(tcg_ops->translate_code);
        assert(tcg_ops->get_tb_cpu_state);
        assert(tcg_ops->mmu_index);
        tcg_ops->initialize();
        tcg_target_initialized = true;
    }

    cpu->tb_jmp_cache = g_new0(CPUJumpCache, 1);
    tlb_init(cpu);
#ifndef CONFIG_USER_ONLY
    tcg_iommu_init_notifier_list(cpu);
#endif /* !CONFIG_USER_ONLY */
    /* qemu_plugin_vcpu_init_hook delayed until cpu_index assigned. */

    return true;
}

/* undo the initializations in reverse order */
void tcg_exec_unrealizefn(CPUState *cpu)
{
#ifndef CONFIG_USER_ONLY
    tcg_iommu_free_notifier_list(cpu);
#endif /* !CONFIG_USER_ONLY */

    tlb_destroy(cpu);
    g_free_rcu(cpu->tb_jmp_cache, rcu);
}
