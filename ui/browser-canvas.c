/*
 * QEMU dedicated-worker browser canvas display backend
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "ui/console.h"
#include "ui/input.h"

#include <emscripten.h>
#include <emscripten/em_js.h>

enum {
    BROWSER_INPUT_POINTER = 1,
    BROWSER_INPUT_KEY = 2,
    BROWSER_INPUT_WHEEL = 3,
};

enum {
    BROWSER_POINTER_MOVE = 0,
    BROWSER_POINTER_DOWN = 1,
    BROWSER_POINTER_UP = 2,
};

typedef struct BrowserCanvasConsole {
    DisplayChangeListener dcl;
    DisplaySurface *surface;
    uint32_t button_state;
    uint32_t mouse_events;
    int last_mouse_x;
    int last_mouse_y;
    bool have_last_mouse;
    bool selected_absolute_mouse;
    bool selected_relative_mouse;
    bool registered;
    QEMUTimer *retry_timer;
} BrowserCanvasConsole;

static BrowserCanvasConsole *browser_canvas_active;

void browser_canvas_drain_pending_input(void);

EM_JS(int32_t, browser_canvas_js_int_env, (const char *name), {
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

static int browser_canvas_input_drain_limit(void)
{
    static gsize initialized;
    static int limit;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_INPUT_DRAIN_LIMIT");
        int32_t js_value = browser_canvas_js_int_env(
            "QEMU_WASM64_INPUT_DRAIN_LIMIT");
        gint64 parsed = 0;

        /*
         * Browser pointer down/up events can arrive while the worker is busy
         * in TCG.  Draining the whole queue in one pass collapses a click into
         * a zero-duration guest button state, so keep one event per slice by
         * default and allow explicit tuning for bulk input tests.
         */
        limit = 1;
        if (js_value >= 1 && js_value <= 256) {
            limit = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 1 && parsed <= 256) {
                limit = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return limit;
}

static uint64_t browser_canvas_refresh_interval_ms(void)
{
    static gsize initialized;
    static uint64_t interval_ms;

    if (g_once_init_enter(&initialized)) {
        const char *env = g_getenv("QEMU_WASM64_DISPLAY_REFRESH_INTERVAL_MS");
        int32_t js_value = browser_canvas_js_int_env(
            "QEMU_WASM64_DISPLAY_REFRESH_INTERVAL_MS");
        gint64 parsed = 0;

        interval_ms = 0;
        if (js_value >= 0 && js_value <= 10000) {
            interval_ms = js_value;
        } else if (env && *env) {
            parsed = g_ascii_strtoll(env, NULL, 10);
            if (parsed >= 0 && parsed <= 10000) {
                interval_ms = parsed;
            }
        }
        g_once_init_leave(&initialized, 1);
    }
    return interval_ms;
}

EM_JS(void, browser_canvas_js_registration_stats, (int event), {
    const stats = globalThis.__qemuWasm64CanvasRegistration ||
      (globalThis.__qemuWasm64CanvasRegistration = {
        attempts: 0,
        noConsole: 0,
        noGraphic: 0,
        registered: 0,
      });
    if (event === 0) {
      stats.attempts++;
    } else if (event === 1) {
      stats.noConsole++;
    } else if (event === 2) {
      stats.registered++;
    } else if (event === 3) {
      stats.noGraphic++;
    }
    stats.updatedAt = Date.now();
});

EM_JS(void, browser_canvas_js_event_stats,
      (int event, int width, int height, int x, int y, int w, int h), {
    const stats = globalThis.__qemuWasm64CanvasEvents ||
      (globalThis.__qemuWasm64CanvasEvents = {
        switchCalls: 0,
        updateCalls: 0,
        refreshCalls: 0,
        drawCalls: 0,
        drawSkipped: 0,
        placeholderSkips: 0,
        invalidSkips: 0,
        last: null,
      });
    if (event === 0) {
      stats.switchCalls++;
    } else if (event === 1) {
      stats.updateCalls++;
    } else if (event === 2) {
      stats.refreshCalls++;
    } else if (event === 3) {
      stats.drawCalls++;
    } else if (event === 4) {
      stats.drawSkipped++;
      stats.placeholderSkips++;
    } else if (event === 5) {
      stats.drawSkipped++;
      stats.invalidSkips++;
    }
    stats.last = { event, width, height, x, y, w, h };
    stats.updatedAt = Date.now();
});

static QKeyCode browser_canvas_key_to_qcode(const char *code)
{
    if (g_str_has_prefix(code, "Key") && code[3] && !code[4]) {
        switch (code[3]) {
        case 'A': return Q_KEY_CODE_A;
        case 'B': return Q_KEY_CODE_B;
        case 'C': return Q_KEY_CODE_C;
        case 'D': return Q_KEY_CODE_D;
        case 'E': return Q_KEY_CODE_E;
        case 'F': return Q_KEY_CODE_F;
        case 'G': return Q_KEY_CODE_G;
        case 'H': return Q_KEY_CODE_H;
        case 'I': return Q_KEY_CODE_I;
        case 'J': return Q_KEY_CODE_J;
        case 'K': return Q_KEY_CODE_K;
        case 'L': return Q_KEY_CODE_L;
        case 'M': return Q_KEY_CODE_M;
        case 'N': return Q_KEY_CODE_N;
        case 'O': return Q_KEY_CODE_O;
        case 'P': return Q_KEY_CODE_P;
        case 'Q': return Q_KEY_CODE_Q;
        case 'R': return Q_KEY_CODE_R;
        case 'S': return Q_KEY_CODE_S;
        case 'T': return Q_KEY_CODE_T;
        case 'U': return Q_KEY_CODE_U;
        case 'V': return Q_KEY_CODE_V;
        case 'W': return Q_KEY_CODE_W;
        case 'X': return Q_KEY_CODE_X;
        case 'Y': return Q_KEY_CODE_Y;
        case 'Z': return Q_KEY_CODE_Z;
        }
    }

    if (g_str_has_prefix(code, "Digit") && code[5] && !code[6]) {
        switch (code[5]) {
        case '0': return Q_KEY_CODE_0;
        case '1': return Q_KEY_CODE_1;
        case '2': return Q_KEY_CODE_2;
        case '3': return Q_KEY_CODE_3;
        case '4': return Q_KEY_CODE_4;
        case '5': return Q_KEY_CODE_5;
        case '6': return Q_KEY_CODE_6;
        case '7': return Q_KEY_CODE_7;
        case '8': return Q_KEY_CODE_8;
        case '9': return Q_KEY_CODE_9;
        }
    }

    if (g_str_has_prefix(code, "F")) {
        int fnum = atoi(code + 1);

        switch (fnum) {
        case 1: return Q_KEY_CODE_F1;
        case 2: return Q_KEY_CODE_F2;
        case 3: return Q_KEY_CODE_F3;
        case 4: return Q_KEY_CODE_F4;
        case 5: return Q_KEY_CODE_F5;
        case 6: return Q_KEY_CODE_F6;
        case 7: return Q_KEY_CODE_F7;
        case 8: return Q_KEY_CODE_F8;
        case 9: return Q_KEY_CODE_F9;
        case 10: return Q_KEY_CODE_F10;
        case 11: return Q_KEY_CODE_F11;
        case 12: return Q_KEY_CODE_F12;
        }
    }

    if (!strcmp(code, "Enter")) {
        return Q_KEY_CODE_RET;
    } else if (!strcmp(code, "Escape")) {
        return Q_KEY_CODE_ESC;
    } else if (!strcmp(code, "Backspace")) {
        return Q_KEY_CODE_BACKSPACE;
    } else if (!strcmp(code, "Tab")) {
        return Q_KEY_CODE_TAB;
    } else if (!strcmp(code, "Space")) {
        return Q_KEY_CODE_SPC;
    } else if (!strcmp(code, "Minus")) {
        return Q_KEY_CODE_MINUS;
    } else if (!strcmp(code, "Equal")) {
        return Q_KEY_CODE_EQUAL;
    } else if (!strcmp(code, "BracketLeft")) {
        return Q_KEY_CODE_BRACKET_LEFT;
    } else if (!strcmp(code, "BracketRight")) {
        return Q_KEY_CODE_BRACKET_RIGHT;
    } else if (!strcmp(code, "Backslash")) {
        return Q_KEY_CODE_BACKSLASH;
    } else if (!strcmp(code, "Semicolon")) {
        return Q_KEY_CODE_SEMICOLON;
    } else if (!strcmp(code, "Quote")) {
        return Q_KEY_CODE_APOSTROPHE;
    } else if (!strcmp(code, "Backquote")) {
        return Q_KEY_CODE_GRAVE_ACCENT;
    } else if (!strcmp(code, "Comma")) {
        return Q_KEY_CODE_COMMA;
    } else if (!strcmp(code, "Period")) {
        return Q_KEY_CODE_DOT;
    } else if (!strcmp(code, "Slash")) {
        return Q_KEY_CODE_SLASH;
    } else if (!strcmp(code, "ArrowUp")) {
        return Q_KEY_CODE_UP;
    } else if (!strcmp(code, "ArrowDown")) {
        return Q_KEY_CODE_DOWN;
    } else if (!strcmp(code, "ArrowLeft")) {
        return Q_KEY_CODE_LEFT;
    } else if (!strcmp(code, "ArrowRight")) {
        return Q_KEY_CODE_RIGHT;
    } else if (!strcmp(code, "Home")) {
        return Q_KEY_CODE_HOME;
    } else if (!strcmp(code, "End")) {
        return Q_KEY_CODE_END;
    } else if (!strcmp(code, "PageUp")) {
        return Q_KEY_CODE_PGUP;
    } else if (!strcmp(code, "PageDown")) {
        return Q_KEY_CODE_PGDN;
    } else if (!strcmp(code, "Insert")) {
        return Q_KEY_CODE_INSERT;
    } else if (!strcmp(code, "Delete")) {
        return Q_KEY_CODE_DELETE;
    } else if (!strcmp(code, "ShiftLeft")) {
        return Q_KEY_CODE_SHIFT;
    } else if (!strcmp(code, "ShiftRight")) {
        return Q_KEY_CODE_SHIFT_R;
    } else if (!strcmp(code, "ControlLeft")) {
        return Q_KEY_CODE_CTRL;
    } else if (!strcmp(code, "ControlRight")) {
        return Q_KEY_CODE_CTRL_R;
    } else if (!strcmp(code, "AltLeft")) {
        return Q_KEY_CODE_ALT;
    } else if (!strcmp(code, "AltRight")) {
        return Q_KEY_CODE_ALT_R;
    } else if (!strcmp(code, "MetaLeft")) {
        return Q_KEY_CODE_META_L;
    } else if (!strcmp(code, "MetaRight")) {
        return Q_KEY_CODE_META_R;
    } else if (!strcmp(code, "CapsLock")) {
        return Q_KEY_CODE_CAPS_LOCK;
    }

    return Q_KEY_CODE__MAX;
}

static void browser_canvas_try_register(void *opaque)
{
    BrowserCanvasConsole *bcc = opaque;
    QemuConsole *con;

    if (bcc->registered) {
        return;
    }

    browser_canvas_js_registration_stats(0);
    con = qemu_console_lookup_default();
    if (!con) {
        browser_canvas_js_registration_stats(1);
        timer_mod(bcc->retry_timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + 10);
        return;
    }
    if (!qemu_console_is_graphic(con)) {
        browser_canvas_js_registration_stats(3);
        timer_mod(bcc->retry_timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + 10);
        return;
    }

    bcc->dcl.con = con;
    bcc->dcl.update_interval = browser_canvas_refresh_interval_ms();
    register_displaychangelistener(&bcc->dcl);
    bcc->registered = true;
    browser_canvas_js_registration_stats(2);

    if (bcc->retry_timer) {
        timer_del(bcc->retry_timer);
        timer_free(bcc->retry_timer);
        bcc->retry_timer = NULL;
    }
}

static void browser_canvas_retry_cb(void *opaque)
{
    browser_canvas_try_register(opaque);
}

static int browser_canvas_clamp(int value, int min, int max)
{
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

static uint32_t browser_canvas_dom_button_mask(int button)
{
    switch (button) {
    case 0:
        return 1;
    case 1:
        return 4;
    case 2:
        return 2;
    case 3:
        return 8;
    case 4:
        return 16;
    default:
        return 0;
    }
}

EM_JS(int, browser_canvas_js_pop_input,
      (int *type_out, int *kind_out, int *x_out, int *y_out,
       int *button_out, int *buttons_out, int *down_out,
       double *dx_out, double *dy_out, char *code_out, int code_cap), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const queue = globalThis.__qemuWasm64InputQueue || [];
    if (!queue.length) {
      return 0;
    }

    const env = globalThis.__qemuWasm64Env || {};
    const deferMoveMs =
      Number(env.QEMU_WASM64_INPUT_DEFER_MOVE_BEFORE_BUTTON_MS || 0);
    const skipMoveBeforeButton =
      /^(1|true|on|yes)$/i.test(String(
        env.QEMU_WASM64_INPUT_SKIP_MOVE_BEFORE_BUTTON || ""));
    const minButtonHoldMsRaw =
      Number(env.QEMU_WASM64_INPUT_MIN_BUTTON_HOLD_MS || 0);
    const minButtonHoldMs =
      Number.isFinite(minButtonHoldMsRaw) && minButtonHoldMsRaw > 0 ?
        Math.min(minButtonHoldMsRaw, 5000) : 0;
    const holdState = globalThis.__qemuWasm64InputHoldState ||
      (globalThis.__qemuWasm64InputHoldState = {});
    let ev = queue[0] || {};
    if (ev.type === 1 && ev.kind === 0) {
      let buttonIndex = -1;
      for (let i = 1; i < queue.length; i++) {
        const next = queue[i] || {};
        if (next.type !== 1) {
          break;
        }
        if (next.kind === 1 || next.kind === 2) {
          buttonIndex = i;
          break;
        }
      }
      if (buttonIndex > 0 && skipMoveBeforeButton) {
        queue.splice(0, buttonIndex);
        ev = queue.shift() || {};
      } else if (Number.isFinite(deferMoveMs) && deferMoveMs > 0 &&
                 Date.now() - Number(ev.at || 0) < deferMoveMs) {
        return 0;
      } else {
        ev = queue.shift() || {};
      }
    } else {
      ev = queue.shift() || {};
    }
    if (minButtonHoldMs > 0 && ev.type === 1 && ev.kind === 2) {
      const key = String(Number(ev.button) | 0);
      const downAt = Number(holdState[key] || 0);
      if (downAt > 0 && Date.now() - downAt < minButtonHoldMs) {
        queue.unshift(ev);
        return 0;
      }
      delete holdState[key];
    }
    if (minButtonHoldMs > 0 && ev.type === 1 && ev.kind === 1) {
      holdState[String(Number(ev.button) | 0)] = Date.now();
    }
    const typePtr = pn(type_out);
    const kindPtr = pn(kind_out);
    const xPtr = pn(x_out);
    const yPtr = pn(y_out);
    const buttonPtr = pn(button_out);
    const buttonsPtr = pn(buttons_out);
    const downPtr = pn(down_out);
    const dxPtr = pn(dx_out);
    const dyPtr = pn(dy_out);
    const codePtr = pn(code_out);
    const cap = Math.max(0, Number(code_cap) | 0);
    const code = String(ev.code || "");

    HEAP32[Math.floor(typePtr / 4)] = ev.type | 0;
    HEAP32[Math.floor(kindPtr / 4)] = ev.kind | 0;
    HEAP32[Math.floor(xPtr / 4)] = ev.x | 0;
    HEAP32[Math.floor(yPtr / 4)] = ev.y | 0;
    HEAP32[Math.floor(buttonPtr / 4)] = ev.button | 0;
    HEAP32[Math.floor(buttonsPtr / 4)] = ev.buttons | 0;
    HEAP32[Math.floor(downPtr / 4)] = ev.down ? 1 : 0;
    HEAPF64[Math.floor(dxPtr / 8)] = Number(ev.deltaX || 0);
    HEAPF64[Math.floor(dyPtr / 8)] = Number(ev.deltaY || 0);
    if (cap > 0) {
      const n = Math.min(cap - 1, code.length);
      for (let i = 0; i < n; i++) {
        HEAPU8[codePtr + i] = code.charCodeAt(i) & 0xff;
      }
      HEAPU8[codePtr + n] = 0;
    }

    const stats = globalThis.__qemuWasm64InputStats ||
      (globalThis.__qemuWasm64InputStats = { queued: 0, drained: 0 });
    stats.queued = queue.length;
    stats.drained = (stats.drained || 0) + 1;
    stats.last = ev;
    stats.updatedAt = Date.now();
    return 1;
});

EM_JS(void, browser_canvas_js_publish_input_stats,
      (int mouse_events), {
    const stats = globalThis.__qemuWasm64InputStats ||
      (globalThis.__qemuWasm64InputStats = {});
    stats.mouseEvents = Number(mouse_events);
    stats.queued = (globalThis.__qemuWasm64InputQueue || []).length;
    stats.updatedAt = Date.now();
    if (typeof postMessage === 'function') {
      postMessage({ type: 'stats', stats: { input: stats } });
    }
});

EM_JS(void, browser_canvas_js_publish_drain_stats, (int limit, int drained), {
    const stats = globalThis.__qemuWasm64InputStats ||
      (globalThis.__qemuWasm64InputStats = {});
    stats.drainCalls = (stats.drainCalls || 0) + 1;
    stats.lastDrainLimit = Number(limit);
    stats.lastDrainCount = Number(drained);
    stats.queued = (globalThis.__qemuWasm64InputQueue || []).length;
    stats.updatedAt = Date.now();
});

EM_JS(void, browser_canvas_js_update,
      (uint8_t *surface, int width, int height, int stride, int format,
       int x, int y, int w, int h), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const ptr = pn(surface);
    const canvas = globalThis.__qemuWasm64DisplayCanvas;
    if (!canvas) {
      if (!globalThis.__qemuWasm64CanvasMissingReported &&
          typeof postMessage === 'function') {
        globalThis.__qemuWasm64CanvasMissingReported = true;
        postMessage({
          type: 'error',
          message: 'browser-canvas requires a transferred OffscreenCanvas',
        });
      }
      return;
    }

    const state = globalThis.__qemuWasm64CanvasState || {};
    globalThis.__qemuWasm64CanvasState = state;

    let ctx = state.ctx;
    if (state.canvas !== canvas || !ctx) {
      ctx = canvas.getContext('2d', { alpha: false });
      state.canvas = canvas;
      state.ctx = ctx;
      state.imageDataCache = new Map();
    }
    if (!ctx) {
      return;
    }

    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
      state.imageDataCache = new Map();
      if (typeof postMessage === 'function') {
        postMessage({ type: 'display.resize', width, height });
      }
    }

    if (!globalThis.__qemuWasm64CanvasStats ||
        globalThis.__qemuWasm64CanvasStats.version !== 2) {
      globalThis.__qemuWasm64CanvasStats = {
        version: 2,
        calls: 0,
        pixels: 0,
        convertMs: 0,
        putMs: 0,
        totalMs: 0,
        maxMs: 0,
        maxPixels: 0,
        last: null,
        recent: [],
        updatedAt: 0,
      };
    }

    const drawStart = performance.now();
    const src = HEAPU8;
    const src32 = HEAPU32;
    const pixels = w * h;
    const cacheKey = String(w) + 'x' + String(h);
    let cache = state.imageDataCache;
    if (!cache) {
      cache = new Map();
      state.imageDataCache = cache;
    }
    let cached = cache.get(cacheKey);
    if (!cached) {
      const imageData = ctx.createImageData(w, h);
      cached = {
        imageData,
        rgba: imageData.data,
        dst32: new Uint32Array(imageData.data.buffer),
      };
      cache.set(cacheKey, cached);
      if (cache.size > 16) {
        cache.delete(cache.keys().next().value);
      }
    }

    const rgba = cached.rgba;
    const dst32 = cached.dst32;
    const aligned32 = (ptr % 4) === 0 && (stride % 4) === 0;
    const convertStart = performance.now();
    if (aligned32) {
      let dst = 0;
      for (let row = 0; row < h; row++) {
        let off = Math.floor((ptr + (y + row) * stride + x * 4) / 4);
        for (let col = 0; col < w; col++, off++) {
          const pixel = src32[off];
          dst32[dst++] = 0xff000000 |
            ((pixel >>> 16) & 0x000000ff) |
            (pixel & 0x0000ff00) |
            ((pixel & 0x000000ff) << 16);
        }
      }
    } else {
      let dst = 0;
      for (let row = 0; row < h; row++) {
        let off = ptr + (y + row) * stride + x * 4;
        for (let col = 0; col < w; col++, off += 4) {
          rgba[dst++] = src[off + 2];
          rgba[dst++] = src[off + 1];
          rgba[dst++] = src[off];
          rgba[dst++] = 255;
        }
      }
    }

    const putStart = performance.now();
    ctx.putImageData(cached.imageData, x, y);
    const putEnd = performance.now();

    const stats = globalThis.__qemuWasm64CanvasStats;
    const convertMs = putStart - convertStart;
    const putMs = putEnd - putStart;
    const totalMs = putEnd - drawStart;
    stats.calls++;
    stats.pixels += pixels;
    stats.convertMs += convertMs;
    stats.putMs += putMs;
    stats.totalMs += totalMs;
    if (totalMs > stats.maxMs) {
      stats.maxMs = totalMs;
      stats.maxPixels = pixels;
    }
    stats.last = { width, height, format, x, y, w, h, pixels,
                   convertMs, putMs, totalMs };
    stats.recent.push(stats.last);
    if (stats.recent.length > 32) {
      stats.recent.shift();
    }
    stats.updatedAt = Date.now();

    globalThis.__qemuWasm64CanvasUpdates =
      (globalThis.__qemuWasm64CanvasUpdates || 0) + 1;
    globalThis.__qemuWasm64CanvasLastUpdate = {
      width, height, format, x, y, w, h,
      updates: globalThis.__qemuWasm64CanvasUpdates,
    };

    if (typeof postMessage === 'function' &&
        (!state.lastStatsPostAt || Date.now() - state.lastStatsPostAt > 500)) {
      state.lastStatsPostAt = Date.now();
      postMessage({ type: 'stats', stats: { canvas: stats } });
    }
});

static bool browser_canvas_try_absolute_mouse(BrowserCanvasConsole *bcc)
{
    bool input_absolute;

    if (!bcc->selected_absolute_mouse) {
        Error *err = NULL;
        bool ok;

        ok = qemu_mouse_set_first_absolute(&err);
        if (ok) {
            bcc->selected_absolute_mouse = true;
            bcc->selected_relative_mouse = false;
            bcc->have_last_mouse = false;
        }
        error_free(err);
    }

    if (bcc->selected_absolute_mouse) {
        return true;
    }

    input_absolute = qemu_input_is_absolute(NULL);
    return bcc->selected_absolute_mouse || input_absolute;
}

static void browser_canvas_send_pointer(BrowserCanvasConsole *bcc,
                                        int kind, int x, int y,
                                        int button, int buttons)
{
    static const uint32_t bmap[INPUT_BUTTON__MAX] = {
        [INPUT_BUTTON_LEFT] = 1,
        [INPUT_BUTTON_RIGHT] = 2,
        [INPUT_BUTTON_MIDDLE] = 4,
        [INPUT_BUTTON_SIDE] = 8,
        [INPUT_BUTTON_EXTRA] = 16,
    };
    int width = bcc->surface ? surface_width(bcc->surface) : 1;
    int height = bcc->surface ? surface_height(bcc->surface) : 1;
    bool absolute = browser_canvas_try_absolute_mouse(bcc);
    uint32_t button_mask = browser_canvas_dom_button_mask(button);
    uint32_t new_button_state = buttons;

    if (kind == BROWSER_POINTER_DOWN && button_mask) {
        new_button_state = bcc->button_state | button_mask;
    } else if (kind == BROWSER_POINTER_UP && button_mask) {
        new_button_state = bcc->button_state & ~button_mask;
    }

    x = browser_canvas_clamp(x, 0, MAX(0, width - 1));
    y = browser_canvas_clamp(y, 0, MAX(0, height - 1));

    if (!absolute && !bcc->selected_relative_mouse) {
        Error *err = NULL;

        qemu_mouse_set_first_relative(&err);
        error_free(err);
        bcc->selected_relative_mouse = true;
    }

    bcc->mouse_events++;
    if (absolute) {
        qemu_input_queue_abs(NULL, INPUT_AXIS_X, x, 0, width);
        qemu_input_queue_abs(NULL, INPUT_AXIS_Y, y, 0, height);
    } else {
        int dx = 0;
        int dy = 0;

        if (bcc->have_last_mouse) {
            dx = x - bcc->last_mouse_x;
            dy = y - bcc->last_mouse_y;
        }
        bcc->last_mouse_x = x;
        bcc->last_mouse_y = y;
        bcc->have_last_mouse = true;

        if (dx || dy) {
            qemu_input_queue_rel(bcc->dcl.con, INPUT_AXIS_X, dx);
            qemu_input_queue_rel(bcc->dcl.con, INPUT_AXIS_Y, dy);
        }
    }

    qemu_input_update_buttons(NULL, (uint32_t *)bmap,
                              bcc->button_state, new_button_state);
    bcc->button_state = new_button_state;
    qemu_input_event_sync();
    browser_canvas_js_publish_input_stats(bcc->mouse_events);
}

static void browser_canvas_send_key(const char *code, bool down)
{
    QKeyCode qcode = browser_canvas_key_to_qcode(code);

    if (qcode == Q_KEY_CODE__MAX) {
        return;
    }

    qemu_input_event_send_key_qcode(NULL, qcode, down);
}

static void browser_canvas_send_wheel(BrowserCanvasConsole *bcc,
                                      double delta_x, double delta_y)
{
    InputButton btn;

    if (delta_y < 0) {
        btn = INPUT_BUTTON_WHEEL_UP;
    } else if (delta_y > 0) {
        btn = INPUT_BUTTON_WHEEL_DOWN;
    } else if (delta_x < 0) {
        btn = INPUT_BUTTON_WHEEL_LEFT;
    } else if (delta_x > 0) {
        btn = INPUT_BUTTON_WHEEL_RIGHT;
    } else {
        return;
    }

    qemu_input_queue_btn(bcc->dcl.con, btn, true);
    qemu_input_event_sync();
    qemu_input_queue_btn(bcc->dcl.con, btn, false);
    qemu_input_event_sync();
}

static void browser_canvas_drain_input(BrowserCanvasConsole *bcc)
{
    int limit = browser_canvas_input_drain_limit();
    int drained = 0;

    while (drained < limit) {
        int type = 0;
        int kind = 0;
        int x = 0;
        int y = 0;
        int button = 0;
        int buttons = 0;
        int down = 0;
        double delta_x = 0;
        double delta_y = 0;
        char code[64] = { 0 };

        if (!browser_canvas_js_pop_input(&type, &kind, &x, &y,
                                         &button, &buttons, &down,
                                         &delta_x, &delta_y,
                                         code, sizeof(code))) {
            break;
        }
        drained++;

        switch (type) {
        case BROWSER_INPUT_POINTER:
            browser_canvas_send_pointer(bcc, kind, x, y, button, buttons);
            break;
        case BROWSER_INPUT_KEY:
            browser_canvas_send_key(code, down != 0);
            break;
        case BROWSER_INPUT_WHEEL:
            browser_canvas_send_wheel(bcc, delta_x, delta_y);
            break;
        default:
            break;
        }
    }
    if (drained) {
        browser_canvas_js_publish_drain_stats(limit, drained);
    }
}

void browser_canvas_drain_pending_input(void)
{
    if (browser_canvas_active) {
        browser_canvas_drain_input(browser_canvas_active);
    }
}

static void browser_canvas_draw(DisplaySurface *surface,
                                int x, int y, int w, int h)
{
    uint8_t *data;
    int width;
    int height;
    int stride;
    pixman_format_code_t format;

    if (!surface || surface_is_placeholder(surface) || w <= 0 || h <= 0) {
        browser_canvas_js_event_stats(4, surface ? surface_width(surface) : 0,
                                      surface ? surface_height(surface) : 0,
                                      x, y, w, h);
        return;
    }

    data = surface_data(surface);
    width = surface_width(surface);
    height = surface_height(surface);
    stride = surface_stride(surface);
    format = surface_format(surface);

    if (!data || x < 0 || y < 0 || x + w > width || y + h > height) {
        browser_canvas_js_event_stats(5, width, height, x, y, w, h);
        return;
    }

    browser_canvas_js_event_stats(3, width, height, x, y, w, h);
    browser_canvas_js_update(data, width, height, stride, format, x, y, w, h);
}

static void browser_canvas_update(DisplayChangeListener *dcl,
                                  int x, int y, int w, int h)
{
    BrowserCanvasConsole *bcc = container_of(dcl, BrowserCanvasConsole, dcl);

    browser_canvas_js_event_stats(1,
                                  bcc->surface ? surface_width(bcc->surface) : 0,
                                  bcc->surface ? surface_height(bcc->surface) : 0,
                                  x, y, w, h);
    browser_canvas_drain_input(bcc);
    browser_canvas_draw(bcc->surface, x, y, w, h);
}

static void browser_canvas_switch(DisplayChangeListener *dcl,
                                  DisplaySurface *new_surface)
{
    BrowserCanvasConsole *bcc = container_of(dcl, BrowserCanvasConsole, dcl);

    bcc->surface = new_surface;
    browser_canvas_js_event_stats(0,
                                  new_surface ? surface_width(new_surface) : 0,
                                  new_surface ? surface_height(new_surface) : 0,
                                  0, 0,
                                  new_surface ? surface_width(new_surface) : 0,
                                  new_surface ? surface_height(new_surface) : 0);
    if (new_surface) {
        browser_canvas_draw(new_surface, 0, 0,
                            surface_width(new_surface),
                            surface_height(new_surface));
    }
}

static bool browser_canvas_check_format(DisplayChangeListener *dcl,
                                        pixman_format_code_t format)
{
    return format == PIXMAN_x8r8g8b8 || format == PIXMAN_a8r8g8b8;
}

static void browser_canvas_refresh(DisplayChangeListener *dcl)
{
    BrowserCanvasConsole *bcc = container_of(dcl, BrowserCanvasConsole, dcl);

    browser_canvas_js_event_stats(2,
                                  bcc->surface ? surface_width(bcc->surface) : 0,
                                  bcc->surface ? surface_height(bcc->surface) : 0,
                                  0, 0, 0, 0);
    browser_canvas_drain_input(bcc);
    graphic_hw_update(dcl->con);
}

static const DisplayChangeListenerOps browser_canvas_ops = {
    .dpy_name             = "browser-canvas",
    .dpy_gfx_update       = browser_canvas_update,
    .dpy_gfx_switch       = browser_canvas_switch,
    .dpy_gfx_check_format = browser_canvas_check_format,
    .dpy_refresh          = browser_canvas_refresh,
};

static void browser_canvas_display_init(DisplayState *ds, DisplayOptions *opts)
{
    BrowserCanvasConsole *bcc;

    assert(opts->type == DISPLAY_TYPE_BROWSER_CANVAS);

    bcc = g_new0(BrowserCanvasConsole, 1);
    browser_canvas_active = bcc;
    bcc->dcl.ops = &browser_canvas_ops;
    bcc->retry_timer = timer_new_ms(QEMU_CLOCK_REALTIME,
                                    browser_canvas_retry_cb, bcc);
    browser_canvas_try_register(bcc);
}

static QemuDisplay qemu_display_browser_canvas = {
    .type = DISPLAY_TYPE_BROWSER_CANVAS,
    .init = browser_canvas_display_init,
};

static void browser_canvas_register(void)
{
    qemu_display_register(&qemu_display_browser_canvas);
}

type_init(browser_canvas_register);
