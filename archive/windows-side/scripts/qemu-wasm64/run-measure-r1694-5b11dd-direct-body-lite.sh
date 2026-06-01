#!/usr/bin/env bash
set -euo pipefail

mode="${1:-direct-prodish}"
measure_date="${MEASURE_DATE:-$(TZ=Asia/Tokyo date +%F)}"
out_dir="/mnt/e/win/measurements/qemu-wasm64/${measure_date}"
mkdir -p "${out_dir}"

post_input_runtime_tb_budget="${POST_INPUT_RUNTIME_TB_BUDGET:-2304}"
extra_env="${EXTRA_ENV:-}"

case "$mode" in
  direct-prodish)
    suffix="optin-fastpath-pc12-5b11dd-direct-body-directloop-exitbudget-budget16-ldst-pc-ordinal-prodish"
    variant_env="&env_QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY=1"
    ;;
  direct-boundarydiag)
    suffix="optin-fastpath-pc12-5b11dd-direct-body-directloop-exitbudget-budget16-boundarydiag"
    variant_env="&env_QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY=1&env_QEMU_WASM64_POSTDIFF_WORKUNIT_STATS=1&env_QEMU_WASM64_POSTDIFF_PC2_CLONE_PROGRESS_STATS=1&env_QEMU_WASM64_PARTIAL_RESUME_STATS=1&env_QEMU_WASM64_TCG_BOUNDARY_TRACE=1&env_QEMU_WASM64_TCG_BOUNDARY_TRACE_INTERVAL=64&env_QEMU_WASM64_TCG_BOUNDARY_TRACE_MAX_SAMPLES=512&env_QEMU_WASM64_SUPERBLOCK_RESUME_FOLLOWUP_STATS=1"
    ;;
  direct-pc2diag)
    suffix="optin-fastpath-pc12-5b11dd-direct-body-directloop-exitbudget-budget16-pc2diag"
    variant_env="&env_QEMU_WASM64_POSTDIFF_5B11DD_DIRECT_BODY=1&env_QEMU_WASM64_POSTDIFF_WORKUNIT_STATS=1&env_QEMU_WASM64_POSTDIFF_PC2_CLONE_PROGRESS_STATS=1"
    ;;
  staged-preprobe-prodish)
    suffix="optin-fastpath-pc12-5b11dd-staged-preprobe-directloop-exitbudget-budget16-ldst-pc-ordinal-prodish"
    variant_env="&env_QEMU_WASM64_POSTDIFF_5B11DD_STAGED_PREPROBE=1"
    ;;
  control-prodish)
    suffix="optin-fastpath-pc12-5b11dd-direct-body-control-directloop-exitbudget-budget16-ldst-pc-ordinal-prodish"
    variant_env=""
    ;;
  * )
    echo "usage: $0 [direct-prodish|direct-boundarydiag|direct-pc2diag|staged-preprobe-prodish|control-prodish]" >&2
    exit 2
    ;;
esac

case_name="stable3-redesign-fork-r1694-5b11dd-direct-body-${suffix}"
run_suffix="${RUN_SUFFIX:-}"
if [ -n "${run_suffix}" ]; then
  run_suffix="-${run_suffix}"
fi
out_file="${out_dir}/system-prep-ok-${case_name}${run_suffix}.json"
port="${PORT:-9013}"
server_pid=""

python3 \
  /home/kokoa/src/qemu-upstream-wasm64-step33-5b11dd-direct-body-fork-20260525/contrib/wasm64-browser/serve-coop.py \
  --host 127.0.0.1 \
  --directory /home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1694-5b11dd-direct-body \
  --port "${port}" \
  >/tmp/qemu-wasm64-r1694-5b11dd-direct-body-${port}.log 2>&1 &
server_pid="$!"
trap 'if [ -n "$server_pid" ]; then kill "$server_pid" 2>/dev/null || true; fi' EXIT
sleep 1

manifest="system-prep-ok-${case_name}-$(date +%s%3N)-1"
base_url="http://127.0.0.1:${port}/index.html?display=browser-canvas&runtime_profile=win10-worker-runtime-stable3&disk_backend=browser-overlay&disk_url=win10-m1-worker-runtime-ok-ready-checkpoint.raw&disk_size=34359738368&incoming_backend=browser-http&incoming_url=m1-worker-runtime-ok-ready-checkpoint.mig&incoming_size=1556085910&qmp_cont=1&monitor=none&serial=none&boot=order%3Dc%2Cmenu%3Don%2Cstrict%3Doff%2Creboot-timeout%3D-1"
base_env="&env_QEMU_WASM64_INLINE_XMM_SIMD=1&env_QEMU_WASM64_INLINE_GVEC_OPS=1&env_QEMU_WASM64_INLINE_GVEC_NO_FALLBACK=1&env_QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=${post_input_runtime_tb_budget}&env_QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=150"
fastpath_env="&env_QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH=1&env_QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH_PC2=1&env_QEMU_WASM64_POSTDIFF_PC2_TAKEN_DIRECT_LOOP=1&env_QEMU_WASM64_POSTDIFF_PC2_DIRECT_LOOP_EXIT_ON_BUDGET=1&env_QEMU_WASM64_POSTDIFF_FASTPATH_FALLTHROUGH_CLEAN=1&env_QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_CONST_HOIST=1&env_QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_DIRECT_BODY=1&env_QEMU_WASM64_TARGET_WORKUNIT_TAKEN_DIRECT_LOOP=1&env_QEMU_WASM64_TARGET_WORKUNIT_DIRECT_LOOP_EXIT_ON_BUDGET=1&env_QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET=16"
shape_env="&env_QEMU_WASM64_QEMU_LDST_PC_STATS=1&env_QEMU_WASM64_QEMU_LDST_PC_STATS_PC_LOW=0x7df4495b11ba&env_QEMU_WASM64_QEMU_LDST_PC_STATS_PC_HIGH=0x7df4495b11ff&env_QEMU_WASM64_QEMU_LDST_PC_SPLIT_STATS=1&env_QEMU_WASM64_QEMU_LDST_PC_ORDINAL_STATS=1&env_QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS=1&env_QEMU_WASM64_POSTDIFF_STATE_CONTRACT_STATS=1"

export NODE_PATH=/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules
export MEASURE_URL="${base_url}${base_env}${fastpath_env}${shape_env}${variant_env}${extra_env}&overlay_manifest=${manifest}"
export MEASURE_CASE="${case_name}"
export MEASURE_DESKTOP_TIMEOUT_MS="${MEASURE_DESKTOP_TIMEOUT_MS:-30000}"
export MEASURE_OK_TIMEOUT_MS="${MEASURE_OK_TIMEOUT_MS:-60000}"
export MEASURE_SAMPLE_MS="${MEASURE_SAMPLE_MS:-400}"
export MEASURE_PRE_ACTION_IDLE_MS="${MEASURE_PRE_ACTION_IDLE_MS:-100}"
export MEASURE_POST_OK_IDLE_MS="${MEASURE_POST_OK_IDLE_MS:-1000}"
export MEASURE_GUEST_X="${MEASURE_GUEST_X:-545}"
export MEASURE_GUEST_Y="${MEASURE_GUEST_Y:-499}"

node /mnt/e/win/scripts/qemu-wasm64/measure-system-prep-ok-lite.mjs \
  "${out_file}"
