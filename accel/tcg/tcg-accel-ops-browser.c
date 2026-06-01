/*
 * QEMU TCG dedicated browser worker vCPU implementation
 *
 * Copyright (c) 2026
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
#include "exec/cpu-common.h"
#include "exec/translation-block.h"
#include "system/replay.h"
#include "system/runstate.h"
#include "system/cpus.h"
#include "system/tcg.h"
#include "qemu/guest-random.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "tcg/startup.h"
#include "tcg-accel-ops.h"
#include "tcg-accel-ops-browser.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/em_js.h>
#endif

#ifdef CONFIG_BROWSER_CANVAS
void browser_canvas_drain_pending_input(void);
#endif

static QEMUBH *browser_tcg_bh;
static QEMUTimer *browser_tcg_timer;
static CPUState *browser_tcg_next_cpu;
static QemuCond *browser_tcg_halt_cond;
static QemuThread *browser_tcg_cpu_thread;
static bool browser_tcg_registered;
static bool browser_tcg_bh_active;

#ifdef __EMSCRIPTEN__
void qemu_wasm64_browser_tcg_host_wake(void);
#endif

#ifdef __EMSCRIPTEN__
EM_JS(int32_t, browser_tcg_js_int_env, (const char *name), {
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

EM_JS(uint32_t, browser_tcg_js_post_input_host_yield_interval,
      (uint32_t fallback_interval), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
      return Number(fallback_interval) >>> 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const interval =
      Number(globalThis.__qemuWasm64TcgPostInputHostYieldInterval ||
        env.QEMU_WASM64_TCG_POST_INPUT_HOST_YIELD_INTERVAL || 0);
    if (!Number.isFinite(interval) || interval <= 0) {
      return Number(fallback_interval) >>> 0;
    }
    return Math.min(interval, 10000) >>> 0;
});

EM_JS(int32_t, browser_tcg_js_post_input_int_env,
      (const char *name, int32_t fallback_value), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
      return Number(fallback_value) | 0;
    }
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const env = globalThis.__qemuWasm64Env || {};
    const raw = env[UTF8ToString(pn(name))];
    if (raw === undefined || raw === null || String(raw).length === 0) {
      return Number(fallback_value) | 0;
    }
    const value = Number(raw);
    if (!Number.isFinite(value) || value < 0) {
      return Number(fallback_value) | 0;
    }
    return Math.min(value, 0x7fffffff) | 0;
});

EM_JS(int, browser_tcg_js_post_input_active, (void), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    return until && Date.now() <= until ? 1 : 0;
});

EM_JS(int, browser_tcg_js_hpet_delta_no_guest_timer_skip_active, (void), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
      return 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const isOn = value => /^(1|true|on|yes)$/i.test(String(value || ""));
    const legacyEnabled = isOn(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_ALLOW_NO_GUEST_TIMER_SKIP);
    const stateBoundaryEnabled = isOn(
      env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_NO_GUEST_TIMER_SKIP);
    if (!legacyEnabled && !stateBoundaryEnabled) {
      return 0;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_NO_GUEST_TIMER_SKIP_THRESHOLD ||
      20);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 20;
    const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
    const exact = wasmTb.postdiffExactProbe || {};
    const tcgStats = globalThis.__qemuWasm64TcgStats || {};
    const selectedPcLoopStats = tcgStats.selectedPcLoopStats || {};
    const selectedByPc = selectedPcLoopStats.byPc || {};
    const pc56867d0Returns = Number(
      (selectedByPc.pc56867d0 && selectedByPc.pc56867d0.returns) || 0);
    let pc5b11ddWindowBypassHpetDelta = false;
    let pc56867d0PrewindowRiskBypassHpetDelta = false;
    let pc56867d0PrewindowRisk = false;
    if (stateBoundaryEnabled && isOn(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_BYPASS_MIN_EXACT)) {
      const preBypassPc5b11dd = Number(exact.pc5b11ddEnter || 0);
      const preBypassWindowMinRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN ||
        1000);
      const preBypassWindowMaxRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX ||
        1200);
      const preBypassWindowMin =
        Number.isFinite(preBypassWindowMinRaw) && preBypassWindowMinRaw >= 0
          ? preBypassWindowMinRaw
          : 1000;
      const preBypassWindowMax =
        Number.isFinite(preBypassWindowMaxRaw) &&
        preBypassWindowMaxRaw >= preBypassWindowMin
          ? preBypassWindowMaxRaw
          : 1200;
      pc5b11ddWindowBypassHpetDelta =
        preBypassPc5b11dd >= preBypassWindowMin &&
        preBypassPc5b11dd <= preBypassWindowMax;
    }
    if (stateBoundaryEnabled && isOn(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_RISK)) {
      const preRiskPc5b11dd = Number(exact.pc5b11ddEnter || 0);
      const preRiskPc5b1120 = Number(exact.pc5b1120Enter || 0);
      const preRiskWindowMinRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN ||
        1000);
      const preRiskWindowMin =
        Number.isFinite(preRiskWindowMinRaw) && preRiskWindowMinRaw >= 0
          ? preRiskWindowMinRaw
          : 1000;
      const preRiskMinReturnsRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MIN_RETURNS ||
        1024);
      const preRiskMinReturns =
        Number.isFinite(preRiskMinReturnsRaw) && preRiskMinReturnsRaw >= 0
          ? preRiskMinReturnsRaw
          : 1024;
      const preRiskMaxPc5b1120Raw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MAX_PC5B1120 ||
        120000);
      const preRiskMaxPc5b1120 =
        Number.isFinite(preRiskMaxPc5b1120Raw) && preRiskMaxPc5b1120Raw >= 0
          ? preRiskMaxPc5b1120Raw
          : 120000;
      pc56867d0PrewindowRiskBypassHpetDelta =
        pc56867d0Returns >= preRiskMinReturns &&
        preRiskPc5b11dd < preRiskWindowMin &&
        preRiskPc5b1120 <= preRiskMaxPc5b1120;
    }
    if (hpetDelta < threshold && !pc5b11ddWindowBypassHpetDelta &&
        !pc56867d0PrewindowRiskBypassHpetDelta) {
      return 0;
    }

    let reason = "hpet-delta";
    if (stateBoundaryEnabled) {
      const minPc5510e0Raw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MIN_PC5510E0 || 30000);
      const minPc5b1120Raw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MIN_PC5B1120 || 600000);
      const maxPc5b11ddRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_MAX_PC5B11DD || -1);
      const minPc5510e0 =
        Number.isFinite(minPc5510e0Raw) && minPc5510e0Raw >= 0
          ? minPc5510e0Raw
          : 30000;
      const minPc5b1120 =
        Number.isFinite(minPc5b1120Raw) && minPc5b1120Raw >= 0
          ? minPc5b1120Raw
          : 600000;
      const maxPc5b11dd =
        Number.isFinite(maxPc5b11ddRaw) && maxPc5b11ddRaw >= 0
          ? maxPc5b11ddRaw
          : -1;
      const pc5510e0 = Number(exact.pc5510e0Enter || 0);
      const pc5b1120 = Number(exact.pc5b1120Enter || 0);
      const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
      if (isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_BOUNDARY_WINDOW_SYNC)) {
        const syncStats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        const root = syncStats.pc56867d0PhaseSameTbBudget;
        if (root) {
          const numberEnv = (name, fallback) => {
            const raw = Number(env[name]);
            return Number.isFinite(raw) ? raw : fallback;
          };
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
          const releaseWindowExitReason = (() => {
            if (pc56867d0Returns < releaseMinReturns) {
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
          })();
          const nowSync = Date.now();
          root.boundaryWindowChecks =
            (root.boundaryWindowChecks || 0) + 1;
          root.boundaryWindowLastAt = nowSync;
          root.boundaryWindowLastExact = {
            pc5510e0,
            pc5b1120,
            pc5b11dd,
          };
          root.boundaryWindowLastReturns = pc56867d0Returns;
          root.boundaryWindowLastExitReason = releaseWindowExitReason;
          root.boundaryWindowConfig = {
            releaseMinReturns,
            releaseMinPc5510e0,
            releaseMaxPc5510e0,
            releaseMinPc5b1120,
            releaseMaxPc5b1120,
            releaseMinPc5b11dd,
            releaseMaxPc5b11dd,
          };
          if (releaseWindowExitReason) {
            const wasCooling =
              Number(root.releaseCooldownUntilCheck || 0) > 0 ||
              Number(root.releaseCooldownUntilMs || 0) > nowSync;
            const hasReleaseState =
              wasCooling || Number(root.releaseHits || 0) > 0 ||
              Number(root.cooldownHits || 0) > 0 ||
              !!root.boundaryReleaseBlocked;
            if (hasReleaseState) {
              root.boundaryReleaseBlocked = true;
              root.boundaryReleaseBlockedReason = releaseWindowExitReason;
              root.boundaryReleaseBlockedAt = nowSync;
              root.boundaryReleaseBlockedExact = {
                pc5510e0,
                pc5b1120,
                pc5b11dd,
              };
              root.boundaryReleaseBlockedReturns = pc56867d0Returns;
              root.boundaryWindowBlocks =
                (root.boundaryWindowBlocks || 0) + 1;
              if (wasCooling) {
                root.releaseCooldownUntilCheck = 0;
                root.releaseCooldownUntilMs = 0;
                root.boundaryWindowDisarms =
                  (root.boundaryWindowDisarms || 0) + 1;
              }
            }
          } else {
            root.boundaryWindowInWindow =
              (root.boundaryWindowInWindow || 0) + 1;
          }
        }
      }
      const progressTargetHoldBoundary = isOn(
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_BOUNDARY ||
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD);
      if (progressTargetHoldBoundary) {
        const holdStats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        const holdRoot = holdStats.pc56867d0PhaseSameTbBudget || {};
        if (holdRoot.progressTargetHoldActive) {
          const holdExact = holdRoot.progressTargetHoldExact || {};
          const pulseChecksRaw = Number(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_PULSE_CHECKS ||
            0);
          const pulseChecks =
            Number.isFinite(pulseChecksRaw) && pulseChecksRaw > 0
              ? Math.min(pulseChecksRaw, 1000000)
              : 0;
          const pulseMaxPc5b11ddRaw = Number(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_PROGRESS_TARGET_HOLD_PULSE_MAX_PC5B11DD ||
            1450);
          const pulseMaxPc5b11dd =
            Number.isFinite(pulseMaxPc5b11ddRaw) && pulseMaxPc5b11ddRaw >= 0
              ? pulseMaxPc5b11ddRaw
              : 1450;
          const nowHold = Date.now();
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHold =
            true;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldAt =
            nowHold;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5510e0 =
            pc5510e0;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5b1120 =
            pc5b1120;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPc5b11dd =
            pc5b11dd;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedAt =
            holdRoot.progressTargetHoldAt || 0;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5510e0 =
            Number(holdExact.pc5510e0 || 0);
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5b1120 =
            Number(holdExact.pc5b1120 || 0);
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldLatchedPc5b11dd =
            Number(holdExact.pc5b11dd || 0);
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseChecks =
            pulseChecks;
          holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseMaxPc5b11dd =
            pulseMaxPc5b11dd;
          if (pulseChecks > 0) {
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseUsed =
              Number(holdRoot.progressTargetHoldPulseUsed || 0);
            if (pc5b11dd > pulseMaxPc5b11dd) {
              holdRoot.progressTargetHoldPulseGuardHits =
                (holdRoot.progressTargetHoldPulseGuardHits || 0) + 1;
              holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseGuard =
                true;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
                "progress-target-pulse-guard";
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
                hpetDelta;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
                pc5510e0;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
                pc5b1120;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
                pc5b11dd;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaits =
                (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold;
              return 0;
            }
            if (Number(holdRoot.progressTargetHoldPulseUsed || 0) >=
                pulseChecks) {
              holdRoot.progressTargetHoldPulseExhausted =
                (holdRoot.progressTargetHoldPulseExhausted || 0) + 1;
              holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseExhausted =
                true;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
                "progress-target-pulse-exhausted";
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
                hpetDelta;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
                pc5510e0;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
                pc5b1120;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
                pc5b11dd;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaits =
                (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
              holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold;
              return 0;
            }
            holdRoot.progressTargetHoldPulseUsed =
              (holdRoot.progressTargetHoldPulseUsed || 0) + 1;
            holdRoot.progressTargetHoldPulseHits =
              (holdRoot.progressTargetHoldPulseHits || 0) + 1;
            holdRoot.progressTargetHoldPulseLastAt = nowHold;
            holdRoot.progressTargetHoldPulseLastExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseActive =
              true;
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulseUsed =
              holdRoot.progressTargetHoldPulseUsed || 0;
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5510e0 =
              pc5510e0;
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5b1120 =
              pc5b1120;
            holdStats.postInputStateBoundaryNoGuestTimerSkipProgressTargetHoldPulsePc5b11dd =
              pc5b11dd;
          } else {
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "progress-target-hold";
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (holdStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            holdStats.postInputStateBoundaryNoGuestTimerSkipWaitAt = nowHold;
            return 0;
          }
        }
      }
      const twoStageHandoffBoundary = isOn(
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_BOUNDARY ||
        env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF);
      if (twoStageHandoffBoundary) {
        const handoffStats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        const handoffRoot = handoffStats.pc56867d0PhaseSameTbBudget || {};
        const handoffNumberEnv = (name, fallback, minValue, maxValue) => {
          const raw = Number(env[name]);
          const value = Number.isFinite(raw) ? raw : fallback;
          return Math.min(Math.max(value, minValue), maxValue);
        };
        const stage1ReleasePulseEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE);
        const stage1ReleasePulseChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_CHECKS",
          0, 0, 1000000);
        const stage1ReleasePulseMaxPc5510e0 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5510E0",
          60000, 0, 0x7fffffff);
        const stage1ReleasePulseMaxPc5b1120 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5B1120",
          900000, 0, 0x7fffffff);
        const stage1ReleasePulseMaxPc5b11dd = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_PULSE_MAX_PC5B11DD",
          2000, 0, 0x7fffffff);
        const stage1ReleaseContinueEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE);
        const stage1ReleaseContinueMaxChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_CHECKS",
          0, 0, 1000000);
        const stage1ReleaseContinueGraceChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_GRACE_CHECKS",
          0, 0, 1000000);
        const stage1ReleaseContinueRegraceOnProgress = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_REGRACE_ON_PROGRESS);
        const stage1ReleaseContinueRegraceChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_REGRACE_CHECKS",
          stage1ReleaseContinueGraceChecks, 0, 1000000);
        const stage1ReleaseContinuePlateauChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_PLATEAU_CHECKS",
          64, 1, 1000000);
        const stage1ReleaseContinueMinDeltaPc5b1120 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MIN_DELTA_PC5B1120",
          1, 0, 1000000);
        const stage1ReleaseContinueMaxPc5510e0 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5510E0",
          60000, 0, 0x7fffffff);
        const stage1ReleaseContinueMaxPc5b1120 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5B1120",
          900000, 0, 0x7fffffff);
        const stage1ReleaseContinueMinPc5b11dd = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MIN_PC5B11DD",
          1136, 0, 0x7fffffff);
        const stage1ReleaseContinueMaxPc5b11dd = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_MAX_PC5B11DD",
          2000, stage1ReleaseContinueMinPc5b11dd, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN);
        const stage1ReleaseContinueTargetDrainChecks = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_CHECKS",
          0, 0, 1000000);
        const stage1ReleaseContinueTargetDrainSticky = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_STICKY || "1");
        const stage1ReleaseContinueTargetDrainMinPc5510e0 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5510E0",
          0, 0, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainMaxPc5510e0 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5510E0",
          60000, 0, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainMinPc5b1120 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5B1120",
          240000, 0, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainMaxPc5b1120 = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5B1120",
          900000, stage1ReleaseContinueTargetDrainMinPc5b1120, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainMinPc5b11dd = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MIN_PC5B11DD",
          1399, 0, 0x7fffffff);
        const stage1ReleaseContinueTargetDrainMaxPc5b11dd = handoffNumberEnv(
          "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TARGET_DRAIN_MAX_PC5B11DD",
          2000, stage1ReleaseContinueTargetDrainMinPc5b11dd, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT);
        const stage1ReleaseContinueTransitionExitMinPc5b1120 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MIN_PC5B1120",
            0, 0, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitMinPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MIN_PC5B11DD",
            1399, 0, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitMaxPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_MAX_PC5B11DD",
            2000, stage1ReleaseContinueTransitionExitMinPc5b11dd,
            0x7fffffff);
        const stage1ReleaseContinueTransitionExitRestoreHandoffActive = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_RESTORE_HANDOFF_ACTIVE);
        const stage1ReleaseContinueTransitionExitPostRunEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN);
        const stage1ReleaseContinueTransitionExitPostRunChecks =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_CHECKS",
            0, 0, 1000000);
        const stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5510E0",
            60000, 0, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitPostRunMinPc5b1120 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MIN_PC5B1120",
            240000, 0, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5B1120",
            900000, stage1ReleaseContinueTransitionExitPostRunMinPc5b1120,
            0x7fffffff);
        const stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MIN_PC5B11DD",
            1399, 0, 0x7fffffff);
        const stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_TRANSITION_EXIT_POST_RUN_MAX_PC5B11DD",
            2000, stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd,
            0x7fffffff);
        const stage1ReleaseContinue1136ReleaseEnabled = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE);
        const stage1ReleaseContinue1136ReleaseMinPc5510e0 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5510E0",
            0, 0, 0x7fffffff);
        const stage1ReleaseContinue1136ReleaseMaxPc5510e0 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5510E0",
            60000, stage1ReleaseContinue1136ReleaseMinPc5510e0,
            0x7fffffff);
        const stage1ReleaseContinue1136ReleaseMinPc5b1120 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5B1120",
            240000, 0, 0x7fffffff);
        const stage1ReleaseContinue1136ReleaseMaxPc5b1120 =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5B1120",
            500000, stage1ReleaseContinue1136ReleaseMinPc5b1120,
            0x7fffffff);
        const stage1ReleaseContinue1136ReleaseMinPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MIN_PC5B11DD",
            1136, 0, 0x7fffffff);
        const stage1ReleaseContinue1136ReleaseMaxPc5b11dd =
          handoffNumberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_MAX_PC5B11DD",
            1136, stage1ReleaseContinue1136ReleaseMinPc5b11dd,
            0x7fffffff);
        const stage1ReleaseContinue1136ReleaseRestoreHandoffActive = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RESTORE_HANDOFF_ACTIVE || "1");
        const stage1ReleaseContinue1136ReleaseResetStageSkips = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RESET_STAGE_SKIPS || "1");
        const stage1ReleaseContinue1136ReleaseReturnRun = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_RETURN_RUN || "1");
        const stage1ReleaseContinue1136ReleaseLockoutReleaseWindow = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_LOCKOUT_RELEASE_WINDOW || "1");
        const stage1ReleaseContinue1136ReleaseDirectFromWindow = isOn(
          env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_CONTINUE_1136_RELEASE_DIRECT_FROM_WINDOW);
        const stage1ReleasePulse = handoffRoot.twoStageHandoffStage1ReleasePulse;
        if (stage1ReleasePulse && stage1ReleasePulse.active) {
          const nowPulse = Date.now();
          const used = Number(stage1ReleasePulse.used || 0);
          const limit = Number(stage1ReleasePulse.checks || 0);
          const outOfWindow =
            (stage1ReleasePulse.maxPc5510e0 &&
             pc5510e0 > stage1ReleasePulse.maxPc5510e0) ||
            (stage1ReleasePulse.maxPc5b1120 &&
             pc5b1120 > stage1ReleasePulse.maxPc5b1120) ||
            (stage1ReleasePulse.maxPc5b11dd &&
             pc5b11dd > stage1ReleasePulse.maxPc5b11dd);
          stage1ReleasePulse.lastAt = nowPulse;
          stage1ReleasePulse.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
          stage1ReleasePulse.lastUsed = used;
          stage1ReleasePulse.lastLimit = limit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulse =
            true;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseChecks =
            limit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseUsed =
            used;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b11dd =
            pc5b11dd;
          if (outOfWindow) {
            stage1ReleasePulse.active = false;
            stage1ReleasePulse.guardStops =
              Number(stage1ReleasePulse.guardStops || 0) + 1;
            stage1ReleasePulse.guardAt = nowPulse;
            stage1ReleasePulse.guardExact = { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseGuard =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-pulse-guard";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowPulse;
          } else if (limit > 0 && used < limit) {
            stage1ReleasePulse.used = used + 1;
            stage1ReleasePulse.hits =
              Number(stage1ReleasePulse.hits || 0) + 1;
            stage1ReleasePulse.lastHitAt = nowPulse;
            stage1ReleasePulse.lastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseActive =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseUsed =
              stage1ReleasePulse.used;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-pulse-run";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowPulse;
            return 0;
          } else {
            stage1ReleasePulse.active = false;
            stage1ReleasePulse.exhausted =
              Number(stage1ReleasePulse.exhausted || 0) + 1;
            stage1ReleasePulse.exhaustedAt = nowPulse;
            stage1ReleasePulse.exhaustedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseExhausted =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-pulse-exhausted";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowPulse;
          }
        }
        const stage1ReleasePostTransitionRun =
          handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun;
        if (stage1ReleasePostTransitionRun &&
            stage1ReleasePostTransitionRun.active) {
          const nowPostRun = Date.now();
          const used = Number(stage1ReleasePostTransitionRun.used || 0);
          const limit = Number(stage1ReleasePostTransitionRun.checks || 0);
          const maxPc5510e0 =
            Number(stage1ReleasePostTransitionRun.maxPc5510e0 || 0);
          const minPc5b1120 =
            Number(stage1ReleasePostTransitionRun.minPc5b1120 || 0);
          const maxPc5b1120 =
            Number(stage1ReleasePostTransitionRun.maxPc5b1120 || 0);
          const minPc5b11dd =
            Number(stage1ReleasePostTransitionRun.minPc5b11dd || 0);
          const maxPc5b11dd =
            Number(stage1ReleasePostTransitionRun.maxPc5b11dd || 0);
          const inWindow =
            (!maxPc5510e0 || pc5510e0 <= maxPc5510e0) &&
            pc5b1120 >= minPc5b1120 &&
            (!maxPc5b1120 || pc5b1120 <= maxPc5b1120) &&
            pc5b11dd >= minPc5b11dd &&
            (!maxPc5b11dd || pc5b11dd <= maxPc5b11dd);
          stage1ReleasePostTransitionRun.lastAt = nowPostRun;
          stage1ReleasePostTransitionRun.lastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          stage1ReleasePostTransitionRun.lastInWindow = inWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRun =
            true;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunChecks =
            limit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunUsed =
            used;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunInWindow =
            inWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b11dd =
            pc5b11dd;
          if (!inWindow) {
            stage1ReleasePostTransitionRun.active = false;
            stage1ReleasePostTransitionRun.guardStops =
              Number(stage1ReleasePostTransitionRun.guardStops || 0) + 1;
            stage1ReleasePostTransitionRun.guardAt = nowPostRun;
            stage1ReleasePostTransitionRun.guardExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunGuard =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-post-transition-run-guard";
          } else if (limit > 0 && used >= limit) {
            stage1ReleasePostTransitionRun.active = false;
            stage1ReleasePostTransitionRun.exhausted =
              Number(stage1ReleasePostTransitionRun.exhausted || 0) + 1;
            stage1ReleasePostTransitionRun.exhaustedAt = nowPostRun;
            stage1ReleasePostTransitionRun.exhaustedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunExhausted =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-post-transition-run-exhausted";
          } else {
            stage1ReleasePostTransitionRun.used = used + 1;
            stage1ReleasePostTransitionRun.hits =
              Number(stage1ReleasePostTransitionRun.hits || 0) + 1;
            stage1ReleasePostTransitionRun.lastHitAt = nowPostRun;
            stage1ReleasePostTransitionRun.lastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunActive =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunUsed =
              stage1ReleasePostTransitionRun.used;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-post-transition-run";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowPostRun;
            return 0;
          }
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
            hpetDelta;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
            pc5b11dd;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
            nowPostRun;
        }
        const stage1ReleaseContinue =
          handoffRoot.twoStageHandoffStage1ReleaseContinue;
        if (stage1ReleaseContinue && stage1ReleaseContinue.active) {
          const nowContinue = Date.now();
          const used = Number(stage1ReleaseContinue.used || 0);
          const limit = Number(stage1ReleaseContinue.maxChecks || 0);
          const graceLimit =
            Number(stage1ReleaseContinue.graceChecks || 0);
          const regraceChecks =
            Number(stage1ReleaseContinue.regraceChecks || 0);
          let graceUntil =
            Number(stage1ReleaseContinue.graceUntil || graceLimit);
          const plateauLimit =
            Number(stage1ReleaseContinue.plateauChecks || 0);
          const minDelta =
            Number(stage1ReleaseContinue.minDeltaPc5b1120 || 0);
          const lastPc5b1120 =
            Number(stage1ReleaseContinue.lastPc5b1120 || 0);
          const graceActive = graceUntil > 0 && used < graceUntil;
          const targetDrainEnabled = !!stage1ReleaseContinue.targetDrain;
          const targetDrainChecks =
            Number(stage1ReleaseContinue.targetDrainChecks || 0);
          const targetDrainSticky =
            stage1ReleaseContinue.targetDrainSticky !== false;
          const targetDrainMinPc5510e0 =
            Number(stage1ReleaseContinue.targetDrainMinPc5510e0 || 0);
          const targetDrainMaxPc5510e0 =
            Number(stage1ReleaseContinue.targetDrainMaxPc5510e0 || 0);
          const targetDrainMinPc5b1120 =
            Number(stage1ReleaseContinue.targetDrainMinPc5b1120 || 0);
          const targetDrainMaxPc5b1120 =
            Number(stage1ReleaseContinue.targetDrainMaxPc5b1120 || 0);
          const targetDrainMinPc5b11dd =
            Number(stage1ReleaseContinue.targetDrainMinPc5b11dd || 0);
          const targetDrainMaxPc5b11dd =
            Number(stage1ReleaseContinue.targetDrainMaxPc5b11dd || 0);
          let targetDrainUntil =
            Number(stage1ReleaseContinue.targetDrainUntil || 0);
          const targetDrainInWindow =
            targetDrainEnabled &&
            targetDrainChecks > 0 &&
            pc5510e0 >= targetDrainMinPc5510e0 &&
            (!targetDrainMaxPc5510e0 ||
             pc5510e0 <= targetDrainMaxPc5510e0) &&
            pc5b1120 >= targetDrainMinPc5b1120 &&
            (!targetDrainMaxPc5b1120 ||
             pc5b1120 <= targetDrainMaxPc5b1120) &&
            pc5b11dd >= targetDrainMinPc5b11dd &&
            (!targetDrainMaxPc5b11dd ||
             pc5b11dd <= targetDrainMaxPc5b11dd);
          if (targetDrainInWindow) {
            stage1ReleaseContinue.targetDrainHits =
              Number(stage1ReleaseContinue.targetDrainHits || 0) + 1;
            stage1ReleaseContinue.lastTargetDrainAt = nowContinue;
            stage1ReleaseContinue.lastTargetDrainExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            if (targetDrainSticky) {
              if (!stage1ReleaseContinue.targetDrainLatched) {
                stage1ReleaseContinue.targetDrainLatched = true;
                targetDrainUntil = used + targetDrainChecks;
                stage1ReleaseContinue.targetDrainUntil = targetDrainUntil;
                stage1ReleaseContinue.targetDrainArms =
                  Number(stage1ReleaseContinue.targetDrainArms || 0) + 1;
                stage1ReleaseContinue.targetDrainArmedAt = nowContinue;
                stage1ReleaseContinue.targetDrainArmedExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
              }
            } else {
              targetDrainUntil = Math.max(targetDrainUntil, used + 1);
              stage1ReleaseContinue.targetDrainUntil = targetDrainUntil;
            }
          }
          const targetDrainLatched = targetDrainSticky ?
            !!stage1ReleaseContinue.targetDrainLatched :
            targetDrainInWindow;
          const targetDrainActive =
            targetDrainEnabled &&
            targetDrainChecks > 0 &&
            targetDrainLatched &&
            used < targetDrainUntil;
          const transitionExitEnabled =
            !!stage1ReleaseContinue.transitionExit;
          const transitionExitMinPc5b1120 =
            Number(stage1ReleaseContinue.transitionExitMinPc5b1120 || 0);
          const transitionExitMinPc5b11dd =
            Number(stage1ReleaseContinue.transitionExitMinPc5b11dd || 0);
          const transitionExitMaxPc5b11dd =
            Number(stage1ReleaseContinue.transitionExitMaxPc5b11dd || 0);
          const transitionExitInWindow =
            transitionExitEnabled &&
            pc5b1120 >= transitionExitMinPc5b1120 &&
            pc5b11dd >= transitionExitMinPc5b11dd &&
            (!transitionExitMaxPc5b11dd ||
             pc5b11dd <= transitionExitMaxPc5b11dd);
          const release1136Enabled =
            !!stage1ReleaseContinue.release1136;
          const release1136MinPc5510e0 =
            Number(stage1ReleaseContinue.release1136MinPc5510e0 || 0);
          const release1136MaxPc5510e0 =
            Number(stage1ReleaseContinue.release1136MaxPc5510e0 || 0);
          const release1136MinPc5b1120 =
            Number(stage1ReleaseContinue.release1136MinPc5b1120 || 0);
          const release1136MaxPc5b1120 =
            Number(stage1ReleaseContinue.release1136MaxPc5b1120 || 0);
          const release1136MinPc5b11dd =
            Number(stage1ReleaseContinue.release1136MinPc5b11dd || 0);
          const release1136MaxPc5b11dd =
            Number(stage1ReleaseContinue.release1136MaxPc5b11dd || 0);
          const release1136RestoreHandoffActive =
            stage1ReleaseContinue.release1136RestoreHandoffActive !== false;
          const release1136ResetStageSkips =
            stage1ReleaseContinue.release1136ResetStageSkips !== false;
          const release1136ReturnRun =
            stage1ReleaseContinue.release1136ReturnRun !== false;
          const release1136LockoutReleaseWindow =
            stage1ReleaseContinue.release1136LockoutReleaseWindow !== false;
          const release1136InWindow =
            release1136Enabled &&
            targetDrainActive &&
            pc5510e0 >= release1136MinPc5510e0 &&
            (!release1136MaxPc5510e0 ||
             pc5510e0 <= release1136MaxPc5510e0) &&
            pc5b1120 >= release1136MinPc5b1120 &&
            (!release1136MaxPc5b1120 ||
             pc5b1120 <= release1136MaxPc5b1120) &&
            pc5b11dd >= release1136MinPc5b11dd &&
            (!release1136MaxPc5b11dd ||
             pc5b11dd <= release1136MaxPc5b11dd);
          const counterProgress =
            pc5b1120 >= (lastPc5b1120 + Math.max(0, minDelta));
          const progress =
            graceActive || targetDrainActive || counterProgress;
          const plateau = progress ? 0 :
            Number(stage1ReleaseContinue.plateau || 0) + 1;
          const outOfWindow =
            (stage1ReleaseContinue.maxPc5510e0 &&
             pc5510e0 > stage1ReleaseContinue.maxPc5510e0) ||
            (stage1ReleaseContinue.maxPc5b1120 &&
             pc5b1120 > stage1ReleaseContinue.maxPc5b1120) ||
            (stage1ReleaseContinue.minPc5b11dd &&
             pc5b11dd < stage1ReleaseContinue.minPc5b11dd) ||
            (stage1ReleaseContinue.maxPc5b11dd &&
             pc5b11dd > stage1ReleaseContinue.maxPc5b11dd);
          stage1ReleaseContinue.lastAt = nowContinue;
          stage1ReleaseContinue.lastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          if (counterProgress &&
              stage1ReleaseContinue.regraceOnProgress &&
              regraceChecks > 0) {
            graceUntil = Math.max(graceUntil, used + regraceChecks);
            stage1ReleaseContinue.graceUntil = graceUntil;
            stage1ReleaseContinue.regrants =
              Number(stage1ReleaseContinue.regrants || 0) + 1;
            stage1ReleaseContinue.lastRegrantAt = nowContinue;
            stage1ReleaseContinue.lastRegrantExact =
              { pc5510e0, pc5b1120, pc5b11dd };
          }
          stage1ReleaseContinue.lastUsed = used;
          stage1ReleaseContinue.lastLimit = limit;
          stage1ReleaseContinue.lastGraceUntil = graceUntil;
          stage1ReleaseContinue.lastGraceActive = graceActive;
          stage1ReleaseContinue.lastTargetDrainInWindow =
            targetDrainInWindow;
          stage1ReleaseContinue.lastTargetDrainActive =
            targetDrainActive;
          stage1ReleaseContinue.lastTargetDrainLatched =
            targetDrainLatched;
          stage1ReleaseContinue.lastTargetDrainUntil =
            targetDrainUntil;
          stage1ReleaseContinue.last1136ReleaseInWindow =
            release1136InWindow;
          stage1ReleaseContinue.lastCounterProgress = counterProgress;
          stage1ReleaseContinue.lastProgress = progress;
          stage1ReleaseContinue.plateau = plateau;
          if (counterProgress) {
            stage1ReleaseContinue.lastPc5b1120 = pc5b1120;
            stage1ReleaseContinue.maxSeenPc5b1120 =
              Math.max(Number(stage1ReleaseContinue.maxSeenPc5b1120 || 0),
                       pc5b1120);
          }
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue =
            true;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueMaxChecks =
            limit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueUsed =
            used;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceChecks =
            graceLimit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceUntil =
            graceUntil;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceActive =
            graceActive;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegraceChecks =
            regraceChecks;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegrants =
            Number(stage1ReleaseContinue.regrants || 0);
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrain =
            targetDrainEnabled;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainChecks =
            targetDrainChecks;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainSticky =
            targetDrainSticky;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainInWindow =
            targetDrainInWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainActive =
            targetDrainActive;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainLatched =
            targetDrainLatched;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainUntil =
            targetDrainUntil;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainHits =
            Number(stage1ReleaseContinue.targetDrainHits || 0);
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainArms =
            Number(stage1ReleaseContinue.targetDrainArms || 0);
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauChecks =
            plateauLimit;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateau =
            plateau;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueCounterProgress =
            counterProgress;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueProgress =
            progress;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExit =
            transitionExitEnabled;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitInWindow =
            transitionExitInWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release =
            release1136Enabled;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseInWindow =
            release1136InWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseRestoreHandoffActive =
            release1136RestoreHandoffActive;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseResetStageSkips =
            release1136ResetStageSkips;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseReturnRun =
            release1136ReturnRun;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseLockoutReleaseWindow =
            release1136LockoutReleaseWindow;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b11dd =
            pc5b11dd;
          if (transitionExitInWindow) {
            stage1ReleaseContinue.active = false;
            stage1ReleaseContinue.transitionExits =
              Number(stage1ReleaseContinue.transitionExits || 0) + 1;
            stage1ReleaseContinue.transitionExitAt = nowContinue;
            stage1ReleaseContinue.transitionExitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            if (stage1ReleaseContinue.transitionExitRestoreHandoffActive) {
              handoffRoot.twoStageHandoffActive = true;
              handoffRoot.twoStageHandoffStage =
                "stage1-release-transition-exit";
              handoffRoot.twoStageHandoffAt = nowContinue;
              handoffRoot.twoStageHandoffExact =
                { pc5510e0, pc5b1120, pc5b11dd };
            }
            if (stage1ReleaseContinue.transitionExitPostRun &&
                Number(stage1ReleaseContinue.transitionExitPostRunChecks || 0) > 0) {
              const postRun =
                handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun ||
                (handoffRoot.twoStageHandoffStage1ReleasePostTransitionRun = {});
              postRun.active = true;
              postRun.checks =
                Number(stage1ReleaseContinue.transitionExitPostRunChecks || 0);
              postRun.used = 0;
              postRun.armedAt = nowContinue;
              postRun.armedExact = { pc5510e0, pc5b1120, pc5b11dd };
              postRun.maxPc5510e0 =
                Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5510e0 || 0);
              postRun.minPc5b1120 =
                Number(stage1ReleaseContinue.transitionExitPostRunMinPc5b1120 || 0);
              postRun.maxPc5b1120 =
                Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5b1120 || 0);
              postRun.minPc5b11dd =
                Number(stage1ReleaseContinue.transitionExitPostRunMinPc5b11dd || 0);
              postRun.maxPc5b11dd =
                Number(stage1ReleaseContinue.transitionExitPostRunMaxPc5b11dd || 0);
              postRun.arms = Number(postRun.arms || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunArmed =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunChecks =
                postRun.checks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePostTransitionRunPc5b11dd =
                pc5b11dd;
            }
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitHit =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitRestoreHandoffActive =
              !!stage1ReleaseContinue.transitionExitRestoreHandoffActive;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-continue-transition-exit";
          } else if (release1136InWindow) {
            stage1ReleaseContinue.active = false;
            stage1ReleaseContinue.release1136Hits =
              Number(stage1ReleaseContinue.release1136Hits || 0) + 1;
            stage1ReleaseContinue.release1136At = nowContinue;
            stage1ReleaseContinue.release1136Exact =
              { pc5510e0, pc5b1120, pc5b11dd };
            if (release1136RestoreHandoffActive) {
              handoffRoot.twoStageHandoffActive = true;
              handoffRoot.twoStageHandoffStage =
                "stage1-release-continue-1136-release";
              handoffRoot.twoStageHandoffAt = nowContinue;
              handoffRoot.twoStageHandoffExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              if (release1136ResetStageSkips) {
                handoffRoot.twoStageHandoffStage1Skips = 0;
                handoffRoot.twoStageHandoffStage2Skips = 0;
                handoffRoot.twoStageHandoffStage2PlateauChecks = 0;
              }
              if (release1136LockoutReleaseWindow) {
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout =
                  true;
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutAt =
                  nowContinue;
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
              }
            }
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseHit =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-continue-1136-release";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowContinue;
            if (release1136ReturnRun) {
              return 0;
            }
          } else if (outOfWindow) {
            stage1ReleaseContinue.active = false;
            stage1ReleaseContinue.guardStops =
              Number(stage1ReleaseContinue.guardStops || 0) + 1;
            stage1ReleaseContinue.guardAt = nowContinue;
            stage1ReleaseContinue.guardExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGuard =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-continue-guard";
          } else if (limit > 0 && used >= limit) {
            stage1ReleaseContinue.active = false;
            stage1ReleaseContinue.exhausted =
              Number(stage1ReleaseContinue.exhausted || 0) + 1;
            stage1ReleaseContinue.exhaustedAt = nowContinue;
            stage1ReleaseContinue.exhaustedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueExhausted =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-continue-exhausted";
          } else if (!graceActive &&
                     !targetDrainActive &&
                     plateauLimit > 0 && plateau >= plateauLimit) {
            stage1ReleaseContinue.active = false;
            stage1ReleaseContinue.plateauStops =
              Number(stage1ReleaseContinue.plateauStops || 0) + 1;
            stage1ReleaseContinue.plateauStopAt = nowContinue;
            stage1ReleaseContinue.plateauStopExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauStop =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "stage1-release-continue-plateau";
          } else {
            stage1ReleaseContinue.used = used + 1;
            stage1ReleaseContinue.hits =
              Number(stage1ReleaseContinue.hits || 0) + 1;
            stage1ReleaseContinue.lastHitAt = nowContinue;
            stage1ReleaseContinue.lastHitExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueActive =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueUsed =
              stage1ReleaseContinue.used;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              targetDrainActive ?
              "stage1-release-continue-target-drain-run" :
              graceActive ?
              "stage1-release-continue-grace-run" :
              "stage1-release-continue-run";
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
              hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
              nowContinue;
            return 0;
          }
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
            hpetDelta;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
            pc5b11dd;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
            nowContinue;
        }
        if (handoffRoot.twoStageHandoffActive) {
          const numberEnv = (name, fallback, minValue, maxValue) => {
            const raw = Number(env[name]);
            const value = Number.isFinite(raw) ? raw : fallback;
            return Math.min(Math.max(value, minValue), maxValue);
          };
          const stage1MinPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MIN_PC5B11DD",
            1136, 0, 0x7fffffff);
          const stage1StopPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_STOP_PC5B11DD",
            1399, stage1MinPc5b11dd, 0x7fffffff);
          const stage1StopPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_STOP_PC5B1120",
            90000, 0, 0x7fffffff);
          const stage1MaxSkips = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_MAX_SKIPS",
            512, 0, 0x7fffffff);
          const stage2MaxPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_MAX_PC5B11DD",
            1450, stage1StopPc5b11dd, 0x7fffffff);
          const stage2MaxSkips = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_MAX_SKIPS",
            0, 0, 0x7fffffff);
          const stage2AdaptiveDecay = isOn(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_ADAPTIVE_DECAY);
          const stage2PlateauChecks = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_PLATEAU_CHECKS",
            64, 1, 0x7fffffff);
          const stage2DecayMinPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE2_DECAY_MIN_PC5B11DD",
            stage1StopPc5b11dd, stage1StopPc5b11dd, 0x7fffffff);
          const recentMax = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_RECENT_MAX",
            32, 0, 512);
          const stage1CapRecentMax = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_CAP_RECENT_MAX",
            0, 0, 512);
          const stage1TargetHoldEnabled = isOn(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD);
          const stage1TargetHoldPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PC5B1120",
            650000, 0, 0x7fffffff);
          const stage1TargetHoldMaxPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_MAX_PC5B11DD",
            1136, stage1MinPc5b11dd, 0x7fffffff);
          const stage1TargetHoldSkipBurst = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_SKIP_BURST",
            4096, 0, 1000000);
          const stage1TargetHoldRunPulse = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_RUN_PULSE",
            1, 0, 1000000);
          const stage1TargetHoldMaxCycles = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_MAX_CYCLES",
            64, 0, 1000000);
          const stage1TargetHoldPlateauProbe = isOn(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_PROBE);
          const stage1TargetHoldPlateauChecks = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_CHECKS",
            512, 1, 1000000);
          const stage1TargetHoldPlateauRelease = isOn(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE);
          const stage1TargetHoldPlateauReleaseMinPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MIN_PC5B1120",
            240000, 0, 0x7fffffff);
          const stage1TargetHoldPlateauReleaseMaxPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MAX_PC5B1120",
            300000, stage1TargetHoldPlateauReleaseMinPc5b1120,
            0x7fffffff);
          const stage1TargetHoldPlateauReleaseMinPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MIN_PC5B11DD",
            1136, stage1MinPc5b11dd, 0x7fffffff);
          const stage1TargetHoldPlateauReleaseMaxPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_TARGET_HOLD_PLATEAU_RELEASE_MAX_PC5B11DD",
            1136, stage1TargetHoldPlateauReleaseMinPc5b11dd,
            0x7fffffff);
          const stage1ReleaseWindowEnabled = isOn(
            env.QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW);
          const stage1ReleaseWindowMinPc5510e0 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5510E0",
            0, 0, 0x7fffffff);
          const stage1ReleaseWindowMaxPc5510e0 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5510E0",
            0, stage1ReleaseWindowMinPc5510e0, 0x7fffffff);
          const stage1ReleaseWindowMinPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B1120",
            280000, 0, 0x7fffffff);
          const stage1ReleaseWindowMaxPc5b1120 = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B1120",
            350000, stage1ReleaseWindowMinPc5b1120, 0x7fffffff);
          const stage1ReleaseWindowMinPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MIN_PC5B11DD",
            1399, stage1MinPc5b11dd, 0x7fffffff);
          const stage1ReleaseWindowMaxPc5b11dd = numberEnv(
            "QEMU_WASM64_TCG_PC56867D0_PHASE_SAME_TB_LOOP_TWO_STAGE_HANDOFF_STAGE1_RELEASE_WINDOW_MAX_PC5B11DD",
            1450, stage1ReleaseWindowMinPc5b11dd, 0x7fffffff);
          const nowHandoff = Date.now();
          handoffRoot.twoStageHandoffBoundaryChecks =
            (handoffRoot.twoStageHandoffBoundaryChecks || 0) + 1;
          handoffRoot.twoStageHandoffBoundaryLastAt = nowHandoff;
          handoffRoot.twoStageHandoffBoundaryLastExact =
            { pc5510e0, pc5b1120, pc5b11dd };
          handoffRoot.twoStageHandoffBoundaryLastReturns =
            pc56867d0Returns;
          handoffRoot.twoStageHandoffBoundaryConfig = {
            stage1MinPc5b11dd,
            stage1StopPc5b11dd,
            stage1StopPc5b1120,
            stage1MaxSkips,
            stage2MaxPc5b11dd,
            stage2MaxSkips,
            stage2AdaptiveDecay,
            stage2PlateauChecks,
            stage2DecayMinPc5b11dd,
            recentMax,
            stage1CapRecentMax,
            stage1TargetHoldEnabled,
            stage1TargetHoldPc5b1120,
            stage1TargetHoldMaxPc5b11dd,
            stage1TargetHoldSkipBurst,
            stage1TargetHoldRunPulse,
            stage1TargetHoldMaxCycles,
            stage1TargetHoldPlateauProbe,
            stage1TargetHoldPlateauChecks,
            stage1TargetHoldPlateauRelease,
            stage1TargetHoldPlateauReleaseMinPc5b1120,
            stage1TargetHoldPlateauReleaseMaxPc5b1120,
            stage1TargetHoldPlateauReleaseMinPc5b11dd,
            stage1TargetHoldPlateauReleaseMaxPc5b11dd,
            stage1ReleaseWindowEnabled,
            stage1ReleaseWindowMinPc5510e0,
            stage1ReleaseWindowMaxPc5510e0,
            stage1ReleaseWindowMinPc5b1120,
            stage1ReleaseWindowMaxPc5b1120,
            stage1ReleaseWindowMinPc5b11dd,
            stage1ReleaseWindowMaxPc5b11dd,
            stage1ReleaseContinueEnabled,
            stage1ReleaseContinueMaxChecks,
            stage1ReleaseContinueGraceChecks,
            stage1ReleaseContinueRegraceOnProgress,
            stage1ReleaseContinueRegraceChecks,
            stage1ReleaseContinuePlateauChecks,
            stage1ReleaseContinueMinDeltaPc5b1120,
            stage1ReleaseContinueMaxPc5510e0,
            stage1ReleaseContinueMaxPc5b1120,
            stage1ReleaseContinueMinPc5b11dd,
            stage1ReleaseContinueMaxPc5b11dd,
            stage1ReleaseContinueTargetDrainEnabled,
            stage1ReleaseContinueTargetDrainChecks,
            stage1ReleaseContinueTargetDrainSticky,
            stage1ReleaseContinueTargetDrainMinPc5510e0,
            stage1ReleaseContinueTargetDrainMaxPc5510e0,
            stage1ReleaseContinueTargetDrainMinPc5b1120,
            stage1ReleaseContinueTargetDrainMaxPc5b1120,
            stage1ReleaseContinueTargetDrainMinPc5b11dd,
            stage1ReleaseContinueTargetDrainMaxPc5b11dd,
            stage1ReleaseContinueTransitionExitEnabled,
            stage1ReleaseContinueTransitionExitMinPc5b1120,
            stage1ReleaseContinueTransitionExitMinPc5b11dd,
            stage1ReleaseContinueTransitionExitMaxPc5b11dd,
            stage1ReleaseContinueTransitionExitRestoreHandoffActive,
            stage1ReleaseContinue1136ReleaseEnabled,
            stage1ReleaseContinue1136ReleaseMinPc5510e0,
            stage1ReleaseContinue1136ReleaseMaxPc5510e0,
            stage1ReleaseContinue1136ReleaseMinPc5b1120,
            stage1ReleaseContinue1136ReleaseMaxPc5b1120,
            stage1ReleaseContinue1136ReleaseMinPc5b11dd,
            stage1ReleaseContinue1136ReleaseMaxPc5b11dd,
            stage1ReleaseContinue1136ReleaseRestoreHandoffActive,
            stage1ReleaseContinue1136ReleaseResetStageSkips,
            stage1ReleaseContinue1136ReleaseReturnRun,
            stage1ReleaseContinue1136ReleaseLockoutReleaseWindow,
          };
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoff =
            true;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
            handoffRoot.twoStageHandoffStage || "";
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffAt =
            handoffRoot.twoStageHandoffAt || 0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5510e0 =
            pc5510e0;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5b1120 =
            pc5b1120;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPc5b11dd =
            pc5b11dd;
          const recordHandoffEvent = event => {
            if (!recentMax) {
              return;
            }
            const sample = {
              at: nowHandoff,
              event,
              pc5510e0,
              pc5b1120,
              pc5b11dd,
              returns: pc56867d0Returns,
              hpetDelta,
              active: !!handoffRoot.twoStageHandoffActive,
              stage: handoffRoot.twoStageHandoffStage || "",
              stage1Skips: Number(handoffRoot.twoStageHandoffStage1Skips || 0),
              stage2Skips: Number(handoffRoot.twoStageHandoffStage2Skips || 0),
              stage2PlateauChecks:
                Number(handoffRoot.twoStageHandoffStage2PlateauChecks || 0),
            };
            const recent = handoffRoot.twoStageHandoffRecent ||
              (handoffRoot.twoStageHandoffRecent = []);
            const prev = recent.length ? recent[recent.length - 1] : null;
            if (prev &&
                prev.event === sample.event &&
                prev.pc5510e0 === sample.pc5510e0 &&
                prev.pc5b1120 === sample.pc5b1120 &&
                prev.pc5b11dd === sample.pc5b11dd) {
              prev.repeat = (prev.repeat || 1) + 1;
              prev.lastAt = nowHandoff;
              handoffRoot.twoStageHandoffLastEvent = prev;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffRecent =
                recent.slice();
              return;
            }
            recent.push(sample);
            while (recent.length > recentMax) {
              recent.shift();
            }
            handoffRoot.twoStageHandoffLastEvent = sample;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffRecent =
              recent.slice();
          };
          const recordStage1CapMilestone = reason => {
            if (!stage1CapRecentMax) {
              return;
            }
            const displayStats = globalThis.__qemuWasm64DisplayStats || {};
            const sample = {
              at: nowHandoff,
              reason,
              pc5510e0,
              pc5b1120,
              pc5b11dd,
              returns: pc56867d0Returns,
              hpetDelta,
              active: !!handoffRoot.twoStageHandoffActive,
              stage: handoffRoot.twoStageHandoffStage || "",
              stage1Skips: Number(handoffRoot.twoStageHandoffStage1Skips || 0),
              stage2Skips: Number(handoffRoot.twoStageHandoffStage2Skips || 0),
              displayUpdates: Number(displayStats.updates || 0),
              displayPuts: Number(displayStats.puts || 0),
            };
            if (!handoffRoot.twoStageHandoffStage1CapFirstExact) {
              handoffRoot.twoStageHandoffStage1CapFirstAt = nowHandoff;
              handoffRoot.twoStageHandoffStage1CapFirstExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              handoffRoot.twoStageHandoffStage1CapFirstReturns =
                pc56867d0Returns;
            }
            const setFirst = (key, condition) => {
              if (condition && !handoffRoot[key]) {
                handoffRoot[key] = sample;
              }
            };
            setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGt1136",
                     pc5b11dd > 1136);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1200",
                     pc5b11dd >= 1200);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1399",
                     pc5b11dd >= 1399);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b11ddGe1662",
                     pc5b11dd >= 1662);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge300k",
                     pc5b1120 >= 300000);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge480k",
                     pc5b1120 >= 480000);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge650k",
                     pc5b1120 >= 650000);
            setFirst("twoStageHandoffPostStage1CapFirstPc5b1120Ge700k",
                     pc5b1120 >= 700000);
            const recent = handoffRoot.twoStageHandoffPostStage1CapRecent ||
              (handoffRoot.twoStageHandoffPostStage1CapRecent = []);
            const prev = recent.length ? recent[recent.length - 1] : null;
            if (prev &&
                prev.reason === sample.reason &&
                prev.pc5510e0 === sample.pc5510e0 &&
                prev.pc5b1120 === sample.pc5b1120 &&
                prev.pc5b11dd === sample.pc5b11dd) {
              prev.repeat = (prev.repeat || 1) + 1;
              prev.lastAt = nowHandoff;
              handoffRoot.twoStageHandoffPostStage1CapLast = prev;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPostStage1CapRecent =
                recent.slice();
              return;
            }
            recent.push(sample);
            while (recent.length > stage1CapRecentMax) {
              recent.shift();
            }
            handoffRoot.twoStageHandoffPostStage1CapLast = sample;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffPostStage1CapRecent =
              recent.slice();
          };
          if (stage1MaxSkips &&
              Number(handoffRoot.twoStageHandoffStage1Skips || 0) >=
              stage1MaxSkips) {
            recordStage1CapMilestone("stage1-cap-boundary");
          }
          if (handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout &&
              pc5b11dd > stage1ReleaseContinue1136ReleaseMaxPc5b11dd) {
            handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout =
              false;
            handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutClearedAt =
              nowHandoff;
            handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutClearedExact =
              { pc5510e0, pc5b1120, pc5b11dd };
          }
          const stage1ReleaseContinue1136ReleaseWindowLocked =
            !!handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout;
          handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseWindowLocked =
            stage1ReleaseContinue1136ReleaseWindowLocked;
          if (stage1ReleaseWindowEnabled &&
              !stage1ReleaseContinue1136ReleaseWindowLocked &&
              stage1MaxSkips &&
              Number(handoffRoot.twoStageHandoffStage1Skips || 0) >=
              stage1MaxSkips &&
              pc5510e0 >= stage1ReleaseWindowMinPc5510e0 &&
              (!stage1ReleaseWindowMaxPc5510e0 ||
               pc5510e0 <= stage1ReleaseWindowMaxPc5510e0) &&
              pc5b1120 >= stage1ReleaseWindowMinPc5b1120 &&
              pc5b1120 <= stage1ReleaseWindowMaxPc5b1120 &&
              pc5b11dd >= stage1ReleaseWindowMinPc5b11dd &&
              pc5b11dd <= stage1ReleaseWindowMaxPc5b11dd) {
            const hold = handoffRoot.twoStageHandoffStage1TargetHold ||
              (handoffRoot.twoStageHandoffStage1TargetHold = {
                checks: 0,
                skipHits: 0,
                runPulses: 0,
                cycles: 0,
                completions: 0,
                guards: 0,
                maxCycleStops: 0,
              });
            hold.releaseWindowHits = (hold.releaseWindowHits || 0) + 1;
            hold.releaseWindowAt = nowHandoff;
            hold.releaseWindowExact = { pc5510e0, pc5b1120, pc5b11dd };
            hold.lastReason = "stage1-release-window";
            hold.config = {
              stage1TargetHoldPc5b1120,
              stage1TargetHoldMaxPc5b11dd,
              stage1TargetHoldSkipBurst,
              stage1TargetHoldRunPulse,
              stage1TargetHoldMaxCycles,
              stage1TargetHoldPlateauProbe,
              stage1TargetHoldPlateauChecks,
              stage1TargetHoldPlateauRelease,
              stage1TargetHoldPlateauReleaseMinPc5b1120,
              stage1TargetHoldPlateauReleaseMaxPc5b1120,
              stage1TargetHoldPlateauReleaseMinPc5b11dd,
              stage1TargetHoldPlateauReleaseMaxPc5b11dd,
              stage1ReleaseWindowEnabled,
              stage1ReleaseWindowMinPc5510e0,
              stage1ReleaseWindowMaxPc5510e0,
              stage1ReleaseWindowMinPc5b1120,
              stage1ReleaseWindowMaxPc5b1120,
              stage1ReleaseWindowMinPc5b11dd,
              stage1ReleaseWindowMaxPc5b11dd,
              stage1ReleasePulseEnabled,
              stage1ReleasePulseChecks,
              stage1ReleasePulseMaxPc5510e0,
              stage1ReleasePulseMaxPc5b1120,
              stage1ReleasePulseMaxPc5b11dd,
              stage1ReleaseContinueEnabled,
              stage1ReleaseContinueMaxChecks,
              stage1ReleaseContinueGraceChecks,
              stage1ReleaseContinueRegraceOnProgress,
              stage1ReleaseContinueRegraceChecks,
              stage1ReleaseContinuePlateauChecks,
              stage1ReleaseContinueMinDeltaPc5b1120,
              stage1ReleaseContinueMaxPc5510e0,
              stage1ReleaseContinueMaxPc5b1120,
              stage1ReleaseContinueMinPc5b11dd,
              stage1ReleaseContinueMaxPc5b11dd,
              stage1ReleaseContinueTargetDrainEnabled,
              stage1ReleaseContinueTargetDrainChecks,
              stage1ReleaseContinueTargetDrainSticky,
              stage1ReleaseContinueTargetDrainMinPc5510e0,
              stage1ReleaseContinueTargetDrainMaxPc5510e0,
              stage1ReleaseContinueTargetDrainMinPc5b1120,
              stage1ReleaseContinueTargetDrainMaxPc5b1120,
              stage1ReleaseContinueTargetDrainMinPc5b11dd,
              stage1ReleaseContinueTargetDrainMaxPc5b11dd,
              stage1ReleaseContinueTransitionExitEnabled,
              stage1ReleaseContinueTransitionExitMinPc5b1120,
              stage1ReleaseContinueTransitionExitMinPc5b11dd,
              stage1ReleaseContinueTransitionExitMaxPc5b11dd,
              stage1ReleaseContinueTransitionExitRestoreHandoffActive,
              stage1ReleaseContinueTransitionExitPostRunEnabled,
              stage1ReleaseContinueTransitionExitPostRunChecks,
              stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0,
              stage1ReleaseContinueTransitionExitPostRunMinPc5b1120,
              stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120,
              stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd,
              stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd,
              stage1ReleaseContinue1136ReleaseEnabled,
              stage1ReleaseContinue1136ReleaseMinPc5510e0,
              stage1ReleaseContinue1136ReleaseMaxPc5510e0,
              stage1ReleaseContinue1136ReleaseMinPc5b1120,
              stage1ReleaseContinue1136ReleaseMaxPc5b1120,
              stage1ReleaseContinue1136ReleaseMinPc5b11dd,
              stage1ReleaseContinue1136ReleaseMaxPc5b11dd,
              stage1ReleaseContinue1136ReleaseRestoreHandoffActive,
              stage1ReleaseContinue1136ReleaseResetStageSkips,
              stage1ReleaseContinue1136ReleaseReturnRun,
              stage1ReleaseContinue1136ReleaseLockoutReleaseWindow,
              stage1ReleaseContinue1136ReleaseDirectFromWindow,
            };
            handoffRoot.twoStageHandoffActive = false;
            handoffRoot.twoStageHandoffStage = "stage1-release-window";
            handoffRoot.twoStageHandoffStage1ReleaseWindowAt = nowHandoff;
            handoffRoot.twoStageHandoffStage1ReleaseWindowExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            const direct1136ReleaseWindow =
              stage1ReleaseContinue1136ReleaseEnabled &&
              pc5510e0 >= stage1ReleaseContinue1136ReleaseMinPc5510e0 &&
              (!stage1ReleaseContinue1136ReleaseMaxPc5510e0 ||
               pc5510e0 <= stage1ReleaseContinue1136ReleaseMaxPc5510e0) &&
              pc5b1120 >= stage1ReleaseContinue1136ReleaseMinPc5b1120 &&
              (!stage1ReleaseContinue1136ReleaseMaxPc5b1120 ||
               pc5b1120 <= stage1ReleaseContinue1136ReleaseMaxPc5b1120) &&
              pc5b11dd >= stage1ReleaseContinue1136ReleaseMinPc5b11dd &&
              (!stage1ReleaseContinue1136ReleaseMaxPc5b11dd ||
               pc5b11dd <= stage1ReleaseContinue1136ReleaseMaxPc5b11dd);
            hold.releaseWindow1136DirectCandidateAt = nowHandoff;
            hold.releaseWindow1136DirectCandidateExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            hold.releaseWindow1136DirectCandidateInWindow =
              direct1136ReleaseWindow;
            hold.releaseWindow1136DirectEnabled =
              stage1ReleaseContinue1136ReleaseDirectFromWindow;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136Direct =
              stage1ReleaseContinue1136ReleaseDirectFromWindow;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectInWindow =
              direct1136ReleaseWindow;
            if (stage1ReleaseContinue1136ReleaseDirectFromWindow &&
                direct1136ReleaseWindow) {
              hold.releaseWindow1136DirectHits =
                Number(hold.releaseWindow1136DirectHits || 0) + 1;
              hold.releaseWindow1136DirectAt = nowHandoff;
              hold.releaseWindow1136DirectExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              handoffRoot.twoStageHandoffActive =
                !!stage1ReleaseContinue1136ReleaseRestoreHandoffActive;
              handoffRoot.twoStageHandoffStage =
                "stage1-release-continue-1136-release";
              handoffRoot.twoStageHandoffAt = nowHandoff;
              handoffRoot.twoStageHandoffExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              handoffRoot.twoStageHandoffStage1ReleaseWindow1136DirectAt =
                nowHandoff;
              handoffRoot.twoStageHandoffStage1ReleaseWindow1136DirectExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              if (stage1ReleaseContinue1136ReleaseResetStageSkips) {
                handoffRoot.twoStageHandoffStage1Skips = 0;
                handoffRoot.twoStageHandoffStage2Skips = 0;
                handoffRoot.twoStageHandoffStage2PlateauChecks = 0;
              }
              if (stage1ReleaseContinue1136ReleaseLockoutReleaseWindow) {
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockout =
                  true;
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutAt =
                  nowHandoff;
                handoffRoot.twoStageHandoffStage1ReleaseContinue1136ReleaseLockoutExact =
                  { pc5510e0, pc5b1120, pc5b11dd };
              }
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
                handoffRoot.twoStageHandoffStage;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b11dd =
                pc5b11dd;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseInWindow =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136ReleaseHit =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectHit =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
                "stage1-release-window-1136-direct-release";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
                hpetDelta;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
                pc5b11dd;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
                (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
                nowHandoff;
              recordHandoffEvent("stage1-release-window-1136-direct-release");
              recordStage1CapMilestone("stage1-release-window-1136-direct-release");
              if (stage1ReleaseContinue1136ReleaseReturnRun) {
                return 0;
              }
            } else {
              hold.releaseWindow1136DirectBlocked =
                Number(hold.releaseWindow1136DirectBlocked || 0) + 1;
              hold.releaseWindow1136DirectBlockedReason =
                !stage1ReleaseContinue1136ReleaseDirectFromWindow
                  ? "disabled"
                  : "window";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow1136DirectBlockedReason =
                hold.releaseWindow1136DirectBlockedReason;
            }
            if (stage1ReleasePulseEnabled && stage1ReleasePulseChecks > 0) {
              const pulse =
                handoffRoot.twoStageHandoffStage1ReleasePulse ||
                (handoffRoot.twoStageHandoffStage1ReleasePulse = {});
              pulse.active = true;
              pulse.checks = stage1ReleasePulseChecks;
              pulse.used = 0;
              pulse.armedAt = nowHandoff;
              pulse.armedExact = { pc5510e0, pc5b1120, pc5b11dd };
              pulse.maxPc5510e0 = stage1ReleasePulseMaxPc5510e0;
              pulse.maxPc5b1120 = stage1ReleasePulseMaxPc5b1120;
              pulse.maxPc5b11dd = stage1ReleasePulseMaxPc5b11dd;
              pulse.arms = Number(pulse.arms || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseArmed =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulseChecks =
                stage1ReleasePulseChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleasePulsePc5b11dd =
                pc5b11dd;
            }
            if (stage1ReleaseContinueEnabled &&
                stage1ReleaseContinueMaxChecks > 0) {
              const cont =
                handoffRoot.twoStageHandoffStage1ReleaseContinue ||
                (handoffRoot.twoStageHandoffStage1ReleaseContinue = {});
              cont.active = true;
              cont.maxChecks = stage1ReleaseContinueMaxChecks;
              cont.graceChecks = stage1ReleaseContinueGraceChecks;
              cont.graceUntil = stage1ReleaseContinueGraceChecks;
              cont.regraceOnProgress =
                stage1ReleaseContinueRegraceOnProgress;
              cont.regraceChecks = stage1ReleaseContinueRegraceChecks;
              cont.plateauChecks = stage1ReleaseContinuePlateauChecks;
              cont.minDeltaPc5b1120 =
                stage1ReleaseContinueMinDeltaPc5b1120;
              cont.used = 0;
              cont.plateau = 0;
              cont.lastPc5b1120 = pc5b1120;
              cont.maxSeenPc5b1120 = pc5b1120;
              cont.armedAt = nowHandoff;
              cont.armedExact = { pc5510e0, pc5b1120, pc5b11dd };
              cont.maxPc5510e0 = stage1ReleaseContinueMaxPc5510e0;
              cont.maxPc5b1120 = stage1ReleaseContinueMaxPc5b1120;
              cont.minPc5b11dd = stage1ReleaseContinueMinPc5b11dd;
              cont.maxPc5b11dd = stage1ReleaseContinueMaxPc5b11dd;
              cont.targetDrain =
                stage1ReleaseContinueTargetDrainEnabled;
              cont.targetDrainChecks =
                stage1ReleaseContinueTargetDrainChecks;
              cont.targetDrainSticky =
                stage1ReleaseContinueTargetDrainSticky;
              cont.targetDrainUntil = 0;
              cont.targetDrainLatched = false;
              cont.targetDrainMinPc5510e0 =
                stage1ReleaseContinueTargetDrainMinPc5510e0;
              cont.targetDrainMaxPc5510e0 =
                stage1ReleaseContinueTargetDrainMaxPc5510e0;
              cont.targetDrainMinPc5b1120 =
                stage1ReleaseContinueTargetDrainMinPc5b1120;
              cont.targetDrainMaxPc5b1120 =
                stage1ReleaseContinueTargetDrainMaxPc5b1120;
              cont.targetDrainMinPc5b11dd =
                stage1ReleaseContinueTargetDrainMinPc5b11dd;
              cont.targetDrainMaxPc5b11dd =
                stage1ReleaseContinueTargetDrainMaxPc5b11dd;
              cont.transitionExit =
                stage1ReleaseContinueTransitionExitEnabled;
              cont.transitionExitMinPc5b1120 =
                stage1ReleaseContinueTransitionExitMinPc5b1120;
              cont.transitionExitMinPc5b11dd =
                stage1ReleaseContinueTransitionExitMinPc5b11dd;
              cont.transitionExitMaxPc5b11dd =
                stage1ReleaseContinueTransitionExitMaxPc5b11dd;
              cont.transitionExitRestoreHandoffActive =
                stage1ReleaseContinueTransitionExitRestoreHandoffActive;
              cont.transitionExitPostRun =
                stage1ReleaseContinueTransitionExitPostRunEnabled;
              cont.transitionExitPostRunChecks =
                stage1ReleaseContinueTransitionExitPostRunChecks;
              cont.transitionExitPostRunMaxPc5510e0 =
                stage1ReleaseContinueTransitionExitPostRunMaxPc5510e0;
              cont.transitionExitPostRunMinPc5b1120 =
                stage1ReleaseContinueTransitionExitPostRunMinPc5b1120;
              cont.transitionExitPostRunMaxPc5b1120 =
                stage1ReleaseContinueTransitionExitPostRunMaxPc5b1120;
              cont.transitionExitPostRunMinPc5b11dd =
                stage1ReleaseContinueTransitionExitPostRunMinPc5b11dd;
              cont.transitionExitPostRunMaxPc5b11dd =
                stage1ReleaseContinueTransitionExitPostRunMaxPc5b11dd;
              cont.release1136 =
                stage1ReleaseContinue1136ReleaseEnabled;
              cont.release1136MinPc5510e0 =
                stage1ReleaseContinue1136ReleaseMinPc5510e0;
              cont.release1136MaxPc5510e0 =
                stage1ReleaseContinue1136ReleaseMaxPc5510e0;
              cont.release1136MinPc5b1120 =
                stage1ReleaseContinue1136ReleaseMinPc5b1120;
              cont.release1136MaxPc5b1120 =
                stage1ReleaseContinue1136ReleaseMaxPc5b1120;
              cont.release1136MinPc5b11dd =
                stage1ReleaseContinue1136ReleaseMinPc5b11dd;
              cont.release1136MaxPc5b11dd =
                stage1ReleaseContinue1136ReleaseMaxPc5b11dd;
              cont.release1136RestoreHandoffActive =
                stage1ReleaseContinue1136ReleaseRestoreHandoffActive;
              cont.release1136ResetStageSkips =
                stage1ReleaseContinue1136ReleaseResetStageSkips;
              cont.release1136ReturnRun =
                stage1ReleaseContinue1136ReleaseReturnRun;
              cont.release1136LockoutReleaseWindow =
                stage1ReleaseContinue1136ReleaseLockoutReleaseWindow;
              cont.arms = Number(cont.arms || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueArmed =
                true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueMaxChecks =
                stage1ReleaseContinueMaxChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceChecks =
                stage1ReleaseContinueGraceChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueGraceUntil =
                stage1ReleaseContinueGraceChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueRegraceChecks =
                stage1ReleaseContinueRegraceChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrain =
                stage1ReleaseContinueTargetDrainEnabled;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainChecks =
                stage1ReleaseContinueTargetDrainChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTargetDrainSticky =
                stage1ReleaseContinueTargetDrainSticky;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExit =
                stage1ReleaseContinueTransitionExitEnabled;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitPostRun =
                stage1ReleaseContinueTransitionExitPostRunEnabled;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinueTransitionExitPostRunChecks =
                stage1ReleaseContinueTransitionExitPostRunChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinue1136Release =
                stage1ReleaseContinue1136ReleaseEnabled;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePlateauChecks =
                stage1ReleaseContinuePlateauChecks;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseContinuePc5b11dd =
                pc5b11dd;
            }
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
              handoffRoot.twoStageHandoffStage;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindow =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1ReleaseWindowPc5b11dd =
              pc5b11dd;
            recordHandoffEvent("stage1-release-window");
            recordStage1CapMilestone("stage1-release-window");
            return 0;
          }
          if (stage1TargetHoldEnabled &&
              stage1MaxSkips &&
              Number(handoffRoot.twoStageHandoffStage1Skips || 0) >=
              stage1MaxSkips &&
              pc5b11dd >= stage1MinPc5b11dd &&
              pc5b11dd <= stage1TargetHoldMaxPc5b11dd &&
              stage1TargetHoldPc5b1120 > 0) {
            const hold = handoffRoot.twoStageHandoffStage1TargetHold ||
              (handoffRoot.twoStageHandoffStage1TargetHold = {
                checks: 0,
                skipHits: 0,
                runPulses: 0,
                cycles: 0,
                completions: 0,
                guards: 0,
                maxCycleStops: 0,
              });
            hold.checks++;
            hold.lastAt = nowHandoff;
            hold.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
            hold.lastReturns = pc56867d0Returns;
            hold.config = {
              stage1TargetHoldPc5b1120,
              stage1TargetHoldMaxPc5b11dd,
              stage1TargetHoldSkipBurst,
              stage1TargetHoldRunPulse,
              stage1TargetHoldMaxCycles,
              stage1TargetHoldPlateauProbe,
              stage1TargetHoldPlateauChecks,
              stage1TargetHoldPlateauRelease,
              stage1TargetHoldPlateauReleaseMinPc5b1120,
              stage1TargetHoldPlateauReleaseMaxPc5b1120,
              stage1TargetHoldPlateauReleaseMinPc5b11dd,
              stage1TargetHoldPlateauReleaseMaxPc5b11dd,
              stage1ReleaseWindowEnabled,
              stage1ReleaseWindowMinPc5b1120,
              stage1ReleaseWindowMaxPc5b1120,
              stage1ReleaseWindowMinPc5b11dd,
              stage1ReleaseWindowMaxPc5b11dd,
            };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHold =
              true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldTargetPc5b1120 =
              stage1TargetHoldPc5b1120;
            if (stage1TargetHoldPlateauProbe) {
              const plateau = hold.plateau || (hold.plateau = {
                checks: 0,
                stableChecks: 0,
                hits: 0,
                overThresholdChecks: 0,
              });
              const progressKey = `${pc5b1120}/${pc5b11dd}`;
              const compactSelectedPc = name => {
                const selected = handoffStats.selectedPcLoopStats || {};
                const byPc = selected.byPc || {};
                const item = byPc[name];
                if (!item) {
                  return null;
                }
                return {
                  returns: Number(item.returns || 0),
                  iterations: Number(item.iterations || 0),
                  lastRoute: Number(item.lastRoute || 0),
                  lastLoops: Number(item.lastLoops || 0),
                  firstExact: item.firstExact || null,
                  lastExact: item.lastExact || null,
                  lastAt: Number(item.lastAt || 0),
                  lastTb: item.lastTb ? {
                    tbPtr: item.lastTb.tbPtr || "",
                    counter: Number(item.lastTb.counter || 0),
                    helperAccessClass: item.lastTb.helperAccessClass || "",
                    importCounts: item.lastTb.importCounts || null,
                    trace: item.lastTb.trace || null,
                  } : null,
                };
              };
              const selectedSnapshot = () => {
                const out = {};
                for (const name of [
                  "pc5510e0", "pc5b1120", "pc5b11ba", "pc5b11cf",
                  "pc5b11dd", "pc5b1210", "pc5b1265", "pc30dd19c0",
                  "pc56867d0"
                ]) {
                  out[name] = compactSelectedPc(name);
                }
                return out;
              };
              plateau.checks++;
              if (plateau.lastProgressKey === progressKey) {
                plateau.stableChecks = Number(plateau.stableChecks || 0) + 1;
              } else {
                plateau.lastProgressKey = progressKey;
                plateau.stableChecks = 1;
                plateau.stableStartAt = nowHandoff;
                plateau.stableStartExact = { pc5510e0, pc5b1120, pc5b11dd };
                plateau.stableStartReturns = pc56867d0Returns;
              }
              plateau.lastAt = nowHandoff;
              plateau.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
              plateau.lastReturns = pc56867d0Returns;
              plateau.threshold = stage1TargetHoldPlateauChecks;
              if (Number(plateau.stableChecks || 0) >=
                  stage1TargetHoldPlateauChecks) {
                const displayStats = globalThis.__qemuWasm64DisplayStats || {};
                plateau.overThresholdChecks =
                  Number(plateau.overThresholdChecks || 0) + 1;
                if (!plateau.firstHitAt) {
                  plateau.hits++;
                  plateau.firstHitAt = nowHandoff;
                  plateau.firstHitExact = { pc5510e0, pc5b1120, pc5b11dd };
                  plateau.firstHitReturns = pc56867d0Returns;
                  plateau.firstHitSelected = selectedSnapshot();
                }
                plateau.lastHitAt = nowHandoff;
                plateau.lastHitExact = { pc5510e0, pc5b1120, pc5b11dd };
                plateau.lastHitReturns = pc56867d0Returns;
                plateau.lastHitSelected = selectedSnapshot();
                plateau.display = {
                  updates: Number(displayStats.updates || 0),
                  puts: Number(displayStats.puts || 0),
                };
                plateau.tcg = {
                  entries: Number(handoffStats.entries || 0),
                  schedules: Number(handoffStats.schedules || 0),
                  guestTimerProgress:
                    Number(handoffStats.guestTimerProgress || 0),
                  hpetDelta,
                };
                handoffRoot.twoStageHandoffStage1TargetHoldPlateau = plateau;
                handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateau =
                  true;
                handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauStableChecks =
                  Number(plateau.stableChecks || 0);
                handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5510e0 =
                  pc5510e0;
                handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5b1120 =
                  pc5b1120;
                handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauPc5b11dd =
                  pc5b11dd;
                recordHandoffEvent("stage1-target-hold-plateau");
                recordStage1CapMilestone("stage1-target-hold-plateau");
                if (stage1TargetHoldPlateauRelease &&
                    !plateau.releaseFired &&
                    pc5b1120 >= stage1TargetHoldPlateauReleaseMinPc5b1120 &&
                    pc5b1120 <= stage1TargetHoldPlateauReleaseMaxPc5b1120 &&
                    pc5b11dd >= stage1TargetHoldPlateauReleaseMinPc5b11dd &&
                    pc5b11dd <= stage1TargetHoldPlateauReleaseMaxPc5b11dd) {
                  plateau.releaseFired = true;
                  plateau.releaseAt = nowHandoff;
                  plateau.releaseExact = { pc5510e0, pc5b1120, pc5b11dd };
                  handoffRoot.twoStageHandoffActive = false;
                  handoffRoot.twoStageHandoffStage =
                    "stage1-target-hold-plateau-release";
                  handoffRoot.twoStageHandoffStage1TargetHoldPlateauReleaseAt =
                    nowHandoff;
                  handoffRoot.twoStageHandoffStage1TargetHoldPlateauReleaseExact =
                    { pc5510e0, pc5b1120, pc5b11dd };
                  handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
                    handoffRoot.twoStageHandoffStage;
                  handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldPlateauRelease =
                    true;
                  recordHandoffEvent("stage1-target-hold-plateau-release");
                  recordStage1CapMilestone("stage1-target-hold-plateau-release");
                  return 0;
                }
              }
            }
            if (pc5b1120 >= stage1TargetHoldPc5b1120) {
              hold.completions++;
              hold.completedAt = nowHandoff;
              hold.completedExact = { pc5510e0, pc5b1120, pc5b11dd };
              handoffRoot.twoStageHandoffActive = false;
              handoffRoot.twoStageHandoffStage = "stage1-target-hold-complete";
              handoffRoot.twoStageHandoffStage1TargetHoldCompletedAt = nowHandoff;
              handoffRoot.twoStageHandoffStage1TargetHoldCompletedExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
                handoffRoot.twoStageHandoffStage;
              recordHandoffEvent("stage1-target-hold-complete");
              recordStage1CapMilestone("stage1-target-hold-complete");
              return 0;
            }
            if (stage1TargetHoldMaxCycles > 0 &&
                Number(hold.cycles || 0) >= stage1TargetHoldMaxCycles) {
              hold.maxCycleStops++;
              hold.lastReason = "stage1-target-hold-max-cycles";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
                "stage1-target-hold-max-cycles";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
                hpetDelta;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
                pc5b11dd;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
                (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
                nowHandoff;
              recordHandoffEvent("stage1-target-hold-max-cycles");
              recordStage1CapMilestone("stage1-target-hold-max-cycles");
              return 0;
            }
            if (Number(hold.runRemaining || 0) > 0) {
              hold.runRemaining = Number(hold.runRemaining || 0) - 1;
              hold.runPulses++;
              hold.lastReason = "stage1-target-hold-run-pulse";
              recordHandoffEvent("stage1-target-hold-run-pulse");
              recordStage1CapMilestone("stage1-target-hold-run-pulse");
              return 0;
            }
            if (stage1TargetHoldSkipBurst > 0 &&
                Number(hold.skipUsed || 0) < stage1TargetHoldSkipBurst) {
              hold.skipUsed = Number(hold.skipUsed || 0) + 1;
              hold.skipHits++;
              hold.lastReason = "stage1-target-hold-skip";
              handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true;
              handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
              handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
              handoffStats.postInputHpetDeltaNoGuestTimerSkipReason =
                "stage1-target-hold";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd =
                pc5b11dd;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks =
                (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipStage1TargetHoldSkipUsed =
                hold.skipUsed;
              recordHandoffEvent("stage1-target-hold-skip");
              recordStage1CapMilestone("stage1-target-hold-skip");
              return 1;
            }
            hold.skipUsed = 0;
            hold.cycles = Number(hold.cycles || 0) + 1;
            hold.runRemaining = Math.max(0, stage1TargetHoldRunPulse - 1);
            hold.runPulses++;
            hold.lastReason = "stage1-target-hold-run-pulse";
            recordHandoffEvent("stage1-target-hold-run-pulse");
            recordStage1CapMilestone("stage1-target-hold-run-pulse");
            return 0;
          } else if (stage1TargetHoldEnabled &&
                     stage1MaxSkips &&
                     Number(handoffRoot.twoStageHandoffStage1Skips || 0) >=
                     stage1MaxSkips &&
                     pc5b11dd > stage1TargetHoldMaxPc5b11dd) {
            const hold = handoffRoot.twoStageHandoffStage1TargetHold ||
              (handoffRoot.twoStageHandoffStage1TargetHold = {});
            hold.guards = (hold.guards || 0) + 1;
            hold.guardAt = nowHandoff;
            hold.guardExact = { pc5510e0, pc5b1120, pc5b11dd };
            hold.lastReason = "stage1-target-hold-guard";
            recordHandoffEvent("stage1-target-hold-guard");
            recordStage1CapMilestone("stage1-target-hold-guard");
          }
          let handoffDecayed = false;
          if (stage2AdaptiveDecay && pc5b11dd >= stage2DecayMinPc5b11dd) {
            const lastExact = handoffRoot.twoStageHandoffStage2LastExact || {};
            const lastPc5b11dd = Number(lastExact.pc5b11dd || 0);
            const lastPc5b1120 = Number(lastExact.pc5b1120 || 0);
            const hasLast = !!handoffRoot.twoStageHandoffStage2LastExact;
            const progressed =
              !hasLast ||
              pc5b11dd > lastPc5b11dd ||
              pc5b1120 > lastPc5b1120;
            if (progressed) {
              handoffRoot.twoStageHandoffStage2PlateauChecks = 0;
              handoffRoot.twoStageHandoffStage2ProgressHits =
                (handoffRoot.twoStageHandoffStage2ProgressHits || 0) + 1;
              recordHandoffEvent("stage2-progress");
              recordStage1CapMilestone("stage2-progress");
            } else {
              handoffRoot.twoStageHandoffStage2PlateauChecks =
                (handoffRoot.twoStageHandoffStage2PlateauChecks || 0) + 1;
            }
            handoffRoot.twoStageHandoffStage2LastExact =
              { pc5510e0, pc5b1120, pc5b11dd };
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2PlateauChecks =
              handoffRoot.twoStageHandoffStage2PlateauChecks || 0;
            if (handoffRoot.twoStageHandoffStage2PlateauChecks >=
                stage2PlateauChecks) {
              handoffRoot.twoStageHandoffActive = false;
              handoffRoot.twoStageHandoffStage = "stage2-adaptive-decay";
              handoffRoot.twoStageHandoffAdaptiveDecayAt = nowHandoff;
              handoffRoot.twoStageHandoffAdaptiveDecayExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              handoffRoot.twoStageHandoffAdaptiveDecayReason =
                "two-stage-handoff-stage2-adaptive-decay";
              handoffRoot.twoStageHandoffBoundaryLastReason =
                "two-stage-handoff-stage2-adaptive-decay";
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage =
                handoffRoot.twoStageHandoffStage;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2Decayed =
                true;
              recordHandoffEvent("stage2-adaptive-decay");
              recordStage1CapMilestone("stage2-adaptive-decay");
              handoffDecayed = true;
            }
          }
          if (!handoffDecayed &&
              pc5b11dd >= stage1MinPc5b11dd &&
              pc5b11dd < stage1StopPc5b11dd &&
              (!stage1StopPc5b1120 || pc5b1120 < stage1StopPc5b1120) &&
              (!stage1MaxSkips ||
               Number(handoffRoot.twoStageHandoffStage1Skips || 0) <
               stage1MaxSkips)) {
            handoffRoot.twoStageHandoffStage1Skips =
              (handoffRoot.twoStageHandoffStage1Skips || 0) + 1;
            handoffRoot.twoStageHandoffBoundaryLastReason =
              "two-stage-handoff-stage1-skip";
            if (handoffRoot.twoStageHandoffStage1Skips === 1) {
              recordHandoffEvent("stage1-first-skip");
            } else if (stage1MaxSkips &&
                       handoffRoot.twoStageHandoffStage1Skips ===
                       stage1MaxSkips) {
              recordHandoffEvent("stage1-skip-cap-reached");
              recordStage1CapMilestone("stage1-skip-cap-reached");
            }
            handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipReason =
              "two-stage-handoff-stage1";
            handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks =
              (handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipAt = nowHandoff;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage1Skips =
              handoffRoot.twoStageHandoffStage1Skips || 0;
            return 1;
          }
          if (!handoffDecayed &&
              stage2MaxSkips &&
              pc5b11dd >= stage1StopPc5b11dd &&
              pc5b11dd <= stage2MaxPc5b11dd &&
              Number(handoffRoot.twoStageHandoffStage2Skips || 0) <
              stage2MaxSkips) {
            handoffRoot.twoStageHandoffStage2Skips =
              (handoffRoot.twoStageHandoffStage2Skips || 0) + 1;
            handoffRoot.twoStageHandoffBoundaryLastReason =
              "two-stage-handoff-stage2-skip";
            if (handoffRoot.twoStageHandoffStage2Skips === 1) {
              recordHandoffEvent("stage2-first-skip");
            } else if (stage2MaxSkips &&
                       handoffRoot.twoStageHandoffStage2Skips ===
                       stage2MaxSkips) {
              recordHandoffEvent("stage2-skip-cap-reached");
            }
            handoffStats.postInputHpetDeltaNoGuestTimerSkipActive = true;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipReason =
              "two-stage-handoff-stage2";
            handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks =
              (handoffStats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
            handoffStats.postInputHpetDeltaNoGuestTimerSkipAt = nowHandoff;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipActive = true;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 =
              pc5510e0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 =
              pc5b1120;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd =
              pc5b11dd;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks =
              (handoffStats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipAt = nowHandoff;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage1Skips =
              handoffRoot.twoStageHandoffStage1Skips || 0;
            handoffStats.postInputStateBoundaryNoGuestTimerSkipTwoStageHandoffStage2Skips =
              handoffRoot.twoStageHandoffStage2Skips || 0;
            return 1;
          }
          if (!handoffDecayed) {
            let stopReason = "";
            if (pc5b11dd < stage1MinPc5b11dd) {
              stopReason = "two-stage-handoff-await-stage1";
            } else if (pc5b11dd < stage1StopPc5b11dd &&
                       stage1MaxSkips &&
                       Number(handoffRoot.twoStageHandoffStage1Skips || 0) >=
                       stage1MaxSkips) {
              stopReason = "two-stage-handoff-stage1-skip-cap";
            } else if (stage1StopPc5b1120 &&
                       pc5b1120 >= stage1StopPc5b1120) {
              stopReason = "two-stage-handoff-stage1-pc5b1120-stop";
            } else if (stage2MaxSkips &&
                       pc5b11dd >= stage1StopPc5b11dd &&
                       pc5b11dd <= stage2MaxPc5b11dd &&
                       Number(handoffRoot.twoStageHandoffStage2Skips || 0) >=
                       stage2MaxSkips) {
              stopReason = "two-stage-handoff-stage2-skip-cap";
            } else if (pc5b11dd >= stage1StopPc5b11dd &&
                       pc5b11dd <= stage2MaxPc5b11dd) {
              stopReason = "two-stage-handoff-stage2-stop";
            } else if (pc5b11dd > stage2MaxPc5b11dd) {
              stopReason = "two-stage-handoff-stage2-guard";
            }
            if (stopReason) {
              handoffRoot.twoStageHandoffBoundaryStops =
                (handoffRoot.twoStageHandoffBoundaryStops || 0) + 1;
              handoffRoot.twoStageHandoffBoundaryLastReason = stopReason;
              handoffRoot.twoStageHandoffBoundaryStopExact =
                { pc5510e0, pc5b1120, pc5b11dd };
              recordHandoffEvent(stopReason);
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaiting = true;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
                stopReason;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitDelta =
                hpetDelta;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 =
                pc5510e0;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 =
                pc5b1120;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd =
                pc5b11dd;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits =
                (handoffStats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
              handoffStats.postInputStateBoundaryNoGuestTimerSkipWaitAt =
                nowHandoff;
              return 0;
            }
          }
        }
      }
      const pc5b11ddWindowBypassMinExactEnabled = isOn(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_BYPASS_MIN_EXACT);
      const bypassWindowMinRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN ||
        1000);
      const bypassWindowMaxRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX ||
        1200);
      const bypassWindowMin =
        Number.isFinite(bypassWindowMinRaw) && bypassWindowMinRaw >= 0
          ? bypassWindowMinRaw
          : 1000;
      const bypassWindowMax =
        Number.isFinite(bypassWindowMaxRaw) && bypassWindowMaxRaw >= bypassWindowMin
          ? bypassWindowMaxRaw
          : 1200;
      const pc5b11ddWindowBypassMinExact =
        pc5b11ddWindowBypassMinExactEnabled &&
        pc5b11dd >= bypassWindowMin &&
        pc5b11dd <= bypassWindowMax;
      const pc56867d0PrewindowRiskEnabled = isOn(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_RISK);
      const pc56867d0PrewindowRiskMinReturns = (() => {
        const raw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MIN_RETURNS ||
          1024);
        return Number.isFinite(raw) && raw >= 0 ? raw : 1024;
      })();
      const pc56867d0PrewindowRiskMaxPc5b1120 = (() => {
        const raw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC56867D0_PREWINDOW_MAX_PC5B1120 ||
          120000);
        return Number.isFinite(raw) && raw >= 0 ? raw : 120000;
      })();
      pc56867d0PrewindowRisk =
        pc56867d0PrewindowRiskEnabled &&
        pc56867d0Returns >= pc56867d0PrewindowRiskMinReturns &&
        pc5b11dd < bypassWindowMin &&
        pc5b1120 <= pc56867d0PrewindowRiskMaxPc5b1120;
      if (pc56867d0PrewindowRisk) {
        const stats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRisk =
          true;
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskAt =
          Date.now();
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskReturns =
          pc56867d0Returns;
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskMinReturns =
          pc56867d0PrewindowRiskMinReturns;
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskMaxPc5b1120 =
          pc56867d0PrewindowRiskMaxPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipPc56867d0PrewindowRiskHpetDelta =
          hpetDelta;
      }
      if (pc5b11ddWindowBypassMinExact) {
        const stats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassMinExact =
          true;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassMinExactAt =
          Date.now();
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin =
          bypassWindowMin;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax =
          bypassWindowMax;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5510e0 =
          pc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5b1120 =
          pc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassPc5b11dd =
          pc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDelta =
          pc5b11ddWindowBypassHpetDelta;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDeltaValue =
          hpetDelta;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowBypassHpetDeltaThreshold =
          threshold;
      }
      const earlyPc5b11ddWindowHoldIdleRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_HOLD_IDLE_MS ||
        0);
      const earlyPc5b11ddWindowHoldIdleMs =
        Number.isFinite(earlyPc5b11ddWindowHoldIdleRaw) &&
        earlyPc5b11ddWindowHoldIdleRaw > 0
          ? Math.min(earlyPc5b11ddWindowHoldIdleRaw, 60000)
          : 0;
      const deferPc5b11ddWindowUntilMinExact = isOn(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_DEFER_UNTIL_MIN_EXACT);
      const tailTransitionIdleRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_TAIL_TRANSITION_IDLE_MS ||
        0);
      const tailTransitionIdleMs =
        Number.isFinite(tailTransitionIdleRaw) && tailTransitionIdleRaw > 0
          ? Math.min(tailTransitionIdleRaw, 60000)
          : 0;
      const tailTransitionWindowMode = tailTransitionIdleMs > 0;
      let tailTransitionReady = false;
      if (earlyPc5b11ddWindowHoldIdleMs > 0) {
        let hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold;
        if (!hold || hold.until !== until) {
          hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold = {
            until,
            active: false,
            released: false,
          };
        }
        const windowMinRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN ||
          1000);
        const windowMaxRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX ||
          1200);
        const windowMin =
          Number.isFinite(windowMinRaw) && windowMinRaw >= 0
            ? windowMinRaw
            : 1000;
        const windowMax =
          Number.isFinite(windowMaxRaw) && windowMaxRaw >= windowMin
            ? windowMaxRaw
            : 1200;
        const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax;
        if (tailTransitionWindowMode) {
          const tcg = globalThis.__qemuWasm64TcgStats || {};
          const selected = tcg.selectedPcLoopStats || {};
          const state = wasmTb.postdiffStateContract || {};
          const selectedLastAt = Number(selected.lastAt || 0);
          const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
          const tailLastAt = Math.max(selectedLastAt, stateLastAt);
          const now = Date.now();
          const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          if (inWindow && !hold.active && !hold.released &&
              !hold.deferred) {
            hold.deferred = true;
            hold.tailTransitionMode = true;
            hold.early = true;
            hold.deferredAt = now;
            hold.deferredTailLastAt = tailLastAt;
            hold.deferredSelectedLastAt = selectedLastAt;
            hold.deferredStateLastAt = stateLastAt;
            hold.deferredPc5510e0 = pc5510e0;
            hold.deferredPc5b1120 = pc5b1120;
            hold.deferredPc5b11dd = pc5b11dd;
          }
          if (hold.deferred && hold.tailTransitionMode &&
              !hold.active && !hold.released) {
            if (tailLastAt > 0 &&
                tailLastAt > Number(hold.deferredTailLastAt || 0)) {
              hold.tailTransitionResumed = true;
              hold.tailTransitionResumeTailLastAt = tailLastAt;
              hold.tailTransitionResumeSelectedLastAt = selectedLastAt;
              hold.tailTransitionResumeStateLastAt = stateLastAt;
              hold.tailTransitionResumeAt = now;
            }
            if (hold.tailTransitionResumed &&
                tailLastAt > 0 && tailIdleMs >= tailTransitionIdleMs) {
              tailTransitionReady = true;
              hold.tailTransitionReady = true;
              hold.tailTransitionReadyAt = now;
              hold.tailTransitionReadyTailIdleMs = tailIdleMs;
              hold.tailTransitionReadyPc5510e0 = pc5510e0;
              hold.tailTransitionReadyPc5b1120 = pc5b1120;
              hold.tailTransitionReadyPc5b11dd = pc5b11dd;
            }
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionMode =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionIdleMs =
              tailTransitionIdleMs;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt =
              hold.deferredAt || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 =
              hold.deferredPc5510e0 || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 =
              hold.deferredPc5b1120 || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd =
              hold.deferredPc5b11dd || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionResumed =
              !!hold.tailTransitionResumed;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionResumeTailLastAt =
              hold.tailTransitionResumeTailLastAt || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReady =
              !!tailTransitionReady;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyAt =
              hold.tailTransitionReadyAt || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5510e0 =
              hold.tailTransitionReadyPc5510e0 || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5b1120 =
              hold.tailTransitionReadyPc5b1120 || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowTailTransitionReadyPc5b11dd =
              hold.tailTransitionReadyPc5b11dd || 0;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
            stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
            stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
              selectedLastAt;
            stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
              stateLastAt;
          }
        }
        if (!tailTransitionWindowMode &&
            deferPc5b11ddWindowUntilMinExact && inWindow &&
            !hold.active && !hold.released && !hold.deferred) {
          hold.deferred = true;
          hold.early = true;
          hold.deferredAt = Date.now();
          hold.deferredPc5510e0 = pc5510e0;
          hold.deferredPc5b1120 = pc5b1120;
          hold.deferredPc5b11dd = pc5b11dd;
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt =
            hold.deferredAt;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 =
            pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 =
            pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd =
            pc5b11dd;
        }
        if (deferPc5b11ddWindowUntilMinExact &&
            hold.deferred && !hold.active && !hold.released) {
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferred =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt =
            hold.deferredAt || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 =
            hold.deferredPc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 =
            hold.deferredPc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd =
            hold.deferredPc5b11dd || 0;
        } else if (!tailTransitionWindowMode &&
                   (inWindow || hold.active || hold.released)) {
          const tcg = globalThis.__qemuWasm64TcgStats || {};
          const selected = tcg.selectedPcLoopStats || {};
          const state = wasmTb.postdiffStateContract || {};
          const selectedLastAt = Number(selected.lastAt || 0);
          const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
          const tailLastAt = Math.max(selectedLastAt, stateLastAt);
          const now = Date.now();
          const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          if (!hold.active && !hold.released && inWindow) {
            hold.active = true;
            hold.early = true;
            hold.at = now;
            hold.tailLastAt = tailLastAt;
            hold.selectedLastAt = selectedLastAt;
            hold.stateLastAt = stateLastAt;
            hold.pc5510e0 = pc5510e0;
            hold.pc5b1120 = pc5b1120;
            hold.pc5b11dd = pc5b11dd;
          }
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen =
            !!(hold.active || hold.released);
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly =
            !!hold.early;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldIdleMs =
            earlyPc5b11ddWindowHoldIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin =
            windowMin;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax =
            windowMax;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldAt =
            hold.at || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5510e0 =
            hold.pc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b1120 =
            hold.pc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b11dd =
            hold.pc5b11dd || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          if (hold.released) {
            stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "pc5b11dd-window-released-early";
            stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
            return 0;
          }
          if (tailLastAt > 0 &&
              tailIdleMs >= earlyPc5b11ddWindowHoldIdleMs) {
            hold.active = false;
            hold.released = true;
            hold.releasedAt = now;
            hold.releasedTailIdleMs = tailIdleMs;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleased =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasedAt =
              now;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5510e0 =
              pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b1120 =
              pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b11dd =
              pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "pc5b11dd-window-release-early";
            stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
            return 0;
          }
          stats.postInputHpetDeltaNoGuestTimerSkipActive = true;
          stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
          stats.postInputHpetDeltaNoGuestTimerSkipReason =
            "state-boundary-pc5b11dd-window-hold-early";
          stats.postInputHpetDeltaNoGuestTimerSkipChecks =
            (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputHpetDeltaNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipActive = true;
          stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipChecks =
            (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips =
            (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips ||
             0) + 1;
          return 1;
        }
      }
      if (!tailTransitionReady && !pc5b11ddWindowBypassMinExact &&
          !pc56867d0PrewindowRisk &&
          (pc5510e0 < minPc5510e0 || pc5b1120 < minPc5b1120)) {
        const stats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "min-exact";
        stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipMinPc5510e0 = minPc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipMinPc5b1120 = minPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipMaxPc5b11dd = maxPc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipWaits =
          (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = Date.now();
        return 0;
      }
      if (maxPc5b11dd >= 0 && pc5b11dd > maxPc5b11dd) {
        const stats = globalThis.__qemuWasm64TcgStats ||
          (globalThis.__qemuWasm64TcgStats = {});
        stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "pc5b11dd-max";
        stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipMinPc5510e0 = minPc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipMinPc5b1120 = minPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipMaxPc5b11dd = maxPc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddMaxWaits =
          (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddMaxWaits || 0) + 1;
        stats.postInputStateBoundaryNoGuestTimerSkipWaits =
          (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
        stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = Date.now();
        return 0;
      }
      const pc5b11ddWindowHoldIdleRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_HOLD_IDLE_MS ||
        0);
      const pc5b11ddWindowHoldIdleMs =
        Number.isFinite(pc5b11ddWindowHoldIdleRaw) &&
        pc5b11ddWindowHoldIdleRaw > 0
          ? Math.min(pc5b11ddWindowHoldIdleRaw, 60000)
          : 0;
      if (pc5b11ddWindowHoldIdleMs > 0 && !tailTransitionWindowMode) {
        let hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold;
        if (!hold || hold.until !== until) {
          hold = globalThis.__qemuWasm64StateBoundaryPc5b11ddWindowHold = {
            until,
            active: false,
            released: false,
          };
        }
        const windowMinRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN ||
          1000);
        const windowMaxRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX ||
          1200);
        const windowMin =
          Number.isFinite(windowMinRaw) && windowMinRaw >= 0
            ? windowMinRaw
            : 1000;
        const windowMax =
          Number.isFinite(windowMaxRaw) && windowMaxRaw >= windowMin
            ? windowMaxRaw
            : 1200;
        const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax;
        const deferredWindow =
          deferPc5b11ddWindowUntilMinExact && hold.deferred && !hold.released;
        if (inWindow || hold.active || hold.released || deferredWindow) {
          const tcg = globalThis.__qemuWasm64TcgStats || {};
          const selected = tcg.selectedPcLoopStats || {};
          const state = wasmTb.postdiffStateContract || {};
          const selectedLastAt = Number(selected.lastAt || 0);
          const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
          const tailLastAt = Math.max(selectedLastAt, stateLastAt);
          const now = Date.now();
          const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          if (!hold.active && !hold.released &&
              (inWindow || deferredWindow)) {
            hold.active = true;
            hold.deferred = false;
            hold.activatedFromDeferred = !!deferredWindow;
            hold.at = now;
            hold.tailLastAt = tailLastAt;
            hold.selectedLastAt = selectedLastAt;
            hold.stateLastAt = stateLastAt;
            hold.pc5510e0 = pc5510e0;
            hold.pc5b1120 = pc5b1120;
            hold.pc5b11dd = pc5b11dd;
          }
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSeen =
            !!(hold.active || hold.released);
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldEarly =
            !!hold.early;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowActivatedFromDeferred =
            !!hold.activatedFromDeferred;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldIdleMs =
            pc5b11ddWindowHoldIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMin =
            windowMin;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowMax =
            windowMax;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldAt =
            hold.at || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5510e0 =
            hold.pc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b1120 =
            hold.pc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldPc5b11dd =
            hold.pc5b11dd || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredAt =
            hold.deferredAt || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5510e0 =
            hold.deferredPc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b1120 =
            hold.deferredPc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowDeferredPc5b11dd =
            hold.deferredPc5b11dd || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          if (hold.released) {
            stats.postInputStateBoundaryNoGuestTimerSkipWaiting = true;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "pc5b11dd-window-released";
            stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
            return 0;
          }
          if (tailLastAt > 0 && tailIdleMs >= pc5b11ddWindowHoldIdleMs) {
            hold.active = false;
            hold.released = true;
            hold.releasedAt = now;
            hold.releasedTailIdleMs = tailIdleMs;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleased =
              true;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasedAt =
              now;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5510e0 =
              pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b1120 =
              pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowReleasePc5b11dd =
              pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "pc5b11dd-window-release";
            stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
            return 0;
          }
          stats.postInputHpetDeltaNoGuestTimerSkipActive = true;
          stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
          stats.postInputHpetDeltaNoGuestTimerSkipReason =
            "state-boundary-pc5b11dd-window-hold";
          stats.postInputHpetDeltaNoGuestTimerSkipChecks =
            (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputHpetDeltaNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipActive = true;
          stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipChecks =
            (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips =
            (stats.postInputStateBoundaryNoGuestTimerSkipPc5b11ddWindowHoldSkips ||
             0) + 1;
          return 1;
        }
      }
      if (tailTransitionReady) {
        reason = "state-boundary-pc5b11dd-tail-transition";
      } else if (pc56867d0PrewindowRisk) {
        reason = "state-boundary-pc56867d0-prewindow-risk";
      } else if (pc5b11ddWindowBypassMinExact) {
        reason = hpetDelta < threshold
          ? "state-boundary-pc5b11dd-window-bypass-hpet-delta"
          : "state-boundary-pc5b11dd-window-bypass-min-exact";
      }
      const tailIdleClampRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_CLAMP_MS || 0);
      const tailIdleClampMs =
        Number.isFinite(tailIdleClampRaw) && tailIdleClampRaw > 0
          ? Math.min(tailIdleClampRaw, 60000)
          : 0;
      if (tailIdleClampMs > 0) {
        let clamp = globalThis.__qemuWasm64StateBoundaryTailIdleClamp;
        if (!clamp || clamp.until !== until) {
          clamp = globalThis.__qemuWasm64StateBoundaryTailIdleClamp = {
            until,
            active: false,
          };
        }
        const tcg = globalThis.__qemuWasm64TcgStats || {};
        const selected = tcg.selectedPcLoopStats || {};
        const state = wasmTb.postdiffStateContract || {};
        const selectedLastAt = Number(selected.lastAt || 0);
        const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
        const tailLastAt = Math.max(selectedLastAt, stateLastAt);
        const now = Date.now();
        const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
        if (clamp.active ||
            (tailLastAt > 0 && tailIdleMs >= tailIdleClampMs)) {
          if (!clamp.active) {
            clamp.active = true;
            clamp.at = now;
            clamp.tailLastAt = tailLastAt;
            clamp.selectedLastAt = selectedLastAt;
            clamp.stateLastAt = stateLastAt;
            clamp.tailIdleMs = tailIdleMs;
            clamp.pc5510e0 = pc5510e0;
            clamp.pc5b1120 = pc5b1120;
            clamp.pc5b11dd = pc5b11dd;
          }
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputHpetDeltaNoGuestTimerSkipActive = true;
          stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
          stats.postInputHpetDeltaNoGuestTimerSkipReason =
            "state-boundary-tail-idle-clamp";
          stats.postInputHpetDeltaNoGuestTimerSkipChecks =
            (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputHpetDeltaNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipActive = true;
          stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipChecks =
            (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipAt = now;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampActive = true;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampMs =
            tailIdleClampMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampAt =
            clamp.at || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5510e0 =
            clamp.pc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5b1120 =
            clamp.pc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampPc5b11dd =
            clamp.pc5b11dd || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampSkips =
            (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleClampSkips || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          return 1;
        }
      }
      const tailIdleLatchRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_LATCH_MS || 0);
      const tailIdleLatchMs =
        Number.isFinite(tailIdleLatchRaw) && tailIdleLatchRaw > 0
          ? Math.min(tailIdleLatchRaw, 60000)
          : 0;
      if (tailIdleLatchMs > 0) {
        let latch = globalThis.__qemuWasm64StateBoundaryTailIdleLatch;
        if (!latch || latch.until !== until) {
          latch = globalThis.__qemuWasm64StateBoundaryTailIdleLatch = {
            until,
            active: false,
          };
        }
        const tcg = globalThis.__qemuWasm64TcgStats || {};
        const selected = tcg.selectedPcLoopStats || {};
        const state = wasmTb.postdiffStateContract || {};
        const selectedLastAt = Number(selected.lastAt || 0);
        const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
        const tailLastAt = Math.max(selectedLastAt, stateLastAt);
        const now = Date.now();
        const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
        const latchMaxRaw = Number(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_LATCH_MAX_PC5B11DD ||
          -1);
        const latchMaxPc5b11dd =
          Number.isFinite(latchMaxRaw) && latchMaxRaw >= 0
            ? latchMaxRaw
            : -1;
        if (latch.active) {
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchActive = true;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMs =
            tailIdleLatchMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchAt =
            latch.at || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5510e0 =
            latch.pc5510e0 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b1120 =
            latch.pc5b1120 || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b11dd =
            latch.pc5b11dd || 0;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchStops =
            (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchStops || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            "tail-idle-latched";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        if (tailLastAt > 0 && tailIdleMs >= tailIdleLatchMs) {
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMs =
            tailIdleLatchMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchMaxPc5b11dd =
            latchMaxPc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          if (latchMaxPc5b11dd >= 0 && pc5b11dd > latchMaxPc5b11dd) {
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejected = true;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejectPc5b11dd =
              pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejects =
              (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchRejects || 0) + 1;
          } else {
            latch.active = true;
            latch.at = now;
            latch.tailLastAt = tailLastAt;
            latch.selectedLastAt = selectedLastAt;
            latch.stateLastAt = stateLastAt;
            latch.tailIdleMs = tailIdleMs;
            latch.pc5510e0 = pc5510e0;
            latch.pc5b1120 = pc5b1120;
            latch.pc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchActive = true;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchAt = now;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5510e0 =
              pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b1120 =
              pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipTailIdleLatchPc5b11dd =
              pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
              "tail-idle-latch";
            stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
            stats.postInputStateBoundaryNoGuestTimerSkipWaits =
              (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
            stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
            return 0;
          }
        }
      }
      const tailIdleStopRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_TAIL_IDLE_STOP_MS || 0);
      const tailIdleStopMs =
        Number.isFinite(tailIdleStopRaw) && tailIdleStopRaw > 0
          ? Math.min(tailIdleStopRaw, 60000)
          : 0;
      if (tailIdleStopMs > 0 && !pc56867d0PrewindowRisk) {
        const tcg = globalThis.__qemuWasm64TcgStats || {};
        const selected = tcg.selectedPcLoopStats || {};
        const state = wasmTb.postdiffStateContract || {};
        const selectedLastAt = Number(selected.lastAt || 0);
        const stateLastAt = Number((state.last && state.last.at) || state.updatedAt || 0);
        const tailLastAt = Math.max(selectedLastAt, stateLastAt);
        const now = Date.now();
        const tailIdleMs = tailLastAt > 0 ? now - tailLastAt : 0;
        if (tailLastAt > 0 && tailIdleMs >= tailIdleStopMs) {
          const stats = globalThis.__qemuWasm64TcgStats ||
            (globalThis.__qemuWasm64TcgStats = {});
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStop = true;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStopMs =
            tailIdleStopMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleMs = tailIdleMs;
          stats.postInputStateBoundaryNoGuestTimerSkipTailLastAt = tailLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailSelectedLastAt =
            selectedLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailStateLastAt =
            stateLastAt;
          stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStops =
            (stats.postInputStateBoundaryNoGuestTimerSkipTailIdleStops || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason = "tail-idle";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
      }
      reason = tailTransitionReady
        ? "state-boundary-pc5b11dd-tail-transition"
        : pc56867d0PrewindowRisk
          ? "state-boundary-pc56867d0-prewindow-risk"
        : pc5b11ddWindowBypassMinExact
          ? hpetDelta < threshold
            ? "state-boundary-pc5b11dd-window-bypass-hpet-delta"
            : "state-boundary-pc5b11dd-window-bypass-min-exact"
          : "state-boundary";
    }

    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    if (stateBoundaryEnabled) {
      if (isOn(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_ADAPTIVE_BURST)) {
        const envNumber = (name, fallback, minValue, maxValue) => {
          const raw = Number(env[name] || fallback);
          if (!Number.isFinite(raw) || raw < minValue) {
            return fallback;
          }
          return Math.min(raw, maxValue);
        };
        const pc5510e0 = Number(exact.pc5510e0Enter || 0);
        const pc5b1120 = Number(exact.pc5b1120Enter || 0);
        const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
        const windowMin = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MIN",
          1000, 0, 0x7fffffff);
        const windowMax = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_PC5B11DD_WINDOW_MAX",
          1200, windowMin, 0x7fffffff);
        const catchupMinPc5b1120 = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_MIN_PC5B1120",
          250000, 0, 0x7fffffff);
        const catchupMinPc5510e0 = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_MIN_PC5510E0",
          18000, 0, 0x7fffffff);
        const readyMinPc5b1120 = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_MIN_PC5B1120",
          400000, 0, 0x7fffffff);
        const readyMinPc5510e0 = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_MIN_PC5510E0",
          18000, 0, 0x7fffffff);
        const stopPc5b1120 = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_STOP_PC5B1120",
          700000, 0, 0x7fffffff);
        const totalSkipCap = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_TOTAL_SKIP_CAP",
          0, 0, 0x7fffffff);
        const escapePc5b11dd = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_PC5B11DD",
          1200, 0, 0x7fffffff);
        const phaseConfig = {
          prewindowRisk: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PREWINDOW_RISK_BURST",
              32, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PREWINDOW_RISK_COOLDOWN",
              256, 0, 0x7fffffff),
          },
          early: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_EARLY_BURST",
              128, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_EARLY_COOLDOWN",
              128, 0, 0x7fffffff),
          },
          catchup: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_BURST",
              128, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_CATCHUP_COOLDOWN",
              32, 0, 0x7fffffff),
          },
          settle: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_SETTLE_BURST",
              64, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_SETTLE_COOLDOWN",
              192, 0, 0x7fffffff),
          },
          escape: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_BURST",
              32, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_ESCAPE_COOLDOWN",
              256, 0, 0x7fffffff),
          },
          ready: {
            burst: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_BURST",
              128, 0, 0x7fffffff),
            cooldown: envNumber(
              "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_READY_COOLDOWN",
              128, 0, 0x7fffffff),
          },
        };
        const now = Date.now();
        let adaptive = globalThis.__qemuWasm64StateBoundaryAdaptiveBurst;
        if (!adaptive || adaptive.until !== until) {
          adaptive = globalThis.__qemuWasm64StateBoundaryAdaptiveBurst = {
            until,
            seenWindow: false,
            used: 0,
            cooldown: 0,
            cycles: 0,
            phase: "",
            totalUsed: 0,
          };
        }
        const inWindow = pc5b11dd >= windowMin && pc5b11dd <= windowMax;
        const activeWindow = inWindow || pc56867d0PrewindowRisk;
        if (inWindow && !adaptive.seenWindow) {
          adaptive.seenWindow = true;
          adaptive.firstAt = now;
          adaptive.firstPc5510e0 = pc5510e0;
          adaptive.firstPc5b1120 = pc5b1120;
          adaptive.firstPc5b11dd = pc5b11dd;
        }
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveBurst = true;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWindowMin =
          windowMin;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWindowMax =
          windowMax;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveSeenWindow =
          !!adaptive.seenWindow;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstAt =
          adaptive.firstAt || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5510e0 =
          adaptive.firstPc5510e0 || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5b1120 =
          adaptive.firstPc5b1120 || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveFirstPc5b11dd =
          adaptive.firstPc5b11dd || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5510e0 =
          pc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5b1120 =
          pc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc5b11dd =
          pc5b11dd;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0Returns =
          pc56867d0Returns;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePrewindowRisk =
          !!pc56867d0PrewindowRisk;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCatchupMinPc5b1120 =
          catchupMinPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCatchupMinPc5510e0 =
          catchupMinPc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveReadyMinPc5b1120 =
          readyMinPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveReadyMinPc5510e0 =
          readyMinPc5510e0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveStopPc5b1120 =
          stopPc5b1120;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalSkipCap =
          totalSkipCap;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveEscapePc5b11dd =
          escapePc5b11dd;
        const pc56867d0WindowGuardEnabled = isOn(
          env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD);
        const pc56867d0WindowGuardMinReturns = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MIN_RETURNS",
          2048, 0, 0x7fffffff);
        const pc56867d0WindowGuardMinPc5b11dd = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MIN_PC5B11DD",
          windowMin, 0, 0x7fffffff);
        const pc56867d0WindowGuardMaxPc5b11dd = envNumber(
          "QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_ADAPTIVE_PC56867D0_WINDOW_GUARD_MAX_PC5B11DD",
          windowMax, pc56867d0WindowGuardMinPc5b11dd, 0x7fffffff);
        const pc56867d0WindowGuard =
          pc56867d0WindowGuardEnabled &&
          activeWindow &&
          pc56867d0Returns >= pc56867d0WindowGuardMinReturns &&
          pc5b11dd >= pc56867d0WindowGuardMinPc5b11dd &&
          pc5b11dd <= pc56867d0WindowGuardMaxPc5b11dd;
        if (pc56867d0WindowGuardEnabled) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardEnabled =
            true;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMinReturns =
            pc56867d0WindowGuardMinReturns;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMinPc5b11dd =
            pc56867d0WindowGuardMinPc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardMaxPc5b11dd =
            pc56867d0WindowGuardMaxPc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePc56867d0WindowGuardActive =
            pc56867d0WindowGuard;
        }
        if (!activeWindow) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason =
            adaptive.seenWindow ? "adaptive-window-exit" : "adaptive-await-window";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        if (pc56867d0WindowGuard) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason =
            "adaptive-pc56867d0-window-guard";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            "adaptive-pc56867d0-window-guard";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        if (pc5b1120 >= stopPc5b1120) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason =
            "adaptive-stop-pc5b1120";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            "adaptive-stop-pc5b1120";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        let phase = "early";
        const escapedWindow =
          pc5b11dd > escapePc5b11dd && pc5b11dd <= windowMax;
        if (pc56867d0PrewindowRisk) {
          phase = "prewindowRisk";
        } else if (escapedWindow) {
          phase = "escape";
        } else if (pc5b1120 >= readyMinPc5b1120 &&
            pc5510e0 >= readyMinPc5510e0) {
          phase = "ready";
        } else if (pc5b1120 >= catchupMinPc5b1120 &&
                   pc5510e0 < catchupMinPc5510e0) {
          phase = "catchup";
        } else if (pc5b1120 >= catchupMinPc5b1120) {
          phase = "settle";
        }
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveEscapedWindow =
          escapedWindow;
        const config = phaseConfig[phase] || phaseConfig.early;
        if (adaptive.phase !== phase) {
          adaptive.phase = phase;
          adaptive.used = 0;
          adaptive.cooldown = 0;
          adaptive.phaseStartedAt = now;
          adaptive.phaseStartedPc5510e0 = pc5510e0;
          adaptive.phaseStartedPc5b1120 = pc5b1120;
          adaptive.phaseStartedPc5b11dd = pc5b11dd;
        }
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhase = phase;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhaseStartedAt =
          adaptive.phaseStartedAt || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5510e0 =
          adaptive.phaseStartedPc5510e0 || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5b1120 =
          adaptive.phaseStartedPc5b1120 || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptivePhasePc5b11dd =
          adaptive.phaseStartedPc5b11dd || 0;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveBurstMaxChecks =
          config.burst;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecksTarget =
          config.cooldown;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles =
          adaptive.cycles;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalUsed =
          adaptive.totalUsed;
        if (totalSkipCap > 0 && adaptive.totalUsed >= totalSkipCap) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason =
            "adaptive-total-skip-cap";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            "adaptive-total-skip-cap";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        if (config.burst <= 0) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveWaitReason =
            "adaptive-phase-disabled";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitReason =
            "adaptive-phase-disabled";
          stats.postInputStateBoundaryNoGuestTimerSkipWaitDelta = hpetDelta;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5510e0 = pc5510e0;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b1120 = pc5b1120;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitPc5b11dd = pc5b11dd;
          stats.postInputStateBoundaryNoGuestTimerSkipWaits =
            (stats.postInputStateBoundaryNoGuestTimerSkipWaits || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipWaitAt = now;
          return 0;
        }
        if (adaptive.cooldown > 0) {
          adaptive.cooldown--;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooling = true;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownRemaining =
            adaptive.cooldown;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecks =
            (stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownChecks || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveAt = now;
          return 0;
        }
        if (adaptive.used >= config.burst) {
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhausted = true;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveUsed =
            adaptive.used;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedCount =
            (stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedCount || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveExhaustedAt = now;
          adaptive.used = 0;
          adaptive.cooldown = config.cooldown;
          adaptive.cycles++;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles =
            adaptive.cycles;
          stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCooldownRemaining =
            adaptive.cooldown;
          return 0;
        }
        adaptive.used++;
        adaptive.totalUsed++;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveUsed =
          adaptive.used;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveTotalUsed =
          adaptive.totalUsed;
        stats.postInputStateBoundaryNoGuestTimerSkipAdaptiveCycles =
          adaptive.cycles;
        reason = "state-boundary-pc5b11dd-adaptive-" + phase;
      }
      const burstMaxRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_MAX_CHECKS || 0);
      const burstCooldownRaw = Number(
        env.QEMU_WASM64_TCG_POST_INPUT_STATE_BOUNDARY_SKIP_COOLDOWN_CHECKS || 0);
      const burstMax =
        Number.isFinite(burstMaxRaw) && burstMaxRaw > 0
          ? Math.min(burstMaxRaw, 0x7fffffff)
          : 0;
      const burstCooldown =
        Number.isFinite(burstCooldownRaw) && burstCooldownRaw > 0
          ? Math.min(burstCooldownRaw, 0x7fffffff)
          : 0;
      if (burstMax > 0) {
        let burstState = globalThis.__qemuWasm64StateBoundarySkipBurst;
        if (!burstState || burstState.until !== until) {
          burstState = globalThis.__qemuWasm64StateBoundarySkipBurst = {
            until,
            used: 0,
            cooldown: 0,
            cycles: 0,
          };
        }
        if (burstState.cooldown > 0) {
          burstState.cooldown--;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstCooling = true;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownRemaining =
            burstState.cooldown;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecks =
            (stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecks || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget =
            burstCooldown;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstAt = Date.now();
          return 0;
        }
        if (burstState.used >= burstMax) {
          stats.postInputStateBoundaryNoGuestTimerSkipBurstExhausted = true;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstUsed = burstState.used;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedCount =
            (stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedCount || 0) + 1;
          stats.postInputStateBoundaryNoGuestTimerSkipBurstExhaustedAt = Date.now();
          if (burstCooldown > 0) {
            burstState.used = 0;
            burstState.cooldown = burstCooldown;
            burstState.cycles++;
            stats.postInputStateBoundaryNoGuestTimerSkipBurstCycles =
              burstState.cycles;
            stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownRemaining =
              burstState.cooldown;
            stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget =
              burstCooldown;
          }
          return 0;
        }
        burstState.used++;
        stats.postInputStateBoundaryNoGuestTimerSkipBurstMaxChecks = burstMax;
        stats.postInputStateBoundaryNoGuestTimerSkipBurstUsed = burstState.used;
        stats.postInputStateBoundaryNoGuestTimerSkipBurstCooldownChecksTarget =
          burstCooldown;
        stats.postInputStateBoundaryNoGuestTimerSkipBurstCycles =
          burstState.cycles;
      }
    }
    stats.postInputHpetDeltaNoGuestTimerSkipActive = true;
    stats.postInputHpetDeltaNoGuestTimerSkipDelta = hpetDelta;
    stats.postInputHpetDeltaNoGuestTimerSkipThreshold = threshold;
    stats.postInputHpetDeltaNoGuestTimerSkipChecks =
      (stats.postInputHpetDeltaNoGuestTimerSkipChecks || 0) + 1;
    stats.postInputHpetDeltaNoGuestTimerSkipAt = Date.now();
    stats.postInputHpetDeltaNoGuestTimerSkipReason = reason;
    if (stateBoundaryEnabled) {
      stats.postInputStateBoundaryNoGuestTimerSkipActive = true;
      stats.postInputStateBoundaryNoGuestTimerSkipDelta = hpetDelta;
      stats.postInputStateBoundaryNoGuestTimerSkipPc5510e0 =
        Number(exact.pc5510e0Enter || 0);
      stats.postInputStateBoundaryNoGuestTimerSkipPc5b1120 =
        Number(exact.pc5b1120Enter || 0);
      stats.postInputStateBoundaryNoGuestTimerSkipPc5b11dd =
        Number(exact.pc5b11ddEnter || 0);
      stats.postInputStateBoundaryNoGuestTimerSkipChecks =
        (stats.postInputStateBoundaryNoGuestTimerSkipChecks || 0) + 1;
      stats.postInputStateBoundaryNoGuestTimerSkipAt = Date.now();
    }
    return 1;
});

EM_JS(int, browser_tcg_js_hpet_delta_guest_timer_yield_active, (void), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
      return 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const enabledRaw =
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_HOST_YIELD;
    if (!/^(1|true|on|yes)$/i.test(String(enabledRaw || ""))) {
      return 0;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_HOST_YIELD_THRESHOLD ||
      20);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 20;
    if (hpetDelta < threshold) {
      return 0;
    }
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    stats.postInputHpetDeltaGuestTimerYieldActive = true;
    stats.postInputHpetDeltaGuestTimerYieldDelta = hpetDelta;
    stats.postInputHpetDeltaGuestTimerYieldThreshold = threshold;
    stats.postInputHpetDeltaGuestTimerYieldChecks =
      (stats.postInputHpetDeltaGuestTimerYieldChecks || 0) + 1;
    stats.postInputHpetDeltaGuestTimerYieldAt = Date.now();
    return 1;
});

EM_JS(uint32_t, browser_tcg_js_hpet_delta_guest_timer_drain_slices, (void), {
    const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
    if (!until || Date.now() > until) {
      return 0;
    }
    const env = globalThis.__qemuWasm64Env || {};
    const slicesRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_DRAIN_SLICES || 0);
    if (!Number.isFinite(slicesRaw) || slicesRaw <= 0) {
      return 0;
    }
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const thresholdRaw = Number(
      env.QEMU_WASM64_TCG_POST_INPUT_HPET_DELTA_GUEST_TIMER_DRAIN_THRESHOLD ||
      18);
    const threshold = Number.isFinite(thresholdRaw) && thresholdRaw > 0
      ? thresholdRaw
      : 18;
    if (hpetDelta < threshold) {
      return 0;
    }
    const slices = Math.min(slicesRaw, 1024) >>> 0;
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    stats.postInputHpetDeltaGuestTimerDrainActive = true;
    stats.postInputHpetDeltaGuestTimerDrainDelta = hpetDelta;
    stats.postInputHpetDeltaGuestTimerDrainThreshold = threshold;
    stats.postInputHpetDeltaGuestTimerDrainSlices = slices;
    stats.postInputHpetDeltaGuestTimerDrainArms =
      (stats.postInputHpetDeltaGuestTimerDrainArms || 0) + 1;
    stats.postInputHpetDeltaGuestTimerDrainAt = Date.now();
    return slices;
});

EM_JS(int, browser_tcg_js_pc56867d0_exact_host_yield_active, (void), {
    const env = globalThis.__qemuWasm64Env || {};
    const isOn = value => /^(1|true|on|yes)$/i.test(String(value || ""));
    if (!isOn(env.QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD)) {
      return 0;
    }
    const postInputOnlyRaw =
      env.QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_POST_INPUT_ONLY;
    const postInputOnly = postInputOnlyRaw === undefined ||
      postInputOnlyRaw === null || String(postInputOnlyRaw).length === 0 ||
      isOn(postInputOnlyRaw);
    if (postInputOnly) {
      const until = Number(globalThis.__qemuWasm64TcgPostInputBoostUntil || 0);
      if (!until || Date.now() > until) {
        return 0;
      }
    }

    const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
    const exact = wasmTb.postdiffExactProbe || {};
    const pc5510e0 = Number(exact.pc5510e0Enter || 0);
    const pc5b1120 = Number(exact.pc5b1120Enter || 0);
    const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
    const numberEnv = (name, fallback, minValue, maxValue) => {
      const raw = Number(env[name]);
      const value = Number.isFinite(raw) ? raw : fallback;
      return Math.min(Math.max(value, minValue), maxValue);
    };
    const minPc5510e0 = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5510E0",
      20000, 0, 0x7fffffff);
    const maxPc5510e0 = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5510E0",
      42000, minPc5510e0, 0x7fffffff);
    const minPc5b1120 = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5B1120",
      480000, 0, 0x7fffffff);
    const maxPc5b1120 = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5B1120",
      900000, minPc5b1120, 0x7fffffff);
    const minPc5b11dd = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_PC5B11DD",
      1136, 0, 0x7fffffff);
    const maxPc5b11dd = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_PC5B11DD",
      1200, minPc5b11dd, 0x7fffffff);
    const tcgStats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const root = tcgStats.pc56867d0ExactHostYield ||
      (tcgStats.pc56867d0ExactHostYield = {
        checks: 0,
        inWindow: 0,
        yields: 0,
      });
    root.checks++;
    root.lastExact = { pc5510e0, pc5b1120, pc5b11dd };
    root.lastConfig = {
      minPc5510e0,
      maxPc5510e0,
      minPc5b1120,
      maxPc5b1120,
      minPc5b11dd,
      maxPc5b11dd,
      postInputOnly,
    };
    const inWindow =
      pc5510e0 >= minPc5510e0 && pc5510e0 <= maxPc5510e0 &&
      pc5b1120 >= minPc5b1120 && pc5b1120 <= maxPc5b1120 &&
      pc5b11dd >= minPc5b11dd && pc5b11dd <= maxPc5b11dd;
    if (!inWindow) {
      root.outOfWindow = (root.outOfWindow || 0) + 1;
      return 0;
    }
    root.inWindow++;
    root.lastInWindowAt = Date.now();
    root.lastInWindowExact = { pc5510e0, pc5b1120, pc5b11dd };

    const maxYields = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MAX_YIELDS",
      512, 0, 1000000);
    if (maxYields > 0 && Number(root.yields || 0) >= maxYields) {
      root.maxYieldStops = (root.maxYieldStops || 0) + 1;
      root.lastStopReason = "max-yields";
      return 0;
    }
    const minIntervalMs = numberEnv(
      "QEMU_WASM64_TCG_PC56867D0_EXACT_HOST_YIELD_MIN_INTERVAL_MS",
      0, 0, 60000);
    const now = Date.now();
    if (minIntervalMs > 0 &&
        root.lastYieldAt !== undefined &&
        now - Number(root.lastYieldAt || 0) < minIntervalMs) {
      root.intervalStops = (root.intervalStops || 0) + 1;
      root.lastStopReason = "min-interval";
      return 0;
    }
    root.yields = (root.yields || 0) + 1;
    root.lastYieldAt = now;
    root.lastYieldExact = { pc5510e0, pc5b1120, pc5b11dd };
    return 1;
});
#else
static int32_t browser_tcg_js_int_env(const char *name)
{
    return -1;
}

static uint32_t
browser_tcg_js_post_input_host_yield_interval(uint32_t fallback_interval)
{
    return fallback_interval;
}

static int32_t browser_tcg_js_post_input_int_env(const char *name,
                                                 int32_t fallback_value)
{
    return fallback_value;
}

static int browser_tcg_js_post_input_active(void)
{
    return 0;
}

static int browser_tcg_js_hpet_delta_no_guest_timer_skip_active(void)
{
    return 0;
}

static int browser_tcg_js_hpet_delta_guest_timer_yield_active(void)
{
    return 0;
}

static uint32_t browser_tcg_js_hpet_delta_guest_timer_drain_slices(void)
{
    return 0;
}

static int browser_tcg_js_pc56867d0_exact_host_yield_active(void)
{
    return 0;
}
#endif

#ifdef __EMSCRIPTEN__
EM_JS(void, browser_tcg_js_post873_timer_handoff,
      (int event, int a, int b, int c, uint64_t start_pc, uint64_t post_pc,
       int ret), {
    const env = globalThis.__qemuWasm64Env || {};
    const isOn = value => /^(1|true|on|yes)$/i.test(String(value || ""));
    if (!isOn(env.QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_TRACE)) {
        return;
    }
    const toNumber = value => typeof value === "bigint" ? Number(value) : value;
    const toRawU64 = value => {
        if (typeof value === "bigint") {
            return BigInt.asUintN(64, value);
        }
        const n = Number(value || 0);
        if (!Number.isFinite(n)) {
            return 0n;
        }
        return BigInt.asUintN(64, BigInt(Math.trunc(n)));
    };
    const toHex = value => {
        const raw = toRawU64(value);
        return raw ? "0x" + raw.toString(16) : "0x0";
    };
    const envNum = (name, fallback) => {
        const raw = env[name];
        if (raw === undefined || raw === null || String(raw).length === 0) {
            return fallback;
        }
        const parsed = Number(raw);
        return Number.isFinite(parsed) ? parsed : fallback;
    };
    const copyPrimitiveMap = (source, limit) => {
        const out = {};
        let count = 0;
        if (!source) {
            return out;
        }
        for (const key of Object.keys(source)) {
            if (count >= limit) {
                break;
            }
            const value = source[key];
            const type = typeof value;
            if (value === null || type === "number" || type === "string" ||
                type === "boolean") {
                out[key] = value;
                count++;
            }
        }
        return out;
    };
    const copySelectedPc = obj => {
        if (!obj) {
            return null;
        }
        const out = copyPrimitiveMap(obj, 32);
        if (obj.last) {
            out.last = copyPrimitiveMap(obj.last, 32);
        }
        return out;
    };
    const wasmTb = globalThis.__qemuWasm64WasmTbStats || {};
    const exact = wasmTb.postdiffExactProbe || {};
    const pc5510e0 = Number(exact.pc5510e0Enter || 0);
    const pc5b1120 = Number(exact.pc5b1120Enter || 0);
    const pc5b11dd = Number(exact.pc5b11ddEnter || 0);
    const minPc5510e0 = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5510E0", 0);
    const maxPc5510e0 = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5510E0", 2000);
    const minPc5b1120 = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5B1120", 36000);
    const maxPc5b1120 = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5B1120", 45000);
    const minPc5b11dd = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MIN_PC5B11DD", 873);
    const maxPc5b11dd = envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_MAX_PC5B11DD", 873);
    const inRange = (value, min, max) =>
        value >= min && (max < 0 || value <= max);
    if (!inRange(pc5510e0, minPc5510e0, maxPc5510e0) ||
        !inRange(pc5b1120, minPc5b1120, maxPc5b1120) ||
        !inRange(pc5b11dd, minPc5b11dd, maxPc5b11dd)) {
        return;
    }

    const tcg = globalThis.__qemuWasm64TcgStats ||
        (globalThis.__qemuWasm64TcgStats = {});
    const root = tcg.post873TimerHandoff ||
        (tcg.post873TimerHandoff = {
            total: 0,
            byEvent: {},
            byExact: {},
            byHpetDelta: {},
            recent: [],
        });
    const names = [
        "pre-timers",
        "post-timers",
        "guest-timer-yield",
        "quiet-cpu-skip",
        "no-guest-timer-cpu-skip",
        "no-cpu",
        "pre-cpu",
        "post-cpu",
        "post-cpu-timers",
        "post-cpu-guest-timer-yield",
        "pc56867d0-host-yield",
        "late-guest-timer-drain",
    ];
    const eventId = Number(event) | 0;
    const eventName = names[eventId] || ("event-" + eventId);
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const hpetDelta = Number(hpet.minPeriodOverrideCallbackDelta || 0);
    const exactKey = pc5510e0 + "/" + pc5b1120 + "/" + pc5b11dd;
    const hpetDeltaKey = String(Math.trunc(hpetDelta));
    const cpuIrqStats = globalThis.__qemuWasm64CpuIrqStats || {};
    const tcgIrqStats = globalThis.__qemuWasm64TcgInterruptStats || {};
    const x86IrqStats = globalThis.__qemuWasm64X86InterruptStats || {};
    const snapshotCounters = () => ({
        at: Date.now(),
        entries: Number(tcg.entries || 0),
        exits: Number(tcg.exits || 0),
        timerProgress: Number(tcg.timerProgress || 0),
        guestTimerProgress: Number(tcg.guestTimerProgress || 0),
        hpetCallbacks: Number(hpet.callbacks || 0),
        hpetIrqUpdates: Number(hpet.irqUpdates || 0),
        cpuInterrupt: Number(cpuIrqStats.cpuInterrupt || 0),
        qemuCpuKick: Number(cpuIrqStats.qemuCpuKick || 0),
        pendingSeen: Number(tcgIrqStats.pendingSeen || 0),
        targetCalls: Number(tcgIrqStats.targetCalls || 0),
        targetHandled: Number(tcgIrqStats.targetHandled || 0),
        targetIgnored: Number(tcgIrqStats.targetIgnored || 0),
        hardDelivered: Number(x86IrqStats.hardDelivered || 0),
        nonePending: Number(x86IrqStats.nonePending || 0),
        x86Total: Number(x86IrqStats.total || 0),
        x86RecentLength: Array.isArray(x86IrqStats.recent) ?
            x86IrqStats.recent.length : 0,
    });
    const summarizeX86Events = (before, after) => {
        const recent = Array.isArray(x86IrqStats.recent) ?
            x86IrqStats.recent : [];
        const beforeTotal = Number(before.x86Total || 0);
        const afterTotal = Number(after.x86Total || 0);
        const events = [];
        for (const ev of recent) {
            const seq = Number(ev && ev.seq || 0);
            if (seq > beforeTotal && seq <= afterTotal) {
                events.push({
                    seq,
                    event: String(ev.event || ""),
                    rawRequest: Number(ev.rawRequest || 0),
                    pendingRequest: Number(ev.pendingRequest || 0),
                    intno: Number(ev.intno || 0),
                    at: Number(ev.at || 0),
                });
            }
        }
        const byIntno = {};
        const hardEvents = [];
        for (const ev of events) {
            if (ev.event !== "hardDelivered" || ev.intno < 0) {
                continue;
            }
            const key = String(ev.intno);
            byIntno[key] = (byIntno[key] || 0) + 1;
            hardEvents.push(ev);
        }
        const intnoKey = Object.keys(byIntno).sort((a, b) =>
            Number(a) - Number(b)).join("+") || "none";
        return {
            events,
            byIntno,
            intnoKey,
            hardEvents,
        };
    };
    const pcPageBucket = pcHex => {
        const hex = String(pcHex || "0").toLowerCase();
        if (!hex.startsWith("0x") || hex.length <= 6) {
            return hex;
        }
        return hex.slice(0, Math.max(2, hex.length - 4)) + "xxxx";
    };
    const pcRegionBucket = pcHex => {
        const hex = String(pcHex || "0").toLowerCase();
        if (hex.startsWith("0x7df4495b11")) {
            return "target-5b11";
        }
        if (hex.startsWith("0x7df4495510")) {
            return "target-5510";
        }
        if (hex.startsWith("0xfffff80030dd")) {
            return "k30dd";
        }
        if (hex.startsWith("0xfffff8002e029")) {
            return "k2e029";
        }
        if (hex.startsWith("0xfffff8002e04")) {
            return "k2e04";
        }
        if (hex.startsWith("0xfffff8002e09")) {
            return "k2e09";
        }
        if (hex.startsWith("0xfffff8002fd236")) {
            return "k2fd236";
        }
        if (hex.startsWith("0xfffff8002f77") ||
            hex.startsWith("0xfffff8002f78")) {
            return "k2f77-78";
        }
        if (hex.startsWith("0xfffff8002e")) {
            return "k2e-other";
        }
        if (hex.startsWith("0xfffff8002f")) {
            return "k2f-other";
        }
        if (hex.startsWith("0xfffff736")) {
            return "kfffff736";
        }
        if (hex.startsWith("0xfffff800")) {
            return "kfffff800-other";
        }
        return pcPageBucket(hex);
    };
    const deltaKeys = [
        "entries",
        "exits",
        "timerProgress",
        "guestTimerProgress",
        "hpetCallbacks",
        "hpetIrqUpdates",
        "cpuInterrupt",
        "qemuCpuKick",
        "pendingSeen",
        "targetCalls",
        "targetHandled",
        "targetIgnored",
        "hardDelivered",
        "nonePending",
    ];
    const emptyDeltaTotals = () => {
        const out = {};
        for (const key of deltaKeys) {
            out[key] = 0;
        }
        return out;
    };
    const makePathBucket = () => ({
        unique: 0,
        overflow: 0,
        items: {},
    });
    const pathSample = window => {
        const first = window[0] || {};
        const last = window[window.length - 1] || {};
        const totals = emptyDeltaTotals();
        const byIntno = {};
        for (const edgeSample of window) {
            const edgeDeltas = edgeSample.deltas || {};
            for (const key of deltaKeys) {
                totals[key] += Number(edgeDeltas[key] || 0);
            }
            for (const [intno, count] of Object.entries(
                edgeSample.x86ByIntno || {})) {
                byIntno[intno] = (byIntno[intno] || 0) + Number(count || 0);
            }
        }
        const intnoKey = Object.keys(byIntno).sort((a, b) =>
            Number(a) - Number(b)).join("+") || "none";
        return {
            firstSeq: first.seq,
            lastSeq: last.seq,
            len: window.length,
            startPcHex: first.startPcHex,
            postPcHex: last.postPcHex,
            startRegion: first.startRegion,
            postRegion: last.postRegion,
            hpetDeltaBefore: first.hpetDeltaBefore,
            hpetDeltaAfter: last.hpetDeltaAfter,
            deltas: totals,
            x86ByIntno: byIntno,
            x86IntnoKey: intnoKey,
            selectedAfter: last.selectedAfter,
        };
    };
    const addPathItem = (bucket, key, window, maxKeys) => {
        if (!key) {
            key = "(empty)";
        }
        let item = bucket.items[key];
        if (!item && bucket.unique >= maxKeys) {
            key = "__overflow__";
            item = bucket.items[key];
            bucket.overflow++;
        }
        if (!item) {
            item = {
                key,
                count: 0,
                first: null,
                last: null,
                deltaTotals: emptyDeltaTotals(),
                byIntno: {},
                maxHardDelivered: 0,
                maxPendingSeen: 0,
                maxHostMs: 0,
            };
            bucket.items[key] = item;
            if (key !== "__overflow__") {
                bucket.unique++;
            }
        }
        const sample = pathSample(window);
        item.count++;
        if (!item.first) {
            item.first = sample;
        }
        item.last = sample;
        for (const deltaKey of deltaKeys) {
            item.deltaTotals[deltaKey] += Number(sample.deltas[deltaKey] || 0);
        }
        for (const [intno, count] of Object.entries(sample.x86ByIntno || {})) {
            item.byIntno[intno] = (item.byIntno[intno] || 0) +
                Number(count || 0);
        }
        item.maxHardDelivered = Math.max(
            item.maxHardDelivered, Number(sample.deltas.hardDelivered || 0));
        item.maxPendingSeen = Math.max(
            item.maxPendingSeen, Number(sample.deltas.pendingSeen || 0));
        item.maxHostMs = Math.max(
            item.maxHostMs,
            window.reduce((sum, edgeSample) =>
                sum + Number(edgeSample.hostMs || 0), 0));
    };
    root.total++;
    root.byEvent[eventName] = (root.byEvent[eventName] || 0) + 1;
    root.byExact[exactKey] = (root.byExact[exactKey] || 0) + 1;
    root.byHpetDelta[hpetDeltaKey] =
        (root.byHpetDelta[hpetDeltaKey] || 0) + 1;
    const selected = tcg.selectedPcLoopStats || {};
    const selectedByPc = selected.byPc || {};
    const selectedSubset = {};
    for (const key of [
        "pc30dd19c0",
        "pc5b1120",
        "pc5b11dd",
        "pc5510e0",
        "pc56867d0",
        "pc2e029111",
    ]) {
        if (selectedByPc[key]) {
            selectedSubset[key] = copySelectedPc(selectedByPc[key]);
        }
    }
    const item = {
        seq: root.total,
        at: Date.now(),
        event: eventName,
        a: Number(a) | 0,
        b: Number(b) | 0,
        c: Number(c) | 0,
        ret: Number(ret) | 0,
        startPcHex: toHex(start_pc),
        postPcHex: toHex(post_pc),
        exact: {
            pc5510e0Enter: pc5510e0,
            pc5b1120Enter: pc5b1120,
            pc5b11ddEnter: pc5b11dd,
            primitive: copyPrimitiveMap(exact, 80),
        },
        hpet: {
            arms: Number(hpet.arms || 0),
            callbacks: Number(hpet.callbacks || 0),
            irqUpdates: Number(hpet.irqUpdates || 0),
            minPeriodOverrideCallbackDelta: hpetDelta,
            minPeriodOverrideCurrentMs:
                Number(hpet.minPeriodOverrideCurrentMs || 0),
            lastArm: hpet.lastArm || null,
            lastCallback: hpet.lastCallback || null,
            lastIrq: hpet.lastIrq || null,
        },
        tcg: {
            entries: Number(tcg.entries || 0),
            exits: Number(tcg.exits || 0),
            schedules: Number(tcg.schedules || 0),
            timerRuns: Number(tcg.timerRuns || 0),
            timerProgress: Number(tcg.timerProgress || 0),
            guestTimerRuns: Number(tcg.guestTimerRuns || 0),
            guestTimerProgress: Number(tcg.guestTimerProgress || 0),
            noGuestTimerCpuSkips: Number(tcg.noGuestTimerCpuSkips || 0),
            noGuestTimerCpuHeartbeats:
                Number(tcg.noGuestTimerCpuHeartbeats || 0),
            lateGuestTimerDrainPulses:
                Number(tcg.lateGuestTimerDrainPulses || 0),
            postInputStateBoundaryNoGuestTimerSkipWaitReason:
                tcg.postInputStateBoundaryNoGuestTimerSkipWaitReason || "",
            postInputHpetDeltaNoGuestTimerSkipReason:
                tcg.postInputHpetDeltaNoGuestTimerSkipReason || "",
        },
        selectedPcLoopStats: {
            last: copySelectedPc(selected.last),
            byPc: selectedSubset,
        },
        irq: {
            cpu: copyPrimitiveMap(globalThis.__qemuWasm64CpuIrqStats, 64),
            tcg: copyPrimitiveMap(globalThis.__qemuWasm64TcgInterruptStats, 64),
            x86: copyPrimitiveMap(globalThis.__qemuWasm64X86InterruptStats, 64),
        },
    };
    if (!root.first) {
        root.first = item;
    }
    root.last = item;
    if (eventId === 6) {
        root.pendingCpuEdge = {
            seq: root.total,
            at: item.at,
            startPcHex: item.startPcHex,
            counters: snapshotCounters(),
            hpetDelta,
            exactKey,
            selectedLast: item.selectedPcLoopStats.last,
        };
    } else if (eventId === 7) {
        const cpuEdges = root.cpuEdges ||
            (root.cpuEdges = {
                total: 0,
                uniqueEdges: 0,
                overflowEdges: 0,
                byEdge: {},
                byStart: {},
                byPost: {},
                byRet: {},
                byHpetDelta: {},
                recent: [],
            });
        const pending = root.pendingCpuEdge || {};
        if (!pending.counters) {
            cpuEdges.unpairedPostCpu = (cpuEdges.unpairedPostCpu || 0) + 1;
            cpuEdges.lastUnpairedPostCpu = {
                traceSeq: root.total,
                at: item.at,
                startPcHex: item.startPcHex,
                postPcHex: item.postPcHex,
                ret: item.ret,
                hpetDelta,
                exactKey,
            };
        } else {
        const before = pending.counters || {};
        const after = snapshotCounters();
        const startHex = pending.startPcHex || item.startPcHex;
        const postHex = item.postPcHex;
        let edgeKey = startHex + ">" + postHex;
        const edgeMax = Math.max(1, Math.min(4096, envNum(
            "QEMU_WASM64_TCG_POST873_KERNEL_EDGE_MAX_EDGES", 4096)));
        let edge = cpuEdges.byEdge[edgeKey];
        if (!edge && cpuEdges.uniqueEdges >= edgeMax) {
            edgeKey = "__overflow__";
            edge = cpuEdges.byEdge[edgeKey];
            cpuEdges.overflowEdges++;
        }
        if (!edge) {
            edge = {
                edge: edgeKey,
                startPcHex: startHex,
                postPcHex: postHex,
                count: 0,
                byRet: {},
                first: null,
                last: null,
                deltaTotals: {
                    entries: 0,
                    exits: 0,
                    timerProgress: 0,
                    guestTimerProgress: 0,
                    hpetCallbacks: 0,
                    hpetIrqUpdates: 0,
                    cpuInterrupt: 0,
                    qemuCpuKick: 0,
                    pendingSeen: 0,
                    targetCalls: 0,
                    targetHandled: 0,
                    targetIgnored: 0,
                    hardDelivered: 0,
                    nonePending: 0,
                },
                maxHostMs: 0,
            };
            cpuEdges.byEdge[edgeKey] = edge;
            if (edgeKey !== "__overflow__") {
                cpuEdges.uniqueEdges++;
            }
        }
        const deltas = {};
        for (const key of Object.keys(edge.deltaTotals)) {
            deltas[key] = Number(after[key] || 0) - Number(before[key] || 0);
            edge.deltaTotals[key] += deltas[key];
        }
        const x86Edge = summarizeX86Events(before, after);
        const hostMs = Math.max(0, Number(after.at || 0) - Number(before.at || 0));
        edge.maxHostMs = Math.max(edge.maxHostMs, hostMs);
        edge.count++;
        edge.byRet[String(item.ret)] = (edge.byRet[String(item.ret)] || 0) + 1;
        cpuEdges.total++;
        cpuEdges.byStart[startHex] = (cpuEdges.byStart[startHex] || 0) + 1;
        cpuEdges.byPost[postHex] = (cpuEdges.byPost[postHex] || 0) + 1;
        cpuEdges.byRet[String(item.ret)] =
            (cpuEdges.byRet[String(item.ret)] || 0) + 1;
        cpuEdges.byHpetDelta[hpetDeltaKey] =
            (cpuEdges.byHpetDelta[hpetDeltaKey] || 0) + 1;
        const sample = {
            seq: cpuEdges.total,
            traceSeq: root.total,
            at: item.at,
            edge: edgeKey,
            startPcHex: startHex,
            postPcHex: postHex,
            startPage: pcPageBucket(startHex),
            postPage: pcPageBucket(postHex),
            startRegion: pcRegionBucket(startHex),
            postRegion: pcRegionBucket(postHex),
            ret: item.ret,
            hostMs,
            hpetDeltaBefore: pending.hpetDelta,
            hpetDeltaAfter: hpetDelta,
            exactKey,
            deltas,
            x86ByIntno: x86Edge.byIntno,
            x86IntnoKey: x86Edge.intnoKey,
            x86Events: x86Edge.hardEvents.slice(-8),
            selectedBeforeKey: pending.selectedLast ? pending.selectedLast.key : "",
            selectedAfterKey: item.selectedPcLoopStats.last ?
                item.selectedPcLoopStats.last.key : "",
        };
        if (isOn(env.QEMU_WASM64_TCG_POST873_KERNEL_EDGE_FULL_SAMPLE)) {
            sample.before = before;
            sample.after = after;
            sample.selectedBefore = pending.selectedLast || null;
            sample.selectedAfter = item.selectedPcLoopStats.last;
        }
        if (!edge.first) {
            edge.first = sample;
        }
        edge.last = sample;
        if (!cpuEdges.first) {
            cpuEdges.first = sample;
        }
        cpuEdges.last = sample;
        const edgeRecentMax = Math.max(0, Math.min(2048, envNum(
            "QEMU_WASM64_TCG_POST873_KERNEL_EDGE_RECENT_MAX", 128)));
        if (edgeRecentMax > 0) {
            cpuEdges.recent.push(sample);
            while (cpuEdges.recent.length > edgeRecentMax) {
                cpuEdges.recent.shift();
            }
        }
        const pathMaxKeys = Math.max(1, Math.min(8192, envNum(
            "QEMU_WASM64_TCG_POST873_KERNEL_PATH_MAX_KEYS", 2048)));
        const pathRingMax = Math.max(4, Math.min(64, envNum(
            "QEMU_WASM64_TCG_POST873_KERNEL_PATH_RING_MAX", 32)));
        const pathRecentMax = Math.max(0, Math.min(1024, envNum(
            "QEMU_WASM64_TCG_POST873_KERNEL_PATH_RECENT_MAX", 96)));
        const paths = cpuEdges.paths ||
            (cpuEdges.paths = {
                total: 0,
                ring: [],
                recentIrq: [],
                byStartRegion: {},
                byPostRegion: {},
                byRegionEdge: {},
                byPageEdge: {},
                byRegion4: makePathBucket(),
                byRegion8: makePathBucket(),
                byRegion16: makePathBucket(),
                byPage4: makePathBucket(),
                byExact4: makePathBucket(),
                irqRegion4: makePathBucket(),
                irqRegion8: makePathBucket(),
                irqPage4: makePathBucket(),
                byIntnoRegion4: makePathBucket(),
                byIntnoRegion8: makePathBucket(),
                byIntnoPage4: makePathBucket(),
                byIntnoExact4: makePathBucket(),
                byIntno: {},
            });
        for (const bucketName of [
            "byRegion4",
            "byRegion8",
            "byRegion16",
            "byPage4",
            "byExact4",
            "irqRegion4",
            "irqRegion8",
            "irqPage4",
            "byIntnoRegion4",
            "byIntnoRegion8",
            "byIntnoPage4",
            "byIntnoExact4",
        ]) {
            if (!paths[bucketName]) {
                paths[bucketName] = makePathBucket();
            }
        }
        if (!paths.byIntno) {
            paths.byIntno = {};
        }
        const incPlain = (map, key) => {
            map[key] = (map[key] || 0) + 1;
        };
        paths.total++;
        incPlain(paths.byStartRegion, sample.startRegion);
        incPlain(paths.byPostRegion, sample.postRegion);
        incPlain(paths.byRegionEdge, sample.startRegion + ">" + sample.postRegion);
        incPlain(paths.byPageEdge, sample.startPage + ">" + sample.postPage);
        const compactSample = {
            seq: sample.seq,
            edge: sample.edge,
            startPcHex: sample.startPcHex,
            postPcHex: sample.postPcHex,
            startPage: sample.startPage,
            postPage: sample.postPage,
            startRegion: sample.startRegion,
            postRegion: sample.postRegion,
            ret: sample.ret,
            hostMs: sample.hostMs,
            hpetDeltaBefore: sample.hpetDeltaBefore,
            hpetDeltaAfter: sample.hpetDeltaAfter,
            deltas: sample.deltas,
            x86ByIntno: sample.x86ByIntno,
            x86IntnoKey: sample.x86IntnoKey,
            x86Events: sample.x86Events,
            selectedAfter: sample.selectedAfterKey,
        };
        paths.ring.push(compactSample);
        while (paths.ring.length > pathRingMax) {
            paths.ring.shift();
        }
        const addWindowPaths = (width, regionBucket, pageBucket, exactBucket) => {
            if (paths.ring.length < width) {
                return;
            }
            const window = paths.ring.slice(paths.ring.length - width);
            addPathItem(regionBucket,
                window.map(edgeSample => edgeSample.postRegion).join(">"),
                window, pathMaxKeys);
            if (pageBucket) {
                addPathItem(pageBucket,
                    window.map(edgeSample => edgeSample.postPage).join(">"),
                    window, Math.max(128, Math.min(pathMaxKeys, 1024)));
            }
            if (exactBucket) {
                addPathItem(exactBucket,
                    window.map(edgeSample => edgeSample.postPcHex).join(">"),
                    window, Math.max(128, Math.min(pathMaxKeys, 1024)));
            }
        };
        addWindowPaths(4, paths.byRegion4, paths.byPage4, paths.byExact4);
        addWindowPaths(8, paths.byRegion8, null, null);
        addWindowPaths(16, paths.byRegion16, null, null);
        if (sample.x86IntnoKey && sample.x86IntnoKey !== "none") {
            for (const [intno, count] of Object.entries(sample.x86ByIntno || {})) {
                paths.byIntno[intno] = (paths.byIntno[intno] || 0) +
                    Number(count || 0);
            }
            const intno4 = paths.ring.slice(Math.max(0, paths.ring.length - 4));
            const intno8 = paths.ring.slice(Math.max(0, paths.ring.length - 8));
            if (intno4.length > 0) {
                const region4 = intno4.map(edgeSample =>
                    edgeSample.postRegion).join(">");
                const page4 = intno4.map(edgeSample =>
                    edgeSample.postPage).join(">");
                const exact4 = intno4.map(edgeSample =>
                    edgeSample.postPcHex).join(">");
                addPathItem(paths.byIntnoRegion4,
                    sample.x86IntnoKey + ":" + region4,
                    intno4, pathMaxKeys);
                addPathItem(paths.byIntnoPage4,
                    sample.x86IntnoKey + ":" + page4,
                    intno4, Math.max(128, Math.min(pathMaxKeys, 1024)));
                addPathItem(paths.byIntnoExact4,
                    sample.x86IntnoKey + ":" + exact4,
                    intno4, Math.max(128, Math.min(pathMaxKeys, 512)));
            }
            if (intno8.length > 0) {
                addPathItem(paths.byIntnoRegion8,
                    sample.x86IntnoKey + ":" +
                        intno8.map(edgeSample =>
                            edgeSample.postRegion).join(">"),
                    intno8, pathMaxKeys);
            }
        }
        const hasInterruptSignal =
            Number(sample.deltas.hardDelivered || 0) > 0 ||
            Number(sample.deltas.pendingSeen || 0) > 0 ||
            Number(sample.deltas.targetIgnored || 0) > 0;
        if (hasInterruptSignal) {
            const irq4 = paths.ring.slice(Math.max(0, paths.ring.length - 4));
            const irq8 = paths.ring.slice(Math.max(0, paths.ring.length - 8));
            if (irq4.length > 0) {
                addPathItem(paths.irqRegion4,
                    irq4.map(edgeSample => edgeSample.postRegion).join(">"),
                    irq4, pathMaxKeys);
                addPathItem(paths.irqPage4,
                    irq4.map(edgeSample => edgeSample.postPage).join(">"),
                    irq4, Math.max(128, Math.min(pathMaxKeys, 1024)));
            }
            if (irq8.length > 0) {
                addPathItem(paths.irqRegion8,
                    irq8.map(edgeSample => edgeSample.postRegion).join(">"),
                    irq8, pathMaxKeys);
            }
            if (pathRecentMax > 0) {
                paths.recentIrq.push({
                    seq: sample.seq,
                    edge: sample.edge,
                    startPcHex: sample.startPcHex,
                    postPcHex: sample.postPcHex,
                    startRegion: sample.startRegion,
                    postRegion: sample.postRegion,
                    hpetDeltaAfter: sample.hpetDeltaAfter,
                    deltas: sample.deltas,
                    x86ByIntno: sample.x86ByIntno,
                    x86IntnoKey: sample.x86IntnoKey,
                    x86Events: sample.x86Events,
                    beforeRegionPath:
                        irq8.map(edgeSample => edgeSample.postRegion),
                    beforePagePath:
                        irq4.map(edgeSample => edgeSample.postPage),
                    selectedAfter: sample.selectedAfterKey,
                });
                while (paths.recentIrq.length > pathRecentMax) {
                    paths.recentIrq.shift();
                }
            }
        }
        }
        root.pendingCpuEdge = null;
    }
    const recentMax = Math.max(0, Math.min(4096, envNum(
        "QEMU_WASM64_TCG_POST873_TIMER_HANDOFF_RECENT_MAX", 512)));
    if (recentMax > 0) {
        root.recent.push(item);
        while (root.recent.length > recentMax) {
            root.recent.shift();
        }
    }
});
#else
static void browser_tcg_js_post873_timer_handoff(
    int event, int a, int b, int c, uint64_t start_pc, uint64_t post_pc,
    int ret)
{
}
#endif

static uint32_t browser_tcg_idle_delay_ms(void)
{
    static gsize initialized;
    static uint32_t delay_ms;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_IDLE_DELAY_MS");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_IDLE_DELAY_MS");
        gint64 parsed = 0;

        delay_ms = 0;
        if (js_value >= 0 && js_value <= 60000) {
            delay_ms = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 60000) {
                delay_ms = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return delay_ms;
}

static uint32_t browser_tcg_active_delay_ms(void)
{
    static gsize initialized;
    static uint32_t delay_ms;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_ACTIVE_DELAY_MS");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_ACTIVE_DELAY_MS");
        gint64 parsed = 0;

        /*
         * A browser worker has no separate vCPU host thread to block in the
         * native TCG rr loop. With an always-running Windows guest, immediate
         * re-scheduling keeps the worker hot even when the desktop appears
         * idle. Keep the default conservative and allow env_... to tune or
         * opt out.
         */
        delay_ms = 20;
        if (js_value >= 0 && js_value <= 60000) {
            delay_ms = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 60000) {
                delay_ms = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return delay_ms;
}

static uint32_t browser_tcg_effective_active_delay_ms(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_ACTIVE_DELAY_MS", -1);

    if (value >= 0 && value <= 10000) {
        return value;
    }
    return browser_tcg_active_delay_ms();
}

static bool browser_tcg_zero_delay_timer(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_ZERO_DELAY_TIMER");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_ZERO_DELAY_TIMER");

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

static uint32_t browser_tcg_max_insns(void)
{
    static gsize initialized;
    static uint32_t max_insns;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_MAX_INSNS");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_MAX_INSNS");
        gint64 parsed = 0;

        /*
         * Keep browser worker slices maximally preemptible by default.  Some
         * x86 idle paths can otherwise sit inside one translated block long
         * enough to starve the worker message queue and delay QMP stop/input.
         */
        max_insns = 1;
        if (js_value >= 0 && js_value <= CF_COUNT_MASK) {
            max_insns = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= CF_COUNT_MASK) {
                max_insns = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return max_insns;
}

static bool browser_tcg_no_goto(void)
{
    static gsize initialized;
    static bool no_goto;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_NO_GOTO");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_NO_GOTO");

        no_goto = true;
        if (js_value >= 0) {
            no_goto = js_value != 0;
        } else if (env && *env) {
            no_goto = !g_regex_match_simple("^(0|false|off|no)$", env,
                                            G_REGEX_CASELESS, 0);
        }
        g_once_init_leave(&initialized, 1);
    }
    return no_goto;
}

static uint32_t browser_tcg_effective_max_insns(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_MAX_INSNS", -1);

    if (value >= 0 && value <= CF_COUNT_MASK) {
        return value;
    }
    return browser_tcg_max_insns();
}

static bool browser_tcg_effective_no_goto(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_NO_GOTO", -1);

    if (value >= 0) {
        return value != 0;
    }
    return browser_tcg_no_goto();
}

static bool browser_tcg_effective_no_goto_tb(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_TB", -1);

    if (value >= 0) {
        return value != 0;
    }
    return browser_tcg_effective_no_goto();
}

static bool browser_tcg_effective_no_goto_ptr(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_NO_GOTO_PTR", -1);

    if (value >= 0) {
        return value != 0;
    }
    return browser_tcg_effective_no_goto();
}

static uint32_t browser_tcg_effective_dynamic_cflags(void)
{
    uint32_t cflags = browser_tcg_effective_max_insns();

    if (browser_tcg_effective_no_goto_tb()) {
        cflags |= CF_NO_GOTO_TB;
    }
    if (browser_tcg_effective_no_goto_ptr()) {
        cflags |= CF_NO_GOTO_PTR;
    }
    return cflags;
}

static uint32_t browser_tcg_host_yield_interval(void)
{
    static gsize initialized;
    static uint32_t interval;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_HOST_YIELD_INTERVAL");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_HOST_YIELD_INTERVAL");
        gint64 parsed = 0;

        /*
         * setTimeout(0) from Asyncify is much more expensive than a native
         * vCPU thread wakeup.  Yield often enough for postMessage input/QMP,
         * but keep active guest execution in larger batches.
         */
        interval = 16;
        if (js_value >= 0 && js_value <= 10000) {
            interval = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 10000) {
                interval = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval;
}

static uint32_t browser_tcg_slices_per_bh(void)
{
    static gsize initialized;
    static uint32_t slices;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_SLICES_PER_BH");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_SLICES_PER_BH");
        gint64 parsed = 0;

        slices = 1;
        if (js_value > 0 && js_value <= 1024) {
            slices = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed > 0 && parsed <= 1024) {
                slices = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return slices;
}

static uint32_t browser_tcg_effective_slices_per_bh(void)
{
    int32_t value = browser_tcg_js_post_input_int_env(
        "QEMU_WASM64_TCG_POST_INPUT_SLICES_PER_BH", -1);

    if (value > 0 && value <= 1024) {
        return value;
    }
    return browser_tcg_slices_per_bh();
}

static uint32_t browser_tcg_main_loop_poll_interval(void)
{
    static gsize initialized;
    static uint32_t interval;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_MAIN_LOOP_POLL_INTERVAL");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_MAIN_LOOP_POLL_INTERVAL");
        gint64 parsed = 0;

        interval = 0;
        if (js_value >= 0 && js_value <= 10000) {
            interval = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 10000) {
                interval = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval;
}

static uint32_t browser_tcg_quiet_cpu_interval(void)
{
    static gsize initialized;
    static uint32_t interval;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_QUIET_CPU_INTERVAL");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_QUIET_CPU_INTERVAL");
        gint64 parsed = 0;

        interval = 0;
        if (js_value >= 0 && js_value <= 10000) {
            interval = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 10000) {
                interval = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval;
}

static uint32_t browser_tcg_kick_coalesce_ms(void)
{
    static gsize initialized;
    static uint32_t interval_ms;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_TCG_KICK_COALESCE_MS");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_KICK_COALESCE_MS");
        gint64 parsed = 0;

        interval_ms = 0;
        if (js_value >= 0 && js_value <= 60000) {
            interval_ms = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 60000) {
                interval_ms = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval_ms;
}

static bool browser_tcg_skip_cpu_without_guest_timer(void)
{
    static gsize initialized;
    static bool enabled;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv(
            "QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_SKIP_CPU_WITHOUT_GUEST_TIMER");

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

static uint32_t browser_tcg_no_guest_timer_cpu_interval(void)
{
    static gsize initialized;
    static uint32_t interval;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv(
            "QEMU_WASM64_TCG_NO_GUEST_TIMER_CPU_INTERVAL");
        int32_t js_value = browser_tcg_js_int_env(
            "QEMU_WASM64_TCG_NO_GUEST_TIMER_CPU_INTERVAL");
        gint64 parsed = 0;

        interval = 0;
        if (js_value >= 0 && js_value <= 10000) {
            interval = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 10000) {
                interval = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval;
}

static bool browser_tcg_should_schedule_duplicate_kick(void)
{
    static int64_t last_schedule_ms;
    uint32_t interval_ms = browser_tcg_kick_coalesce_ms();
    int64_t now_ms;

    if (interval_ms == 0) {
        return true;
    }

    now_ms = get_clock() / SCALE_MS;
    if (now_ms - last_schedule_ms >= interval_ms) {
        last_schedule_ms = now_ms;
        return true;
    }
    return false;
}

static bool browser_tcg_should_skip_quiet_cpu(void)
{
    static uint32_t quiet_schedules;
    uint32_t interval = browser_tcg_quiet_cpu_interval();

    if (interval < 2 || browser_tcg_js_post_input_active()) {
        quiet_schedules = 0;
        return false;
    }

    quiet_schedules++;
    if (quiet_schedules < interval) {
        return true;
    }

    quiet_schedules = 0;
    return false;
}

static bool browser_tcg_should_main_loop_poll(void)
{
    static uint32_t active_slices;
    uint32_t interval = browser_tcg_main_loop_poll_interval();

    if (interval == 0) {
        return false;
    }
    active_slices++;
    if (active_slices < interval) {
        return false;
    }
    active_slices = 0;
    return true;
}

static bool browser_tcg_should_host_yield(bool idle)
{
    static uint32_t active_slices;
    uint32_t interval = browser_tcg_js_post_input_host_yield_interval(
        browser_tcg_host_yield_interval());

    if (idle) {
        active_slices = 0;
        return true;
    }
    if (interval == 0) {
        return false;
    }
    active_slices++;
    if (active_slices < interval) {
        return false;
    }
    active_slices = 0;
    return true;
}

static bool browser_tcg_run_due_timers(bool *guest_timer_progress)
{
    bool progress = false;
    QEMUClockType type;

    *guest_timer_progress = false;
    for (type = 0; type < QEMU_CLOCK_MAX; type++) {
        bool type_progress;

        if (!qemu_clock_use_for_deadline(type)) {
            continue;
        }
        type_progress = qemu_clock_run_timers(type);
        progress |= type_progress;
        if (type_progress && type != QEMU_CLOCK_REALTIME) {
            *guest_timer_progress = true;
        }
    }
    return progress;
}

static bool browser_tcg_any_cpu_wake_pending(void)
{
    CPUState *cpu;

    CPU_FOREACH(cpu) {
        if (qatomic_read(&cpu->thread_kicked) || !cpu_work_list_empty(cpu)) {
            return true;
        }
    }
    return false;
}

static bool browser_tcg_should_skip_no_guest_timer_cpu(bool guest_timer_progress,
                                                       bool *heartbeat)
{
    static uint32_t skipped_schedules;
    uint32_t heartbeat_interval;

    *heartbeat = false;
    if (!browser_tcg_skip_cpu_without_guest_timer() ||
        (browser_tcg_js_post_input_active() &&
         !browser_tcg_js_hpet_delta_no_guest_timer_skip_active()) ||
        guest_timer_progress ||
        browser_tcg_any_cpu_wake_pending()) {
        skipped_schedules = 0;
        return false;
    }

    heartbeat_interval = browser_tcg_no_guest_timer_cpu_interval();
    if (heartbeat_interval > 0 && skipped_schedules >= heartbeat_interval) {
        skipped_schedules = 0;
        *heartbeat = true;
        return false;
    }
    skipped_schedules++;
    return true;
}

#ifdef __EMSCRIPTEN__
EM_ASYNC_JS(void, browser_tcg_js_yield, (void), {
    await new Promise(resolve => setTimeout(resolve, 0));
});

EM_JS(void, browser_tcg_js_stats, (int event, int ret), {
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {
        entries: 0,
        exits: 0,
        schedules: 0,
        kicks: 0,
        idleSchedules: 0,
        activeSchedules: 0,
        haltedExits: 0,
        otherExits: 0,
        hostYields: 0,
        timerRuns: 0,
        timerProgress: 0,
        inRun: false,
        lastRet: 0,
        lastIdle: false,
      });

    if (event === 0) {
      stats.entries++;
      stats.inRun = true;
      stats.enteredAt = Date.now();
    } else if (event === 1) {
      stats.exits++;
      stats.inRun = false;
      stats.lastRet = Number(ret) | 0;
      if ((Number(ret) | 0) === 0x10003) {
        stats.haltedExits++;
      } else {
        stats.otherExits++;
      }
      stats.exitedAt = Date.now();
    } else if (event === 2) {
      stats.schedules++;
      stats.scheduledAt = Date.now();
    } else if (event === 3) {
      stats.lastIdle = !!ret;
      if (ret) {
        stats.idleSchedules++;
      } else {
        stats.activeSchedules++;
      }
    } else if (event === 4) {
      stats.kicks++;
      stats.kickedAt = Date.now();
    } else if (event === 5) {
      stats.hostYields++;
      stats.hostYieldedAt = Date.now();
    } else if (event === 6) {
      stats.timerRuns++;
      if (ret) {
        stats.timerProgress++;
      }
      stats.timerRanAt = Date.now();
    } else if (event === 7) {
      stats.mainLoopPolls = (stats.mainLoopPolls || 0) + 1;
      stats.mainLoopPolledAt = Date.now();
    } else if (event === 8) {
      stats.dynamicCflagsChanges = (stats.dynamicCflagsChanges || 0) + 1;
      stats.dynamicCflags = Number(ret) >>> 0;
      stats.dynamicCflagsAt = Date.now();
    } else if (event === 9) {
      stats.hostEventWakes = (stats.hostEventWakes || 0) + 1;
      stats.hostEventWokeAt = Date.now();
    } else if (event === 10) {
      stats.quietSchedules = (stats.quietSchedules || 0) + 1;
      stats.quietScheduledAt = Date.now();
    } else if (event === 11) {
      stats.quietCpuSkips = (stats.quietCpuSkips || 0) + 1;
      stats.quietCpuSkippedAt = Date.now();
    } else if (event === 12) {
      stats.coalescedKicks = (stats.coalescedKicks || 0) + 1;
      stats.coalescedKickAt = Date.now();
    } else if (event === 13) {
      stats.guestTimerRuns = (stats.guestTimerRuns || 0) + 1;
      if (ret) {
        stats.guestTimerProgress = (stats.guestTimerProgress || 0) + 1;
      }
      stats.guestTimerRanAt = Date.now();
    } else if (event === 14) {
      stats.noGuestTimerCpuSkips = (stats.noGuestTimerCpuSkips || 0) + 1;
      stats.noGuestTimerCpuSkippedAt = Date.now();
    } else if (event === 15) {
      stats.noGuestTimerCpuHeartbeats =
        (stats.noGuestTimerCpuHeartbeats || 0) + 1;
      stats.noGuestTimerCpuHeartbeatAt = Date.now();
    } else if (event === 16) {
      stats.postInputHpetDeltaGuestTimerDrainDrained =
        (stats.postInputHpetDeltaGuestTimerDrainDrained || 0) + 1;
      stats.postInputHpetDeltaGuestTimerDrainRemaining = Number(ret) >>> 0;
      stats.postInputHpetDeltaGuestTimerDrainDrainedAt = Date.now();
    }

    let traceRecent = globalThis.__qemuWasm64TcgSchedRecentTraceEnabled;
    if (traceRecent === undefined) {
      const env = globalThis.__qemuWasm64Env || {};
      traceRecent = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_SCHED_RECENT_TRACE || ""));
      globalThis.__qemuWasm64TcgSchedRecentTraceEnabled = !!traceRecent;
      const limitRaw = Number(
        env.QEMU_WASM64_TCG_SCHED_RECENT_TRACE_LIMIT || 2048);
      globalThis.__qemuWasm64TcgSchedRecentTraceLimit =
        Number.isFinite(limitRaw) && limitRaw > 0
          ? Math.min(limitRaw | 0, 16384)
          : 2048;
    }
    if (traceRecent) {
      const recent = stats.recentSchedulerEvents ||
        (stats.recentSchedulerEvents = []);
      recent.push({
        event: Number(event) | 0,
        ret: Number(ret) | 0,
        at: Date.now(),
        entries: Number(stats.entries || 0),
        exits: Number(stats.exits || 0),
        schedules: Number(stats.schedules || 0),
        activeSchedules: Number(stats.activeSchedules || 0),
        idleSchedules: Number(stats.idleSchedules || 0),
        kicks: Number(stats.kicks || 0),
        hostYields: Number(stats.hostYields || 0),
        timerRuns: Number(stats.timerRuns || 0),
        timerProgress: Number(stats.timerProgress || 0),
        guestTimerRuns: Number(stats.guestTimerRuns || 0),
        guestTimerProgress: Number(stats.guestTimerProgress || 0),
        noGuestTimerCpuSkips: Number(stats.noGuestTimerCpuSkips || 0),
        noGuestTimerCpuHeartbeats:
          Number(stats.noGuestTimerCpuHeartbeats || 0),
        inRun: !!stats.inRun,
        lastIdle: !!stats.lastIdle,
        lastRet: Number(stats.lastRet || 0) | 0,
      });
      const limit = Number(globalThis.__qemuWasm64TcgSchedRecentTraceLimit ||
        2048);
      while (recent.length > limit) {
        recent.shift();
      }
    }
});

EM_JS(void, browser_tcg_js_clock_stats, (double host_ms, double virtual_ms), {
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    stats.hostClockMs = Number(host_ms);
    stats.virtualClockMs = Number(virtual_ms);
    if (stats.firstHostClockMs === undefined) {
      stats.firstHostClockMs = stats.hostClockMs;
      stats.firstVirtualClockMs = stats.virtualClockMs;
    }
    stats.hostClockDeltaMs = stats.hostClockMs - stats.firstHostClockMs;
    stats.virtualClockDeltaMs =
      stats.virtualClockMs - stats.firstVirtualClockMs;
});

EM_JS(void, browser_tcg_js_run_pc_trace,
      (uint64_t start_pc, uint64_t post_pc, int ret), {
    let enabled = globalThis.__qemuWasm64TcgRunPcTraceEnabled;
    if (enabled === undefined) {
      const env = globalThis.__qemuWasm64Env || {};
      enabled = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_RUN_PC_TRACE || ""));
      globalThis.__qemuWasm64TcgRunPcTraceEnabled = !!enabled;
      const limitRaw = Number(
        env.QEMU_WASM64_TCG_RUN_PC_TRACE_LIMIT || 4096);
      globalThis.__qemuWasm64TcgRunPcTraceLimit =
        Number.isFinite(limitRaw) && limitRaw > 0
          ? Math.min(limitRaw | 0, 32768)
          : 4096;
    }
    if (!enabled) {
      return;
    }

    const toNumber = value => typeof value === 'bigint' ? Number(value) : value;
    const toHex = (value, bits = 0) => {
      let raw = typeof value === 'bigint'
        ? value
        : BigInt(Math.trunc(toNumber(value)));
      if (bits > 0) {
        raw &= (1n << BigInt(bits)) - 1n;
      }
      return '0x' + raw.toString(16);
    };
    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const hpet = globalThis.__qemuWasm64HpetStats || {};
    const trace = stats.runPcTrace || (stats.runPcTrace = {
      total: 0,
      byStartPcHex: {},
      byPostPcHex: {},
      recent: [],
    });
    const startHex = toHex(start_pc, 64);
    const postHex = toHex(post_pc, 64);
    const sample = {
      startPc: Number(toNumber(start_pc)) >>> 0,
      startPcHex: startHex,
      postPc: Number(toNumber(post_pc)) >>> 0,
      postPcHex: postHex,
      ret: Number(ret) | 0,
      at: Date.now(),
      entries: Number(stats.entries || 0),
      exits: Number(stats.exits || 0),
      schedules: Number(stats.schedules || 0),
      activeSchedules: Number(stats.activeSchedules || 0),
      hostYields: Number(stats.hostYields || 0),
      timerProgress: Number(stats.timerProgress || 0),
      guestTimerProgress: Number(stats.guestTimerProgress || 0),
      hpetCallbacks: Number(hpet.callbacks || 0),
      hpetCallbackDelta:
        Number(hpet.minPeriodOverrideCallbackDelta || 0),
    };
    trace.total++;
    trace.byStartPcHex[startHex] = (trace.byStartPcHex[startHex] || 0) + 1;
    trace.byPostPcHex[postHex] = (trace.byPostPcHex[postHex] || 0) + 1;
    trace.recent.push(sample);
    const limit = Number(globalThis.__qemuWasm64TcgRunPcTraceLimit || 4096);
    while (trace.recent.length > limit) {
      trace.recent.shift();
    }
    trace.last = sample;
});

EM_JS(void, browser_tcg_js_late_pc_buckets,
      (uint64_t start_pc, uint64_t post_pc, int ret), {
    let enabled = globalThis.__qemuWasm64TcgLatePcBucketsEnabled;
    if (enabled === undefined) {
      const env = globalThis.__qemuWasm64Env || {};
      enabled = /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_TCG_LATE_PC_BUCKETS || ""));
      globalThis.__qemuWasm64TcgLatePcBucketsEnabled = !!enabled;
      const thresholdRaw = Number(
        env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_HPET_DELTA_THRESHOLD || 18);
      globalThis.__qemuWasm64TcgLatePcBucketsThreshold =
        Number.isFinite(thresholdRaw) && thresholdRaw > 0
          ? thresholdRaw
          : 18;
      const pageBitsRaw = Number(
        env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_PAGE_BITS || 12);
      globalThis.__qemuWasm64TcgLatePcBucketsPageBits =
        Number.isFinite(pageBitsRaw) && pageBitsRaw >= 8 && pageBitsRaw <= 20
          ? pageBitsRaw | 0
          : 12;
      const limitRaw = Number(
        env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_LIMIT || 128);
      globalThis.__qemuWasm64TcgLatePcBucketsLimit =
        Number.isFinite(limitRaw) && limitRaw > 0
          ? Math.min(limitRaw | 0, 4096)
          : 128;
      const recentLimitRaw = Number(
        env.QEMU_WASM64_TCG_LATE_PC_BUCKETS_RECENT_LIMIT || 64);
      globalThis.__qemuWasm64TcgLatePcBucketsRecentLimit =
        Number.isFinite(recentLimitRaw) && recentLimitRaw >= 0
          ? Math.min(recentLimitRaw | 0, 2048)
          : 64;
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
      Number(globalThis.__qemuWasm64TcgLatePcBucketsThreshold || 18);
    if (hpetDelta < threshold) {
      return;
    }

    const pageBits =
      Number(globalThis.__qemuWasm64TcgLatePcBucketsPageBits || 12) | 0;
    const pageMaskBits = BigInt(pageBits);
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
    const toPageHex = value => {
      const raw = toRawU64(value);
      return '0x' + ((raw >> pageMaskBits) << pageMaskBits).toString(16);
    };
    const toHex = value => '0x' + toRawU64(value).toString(16);
    const inc = (obj, key, limit) => {
      if (obj[key] === undefined && Object.keys(obj).length >= limit) {
        obj.__other__ = (obj.__other__ || 0) + 1;
        return;
      }
      obj[key] = (obj[key] || 0) + 1;
    };

    const stats = globalThis.__qemuWasm64TcgStats ||
      (globalThis.__qemuWasm64TcgStats = {});
    const buckets = stats.latePcBuckets || (stats.latePcBuckets = {
      total: 0,
      threshold,
      pageBits,
      byStartPage: {},
      byPostPage: {},
      byPair: {},
      byRet: {},
      byHpetDelta: {},
      recent: [],
    });
    const limit =
      Number(globalThis.__qemuWasm64TcgLatePcBucketsLimit || 128) | 0;
    const recentLimit =
      Number(globalThis.__qemuWasm64TcgLatePcBucketsRecentLimit || 64) | 0;
    const startPage = toPageHex(start_pc);
    const postPage = toPageHex(post_pc);
    const pair = startPage + '->' + postPage;
    const retKey = String(Number(ret) | 0);
    const deltaKey = String(hpetDelta);

    buckets.total++;
    buckets.threshold = threshold;
    buckets.pageBits = pageBits;
    buckets.lastAt = now;
    buckets.lastHpetDelta = hpetDelta;
    if (buckets.firstAt === undefined) {
      buckets.firstAt = now;
      buckets.firstHpetDelta = hpetDelta;
    }
    inc(buckets.byStartPage, startPage, limit);
    inc(buckets.byPostPage, postPage, limit);
    inc(buckets.byPair, pair, limit);
    inc(buckets.byRet, retKey, limit);
    inc(buckets.byHpetDelta, deltaKey, limit);
    if (recentLimit > 0) {
      buckets.recent.push({
        at: now,
        hpetDelta,
        startPcHex: toHex(start_pc),
        postPcHex: toHex(post_pc),
        startPage,
        postPage,
        ret: Number(ret) | 0,
        entries: Number(stats.entries || 0),
        timerProgress: Number(stats.timerProgress || 0),
        guestTimerProgress: Number(stats.guestTimerProgress || 0),
      });
      while (buckets.recent.length > recentLimit) {
        buckets.recent.shift();
      }
    }
});
#else
static void browser_tcg_js_yield(void)
{
}

static void browser_tcg_js_stats(int event, int ret)
{
}

static void browser_tcg_js_clock_stats(double host_ms, double virtual_ms)
{
}

static void browser_tcg_js_run_pc_trace(uint64_t start_pc, uint64_t post_pc,
                                        int ret)
{
}

static void browser_tcg_js_late_pc_buckets(uint64_t start_pc,
                                           uint64_t post_pc, int ret)
{
}
#endif

static void browser_tcg_schedule(void)
{
    if (browser_tcg_bh) {
        browser_tcg_js_stats(2, 0);
        qemu_bh_schedule(browser_tcg_bh);
    }
}

#ifdef __EMSCRIPTEN__
void EMSCRIPTEN_KEEPALIVE qemu_wasm64_browser_tcg_host_wake(void)
{
    browser_tcg_js_stats(9, 0);
    browser_tcg_schedule();
}
#endif

static void browser_tcg_timer_fn(void *opaque)
{
    browser_tcg_schedule();
}

static void browser_tcg_schedule_next_slice(bool idle)
{
    uint32_t delay_ms = idle ? browser_tcg_idle_delay_ms() :
                               browser_tcg_effective_active_delay_ms();

    browser_tcg_js_stats(3, idle ? 1 : 0);
    if (delay_ms == 0) {
        if (browser_tcg_zero_delay_timer() && browser_tcg_timer) {
            timer_mod(browser_tcg_timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME));
            return;
        }
        browser_tcg_schedule();
        return;
    }
    if (browser_tcg_timer) {
        timer_mod(browser_tcg_timer,
                  qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + delay_ms);
    } else {
        browser_tcg_schedule();
    }
}

static bool browser_tcg_mark_thread_kicked(CPUState *cpu)
{
    if (qatomic_read(&cpu->thread_kicked)) {
        return false;
    }
    qatomic_set(&cpu->thread_kicked, true);
    return true;
}

static void browser_tcg_clear_thread_kicked_all(void)
{
    CPUState *cpu;

    CPU_FOREACH(cpu) {
        qatomic_set(&cpu->thread_kicked, false);
    }
}

void browser_tcg_kick_vcpu_thread(CPUState *cpu)
{
    CPUState *iter;
    bool scheduled = false;

    if (cpu) {
        if (browser_tcg_mark_thread_kicked(cpu)) {
            tcg_kick_vcpu_thread(cpu);
            scheduled = true;
        } else if (browser_tcg_should_schedule_duplicate_kick()) {
            browser_tcg_js_stats(12, 0);
            scheduled = true;
        }
    } else {
        CPU_FOREACH(iter) {
            if (browser_tcg_mark_thread_kicked(iter)) {
                tcg_kick_vcpu_thread(iter);
                scheduled = true;
            } else if (browser_tcg_should_schedule_duplicate_kick()) {
                browser_tcg_js_stats(12, 0);
                scheduled = true;
            }
        }
    }
    if (scheduled) {
        browser_tcg_js_stats(4, 0);
        browser_tcg_schedule();
    }
}

static CPUState *browser_tcg_pick_cpu(void)
{
    CPUState *start = browser_tcg_next_cpu ?: first_cpu;
    CPUState *cpu = start;

    if (!cpu) {
        return NULL;
    }

    do {
        browser_tcg_next_cpu = CPU_NEXT(cpu) ?: first_cpu;

        current_cpu = cpu;
        qemu_process_cpu_events_common(cpu);

        if (cpu->unplug && !cpu_can_run(cpu)) {
            tcg_cpu_destroy(cpu);
        } else if (cpu_can_run(cpu) && cpu_work_list_empty(cpu)) {
            return cpu;
        }

        cpu = browser_tcg_next_cpu;
    } while (cpu && cpu != start);

    current_cpu = NULL;
    return NULL;
}

static int browser_tcg_run_cpu(CPUState *cpu)
{
    int ret;
    uint32_t preserved_cflags;
    uint32_t dynamic_cflags;
    uint32_t next_cflags;
    uint64_t start_pc = 0;
    uint64_t post_pc = 0;

    dynamic_cflags = browser_tcg_effective_dynamic_cflags();
    preserved_cflags = cpu->tcg_cflags &
        ~(CF_COUNT_MASK | CF_NO_GOTO_TB | CF_NO_GOTO_PTR);
    next_cflags = preserved_cflags | dynamic_cflags;
    if (cpu->tcg_cflags != next_cflags) {
        cpu->tcg_cflags = next_cflags;
        cpu->cflags_next_tb = -1;
        browser_tcg_js_stats(8, next_cflags);
    }

    qatomic_set(&cpu->exit_request, false);
    current_cpu = cpu;
    qemu_clock_enable(QEMU_CLOCK_VIRTUAL,
                      (cpu->singlestep_enabled & SSTEP_NOTIMER) == 0);

    if (cpu->cc->get_pc) {
        start_pc = cpu->cc->get_pc(cpu);
    }
    browser_tcg_js_post873_timer_handoff(6, 0, 0, 0, start_pc, 0, 0);
    browser_tcg_js_stats(0, 0);
    bql_unlock();
    replay_mutex_unlock();
    ret = tcg_cpu_exec(cpu);
    replay_mutex_lock();
    bql_lock();
    browser_tcg_js_stats(1, ret);
    if (cpu->cc->get_pc) {
        post_pc = cpu->cc->get_pc(cpu);
    }
    browser_tcg_js_post873_timer_handoff(7, 0, 0, 0, start_pc, post_pc, ret);
    browser_tcg_js_run_pc_trace(start_pc, post_pc, ret);
    browser_tcg_js_late_pc_buckets(start_pc, post_pc, ret);

    switch (ret) {
    case EXCP_DEBUG:
        cpu_handle_guest_debug(cpu);
        break;
    case EXCP_ATOMIC:
        bql_unlock();
        replay_mutex_unlock();
        cpu_exec_step_atomic(cpu);
        replay_mutex_lock();
        bql_lock();
        break;
    default:
        break;
    }

    current_cpu = NULL;
    return ret;
}

static void browser_tcg_bh_fn(void *opaque)
{
    CPUState *cpu = NULL;
    int ret = EXCP_HALTED;
    bool idle = true;
    bool do_host_yield = false;
    bool quiet_cpu_skip = false;
    bool no_guest_timer_cpu_skip = false;
    bool no_guest_timer_cpu_heartbeat = false;
    bool timer_progress;
    bool guest_timer_progress;
    uint32_t late_guest_timer_drain_remaining = 0;
    uint32_t slices = browser_tcg_effective_slices_per_bh();
    uint32_t i;

    if (browser_tcg_bh_active) {
        return;
    }
    if (!runstate_is_running()) {
        browser_tcg_clear_thread_kicked_all();
        return;
    }

    browser_tcg_bh_active = true;
    browser_tcg_js_clock_stats(
        (double)get_clock() / SCALE_MS,
        (double)qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) / SCALE_MS);

    for (i = 0; i < slices && runstate_is_running(); i++) {
        cpu = NULL;
        no_guest_timer_cpu_skip = false;
        no_guest_timer_cpu_heartbeat = false;
        browser_tcg_js_post873_timer_handoff(
            0, i, late_guest_timer_drain_remaining, 0, 0, 0, ret);
        timer_progress = browser_tcg_run_due_timers(&guest_timer_progress);
        browser_tcg_js_stats(6, timer_progress ? 1 : 0);
        browser_tcg_js_stats(13, guest_timer_progress ? 1 : 0);
        browser_tcg_js_post873_timer_handoff(
            1, timer_progress ? 1 : 0, guest_timer_progress ? 1 : 0,
            late_guest_timer_drain_remaining, 0, 0, ret);
        if (guest_timer_progress) {
            late_guest_timer_drain_remaining = MAX(
                late_guest_timer_drain_remaining,
                browser_tcg_js_hpet_delta_guest_timer_drain_slices());
        }
        if (guest_timer_progress &&
            browser_tcg_js_hpet_delta_guest_timer_yield_active()) {
            browser_tcg_js_post873_timer_handoff(
                2, timer_progress ? 1 : 0, guest_timer_progress ? 1 : 0,
                late_guest_timer_drain_remaining, 0, 0, ret);
            idle = false;
            do_host_yield = true;
            break;
        }
#ifdef CONFIG_BROWSER_CANVAS
        browser_canvas_drain_pending_input();
#endif
        quiet_cpu_skip = browser_tcg_should_skip_quiet_cpu();
        if (quiet_cpu_skip) {
            browser_tcg_js_stats(11, 0);
            browser_tcg_js_post873_timer_handoff(3, 0, 0, 0, 0, 0, ret);
            ret = EXCP_HALTED;
            idle = false;
        } else if (browser_tcg_should_skip_no_guest_timer_cpu(
                       guest_timer_progress,
                       &no_guest_timer_cpu_heartbeat)) {
            browser_tcg_js_stats(14, 0);
            browser_tcg_js_post873_timer_handoff(
                4, no_guest_timer_cpu_heartbeat ? 1 : 0,
                guest_timer_progress ? 1 : 0,
                late_guest_timer_drain_remaining, 0, 0, ret);
            no_guest_timer_cpu_skip = true;
            ret = EXCP_HALTED;
            idle = false;
        } else {
            if (no_guest_timer_cpu_heartbeat) {
                browser_tcg_js_stats(15, 0);
            }
            cpu = browser_tcg_pick_cpu();
            if (!cpu) {
                ret = EXCP_HALTED;
                idle = true;
                browser_tcg_js_post873_timer_handoff(
                    5, no_guest_timer_cpu_heartbeat ? 1 : 0,
                    guest_timer_progress ? 1 : 0,
                    late_guest_timer_drain_remaining, 0, 0, ret);
            } else {
                ret = browser_tcg_run_cpu(cpu);
                timer_progress = browser_tcg_run_due_timers(
                    &guest_timer_progress);
                browser_tcg_js_stats(6, timer_progress ? 1 : 0);
                browser_tcg_js_stats(13, guest_timer_progress ? 1 : 0);
                browser_tcg_js_post873_timer_handoff(
                    8, timer_progress ? 1 : 0, guest_timer_progress ? 1 : 0,
                    late_guest_timer_drain_remaining, 0, 0, ret);
                if (guest_timer_progress) {
                    late_guest_timer_drain_remaining = MAX(
                        late_guest_timer_drain_remaining,
                        browser_tcg_js_hpet_delta_guest_timer_drain_slices());
                }
                idle = ret == EXCP_HALTED || all_cpu_threads_idle();
                if (guest_timer_progress &&
                    browser_tcg_js_hpet_delta_guest_timer_yield_active()) {
                    browser_tcg_js_post873_timer_handoff(
                        9, timer_progress ? 1 : 0,
                        guest_timer_progress ? 1 : 0,
                        late_guest_timer_drain_remaining, 0, 0, ret);
                    idle = false;
                    do_host_yield = true;
                    break;
                }
                if (!idle &&
                    browser_tcg_js_pc56867d0_exact_host_yield_active()) {
                    browser_tcg_js_post873_timer_handoff(
                        10, 0, 0, late_guest_timer_drain_remaining,
                        0, 0, ret);
                    do_host_yield = true;
                    break;
                }
            }
        }
        if (!quiet_cpu_skip && !no_guest_timer_cpu_skip && !cpu) {
            ret = EXCP_HALTED;
            idle = true;
        }

        if (!idle && !quiet_cpu_skip && !no_guest_timer_cpu_skip &&
            late_guest_timer_drain_remaining > 0) {
            late_guest_timer_drain_remaining--;
            browser_tcg_js_stats(16, late_guest_timer_drain_remaining);
            browser_tcg_js_post873_timer_handoff(
                11, timer_progress ? 1 : 0, guest_timer_progress ? 1 : 0,
                late_guest_timer_drain_remaining, 0, 0, ret);
        } else if (browser_tcg_should_host_yield(idle)) {
            do_host_yield = true;
            break;
        }
        if (browser_tcg_should_main_loop_poll()) {
            browser_tcg_js_stats(7, 0);
            main_loop_wait(true);
        }
        if (idle) {
            break;
        }
    }

    browser_tcg_bh_active = false;
    browser_tcg_js_clock_stats(
        (double)get_clock() / SCALE_MS,
        (double)qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) / SCALE_MS);

    if (runstate_is_running()) {
        if (do_host_yield) {
            browser_tcg_js_stats(5, 0);
            browser_tcg_js_yield();
        }
        if (quiet_cpu_skip) {
            browser_tcg_js_stats(10, 0);
        }
        browser_tcg_schedule_next_slice(idle);
    }
}

void browser_tcg_start_vcpu_thread(CPUState *cpu)
{
    uint32_t cflags;

    g_assert(tcg_enabled());
    tcg_cpu_init_cflags(cpu, false);

    cflags = browser_tcg_effective_dynamic_cflags();
    tcg_cflags_set(cpu, cflags);

    if (!browser_tcg_registered) {
        browser_tcg_registered = true;
        browser_tcg_halt_cond = cpu->halt_cond;
        browser_tcg_cpu_thread = cpu->thread;
        browser_tcg_next_cpu = cpu;

        tcg_register_thread();
        qemu_thread_get_self(cpu->thread);
        browser_tcg_bh = qemu_bh_new(browser_tcg_bh_fn, NULL);
        browser_tcg_timer = timer_new_ms(QEMU_CLOCK_REALTIME,
                                         browser_tcg_timer_fn, NULL);
    } else {
        g_free(cpu->thread);
        qemu_cond_destroy(cpu->halt_cond);
        g_free(cpu->halt_cond);
        cpu->thread = browser_tcg_cpu_thread;
        cpu->halt_cond = browser_tcg_halt_cond;
    }

    cpu->thread_id = qemu_get_thread_id();
    cpu->neg.can_do_io = true;
    cpu_thread_signal_created(cpu);
    qemu_guest_random_seed_thread_part2(cpu->random_seed);
}
