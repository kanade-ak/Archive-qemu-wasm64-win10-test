#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-smoke-matrix.sh [--required|--short|--stats|--regenerated|--long|--all] [options]
  run-smoke-matrix.sh --entry NAME [--entry NAME ...] [options]
  run-smoke-matrix.sh --list

Options:
  --artifact-root DIR   Artifact root. Default: $QEMU_WASM64_ARTIFACT_ROOT or
                        /home/kokoa/src/artifacts-part5-YYYYmmdd-HHMMSS
  --browser NAME        chromium or firefox. Default: chromium
  --server MODE         auto, docker, or python. Default: auto
  --keep-going          Continue after a failed entry and return nonzero at end
  --dry-run             Print commands without executing them

Groups:
  --short       Required prompt gates without op stats
  --stats       Required op-stats subset
  --regenerated Regenerated-pack prompt gates
  --required    Short gates plus required op-stats subset. Default.
  --long        Generic Ubuntu arm64 long stress gate
  --all         Required gates plus regenerated-pack and long stress gates

Entries:
  aarch64-baremetal
  aarch64-initramfs
  riscv64
  x86_64-memory64-1
  x86_64-memory64-2
  aarch64-initramfs-stats
  riscv64-stats
  aarch64-initramfs-regenerated
  riscv64-regenerated
  aarch64-ubuntu-shell
  aarch64-ubuntu-shell-stats
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

artifact_root=${QEMU_WASM64_ARTIFACT_ROOT:-}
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
        --short|--stats|--regenerated|--required|--long|--all) mode=${1#--}; shift ;;
        --keep-going) keep_going=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        --list) list_only=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$artifact_root" ]; then
    artifact_root="/home/kokoa/src/artifacts-part5-$(date +%Y%m%d-%H%M%S)"
fi

short_entries=(
    aarch64-baremetal
    aarch64-initramfs
    riscv64
    x86_64-memory64-1
    x86_64-memory64-2
)
stats_entries=(
    aarch64-initramfs-stats
    riscv64-stats
)
regenerated_entries=(
    aarch64-initramfs-regenerated
    riscv64-regenerated
)
long_entries=(
    aarch64-ubuntu-shell
)
all_long_entries=(
    aarch64-ubuntu-shell
    aarch64-ubuntu-shell-stats
)

entry_names() {
    case "$mode" in
        custom) printf '%s\n' "${selected[@]}" ;;
        short) printf '%s\n' "${short_entries[@]}" ;;
        stats) printf '%s\n' "${stats_entries[@]}" ;;
        regenerated) printf '%s\n' "${regenerated_entries[@]}" ;;
        required)
            printf '%s\n' "${short_entries[@]}"
            printf '%s\n' "${stats_entries[@]}"
            ;;
        long) printf '%s\n' "${long_entries[@]}" ;;
        all)
            printf '%s\n' "${short_entries[@]}"
            printf '%s\n' "${stats_entries[@]}"
            printf '%s\n' "${regenerated_entries[@]}"
            printf '%s\n' "${all_long_entries[@]}"
            ;;
        *) echo "unknown mode: $mode" >&2; exit 2 ;;
    esac
}

set_entry() {
    local entry_name=$1
    build_dir=
    target=
    module=
    memory64_mode=
    timeout_ms=180000
    prompt_timeout_ms=60000
    max_root_prompt_ms=
    enable_op_stats=0

    case "$entry_name" in
        aarch64-baremetal)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-baremetal-part4-pack
            target=aarch64
            module=contrib/wasm64-browser/module-aarch64-virt-baremetal.js
            memory64_mode=2
            max_root_prompt_ms=5000
            ;;
        aarch64-initramfs)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-part4-pack
            target=aarch64
            module=contrib/wasm64-browser/module-aarch64-virt-initramfs.js
            memory64_mode=2
            max_root_prompt_ms=30000
            ;;
        riscv64)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-riscv64-part4-pack
            target=riscv64
            module=contrib/wasm64-browser/module-riscv64.js
            memory64_mode=1
            max_root_prompt_ms=20000
            ;;
        x86_64-memory64-1)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
            target=x86_64
            module=contrib/wasm64-browser/module-x86_64.js
            memory64_mode=1
            max_root_prompt_ms=30000
            ;;
        x86_64-memory64-2)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
            target=x86_64
            module=contrib/wasm64-browser/module-x86_64.js
            memory64_mode=2
            max_root_prompt_ms=30000
            ;;
        aarch64-initramfs-stats)
            set_entry aarch64-initramfs
            enable_op_stats=1
            ;;
        riscv64-stats)
            set_entry riscv64
            enable_op_stats=1
            ;;
        aarch64-initramfs-regenerated)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-initramfs-regenerated-pack
            target=aarch64
            module=contrib/wasm64-browser/module-aarch64-virt-initramfs.js
            memory64_mode=2
            max_root_prompt_ms=30000
            ;;
        riscv64-regenerated)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-riscv64-regenerated-pack
            target=riscv64
            module=contrib/wasm64-browser/module-riscv64.js
            memory64_mode=1
            max_root_prompt_ms=20000
            ;;
        aarch64-ubuntu-shell)
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-ubuntu-part4-pack
            target=aarch64
            module=contrib/wasm64-browser/module-aarch64-virt-shell.js
            memory64_mode=2
            prompt_timeout_ms=180000
            ;;
        aarch64-ubuntu-shell-stats)
            set_entry aarch64-ubuntu-shell
            enable_op_stats=1
            ;;
        *) echo "unknown matrix entry: $entry_name" >&2; exit 2 ;;
    esac
}

print_entry() {
    local entry_name=$1
    local stats=no
    set_entry "$entry_name"
    if [ "$enable_op_stats" -eq 1 ]; then
        stats=yes
    fi
    printf '%-28s target=%-8s memory64=%s stats=%s build=%s module=%s\n' \
        "$entry_name" "$target" "$memory64_mode" "$stats" "$build_dir" "$module"
}

if [ "$list_only" -eq 1 ]; then
    while IFS= read -r entry; do
        print_entry "$entry"
    done < <(entry_names)
    exit 0
fi

mkdir -p "$artifact_root"
summary_file="${artifact_root}/matrix-summary.tsv"
printf 'entry\tstatus\texit_code\tartifact_dir\n' >"$summary_file"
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
        --browser "$browser"
        --server "$server"
        --timeout-ms "$timeout_ms"
        --prompt-timeout-ms "$prompt_timeout_ms"
        --artifact-dir "$artifact_dir"
    )
    if [ -n "$max_root_prompt_ms" ]; then
        cmd+=(--max-root-prompt-ms "$max_root_prompt_ms")
    fi
    if [ "$enable_op_stats" -eq 1 ]; then
        cmd+=(--enable-op-stats)
    fi

    printf '[wasm64-smoke-matrix] %s\n' "$entry"
    printf '[wasm64-smoke-matrix] artifact_dir=%s\n' "$artifact_dir"
    printf '[wasm64-smoke-matrix] command='
    printf '%q ' "${cmd[@]}"
    printf '\n'

    if [ "$dry_run" -eq 0 ]; then
        set +e
        "${cmd[@]}"
        rc=$?
        set -e
        if [ "$rc" -eq 0 ]; then
            printf '%s\tPASS\t0\t%s\n' "$entry" "$artifact_dir" >>"$summary_file"
        else
            printf '%s\tFAIL\t%s\t%s\n' "$entry" "$rc" "$artifact_dir" >>"$summary_file"
            failures=$((failures + 1))
            if [ "$keep_going" -eq 0 ]; then
                echo "[wasm64-smoke-matrix] failed: $entry (exit $rc)" >&2
                echo "[wasm64-smoke-matrix] summary=${summary_file}" >&2
                exit "$rc"
            fi
        fi
    else
        printf '%s\tDRY-RUN\t0\t%s\n' "$entry" "$artifact_dir" >>"$summary_file"
    fi
done < <(entry_names)

echo "[wasm64-smoke-matrix] artifact_root=${artifact_root}"
echo "[wasm64-smoke-matrix] summary=${summary_file}"
if [ "$failures" -ne 0 ]; then
    echo "[wasm64-smoke-matrix] failures=${failures}" >&2
    exit 1
fi
