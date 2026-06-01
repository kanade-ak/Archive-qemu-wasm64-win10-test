#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-memory64-mode2-boundary-probe.sh [options]

Options:
  --artifact-dir DIR     Artifact directory. Default:
                         /home/kokoa/src/artifacts-memory64-mode2-boundary-YYYYmmdd-HHMMSS
  --target-pages N       Pages to grow to. Default: 49152 (3GiB)
  --max-pages N          Memory maximum. Default: 65536 (4GiB)
  --browser NAME         chromium or firefox. Default: chromium
  --server MODE          auto, docker, or python. Default: auto
  --timeout-ms MS        Browser wait timeout. Default: 120000
  --keep-server          Leave the HTTP server running.
  -h, --help             Show this help.

This is a standalone browser probe for Emscripten MEMORY64=2 style memory:
shared wasm32 memory with a 65536-page / 4GiB ceiling. It does not use
address: "i64"; the goal is to stress the 32-bit lowered path near the 4GiB
boundary separately from true Memory64.
EOF
}

find_port() {
    python3 - <<'PY'
import socket

with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
    s.bind(("127.0.0.1", 0))
    print(s.getsockname()[1])
PY
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)
if [ -z "${NODE_PATH:-}" ] &&
   [ -d /home/kokoa/src/qemu-wasm64-node/node_modules ]; then
    export NODE_PATH=/home/kokoa/src/qemu-wasm64-node/node_modules
fi

artifact_dir=
target_pages=49152
max_pages=65536
browser=chromium
server=auto
timeout_ms=120000
keep_server=0
server_pid=
port=
container=

while [ "$#" -gt 0 ]; do
    case "$1" in
        --artifact-dir) artifact_dir=$2; shift 2 ;;
        --target-pages) target_pages=$2; shift 2 ;;
        --max-pages) max_pages=$2; shift 2 ;;
        --browser) browser=$2; shift 2 ;;
        --server) server=$2; shift 2 ;;
        --timeout-ms) timeout_ms=$2; shift 2 ;;
        --keep-server) keep_server=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

for value_name in target_pages max_pages timeout_ms; do
    value=${!value_name}
    case "$value" in
        ''|*[!0-9]*) echo "--${value_name//_/-} must be an integer" >&2; exit 2 ;;
    esac
done
if [ "$target_pages" -lt 1 ] || [ "$target_pages" -gt "$max_pages" ]; then
    echo "--target-pages must be between 1 and --max-pages" >&2
    exit 2
fi
if [ "$max_pages" -gt 65536 ]; then
    echo "--max-pages must be <= 65536 for MEMORY64=2 / wasm32 memory" >&2
    exit 2
fi

if [ -z "$artifact_dir" ]; then
    artifact_dir="/home/kokoa/src/artifacts-memory64-mode2-boundary-$(date +%Y%m%d-%H%M%S)"
fi
htdocs="${artifact_dir}/htdocs"
port=$(find_port)
container="qemu-wasm64-mode2-boundary-${port}"

case "$server" in
    auto)
        if [ -S /var/run/docker.sock ]; then
            server=docker
        else
            server=python
        fi
        ;;
    docker|python) ;;
    *) echo "unknown server: $server" >&2; exit 2 ;;
esac

cleanup() {
    if [ "$keep_server" -eq 0 ] && [ -n "$server_pid" ]; then
        kill "$server_pid" >/dev/null 2>&1 || true
        wait "$server_pid" >/dev/null 2>&1 || true
    fi
    if [ "$keep_server" -eq 0 ] && [ "$server" = docker ]; then
        docker rm -f "$container" >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT

mkdir -p "$htdocs"

cat >"${htdocs}/index.html" <<'HTML'
<!doctype html>
<meta charset="utf-8">
<body>pending
<script>
(async () => {
  const params = new URLSearchParams(location.search);
  const targetPages = Number(params.get('targetPages'));
  const maxPages = Number(params.get('maxPages'));
  const result = { done: false, targetPages, maxPages };
  function asPlainError(e) {
    return { name: e && e.name, message: e && e.message, stack: e && e.stack };
  }
  function writeByte(view, offset, value) {
    view.setUint8(offset, value);
    return view.getUint8(offset);
  }
  try {
    result.crossOriginIsolated = crossOriginIsolated;
    result.sharedArrayBuffer = typeof SharedArrayBuffer !== 'undefined';
    const mem = new WebAssembly.Memory({
      initial: 1,
      maximum: maxPages,
      shared: true,
    });
    result.initialBytes = mem.buffer.byteLength;
    result.initialPages = Math.floor(mem.buffer.byteLength / 65536);
    const growPages = targetPages - result.initialPages;
    if (growPages > 0) {
      result.growOldPages = mem.grow(growPages);
    } else {
      result.growOldPages = result.initialPages;
    }
    result.afterBytes = mem.buffer.byteLength;
    result.afterPages = Math.floor(mem.buffer.byteLength / 65536);
    result.maxBytes = maxPages * 65536;
    result.afterAtLeast2GiB = result.afterBytes >= 2147483648;
    result.afterAtLeast3GiB = result.afterBytes >= 3221225472;
    result.afterNear4GiB = result.afterBytes >= 4294901760;

    const view = new DataView(mem.buffer);
    const offsets = new Set([
      0,
      65535,
      Math.max(0, result.afterBytes - 65536),
      Math.max(0, result.afterBytes - 1),
    ]);
    if (result.afterBytes > 2147483648) {
      offsets.add(2147483648);
    }
    if (result.afterBytes > 3221225472) {
      offsets.add(3221225472);
    }
    if (result.afterBytes > 4294901760) {
      offsets.add(4294901760);
    }

    result.writes = [];
    let value = 0x31;
    for (const offset of [...offsets].sort((a, b) => a - b)) {
      const readBack = writeByte(view, offset, value);
      result.writes.push({ offset, value, readBack, ok: readBack === value });
      value = (value + 17) & 0xff;
    }
    result.pass = result.crossOriginIsolated &&
      result.sharedArrayBuffer &&
      result.afterPages === targetPages &&
      result.writes.every(w => w.ok);
    result.done = true;
  } catch (e) {
    result.error = asPlainError(e);
    result.pass = false;
    result.done = true;
  }
  document.body.textContent = JSON.stringify(result, null, 2);
  console.log('[memory64-mode2-boundary]', JSON.stringify(result));
})();
</script>
</body>
HTML

cat >"${artifact_dir}/probe.js" <<'JS'
const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

const url = process.argv[2];
const browserName = process.argv[3];
const timeoutMs = Number(process.argv[4]);
const artifactDir = process.argv[5];

(async () => {
  const browserType = browserName === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage();
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.stack || err.message}`));
  try {
    await page.goto(url, { waitUntil: 'load', timeout: 30000 });
    await page.waitForFunction(() => {
      const text = (document.body && document.body.textContent) || '';
      return text.includes('"done": true') || text.includes('"error"');
    }, { timeout: timeoutMs });
    const text = await page.textContent('body');
    fs.writeFileSync(path.join(artifactDir, 'summary.json'), text);
    fs.writeFileSync(path.join(artifactDir, 'console.txt'), logs.join('\n') + '\n');
    await page.screenshot({ path: path.join(artifactDir, 'screenshot.png'), fullPage: true });
    console.log(text);
    const parsed = JSON.parse(text);
    process.exit(parsed.pass ? 0 : 1);
  } finally {
    await browser.close();
  }
})().catch(err => {
  console.error(err.stack || err.message);
  process.exit(1);
});
JS

{
    echo "date=$(date -Is)"
    echo "repo=$repo_dir"
    echo "target_pages=$target_pages"
    echo "max_pages=$max_pages"
    echo "browser=$browser"
    echo "server=$server"
    echo "port=$port"
    echo "container=$container"
    echo "NODE_PATH=${NODE_PATH:-}"
    git -C "$repo_dir" log --oneline -1
} >"${artifact_dir}/metadata.txt"

if [ "$server" = docker ]; then
    docker rm -f "$container" >/dev/null 2>&1 || true
    docker run -d --name "$container" \
        -p "127.0.0.1:${port}:80" \
        -v "${htdocs}:/usr/local/apache2/htdocs:ro" \
        -v "${script_dir}/httpd-headers.conf:/usr/local/apache2/conf/extra/httpd-headers.conf:ro" \
        --entrypoint /bin/sh httpd \
        -c 'echo "Include conf/extra/httpd-headers.conf" >> /usr/local/apache2/conf/httpd.conf && httpd-foreground' \
        >"${artifact_dir}/container.id"
else
    python3 - "$htdocs" "$port" >"${artifact_dir}/http.log" 2>&1 <<'PY' &
import http.server
import os
import socketserver
import sys

htdocs = sys.argv[1]
port = int(sys.argv[2])

class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cross-Origin-Resource-Policy", "cross-origin")
        super().end_headers()

os.chdir(htdocs)
with socketserver.TCPServer(("127.0.0.1", port), Handler) as httpd:
    httpd.serve_forever()
PY
    server_pid=$!
    sleep 1
fi

url="http://127.0.0.1:${port}/?targetPages=${target_pages}&maxPages=${max_pages}"
NODE_PATH=${NODE_PATH:-} node "${artifact_dir}/probe.js" \
    "$url" "$browser" "$timeout_ms" "$artifact_dir" |
    tee "${artifact_dir}/probe.log"
