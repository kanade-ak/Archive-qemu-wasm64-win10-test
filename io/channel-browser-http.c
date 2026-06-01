/*
 * Browser HTTP range QIOChannel for QEMU wasm builds.
 *
 * This channel is intentionally read-only and sequential. It exists for
 * incoming migration streams, so the browser build can restore from a
 * checkpoint without routing the migration file through Emscripten's FS.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "qemu/osdep.h"
#include "io/channel-browser-http.h"
#include "qapi/error.h"
#include "qemu/cutils.h"
#include "qemu/module.h"

#include <emscripten.h>
#include <emscripten/em_js.h>

#define BROWSER_HTTP_PREFIX "browser-http:"
#define BROWSER_HTTP_OPT_URL   "url"
#define BROWSER_HTTP_OPT_SIZE  "size"
#define BROWSER_HTTP_OPT_CHUNK "chunk"
#define BROWSER_HTTP_OPT_ASYNC "async"
#define BROWSER_HTTP_DEFAULT_CHUNK_SIZE (16ULL * 1024 * 1024)
#define BROWSER_HTTP_MAX_CHUNK_SIZE (128ULL * 1024 * 1024)

typedef struct QIOChannelBrowserHttpSource QIOChannelBrowserHttpSource;
struct QIOChannelBrowserHttpSource {
    GSource parent;
    QIOChannelBrowserHttp *bioc;
    GIOCondition condition;
};

static void qio_channel_browser_http_publish_stats(QIOChannelBrowserHttp *bioc)
{
    MAIN_THREAD_EM_ASM({
        const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
        const url = UTF8ToString(ptrToNumber($0));
        const root = globalThis.__qemuWasm64MigrationStats ||
          (globalThis.__qemuWasm64MigrationStats = { incoming: {} });
        const incoming = root.incoming[url] || (root.incoming[url] = {
          url,
          backend: 'browser-http',
          readOnly: true,
          errors: [],
        });
        incoming.size = Number($1);
        incoming.hasSize = !!Number($2);
        incoming.offset = Number($3);
        incoming.chunkSize = Number($4);
        incoming.reads = Number($5);
        incoming.readBytes = Number($6);
        incoming.rangeFetches = Number($7);
        incoming.rangeBytes = Number($8);
        incoming.cacheHits = Number($9);
        incoming.cacheReadBytes = Number($10);
        incoming.errorCount = Number($11);
        incoming.totalLatencyMs = Number($12);
        incoming.maxLatencyMs = Number($13);
        incoming.async = !!Number($14);
        incoming.eof = !!Number($15);
        incoming.updatedAt = Date.now();
      }, bioc->url,
         (double)bioc->size,
         bioc->has_size ? 1 : 0,
         (double)bioc->offset,
         (double)bioc->chunk_size,
         (double)bioc->reads,
         (double)bioc->read_bytes,
         (double)bioc->range_fetches,
         (double)bioc->range_bytes,
         (double)bioc->cache_hits,
         (double)bioc->cache_read_bytes,
         (double)bioc->errors,
         bioc->total_latency_ms,
         bioc->max_latency_ms,
         bioc->async_fetch ? 1 : 0,
         bioc->eof ? 1 : 0);
}

EM_ASYNC_JS(int, qio_channel_browser_http_fetch_range_async,
            (const char *url_ptr, double offset, int length, uint8_t *dst,
             double *actual_out, double *latency_out, double *size_out,
             int *cache_hit_out), {
    const ptrToNumber = value => typeof value === 'bigint' ? Number(value) : value;
    const url = UTF8ToString(ptrToNumber(url_ptr));
    const from = Number(offset);
    const len = Number(length);
    const dstNum = ptrToNumber(dst);
    const actualOut = ptrToNumber(actual_out);
    const latencyOut = ptrToNumber(latency_out);
    const sizeOut = ptrToNumber(size_out);
    const cacheHitOut = ptrToNumber(cache_hit_out);
    const to = from + len - 1;
    const startedAt = performance.now();
    const root = globalThis.__qemuWasm64MigrationWorkerStats ||
      (globalThis.__qemuWasm64MigrationWorkerStats = { incoming: {} });
    const incoming = root.incoming[url] || (root.incoming[url] = {
      url,
      backend: 'browser-http',
      readOnly: true,
      reads: 0,
      readBytes: 0,
      rangeFetches: 0,
      rangeBytes: 0,
      cacheHits: 0,
      cacheMisses: 0,
      cacheReadBytes: 0,
      cacheWrites: 0,
      cacheWriteBytes: 0,
      cacheErrors: 0,
      pendingWrites: 0,
      inflight: 0,
      errors: [],
      recentRanges: [],
    });
    const env = globalThis.__qemuWasm64Env || {};
    const flag = value => /^(1|on|true|yes|idb|indexeddb)$/i.test(String(value || ""));
    const cacheEnabled = flag(env.QEMU_WASM64_MIGRATION_CACHE) ||
      flag(env.QEMU_WASM64_BROWSER_HTTP_MIGRATION_CACHE);
    const cacheWriteThrough =
      flag(env.QEMU_WASM64_MIGRATION_CACHE_WRITE_THROUGH);
    const cacheWriteMode = String(env.QEMU_WASM64_MIGRATION_CACHE_WRITE_MODE ||
      env.QEMU_WASM64_MIGRATION_CACHE_MODE || "inline").toLowerCase();
    const postRestoreCache =
      /^(post-restore|postrestore|defer|warm)$/i.test(cacheWriteMode);
    const warmDelayMs = Math.max(0, Math.min(120000,
      Number(env.QEMU_WASM64_MIGRATION_CACHE_WARM_DELAY_MS || 0) || 0));
    const cacheNamespace = String(env.QEMU_WASM64_MIGRATION_CACHE_ID ||
      env.QEMU_WASM64_MIGRATION_CACHE_MANIFEST || new URL(url, location.href).href);
    const makeCacheKey = (rangeFrom, rangeLen) =>
      cacheNamespace + ':' + rangeFrom + ':' + rangeLen;
    const cacheKey = makeCacheKey(from, len);
    const queueKey = cacheNamespace + '|' + url;
    const pushRecent = entry => {
      incoming.recentRanges.push(entry);
      if (incoming.recentRanges.length > 64) {
        incoming.recentRanges.shift();
      }
    };
    const pushError = err => {
      incoming.errors.push(String(err));
      if (incoming.errors.length > 16) {
        incoming.errors.shift();
      }
    };
    const idbRequest = request => new Promise((resolve, reject) => {
      request.onsuccess = () => resolve(request.result);
      request.onerror = () => reject(request.error || new Error('IndexedDB request failed'));
    });
    const openCacheDb = () => {
      if (!cacheEnabled || !('indexedDB' in globalThis)) {
        return null;
      }
      if (!globalThis.__qemuWasm64MigrationCacheDbPromise) {
        globalThis.__qemuWasm64MigrationCacheDbPromise = new Promise((resolve, reject) => {
          const request = indexedDB.open('qemu-wasm64-browser2-migration-cache-v1', 1);
          request.onupgradeneeded = () => {
            const db = request.result;
            if (!db.objectStoreNames.contains('ranges')) {
              db.createObjectStore('ranges', { keyPath: 'key' });
            }
          };
          request.onsuccess = () => resolve(request.result);
          request.onerror = () => reject(request.error || new Error('IndexedDB open failed'));
        });
      }
      return globalThis.__qemuWasm64MigrationCacheDbPromise;
    };
    const readCacheKey = async key => {
      const db = await openCacheDb();
      if (!db) {
        return null;
      }
      const tx = db.transaction('ranges', 'readonly');
      return idbRequest(tx.objectStore('ranges').get(key));
    };
    const readCache = async () => readCacheKey(cacheKey);
    const writeCacheEntry = async (key, rangeFrom, rangeLen, bytes, totalSize) => {
      const db = await openCacheDb();
      if (!db) {
        return;
      }
      const arrayBuffer = bytes.buffer.slice(
        bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
      const tx = db.transaction('ranges', 'readwrite');
      await idbRequest(tx.objectStore('ranges').put({
        key,
        namespace: cacheNamespace,
        url,
        from: rangeFrom,
        to: rangeFrom + Math.max(0, bytes.byteLength - 1),
        requestedLength: rangeLen,
        bytes: arrayBuffer,
        size: Number.isFinite(totalSize) ? totalSize : -1,
        updatedAt: Date.now(),
      }));
    };
    const writeCache = async (bytes, totalSize) =>
      writeCacheEntry(cacheKey, from, len, bytes, totalSize);
    const queuePostRestoreWarm = (rangeFrom, rangeLen, totalSize) => {
      if (!cacheEnabled || !postRestoreCache) {
        return null;
      }
      const queues = globalThis.__qemuWasm64MigrationCacheWarmQueues ||
        (globalThis.__qemuWasm64MigrationCacheWarmQueues = new Map());
      const queue = queues.get(queueKey) || {
        url,
        namespace: cacheNamespace,
        ranges: new Map(),
        totalSize: Number.isFinite(totalSize) ? totalSize : -1,
        scheduled: false,
      };
      queue.totalSize = Number.isFinite(totalSize) ? totalSize : queue.totalSize;
      queue.ranges.set(makeCacheKey(rangeFrom, rangeLen), {
        from: rangeFrom,
        length: rangeLen,
      });
      queues.set(queueKey, queue);
      incoming.cacheWriteMode = cacheWriteMode;
      incoming.cacheWarmQueuedRanges = queue.ranges.size;
      return queue;
    };
    const schedulePostRestoreWarm = queue => {
      if (!queue || queue.scheduled) {
        return;
      }
      queue.scheduled = true;
      const warmers = globalThis.__qemuWasm64MigrationCacheWarmers ||
        (globalThis.__qemuWasm64MigrationCacheWarmers = new Set());
      setTimeout(async () => {
        if (warmers.has(queueKey)) {
          return;
        }
        warmers.add(queueKey);
        incoming.cacheWarmStatus = 'running';
        incoming.cacheWarmStartedAt = Date.now();
        try {
          const ranges = Array.from(queue.ranges.values())
            .sort((a, b) => a.from - b.from);
          for (const range of ranges) {
            const key = makeCacheKey(range.from, range.length);
            const existing = await readCacheKey(key);
            if (existing?.bytes) {
              incoming.cacheWarmExisting =
                (incoming.cacheWarmExisting || 0) + 1;
              continue;
            }
            const warmStartedAt = performance.now();
            const rangeTo = range.from + range.length - 1;
            const response = await fetch(url, {
              headers: { Range: 'bytes=' + range.from + '-' + rangeTo },
              cache: 'no-store',
            });
            if (response.status !== 206) {
              throw new Error('warm range failed: status=' + response.status +
                              ' range=' + range.from + '-' + rangeTo);
            }
            const warmBytes = new Uint8Array(await response.arrayBuffer());
            if (warmBytes.byteLength > range.length) {
              throw new Error('oversized warm range: got=' +
                              warmBytes.byteLength + ' want<=' + range.length);
            }
            incoming.cacheWarmFetches =
              (incoming.cacheWarmFetches || 0) + 1;
            incoming.cacheWarmBytes =
              (incoming.cacheWarmBytes || 0) + warmBytes.byteLength;
            incoming.pendingWrites++;
            try {
              await writeCacheEntry(key, range.from, range.length, warmBytes,
                                    queue.totalSize);
              incoming.cacheWrites++;
              incoming.cacheWarmWrites =
                (incoming.cacheWarmWrites || 0) + 1;
              incoming.cacheWriteBytes += warmBytes.byteLength;
              incoming.lastCacheWriteMs = performance.now() - warmStartedAt;
              incoming.maxCacheWriteMs = Math.max(
                incoming.maxCacheWriteMs || 0, incoming.lastCacheWriteMs);
            } finally {
              incoming.pendingWrites =
                Math.max(0, incoming.pendingWrites - 1);
            }
          }
          incoming.cacheWarmStatus = 'complete';
          incoming.cacheWarmCompletedAt = Date.now();
        } catch (err) {
          incoming.cacheErrors++;
          incoming.cacheWarmStatus = 'error';
          pushError('migration cache warm: ' + String(err));
        } finally {
          warmers.delete(queueKey);
          incoming.updatedAt = Date.now();
        }
      }, warmDelayMs);
    };
    if (cacheHitOut) {
      HEAP32[cacheHitOut >> 2] = 0;
    }
    incoming.inflight++;
    try {
      if (cacheEnabled) {
        incoming.cacheEnabled = true;
        incoming.cacheBackend = 'indexeddb';
        incoming.cacheNamespace = cacheNamespace;
        try {
          const row = await readCache();
          if (row?.bytes) {
            const bytes = row.bytes instanceof Uint8Array ?
              row.bytes : new Uint8Array(row.bytes);
            if (bytes.byteLength > len) {
              throw new Error('oversized cache range: got=' + bytes.byteLength +
                              ' want<=' + len);
            }
            HEAPU8.set(bytes, dstNum);
            const elapsed = performance.now() - startedAt;
            HEAPF64[actualOut >> 3] = bytes.byteLength;
            HEAPF64[latencyOut >> 3] = elapsed;
            HEAPF64[sizeOut >> 3] = Number.isFinite(row.size) ? row.size : -1;
            if (cacheHitOut) {
              HEAP32[cacheHitOut >> 2] = 1;
            }
            incoming.reads++;
            incoming.readBytes += bytes.byteLength;
            incoming.cacheHits++;
            incoming.cacheReadBytes += bytes.byteLength;
            incoming.lastLatencyMs = elapsed;
            incoming.maxLatencyMs = Math.max(incoming.maxLatencyMs || 0, elapsed);
            pushRecent({
              kind: 'idb-cache-hit',
              from,
              to: from + Math.max(0, bytes.byteLength - 1),
              bytes: bytes.byteLength,
              durationMs: elapsed,
              at: Date.now(),
            });
            return 0;
          }
          incoming.cacheMisses++;
        } catch (err) {
          incoming.cacheErrors++;
          pushError('migration cache read: ' + String(err));
        }
      }
      const response = await fetch(url, {
        headers: { Range: 'bytes=' + from + '-' + to },
        cache: 'no-store',
      });
      const contentRange = response.headers.get('Content-Range') || "";
      const slash = contentRange.lastIndexOf('/');
      const total = slash >= 0 ? Number(contentRange.slice(slash + 1)) : NaN;
      HEAPF64[sizeOut >> 3] = Number.isFinite(total) ? total : -1;
      if (response.status === 416) {
        HEAPF64[actualOut >> 3] = 0;
        HEAPF64[latencyOut >> 3] = performance.now() - startedAt;
        return 0;
      }
      if (response.status !== 206) {
        throw new Error('range failed: status=' + response.status + ' range=' + from + '-' + to);
      }
      const bytes = new Uint8Array(await response.arrayBuffer());
      if (bytes.byteLength > len) {
        throw new Error('oversized range: got=' + bytes.byteLength + ' want<=' + len);
      }
      HEAPU8.set(bytes, dstNum);
      const elapsed = performance.now() - startedAt;
      HEAPF64[actualOut >> 3] = bytes.byteLength;
      HEAPF64[latencyOut >> 3] = elapsed;
      incoming.reads++;
      incoming.readBytes += bytes.byteLength;
      incoming.rangeFetches++;
      incoming.rangeBytes += bytes.byteLength;
      incoming.lastLatencyMs = elapsed;
      incoming.maxLatencyMs = Math.max(incoming.maxLatencyMs || 0, elapsed);
      pushRecent({
        kind: 'async-worker',
        from,
        to: from + Math.max(0, bytes.byteLength - 1),
        bytes: bytes.byteLength,
        durationMs: elapsed,
        at: Date.now(),
      });
      if (cacheEnabled && postRestoreCache && bytes.byteLength > 0) {
        const queue = queuePostRestoreWarm(from, len, total);
        if ((Number.isFinite(total) && from + bytes.byteLength >= total) ||
            bytes.byteLength < len) {
          schedulePostRestoreWarm(queue);
        }
      } else if (cacheEnabled && bytes.byteLength > 0) {
        const writeStartedAt = performance.now();
        const write = writeCache(bytes, total).then(() => {
          incoming.cacheWrites++;
          incoming.cacheWriteBytes += bytes.byteLength;
          incoming.lastCacheWriteMs = performance.now() - writeStartedAt;
          incoming.maxCacheWriteMs = Math.max(
            incoming.maxCacheWriteMs || 0, incoming.lastCacheWriteMs);
          incoming.updatedAt = Date.now();
        }).catch(err => {
          incoming.cacheErrors++;
          pushError('migration cache write: ' + String(err));
        }).finally(() => {
          incoming.pendingWrites = Math.max(0, incoming.pendingWrites - 1);
          incoming.updatedAt = Date.now();
        });
        incoming.pendingWrites++;
        if (cacheWriteThrough) {
          await write;
        }
      }
      return 0;
    } catch (err) {
      pushError(err);
      return -5;
    } finally {
      incoming.inflight = Math.max(0, incoming.inflight - 1);
    }
});

static int qio_channel_browser_http_fetch_range(QIOChannelBrowserHttp *bioc,
                                                uint64_t offset,
                                                size_t bytes,
                                                uint8_t *dst,
                                                size_t *actual,
                                                double *latency_ms,
                                                bool *cache_hit)
{
    double actual_out = 0;
    double latency_out = 0;
    double size_out = -1;
    int cache_hit_out = 0;
    int ret;

    if (bytes > INT_MAX) {
        return -EINVAL;
    }

    /*
     * Asyncify-backed fetch is the root fix. The async flag is kept in the URI
     * for parity with block/browser-http, but migration does not provide a
     * synchronous fallback because that would reintroduce sync XHR warnings.
     */
    if (!bioc->async_fetch) {
        return -ENOTSUP;
    }

    ret = qio_channel_browser_http_fetch_range_async(
        bioc->url, offset, bytes, dst, &actual_out, &latency_out, &size_out,
        &cache_hit_out);
    if (ret < 0) {
        return ret;
    }

    *actual = actual_out;
    *latency_ms = latency_out;
    *cache_hit = cache_hit_out != 0;
    if (size_out >= 0) {
        bioc->size = size_out;
        bioc->has_size = true;
    }
    return 0;
}

static bool qio_channel_browser_http_parse_bool(const char *value,
                                                bool fallback)
{
    if (!value || !*value) {
        return fallback;
    }
    if (!g_ascii_strcasecmp(value, "1") ||
        !g_ascii_strcasecmp(value, "on") ||
        !g_ascii_strcasecmp(value, "true") ||
        !g_ascii_strcasecmp(value, "yes")) {
        return true;
    }
    if (!g_ascii_strcasecmp(value, "0") ||
        !g_ascii_strcasecmp(value, "off") ||
        !g_ascii_strcasecmp(value, "false") ||
        !g_ascii_strcasecmp(value, "no")) {
        return false;
    }
    return fallback;
}

static void qio_channel_browser_http_parse_pair(GHashTable *options, char *pair)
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
        g_hash_table_replace(options, g_strdup(pair), g_strdup(eq));
    }
}

static int qio_channel_browser_http_parse_uri(QIOChannelBrowserHttp *bioc,
                                              const char *uri, Error **errp)
{
    const char *payload;
    g_autofree char *copy = NULL;
    g_autoptr(GHashTable) options = NULL;
    char *p;
    char *next;
    const char *url;
    const char *size;
    const char *chunk;
    const char *async;
    uint64_t parsed_size;
    int ret;

    if (!strstart(uri, BROWSER_HTTP_PREFIX, &payload)) {
        error_setg(errp, "browser HTTP channel URI must start with '%s'",
                   BROWSER_HTTP_PREFIX);
        return -1;
    }

    options = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    copy = g_strdup(payload);
    p = copy;
    while (p && *p) {
        next = strpbrk(p, ";,");
        if (next) {
            *next++ = '\0';
        }
        qio_channel_browser_http_parse_pair(options, p);
        p = next;
    }

    url = g_hash_table_lookup(options, BROWSER_HTTP_OPT_URL);
    if (!url || !*url) {
        error_setg(errp, "browser HTTP channel requires a non-empty url option");
        return -1;
    }

    bioc->url = g_strdup(url);
    bioc->chunk_size = BROWSER_HTTP_DEFAULT_CHUNK_SIZE;
    chunk = g_hash_table_lookup(options, BROWSER_HTTP_OPT_CHUNK);
    if (chunk && *chunk) {
        ret = qemu_strtosz(chunk, NULL, &bioc->chunk_size);
        if (ret) {
            error_setg_errno(errp, -ret, "browser HTTP channel has bad chunk %s",
                             chunk);
            return -1;
        }
    }
    if (bioc->chunk_size == 0 ||
        bioc->chunk_size > BROWSER_HTTP_MAX_CHUNK_SIZE) {
        error_setg(errp, "browser HTTP channel chunk size must be 1..%u bytes",
                   (unsigned)BROWSER_HTTP_MAX_CHUNK_SIZE);
        return -1;
    }

    size = g_hash_table_lookup(options, BROWSER_HTTP_OPT_SIZE);
    if (size && *size) {
        ret = qemu_strtosz(size, NULL, &parsed_size);
        if (ret) {
            error_setg_errno(errp, -ret, "browser HTTP channel has bad size %s",
                             size);
            return -1;
        }
        bioc->size = parsed_size;
        bioc->has_size = true;
    }

    async = g_hash_table_lookup(options, BROWSER_HTTP_OPT_ASYNC);
    bioc->async_fetch = qio_channel_browser_http_parse_bool(async, true);
    bioc->cache = g_malloc(bioc->chunk_size);
    bioc->cache_offset = 0;
    bioc->cache_len = 0;
    bioc->cache_pos = 0;
    return 0;
}

QIOChannelBrowserHttp *
qio_channel_browser_http_new_uri(const char *uri, Error **errp)
{
    QIOChannelBrowserHttp *bioc;

    bioc = QIO_CHANNEL_BROWSER_HTTP(object_new(TYPE_QIO_CHANNEL_BROWSER_HTTP));
    if (qio_channel_browser_http_parse_uri(bioc, uri, errp) < 0) {
        object_unref(OBJECT(bioc));
        return NULL;
    }
    qio_channel_set_feature(QIO_CHANNEL(bioc), QIO_CHANNEL_FEATURE_SEEKABLE);
    qio_channel_browser_http_publish_stats(bioc);
    return bioc;
}

static void qio_channel_browser_http_finalize(Object *obj)
{
    QIOChannelBrowserHttp *bioc = QIO_CHANNEL_BROWSER_HTTP(obj);

    g_free(bioc->url);
    g_free(bioc->cache);
}

static int qio_channel_browser_http_refill(QIOChannelBrowserHttp *bioc,
                                           size_t want, Error **errp)
{
    size_t fetch_len;
    size_t actual = 0;
    double latency_ms = 0;
    bool cache_hit = false;
    int ret;

    if (bioc->has_size && bioc->offset >= bioc->size) {
        bioc->eof = true;
        qio_channel_browser_http_publish_stats(bioc);
        return 0;
    }

    fetch_len = MAX(want, (size_t)bioc->chunk_size);
    fetch_len = MIN(fetch_len, (size_t)bioc->chunk_size);
    if (bioc->has_size) {
        fetch_len = MIN(fetch_len, (size_t)(bioc->size - bioc->offset));
    }
    if (fetch_len == 0) {
        bioc->eof = true;
        return 0;
    }

    ret = qio_channel_browser_http_fetch_range(bioc, bioc->offset, fetch_len,
                                               bioc->cache, &actual,
                                               &latency_ms, &cache_hit);
    if (ret < 0) {
        bioc->errors++;
        qio_channel_browser_http_publish_stats(bioc);
        error_setg_errno(errp, -ret, "Unable to fetch browser HTTP range");
        return -1;
    }

    if (cache_hit) {
        bioc->cache_hits++;
        bioc->cache_read_bytes += actual;
    } else {
        bioc->range_fetches++;
        bioc->range_bytes += actual;
    }
    bioc->total_latency_ms += latency_ms;
    bioc->max_latency_ms = MAX(bioc->max_latency_ms, latency_ms);
    bioc->cache_offset = bioc->offset;
    bioc->cache_len = actual;
    bioc->cache_pos = 0;
    if (actual < fetch_len) {
        bioc->eof = true;
        if (!bioc->has_size) {
            bioc->size = bioc->offset + actual;
            bioc->has_size = true;
        }
    }
    qio_channel_browser_http_publish_stats(bioc);
    return actual > 0 ? 1 : 0;
}

static ssize_t qio_channel_browser_http_readv(QIOChannel *ioc,
                                              const struct iovec *iov,
                                              size_t niov,
                                              int **fds G_GNUC_UNUSED,
                                              size_t *nfds G_GNUC_UNUSED,
                                              int flags G_GNUC_UNUSED,
                                              Error **errp)
{
    QIOChannelBrowserHttp *bioc = QIO_CHANNEL_BROWSER_HTTP(ioc);
    ssize_t done = 0;

    if (bioc->closed) {
        error_setg_errno(errp, EINVAL, "Channel is closed");
        return -1;
    }

    for (size_t i = 0; i < niov; i++) {
        uint8_t *dst = iov[i].iov_base;
        size_t remaining = iov[i].iov_len;

        while (remaining > 0) {
            size_t available = bioc->cache_len - bioc->cache_pos;
            size_t cur;
            int ret;

            if (available == 0) {
                if (bioc->eof) {
                    return done;
                }
                ret = qio_channel_browser_http_refill(bioc, remaining, errp);
                if (ret < 0) {
                    return done ? done : -1;
                }
                if (ret == 0) {
                    return done;
                }
                available = bioc->cache_len - bioc->cache_pos;
            }

            cur = MIN(remaining, available);
            memcpy(dst, bioc->cache + bioc->cache_pos, cur);
            bioc->cache_pos += cur;
            bioc->offset += cur;
            bioc->reads++;
            bioc->read_bytes += cur;
            done += cur;
            dst += cur;
            remaining -= cur;
            if (bioc->has_size && bioc->offset >= bioc->size) {
                bioc->eof = true;
                qio_channel_browser_http_publish_stats(bioc);
            }
        }
    }

    return done;
}

static ssize_t qio_channel_browser_http_writev(QIOChannel *ioc,
                                               const struct iovec *iov,
                                               size_t niov,
                                               int *fds G_GNUC_UNUSED,
                                               size_t nfds G_GNUC_UNUSED,
                                               int flags G_GNUC_UNUSED,
                                               Error **errp)
{
    error_setg_errno(errp, EROFS, "Browser HTTP channel is read-only");
    return -1;
}

static int qio_channel_browser_http_set_blocking(QIOChannel *ioc G_GNUC_UNUSED,
                                                 bool enabled G_GNUC_UNUSED,
                                                 Error **errp G_GNUC_UNUSED)
{
    return 0;
}

static off_t qio_channel_browser_http_seek(QIOChannel *ioc,
                                           off_t offset,
                                           int whence,
                                           Error **errp)
{
    QIOChannelBrowserHttp *bioc = QIO_CHANNEL_BROWSER_HTTP(ioc);
    uint64_t base;
    uint64_t target;

    switch (whence) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = bioc->offset;
        break;
    case SEEK_END:
        if (!bioc->has_size) {
            error_setg(errp, "Cannot seek from end before remote size is known");
            return -1;
        }
        base = bioc->size;
        break;
    default:
        error_setg(errp, "Invalid seek whence %d", whence);
        return -1;
    }

    if (offset < 0 && (uint64_t)(-offset) > base) {
        error_setg_errno(errp, EINVAL, "Negative browser HTTP channel seek");
        return -1;
    }
    target = offset < 0 ? base - (uint64_t)(-offset) : base + offset;
    if (bioc->has_size && target > bioc->size) {
        error_setg_errno(errp, EINVAL, "Browser HTTP channel seek past EOF");
        return -1;
    }

    bioc->offset = target;
    bioc->eof = false;
    if (target < bioc->cache_offset ||
        target >= bioc->cache_offset + bioc->cache_len) {
        bioc->cache_len = 0;
        bioc->cache_pos = 0;
    } else {
        bioc->cache_pos = target - bioc->cache_offset;
    }
    qio_channel_browser_http_publish_stats(bioc);
    return target;
}

static int qio_channel_browser_http_close(QIOChannel *ioc,
                                          Error **errp G_GNUC_UNUSED)
{
    QIOChannelBrowserHttp *bioc = QIO_CHANNEL_BROWSER_HTTP(ioc);

    bioc->closed = true;
    bioc->cache_len = 0;
    bioc->cache_pos = 0;
    qio_channel_browser_http_publish_stats(bioc);
    return 0;
}

static gboolean
qio_channel_browser_http_source_prepare(GSource *source,
                                        gint *timeout)
{
    QIOChannelBrowserHttpSource *bsource =
        (QIOChannelBrowserHttpSource *)source;

    *timeout = -1;
    return (G_IO_IN | G_IO_OUT) & bsource->condition;
}

static gboolean
qio_channel_browser_http_source_check(GSource *source)
{
    QIOChannelBrowserHttpSource *bsource =
        (QIOChannelBrowserHttpSource *)source;

    return (G_IO_IN | G_IO_OUT) & bsource->condition;
}

static gboolean
qio_channel_browser_http_source_dispatch(GSource *source,
                                         GSourceFunc callback,
                                         gpointer user_data)
{
    QIOChannelFunc func = (QIOChannelFunc)callback;
    QIOChannelBrowserHttpSource *bsource =
        (QIOChannelBrowserHttpSource *)source;

    return (*func)(QIO_CHANNEL(bsource->bioc),
                   ((G_IO_IN | G_IO_OUT) & bsource->condition),
                   user_data);
}

static void
qio_channel_browser_http_source_finalize(GSource *source)
{
    QIOChannelBrowserHttpSource *bsource =
        (QIOChannelBrowserHttpSource *)source;

    object_unref(OBJECT(bsource->bioc));
}

static GSourceFuncs qio_channel_browser_http_source_funcs = {
    qio_channel_browser_http_source_prepare,
    qio_channel_browser_http_source_check,
    qio_channel_browser_http_source_dispatch,
    qio_channel_browser_http_source_finalize,
};

static GSource *qio_channel_browser_http_create_watch(QIOChannel *ioc,
                                                      GIOCondition condition)
{
    QIOChannelBrowserHttp *bioc = QIO_CHANNEL_BROWSER_HTTP(ioc);
    QIOChannelBrowserHttpSource *bsource;
    GSource *source;

    source = g_source_new(&qio_channel_browser_http_source_funcs,
                          sizeof(QIOChannelBrowserHttpSource));
    bsource = (QIOChannelBrowserHttpSource *)source;
    bsource->bioc = bioc;
    object_ref(OBJECT(bioc));
    bsource->condition = condition;
    return source;
}

static void qio_channel_browser_http_class_init(ObjectClass *klass,
                                               const void *class_data G_GNUC_UNUSED)
{
    QIOChannelClass *ioc_klass = QIO_CHANNEL_CLASS(klass);

    ioc_klass->io_writev = qio_channel_browser_http_writev;
    ioc_klass->io_readv = qio_channel_browser_http_readv;
    ioc_klass->io_set_blocking = qio_channel_browser_http_set_blocking;
    ioc_klass->io_seek = qio_channel_browser_http_seek;
    ioc_klass->io_close = qio_channel_browser_http_close;
    ioc_klass->io_create_watch = qio_channel_browser_http_create_watch;
}

static const TypeInfo qio_channel_browser_http_info = {
    .parent = TYPE_QIO_CHANNEL,
    .name = TYPE_QIO_CHANNEL_BROWSER_HTTP,
    .instance_size = sizeof(QIOChannelBrowserHttp),
    .instance_finalize = qio_channel_browser_http_finalize,
    .class_init = qio_channel_browser_http_class_init,
};

static void qio_channel_browser_http_register_types(void)
{
    type_register_static(&qio_channel_browser_http_info);
}

type_init(qio_channel_browser_http_register_types);
