/*
 * QEMU System Emulator
 *
 * Copyright (c) 2003-2008 Fabrice Bellard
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

#include "qemu/osdep.h"
#include "qemu/cutils.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/error-report.h"
#include "system/cpus.h"
#include "qemu/main-loop.h"
#include "qemu/option.h"
#include "qemu/seqlock.h"
#include "system/replay.h"
#include "system/runstate.h"
#include "hw/core/cpu.h"
#include "system/cpu-timers.h"
#include "system/cpu-timers-internal.h"
#include "exec/icount.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/em_js.h>

EM_JS(int32_t, cpu_timers_wasm64_js_int_env, (const char *name), {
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

EM_JS(int32_t, cpu_timers_wasm64_js_post_input_scale_ppm,
      (int32_t fallback_ppm), {
    const until =
      Number(globalThis.__qemuWasm64PostInputVirtualClockScaleUntil || 0);
    if (!until || Date.now() > until) {
        return Number(fallback_ppm) | 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const value = Number(globalThis.__qemuWasm64PostInputVirtualClockScalePpm ||
                         env.QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM ||
                         0);
    if (!Number.isFinite(value) || value < 1) {
        return Number(fallback_ppm) | 0;
    }
    const postInputScalePpm = Math.min(value, 1000000) | 0;
    const hpetDeltaScaleRaw = Number(
      env.QEMU_WASM64_POST_INPUT_HPET_DELTA_VIRTUAL_CLOCK_SCALE_PPM || 0);
    if (!Number.isFinite(hpetDeltaScaleRaw) || hpetDeltaScaleRaw < 1) {
        return postInputScalePpm;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_POST_INPUT_HPET_DELTA_VIRTUAL_CLOCK_SCALE_THRESHOLD ||
      19);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 19;
    if (hpetDelta < threshold) {
        return postInputScalePpm;
    }
    const hpetDeltaScalePpm = Math.min(hpetDeltaScaleRaw, 1000000) | 0;
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    stats.postInputHpetDeltaVirtualClockScaleActive = true;
    stats.postInputHpetDeltaVirtualClockScaleBasePpm = postInputScalePpm;
    stats.postInputHpetDeltaVirtualClockScalePpm = hpetDeltaScalePpm;
    stats.postInputHpetDeltaVirtualClockScaleDelta = hpetDelta;
    stats.postInputHpetDeltaVirtualClockScaleThreshold = threshold;
    stats.postInputHpetDeltaVirtualClockScaleHits =
      (stats.postInputHpetDeltaVirtualClockScaleHits || 0) + 1;
    stats.postInputHpetDeltaVirtualClockScaleAt = Date.now();
    return hpetDeltaScalePpm;
});

static uint32_t cpu_timers_wasm64_virtual_clock_scale_ppm(void)
{
    static gsize initialized;
    static uint32_t scale_ppm;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_VIRTUAL_CLOCK_SCALE_PPM");
        int32_t js_value = cpu_timers_wasm64_js_int_env(
            "QEMU_WASM64_VIRTUAL_CLOCK_SCALE_PPM");
        gint64 parsed = 0;

        scale_ppm = 100000;
        if (js_value >= 1 && js_value <= 1000000) {
            scale_ppm = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 1 && parsed <= 1000000) {
                scale_ppm = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return scale_ppm;
}

static bool cpu_timers_wasm64_post_input_scale_enabled(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv(
            "QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM");
        int32_t js_value = cpu_timers_wasm64_js_int_env(
            "QEMU_WASM64_POST_INPUT_VIRTUAL_CLOCK_SCALE_PPM");

        enabled = js_value > 0 || (env && *env);
        g_once_init_leave(&initialized, 1);
    }
    return enabled;
}

static uint32_t cpu_timers_wasm64_effective_virtual_clock_scale_ppm(void)
{
    uint32_t scale_ppm = cpu_timers_wasm64_virtual_clock_scale_ppm();

    if (!cpu_timers_wasm64_post_input_scale_enabled()) {
        return scale_ppm;
    }
    return cpu_timers_wasm64_js_post_input_scale_ppm(scale_ppm);
}

static int64_t cpu_timers_wasm64_scaled_virtual_clock(int64_t raw_time)
{
    static bool initialized;
    static int64_t base_raw;
    static int64_t base_scaled;
    static uint32_t current_scale_ppm;
    uint32_t scale_ppm = cpu_timers_wasm64_effective_virtual_clock_scale_ppm();

    if (!initialized || raw_time < base_raw) {
        initialized = true;
        base_raw = raw_time;
        base_scaled = raw_time;
        current_scale_ppm = scale_ppm;
        return raw_time;
    }

    if (scale_ppm != current_scale_ppm) {
        base_scaled += muldiv64(raw_time - base_raw, current_scale_ppm,
                                1000000);
        base_raw = raw_time;
        current_scale_ppm = scale_ppm;
        return base_scaled;
    }

    return base_scaled + muldiv64(raw_time - base_raw, scale_ppm, 1000000);
}
#endif

/* clock and ticks */

static int64_t cpu_get_ticks_locked(void)
{
    int64_t ticks = timers_state.cpu_ticks_offset;
    if (timers_state.cpu_ticks_enabled) {
        ticks += cpu_get_host_ticks();
    }

    if (timers_state.cpu_ticks_prev > ticks) {
        /* Non increasing ticks may happen if the host uses software suspend. */
        timers_state.cpu_ticks_offset += timers_state.cpu_ticks_prev - ticks;
        ticks = timers_state.cpu_ticks_prev;
    }

    timers_state.cpu_ticks_prev = ticks;
    return ticks;
}

/*
 * return the time elapsed in VM between vm_start and vm_stop.
 * cpu_get_ticks() uses units of the host CPU cycle counter.
 */
int64_t cpu_get_ticks(void)
{
    int64_t ticks;

    qemu_spin_lock(&timers_state.vm_clock_lock);
    ticks = cpu_get_ticks_locked();
    qemu_spin_unlock(&timers_state.vm_clock_lock);
    return ticks;
}

int64_t cpu_get_clock_locked(void)
{
    int64_t time;

    time = timers_state.cpu_clock_offset;
    if (timers_state.cpu_ticks_enabled) {
        time += get_clock();
#ifdef __EMSCRIPTEN__
        time = cpu_timers_wasm64_scaled_virtual_clock(time);
#endif
    }

    return time;
}

/*
 * Return the monotonic time elapsed in VM, i.e.,
 * the time between vm_start and vm_stop
 */
int64_t cpu_get_clock(void)
{
    int64_t ti;
    unsigned start;

    do {
        start = seqlock_read_begin(&timers_state.vm_clock_seqlock);
        ti = cpu_get_clock_locked();
    } while (seqlock_read_retry(&timers_state.vm_clock_seqlock, start));

    return ti;
}

/*
 * enable cpu_get_ticks()
 * Caller must hold BQL which serves as mutex for vm_clock_seqlock.
 */
void cpu_enable_ticks(void)
{
    seqlock_write_lock(&timers_state.vm_clock_seqlock,
                       &timers_state.vm_clock_lock);
    if (!timers_state.cpu_ticks_enabled) {
        timers_state.cpu_ticks_offset -= cpu_get_host_ticks();
        timers_state.cpu_clock_offset -= get_clock();
        timers_state.cpu_ticks_enabled = 1;
    }
    seqlock_write_unlock(&timers_state.vm_clock_seqlock,
                       &timers_state.vm_clock_lock);
}

/*
 * disable cpu_get_ticks() : the clock is stopped. You must not call
 * cpu_get_ticks() after that.
 * Caller must hold BQL which serves as mutex for vm_clock_seqlock.
 */
void cpu_disable_ticks(void)
{
    seqlock_write_lock(&timers_state.vm_clock_seqlock,
                       &timers_state.vm_clock_lock);
    if (timers_state.cpu_ticks_enabled) {
        timers_state.cpu_ticks_offset += cpu_get_host_ticks();
        timers_state.cpu_clock_offset = cpu_get_clock_locked();
        timers_state.cpu_ticks_enabled = 0;
    }
    seqlock_write_unlock(&timers_state.vm_clock_seqlock,
                         &timers_state.vm_clock_lock);
}

static bool icount_state_needed(void *opaque)
{
    return icount_enabled();
}

static bool warp_timer_state_needed(void *opaque)
{
    TimersState *s = opaque;
    return s->icount_warp_timer != NULL;
}

static bool adjust_timers_state_needed(void *opaque)
{
    TimersState *s = opaque;
    return s->icount_rt_timer != NULL;
}

static bool icount_shift_state_needed(void *opaque)
{
    return icount_enabled() == ICOUNT_ADAPTATIVE;
}

/*
 * Subsection for warp timer migration is optional, because may not be created
 */
static const VMStateDescription icount_vmstate_warp_timer = {
    .name = "timer/icount/warp_timer",
    .version_id = 1,
    .minimum_version_id = 1,
    .needed = warp_timer_state_needed,
    .fields = (const VMStateField[]) {
        VMSTATE_INT64(vm_clock_warp_start, TimersState),
        VMSTATE_TIMER_PTR(icount_warp_timer, TimersState),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription icount_vmstate_adjust_timers = {
    .name = "timer/icount/timers",
    .version_id = 1,
    .minimum_version_id = 1,
    .needed = adjust_timers_state_needed,
    .fields = (const VMStateField[]) {
        VMSTATE_TIMER_PTR(icount_rt_timer, TimersState),
        VMSTATE_TIMER_PTR(icount_vm_timer, TimersState),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription icount_vmstate_shift = {
    .name = "timer/icount/shift",
    .version_id = 2,
    .minimum_version_id = 2,
    .needed = icount_shift_state_needed,
    .fields = (const VMStateField[]) {
        VMSTATE_INT16(icount_time_shift, TimersState),
        VMSTATE_INT64(last_delta, TimersState),
        VMSTATE_END_OF_LIST()
    }
};

/*
 * This is a subsection for icount migration.
 */
static const VMStateDescription icount_vmstate_timers = {
    .name = "timer/icount",
    .version_id = 1,
    .minimum_version_id = 1,
    .needed = icount_state_needed,
    .fields = (const VMStateField[]) {
        VMSTATE_INT64(qemu_icount_bias, TimersState),
        VMSTATE_INT64(qemu_icount, TimersState),
        VMSTATE_END_OF_LIST()
    },
    .subsections = (const VMStateDescription * const []) {
        &icount_vmstate_warp_timer,
        &icount_vmstate_adjust_timers,
        &icount_vmstate_shift,
        NULL
    }
};

static const VMStateDescription vmstate_timers = {
    .name = "timer",
    .version_id = 2,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_INT64(cpu_ticks_offset, TimersState),
        VMSTATE_UNUSED(8),
        VMSTATE_INT64_V(cpu_clock_offset, TimersState, 2),
        VMSTATE_END_OF_LIST()
    },
    .subsections = (const VMStateDescription * const []) {
        &icount_vmstate_timers,
        NULL
    }
};

static void do_nothing(CPUState *cpu, run_on_cpu_data unused)
{
}

void qemu_timer_notify_cb(void *opaque, QEMUClockType type)
{
    if (!icount_enabled() || type != QEMU_CLOCK_VIRTUAL) {
        qemu_notify_event();
        return;
    }

    if (qemu_in_vcpu_thread()) {
        /*
         * A CPU is currently running; send it out of the
         * tcg_cpu_exec() loop so it will recalculate its
         * icount deadline immediately.
         */
        cpu_exit(current_cpu);
    } else if (first_cpu) {
        /*
         * cpu_exit() is not enough to kick a halted CPU out of
         * qemu_tcg_wait_io_event.  async_run_on_cpu, instead,
         * causes cpu_thread_is_idle to return false.  This way,
         * handle_icount_deadline can run.
         * If we have no CPUs at all for some reason, we don't
         * need to do anything.
         */
        async_run_on_cpu(first_cpu, do_nothing, RUN_ON_CPU_NULL);
    }
}

TimersState timers_state;

/* initialize timers state and the cpu throttle for convenience */
void cpu_timers_init(void)
{
    seqlock_init(&timers_state.vm_clock_seqlock);
    qemu_spin_init(&timers_state.vm_clock_lock);
    vmstate_register(NULL, 0, &vmstate_timers, &timers_state);
}
