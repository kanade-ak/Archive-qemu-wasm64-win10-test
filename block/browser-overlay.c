/*
 * Browser overlay block protocol for QEMU wasm builds.
 *
 * This protocol keeps the immutable base image on HTTP Range reads and stores
 * guest writes in a browser-managed dirty chunk map.  The browser page preloads
 * persisted chunks from IndexedDB before QEMU starts; the block driver then
 * accesses that main-thread map synchronously for dirty chunk hits and schedules
 * asynchronous persistence for writes.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/cutils.h"
#include "qemu/iov.h"
#include "qemu/module.h"
#include "qemu/option.h"
#include "block/block-io.h"
#include "block/block_int.h"
#include "qobject/qdict.h"

#include <emscripten.h>
#include <emscripten/em_asm.h>
#include <emscripten/em_js.h>

#define BROWSER_OVERLAY_OPT_MANIFEST "manifest"
#define BROWSER_OVERLAY_OPT_URL      "url"
#define BROWSER_OVERLAY_OPT_SIZE     "size"
#define BROWSER_OVERLAY_OPT_CHUNK    "chunk"
#define BROWSER_OVERLAY_DEFAULT_CHUNK_SIZE (4ULL * 1024 * 1024)
#define BROWSER_OVERLAY_MAX_CHUNK_SIZE (128ULL * 1024 * 1024)
#define BROWSER_OVERLAY_LATENCY_SAMPLES 256

typedef struct BrowserOverlayState {
    char *manifest;
    char *url;
    uint64_t size;
    uint64_t chunk_size;
    uint64_t reads;
    uint64_t read_bytes;
    uint64_t writes;
    uint64_t write_bytes;
    uint64_t overlay_hits;
    uint64_t range_fetches;
    uint64_t range_bytes;
    uint64_t flushes;
    uint64_t errors;
    double total_latency_ms;
    double max_latency_ms;
    double recent_latency_ms[BROWSER_OVERLAY_LATENCY_SAMPLES];
    unsigned recent_latency_count;
    unsigned recent_latency_next;
} BrowserOverlayState;

static QemuOptsList browser_overlay_runtime_opts = {
    .name = "browser-overlay",
    .head = QTAILQ_HEAD_INITIALIZER(browser_overlay_runtime_opts.head),
    .desc = {
        {
            .name = BROWSER_OVERLAY_OPT_MANIFEST,
            .type = QEMU_OPT_STRING,
            .help = "Browser overlay manifest id",
        },
        {
            .name = BROWSER_OVERLAY_OPT_URL,
            .type = QEMU_OPT_STRING,
            .help = "HTTP URL for the immutable base image",
        },
        {
            .name = BROWSER_OVERLAY_OPT_SIZE,
            .type = QEMU_OPT_SIZE,
            .help = "Virtual size of the browser-hosted base image",
        },
        {
            .name = BROWSER_OVERLAY_OPT_CHUNK,
            .type = QEMU_OPT_SIZE,
            .help = "Dirty chunk and Range request size",
        },
        { /* end of list */ }
    },
};

static const char *const browser_overlay_strong_runtime_opts[] = {
    BROWSER_OVERLAY_OPT_MANIFEST,
    BROWSER_OVERLAY_OPT_URL,
    BROWSER_OVERLAY_OPT_SIZE,
    BROWSER_OVERLAY_OPT_CHUNK,
    NULL,
};

static int compare_double(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;

    return (da > db) - (da < db);
}

static void browser_overlay_record_latency(BrowserOverlayState *s,
                                           double latency_ms)
{
    s->recent_latency_ms[s->recent_latency_next] = latency_ms;
    s->recent_latency_next =
        (s->recent_latency_next + 1) % BROWSER_OVERLAY_LATENCY_SAMPLES;
    if (s->recent_latency_count < BROWSER_OVERLAY_LATENCY_SAMPLES) {
        s->recent_latency_count++;
    }
    s->total_latency_ms += latency_ms;
    s->max_latency_ms = MAX(s->max_latency_ms, latency_ms);
}

static double browser_overlay_percentile(const BrowserOverlayState *s,
                                         double percentile)
{
    g_autofree double *samples = NULL;
    unsigned index;

    if (s->recent_latency_count == 0) {
        return 0;
    }

    samples = g_new(double, s->recent_latency_count);
    memcpy(samples, s->recent_latency_ms,
           sizeof(double) * s->recent_latency_count);
    qsort(samples, s->recent_latency_count, sizeof(double), compare_double);
    index = (unsigned)((s->recent_latency_count - 1) * percentile);
    return samples[index];
}

static void browser_overlay_parse_pair(QDict *options, char *pair)
{
    char *eq;

    if (!pair || !*pair) {
        return;
    }

    eq = strchr(pair, '=');
    if (!eq || eq == pair) {
        return;
    }

    *eq++ = '\0';
    if (!strcmp(pair, BROWSER_OVERLAY_OPT_MANIFEST) ||
        !strcmp(pair, BROWSER_OVERLAY_OPT_URL) ||
        !strcmp(pair, BROWSER_OVERLAY_OPT_SIZE) ||
        !strcmp(pair, BROWSER_OVERLAY_OPT_CHUNK)) {
        qdict_put_str(options, pair, eq);
    }
}

static void browser_overlay_parse_filename(const char *filename, QDict *options,
                                           Error **errp)
{
    const char *payload;
    g_autofree char *copy = NULL;
    char *p;
    char *next;

    if (!strstart(filename, "browser-overlay:", &payload)) {
        error_setg(errp,
                   "browser-overlay filename must start with 'browser-overlay:'");
        return;
    }

    copy = g_strdup(payload);
    p = copy;
    while (p && *p) {
        next = strpbrk(p, ";,");
        if (next) {
            *next++ = '\0';
        }
        browser_overlay_parse_pair(options, p);
        p = next;
    }
}

static int browser_overlay_js_ensure(const char *manifest, const char *url,
                                     uint64_t size, uint64_t chunk_size)
{
    return MAIN_THREAD_EM_ASM_INT({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const fn = globalThis.__qemuWasm64BrowserOverlayEnsure;
        if (typeof fn !== 'function') {
            return -38;
        }
        return fn(
          UTF8ToString(ptrToNumber($0)),
          UTF8ToString(ptrToNumber($1)),
          Number($2),
          Number($3)
        ) | 0;
    }, manifest, url, (double)size, (double)chunk_size);
}

static int browser_overlay_js_read_dirty(const char *manifest, uint64_t offset,
                                         size_t bytes, uint8_t *dst)
{
    if (bytes > INT_MAX) {
        return -EINVAL;
    }

    return MAIN_THREAD_EM_ASM_INT({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const fn = globalThis.__qemuWasm64BrowserOverlayRead;
        if (typeof fn !== 'function') {
            return -38;
        }
        return fn(
          UTF8ToString(ptrToNumber($0)),
          Number($1),
          Number($2),
          ptrToNumber($3),
          HEAPU8
        ) | 0;
    }, manifest, (double)offset, (double)bytes, dst);
}

static int browser_overlay_js_write_chunk(const char *manifest,
                                          uint64_t chunk_num,
                                          uint64_t chunk_len,
                                          const uint8_t *src)
{
    if (chunk_len > INT_MAX) {
        return -EINVAL;
    }

    return MAIN_THREAD_EM_ASM_INT({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const fn = globalThis.__qemuWasm64BrowserOverlayWriteChunk;
        if (typeof fn !== 'function') {
            return -38;
        }
        return fn(
          UTF8ToString(ptrToNumber($0)),
          Number($1),
          Number($2),
          ptrToNumber($3),
          HEAPU8
        ) | 0;
    }, manifest, (double)chunk_num, (double)chunk_len, src);
}

static int browser_overlay_js_flush(const char *manifest)
{
    return MAIN_THREAD_EM_ASM_INT({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const fn = globalThis.__qemuWasm64BrowserOverlayFlush;
        if (typeof fn !== 'function') {
            return -38;
        }
        return fn(UTF8ToString(ptrToNumber($0))) | 0;
    }, manifest);
}

EM_ASYNC_JS(int, browser_overlay_fetch_range_async,
            (const char *url_ptr, double offset, int length, uint8_t *dst,
             double *latency_out), {
    const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
    const url = UTF8ToString(ptrToNumber(url_ptr));
    const from = Number(offset);
    const len = Number(length);
    const dstNum = ptrToNumber(dst);
    const latencyOut = ptrToNumber(latency_out);
    const to = from + len - 1;
    const startedAt = performance.now();
    try {
      const response = await fetch(url, {
        headers: { Range: 'bytes=' + from + '-' + to },
        cache: 'no-store',
      });
      if (response.status !== 206 && !(from === 0 && response.status >= 200 && response.status < 300)) {
        throw new Error('range failed: status=' + response.status + ' range=' + from + '-' + to);
      }
      const bytes = new Uint8Array(await response.arrayBuffer());
      if (bytes.byteLength !== len) {
        throw new Error('short range: got=' + bytes.byteLength + ' want=' + len);
      }
      HEAPU8.set(bytes, dstNum);
      const elapsed = performance.now() - startedAt;
      HEAPF64[latencyOut >> 3] = elapsed;
      return Math.max(1, Math.round(elapsed * 1000));
    } catch (err) {
      const root = globalThis.__qemuWasm64BlockWorkerStats ||
        (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} });
      const backend = root.backends[url] || (root.backends[url] = { errors: [] });
      backend.errors = backend.errors || [];
      backend.errors.push(String(err));
      if (backend.errors.length > 16) {
        backend.errors.shift();
      }
      return -5;
    }
});

static int browser_overlay_fetch_range(const char *url, uint64_t offset,
                                       size_t bytes, uint8_t *dst,
                                       double *latency_ms)
{
    int ret;

    if (bytes > INT_MAX) {
        return -EINVAL;
    }

    *latency_ms = 0;
    ret = browser_overlay_fetch_range_async(url, offset, bytes, dst,
                                            latency_ms);
    if (ret >= 0) {
        *latency_ms = ret / 1000.0;
        return 0;
    }
    return ret < 0 ? ret : 0;
}

static void browser_overlay_publish_stats(BrowserOverlayState *s)
{
    double p50 = browser_overlay_percentile(s, 0.50);
    double p90 = browser_overlay_percentile(s, 0.90);

    MAIN_THREAD_ASYNC_EM_ASM({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const id = UTF8ToString(ptrToNumber($0));
        const url = UTF8ToString(ptrToNumber($1));
        const root = globalThis.__qemuWasm64BlockStats ||
          (globalThis.__qemuWasm64BlockStats = { backends: {} });
        const backend = root.backends[id] || (root.backends[id] = {
          id,
          backend: 'browser-overlay',
          readOnly: false,
          cacheHits: 0,
          errors: [],
        });
        backend.url = url;
        backend.size = Number($2);
        backend.chunkSize = Number($3);
        backend.reads = Number($4);
        backend.readBytes = Number($5);
        backend.writes = Number($6);
        backend.writeBytes = Number($7);
        backend.overlayHits = Number($8);
        backend.rangeFetches = Number($9);
        backend.rangeBytes = Number($10);
        backend.flushes = Number($11);
        backend.errorCount = Number($12);
        backend.inflight = 0;
        backend.updatedAt = Date.now();
      }, s->manifest,
         s->url,
         (double)s->size,
         (double)s->chunk_size,
         (double)s->reads,
         (double)s->read_bytes,
         (double)s->writes,
         (double)s->write_bytes,
         (double)s->overlay_hits,
         (double)s->range_fetches,
         (double)s->range_bytes,
         (double)s->flushes,
         (double)s->errors);
    MAIN_THREAD_ASYNC_EM_ASM({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const id = UTF8ToString(ptrToNumber($0));
        const root = globalThis.__qemuWasm64BlockStats ||
          (globalThis.__qemuWasm64BlockStats = { backends: {} });
        const backend = root.backends[id] || (root.backends[id] = {
          id,
          backend: 'browser-overlay',
          readOnly: false,
          errors: [],
        });
        backend.totalLatencyMs = Number($1);
        backend.maxLatencyMs = Number($2);
        backend.p50Ms = Number($3);
        backend.p90Ms = Number($4);
        backend.updatedAt = Date.now();
      }, s->manifest,
         s->total_latency_ms,
         s->max_latency_ms,
         p50,
         p90);
}

static int browser_overlay_open(BlockDriverState *bs, QDict *options, int flags,
                                Error **errp)
{
    BrowserOverlayState *s = bs->opaque;
    QemuOpts *opts;
    const char *manifest;
    const char *url;
    int ret = 0;

    opts = qemu_opts_create(&browser_overlay_runtime_opts, NULL, 0,
                            &error_abort);
    if (!qemu_opts_absorb_qdict(opts, options, errp)) {
        ret = -EINVAL;
        goto out;
    }

    manifest = qemu_opt_get(opts, BROWSER_OVERLAY_OPT_MANIFEST);
    if (!manifest || !*manifest) {
        error_setg(errp, "browser-overlay requires a non-empty manifest option");
        ret = -EINVAL;
        goto out;
    }

    url = qemu_opt_get(opts, BROWSER_OVERLAY_OPT_URL);
    if (!url || !*url) {
        error_setg(errp, "browser-overlay requires a non-empty url option");
        ret = -EINVAL;
        goto out;
    }

    if (!qemu_opt_find(opts, BROWSER_OVERLAY_OPT_SIZE)) {
        error_setg(errp, "browser-overlay requires a size option");
        ret = -EINVAL;
        goto out;
    }

    s->manifest = g_strdup(manifest);
    s->url = g_strdup(url);
    s->size = qemu_opt_get_size(opts, BROWSER_OVERLAY_OPT_SIZE, 0);
    s->chunk_size = qemu_opt_get_size(opts, BROWSER_OVERLAY_OPT_CHUNK,
                                      BROWSER_OVERLAY_DEFAULT_CHUNK_SIZE);

    if (s->size == 0) {
        error_setg(errp, "browser-overlay size must be greater than zero");
        ret = -EINVAL;
        goto out;
    }
    if (s->chunk_size < BDRV_SECTOR_SIZE ||
        s->chunk_size > BROWSER_OVERLAY_MAX_CHUNK_SIZE) {
        error_setg(errp,
                   "browser-overlay chunk size must be between %u and %u bytes",
                   (unsigned)BDRV_SECTOR_SIZE,
                   (unsigned)BROWSER_OVERLAY_MAX_CHUNK_SIZE);
        ret = -EINVAL;
        goto out;
    }

    ret = browser_overlay_js_ensure(s->manifest, s->url, s->size,
                                    s->chunk_size);
    if (ret < 0) {
        error_setg_errno(errp, -ret, "browser-overlay JS bridge unavailable");
        goto out;
    }

    bs->supported_write_flags = 0;
    pstrcpy(bs->filename, sizeof(bs->filename), s->manifest);
    snprintf(bs->exact_filename, sizeof(bs->exact_filename),
             "browser-overlay:manifest=%s;url=%s;size=%" PRIu64 ";chunk=%" PRIu64,
             s->manifest, s->url, s->size, s->chunk_size);
    browser_overlay_publish_stats(s);

out:
    qemu_opts_del(opts);
    return ret;
}

static void browser_overlay_close(BlockDriverState *bs)
{
    BrowserOverlayState *s = bs->opaque;

    if (s->manifest) {
        browser_overlay_js_flush(s->manifest);
    }
    g_free(s->manifest);
    g_free(s->url);
    s->manifest = NULL;
    s->url = NULL;
}

static int64_t coroutine_fn GRAPH_RDLOCK
browser_overlay_co_getlength(BlockDriverState *bs)
{
    BrowserOverlayState *s = bs->opaque;

    return s->size;
}

static int browser_overlay_read_base(BrowserOverlayState *s, uint64_t offset,
                                     size_t bytes, uint8_t *dst)
{
    double latency_ms = 0;
    int ret;

    ret = browser_overlay_fetch_range(s->url, offset, bytes, dst, &latency_ms);
    if (ret < 0) {
        s->errors++;
        return ret;
    }

    s->range_fetches++;
    s->range_bytes += bytes;
    browser_overlay_record_latency(s, latency_ms);
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_overlay_co_preadv(BlockDriverState *bs, int64_t offset, int64_t bytes,
                          QEMUIOVector *qiov, BdrvRequestFlags flags)
{
    BrowserOverlayState *s = bs->opaque;
    int64_t done = 0;

    if (offset < 0 || bytes < 0 || offset > s->size ||
        bytes > s->size - offset) {
        return -EINVAL;
    }

    while (done < bytes) {
        uint64_t absolute = offset + done;
        uint64_t chunk_off = absolute % s->chunk_size;
        size_t cur = MIN((uint64_t)(bytes - done), s->chunk_size - chunk_off);
        g_autofree uint8_t *buf = NULL;
        int ret;

        buf = g_try_malloc(cur);
        if (!buf) {
            return -ENOMEM;
        }

        ret = browser_overlay_js_read_dirty(s->manifest, absolute, cur, buf);
        if (ret < 0) {
            s->errors++;
            browser_overlay_publish_stats(s);
            return ret;
        } else if (ret == cur) {
            s->overlay_hits++;
        } else if (ret == 0) {
            ret = browser_overlay_read_base(s, absolute, cur, buf);
            if (ret < 0) {
                browser_overlay_publish_stats(s);
                return ret;
            }
        } else {
            s->errors++;
            browser_overlay_publish_stats(s);
            return -EIO;
        }

        if (qemu_iovec_from_buf(qiov, done, buf, cur) != cur) {
            s->errors++;
            browser_overlay_publish_stats(s);
            return -EIO;
        }

        s->reads++;
        s->read_bytes += cur;
        done += cur;
    }

    browser_overlay_publish_stats(s);
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_overlay_co_pwritev(BlockDriverState *bs, int64_t offset, int64_t bytes,
                           QEMUIOVector *qiov, BdrvRequestFlags flags)
{
    BrowserOverlayState *s = bs->opaque;
    int64_t done = 0;

    if (offset < 0 || bytes < 0 || offset > s->size ||
        bytes > s->size - offset) {
        return -EINVAL;
    }

    while (done < bytes) {
        uint64_t absolute = offset + done;
        uint64_t chunk_num = absolute / s->chunk_size;
        uint64_t chunk_start = chunk_num * s->chunk_size;
        uint64_t chunk_off = absolute - chunk_start;
        uint64_t chunk_len = MIN(s->chunk_size, s->size - chunk_start);
        size_t cur = MIN((uint64_t)(bytes - done), chunk_len - chunk_off);
        g_autofree uint8_t *chunk = NULL;
        int ret;

        chunk = g_try_malloc(chunk_len);
        if (!chunk) {
            return -ENOMEM;
        }

        ret = browser_overlay_js_read_dirty(s->manifest, chunk_start,
                                            chunk_len, chunk);
        if (ret < 0) {
            s->errors++;
            browser_overlay_publish_stats(s);
            return ret;
        } else if (ret == chunk_len) {
            s->overlay_hits++;
        } else if (ret == 0) {
            ret = browser_overlay_read_base(s, chunk_start, chunk_len, chunk);
            if (ret < 0) {
                browser_overlay_publish_stats(s);
                return ret;
            }
        } else {
            s->errors++;
            browser_overlay_publish_stats(s);
            return -EIO;
        }

        if (qemu_iovec_to_buf(qiov, done, chunk + chunk_off, cur) != cur) {
            s->errors++;
            browser_overlay_publish_stats(s);
            return -EIO;
        }

        ret = browser_overlay_js_write_chunk(s->manifest, chunk_num,
                                             chunk_len, chunk);
        if (ret < 0) {
            s->errors++;
            browser_overlay_publish_stats(s);
            return ret;
        }

        s->writes++;
        s->write_bytes += cur;
        done += cur;
    }

    browser_overlay_publish_stats(s);
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_overlay_co_flush(BlockDriverState *bs)
{
    BrowserOverlayState *s = bs->opaque;
    int ret = browser_overlay_js_flush(s->manifest);

    if (ret < 0) {
        s->errors++;
        browser_overlay_publish_stats(s);
        return ret;
    }
    s->flushes++;
    browser_overlay_publish_stats(s);
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_overlay_co_block_status(BlockDriverState *bs, unsigned int mode,
                                int64_t offset, int64_t bytes, int64_t *pnum,
                                int64_t *map, BlockDriverState **file)
{
    *pnum = bytes;
    *map = offset;
    *file = bs;
    return BDRV_BLOCK_DATA | BDRV_BLOCK_OFFSET_VALID;
}

static void browser_overlay_refresh_filename(BlockDriverState *bs)
{
    BrowserOverlayState *s = bs->opaque;

    snprintf(bs->exact_filename, sizeof(bs->exact_filename),
             "browser-overlay:manifest=%s;url=%s;size=%" PRIu64 ";chunk=%" PRIu64,
             s->manifest, s->url, s->size, s->chunk_size);
}

static BlockDriver bdrv_browser_overlay = {
    .format_name            = "browser-overlay",
    .protocol_name          = "browser-overlay",
    .instance_size          = sizeof(BrowserOverlayState),
    .bdrv_parse_filename    = browser_overlay_parse_filename,
    .bdrv_open              = browser_overlay_open,
    .bdrv_close             = browser_overlay_close,
    .bdrv_co_getlength      = browser_overlay_co_getlength,
    .bdrv_co_preadv         = browser_overlay_co_preadv,
    .bdrv_co_pwritev        = browser_overlay_co_pwritev,
    .bdrv_co_flush_to_disk  = browser_overlay_co_flush,
    .bdrv_co_block_status   = browser_overlay_co_block_status,
    .bdrv_refresh_filename  = browser_overlay_refresh_filename,
    .strong_runtime_opts    = browser_overlay_strong_runtime_opts,
};

static void browser_overlay_block_init(void)
{
    bdrv_register(&bdrv_browser_overlay);
}

block_init(browser_overlay_block_init);
