#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  check-direct-op-backlog.sh [options]

Options:
  --allow NAME       Allow one intentionally unsupported outop name.
                     May be repeated. Default: divs2, divu2.
  --strict-missing   Also fail if a default allowed outop is no longer
                     present as C_NotImplemented.
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)
strict_missing=0
allow=()

while [ "$#" -gt 0 ]; do
    case "$1" in
        --allow) allow+=("$2"); shift 2 ;;
        --strict-missing) strict_missing=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ "${#allow[@]}" -eq 0 ]; then
    allow=(divs2 divu2)
fi

python3 - "$repo_dir" "$strict_missing" "${allow[@]}" <<'PY'
import pathlib
import re
import sys

repo = pathlib.Path(sys.argv[1])
strict_missing = sys.argv[2] == "1"
allowed = set(sys.argv[3:])
target = repo / "tcg/wasm64/tcg-target.c.inc"
text = target.read_text()

not_implemented = []
pattern = re.compile(
    r"static const\s+\w+\s+outop_(?P<name>\w+)\s*=\s*\{(?P<body>.*?)\n\};",
    re.S,
)
for match in pattern.finditer(text):
    if "C_NotImplemented" in match.group("body"):
        not_implemented.append(match.group("name"))

unexpected = sorted(set(not_implemented) - allowed)
missing_allowed = sorted(allowed - set(not_implemented))

print("[wasm64-direct-op-check] C_NotImplemented outops: " +
      (", ".join(sorted(not_implemented)) if not_implemented else "(none)"))
print("[wasm64-direct-op-check] allowed: " +
      (", ".join(sorted(allowed)) if allowed else "(none)"))

if unexpected:
    print("[wasm64-direct-op-check] unexpected unsupported outops: " +
          ", ".join(unexpected), file=sys.stderr)
    sys.exit(1)
if strict_missing and missing_allowed:
    print("[wasm64-direct-op-check] allowed outops no longer unsupported: " +
          ", ".join(missing_allowed), file=sys.stderr)
    sys.exit(1)

print("[wasm64-direct-op-check] PASS")
PY
