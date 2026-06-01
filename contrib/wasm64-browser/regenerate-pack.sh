#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  regenerate-pack.sh --target TARGET --build-dir DIR --pack-dir DIR --asset-dir DIR [options]

Regenerates a browser pack directory from QEMU browser artifacts and guest
assets. The script copies:

  qemu-system-TARGET.js
  qemu-system-TARGET.wasm

from --build-dir, then regenerates:

  qemu-system-TARGET.data
  load.js
  pack-manifest.json

from --asset-dir. Asset files are mapped below /pack by default.

Options:
  --target TARGET       QEMU system target, for example x86_64, riscv64,
                        or aarch64.
  --build-dir DIR       Directory containing qemu-system-TARGET.{js,wasm}.
  --pack-dir DIR        Output pack directory.
  --asset-dir DIR       Directory containing guest assets to package.
  --vfs-root PATH       Virtual FS root for assets. Default: /pack
  --extra-file SRC[:VFS]
                        Add an extra file to the generated data package.
                        If VFS is omitted, it is mapped to /pack/basename(SRC).
                        May be repeated.
  --module FILE         Browser module file to record in the manifest.
  --dry-run             Validate inputs and print planned work only.
  -h, --help            Show this help.

The generated load.js is intentionally small and browser-smoke oriented. It is
compatible with the existing publish.sh path, which imports load.js as an ES
module and calls the default preload function before starting QEMU.
EOF
}

target=
build_dir=
pack_dir=
asset_dir=
vfs_root=/pack
module_file=
dry_run=0
extra_files=()

while [ "$#" -gt 0 ]; do
    case "$1" in
        --target) target=$2; shift 2 ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --pack-dir) pack_dir=$2; shift 2 ;;
        --asset-dir) asset_dir=$2; shift 2 ;;
        --vfs-root) vfs_root=$2; shift 2 ;;
        --extra-file) extra_files+=("$2"); shift 2 ;;
        --module) module_file=$2; shift 2 ;;
        --dry-run) dry_run=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$target" ] || [ -z "$build_dir" ] ||
   [ -z "$pack_dir" ] || [ -z "$asset_dir" ]; then
    usage >&2
    exit 2
fi

case "$vfs_root" in
    /*) ;;
    *) echo "--vfs-root must be absolute: $vfs_root" >&2; exit 2 ;;
esac

artifact_base="qemu-system-${target}"
js_in="${build_dir}/${artifact_base}.js"
wasm_in="${build_dir}/${artifact_base}.wasm"

for path in "$build_dir" "$asset_dir"; do
    if [ ! -d "$path" ]; then
        echo "missing directory: $path" >&2
        exit 1
    fi
done
for path in "$js_in" "$wasm_in"; do
    if [ ! -f "$path" ]; then
        echo "missing QEMU artifact: $path" >&2
        exit 1
    fi
done
if [ -n "$module_file" ] && [ ! -f "$module_file" ]; then
    echo "missing module file: $module_file" >&2
    exit 1
fi
for item in "${extra_files[@]}"; do
    src=${item%%:*}
    vfs=
    if [ "$src" != "$item" ]; then
        vfs=${item#*:}
    fi
    if [ ! -f "$src" ]; then
        echo "missing extra file: $src" >&2
        exit 1
    fi
    if [ -n "$vfs" ]; then
        case "$vfs" in
            /*) ;;
            *) echo "extra file VFS path must be absolute: $vfs" >&2; exit 2 ;;
        esac
    fi
done

if [ "$dry_run" -eq 1 ]; then
    echo "would create/update pack_dir=$pack_dir"
    echo "would copy $js_in -> ${pack_dir}/${artifact_base}.js"
    echo "would copy $wasm_in -> ${pack_dir}/${artifact_base}.wasm"
    echo "would regenerate ${pack_dir}/${artifact_base}.data from $asset_dir"
    echo "would regenerate ${pack_dir}/load.js"
    echo "would write ${pack_dir}/pack-manifest.json"
    for item in "${extra_files[@]}"; do
        echo "would add extra file: $item"
    done
    exit 0
fi

mkdir -p "$pack_dir"
cp "$js_in" "${pack_dir}/${artifact_base}.js"
cp "$wasm_in" "${pack_dir}/${artifact_base}.wasm"

python3 - "$target" "$build_dir" "$pack_dir" "$asset_dir" "$vfs_root" "$module_file" "${extra_files[@]}" <<'PY'
import hashlib
import json
import os
import stat
import sys
from datetime import datetime, timezone
from pathlib import Path

target = sys.argv[1]
build_dir = Path(sys.argv[2])
pack_dir = Path(sys.argv[3])
asset_dir = Path(sys.argv[4])
vfs_root = sys.argv[5].rstrip("/") or "/"
module_file = sys.argv[6]
extra_specs = sys.argv[7:]

artifact_base = f"qemu-system-{target}"
data_path = pack_dir / f"{artifact_base}.data"
load_path = pack_dir / "load.js"
manifest_path = pack_dir / "pack-manifest.json"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def js_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=False)


files = []
for path in sorted(asset_dir.rglob("*")):
    if not path.is_file():
        continue
    mode = path.stat().st_mode
    if stat.S_ISFIFO(mode) or stat.S_ISSOCK(mode):
        continue
    rel = path.relative_to(asset_dir).as_posix()
    files.append((path, f"{vfs_root}/{rel}".replace("//", "/")))

for spec in extra_specs:
    src_text, sep, vfs_name = spec.partition(":")
    src = Path(src_text)
    if not sep:
        vfs_name = f"{vfs_root}/{src.name}".replace("//", "/")
    if not vfs_name.startswith("/"):
        raise SystemExit(f"extra file VFS path must be absolute: {vfs_name}")
    files.append((src, vfs_name))

if not files:
    raise SystemExit(f"no files found under asset dir: {asset_dir}")

seen_vfs = {}
for src, vfs_name in files:
    if vfs_name in seen_vfs:
        raise SystemExit(
            f"duplicate VFS path: {vfs_name} from {src} and {seen_vfs[vfs_name]}"
        )
    seen_vfs[vfs_name] = src

metadata_files = []
assets = []
offset = 0
with data_path.open("wb") as out:
    for src, vfs_name in files:
        data = src.read_bytes()
        start = offset
        out.write(data)
        offset += len(data)
        metadata_files.append({
            "filename": vfs_name,
            "start": start,
            "end": offset,
        })
        assets.append({
            "source": str(src),
            "vfs": vfs_name,
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        })

dirs = sorted({
    str(Path(item["filename"]).parent).replace("\\", "/")
    for item in metadata_files
})
dirs = [d for d in dirs if d not in ("", ".")]

metadata = {
    "files": metadata_files,
    "remote_package_size": offset,
}
metadata_json = json.dumps(metadata, separators=(",", ":"))

dir_lines = []
for d in dirs:
    parts = [p for p in d.split("/") if p]
    cur = ""
    for part in parts:
        parent = cur or "/"
        cur = f"{cur}/{part}" if cur else f"/{part}"
        line = (
            f"        Module['FS_createPath']("
            f"{js_string(parent)}, {js_string(part)}, true, true);"
        )
        if line not in dir_lines:
            dir_lines.append(line)

load_js = f"""export default async function loadDataFile(Module) {{
  if (!Module['expectedDataFileDownloads']) Module['expectedDataFileDownloads'] = 0;
  Module['expectedDataFileDownloads']++;

  var isPthread = typeof ENVIRONMENT_IS_PTHREAD != 'undefined' && ENVIRONMENT_IS_PTHREAD;
  var isWasmWorker = typeof ENVIRONMENT_IS_WASM_WORKER != 'undefined' && ENVIRONMENT_IS_WASM_WORKER;
  if (isPthread || isWasmWorker) return;

  var isNode = globalThis.process &&
    globalThis.process.versions &&
    globalThis.process.versions.node &&
    globalThis.process.type != 'renderer';
  var require;
  if (isNode) {{
    const {{ createRequire }} = await import('module');
    require = createRequire(import.meta.url);
  }}

  return new Promise((loadDataResolve, loadDataReject) => {{
    async function loadPackage(metadata) {{
      var PACKAGE_NAME = {js_string(f"{artifact_base}.data")};
      var REMOTE_PACKAGE_BASE = PACKAGE_NAME;
      var REMOTE_PACKAGE_NAME = Module['locateFile'] ?
        Module['locateFile'](REMOTE_PACKAGE_BASE, '') : REMOTE_PACKAGE_BASE;
      var REMOTE_PACKAGE_SIZE = metadata['remote_package_size'];

      async function fetchRemotePackage(packageName, packageSize) {{
        if (isNode) {{
          var contents = require('fs').readFileSync(packageName);
          return new Uint8Array(contents).buffer;
        }}
        if (!Module['dataFileDownloads']) Module['dataFileDownloads'] = {{}};
        var response = await fetch(packageName);
        if (!response.ok) {{
          throw new Error(`${{response.status}}: ${{response.url}}`);
        }}

        const chunks = [];
        const headers = response.headers;
        const total = Number(headers.get('Content-Length') || packageSize);
        let loaded = 0;
        const reader = response.body.getReader();
        while (1) {{
          var {{done, value}} = await reader.read();
          if (done) break;
          chunks.push(value);
          loaded += value.length;
          Module['dataFileDownloads'][packageName] = {{loaded, total}};
        }}

        const packageData = new Uint8Array(chunks.map((c) => c.length).reduce((a, b) => a + b, 0));
        let offset = 0;
        for (const chunk of chunks) {{
          packageData.set(chunk, offset);
          offset += chunk.length;
        }}
        return packageData.buffer;
      }}

      var fetched = Module['getPreloadedPackage'] &&
        Module['getPreloadedPackage'](REMOTE_PACKAGE_NAME, REMOTE_PACKAGE_SIZE);
      var fetchPromise = fetched ? Promise.resolve(fetched) :
        fetchRemotePackage(REMOTE_PACKAGE_NAME, REMOTE_PACKAGE_SIZE);

      async function runWithFS(Module) {{
        function assert(check, msg) {{
          if (!check) throw new Error(msg);
        }}
{os.linesep.join(dir_lines)}

        for (var file of metadata['files']) {{
          Module['addRunDependency'](`fp ${{file['filename']}}`);
        }}
        Module['addRunDependency'](`datafile_${{PACKAGE_NAME}}`);

        try {{
          fetched = await fetchPromise;
          assert(fetched, 'Loading data file failed.');
          assert(fetched.constructor.name === ArrayBuffer.name,
                 'bad input to processPackageData ' + fetched.constructor.name);
          var byteArray = new Uint8Array(fetched);
          for (var file of metadata['files']) {{
            var data = byteArray.subarray(file['start'], file['end']);
            Module['FS_createDataFile'](file['filename'], null, data, true, true, true);
            Module['removeRunDependency'](`fp ${{file['filename']}}`);
          }}
          Module['removeRunDependency'](`datafile_${{PACKAGE_NAME}}`);
          loadDataResolve();
        }} catch (error) {{
          loadDataReject(error);
        }}
      }}

      if (Module['calledRun']) {{
        runWithFS(Module).catch(loadDataReject);
      }} else {{
        if (!Module['preRun']) Module['preRun'] = [];
        Module['preRun'].push(runWithFS);
      }}
    }}

    loadPackage({metadata_json}).catch(loadDataReject);
  }});
}}
"""
load_path.write_text(load_js)

outputs = []
for name in (f"{artifact_base}.js", f"{artifact_base}.wasm", f"{artifact_base}.data", "load.js"):
    path = pack_dir / name
    outputs.append({
        "path": str(path),
        "size": path.stat().st_size,
        "sha256": sha256(path),
    })

manifest = {
    "generatedAt": datetime.now(timezone.utc).isoformat(),
    "target": target,
    "buildDir": str(build_dir),
    "packDir": str(pack_dir),
    "assetDir": str(asset_dir),
    "vfsRoot": vfs_root,
    "module": module_file,
    "remotePackageSize": offset,
    "assetCount": len(assets),
    "assets": assets,
    "outputs": outputs,
}
manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")

print(f"generated {data_path}: {offset} bytes, {len(assets)} assets")
print(f"generated {load_path}")
print(f"generated {manifest_path}")
PY

echo "regenerated ${artifact_base} browser pack at ${pack_dir}"
