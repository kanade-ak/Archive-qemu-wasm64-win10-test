#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-soak-matrix.sh [--required] [options]
  run-soak-matrix.sh --entry NAME [--entry NAME ...] [options]
  run-soak-matrix.sh --list

Options:
  --artifact-root DIR     Artifact root. Default:
                          /home/kokoa/src/artifacts-soak-matrix-YYYYmmdd-HHMMSS
  --browser NAME          chromium or firefox. Default: chromium
  --server MODE           auto, docker, or python. Default: auto
  --soak-ms MS            Soak duration after prompt. Default: 600000
  --sample-ms MS          Sample interval. Default: 60000
  --op-stats-interval N   Override QEMU_WASM64_TCG_OP_STATS_INTERVAL. Default: 10000
  --op-stats-max-dumps N  Override QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS. Default: 5
  --no-op-stats           Do not enable op-stats during soak
  --keep-going            Continue after a failed entry and return nonzero at end
  --dry-run               Print commands without executing them

Groups:
  --required              Required Step4 soak gates. Default.

Entries:
  aarch64-initramfs
  riscv64
  x86_64-memory64-1
  x86_64-memory64-2
  x86_64-memory64-gt4g
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

artifact_root=
browser=chromium
server=auto
soak_ms=600000
sample_ms=60000
op_stats=1
op_stats_interval=10000
op_stats_max_dumps=5
dry_run=0
keep_going=0
list_only=0
selected=()
mode=required

while [ "$#" -gt 0 ]; do
    case "$1" in
        --artifact-root) artifact_root=$2; shift 2 ;;
        --browser) browser=$2; shift 2 ;;
        --server) server=$2; shift 2 ;;
        --soak-ms) soak_ms=$2; shift 2 ;;
        --sample-ms) sample_ms=$2; shift 2 ;;
        --op-stats-interval) op_stats_interval=$2; shift 2 ;;
        --op-stats-max-dumps) op_stats_max_dumps=$2; shift 2 ;;
        --no-op-stats) op_stats=0; shift ;;
        --keep-going) keep_going=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        --entry) selected+=("$2"); mode=custom; shift 2 ;;
        --required) mode=required; shift ;;
        --list) list_only=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$artifact_root" ]; then
    artifact_root="/home/kokoa/src/artifacts-soak-matrix-$(date +%Y%m%d-%H%M%S)"
fi

required_entries=(
    x86_64-memory64-1
    x86_64-memory64-2
    riscv64
    aarch64-initramfs
    x86_64-memory64-gt4g
)

entry_names() {
    case "$mode" in
        custom) printf '%s\n' "${selected[@]}" ;;
        required) printf '%s\n' "${required_entries[@]}" ;;
        *) echo "unknown mode: $mode" >&2; exit 2 ;;
    esac
}

set_entry() {
    local entry_name=$1
    build_dir=
    target=
    module=
    memory64_mode=
    initial_memory=
    timeout_ms=360000
    prompt_timeout_ms=120000

    case "$entry_name" in
        aarch64-initramfs)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-part4-pack
            target=aarch64
            module=contrib/wasm64-browser/module-aarch64-virt-initramfs.js
            memory64_mode=2
            ;;
        riscv64)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-riscv64-part4-pack
            target=riscv64
            module=contrib/wasm64-browser/module-riscv64.js
            memory64_mode=1
            ;;
        x86_64-memory64-1)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
            target=x86_64
            module=contrib/wasm64-browser/module-x86_64.js
            memory64_mode=1
            ;;
        x86_64-memory64-2)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
            target=x86_64
            module=contrib/wasm64-browser/module-x86_64.js
            memory64_mode=2
            ;;
        x86_64-memory64-gt4g)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-pack
            target=x86_64
            module=contrib/wasm64-browser/module-x86_64.js
            memory64_mode=1
            initial_memory=4295032832
            ;;
        *) echo "unknown soak entry: $entry_name" >&2; exit 2 ;;
    esac
}

print_entry() {
    local entry_name=$1
    set_entry "$entry_name"
    printf '%-24s target=%-8s memory64=%s initial_memory=%s build=%s module=%s\n' \
        "$entry_name" "$target" "$memory64_mode" "${initial_memory:-}" \
        "$build_dir" "$module"
}

if [ "$list_only" -eq 1 ]; then
    while IFS= read -r entry; do
        print_entry "$entry"
    done < <(entry_names)
    exit 0
fi

mkdir -p "$artifact_root"
summary_file="${artifact_root}/soak-summary.tsv"
printf 'entry\tstatus\texit_code\tartifact_dir\tsummary_json\top_stats_count\tnode_rss_delta\tnode_rss_max\tbrowser_js_heap_delta\tbrowser_js_heap_max\tsignatures\n' >"$summary_file"
failures=0

while IFS= read -r entry; do
    set_entry "$entry"
    if [ ! -d "$build_dir" ]; then
        echo "missing build directory for $entry: $build_dir" >&2
        exit 1
    fi
    module_path="${repo_dir}/${module}"
    if [ ! -f "$module_path" ]; then
        echo "missing module for $entry: $module_path" >&2
        exit 1
    fi

    artifact_dir="${artifact_root}/${entry}"
    cmd=(
        "${script_dir}/run-browser-soak.sh"
        --build-dir "$build_dir"
        --target "$target"
        --module "$module_path"
        --memory64-mode "$memory64_mode"
        --env QEMU_WASM64_TB_OP_SELFTEST=1
        --browser "$browser"
        --server "$server"
        --timeout-ms "$timeout_ms"
        --prompt-timeout-ms "$prompt_timeout_ms"
        --soak-ms "$soak_ms"
        --sample-ms "$sample_ms"
        --artifact-dir "$artifact_dir"
    )
    if [ -n "$initial_memory" ]; then
        cmd+=(--initial-memory "$initial_memory")
    fi
    if [ "$op_stats" -eq 1 ]; then
        cmd+=(
            --enable-op-stats
            --env "QEMU_WASM64_TCG_OP_STATS_INTERVAL=${op_stats_interval}"
            --env "QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=${op_stats_max_dumps}"
        )
    fi

    printf '[wasm64-soak-matrix] %s\n' "$entry"
    printf '[wasm64-soak-matrix] artifact_dir=%s\n' "$artifact_dir"
    printf '[wasm64-soak-matrix] command='
    printf '%q ' "${cmd[@]}"
    printf '\n'

    if [ "$dry_run" -eq 0 ]; then
        set +e
        "${cmd[@]}"
        rc=$?
        set -e
        summary_json="${artifact_dir}/summary.json"
        op_stats_count=
        node_rss_delta=
        node_rss_max=
        browser_js_heap_delta=
        browser_js_heap_max=
        signatures=
        if [ -f "$summary_json" ]; then
            IFS=$'\t' read -r op_stats_count node_rss_delta node_rss_max \
                browser_js_heap_delta browser_js_heap_max signatures < <(
                python3 - "$summary_json" <<'PY'
import json
import sys
with open(sys.argv[1], encoding="utf-8") as f:
    data = json.load(f)
accounting = data.get("accounting") or {}
node_rss = accounting.get("nodeRss") or {}
browser_heap = accounting.get("browserJSHeapUsed") or {}
signatures = ",".join(data.get("signatures") or [])
print("\t".join([
    str(data.get("opStatsCount", "")),
    str(node_rss.get("delta", "")),
    str(node_rss.get("max", "")),
    str(browser_heap.get("delta", "")),
    str(browser_heap.get("max", "")),
    signatures,
]))
PY
            )
        fi
        if [ "$rc" -eq 0 ]; then
            status=PASS
        else
            status=FAIL
        fi
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
            "$entry" "$status" "$rc" "$artifact_dir" "$summary_json" \
            "$op_stats_count" "$node_rss_delta" "$node_rss_max" \
            "$browser_js_heap_delta" "$browser_js_heap_max" "$signatures" \
            >>"$summary_file"
        if [ "$rc" -ne 0 ]; then
            failures=$((failures + 1))
            if [ "$keep_going" -eq 0 ]; then
                echo "[wasm64-soak-matrix] failed: $entry (exit $rc)" >&2
                echo "[wasm64-soak-matrix] summary=${summary_file}" >&2
                exit "$rc"
            fi
        fi
    else
        printf '%s\tDRY-RUN\t0\t%s\t%s\t\t\t\t\t\t\n' \
            "$entry" "$artifact_dir" "${artifact_dir}/summary.json" \
            >>"$summary_file"
    fi
done < <(entry_names)

echo "[wasm64-soak-matrix] artifact_root=${artifact_root}"
echo "[wasm64-soak-matrix] summary=${summary_file}"
if [ "$failures" -ne 0 ]; then
    echo "[wasm64-soak-matrix] failures=${failures}" >&2
    exit 1
fi
