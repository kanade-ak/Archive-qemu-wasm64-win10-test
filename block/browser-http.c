/*
 * Browser HTTP range block protocol for QEMU wasm builds.
 *
 * This protocol is intentionally narrow: it exists to bypass Emscripten's
 * JS filesystem for large browser-hosted disk images.  P0 is read-only and
 * performs synchronous Range XHRs from QEMU's pthread worker; later phases can
 * replace the bridge with an async worker queue and writable overlay.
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

#define BROWSER_HTTP_OPT_URL   "url"
#define BROWSER_HTTP_OPT_SIZE  "size"
#define BROWSER_HTTP_OPT_CHUNK "chunk"
#define BROWSER_HTTP_OPT_ASYNC "async"
#define BROWSER_HTTP_DEFAULT_CHUNK_SIZE (4ULL * 1024 * 1024)
#define BROWSER_HTTP_MAX_CHUNK_SIZE (128ULL * 1024 * 1024)
#define BROWSER_HTTP_LATENCY_SAMPLES 256

typedef struct BrowserHttpState {
    char *url;
    uint64_t size;
    uint64_t chunk_size;
    bool async_fetch;
    uint64_t reads;
    uint64_t read_bytes;
    uint64_t range_fetches;
    uint64_t range_bytes;
    uint64_t errors;
    double total_latency_ms;
    double max_latency_ms;
    double recent_latency_ms[BROWSER_HTTP_LATENCY_SAMPLES];
    unsigned recent_latency_count;
    unsigned recent_latency_next;
} BrowserHttpState;

static QemuOptsList browser_http_runtime_opts = {
    .name = "browser-http",
    .head = QTAILQ_HEAD_INITIALIZER(browser_http_runtime_opts.head),
    .desc = {
        {
            .name = BROWSER_HTTP_OPT_URL,
            .type = QEMU_OPT_STRING,
            .help = "HTTP URL for the browser-hosted base image",
        },
        {
            .name = BROWSER_HTTP_OPT_SIZE,
            .type = QEMU_OPT_SIZE,
            .help = "Virtual size of the browser-hosted base image",
        },
        {
            .name = BROWSER_HTTP_OPT_CHUNK,
            .type = QEMU_OPT_SIZE,
            .help = "Maximum Range request size",
        },
        {
            .name = BROWSER_HTTP_OPT_ASYNC,
            .type = QEMU_OPT_BOOL,
            .help = "Use Asyncify-backed fetch instead of synchronous XHR",
        },
        { /* end of list */ }
    },
};

static const char *const browser_http_strong_runtime_opts[] = {
    BROWSER_HTTP_OPT_URL,
    BROWSER_HTTP_OPT_SIZE,
    BROWSER_HTTP_OPT_CHUNK,
    BROWSER_HTTP_OPT_ASYNC,
    NULL,
};

static int compare_double(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;

    return (da > db) - (da < db);
}

static void browser_http_record_latency(BrowserHttpState *s, double latency_ms)
{
    s->recent_latency_ms[s->recent_latency_next] = latency_ms;
    s->recent_latency_next =
        (s->recent_latency_next + 1) % BROWSER_HTTP_LATENCY_SAMPLES;
    if (s->recent_latency_count < BROWSER_HTTP_LATENCY_SAMPLES) {
        s->recent_latency_count++;
    }
    s->total_latency_ms += latency_ms;
    s->max_latency_ms = MAX(s->max_latency_ms, latency_ms);
}

static double browser_http_percentile(const BrowserHttpState *s,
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

static void browser_http_parse_pair(QDict *options, char *pair)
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
    if (!strcmp(pair, BROWSER_HTTP_OPT_URL) ||
        !strcmp(pair, BROWSER_HTTP_OPT_SIZE) ||
        !strcmp(pair, BROWSER_HTTP_OPT_CHUNK) ||
        !strcmp(pair, BROWSER_HTTP_OPT_ASYNC)) {
        qdict_put_str(options, pair, eq);
    }
}

static void browser_http_parse_filename(const char *filename, QDict *options,
                                        Error **errp)
{
    const char *payload;
    g_autofree char *copy = NULL;
    char *p;
    char *next;

    if (!strstart(filename, "browser-http:", &payload)) {
        error_setg(errp, "browser-http filename must start with 'browser-http:'");
        return;
    }

    /*
     * The documented form accepts commas, but -drive itself uses commas as
     * option separators.  Accept semicolons as the command-line-safe form used
     * by the browser loader:
     *
     *   browser-http:url=win10.raw;size=34359738368;chunk=4194304
     */
    copy = g_strdup(payload);
    p = copy;
    while (p && *p) {
        next = strpbrk(p, ";,");
        if (next) {
            *next++ = '\0';
        }
        browser_http_parse_pair(options, p);
        p = next;
    }
}

static void browser_http_publish_stats(BrowserHttpState *s)
{
    double p50 = browser_http_percentile(s, 0.50);
    double p90 = browser_http_percentile(s, 0.90);

    MAIN_THREAD_ASYNC_EM_ASM({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const url = UTF8ToString(ptrToNumber($0));
        const root = globalThis.__qemuWasm64BlockStats ||
          (globalThis.__qemuWasm64BlockStats = { backends: {} });
        const backend = root.backends[url] || (root.backends[url] = {
          url,
          backend: 'browser-http',
          readOnly: true,
          writes: 0,
          writeBytes: 0,
          cacheHits: 0,
          overlayHits: 0,
          errors: [],
        });
        backend.size = Number($1);
        backend.chunkSize = Number($2);
        backend.reads = Number($3);
        backend.readBytes = Number($4);
        backend.rangeFetches = Number($5);
        backend.rangeBytes = Number($6);
        backend.errorCount = Number($7);
        backend.totalLatencyMs = Number($8);
        backend.maxLatencyMs = Number($9);
        backend.p50Ms = Number($10);
        backend.p90Ms = Number($11);
        backend.async = !!Number($12);
        backend.inflight = 0;
        backend.updatedAt = Date.now();
      }, s->url,
         (double)s->size,
         (double)s->chunk_size,
         (double)s->reads,
         (double)s->read_bytes,
         (double)s->range_fetches,
         (double)s->range_bytes,
         (double)s->errors,
         s->total_latency_ms,
         s->max_latency_ms,
         p50,
         p90,
         s->async_fetch ? 1 : 0);
}

EM_ASYNC_JS(int, browser_http_fetch_range_async,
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
    const root = globalThis.__qemuWasm64BlockWorkerStats ||
      (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} });
    const backend = root.backends[url] || (root.backends[url] = {
      url,
      backend: 'browser-http',
      readOnly: true,
      reads: 0,
      readBytes: 0,
      rangeFetches: 0,
      rangeBytes: 0,
      inflight: 0,
      errors: [],
      recentRanges: [],
    });
    backend.inflight++;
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
      backend.reads++;
      backend.readBytes += len;
      backend.rangeFetches++;
      backend.rangeBytes += len;
      backend.lastLatencyMs = elapsed;
      backend.maxLatencyMs = Math.max(backend.maxLatencyMs || 0, elapsed);
      backend.recentRanges.push({
        kind: 'async-worker',
        from,
        to,
        bytes: len,
        durationMs: elapsed,
        at: Date.now(),
      });
      if (backend.recentRanges.length > 64) {
        backend.recentRanges.shift();
      }
      return Math.max(1, Math.round(elapsed * 1000));
    } catch (err) {
      backend.errors.push(String(err));
      if (backend.errors.length > 16) {
        backend.errors.shift();
      }
      return -5;
    } finally {
      backend.inflight = Math.max(0, backend.inflight - 1);
    }
});

static int browser_http_read_range_sync(const char *url, uint64_t offset,
                                        size_t bytes, uint8_t *dst,
                                        double *latency_ms)
{
    double ret;

    if (bytes > INT_MAX) {
        return -EINVAL;
    }

    ret = EM_ASM_DOUBLE({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const url = UTF8ToString(ptrToNumber($0));
        const from = Number($1);
        const len = Number($2);
        const dst = ptrToNumber($3);
        const to = from + len - 1;
        const startedAt = performance.now();
        const root = globalThis.__qemuWasm64BlockWorkerStats ||
          (globalThis.__qemuWasm64BlockWorkerStats = { backends: {} });
        const backend = root.backends[url] || (root.backends[url] = {
          url,
          backend: 'browser-http',
          readOnly: true,
          reads: 0,
          readBytes: 0,
          rangeFetches: 0,
          rangeBytes: 0,
          inflight: 0,
          errors: [],
          recentRanges: [],
        });
        backend.inflight++;
        try {
          const xhr = new XMLHttpRequest();
          xhr.open('GET', url, false);
          xhr.responseType = 'arraybuffer';
          xhr.setRequestHeader('Range', 'bytes=' + from + '-' + to);
          xhr.send(null);
          if (xhr.status !== 206 && !(from === 0 && xhr.status >= 200 && xhr.status < 300)) {
            throw new Error('range failed: status=' + xhr.status + ' range=' + from + '-' + to);
          }
          const bytes = new Uint8Array(xhr.response || new ArrayBuffer(0));
          if (bytes.byteLength !== len) {
            throw new Error('short range: got=' + bytes.byteLength + ' want=' + len);
          }
          HEAPU8.set(bytes, dst);
          const elapsed = performance.now() - startedAt;
          backend.reads++;
          backend.readBytes += len;
          backend.rangeFetches++;
          backend.rangeBytes += len;
          backend.lastLatencyMs = elapsed;
          backend.maxLatencyMs = Math.max(backend.maxLatencyMs || 0, elapsed);
          backend.recentRanges.push({
            kind: 'sync-worker',
            from,
            to,
            bytes: len,
            durationMs: elapsed,
            at: Date.now(),
          });
          if (backend.recentRanges.length > 64) {
            backend.recentRanges.shift();
          }
          return elapsed;
        } catch (err) {
          backend.errors.push(String(err));
          if (backend.errors.length > 16) {
            backend.errors.shift();
          }
          return -5;
        } finally {
          backend.inflight = Math.max(0, backend.inflight - 1);
        }
      }, url, (double)offset, (double)bytes, dst);

    if (ret < 0) {
        return (int)ret;
    }
    *latency_ms = ret;
    return 0;
}

static int browser_http_read_range(BrowserHttpState *s, uint64_t offset,
                                   size_t bytes, uint8_t *dst,
                                   double *latency_ms)
{
    int ret;

    if (bytes > INT_MAX) {
        return -EINVAL;
    }

    *latency_ms = 0;
    if (s->async_fetch) {
        ret = browser_http_fetch_range_async(s->url, offset, bytes, dst,
                                             latency_ms);
        if (ret < 0) {
            return ret;
        }
        *latency_ms = ret / 1000.0;
        return 0;
    }
    return browser_http_read_range_sync(s->url, offset, bytes, dst, latency_ms);
}

static int browser_http_open(BlockDriverState *bs, QDict *options, int flags,
                             Error **errp)
{
    BrowserHttpState *s = bs->opaque;
    QemuOpts *opts;
    const char *url;
    int ret = 0;

    bdrv_graph_rdlock_main_loop();
    ret = bdrv_apply_auto_read_only(bs, "browser-http is read-only", errp);
    bdrv_graph_rdunlock_main_loop();
    if (ret < 0) {
        return ret;
    }

    opts = qemu_opts_create(&browser_http_runtime_opts, NULL, 0, &error_abort);
    if (!qemu_opts_absorb_qdict(opts, options, errp)) {
        ret = -EINVAL;
        goto out;
    }

    url = qemu_opt_get(opts, BROWSER_HTTP_OPT_URL);
    if (!url || !*url) {
        error_setg(errp, "browser-http requires a non-empty url option");
        ret = -EINVAL;
        goto out;
    }

    if (!qemu_opt_find(opts, BROWSER_HTTP_OPT_SIZE)) {
        error_setg(errp, "browser-http requires a size option");
        ret = -EINVAL;
        goto out;
    }

    s->url = g_strdup(url);
    s->size = qemu_opt_get_size(opts, BROWSER_HTTP_OPT_SIZE, 0);
    s->chunk_size = qemu_opt_get_size(opts, BROWSER_HTTP_OPT_CHUNK,
                                      BROWSER_HTTP_DEFAULT_CHUNK_SIZE);
    s->async_fetch = qemu_opt_get_bool(opts, BROWSER_HTTP_OPT_ASYNC, true);

    if (s->size == 0) {
        error_setg(errp, "browser-http size must be greater than zero");
        ret = -EINVAL;
        goto out;
    }
    if (s->chunk_size < BDRV_SECTOR_SIZE ||
        s->chunk_size > BROWSER_HTTP_MAX_CHUNK_SIZE) {
        error_setg(errp, "browser-http chunk size must be between %u and %u bytes",
                   (unsigned)BDRV_SECTOR_SIZE,
                   (unsigned)BROWSER_HTTP_MAX_CHUNK_SIZE);
        ret = -EINVAL;
        goto out;
    }

    bs->supported_write_flags = 0;
    pstrcpy(bs->filename, sizeof(bs->filename), s->url);
    snprintf(bs->exact_filename, sizeof(bs->exact_filename),
             "browser-http:url=%s;size=%" PRIu64 ";chunk=%" PRIu64 ";async=%s",
             s->url, s->size, s->chunk_size, s->async_fetch ? "on" : "off");
    browser_http_publish_stats(s);

out:
    qemu_opts_del(opts);
    return ret;
}

static void browser_http_close(BlockDriverState *bs)
{
    BrowserHttpState *s = bs->opaque;

    g_free(s->url);
    s->url = NULL;
}

static int64_t coroutine_fn GRAPH_RDLOCK
browser_http_co_getlength(BlockDriverState *bs)
{
    BrowserHttpState *s = bs->opaque;

    return s->size;
}

static int coroutine_fn GRAPH_RDLOCK
browser_http_co_preadv(BlockDriverState *bs, int64_t offset, int64_t bytes,
                       QEMUIOVector *qiov, BdrvRequestFlags flags)
{
    BrowserHttpState *s = bs->opaque;
    int64_t done = 0;

    if (offset < 0 || bytes < 0 || offset > s->size || bytes > s->size - offset) {
        return -EINVAL;
    }

    while (done < bytes) {
        uint64_t absolute = offset + done;
        uint64_t chunk_off = absolute % s->chunk_size;
        size_t cur = MIN((uint64_t)(bytes - done), s->chunk_size - chunk_off);
        g_autofree uint8_t *buf = NULL;
        double latency_ms = 0;
        int ret;

        buf = g_try_malloc(cur);
        if (!buf) {
            return -ENOMEM;
        }

        ret = browser_http_read_range(s, absolute, cur, buf, &latency_ms);
        if (ret < 0) {
            s->errors++;
            browser_http_publish_stats(s);
            return ret;
        }

        if (qemu_iovec_from_buf(qiov, done, buf, cur) != cur) {
            s->errors++;
            browser_http_publish_stats(s);
            return -EIO;
        }

        s->reads++;
        s->read_bytes += cur;
        s->range_fetches++;
        s->range_bytes += cur;
        browser_http_record_latency(s, latency_ms);
        done += cur;
    }

    browser_http_publish_stats(s);
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_http_co_pwritev(BlockDriverState *bs, int64_t offset, int64_t bytes,
                        QEMUIOVector *qiov, BdrvRequestFlags flags)
{
    return -EROFS;
}

static int coroutine_fn GRAPH_RDLOCK
browser_http_co_flush(BlockDriverState *bs)
{
    return 0;
}

static int coroutine_fn GRAPH_RDLOCK
browser_http_co_block_status(BlockDriverState *bs, unsigned int mode,
                             int64_t offset, int64_t bytes, int64_t *pnum,
                             int64_t *map, BlockDriverState **file)
{
    *pnum = bytes;
    *map = offset;
    *file = bs;
    return BDRV_BLOCK_DATA | BDRV_BLOCK_OFFSET_VALID;
}

static void browser_http_refresh_filename(BlockDriverState *bs)
{
    BrowserHttpState *s = bs->opaque;

    snprintf(bs->exact_filename, sizeof(bs->exact_filename),
             "browser-http:url=%s;size=%" PRIu64 ";chunk=%" PRIu64 ";async=%s",
             s->url, s->size, s->chunk_size, s->async_fetch ? "on" : "off");
}

static BlockDriver bdrv_browser_http = {
    .format_name            = "browser-http",
    .protocol_name          = "browser-http",
    .instance_size          = sizeof(BrowserHttpState),
    .bdrv_parse_filename    = browser_http_parse_filename,
    .bdrv_open              = browser_http_open,
    .bdrv_close             = browser_http_close,
    .bdrv_co_getlength      = browser_http_co_getlength,
    .bdrv_co_preadv         = browser_http_co_preadv,
    .bdrv_co_pwritev        = browser_http_co_pwritev,
    .bdrv_co_flush_to_disk  = browser_http_co_flush,
    .bdrv_co_block_status   = browser_http_co_block_status,
    .bdrv_refresh_filename  = browser_http_refresh_filename,
    .strong_runtime_opts    = browser_http_strong_runtime_opts,
};

static void browser_http_block_init(void)
{
    bdrv_register(&bdrv_browser_http);
}

block_init(browser_http_block_init);
