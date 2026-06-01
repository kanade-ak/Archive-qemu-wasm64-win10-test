#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-i128-softmmu-probe.sh --build-dir DIR --target TARGET --module FILE --artifact-dir DIR [options]

Runs a no-prompt browser probe for tiny softmmu guest assets. The build-dir is
expected to be a regenerated browser pack directory containing:

  qemu-system-TARGET.js
  qemu-system-TARGET.wasm
  qemu-system-TARGET.data
  load.js

Options:
  --htdocs DIR              Published htdocs directory. Default: /tmp/qemu-wasm64-$target-$port/htdocs
  --port PORT               HTTP port. Default: automatically selected localhost port
  --container NAME          HTTP container name. Default: qemu-wasm64-$target-$port-probe
  --memory64-mode 1|2|auto  Browser memory64 mode. Default: 2
  --full-mode MODE          QEMU_WASM64_I128_FULL_OPS value. Default: pair-safe
  --browser NAME            chromium or firefox. Default: chromium
  --run-ms MS               Probe runtime before collecting artifacts. Default: 15000
  --expect-ld2 MODE         present, absent, or ignore. Default: present
  --expect-st2 MODE         present, absent, or ignore. Default: present
  --expect-text TEXT        Terminal text that must be present. May repeat.
  --reject-text TEXT        Terminal text that must be absent. May repeat.
  --env KEY=VALUE           Extra QEMU environment variable. May repeat.
  --server auto|docker|python
                           HTTP server implementation. Default: auto
  --keep-server             Leave the httpd container running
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

build_dir=
target=
module_file=
artifact_dir=
htdocs=
port=
container=
memory64_mode=2
full_mode=pair-safe
browser=chromium
run_ms=15000
expect_ld2=present
expect_st2=present
expect_text_args=()
reject_text_args=()
env_values=()
server=auto
server_pid=
keep_server=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir) build_dir=$2; shift 2 ;;
        --target) target=$2; shift 2 ;;
        --module) module_file=$2; shift 2 ;;
        --artifact-dir) artifact_dir=$2; shift 2 ;;
        --htdocs) htdocs=$2; shift 2 ;;
        --port) port=$2; shift 2 ;;
        --container) container=$2; shift 2 ;;
        --memory64-mode) memory64_mode=$2; shift 2 ;;
        --full-mode) full_mode=$2; shift 2 ;;
        --browser) browser=$2; shift 2 ;;
        --run-ms) run_ms=$2; shift 2 ;;
        --expect-ld2) expect_ld2=$2; shift 2 ;;
        --expect-st2) expect_st2=$2; shift 2 ;;
        --expect-text) expect_text_args+=("--expect-text" "$2"); shift 2 ;;
        --reject-text) reject_text_args+=("--reject-text" "$2"); shift 2 ;;
        --env) env_values+=("$2"); shift 2 ;;
        --server) server=$2; shift 2 ;;
        --keep-server) keep_server=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$build_dir" ] || [ -z "$target" ] ||
   [ -z "$module_file" ] || [ -z "$artifact_dir" ]; then
    usage >&2
    exit 2
fi

if [ -z "$port" ]; then
    port=$(find_port)
fi
if [ -z "$htdocs" ]; then
    htdocs="/tmp/qemu-wasm64-${target}-${port}/htdocs"
fi
if [ -z "$container" ]; then
    container="qemu-wasm64-${target}-${port}-probe"
fi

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

mkdir -p "$artifact_dir"

publish_cmd=(
    "${script_dir}/publish.sh"
    --build-dir "$build_dir"
    --target "$target"
    --htdocs "$htdocs"
    --module "$module_file"
    --memory64-mode "$memory64_mode"
    --env "QEMU_WASM64_I128_FULL_OPS=${full_mode}"
    --env "QEMU_WASM64_TCG_OP_STATS=1"
    --env "QEMU_WASM64_TCG_OP_STATS_INTERVAL=100000"
    --env "QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=20"
)
for env_value in "${env_values[@]}"; do
    publish_cmd+=(--env "$env_value")
done
if [ "$server" = docker ]; then
    publish_cmd+=(--port "$port" --container "$container")
fi

probe_cmd=(
    node "${script_dir}/probe.js" "http://127.0.0.1:${port}/"
    --browser "$browser"
    --run-ms "$run_ms"
    --artifact-dir "$artifact_dir"
    --expect-ld2 "$expect_ld2"
    --expect-st2 "$expect_st2"
    "${expect_text_args[@]}"
    "${reject_text_args[@]}"
)

{
    echo "date=$(date -Is)"
    echo "repo=$repo_dir"
    echo "target=$target"
    echo "build_dir=$build_dir"
    echo "module=$module_file"
    echo "htdocs=$htdocs"
    echo "port=$port"
    echo "container=$container"
    echo "server=$server"
    echo "NODE_PATH=${NODE_PATH:-}"
    echo "memory64_mode=$memory64_mode"
    echo "full_mode=$full_mode"
    echo "run_ms=$run_ms"
    printf "publish_cmd="
    printf "%q " "${publish_cmd[@]}"
    echo
    printf "probe_cmd="
    printf "%q " "${probe_cmd[@]}"
    echo
    git -C "$repo_dir" log --oneline -1
} >"${artifact_dir}/metadata.txt"

"${publish_cmd[@]}" | tee "${artifact_dir}/publish.log"
if [ "$server" = python ]; then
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

    def log_message(self, fmt, *args):
        sys.stderr.write("%s\n" % (fmt % args))

os.chdir(htdocs)
with socketserver.TCPServer(("127.0.0.1", port), Handler) as httpd:
    httpd.serve_forever()
PY
    server_pid=$!
    sleep 1
fi
"${probe_cmd[@]}" | tee "${artifact_dir}/probe.log"
