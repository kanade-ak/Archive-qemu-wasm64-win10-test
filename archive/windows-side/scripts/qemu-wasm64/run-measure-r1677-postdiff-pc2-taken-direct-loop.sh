#!/usr/bin/env bash
set -euo pipefail

mode="${1:-optin-fastpath-pc12-pc2directloop-progress-diag}"
measure_date="${MEASURE_DATE:-$(TZ=Asia/Tokyo date +%F)}"
out_dir="/mnt/e/win/measurements/qemu-wasm64/${measure_date}"
mkdir -p "${out_dir}"
timeout_ms=45000

case "$mode" in
  optin-fastpath-pc12-pc2directloop-progress-diag)
    suffix="optin-fastpath-pc12-pc2directloop-progress-diag"
    extra_env="&env_QEMU_WASM64_POSTDIFF_WORKUNIT_STATS=1&env_QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH=1&env_QEMU_WASM64_POSTDIFF_EXACT_TEMPLATE_FASTPATH_PC2=1&env_QEMU_WASM64_POSTDIFF_STATE_CONTRACT_STATS=1&env_QEMU_WASM64_POSTDIFF_PC2_CLONE_PROGRESS_STATS=1&env_QEMU_WASM64_POSTDIFF_PC2_TAKEN_DIRECT_LOOP=1&env_QEMU_WASM64_POSTDIFF_FASTPATH_FALLTHROUGH_CLEAN=1&env_QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_CONST_HOIST=1&env_QEMU_WASM64_TARGET_WORKUNIT_LOCAL_V128_DIRECT_BODY=1&env_QEMU_WASM64_TARGET_WORKUNIT_TAKEN_RESUME_CURRENT=1&env_QEMU_WASM64_TCG_SAME_TB_LOOP_BUDGET=64&env_QEMU_WASM64_QEMU_LDST_EXACT_PREPROBE_STATS=1"
    ;;
  * )
    echo "usage: $0 [optin-fastpath-pc12-pc2directloop-progress-diag]" >&2
    exit 2
    ;;
esac

case_name="stable3-redesign-fork-r1677-postdiff-pc2-taken-direct-loop-${suffix}"
server_pid=""
port="${PORT:-8994}"

python3 \
  /home/kokoa/src/qemu-upstream-wasm64-step22-postdiff-pc2-taken-direct-loop-fork-20260525/contrib/wasm64-browser/serve-coop.py \
  --host 127.0.0.1 \
  --directory /home/kokoa/src/htdocs-qemu-wasm64-redesign-fork-r1677-postdiff-pc2-taken-direct-loop \
  --port "${port}" \
  >/tmp/qemu-wasm64-r1677-serve-${port}.log 2>&1 &
server_pid="$!"
trap 'if [ -n "$server_pid" ]; then kill "$server_pid" 2>/dev/null || true; fi' EXIT
sleep 1

export NODE_PATH=/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules
export MEASURE_URL="http://127.0.0.1:${port}/index.html?display=browser-canvas&runtime_profile=win10-worker-runtime-stable3&disk_backend=browser-overlay&disk_url=win10-m1-worker-runtime-ok-ready-checkpoint.raw&disk_size=34359738368&incoming_backend=browser-http&incoming_url=m1-worker-runtime-ok-ready-checkpoint.mig&incoming_size=1556085910&qmp_cont=1&monitor=none&serial=none&boot=order%3Dc%2Cmenu%3Don%2Cstrict%3Doff%2Creboot-timeout%3D-1&env_QEMU_WASM64_INLINE_XMM_SIMD=1&env_QEMU_WASM64_INLINE_GVEC_OPS=1&env_QEMU_WASM64_INLINE_GVEC_NO_FALLBACK=1&env_QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=2304&env_QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=150${extra_env}"
export MEASURE_CASE="${case_name}"
export MEASURE_TIMEOUT_MS="${timeout_ms}"
export MEASURE_SAMPLE_MS=500
export MEASURE_PRE_CLICK_MS=10000

node /mnt/e/win/scripts/qemu-wasm64/measure-worker-postdiff-lite.mjs \
  "${out_dir}/${case_name}.json"
