#!/usr/bin/env bash
set -euo pipefail

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

python3 - "$repo_dir" <<'PY'
import re
import sys
from pathlib import Path

repo = Path(sys.argv[1])
targets = [
    repo / "target",
]


def fail(msg: str) -> None:
    print(f"[wasm64-natural-atom-sources] {msg}", file=sys.stderr)
    raise SystemExit(1)


def read(rel: str) -> str:
    return (repo / rel).read_text(encoding="utf-8")


def target_sources() -> dict[Path, str]:
    out = {}
    for root in targets:
        for path in root.rglob("*"):
            if path.suffix not in {".c", ".h", ".inc"}:
                continue
            out[path] = path.read_text(encoding="utf-8", errors="replace")
    return out


sources = target_sources()
combined = "\n".join(sources.values())

if "tcg_gen_qemu_ld_i128" not in combined or "tcg_gen_qemu_st_i128" not in combined:
    fail("target translators must still contain natural i128 load/store emitters")

arm_h = read("target/arm/tcg/translate.h")
if "s->lse2 ? MO_ATOM_WITHIN16_PAIR : MO_ATOM_IFALIGN_PAIR" not in arm_h:
    fail("AArch64 LSE2 natural WITHIN16_PAIR source marker is missing")

s390x = read("target/s390x/tcg/translate.c")
if "tcg_gen_qemu_ld_i128(t, o->addr1, get_mem_index(s), MO_BE | MO_128)" not in s390x:
    fail("s390x LPQ natural IFALIGN i128 load source marker is missing")
if "tcg_gen_qemu_st_i128(t, o->in2, get_mem_index(s), MO_BE | MO_128)" not in s390x:
    fail("s390x STPQ natural IFALIGN i128 store source marker is missing")

bad_subalign = []
bad_within16 = []
for path, text in sources.items():
    rel = path.relative_to(repo).as_posix()
    if re.search(r"MO_128[^\n;]*MO_ATOM_SUBALIGN|MO_ATOM_SUBALIGN[^\n;]*MO_128",
                 text):
        bad_subalign.append(rel)
    if re.search(r"MO_128[^\n;]*MO_ATOM_WITHIN16(?!_PAIR)|"
                 r"MO_ATOM_WITHIN16(?!_PAIR)[^\n;]*MO_128",
                 text):
        bad_within16.append(rel)

if bad_subalign:
    fail("unexpected natural 128-bit SUBALIGN source candidates: " +
         ", ".join(sorted(set(bad_subalign))))

# AArch64 has scalar WITHIN16 source text in finalize_memop, but the natural
# 128-bit guest paths currently observed either use pair atomicity or lower
# through atomic cmpxchg and do not expose a standalone scalar qemu_ld2/st2
# memop. Keep the forced matrix entry intentional until an executable guest
# proves memop=0x4xx without QEMU_WASM64_I128_FORCE_ATOM.
allowed_within16 = {"target/arm/tcg/translate.h"}
unexpected_within16 = sorted(set(bad_within16) - allowed_within16)
if unexpected_within16:
    fail("unexpected natural scalar WITHIN16 i128 source candidates: " +
         ", ".join(unexpected_within16))

print("[wasm64-natural-atom-sources] PASS")
PY
