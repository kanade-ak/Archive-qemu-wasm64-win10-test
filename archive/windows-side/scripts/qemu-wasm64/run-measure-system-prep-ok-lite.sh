#!/usr/bin/env bash
set -euo pipefail

: "${SERVE_DIR:?SERVE_DIR is required}"
: "${CASE_NAME:?CASE_NAME is required}"

measure_date="${MEASURE_DATE:-$(TZ=Asia/Tokyo date +%F)}"
out_dir="/mnt/e/win/measurements/qemu-wasm64/${measure_date}"
mkdir -p "${out_dir}"

port="${PORT:-8992}"
out_file="${OUT_FILE:-${out_dir}/system-prep-ok-${CASE_NAME}.json}"
if [ -n "${EXTRA_ENV_B64:-}" ]; then
  extra_env="$(printf '%s' "${EXTRA_ENV_B64}" | base64 -d)"
else
  extra_env="${EXTRA_ENV:-}"
fi
server_pid=""

python3 \
  "${SERVE_COOP:-/home/kokoa/src/qemu-upstream-wasm64-step20-postdiff-pc2-clone-progress-diagnostics-fork-20260525/contrib/wasm64-browser/serve-coop.py}" \
  --host 127.0.0.1 \
  --directory "${SERVE_DIR}" \
  --port "${port}" \
  >/tmp/qemu-wasm64-system-prep-lite-${port}.log 2>&1 &
server_pid="$!"
trap 'if [ -n "$server_pid" ]; then kill "$server_pid" 2>/dev/null || true; fi' EXIT
sleep 1

manifest="system-prep-ok-${CASE_NAME}-$(date +%s%3N)-1"
base_url="http://127.0.0.1:${port}/index.html?display=browser-canvas&runtime_profile=win10-worker-runtime-stable3&disk_backend=browser-overlay&disk_url=win10-m1-worker-runtime-ok-ready-checkpoint.raw&disk_size=34359738368&incoming_backend=browser-http&incoming_url=m1-worker-runtime-ok-ready-checkpoint.mig&incoming_size=1556085910&qmp_cont=1&monitor=none&serial=none&boot=order%3Dc%2Cmenu%3Don%2Cstrict%3Doff%2Creboot-timeout%3D-1"
base_env="&env_QEMU_WASM64_INLINE_XMM_SIMD=1&env_QEMU_WASM64_INLINE_GVEC_OPS=1&env_QEMU_WASM64_INLINE_GVEC_NO_FALLBACK=1&env_QEMU_WASM64_TCG_POST_INPUT_RUNTIME_TB_BUDGET=2304&env_QEMU_WASM64_HPET_AFTER_POINTER_UP_MIN_PERIOD_MS=150"

export NODE_PATH=/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules
export MEASURE_URL="${base_url}${base_env}${extra_env}&overlay_manifest=${manifest}"
export MEASURE_CASE="${CASE_NAME}"
export MEASURE_DESKTOP_TIMEOUT_MS="${MEASURE_DESKTOP_TIMEOUT_MS:-30000}"
export MEASURE_OK_TIMEOUT_MS="${MEASURE_OK_TIMEOUT_MS:-120000}"
export MEASURE_SAMPLE_MS="${MEASURE_SAMPLE_MS:-400}"
export MEASURE_PRE_ACTION_IDLE_MS="${MEASURE_PRE_ACTION_IDLE_MS:-100}"
export MEASURE_POST_OK_IDLE_MS="${MEASURE_POST_OK_IDLE_MS:-1000}"
export MEASURE_GUEST_X="${MEASURE_GUEST_X:-545}"
export MEASURE_GUEST_Y="${MEASURE_GUEST_Y:-499}"

node /mnt/e/win/scripts/qemu-wasm64/measure-system-prep-ok-lite.mjs \
  "${out_file}"
