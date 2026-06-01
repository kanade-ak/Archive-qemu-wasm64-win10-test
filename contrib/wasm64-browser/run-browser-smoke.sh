#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-browser-smoke.sh --build-dir DIR --target TARGET --module FILE --artifact-dir DIR [options]

Options:
  --htdocs DIR              Published htdocs directory. Default: /tmp/qemu-wasm64-$target-$port/htdocs
  --port PORT               HTTP port. Default: automatically selected localhost port
  --container NAME          HTTP container name. Default: qemu-wasm64-$target-$port-smoke
  --memory64-mode 1|2|auto  Browser memory64 mode. Default: auto
  --instantiate-num N       QEMU_WASM64_INSTANTIATE_NUM runtime override
  --initial-memory BYTES    Module.INITIAL_MEMORY override for the browser page
  --env KEY=VALUE           Extra QEMU environment variable. May be repeated
  --http-file SRC[:NAME]    Extra file to copy into the HTTP root.
                            May be repeated.
  --enable-op-stats         Add QEMU_WASM64_TCG_OP_STATS=1
  --browser NAME            chromium or firefox. Default: chromium
  --timeout-ms MS           Overall prompt wait. Default: 300000
  --prompt-timeout-ms MS    Prompt wait after console activation. Default: 60000
  --max-root-prompt-ms MS   Fail when prompt is later than this. Default: unlimited
  --expect-log-regex REGEX  Require a regex in browser console or terminal log.
                            May be repeated.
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
memory64_mode=auto
instantiate_num=
initial_memory=
browser=chromium
timeout_ms=300000
prompt_timeout_ms=60000
max_root_prompt_ms=
keep_server=0
server=auto
server_pid=
env_args=()
http_file_args=()
expect_log_regexes=()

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
        --instantiate-num) instantiate_num=$2; shift 2 ;;
        --initial-memory) initial_memory=$2; shift 2 ;;
        --env) env_args+=("--env" "$2"); shift 2 ;;
        --http-file) http_file_args+=("--http-file" "$2"); shift 2 ;;
        --enable-op-stats)
            env_args+=("--env" "QEMU_WASM64_TCG_OP_STATS=1")
            env_args+=("--env" "QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000000")
            env_args+=("--env" "QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=1")
            shift
            ;;
        --browser) browser=$2; shift 2 ;;
        --timeout-ms) timeout_ms=$2; shift 2 ;;
        --prompt-timeout-ms) prompt_timeout_ms=$2; shift 2 ;;
        --max-root-prompt-ms) max_root_prompt_ms=$2; shift 2 ;;
        --expect-log-regex) expect_log_regexes+=("$2"); shift 2 ;;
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
    container="qemu-wasm64-${target}-${port}-smoke"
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
)
if [ "$server" = docker ]; then
    publish_cmd+=(--port "$port" --container "$container")
fi
if [ -n "$instantiate_num" ]; then
    publish_cmd+=(--instantiate-num "$instantiate_num")
fi
if [ -n "$initial_memory" ]; then
    publish_cmd+=(--initial-memory "$initial_memory")
fi
publish_cmd+=("${env_args[@]}")
publish_cmd+=("${http_file_args[@]}")

smoke_cmd=(
    node "${script_dir}/smoke.js" "http://127.0.0.1:${port}/"
    --browser "$browser"
    --timeout-ms "$timeout_ms"
    --prompt-timeout-ms "$prompt_timeout_ms"
    --artifact-dir "$artifact_dir"
)
if [ -n "$max_root_prompt_ms" ]; then
    smoke_cmd+=(--max-root-prompt-ms "$max_root_prompt_ms")
fi
for regex in "${expect_log_regexes[@]}"; do
    smoke_cmd+=(--expect-log-regex "$regex")
done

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
    echo "instantiate_num=$instantiate_num"
    echo "initial_memory=$initial_memory"
    printf "publish_cmd="
    printf "%q " "${publish_cmd[@]}"
    echo
    printf "smoke_cmd="
    printf "%q " "${smoke_cmd[@]}"
    echo
    git -C "$repo_dir" log --oneline -1
} >"${artifact_dir}/metadata.txt"

"${publish_cmd[@]}" | tee "${artifact_dir}/publish.log"
if [ "$server" = python ]; then
    python3 - "$htdocs" "$port" >"${artifact_dir}/http.log" 2>&1 <<'PY' &
import functools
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
"${smoke_cmd[@]}" | tee "${artifact_dir}/smoke.log"
