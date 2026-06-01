/*
 * QEMU I/O channels browser HTTP range driver.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef QIO_CHANNEL_BROWSER_HTTP_H
#define QIO_CHANNEL_BROWSER_HTTP_H

#include "io/channel.h"
#include "qom/object.h"

#define TYPE_QIO_CHANNEL_BROWSER_HTTP "qio-channel-browser-http"
OBJECT_DECLARE_SIMPLE_TYPE(QIOChannelBrowserHttp, QIO_CHANNEL_BROWSER_HTTP)

struct QIOChannelBrowserHttp {
    QIOChannel parent;

    char *url;
    uint64_t size;
    bool has_size;
    uint64_t offset;
    uint64_t chunk_size;
    bool async_fetch;
    bool closed;
    bool eof;

    uint8_t *cache;
    uint64_t cache_offset;
    size_t cache_len;
    size_t cache_pos;

    uint64_t reads;
    uint64_t read_bytes;
    uint64_t range_fetches;
    uint64_t range_bytes;
    uint64_t cache_hits;
    uint64_t cache_read_bytes;
    uint64_t errors;
    double total_latency_ms;
    double max_latency_ms;
};

QIOChannelBrowserHttp *
qio_channel_browser_http_new_uri(const char *uri, Error **errp);

#endif /* QIO_CHANNEL_BROWSER_HTTP_H */
