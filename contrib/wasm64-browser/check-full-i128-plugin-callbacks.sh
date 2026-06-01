#!/usr/bin/env bash
set -euo pipefail

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)
artifact_dir=

while [ "$#" -gt 0 ]; do
    case "$1" in
        --artifact-dir) artifact_dir=$2; shift 2 ;;
        -h|--help)
            echo "usage: $0 [--artifact-dir DIR]"
            exit 0
            ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

if [ -n "$artifact_dir" ]; then
    mkdir -p "$artifact_dir"
fi

python3 - "$repo_dir" "$artifact_dir" <<'PY'
import json
import pathlib
import sys

repo = pathlib.Path(sys.argv[1])
artifact_dir = pathlib.Path(sys.argv[2]) if sys.argv[2] else None

checks = []

def fail(msg):
    raise SystemExit(msg)

def require(name, haystack, needle):
    ok = needle in haystack
    checks.append({"name": name, "needle": needle, "ok": ok})
    if not ok:
        fail(f"{name}: missing {needle}")

ldst = (repo / "tcg" / "tcg-op-ldst.c").read_text()
require("tcg i128 plugin low lane",
        ldst, "offsetof(CPUState, neg.plugin_mem_value_low)")
require("tcg i128 plugin high lane",
        ldst, "offsetof(CPUState, neg.plugin_mem_value_high)")
require("tcg i128 plugin low value",
        ldst, "tcg_gen_st_i64(TCGV128_LOW(val)")
require("tcg i128 plugin high value",
        ldst, "tcg_gen_st_i64(TCGV128_HIGH(val)")
require("tcg i128 plugin callback call",
        ldst, "plugin_gen_mem_callbacks(copy_addr, orig_addr, oi, rw)")
require("tcg i128 load callback after memory op",
        ldst, "plugin_gen_mem_callbacks_i128(val, ext_addr, addr, orig_oi,\n                                  QEMU_PLUGIN_MEM_R)")
require("tcg i128 store callback after memory op",
        ldst, "plugin_gen_mem_callbacks_i128(val, ext_addr, addr, orig_oi,\n                                  QEMU_PLUGIN_MEM_W)")

api = (repo / "plugins" / "api.c").read_text()
require("plugin API u128 type",
        api, "value.type = QEMU_PLUGIN_MEM_VALUE_U128")
require("plugin API u128 low",
        api, "value.data.u128.low = low")
require("plugin API u128 high",
        api, "value.data.u128.high = current_cpu->neg.plugin_mem_value_high")

header = (repo / "include" / "plugins" / "qemu-plugin.h").read_text()
require("plugin public u128 enum",
        header, "QEMU_PLUGIN_MEM_VALUE_U128")
require("plugin public u128 low field",
        header, "uint64_t low;")
require("plugin public u128 high field",
        header, "uint64_t high;")

mem_plugin = (repo / "tests" / "tcg" / "plugins" / "mem.c").read_text()
require("plugin test prints u128 high-low",
        mem_plugin, 'value.data.u128.high, value.data.u128.low')
require("plugin test compares u128 LE low lane first",
        mem_plugin, "u128_lanes[0] = GUINT64_TO_LE(value.data.u128.low)")
require("plugin test compares u128 BE high lane first",
        mem_plugin, "u128_lanes[0] = GUINT64_TO_BE(value.data.u128.high)")
if "none in test so skip" in mem_plugin:
    fail("plugin region-summary test must not skip QEMU_PLUGIN_MEM_VALUE_U128")

guest = (repo / "tests" / "tcg" / "multiarch" / "plugin" /
         "test-plugin-mem-access.c").read_text()
require("multiarch plugin u128 store",
        guest, "store_u128();")
require("multiarch plugin u128 load",
        guest, "load_u128();")
require("multiarch plugin u128 expected value",
        guest, "0xf122334455667788f123456789abcdef")

summary = {
    "ok": True,
    "checks": checks,
    "note": (
        "This source check covers the i128 plugin callback value contract. "
        "The current wasm64 browser packs keep CONFIG_PLUGIN disabled because "
        "QEMU plugins are shared-library loaded."
    ),
}

if artifact_dir:
    (artifact_dir / "summary.json").write_text(json.dumps(summary, indent=2))
    (artifact_dir / "plugin-callbacks.txt").write_text(
        "[wasm64-i128-plugin] source-equivalence PASS\n"
        "low/high CPUState plugin values, public U128 API, print-accesses, "
        "and region-summary byte image are covered.\n"
    )

print("[wasm64-i128-plugin] source-equivalence PASS")
PY
