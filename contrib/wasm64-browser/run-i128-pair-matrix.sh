#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-i128-pair-matrix.sh [--required] [options]
  run-i128-pair-matrix.sh --entry NAME [--entry NAME ...] [options]
  run-i128-pair-matrix.sh --list

Options:
  --artifact-root DIR   Artifact root. Default:
                        /home/kokoa/src/artifacts-i128-pair-matrix-YYYYmmdd-HHMMSS
  --browser NAME        chromium or firefox. Default: chromium
  --server MODE         auto, docker, or python. Default: auto
  --keep-going          Continue after a failed entry and return nonzero at end
  --dry-run             Print commands without executing them

Groups:
  --required            Default-off plus ld-only, st-only, and all-pair gates.
                        This is the default.

Entries:
  aarch64-initramfs-default
  aarch64-initramfs-pair-ld
  aarch64-initramfs-pair-st
  aarch64-initramfs-pair-all
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

artifact_root=
browser=chromium
server=auto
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
        --entry) selected+=("$2"); mode=custom; shift 2 ;;
        --required) mode=required; shift ;;
        --keep-going) keep_going=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        --list) list_only=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$artifact_root" ]; then
    artifact_root="/home/kokoa/src/artifacts-i128-pair-matrix-$(date +%Y%m%d-%H%M%S)"
fi

required_entries=(
    aarch64-initramfs-default
    aarch64-initramfs-pair-ld
    aarch64-initramfs-pair-st
    aarch64-initramfs-pair-all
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
    build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-ld2st2-aarch64-initramfs-pack
    target=aarch64
    module=contrib/wasm64-browser/module-aarch64-virt-initramfs.js
    memory64_mode=2
    timeout_ms=120000
    prompt_timeout_ms=60000
    max_root_prompt_ms=30000
    pair_mode=
    expect_ld2=absent
    expect_st2=absent

    case "$entry_name" in
        aarch64-initramfs-default)
            ;;
        aarch64-initramfs-pair-ld)
            pair_mode=ld
            expect_ld2=present
            ;;
        aarch64-initramfs-pair-st)
            pair_mode=st
            expect_st2=present
            ;;
        aarch64-initramfs-pair-all)
            pair_mode=1
            expect_ld2=present
            expect_st2=present
            ;;
        *) echo "unknown i128 pair entry: $entry_name" >&2; exit 2 ;;
    esac
}

print_entry() {
    local entry_name=$1
    set_entry "$entry_name"
    printf '%-30s pair_mode=%-4s expect_ld2=%-7s expect_st2=%-7s build=%s module=%s\n' \
        "$entry_name" "${pair_mode:-off}" "$expect_ld2" "$expect_st2" \
        "$build_dir" "$module"
}

extract_pair_counts() {
    local op_stats_json=$1
    python3 - "$op_stats_json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as f:
    data = json.load(f)

counts = {
    "qemu_ld2": {"gen": 0, "tciExec": 0, "wasmExec": 0},
    "qemu_st2": {"gen": 0, "tciExec": 0, "wasmExec": 0},
}
for op in data.get("ops", []):
    name = op.get("op")
    if name in counts:
        counts[name] = {
            "gen": int(op.get("gen", 0)),
            "tciExec": int(op.get("tciExec", 0)),
            "wasmExec": int(op.get("wasmExec", 0)),
        }

print("{ld_gen}\t{ld_tci}\t{ld_wasm}\t{st_gen}\t{st_tci}\t{st_wasm}".format(
    ld_gen=counts["qemu_ld2"]["gen"],
    ld_tci=counts["qemu_ld2"]["tciExec"],
    ld_wasm=counts["qemu_ld2"]["wasmExec"],
    st_gen=counts["qemu_st2"]["gen"],
    st_tci=counts["qemu_st2"]["tciExec"],
    st_wasm=counts["qemu_st2"]["wasmExec"],
))
PY
}

check_expected() {
    local entry=$1
    local expect_ld=$2
    local expect_st=$3
    local ld_gen=$4
    local ld_wasm=$5
    local st_gen=$6
    local st_wasm=$7

    if [ "$expect_ld" = present ] && { [ "$ld_gen" -le 0 ] || [ "$ld_wasm" -le 0 ]; }; then
        echo "$entry: expected qemu_ld2 generation and wasm execution" >&2
        return 1
    fi
    if [ "$expect_ld" = absent ] && { [ "$ld_gen" -ne 0 ] || [ "$ld_wasm" -ne 0 ]; }; then
        echo "$entry: qemu_ld2 should be absent when pair mode is off/st-only" >&2
        return 1
    fi
    if [ "$expect_st" = present ] && { [ "$st_gen" -le 0 ] || [ "$st_wasm" -le 0 ]; }; then
        echo "$entry: expected qemu_st2 generation and wasm execution" >&2
        return 1
    fi
    if [ "$expect_st" = absent ] && { [ "$st_gen" -ne 0 ] || [ "$st_wasm" -ne 0 ]; }; then
        echo "$entry: qemu_st2 should be absent when pair mode is off/ld-only" >&2
        return 1
    fi
}

check_terminal_markers() {
    local entry=$1
    local terminal_txt=$2
    local markers=(
        "wasm64-aarch64-init: i128-pair-edge PASS"
        "wasm64-aarch64-init: i128-fault-order PASS"
        "wasm64-aarch64-init: i128-exclusive PASS"
        "wasm64-aarch64-init: microtests PASS"
    )

    if [ ! -f "$terminal_txt" ]; then
        echo "$entry: missing terminal artifact: $terminal_txt" >&2
        return 1
    fi
    for marker in "${markers[@]}"; do
        if ! grep -Fq "$marker" "$terminal_txt"; then
            echo "$entry: missing terminal marker: $marker" >&2
            return 1
        fi
    done
}

if [ "$list_only" -eq 1 ]; then
    while IFS= read -r entry; do
        print_entry "$entry"
    done < <(entry_names)
    exit 0
fi

mkdir -p "$artifact_root"
summary_file="${artifact_root}/i128-pair-summary.tsv"
printf 'entry\tstatus\texit_code\tartifact_dir\tld2_gen\tld2_tci_exec\tld2_wasm_exec\tst2_gen\tst2_tci_exec\tst2_wasm_exec\n' >"$summary_file"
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
        "${script_dir}/run-browser-smoke.sh"
        --build-dir "$build_dir"
        --target "$target"
        --module "$module_path"
        --memory64-mode "$memory64_mode"
        --env QEMU_WASM64_TB_OP_SELFTEST=1
        --enable-op-stats
        --browser "$browser"
        --server "$server"
        --timeout-ms "$timeout_ms"
        --prompt-timeout-ms "$prompt_timeout_ms"
        --max-root-prompt-ms "$max_root_prompt_ms"
        --artifact-dir "$artifact_dir"
    )
    if [ -n "$pair_mode" ]; then
        cmd+=(--env "QEMU_WASM64_I128_PAIR_OPS=${pair_mode}")
    fi

    printf '[wasm64-i128-pair-matrix] %s\n' "$entry"
    printf '[wasm64-i128-pair-matrix] artifact_dir=%s\n' "$artifact_dir"
    printf '[wasm64-i128-pair-matrix] command='
    printf '%q ' "${cmd[@]}"
    printf '\n'

    if [ "$dry_run" -eq 0 ]; then
        set +e
        "${cmd[@]}"
        rc=$?
        set -e
        op_stats_json="${artifact_dir}/op-stats.json"
        ld_gen=0
        ld_tci=0
        ld_wasm=0
        st_gen=0
        st_tci=0
        st_wasm=0
        if [ "$rc" -eq 0 ]; then
            if [ ! -f "$op_stats_json" ]; then
                echo "$entry: missing op-stats artifact: $op_stats_json" >&2
                rc=1
            else
                IFS=$'\t' read -r ld_gen ld_tci ld_wasm st_gen st_tci st_wasm \
                    < <(extract_pair_counts "$op_stats_json")
                if ! check_expected "$entry" "$expect_ld2" "$expect_st2" \
                        "$ld_gen" "$ld_wasm" "$st_gen" "$st_wasm"; then
                    rc=1
                fi
            fi
            if [ "$rc" -eq 0 ] &&
               ! check_terminal_markers "$entry" "${artifact_dir}/terminal.txt"; then
                rc=1
            fi
        fi

        if [ "$rc" -eq 0 ]; then
            printf '%s\tPASS\t0\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
                "$entry" "$artifact_dir" "$ld_gen" "$ld_tci" "$ld_wasm" \
                "$st_gen" "$st_tci" "$st_wasm" >>"$summary_file"
        else
            printf '%s\tFAIL\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
                "$entry" "$rc" "$artifact_dir" "$ld_gen" "$ld_tci" "$ld_wasm" \
                "$st_gen" "$st_tci" "$st_wasm" >>"$summary_file"
            failures=$((failures + 1))
            if [ "$keep_going" -eq 0 ]; then
                echo "[wasm64-i128-pair-matrix] failed: $entry (exit $rc)" >&2
                echo "[wasm64-i128-pair-matrix] summary=${summary_file}" >&2
                exit "$rc"
            fi
        fi
    else
        printf '%s\tDRY-RUN\t0\t%s\t0\t0\t0\t0\t0\t0\n' \
            "$entry" "$artifact_dir" >>"$summary_file"
    fi
done < <(entry_names)

echo "[wasm64-i128-pair-matrix] artifact_root=${artifact_root}"
echo "[wasm64-i128-pair-matrix] summary=${summary_file}"
if [ "$failures" -ne 0 ]; then
    echo "[wasm64-i128-pair-matrix] failures=${failures}" >&2
    exit 1
fi
