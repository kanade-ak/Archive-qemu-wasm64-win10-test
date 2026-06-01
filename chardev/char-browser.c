/*
 * QEMU dedicated-worker browser chardev backend
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/module.h"
#include "qemu/option.h"
#include "qemu/timer.h"
#include "chardev/char.h"
#include "qom/object.h"

#include <emscripten.h>
#include <emscripten/em_js.h>

typedef struct BrowserChardev {
    Chardev parent;
    QEMUTimer *timer;
} BrowserChardev;

DECLARE_INSTANCE_CHECKER(BrowserChardev, BROWSER_CHARDEV,
                         TYPE_CHARDEV_BROWSER)

EM_JS(int, browser_chardev_js_read,
      (const char *id_ptr, uint8_t *buf_ptr, int max_len), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const id = UTF8ToString(pn(id_ptr));
    const queues = globalThis.__qemuWasm64CharInput || {};
    const queue = queues[id] || queues.default || [];
    const buf = pn(buf_ptr);
    const max = Number(max_len) | 0;
    let written = 0;

    while (written < max && queue.length) {
      let item = queue[0];
      if (typeof item === 'string') {
        if (!item.length) {
          queue.shift();
          continue;
        }
        HEAPU8[buf + written++] = item.charCodeAt(0) & 0xff;
        item = item.slice(1);
        if (item.length) {
          queue[0] = item;
        } else {
          queue.shift();
        }
      } else if (item && item.length !== undefined) {
        if (!item.length) {
          queue.shift();
          continue;
        }
        HEAPU8[buf + written++] = item[0] & 0xff;
        queue[0] = item.slice ? item.slice(1) : Array.from(item).slice(1);
      } else {
        queue.shift();
      }
    }

    const stats = globalThis.__qemuWasm64CharStats ||
      (globalThis.__qemuWasm64CharStats = {});
    const entry = stats[id] || (stats[id] = { inBytes: 0, outBytes: 0 });
    entry.inBytes += written;
    entry.queued = queue.length;
    entry.updatedAt = Date.now();
    return written;
});

EM_JS(void, browser_chardev_js_write,
      (const char *id_ptr, const uint8_t *buf_ptr, int len), {
    const pn = value => typeof value === 'bigint' ? Number(value) : value;
    const id = UTF8ToString(pn(id_ptr));
    const buf = pn(buf_ptr);
    const size = Number(len) | 0;
    let text = "";
    for (let i = 0; i < size; i++) {
      text += String.fromCharCode(HEAPU8[buf + i]);
    }

    const stats = globalThis.__qemuWasm64CharStats ||
      (globalThis.__qemuWasm64CharStats = {});
    const entry = stats[id] || (stats[id] = { inBytes: 0, outBytes: 0 });
    entry.outBytes += size;
    entry.updatedAt = Date.now();

    if (typeof postMessage === 'function') {
      const type = id.indexOf('qmp') >= 0 ? 'qmp.out' : 'serial.out';
      postMessage({ type, id, text });
      postMessage({ type: 'stats', stats: { chardev: stats } });
    }
});

static void browser_chr_poll(void *opaque)
{
    Chardev *chr = opaque;
    int can_write = qemu_chr_be_can_write(chr);
    uint8_t buf[CHR_READ_BUF_LEN];
    int ret;

    if (can_write <= 0) {
        return;
    }

    ret = browser_chardev_js_read(chr->label ? chr->label : "default",
                                  buf, MIN(can_write, (int)sizeof(buf)));
    if (ret > 0) {
        qemu_chr_be_write(chr, buf, ret);
    }
}

static void browser_chr_timer_cb(void *opaque)
{
    Chardev *chr = opaque;
    BrowserChardev *s = BROWSER_CHARDEV(chr);

    browser_chr_poll(chr);
    if (s->timer) {
        timer_mod(s->timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + 10);
    }
}

static int browser_chr_write(Chardev *chr, const uint8_t *buf, int len)
{
    if (!buf || len <= 0) {
        return 0;
    }

    browser_chardev_js_write(chr->label ? chr->label : "default", buf, len);
    return len;
}

static bool browser_chr_open(Chardev *chr, ChardevBackend *backend,
                             Error **errp)
{
    BrowserChardev *s = BROWSER_CHARDEV(chr);

    s->timer = timer_new_ms(QEMU_CLOCK_REALTIME, browser_chr_timer_cb, chr);
    timer_mod(s->timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + 10);
    qemu_chr_be_event(chr, CHR_EVENT_OPENED);
    return true;
}

static void browser_chr_parse(QemuOpts *opts, ChardevBackend *backend,
                              Error **errp)
{
    ChardevCommon *browser;

    backend->type = CHARDEV_BACKEND_KIND_BROWSER;
    browser = backend->u.browser.data = g_new0(ChardevCommon, 1);
    qemu_chr_parse_common(opts, browser);
}

static void browser_chr_finalize(Object *obj)
{
    BrowserChardev *s = BROWSER_CHARDEV(obj);

    if (s->timer) {
        timer_del(s->timer);
        timer_free(s->timer);
        s->timer = NULL;
    }
}

static void char_browser_class_init(ObjectClass *oc, const void *data)
{
    ChardevClass *cc = CHARDEV_CLASS(oc);

    cc->chr_parse = browser_chr_parse;
    cc->chr_open = browser_chr_open;
    cc->chr_write = browser_chr_write;
}

static const TypeInfo char_browser_type_info = {
    .name = TYPE_CHARDEV_BROWSER,
    .parent = TYPE_CHARDEV,
    .instance_size = sizeof(BrowserChardev),
    .instance_finalize = browser_chr_finalize,
    .class_init = char_browser_class_init,
};

static void register_types(void)
{
    type_register_static(&char_browser_type_info);
}

type_init(register_types);
