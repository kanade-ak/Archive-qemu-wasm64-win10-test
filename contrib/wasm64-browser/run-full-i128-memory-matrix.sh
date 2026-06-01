#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-full-i128-memory-matrix.sh [--required] [options]
  run-full-i128-memory-matrix.sh --entry NAME [--entry NAME ...] [options]
  run-full-i128-memory-matrix.sh --list

Options:
  --artifact-root DIR   Artifact root. Default:
                        /home/kokoa/src/artifacts-full-i128-memory-YYYYmmdd-HHMMSS
  --browser NAME        chromium or firefox. Default: chromium
  --server MODE         auto, docker, or python. Default: auto
  --keep-going          Continue after a failed entry and return nonzero at end
  --dry-run             Print commands without executing them

Groups:
  --required            Runs the currently executable full-gate entries. This
                        is the default.

Executable entries:
  full-pair-safe-ld
  full-pair-safe-st
  full-pair-safe-all
  atom-ifalign
  atom-subalign
  atom-within16
  atom-within16-pair
  byteswap-s390x
  byteswap-ppc64
  softmmu-tlb-miss
  page-crossing-first-half-fault
  page-crossing-second-half-fault
  mmio-fallback
  plugin-callbacks

Inventory-only entries:
  atom-none
  atom-ifalign-pair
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
    artifact_root="/home/kokoa/src/artifacts-full-i128-memory-$(date +%Y%m%d-%H%M%S)"
fi

required_entries=(
    full-pair-safe-ld
    full-pair-safe-st
    full-pair-safe-all
    atom-ifalign
    atom-subalign
    atom-within16
    atom-within16-pair
    byteswap-s390x
    byteswap-ppc64
    softmmu-tlb-miss
    page-crossing-first-half-fault
    page-crossing-second-half-fault
    mmio-fallback
    plugin-callbacks
)

inventory_entries=(
    "${required_entries[@]}"
    atom-none
    atom-ifalign-pair
    byteswap-load-store
)

entry_names() {
    if [ "$list_only" -eq 1 ]; then
        printf '%s\n' "${inventory_entries[@]}"
        return
    fi

    case "$mode" in
        custom) printf '%s\n' "${selected[@]}" ;;
        required) printf '%s\n' "${required_entries[@]}" ;;
        *) echo "unknown mode: $mode" >&2; exit 2 ;;
    esac
}

entry_status() {
    local entry=$1

    case "$entry" in
        full-pair-safe-ld)
            echo "ready: broad TCG_TARGET_HAS_qemu_ldst_i128 routes normal load/store pair ops"
            ;;
        full-pair-safe-st)
            echo "ready: broad TCG_TARGET_HAS_qemu_ldst_i128 routes normal load/store pair ops"
            ;;
        full-pair-safe-all)
            echo "ready: broad TCG_TARGET_HAS_qemu_ldst_i128 routes normal load/store pair ops"
            ;;
        byteswap-s390x)
            echo "ready: s390x LPQ/STPQ self-check proves helper-routed byte-swap byte image"
            ;;
        byteswap-ppc64)
            echo "ready: ppc64 LQ/STQ self-check proves helper-routed byte-swap lane image"
            ;;
        atom-none)
            echo "ready only under explicit pair-safe full gate"
            ;;
        atom-ifalign-pair)
            echo "ready only under explicit pair-safe full gate"
            ;;
        atom-ifalign)
            echo "ready: s390x LPQ/STPQ parallel probe proves helper-routed IFALIGN"
            ;;
        atom-within16-pair)
            echo "ready: aarch64 -cpu max LSE2 probe proves helper-routed WITHIN16_PAIR"
            ;;
        atom-subalign)
            echo "ready: forced AArch64 parallel probe proves helper-routed SUBALIGN"
            ;;
        atom-within16)
            echo "ready: forced AArch64 parallel probe proves helper-routed scalar WITHIN16"
            ;;
        byteswap-load-store)
            echo "ready: covered by byteswap-s390x and byteswap-ppc64 self-check entries"
            ;;
        softmmu-tlb-miss)
            echo "ready: aarch64 initramfs serial forced-atom smoke proves helper TLB miss/fault route"
            ;;
        mmio-fallback)
            echo "ready: aarch64 baremetal PL011 probe proves helper-routed MMIO fallback"
            ;;
        page-crossing-first-half-fault|page-crossing-second-half-fault)
            echo "ready: aarch64 initramfs serial forced-atom smoke proves helper page-crossing fault order"
            ;;
        plugin-callbacks)
            echo "ready: source guard proves i128 plugin callback low/high value equivalence"
            ;;
        *) echo "unknown entry: $entry" >&2; exit 2 ;;
    esac
}

print_entry() {
    local entry=$1

    printf '%-36s %s\n' "$entry" "$(entry_status "$entry")"
}

set_entry() {
    local entry=$1

    build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-ld2st2-aarch64-initramfs-pack
    target=aarch64
    module=contrib/wasm64-browser/module-aarch64-virt-initramfs.js
    runner=smoke
    memory64_mode=2
    timeout_ms=120000
    prompt_timeout_ms=60000
    max_root_prompt_ms=30000
    run_ms=3000
    full_mode=
    expect_ld2=absent
    expect_st2=absent
    expect_text_args=()
    reject_text_args=()
    extra_env_args=()
    smoke_text_needles=()
    terminal_markers=(
        "wasm64-aarch64-init: i128-pair-edge PASS"
        "wasm64-aarch64-init: i128-fault-order PASS"
        "wasm64-aarch64-init: i128-exclusive PASS"
        "wasm64-aarch64-init: i128-asimd-q PASS"
        "wasm64-aarch64-init: microtests PASS"
    )

    case "$entry" in
        full-pair-safe-ld)
            full_mode=pair-safe-ld
            expect_ld2=present
            expect_st2=present
            ;;
        full-pair-safe-st)
            full_mode=pair-safe-st
            expect_ld2=present
            expect_st2=present
            ;;
        full-pair-safe-all)
            full_mode=pair-safe
            expect_ld2=present
            expect_st2=present
            ;;
        atom-ifalign)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-s390x-i128-bswap-pack
            target=s390x
            module=contrib/wasm64-browser/module-s390x-i128-ifalign-parallel-probe.js
            full_mode=pair-safe
            expect_ld2=present
            expect_st2=present
            run_ms=12000
            extra_env_args=(
                --env QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000
                --env QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=8
                --env QEMU_WASM64_INSTANTIATE_NUM=0
            )
            expect_text_args=(
                --expect-text qemu_ld2_i128
                --expect-text qemu_st2_i128
                --expect-text bswap64_i64
            )
            reject_text_args=(--reject-text "---- 000000000000904c")
            ;;
        atom-within16-pair)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-within16-pair-baremetal-pack
            module=contrib/wasm64-browser/module-aarch64-virt-baremetal-max-mt-smp2.js
            full_mode=helper
            expect_ld2=present
            expect_st2=present
            run_ms=3500
            extra_env_args=(
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX=64
                --env QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000
                --env QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=5
                --env QEMU_WASM64_INSTANTIATE_NUM=0
            )
            expect_text_args=(
                --expect-text "memop=0x664"
                --expect-text "wasm64-aarch64-baremetal: microtests PASS"
                --expect-text "/ #"
            )
            ;;
        atom-subalign)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-within16-pair-baremetal-pack
            module=contrib/wasm64-browser/module-aarch64-virt-baremetal-max-mt-smp2.js
            full_mode=helper
            expect_ld2=present
            expect_st2=present
            run_ms=3500
            extra_env_args=(
                --env QEMU_WASM64_I128_FORCE_ATOM=subalign
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX=64
                --env QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000
                --env QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=5
                --env QEMU_WASM64_INSTANTIATE_NUM=0
            )
            expect_text_args=(
                --expect-text "memop=0x864"
                --expect-text "wasm64-aarch64-baremetal: microtests PASS"
                --expect-text "/ #"
            )
            ;;
        atom-within16)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-within16-pair-baremetal-pack
            module=contrib/wasm64-browser/module-aarch64-virt-baremetal-max-mt-smp2.js
            full_mode=helper
            expect_ld2=present
            expect_st2=present
            run_ms=3500
            extra_env_args=(
                --env QEMU_WASM64_I128_FORCE_ATOM=within16
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX=64
                --env QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000
                --env QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=5
                --env QEMU_WASM64_INSTANTIATE_NUM=0
            )
            expect_text_args=(
                --expect-text "memop=0x464"
                --expect-text "wasm64-aarch64-baremetal: microtests PASS"
                --expect-text "/ #"
            )
            ;;
        byteswap-s390x)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-s390x-i128-bswap-pack
            target=s390x
            module=contrib/wasm64-browser/module-s390x-i128-bswap-probe.js
            full_mode=pair-safe
            expect_ld2=present
            expect_st2=present
            expect_text_args=(
                --expect-text qemu_ld2_i128
                --expect-text qemu_st2_i128
                --expect-text bswap64_i64
            )
            reject_text_args=(--reject-text "---- 000000000000904c")
            ;;
        byteswap-ppc64)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-ppc64-i128-bswap-pack
            target=ppc64
            module=contrib/wasm64-browser/module-ppc64-i128-bswap-probe.js
            full_mode=pair-safe
            expect_ld2=present
            expect_st2=present
            expect_text_args=(
                --expect-text qemu_ld2_i128
                --expect-text qemu_st2_i128
                --expect-text bswap64_i64
            )
            reject_text_args=(--reject-text "---- 0000000000000ea4")
            ;;
        softmmu-tlb-miss|page-crossing-first-half-fault|page-crossing-second-half-fault)
            module=contrib/wasm64-browser/module-aarch64-virt-initramfs-helper-fault.js
            full_mode=helper
            expect_ld2=present
            expect_st2=present
            timeout_ms=150000
            prompt_timeout_ms=90000
            max_root_prompt_ms=60000
            extra_env_args=(
                --env QEMU_WASM64_I128_FORCE_ATOM=within16
                --env QEMU_WASM64_I128_FORCE_ATOM_SERIAL=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX=64
            )
            smoke_text_needles=(
                "memop=0x464"
                "wasm64-aarch64-init: i128-helper-fault-order PASS"
            )
            ;;
        mmio-fallback)
            runner=probe
            build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-aarch64-within16-pair-baremetal-pack
            module=contrib/wasm64-browser/module-aarch64-virt-baremetal-max-mt-smp2.js
            full_mode=helper
            expect_ld2=present
            expect_st2=present
            run_ms=3500
            extra_env_args=(
                --env QEMU_WASM64_I128_FORCE_ATOM=within16
                --env QEMU_WASM64_TRACE_I128_MMIO=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS=1
                --env QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX=64
                --env QEMU_WASM64_TCG_OP_STATS_INTERVAL=1000
                --env QEMU_WASM64_TCG_OP_STATS_MAX_DUMPS=5
                --env QEMU_WASM64_INSTANTIATE_NUM=0
            )
            expect_text_args=(
                --expect-text "[wasm64-i128-mmio] op=ld16"
                --expect-text "[wasm64-i128-mmio] op=st16"
                --expect-text "memop=0x464"
                --expect-text "wasm64-aarch64-baremetal: microtests PASS"
                --expect-text "/ #"
            )
            ;;
        plugin-callbacks)
            runner=source
            full_mode=source
            expect_ld2=ignore
            expect_st2=ignore
            ;;
        *)
            echo "$entry is inventory-only and cannot be executed yet" >&2
            exit 2
            ;;
    esac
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
        echo "$entry: qemu_ld2 should be absent" >&2
        return 1
    fi
    if [ "$expect_st" = present ] && { [ "$st_gen" -le 0 ] || [ "$st_wasm" -le 0 ]; }; then
        echo "$entry: expected qemu_st2 generation and wasm execution" >&2
        return 1
    fi
    if [ "$expect_st" = absent ] && { [ "$st_gen" -ne 0 ] || [ "$st_wasm" -ne 0 ]; }; then
        echo "$entry: qemu_st2 should be absent" >&2
        return 1
    fi
}

check_terminal_markers() {
    local entry=$1
    local terminal_txt=$2
    local marker

    if [ ! -f "$terminal_txt" ]; then
        echo "$entry: missing terminal artifact: $terminal_txt" >&2
        return 1
    fi
    for marker in "${terminal_markers[@]}"; do
        if ! grep -Fq "$marker" "$terminal_txt"; then
            echo "$entry: missing terminal marker: $marker" >&2
            return 1
        fi
    done
}

check_smoke_text_needles() {
    local entry=$1
    local artifact_dir=$2
    local needle

    for needle in "${smoke_text_needles[@]}"; do
        if ! grep -Fq "$needle" "${artifact_dir}/terminal.txt" \
             "${artifact_dir}/console.txt" "${artifact_dir}/smoke.log"; then
            echo "$entry: missing smoke text marker: $needle" >&2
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
summary_file="${artifact_root}/full-i128-memory-summary.tsv"
printf 'entry\tstatus\texit_code\tartifact_dir\tld2_gen\tld2_tci_exec\tld2_wasm_exec\tst2_gen\tst2_tci_exec\tst2_wasm_exec\n' >"$summary_file"
failures=0

while IFS= read -r entry; do
    set_entry "$entry"
    artifact_dir="${artifact_root}/${entry}"
    case "$runner" in
        smoke)
            cmd=(
                "${script_dir}/run-browser-smoke.sh"
                --build-dir "$build_dir"
                --target "$target"
                --module "$module"
                --memory64-mode "$memory64_mode"
                --browser "$browser"
                --server "$server"
                --timeout-ms "$timeout_ms"
                --prompt-timeout-ms "$prompt_timeout_ms"
                --max-root-prompt-ms "$max_root_prompt_ms"
                --artifact-dir "$artifact_dir"
                --env QEMU_WASM64_TB_OP_SELFTEST=1
                --env "QEMU_WASM64_I128_FULL_OPS=${full_mode}"
                --enable-op-stats
                "${extra_env_args[@]}"
            )
            ;;
        probe)
            cmd=(
                "${script_dir}/run-i128-softmmu-probe.sh"
                --build-dir "$build_dir"
                --target "$target"
                --module "$module"
                --memory64-mode "$memory64_mode"
                --full-mode "$full_mode"
                --browser "$browser"
                --server "$server"
                --run-ms "$run_ms"
                --artifact-dir "$artifact_dir"
                --expect-ld2 "$expect_ld2"
                --expect-st2 "$expect_st2"
                "${expect_text_args[@]}"
                "${reject_text_args[@]}"
                "${extra_env_args[@]}"
            )
            ;;
        source)
            cmd=(
                "${script_dir}/check-full-i128-plugin-callbacks.sh"
                --artifact-dir "$artifact_dir"
            )
            ;;
        *) echo "unknown runner for $entry: $runner" >&2; exit 2 ;;
    esac

    printf '[full-i128] %s\n' "$entry"
    printf '[full-i128] runner=%s full_mode=%s expect_ld2=%s expect_st2=%s\n' \
        "$runner" "$full_mode" "$expect_ld2" "$expect_st2"
    if [ "$dry_run" -eq 1 ]; then
        printf ' '
        printf ' %q' "${cmd[@]}"
        printf '\n'
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
            "$entry" dry-run 0 "$artifact_dir" 0 0 0 0 0 0 >>"$summary_file"
        continue
    fi

    status=pass
    exit_code=0
    if "${cmd[@]}"; then
        :
    else
        status=fail
        exit_code=$?
    fi

    ld_gen=0
    ld_tci=0
    ld_wasm=0
    st_gen=0
    st_tci=0
    st_wasm=0
    if [ "$status" = pass ] && [ "$runner" != source ]; then
        op_stats_json="${artifact_dir}/op-stats.json"
        if [ ! -f "$op_stats_json" ]; then
            echo "$entry: missing op-stats artifact: $op_stats_json" >&2
            status=fail
            exit_code=1
        else
            IFS=$'\t' read -r ld_gen ld_tci ld_wasm st_gen st_tci st_wasm \
                < <(extract_pair_counts "$op_stats_json")
            if ! check_expected "$entry" "$expect_ld2" "$expect_st2" \
                    "$ld_gen" "$ld_wasm" "$st_gen" "$st_wasm"; then
                status=fail
                exit_code=1
            fi
        fi
    fi
    if [ "$status" = pass ] && [ "$runner" = smoke ]; then
        if ! check_terminal_markers "$entry" "${artifact_dir}/terminal.txt"; then
            status=fail
            exit_code=1
        fi
        if [ "$status" = pass ] &&
           ! check_smoke_text_needles "$entry" "$artifact_dir"; then
            status=fail
            exit_code=1
        fi
    fi
    if [ "$status" = pass ] && [ "$runner" = probe ]; then
        if ! grep -Fq '"ok": true' "${artifact_dir}/summary.json"; then
            echo "$entry: probe summary did not report ok=true" >&2
            status=fail
            exit_code=1
        fi
    fi
    if [ "$status" = pass ] && [ "$runner" = source ]; then
        if ! grep -Fq '"ok": true' "${artifact_dir}/summary.json"; then
            echo "$entry: source summary did not report ok=true" >&2
            status=fail
            exit_code=1
        fi
    fi

    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$entry" "$status" "$exit_code" "$artifact_dir" \
        "$ld_gen" "$ld_tci" "$ld_wasm" "$st_gen" "$st_tci" "$st_wasm" \
        >>"$summary_file"

    if [ "$status" != pass ]; then
        failures=$((failures + 1))
        if [ "$keep_going" -eq 0 ]; then
            break
        fi
    fi
done < <(entry_names)

cat "$summary_file"
if [ "$failures" -ne 0 ]; then
    exit 1
fi
