#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-memory64-gt4g-qemu-probe.sh [options]

Runs a real QEMU browser-pack smoke with MEMORY64=1 and a >4GiB
Module.INITIAL_MEMORY override. This complements the standalone browser
Memory64 probe by validating the Emscripten glue and QEMU pack import path.

Options:
  --build-dir DIR          x86_64 browser pack directory. Default:
                           /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-pack
  --module FILE            Browser module. Default: contrib/wasm64-browser/module-x86_64.js
  --artifact-dir DIR       Artifact directory. Default:
                           /home/kokoa/src/artifacts-memory64-gt4g-qemu-YYYYmmdd-HHMMSS
  --initial-memory BYTES   Initial memory. Default: 4295032832 (4GiB + 64KiB)
  --timeout-ms MS          Overall timeout. Default: 300000
  --prompt-timeout-ms MS   Prompt wait after console activation. Default: 90000
  --max-root-prompt-ms MS  Prompt limit. Default: unlimited
  --server auto|docker|python
                           HTTP server implementation. Default: auto
  -h, --help               Show this help.
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-pack
module_file="${repo_dir}/contrib/wasm64-browser/module-x86_64.js"
artifact_dir=
initial_memory=4295032832
timeout_ms=300000
prompt_timeout_ms=90000
max_root_prompt_ms=
server=auto

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir) build_dir=$2; shift 2 ;;
        --module) module_file=$2; shift 2 ;;
        --artifact-dir) artifact_dir=$2; shift 2 ;;
        --initial-memory) initial_memory=$2; shift 2 ;;
        --timeout-ms) timeout_ms=$2; shift 2 ;;
        --prompt-timeout-ms) prompt_timeout_ms=$2; shift 2 ;;
        --max-root-prompt-ms) max_root_prompt_ms=$2; shift 2 ;;
        --server) server=$2; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

case "$initial_memory" in
    ''|*[!0-9]*) echo "--initial-memory must be a positive integer" >&2; exit 2 ;;
esac
if [ "$initial_memory" -le 4294967296 ]; then
    echo "--initial-memory must be greater than 4GiB for this probe" >&2
    exit 2
fi
if [ -z "$artifact_dir" ]; then
    artifact_dir="/home/kokoa/src/artifacts-memory64-gt4g-qemu-$(date +%Y%m%d-%H%M%S)"
fi

mkdir -p "$artifact_dir"

{
    echo "date=$(date -Is)"
    echo "repo=$repo_dir"
    echo "build_dir=$build_dir"
    echo "module=$module_file"
    echo "initial_memory=$initial_memory"
    echo "memory64_mode=1"
    git -C "$repo_dir" log --oneline -1
    for file in \
        "${build_dir}/qemu-system-x86_64.js" \
        "${build_dir}/qemu-system-x86_64.wasm" \
        "${build_dir}/qemu-system-x86_64.data" \
        "${build_dir}/load.js"; do
        if [ -f "$file" ]; then
            sha256sum "$file"
        else
            echo "missing $file"
        fi
    done
} >"${artifact_dir}/gt4g-metadata.txt"

cmd=(
    "${script_dir}/run-browser-smoke.sh"
    --build-dir "$build_dir"
    --target x86_64
    --module "$module_file"
    --artifact-dir "$artifact_dir"
    --memory64-mode 1
    --initial-memory "$initial_memory"
    --env QEMU_WASM64_TB_OP_SELFTEST=1
    --timeout-ms "$timeout_ms"
    --prompt-timeout-ms "$prompt_timeout_ms"
    --server "$server"
)
if [ -n "$max_root_prompt_ms" ]; then
    cmd+=(--max-root-prompt-ms "$max_root_prompt_ms")
fi

printf '[wasm64-gt4g-qemu-probe] command=' | tee -a "${artifact_dir}/gt4g-metadata.txt"
printf '%q ' "${cmd[@]}" | tee -a "${artifact_dir}/gt4g-metadata.txt"
echo | tee -a "${artifact_dir}/gt4g-metadata.txt"

"${cmd[@]}"
