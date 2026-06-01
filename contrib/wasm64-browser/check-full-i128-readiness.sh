#!/usr/bin/env bash
set -euo pipefail

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)
target_has="${repo_dir}/tcg/wasm64/tcg-target-has.h"
ldst="${repo_dir}/tcg/tcg-op-ldst.c"
direct_log=$(mktemp)
full_list=$(mktemp)

cleanup() {
    rm -f "$direct_log" "$full_list"
}
trap cleanup EXIT

fail() {
    echo "[wasm64-full-i128-readiness] $*" >&2
    exit 1
}

grep -Eq '^#define[[:space:]]+TCG_TARGET_HAS_qemu_ldst_i128[[:space:]]+1$' \
    "$target_has" || fail "TCG_TARGET_HAS_qemu_ldst_i128 must be enabled"

grep -Eq '^#define[[:space:]]+TCG_TARGET_HAS_qemu_ldst_i128_pair[[:space:]]+1$' \
    "$target_has" || fail "TCG_TARGET_HAS_qemu_ldst_i128_pair must remain 1"

grep -Eq '^#define[[:space:]]+TCG_TARGET_HAS_qemu_ldst_i128_full[[:space:]]+1$' \
    "$target_has" || fail "missing full-i128 development predicate"

grep -Fq 'QEMU_WASM64_I128_PAIR_OPS' "$ldst" || \
    fail "missing pair-safe runtime gate"

grep -Fq 'QEMU_WASM64_I128_FULL_OPS' "$ldst" || \
    fail "missing full-i128 runtime gate"

grep -Fq 'use_qemu_ldst_i128_full' "$ldst" || \
    fail "missing full-i128 lowering guard"

grep -Fq 'MO_ATOM_IFALIGN_PAIR' "$ldst" || \
    fail "missing pair-safe atomicity classification"

grep -Fq 'MO_ATOM_WITHIN16_PAIR' "$ldst" || \
    fail "missing full-i128 atomicity exclusion inventory"

"${script_dir}/check-direct-op-backlog.sh" >"$direct_log"
cat "$direct_log"

"${script_dir}/check-full-i128-source-guards.sh"
"${script_dir}/check-full-i128-natural-atom-sources.sh"

for script in \
    mk-s390x-i128-bswap-probe.sh \
    mk-ppc64-i128-bswap-probe.sh \
    run-i128-softmmu-probe.sh; do
    bash -n "${script_dir}/${script}" || fail "syntax check failed: $script"
done
node --check "${script_dir}/probe.js" >/dev/null
node --check "${script_dir}/module-aarch64-virt-baremetal-max-mt-smp2.js" >/dev/null
node --check "${script_dir}/module-s390x-i128-ifalign-parallel-probe.js" >/dev/null

grep -Fq -- '--reject-text' "${script_dir}/run-i128-softmmu-probe.sh" || \
    fail "softmmu probe runner must support fail-loop rejection"
grep -Fq 'clc  16(16,%r2),0(%r2)' \
    "${script_dir}/mk-s390x-i128-bswap-probe.sh" || \
    fail "s390x probe must self-check the stored byte image"
grep -Fq 'cmpd 8, 9' "${script_dir}/mk-ppc64-i128-bswap-probe.sh" || \
    fail "ppc64 probe must self-check stored lanes"

"${script_dir}/run-full-i128-memory-matrix.sh" --list >"$full_list"
for entry in full-pair-safe-ld full-pair-safe-st full-pair-safe-all \
    atom-none atom-ifalign-pair atom-ifalign atom-subalign \
    atom-within16 atom-within16-pair byteswap-load-store softmmu-tlb-miss \
    page-crossing-first-half-fault page-crossing-second-half-fault \
    mmio-fallback plugin-callbacks; do
    if ! grep -Fq "$entry" "$full_list"; then
        cat "$full_list" >&2
        fail "full-i128 matrix list missing $entry"
    fi
done

echo "[wasm64-full-i128-readiness] PASS"
