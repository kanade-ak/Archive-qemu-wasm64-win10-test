/*
 * QEMU Emscripten browser canvas display backend
 *
 * Copyright (c) 2026
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "ui/console.h"
#include "ui/input.h"

#include <emscripten.h>
#include <emscripten/em_asm.h>
#include <emscripten/html5.h>

typedef struct WasmCanvasConsole {
    DisplayChangeListener dcl;
    DisplaySurface *surface;
    uint32_t button_state;
    uint32_t mouse_events;
    int last_mouse_x;
    int last_mouse_y;
    int client_width;
    int client_height;
    bool have_last_mouse;
    bool mouse_debug;
    bool mouse_debug_initialized;
    bool force_relative_mouse;
    bool force_relative_mouse_initialized;
    bool selected_absolute_mouse;
    bool selected_relative_mouse;
    bool start_click_meta;
    bool start_click_meta_initialized;
} WasmCanvasConsole;

static QKeyCode wasm_canvas_key_to_qcode(const char *code)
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

static bool wasm_canvas_key_cb(int event_type,
                               const EmscriptenKeyboardEvent *event,
                               void *opaque)
{
    QKeyCode qcode = wasm_canvas_key_to_qcode(event->code);

    MAIN_THREAD_EM_ASM({
        globalThis.__qemuWasm64KeyEvents =
            (globalThis.__qemuWasm64KeyEvents || 0) + 1;
        globalThis.__qemuWasm64LastKeyCode = UTF8ToString($0);
        globalThis.__qemuWasm64LastKeyEventType = $1;
        globalThis.__qemuWasm64LastKeyMapped = $2;
    }, event->code, event_type, qcode);

    if (qcode == Q_KEY_CODE__MAX) {
        return false;
    }

    qemu_input_event_send_key_qcode(NULL, qcode,
                                    event_type == EMSCRIPTEN_EVENT_KEYDOWN);
    return true;
}

static int wasm_canvas_clamp(int value, int min, int max)
{
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

static bool wasm_canvas_force_relative_mouse(WasmCanvasConsole *wcc)
{
    if (!wcc->force_relative_mouse_initialized) {
        wcc->force_relative_mouse = MAIN_THREAD_EM_ASM_INT({
            return !!globalThis.__qemuWasm64ForceRelativeMouse ||
                   !!(globalThis.Module && globalThis.Module.forceRelativeMouse);
        });
        wcc->force_relative_mouse_initialized = true;
    }
    return wcc->force_relative_mouse;
}

static bool wasm_canvas_mouse_debug_enabled(WasmCanvasConsole *wcc)
{
    if (!wcc->mouse_debug_initialized) {
        wcc->mouse_debug = MAIN_THREAD_EM_ASM_INT({
            return !!globalThis.__qemuWasm64MouseDebug;
        });
        wcc->mouse_debug_initialized = true;
    }
    return wcc->mouse_debug;
}

static bool wasm_canvas_start_click_meta_enabled(WasmCanvasConsole *wcc)
{
    if (!wcc->start_click_meta_initialized) {
        wcc->start_click_meta = MAIN_THREAD_EM_ASM_INT({
            return !!globalThis.__qemuWasm64StartClickMeta ||
                   !!(globalThis.Module && globalThis.Module.startClickMeta);
        });
        wcc->start_click_meta_initialized = true;
    }
    return wcc->start_click_meta;
}

static uint32_t wasm_canvas_dom_button_mask(int button)
{
    switch (button) {
    case 0:
        return 1;  /* left */
    case 1:
        return 4;  /* middle */
    case 2:
        return 2;  /* right */
    case 3:
        return 8;  /* back/side */
    case 4:
        return 16; /* forward/extra */
    default:
        return 0;
    }
}

static void wasm_canvas_refresh_client_size(WasmCanvasConsole *wcc,
                                            int width, int height)
{
    int client_width;
    int client_height;

    MAIN_THREAD_EM_ASM({
        const canvas = document.getElementById('display-canvas');
        if (!globalThis.__qemuWasm64UpdateCanvasMetrics) {
            globalThis.__qemuWasm64UpdateCanvasMetrics = function() {
                const c = document.getElementById('display-canvas');
                if (!c) {
                    return;
                }
                const rect = c.getBoundingClientRect();
                globalThis.__qemuWasm64CanvasClientWidth =
                    Math.max(1, Math.round(rect.width || c.width || $0));
                globalThis.__qemuWasm64CanvasClientHeight =
                    Math.max(1, Math.round(rect.height || c.height || $1));
            };
            window.addEventListener('resize',
                                    globalThis.__qemuWasm64UpdateCanvasMetrics);
        }
        if (canvas) {
            globalThis.__qemuWasm64UpdateCanvasMetrics();
        } else {
            globalThis.__qemuWasm64CanvasClientWidth = $0;
            globalThis.__qemuWasm64CanvasClientHeight = $1;
        }
    }, width, height);

    client_width = MAIN_THREAD_EM_ASM_INT({
        return globalThis.__qemuWasm64CanvasClientWidth || $0;
    }, width);
    client_height = MAIN_THREAD_EM_ASM_INT({
        return globalThis.__qemuWasm64CanvasClientHeight || $0;
    }, height);

    wcc->client_width = client_width > 0 ? client_width : width;
    wcc->client_height = client_height > 0 ? client_height : height;
}

static bool wasm_canvas_try_absolute_mouse(WasmCanvasConsole *wcc)
{
    bool force_relative = wasm_canvas_force_relative_mouse(wcc);
    bool input_absolute;

    if (force_relative) {
        MAIN_THREAD_EM_ASM({
            const mode = {};
            mode.forceRelative = true;
            mode.selectedAbsolute = false;
            mode.inputAbsolute = false;
            mode.selectOk = false;
            globalThis.__qemuWasm64MouseMode = mode;
        });
        return false;
    }

    if (!wcc->selected_absolute_mouse) {
        Error *err = NULL;
        bool ok;

        ok = qemu_mouse_set_first_absolute(&err);
        if (ok) {
            wcc->selected_absolute_mouse = true;
            wcc->selected_relative_mouse = false;
            wcc->have_last_mouse = false;
        }
        error_free(err);

        MAIN_THREAD_EM_ASM({
            const mode = {};
            mode.forceRelative = false;
            mode.selectedAbsolute = !!$0;
            mode.inputAbsolute = !!$1;
            mode.selectOk = !!$2;
            globalThis.__qemuWasm64MouseMode = mode;
        }, wcc->selected_absolute_mouse,
           qemu_input_is_absolute(NULL), ok);
    }

    if (wcc->selected_absolute_mouse) {
        return true;
    }

    input_absolute = qemu_input_is_absolute(NULL);
    return wcc->selected_absolute_mouse || input_absolute;
}

static void wasm_canvas_send_mouse(WasmCanvasConsole *wcc,
                                   int event_type,
                                   const EmscriptenMouseEvent *event)
{
    static const uint32_t bmap[INPUT_BUTTON__MAX] = {
        [INPUT_BUTTON_LEFT] = 1,
        [INPUT_BUTTON_RIGHT] = 2,
        [INPUT_BUTTON_MIDDLE] = 4,
        [INPUT_BUTTON_SIDE] = 8,
        [INPUT_BUTTON_EXTRA] = 16,
    };
    int width = wcc->surface ? surface_width(wcc->surface) : 1;
    int height = wcc->surface ? surface_height(wcc->surface) : 1;
    int target_x = event->targetX;
    int target_y = event->targetY;
    bool absolute = wasm_canvas_try_absolute_mouse(wcc);
    bool mouse_debug = wasm_canvas_mouse_debug_enabled(wcc);
    uint32_t raw_buttons = event->buttons;
    uint32_t button_mask = wasm_canvas_dom_button_mask(event->button);
    uint32_t new_button_state = raw_buttons;

    if (event_type == EMSCRIPTEN_EVENT_MOUSEDOWN && button_mask) {
        new_button_state = wcc->button_state | button_mask;
    } else if (event_type == EMSCRIPTEN_EVENT_MOUSEUP && button_mask) {
        new_button_state = wcc->button_state & ~button_mask;
    }

    if (wcc->client_width <= 0 || wcc->client_height <= 0) {
        wasm_canvas_refresh_client_size(wcc, width, height);
    }
    if (wcc->client_width <= 0) {
        wcc->client_width = width;
    }
    if (wcc->client_height <= 0) {
        wcc->client_height = height;
    }
    if (wcc->client_width > 0 && wcc->client_width != width) {
        target_x = (int)((int64_t)target_x * width / wcc->client_width);
    }
    if (wcc->client_height > 0 && wcc->client_height != height) {
        target_y = (int)((int64_t)target_y * height / wcc->client_height);
    }
    target_x = wasm_canvas_clamp(target_x, 0, width - 1);
    target_y = wasm_canvas_clamp(target_y, 0, height - 1);

    if (wasm_canvas_start_click_meta_enabled(wcc) && button_mask == 1) {
        bool in_start_button = target_x <= MAX(64, width / 16) &&
                               target_y >= height - MAX(64, height / 12);

        if (event_type == EMSCRIPTEN_EVENT_MOUSEDOWN && in_start_button) {
            if (mouse_debug) {
                MAIN_THREAD_EM_ASM({
                    globalThis.__qemuWasm64StartClickMetaEvents =
                        (globalThis.__qemuWasm64StartClickMetaEvents || 0) + 1;
                    const last = {};
                    last.type = $0;
                    last.button = $1;
                    last.buttons = $2;
                    last.rawButtons = $3;
                    last.buttonMask = $4;
                    last.targetX = $5;
                    last.targetY = $6;
                    last.mappedX = $7;
                    last.mappedY = $8;
                    last.passedThrough = true;
                    globalThis.__qemuWasm64StartClickMetaLast = last;
                }, event_type, event->button, new_button_state, raw_buttons,
                   button_mask, event->targetX, event->targetY,
                   target_x, target_y);
            }
        }
    }

    if (!absolute && !wcc->selected_relative_mouse) {
        Error *err = NULL;

        qemu_mouse_set_first_relative(&err);
        error_free(err);
        wcc->selected_relative_mouse = true;
    }

    wcc->mouse_events++;
    if (mouse_debug) {
        MAIN_THREAD_EM_ASM({
            globalThis.__qemuWasm64MouseEvents = $0;
            const last = {};
            last.type = $1;
            last.button = $2;
            last.buttons = $3;
            last.rawButtons = $4;
            last.buttonMask = $5;
            last.targetX = $6;
            last.targetY = $7;
            last.mappedX = $8;
            last.mappedY = $9;
            last.movementX = 0;
            last.movementY = 0;
            last.absolute = !!$10;
            last.absoluteRaw = !!$10;
            last.warpRelative = false;
            last.dx = 0;
            last.dy = 0;
            last.clientWidth = globalThis.__qemuWasm64CanvasClientWidth || 0;
            last.clientHeight = globalThis.__qemuWasm64CanvasClientHeight || 0;
            globalThis.__qemuWasm64LastMouse = last;
        }, wcc->mouse_events, event_type, event->button, new_button_state,
           raw_buttons, button_mask, event->targetX, event->targetY,
           target_x, target_y,
           absolute ? 1 : 0);
    }

    if (absolute) {
        qemu_input_queue_abs(NULL, INPUT_AXIS_X,
                             target_x, 0, width);
        qemu_input_queue_abs(NULL, INPUT_AXIS_Y,
                             target_y, 0, height);
    } else {
        int dx = 0;
        int dy = 0;

        if (wcc->have_last_mouse) {
            dx = target_x - wcc->last_mouse_x;
            dy = target_y - wcc->last_mouse_y;
        }
        wcc->last_mouse_x = target_x;
        wcc->last_mouse_y = target_y;
        wcc->have_last_mouse = true;

        if (dx || dy) {
            qemu_input_queue_rel(wcc->dcl.con, INPUT_AXIS_X, dx);
            qemu_input_queue_rel(wcc->dcl.con, INPUT_AXIS_Y, dy);
        }

        if (mouse_debug) {
            MAIN_THREAD_EM_ASM({
                if (globalThis.__qemuWasm64LastMouse) {
                    globalThis.__qemuWasm64LastMouse.dx = $0;
                    globalThis.__qemuWasm64LastMouse.dy = $1;
                }
            }, dx, dy);
        }
    }

    qemu_input_update_buttons(NULL, (uint32_t *)bmap,
                              wcc->button_state, new_button_state);
    wcc->button_state = new_button_state;
    qemu_input_event_sync();
}

static bool wasm_canvas_mouse_cb(int event_type,
                                 const EmscriptenMouseEvent *event,
                                 void *opaque)
{
    WasmCanvasConsole *wcc = opaque;

    if (event_type == EMSCRIPTEN_EVENT_MOUSEDOWN) {
        MAIN_THREAD_EM_ASM({
            const canvas = document.getElementById('display-canvas');
            if (canvas) {
                canvas.focus();
            }
        });
        if (wcc->surface) {
            wasm_canvas_refresh_client_size(wcc,
                                            surface_width(wcc->surface),
                                            surface_height(wcc->surface));
        }
    }

    wasm_canvas_send_mouse(wcc, event_type, event);
    return true;
}

static bool wasm_canvas_wheel_cb(int event_type,
                                 const EmscriptenWheelEvent *event,
                                 void *opaque)
{
    WasmCanvasConsole *wcc = opaque;
    InputButton btn;

    if (event->deltaY < 0) {
        btn = INPUT_BUTTON_WHEEL_UP;
    } else if (event->deltaY > 0) {
        btn = INPUT_BUTTON_WHEEL_DOWN;
    } else if (event->deltaX < 0) {
        btn = INPUT_BUTTON_WHEEL_LEFT;
    } else if (event->deltaX > 0) {
        btn = INPUT_BUTTON_WHEEL_RIGHT;
    } else {
        return false;
    }

    qemu_input_queue_btn(wcc->dcl.con, btn, true);
    qemu_input_event_sync();
    qemu_input_queue_btn(wcc->dcl.con, btn, false);
    qemu_input_event_sync();
    return true;
}

static void wasm_canvas_register_input(WasmCanvasConsole *wcc)
{
    const char *target = "#display-canvas";

    emscripten_set_keydown_callback_on_thread(
        EMSCRIPTEN_EVENT_TARGET_DOCUMENT, wcc, true, wasm_canvas_key_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);
    emscripten_set_keyup_callback_on_thread(
        EMSCRIPTEN_EVENT_TARGET_DOCUMENT, wcc, true, wasm_canvas_key_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);
    emscripten_set_mousedown_callback_on_thread(
        target, wcc, true, wasm_canvas_mouse_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);
    emscripten_set_mouseup_callback_on_thread(
        target, wcc, true, wasm_canvas_mouse_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);
    emscripten_set_mousemove_callback_on_thread(
        target, wcc, true, wasm_canvas_mouse_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);
    emscripten_set_wheel_callback_on_thread(
        target, wcc, true, wasm_canvas_wheel_cb,
        EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD);

    MAIN_THREAD_EM_ASM({
        const canvas = document.getElementById('display-canvas');
        if (canvas) {
            canvas.addEventListener('contextmenu', function(event) {
                event.preventDefault();
            });
            canvas.addEventListener('mousedown', function() {
                canvas.focus();
            });
        }
    });
}

static void wasm_canvas_draw(DisplaySurface *surface, int x, int y, int w, int h)
{
    uint8_t *data;
    int width;
    int height;
    int stride;
    pixman_format_code_t format;

    if (!surface || surface_is_placeholder(surface) || w <= 0 || h <= 0) {
        return;
    }

    data = surface_data(surface);
    width = surface_width(surface);
    height = surface_height(surface);
    stride = surface_stride(surface);
    format = surface_format(surface);

    if (!data || x < 0 || y < 0 || x + w > width || y + h > height) {
        return;
    }

    MAIN_THREAD_EM_ASM({
        const ptr = Number($0);
        const width = $1;
        const height = $2;
        const stride = $3;
        const format = $4;
        const x = $5;
        const y = $6;
        const w = $7;
        const h = $8;
        const doc = globalThis.document;

        if (!doc) {
            return;
        }

        const canvas = doc.getElementById('display-canvas');
        if (!canvas) {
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
            canvas.dataset.width = String(width);
            canvas.dataset.height = String(height);
            canvas.style.display = 'block';
            globalThis.__qemuWasm64Canvas = canvas;
            state.imageDataCache = new Map();
            if (globalThis.__qemuWasm64UpdateCanvasMetrics) {
                globalThis.__qemuWasm64UpdateCanvasMetrics();
            }
        }

        if (!globalThis.__qemuWasm64ResetCanvasStats) {
            globalThis.__qemuWasm64ResetCanvasStats = function() {
                const stats = {};
                stats.version = 1;
                stats.calls = 0;
                stats.pixels = 0;
                stats.convertMs = 0;
                stats.putMs = 0;
                stats.totalMs = 0;
                stats.maxMs = 0;
                stats.maxPixels = 0;
                stats.last = null;
                stats.recent = [];
                stats.buckets = {};
                stats.buckets.small = {};
                stats.buckets.small.calls = 0;
                stats.buckets.small.pixels = 0;
                stats.buckets.small.totalMs = 0;
                stats.buckets.medium = {};
                stats.buckets.medium.calls = 0;
                stats.buckets.medium.pixels = 0;
                stats.buckets.medium.totalMs = 0;
                stats.buckets.large = {};
                stats.buckets.large.calls = 0;
                stats.buckets.large.pixels = 0;
                stats.buckets.large.totalMs = 0;
                globalThis.__qemuWasm64CanvasStats = stats;
            };
        }
        if (!globalThis.__qemuWasm64CanvasStats ||
            globalThis.__qemuWasm64CanvasStats.version !== 1) {
            globalThis.__qemuWasm64ResetCanvasStats();
        }

        const drawStart = performance.now();
        const src = HEAPU8;
        const src32 = HEAPU32;
        const pixels = w * h;
        const cacheKey = String(w) + "x" + String(h);
        let cache = state.imageDataCache;
        if (!cache) {
            cache = new Map();
            state.imageDataCache = cache;
        }
        let cached = cache.get(cacheKey);
        if (!cached) {
            const imageData = ctx.createImageData(w, h);
            cached = {};
            cached.imageData = imageData;
            cached.rgba = imageData.data;
            cached.dst32 = new Uint32Array(imageData.data.buffer);
            cache.set(cacheKey, cached);
            if (cache.size > 16) {
                cache.delete(cache.keys().next().value);
            }
        }
        const rgba = cached.rgba;
        const dst32 = cached.dst32;
        const canReplaceBlackFullscreen =
            !!globalThis.__qemuWasm64ReplaceBlackFullscreen &&
            x === 0 && y === 0 && w === width && h === height;
        let replaceBlackFullscreen = false;
        const heapIndex = (addr, shift) => Math.floor(addr / Math.pow(2, shift));
        const aligned32 = (ptr % 4) === 0 && (stride % 4) === 0;

        if (canReplaceBlackFullscreen) {
            replaceBlackFullscreen = true;
            if (aligned32) {
                for (let row = 0; row < h && replaceBlackFullscreen; row++) {
                    let off = heapIndex(ptr + row * stride, 2);
                    for (let col = 0; col < w; col++, off++) {
                        if (src32[off] & 0x00ffffff) {
                            replaceBlackFullscreen = false;
                            break;
                        }
                    }
                }
            } else {
                for (let row = 0; row < h && replaceBlackFullscreen; row++) {
                    let off = ptr + row * stride;
                    for (let col = 0; col < w; col++, off += 4) {
                        if (src[off] || src[off + 1] || src[off + 2]) {
                            replaceBlackFullscreen = false;
                            break;
                        }
                    }
                }
            }
        }

        const convertStart = performance.now();
        if (replaceBlackFullscreen) {
            let dst = 0;
            for (let row = 0; row < h; row++) {
                for (let col = 0; col < w; col++) {
                    dst32[dst++] = ((row >> 5) ^ (col >> 5)) & 1 ?
                        0xff605030 : 0xff58482a;
                }
            }
        } else if (aligned32) {
            let dst = 0;
            for (let row = 0; row < h; row++) {
                let off = heapIndex(ptr + (y + row) * stride + x * 4, 2);
                for (let col = 0; col < w; col++, off++) {
                    /*
                     * QEMU's common x8r8g8b8/a8r8g8b8 pixman surfaces are BGRA
                     * in little-endian wasm memory. Canvas ImageData needs RGBA.
                     */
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
                    rgba[dst++] = src[off + 0];
                    rgba[dst++] = 255;
                }
            }
        }

        const putStart = performance.now();
        ctx.putImageData(cached.imageData, x, y);
        const putEnd = performance.now();

        const convertMs = putStart - convertStart;
        const putMs = putEnd - putStart;
        const totalMs = putEnd - drawStart;
        const stats = globalThis.__qemuWasm64CanvasStats;
        const bucketName = pixels <= 4096 ? "small" :
            (pixels <= 65536 ? "medium" : "large");
        const bucket = stats.buckets[bucketName];
        stats.calls++;
        stats.pixels += pixels;
        stats.convertMs += convertMs;
        stats.putMs += putMs;
        stats.totalMs += totalMs;
        if (totalMs > stats.maxMs) {
            stats.maxMs = totalMs;
            stats.maxPixels = pixels;
        }
        bucket.calls++;
        bucket.pixels += pixels;
        bucket.totalMs += totalMs;
        stats.last = {};
        stats.last.x = x;
        stats.last.y = y;
        stats.last.w = w;
        stats.last.h = h;
        stats.last.pixels = pixels;
        stats.last.convertMs = convertMs;
        stats.last.putMs = putMs;
        stats.last.totalMs = totalMs;
        stats.last.replaceBlackFullscreen = replaceBlackFullscreen;
        stats.recent.push(stats.last);
        if (stats.recent.length > 32) {
            stats.recent.shift();
        }

        globalThis.__qemuWasm64CanvasUpdates =
            (globalThis.__qemuWasm64CanvasUpdates || 0) + 1;
        const last = {};
        last.width = width;
        last.height = height;
        last.format = format;
        last.x = x;
        last.y = y;
        last.w = w;
        last.h = h;
        last.updates = globalThis.__qemuWasm64CanvasUpdates;
        globalThis.__qemuWasm64CanvasLastUpdate = last;
    }, data, width, height, stride, format, x, y, w, h);
}

static void wasm_canvas_update(DisplayChangeListener *dcl,
                               int x, int y, int w, int h)
{
    WasmCanvasConsole *wcc = container_of(dcl, WasmCanvasConsole, dcl);

    wasm_canvas_draw(wcc->surface, x, y, w, h);
}

static void wasm_canvas_switch(DisplayChangeListener *dcl,
                               DisplaySurface *new_surface)
{
    WasmCanvasConsole *wcc = container_of(dcl, WasmCanvasConsole, dcl);

    wcc->surface = new_surface;
    if (new_surface) {
        wasm_canvas_draw(new_surface, 0, 0,
                         surface_width(new_surface),
                         surface_height(new_surface));
        wasm_canvas_refresh_client_size(wcc, surface_width(new_surface),
                                        surface_height(new_surface));
    }
}

static bool wasm_canvas_check_format(DisplayChangeListener *dcl,
                                     pixman_format_code_t format)
{
    return format == PIXMAN_x8r8g8b8 || format == PIXMAN_a8r8g8b8;
}

static void wasm_canvas_refresh(DisplayChangeListener *dcl)
{
    graphic_hw_update(dcl->con);
}

static const DisplayChangeListenerOps wasm_canvas_ops = {
    .dpy_name             = "wasm-canvas",
    .dpy_gfx_update       = wasm_canvas_update,
    .dpy_gfx_switch       = wasm_canvas_switch,
    .dpy_gfx_check_format = wasm_canvas_check_format,
    .dpy_refresh          = wasm_canvas_refresh,
};

static void wasm_canvas_display_init(DisplayState *ds, DisplayOptions *opts)
{
    WasmCanvasConsole *wcc;
    QemuConsole *con;

    assert(opts->type == DISPLAY_TYPE_WASM_CANVAS);

    con = qemu_console_lookup_default();
    if (!con) {
        return;
    }

    wcc = g_new0(WasmCanvasConsole, 1);
    wcc->dcl.ops = &wasm_canvas_ops;
    wcc->dcl.con = con;
    register_displaychangelistener(&wcc->dcl);
    wasm_canvas_register_input(wcc);
}

static QemuDisplay qemu_display_wasm_canvas = {
    .type = DISPLAY_TYPE_WASM_CANVAS,
    .init = wasm_canvas_display_init,
};

static void wasm_canvas_register(void)
{
    qemu_display_register(&qemu_display_wasm_canvas);
}

type_init(wasm_canvas_register);
