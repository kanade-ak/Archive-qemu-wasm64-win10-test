#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  sync-pack-artifacts.sh --build-dir DIR --pack-dir DIR --target TARGET [options]

Copies browser QEMU artifacts from a build directory into a reusable matrix pack
directory:

  qemu-system-TARGET.js
  qemu-system-TARGET.wasm
  qemu-system-TARGET.data
  load.js

Options:
  --fix-load-size   Rewrite load.js remote_package_size to the actual .data size
                    when the only detected mismatch is the package size.
  --dry-run         Print the copy actions and validation result without writing.
  -h, --help        Show this help.

The script validates that load.js refers to qemu-system-TARGET.data and that its
remote_package_size matches the copied .data size. The .data file and load.js
must still come from the same Emscripten pack step; changing file offsets or
guest assets requires regenerating the Emscripten data package, not just editing
the size field.
EOF
}

build_dir=
pack_dir=
target=
fix_load_size=0
dry_run=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir) build_dir=$2; shift 2 ;;
        --pack-dir) pack_dir=$2; shift 2 ;;
        --target) target=$2; shift 2 ;;
        --fix-load-size) fix_load_size=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$build_dir" ] || [ -z "$pack_dir" ] || [ -z "$target" ]; then
    usage >&2
    exit 2
fi

artifact_base="qemu-system-${target}"
required=(
    "${artifact_base}.js"
    "${artifact_base}.wasm"
    "${artifact_base}.data"
    "load.js"
)

for file in "${required[@]}"; do
    if [ ! -f "${build_dir}/${file}" ]; then
        echo "missing ${build_dir}/${file}" >&2
        exit 1
    fi
done

if [ "$dry_run" -eq 0 ]; then
    mkdir -p "$pack_dir"
fi

for file in "${required[@]}"; do
    echo "copy ${build_dir}/${file} -> ${pack_dir}/${file}"
    if [ "$dry_run" -eq 0 ]; then
        cp "${build_dir}/${file}" "${pack_dir}/${file}"
    fi
done

validate_dir=$pack_dir
if [ "$dry_run" -eq 1 ]; then
    validate_dir=$build_dir
fi

python3 - "$validate_dir" "$artifact_base" "$fix_load_size" "$dry_run" <<'PY'
from pathlib import Path
import re
import sys

pack_dir = Path(sys.argv[1])
artifact_base = sys.argv[2]
fix_load_size = sys.argv[3] == "1"
dry_run = sys.argv[4] == "1"

data_name = f"{artifact_base}.data"
data_path = pack_dir / data_name
load_path = pack_dir / "load.js"

data_size = data_path.stat().st_size
text = load_path.read_text()

needles = [
    f"var PACKAGE_NAME = '{data_name}';",
    f"var REMOTE_PACKAGE_BASE = '{data_name}';",
    f"datafile_{data_name}",
]
missing = [needle for needle in needles if needle not in text]
if missing:
    raise SystemExit(
        "load.js does not match target data package: " + ", ".join(missing)
    )

match = re.search(r'"remote_package_size"\s*:\s*(\d+)', text)
if not match:
    raise SystemExit("load.js remote_package_size not found")

load_size = int(match.group(1))
if load_size != data_size:
    msg = (
        f"load.js remote_package_size={load_size} does not match "
        f"{data_name} size={data_size}"
    )
    if not fix_load_size:
        raise SystemExit(msg + " (rerun with --fix-load-size to rewrite it)")
    if dry_run:
        print(f"would update {load_path}: {load_size} -> {data_size}")
    else:
        text = text[:match.start(1)] + str(data_size) + text[match.end(1):]
        load_path.write_text(text)
        print(f"updated {load_path}: remote_package_size {load_size} -> {data_size}")
else:
    print(f"validated {load_path}: remote_package_size={data_size}")
PY

echo "synced ${artifact_base} pack artifacts to ${pack_dir}"
