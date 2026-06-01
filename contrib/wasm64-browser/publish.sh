#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  publish.sh --build-dir DIR --target TARGET --htdocs DIR --module FILE [--memory64-mode 1|2|auto] [--instantiate-num N] [--initial-memory BYTES] [--env KEY=VALUE] [--http-file SRC[:NAME]] [--port PORT] [--container NAME]

Copies QEMU wasm browser artifacts into an htdocs directory and optionally
starts an httpd container with COOP/COEP enabled.

Required artifacts in --build-dir:
  qemu-system-TARGET.js
  qemu-system-TARGET.wasm
  qemu-system-TARGET.data
  load.js
EOF
}

build_dir=
target=
htdocs=
module_file=
memory64_mode=auto
instantiate_num=
initial_memory=
env_values=()
http_files=()
port=
container=

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir) build_dir=$2; shift 2 ;;
        --target) target=$2; shift 2 ;;
        --htdocs) htdocs=$2; shift 2 ;;
        --module) module_file=$2; shift 2 ;;
        --memory64-mode) memory64_mode=$2; shift 2 ;;
        --instantiate-num) instantiate_num=$2; shift 2 ;;
        --initial-memory) initial_memory=$2; shift 2 ;;
        --env) env_values+=("$2"); shift 2 ;;
        --http-file) http_files+=("$2"); shift 2 ;;
        --port) port=$2; shift 2 ;;
        --container) container=$2; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$build_dir" ] || [ -z "$target" ] || [ -z "$htdocs" ] || [ -z "$module_file" ]; then
    usage >&2
    exit 2
fi

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
artifact_base="qemu-system-${target}"

for file in "${artifact_base}.js" "${artifact_base}.wasm" "${artifact_base}.data" load.js; do
    if [ ! -f "${build_dir}/${file}" ]; then
        echo "missing ${build_dir}/${file}" >&2
        exit 1
    fi
done
if [ ! -f "$module_file" ]; then
    echo "missing module file: $module_file" >&2
    exit 1
fi

mkdir -p "$htdocs"
cp "${build_dir}/${artifact_base}.js" "${htdocs}/out.js"
cp "${build_dir}/${artifact_base}.wasm" "${htdocs}/${artifact_base}.wasm"
cp "${build_dir}/${artifact_base}.data" "${htdocs}/${artifact_base}.data"
cp "${build_dir}/load.js" "${htdocs}/load.js"
cp "$module_file" "${htdocs}/module.js"
cp "${script_dir}/index.html" "${htdocs}/index.html"
cp "${script_dir}/httpd-headers.conf" "$(dirname "$htdocs")/httpd-headers.conf"
for spec in "${http_files[@]}"; do
    src=${spec%%:*}
    name=${spec#*:}
    if [ "$src" = "$name" ]; then
        name=$(basename -- "$src")
    fi
    if [ ! -f "$src" ]; then
        echo "missing http file: $src" >&2
        exit 1
    fi
    mkdir -p "${htdocs}/$(dirname -- "$name")"
    cp "$src" "${htdocs}/${name}"
done

env_text=$(IFS=';'; echo "${env_values[*]}")
python3 - "$htdocs/index.html" "$memory64_mode" "$instantiate_num" "$initial_memory" "$env_text" <<'PY'
from pathlib import Path
import sys
from html import escape

path = Path(sys.argv[1])
mode = sys.argv[2]
instantiate_num = sys.argv[3]
initial_memory = sys.argv[4]
env_text = sys.argv[5]
text = path.read_text()
text = text.replace('data-memory64-mode="auto"', f'data-memory64-mode="{mode}"')
text = text.replace('data-instantiate-num=""',
                    f'data-instantiate-num="{instantiate_num}"')
text = text.replace('data-initial-memory=""',
                    f'data-initial-memory="{initial_memory}"')
text = text.replace('data-env=""', f'data-env="{escape(env_text, quote=True)}"')
path.write_text(text)
PY

python3 - "$htdocs/out.js" <<'PY'
from pathlib import Path
import re
import sys

path = Path(sys.argv[1])
text = path.read_text()
env_init = '  var ENV = {\n  };\n'
worker_load = "        workerID = msgData.workerID;\n"
worker_env = "          'workerID': worker.workerID,\n"
missing = [name for name, needle in (
    ("ENV initializer", env_init),
    ("pthread load handler", worker_load),
    ("pthread load message", worker_env),
) if needle not in text]
if missing:
    raise SystemExit("out.js patch point not found: " + ", ".join(missing))
text = text.replace(
    env_init,
    "  var ENV = Object.assign({},\n"
    "    Object.prototype.hasOwnProperty.call(Module, 'ENV') ? Module['ENV'] : {});\n",
    1,
)
text = text.replace(
    worker_load,
    "        workerID = msgData.workerID;\n"
    "        if (msgData.ENV) {\n"
    "          ENV = Object.assign({}, msgData.ENV);\n"
    "          Module['ENV'] = ENV;\n"
    "        }\n",
    1,
)
text = text.replace(
    worker_env,
    "          'workerID': worker.workerID,\n"
    "          ENV,\n",
    1,
)

dyn_call_helper_anchor = (
    "function createExportWrapper(name, nargs) {\n"
    "  return (...args) => {\n"
    "    assert(runtimeInitialized, `native function \\`${name}\\` called before runtime initialization`);\n"
    "    var f = wasmExports[name];\n"
    "    assert(f, `exported native function \\`${name}\\` not found`);\n"
    "    // Only assert for too many arguments. Too few can be valid since the missing arguments will be zero filled.\n"
    "    assert(args.length <= nargs, `native function \\`${name}\\` called with ${args.length} args but expects ${nargs}`);\n"
    "    return f(...args);\n"
    "  };\n"
    "}\n"
)
dyn_call_helper = (
    dyn_call_helper_anchor +
    "\n"
    "function createDynCallBigIntExportWrapper(sig, nargs) {\n"
    "  var name = `dynCall_${sig}`;\n"
    "  return (...args) => {\n"
    "    assert(runtimeInitialized, `native function \\`${name}\\` called before runtime initialization`);\n"
    "    var f = wasmExports[name];\n"
    "    assert(f, `exported native function \\`${name}\\` not found`);\n"
    "    assert(args.length <= nargs, `native function \\`${name}\\` called with ${args.length} args but expects ${nargs}`);\n"
    "    return f(...args.map((arg, idx) => {\n"
    "      if (idx === 0 || sig[idx] === 'j') return BigInt(arg);\n"
    "      return arg;\n"
    "    }));\n"
    "  };\n"
    "}\n"
)
if dyn_call_helper_anchor in text and "createDynCallBigIntExportWrapper" not in text:
    text = text.replace(dyn_call_helper_anchor, dyn_call_helper, 1)

dyn_assign_re = re.compile(
    r"dynCalls\['([A-Za-z0-9]+)'\] = dynCall_\1 = "
    r"createExportWrapper\('dynCall_\1', ([0-9]+)\);"
)
text, dyn_assign_replacements = dyn_assign_re.subn(
    lambda m: (
        f"dynCalls['{m.group(1)}'] = dynCall_{m.group(1)} = "
        f"createDynCallBigIntExportWrapper('{m.group(1)}', {m.group(2)});"
    ),
    text,
)
dyn_module_assign_re = re.compile(
    r"var dynCall_([A-Za-z0-9]+) = Module\['dynCall_\1'\] = "
    r"createExportWrapper\('dynCall_\1', ([0-9]+)\);"
)
text, dyn_module_assign_replacements = dyn_module_assign_re.subn(
    lambda m: (
        f"var dynCall_{m.group(1)} = Module['dynCall_{m.group(1)}'] = "
        f"createDynCallBigIntExportWrapper('{m.group(1)}', {m.group(2)});"
    ),
    text,
)
dyn_local_assign_re = re.compile(
    r"dynCall_([A-Za-z0-9]+) = dynCalls\['\1'\] = "
    r"createExportWrapper\('dynCall_\1', ([0-9]+)\);"
)
text, dyn_local_assign_replacements = dyn_local_assign_re.subn(
    lambda m: (
        f"dynCall_{m.group(1)} = dynCalls['{m.group(1)}'] = "
        f"createDynCallBigIntExportWrapper('{m.group(1)}', {m.group(2)});"
    ),
    text,
)
if dyn_assign_replacements + dyn_module_assign_replacements + dyn_local_assign_replacements == 0:
    raise SystemExit("out.js dynCall assignment patch point not found")

invoke_dyn_re = re.compile(
    r"Module\[\"dynCall_([A-Za-z0-9]+)\"\]\(Number\(index\)([^)]*)\)"
)
text, invoke_dyn_replacements = invoke_dyn_re.subn(
    lambda m: (
        f"dynCalls['{m.group(1)}'](index{m.group(2)})"
        if dyn_assign_replacements or dyn_local_assign_replacements
        else f"Module['dynCall_{m.group(1)}'](index{m.group(2)})"
    ),
    text,
)

helper_anchor = "  wasmExports['free'] = makeWrapper__p(wasmExports['free']);\n"
helper = (
    "  var makeDynCallBigIntWrapper = (sig, f) => (...args) => f(...args.map((arg, idx) => {\n"
    "    if (idx === 0 || sig[idx] === 'j') return BigInt(arg);\n"
    "    return arg;\n"
    "  }));\n"
)
if helper_anchor in text and "makeDynCallBigIntWrapper" not in text:
    text = text.replace(helper_anchor, helper + helper_anchor, 1)

dyn_re = re.compile(
    r"wasmExports\['dynCall_([A-Za-z0-9]+)'\] = "
    r"makeWrapper__p_*\(wasmExports\['dynCall_\1'\]\);"
)
text, dyn_replacements = dyn_re.subn(
    lambda m: (
        f"wasmExports['dynCall_{m.group(1)}'] = "
        f"makeDynCallBigIntWrapper('{m.group(1)}', "
        f"wasmExports['dynCall_{m.group(1)}']);"
    ),
    text,
)

lazy_guard = (
    "          if (!ENVIRONMENT_IS_WORKER) throw 'Cannot do synchronous binary XHRs outside webworkers in modern browsers. Use --embed-file or --preload-file in emcc';\n"
)
if lazy_guard in text:
    text = text.replace(
        lazy_guard,
        "          if (!ENVIRONMENT_IS_WORKER) {\n"
        "            err('warning: using synchronous lazy file XHR on main browser thread');\n"
        "          }\n",
        1,
    )
lazy_response_type = "              xhr.responseType = 'arraybuffer';\n"
if lazy_response_type in text:
    text = text.replace(
        lazy_response_type,
        "              if (ENVIRONMENT_IS_WORKER) {\n"
        "                xhr.responseType = 'arraybuffer';\n"
        "              }\n",
        1,
    )
lazy_response_read = (
    "              if (xhr.response !== undefined) {\n"
    "                return new Uint8Array(/** @type{Array<number>} */(xhr.response || []));\n"
    "              }\n"
    "              return intArrayFromString(xhr.responseText || '', true);\n"
)
if lazy_response_read in text:
    text = text.replace(
        lazy_response_read,
        "              if (xhr.response instanceof ArrayBuffer) {\n"
        "                return new Uint8Array(xhr.response);\n"
        "              }\n"
        "              var text = xhr.responseText || '';\n"
        "              var bytes = new Uint8Array(text.length);\n"
        "              for (var i = 0; i < text.length; i++) {\n"
        "                bytes[i] = text.charCodeAt(i) & 0xff;\n"
        "              }\n"
        "              return bytes;\n",
        1,
    )

lazy_range_status = (
    "              xhr.send(null);\n"
    "              if (!(xhr.status >= 200 && xhr.status < 300 || xhr.status === 304)) throw new Error(\"Couldn't load \" + url + \". Status: \" + xhr.status);\n"
)
if lazy_range_status in text and "sync range ignored" not in text:
    text = text.replace(
        lazy_range_status,
        "              xhr.send(null);\n"
        "              if (!(xhr.status >= 200 && xhr.status < 300 || xhr.status === 304)) throw new Error(\"Couldn't load \" + url + \". Status: \" + xhr.status);\n"
        "              if (datalength !== chunkSize && xhr.status !== 206) throw new Error('sync range ignored: ' + xhr.status);\n",
        1,
    )

lazy_chunk_size = "            var chunkSize = 1024*1024; // Chunk size in bytes\n"
if lazy_chunk_size not in text:
    raise SystemExit("out.js lazy file chunk size patch point not found")
text = text.replace(
    lazy_chunk_size,
    "            var chunkSize = Math.max(1, Number(Module['lazyFileChunkSize']) || 1024*1024); // Chunk size in bytes\n",
    1,
)

lazy_stats_anchor = "            var lazyArray = this;\n"
if lazy_stats_anchor in text and "__qemuWasm64LazyFetchStats" not in text:
    text = text.replace(
        lazy_stats_anchor,
        "            var lazyArray = this;\n"
        "            var lazyStatsRoot = Module['lazyFileStats'];\n"
        "            if (!lazyStatsRoot) {\n"
        "              lazyStatsRoot = Module['lazyFileStats'] = {\n"
        "                files: {},\n"
        "                totalSyncRequests: 0,\n"
        "                totalSyncBytes: 0,\n"
        "                totalPrefetchRequests: 0,\n"
        "                totalPrefetchBytes: 0,\n"
        "                totalWarmRequests: 0,\n"
        "                totalWarmBytes: 0,\n"
        "              };\n"
        "              if (typeof globalThis != 'undefined') {\n"
        "                globalThis.__qemuWasm64LazyFetchStats = lazyStatsRoot;\n"
        "              }\n"
        "            }\n"
        "            var lazyStatsKey = url;\n"
        "            var lazyStats = lazyStatsRoot.files[lazyStatsKey];\n"
        "            if (!lazyStats) {\n"
        "              lazyStats = lazyStatsRoot.files[lazyStatsKey] = {\n"
        "                url: url,\n"
        "                length: datalength,\n"
        "                chunkSize: chunkSize,\n"
        "                syncRequests: 0,\n"
        "                syncBytes: 0,\n"
        "                syncReadAheadChunks: 0,\n"
        "                prefetchRequests: 0,\n"
        "                prefetchBytes: 0,\n"
        "                prefetchHits: 0,\n"
        "                warmRequests: 0,\n"
        "                warmBytes: 0,\n"
        "                warmHits: 0,\n"
        "                warmedChunks: 0,\n"
        "                skippedWarmChunks: 0,\n"
        "                inflightWarmRequests: 0,\n"
        "                cacheHits: 0,\n"
        "                misses: 0,\n"
        "                loadedChunks: 0,\n"
        "                prefetchedChunks: 0,\n"
        "                inflightPrefetches: 0,\n"
        "                sequentialMisses: 0,\n"
        "                recentRanges: [],\n"
        "                errors: [],\n"
        "              };\n"
        "            } else {\n"
        "              lazyStats.length = datalength;\n"
        "              lazyStats.chunkSize = chunkSize;\n"
        "            }\n"
        "            lazyArray._qemuWasm64Stats = lazyStats;\n"
        "            lazyArray._qemuWasm64Prefetched = lazyArray._qemuWasm64Prefetched || [];\n"
        "            lazyArray._qemuWasm64Warmed = lazyArray._qemuWasm64Warmed || [];\n"
        "            lazyArray._qemuWasm64Prefetching = lazyArray._qemuWasm64Prefetching || [];\n"
        "            lazyArray._qemuWasm64Warming = lazyArray._qemuWasm64Warming || [];\n"
        "            lazyArray._qemuWasm64LastMissChunk = -2;\n"
        "            lazyArray._qemuWasm64SequentialMisses = 0;\n"
        "            var lazyTotalChunks = Math.max(0, Math.ceil(datalength / chunkSize));\n"
        "            var lazyReadAheadMax = Math.max(0, Number(Module['lazyFileReadAheadChunks']) || 0);\n"
        "            var lazyPrefetchChunks = Math.max(0, Number(Module['lazyFilePrefetchChunks']) || 0);\n"
        "            var lazyPrefetchMaxInflight = Math.max(0, Number(Module['lazyFilePrefetchMaxInflight']) || 0);\n"
        "            var recordLazyRange = (kind, firstChunk, lastChunk, from, to, bytes) => {\n"
        "              var row = { kind, firstChunk, lastChunk, from, to, bytes, at: Date.now() };\n"
        "              lazyStats.recentRanges.push(row);\n"
        "              if (lazyStats.recentRanges.length > 64) {\n"
        "                lazyStats.recentRanges.shift();\n"
        "              }\n"
        "            };\n"
        "            var storeLazyRange = (firstChunk, bytes) => {\n"
        "              var stored = 0;\n"
        "              for (var chunk = firstChunk; bytes && bytes.length > stored && chunk < lazyTotalChunks; chunk++) {\n"
        "                var take = Math.min(chunkSize, bytes.length - stored);\n"
        "                if (typeof lazyArray.chunks[chunk] == 'undefined') {\n"
        "                  lazyArray.chunks[chunk] = bytes.slice(stored, stored + take);\n"
        "                  lazyStats.loadedChunks++;\n"
        "                }\n"
        "                stored += take;\n"
        "              }\n"
        "            };\n"
        "            var scheduleLazyPrefetch = (startChunk, count) => {\n"
        "              if (!count || typeof fetch == 'undefined' || datalength === chunkSize || lazyPrefetchMaxInflight <= 0) return;\n"
        "              if (lazyStats.inflightPrefetches >= lazyPrefetchMaxInflight) return;\n"
        "              var firstChunk = Math.max(0, startChunk);\n"
        "              while (firstChunk < lazyTotalChunks &&\n"
        "                     (typeof lazyArray.chunks[firstChunk] != 'undefined' ||\n"
        "                      lazyArray._qemuWasm64Prefetching[firstChunk])) {\n"
        "                firstChunk++;\n"
        "              }\n"
        "              if (firstChunk >= lazyTotalChunks) return;\n"
        "              var lastChunk = Math.min(lazyTotalChunks - 1, firstChunk + count - 1);\n"
        "              while (lastChunk > firstChunk &&\n"
        "                     (typeof lazyArray.chunks[lastChunk] != 'undefined' ||\n"
        "                      lazyArray._qemuWasm64Prefetching[lastChunk])) {\n"
        "                lastChunk--;\n"
        "              }\n"
        "              for (var chunk = firstChunk; chunk <= lastChunk; chunk++) {\n"
        "                lazyArray._qemuWasm64Prefetching[chunk] = true;\n"
        "              }\n"
        "              var from = firstChunk * chunkSize;\n"
        "              var to = Math.min((lastChunk + 1) * chunkSize - 1, datalength - 1);\n"
        "              lazyStats.inflightPrefetches++;\n"
        "              lazyStats.prefetchRequests++;\n"
        "              lazyStatsRoot.totalPrefetchRequests++;\n"
        "              fetch(url, { headers: { Range: 'bytes=' + from + '-' + to }, cache: 'force-cache' })\n"
        "                .then((response) => {\n"
        "                  if (!response.ok) throw new Error('prefetch failed: ' + response.status);\n"
        "                  if (response.status !== 206) throw new Error('prefetch range ignored: ' + response.status);\n"
        "                  return response.arrayBuffer();\n"
        "                })\n"
        "                .then((buffer) => {\n"
        "                  var bytes = new Uint8Array(buffer);\n"
        "                  lazyStats.prefetchBytes += bytes.length;\n"
        "                  lazyStatsRoot.totalPrefetchBytes += bytes.length;\n"
        "                  recordLazyRange('prefetch', firstChunk, lastChunk, from, to, bytes.length);\n"
        "                  var stored = 0;\n"
        "                  for (var chunk = firstChunk; chunk <= lastChunk && stored < bytes.length; chunk++) {\n"
        "                    var take = Math.min(chunkSize, bytes.length - stored);\n"
        "                    if (typeof lazyArray.chunks[chunk] == 'undefined') {\n"
        "                      lazyArray.chunks[chunk] = bytes.slice(stored, stored + take);\n"
        "                      lazyArray._qemuWasm64Prefetched[chunk] = true;\n"
        "                      lazyStats.loadedChunks++;\n"
        "                      lazyStats.prefetchedChunks++;\n"
        "                    }\n"
        "                    stored += take;\n"
        "                  }\n"
        "                })\n"
        "                .catch((err) => lazyStats.errors.push(String(err)))\n"
        "                .finally(() => {\n"
        "                  for (var chunk = firstChunk; chunk <= lastChunk; chunk++) {\n"
        "                    lazyArray._qemuWasm64Prefetching[chunk] = false;\n"
        "                  }\n"
        "                  lazyStats.inflightPrefetches = Math.max(0, lazyStats.inflightPrefetches - 1);\n"
        "                });\n"
        "            };\n"
        "            var normalizeWarmChunks = (chunks) => {\n"
        "              var seen = {};\n"
        "              var out = [];\n"
        "              for (var i = 0; chunks && i < chunks.length; i++) {\n"
        "                var chunk = Math.floor(Number(chunks[i]));\n"
        "                if (!Number.isFinite(chunk) || chunk < 0 || chunk >= lazyTotalChunks || seen[chunk]) continue;\n"
        "                seen[chunk] = true;\n"
        "                out.push(chunk);\n"
        "              }\n"
        "              return out;\n"
        "            };\n"
        "            var warmLazyChunks = async (chunks) => {\n"
        "              if (typeof fetch == 'undefined' || datalength === chunkSize) {\n"
        "                return { requested: 0, fetched: 0, skipped: 0, bytes: 0, errors: ['fetch unavailable'] };\n"
        "              }\n"
        "              var requested = normalizeWarmChunks(chunks);\n"
        "              var result = { requested: requested.length, fetched: 0, skipped: 0, bytes: 0, errors: [] };\n"
        "              for (var i = 0; i < requested.length; i++) {\n"
        "                var firstChunk = requested[i];\n"
        "                if (typeof lazyArray.chunks[firstChunk] != 'undefined' || lazyArray._qemuWasm64Warming[firstChunk]) {\n"
        "                  result.skipped++;\n"
        "                  lazyStats.skippedWarmChunks++;\n"
        "                  continue;\n"
        "                }\n"
        "                var lastChunk = firstChunk;\n"
        "                while (i + 1 < requested.length && requested[i + 1] === lastChunk + 1 &&\n"
        "                       typeof lazyArray.chunks[requested[i + 1]] == 'undefined' &&\n"
        "                       !lazyArray._qemuWasm64Warming[requested[i + 1]]) {\n"
        "                  lastChunk = requested[++i];\n"
        "                }\n"
        "                for (var chunk = firstChunk; chunk <= lastChunk; chunk++) {\n"
        "                  lazyArray._qemuWasm64Warming[chunk] = true;\n"
        "                }\n"
        "                var from = firstChunk * chunkSize;\n"
        "                var to = Math.min((lastChunk + 1) * chunkSize - 1, datalength - 1);\n"
        "                lazyStats.inflightWarmRequests++;\n"
        "                lazyStats.warmRequests++;\n"
        "                lazyStatsRoot.totalWarmRequests++;\n"
        "                try {\n"
        "                  var response = await fetch(url, { headers: { Range: 'bytes=' + from + '-' + to }, cache: 'force-cache' });\n"
        "                  if (!response.ok) throw new Error('warm failed: ' + response.status);\n"
        "                  if (response.status !== 206) throw new Error('warm range ignored: ' + response.status);\n"
        "                  var bytes = new Uint8Array(await response.arrayBuffer());\n"
        "                  result.bytes += bytes.length;\n"
        "                  lazyStats.warmBytes += bytes.length;\n"
        "                  lazyStatsRoot.totalWarmBytes += bytes.length;\n"
        "                  recordLazyRange('warm', firstChunk, lastChunk, from, to, bytes.length);\n"
        "                  var stored = 0;\n"
        "                  for (var chunk = firstChunk; chunk <= lastChunk && stored < bytes.length; chunk++) {\n"
        "                    var take = Math.min(chunkSize, bytes.length - stored);\n"
        "                    if (typeof lazyArray.chunks[chunk] == 'undefined') {\n"
        "                      lazyArray.chunks[chunk] = bytes.slice(stored, stored + take);\n"
        "                      lazyArray._qemuWasm64Warmed[chunk] = true;\n"
        "                      lazyStats.loadedChunks++;\n"
        "                      lazyStats.warmedChunks++;\n"
        "                      result.fetched++;\n"
        "                    } else {\n"
        "                      result.skipped++;\n"
        "                      lazyStats.skippedWarmChunks++;\n"
        "                    }\n"
        "                    stored += take;\n"
        "                  }\n"
        "                } catch (err) {\n"
        "                  var message = String(err);\n"
        "                  result.errors.push(message);\n"
        "                  lazyStats.errors.push(message);\n"
        "                } finally {\n"
        "                  for (var chunk = firstChunk; chunk <= lastChunk; chunk++) {\n"
        "                    lazyArray._qemuWasm64Warming[chunk] = false;\n"
        "                  }\n"
        "                  lazyStats.inflightWarmRequests = Math.max(0, lazyStats.inflightWarmRequests - 1);\n"
        "                }\n"
        "              }\n"
        "              return result;\n"
        "            };\n"
        "            Module['lazyFileHandles'] = Module['lazyFileHandles'] || {};\n"
        "            var lazyHandle = { url: url, length: datalength, chunkSize: chunkSize, chunks: lazyArray.chunks, stats: lazyStats, warmChunks: warmLazyChunks };\n"
        "            Module['lazyFileHandles'][url] = lazyHandle;\n"
        "            if (typeof globalThis != 'undefined') {\n"
        "              globalThis.__qemuWasm64LazyFileHandles = Module['lazyFileHandles'];\n"
        "              globalThis.__qemuWasm64WarmLazyChunks = async (spec) => {\n"
        "                spec = spec || {};\n"
        "                var handles = Module['lazyFileHandles'] || {};\n"
        "                var handle = spec.url ? handles[spec.url] : null;\n"
        "                if (!handle) {\n"
        "                  var keys = Object.keys(handles);\n"
        "                  handle = keys.length ? handles[keys[0]] : null;\n"
        "                }\n"
        "                if (!handle) throw new Error('no lazy file handles');\n"
        "                var chunks = spec.chunks || [];\n"
        "                if ((!chunks || !chunks.length) && spec.ranges) {\n"
        "                  chunks = [];\n"
        "                  for (var i = 0; i < spec.ranges.length; i++) {\n"
        "                    var range = spec.ranges[i];\n"
        "                    var from = Number(Array.isArray(range) ? range[0] : range.from);\n"
        "                    var to = Number(Array.isArray(range) ? range[1] : range.to);\n"
        "                    if (!Number.isFinite(to)) to = from;\n"
        "                    var first = Math.floor(from / handle.chunkSize);\n"
        "                    var last = Math.floor(to / handle.chunkSize);\n"
        "                    for (var chunk = first; chunk <= last; chunk++) chunks.push(chunk);\n"
        "                  }\n"
        "                }\n"
        "                return handle.warmChunks(chunks);\n"
        "              };\n"
        "            }\n",
        1,
    )

lazy_getter_block = (
    "            lazyArray.setDataGetter((chunkNum) => {\n"
    "              var start = chunkNum * chunkSize;\n"
    "              var end = (chunkNum+1) * chunkSize - 1; // including this byte\n"
    "              end = Math.min(end, datalength-1); // if datalength-1 is selected, this is the last block\n"
    "              if (typeof lazyArray.chunks[chunkNum] == 'undefined') {\n"
    "                lazyArray.chunks[chunkNum] = doXHR(start, end);\n"
    "              }\n"
    "              if (typeof lazyArray.chunks[chunkNum] == 'undefined') throw new Error('doXHR failed!');\n"
    "              return lazyArray.chunks[chunkNum];\n"
    "            });\n"
)
if lazy_getter_block in text:
    text = text.replace(
        lazy_getter_block,
        "            lazyArray.setDataGetter((chunkNum) => {\n"
        "              if (typeof lazyArray.chunks[chunkNum] != 'undefined') {\n"
        "                if (lazyArray._qemuWasm64Warmed[chunkNum]) {\n"
        "                  lazyStats.warmHits++;\n"
        "                  lazyArray._qemuWasm64Warmed[chunkNum] = false;\n"
        "                } else if (lazyArray._qemuWasm64Prefetched[chunkNum]) {\n"
        "                  lazyStats.prefetchHits++;\n"
        "                  lazyArray._qemuWasm64Prefetched[chunkNum] = false;\n"
        "                } else {\n"
        "                  lazyStats.cacheHits++;\n"
        "                }\n"
        "                return lazyArray.chunks[chunkNum];\n"
        "              }\n"
        "              var sequential = chunkNum === lazyArray._qemuWasm64LastMissChunk + 1;\n"
        "              lazyArray._qemuWasm64SequentialMisses = sequential ?\n"
        "                lazyArray._qemuWasm64SequentialMisses + 1 : 0;\n"
        "              lazyArray._qemuWasm64LastMissChunk = chunkNum;\n"
        "              lazyStats.sequentialMisses = lazyArray._qemuWasm64SequentialMisses;\n"
        "              lazyStats.misses++;\n"
        "              var readAhead = Math.min(lazyReadAheadMax,\n"
        "                                       lazyArray._qemuWasm64SequentialMisses);\n"
        "              var firstChunk = chunkNum;\n"
        "              var lastChunk = Math.min(lazyTotalChunks - 1, chunkNum + readAhead);\n"
        "              var start = firstChunk * chunkSize;\n"
        "              var end = (lastChunk + 1) * chunkSize - 1; // including this byte\n"
        "              end = Math.min(end, datalength-1);\n"
        "              var bytes = doXHR(start, end);\n"
        "              lazyStats.syncRequests++;\n"
        "              lazyStats.syncBytes += bytes.length;\n"
        "              lazyStats.syncReadAheadChunks += Math.max(0, lastChunk - firstChunk);\n"
        "              lazyStatsRoot.totalSyncRequests++;\n"
        "              lazyStatsRoot.totalSyncBytes += bytes.length;\n"
        "              recordLazyRange('sync', firstChunk, lastChunk, start, end, bytes.length);\n"
        "              storeLazyRange(firstChunk, bytes);\n"
        "              if (typeof lazyArray.chunks[chunkNum] == 'undefined') throw new Error('doXHR failed!');\n"
        "              scheduleLazyPrefetch(lastChunk + 1, lazyPrefetchChunks);\n"
        "              return lazyArray.chunks[chunkNum];\n"
        "            });\n",
        1,
    )

lazy_array_chunk_field = (
    "          chunks = []; // Loaded chunks. Index is the chunk number\n"
)
if lazy_array_chunk_field in text and "setWritableChunk" not in text:
    text = text.replace(
        lazy_array_chunk_field,
        "          chunks = []; // Loaded chunks. Index is the chunk number\n"
        "          setWritableChunk(chunkNum) {\n"
        "            var chunk = this.chunks[chunkNum];\n"
        "            var chunkStart = chunkNum * this.chunkSize;\n"
        "            if (typeof chunk == 'undefined' && this.getter &&\n"
        "                chunkStart < (this._remoteLength || 0)) {\n"
        "              chunk = this.getter(chunkNum);\n"
        "            }\n"
        "            if (typeof chunk == 'undefined' || chunk.length < this.chunkSize) {\n"
        "              var old = chunk;\n"
        "              chunk = new Uint8Array(this.chunkSize);\n"
        "              if (old) {\n"
        "                chunk.set(old, 0);\n"
        "              }\n"
        "              this.chunks[chunkNum] = chunk;\n"
        "            }\n"
        "            return chunk;\n"
        "          }\n"
        "          set(src, position = 0) {\n"
        "            if (position < 0) throw new RangeError('negative lazy file write offset');\n"
        "            var copied = 0;\n"
        "            var end = position + src.length;\n"
        "            if (end > this.length) {\n"
        "              this._length = end;\n"
        "              this.lengthKnown = true;\n"
        "            }\n"
        "            while (copied < src.length) {\n"
        "              var absolute = position + copied;\n"
        "              var chunkNum = Math.floor(absolute / this.chunkSize);\n"
        "              var chunkOffset = absolute % this.chunkSize;\n"
        "              var chunk = this.setWritableChunk(chunkNum);\n"
        "              var take = Math.min(src.length - copied,\n"
        "                                  chunk.length - chunkOffset);\n"
        "              chunk.set(src.subarray(copied, copied + take), chunkOffset);\n"
        "              if (this._qemuWasm64OverlayId &&\n"
        "                  Module['lazyFilePersistChunk']) {\n"
        "                Module['lazyFilePersistChunk'](\n"
        "                  this._qemuWasm64OverlayId, chunkNum, chunk,\n"
        "                  this.length);\n"
        "              }\n"
        "              copied += take;\n"
        "            }\n"
        "          }\n"
        "          subarray(start = 0, end = this.length) {\n"
        "            start = Math.max(0, start);\n"
        "            end = Math.min(this.length, end);\n"
        "            var out = new Uint8Array(Math.max(0, end - start));\n"
        "            var copied = 0;\n"
        "            while (copied < out.length) {\n"
        "              var absolute = start + copied;\n"
        "              var chunkNum = Math.floor(absolute / this.chunkSize);\n"
        "              var chunkOffset = absolute % this.chunkSize;\n"
        "              var chunk = this.chunks[chunkNum];\n"
        "              if (typeof chunk == 'undefined' && this.getter &&\n"
        "                  absolute < (this._remoteLength || 0)) {\n"
        "                chunk = this.getter(chunkNum);\n"
        "              }\n"
        "              var take = Math.min(out.length - copied,\n"
        "                                  this.chunkSize - chunkOffset);\n"
        "              if (chunk) {\n"
        "                out.set(chunk.subarray(chunkOffset, chunkOffset + take), copied);\n"
        "              }\n"
        "              copied += take;\n"
        "            }\n"
        "            return out;\n"
        "          }\n",
        1,
    )

lazy_array_length_set = "            this._length = datalength;\n"
if lazy_array_length_set in text and "this._remoteLength = datalength;" not in text:
    text = text.replace(
        lazy_array_length_set,
        "            this._length = datalength;\n"
        "            this._remoteLength = datalength;\n",
        1,
    )

lazy_used_bytes_getter = (
    "          usedBytes: {\n"
    "            get: function() { return this.contents.length; }\n"
    "          }\n"
)
if lazy_used_bytes_getter in text:
    text = text.replace(
        lazy_used_bytes_getter,
        "          usedBytes: {\n"
        "            get: function() { return this.contents.length; },\n"
        "            set: function(value) {\n"
        "              if (this.contents && this.contents.lengthKnown) {\n"
        "                this.contents._length = value;\n"
        "              }\n"
        "            }\n"
        "          }\n",
        1,
    )

lazy_write_chunks = (
    "        function writeChunks(stream, buffer, offset, length, position) {\n"
    "          var contents = stream.node.contents;\n"
    "          if (position >= contents.length)\n"
    "            return 0;\n"
    "          var size = Math.min(contents.length - position, length);\n"
    "          assert(size >= 0);\n"
    "          if (contents.slice) { // normal array\n"
    "            for (var i = 0; i < size; i++) {\n"
    "              buffer[offset + i] = contents[position + i];\n"
    "            }\n"
    "          } else {\n"
    "            for (var i = 0; i < size; i++) { // LazyUint8Array from sync binary XHR\n"
    "              buffer[offset + i] = contents.get(position + i);\n"
    "            }\n"
    "          }\n"
    "          return size;\n"
    "        }\n"
)
if lazy_write_chunks in text:
    text = text.replace(
        lazy_write_chunks,
        "        function writeChunks(stream, buffer, offset, length, position) {\n"
        "          var contents = stream.node.contents;\n"
        "          if (position >= contents.length)\n"
        "            return 0;\n"
        "          var size = Math.min(contents.length - position, length);\n"
        "          assert(size >= 0);\n"
        "          if (!contents.getter || !contents.chunkSize || !buffer.set) {\n"
        "            for (var i = 0; i < size; i++) {\n"
        "              buffer[offset + i] = contents[position + i];\n"
        "            }\n"
        "            return size;\n"
        "          }\n"
        "          var copied = 0;\n"
        "          while (copied < size) {\n"
        "            var absolute = position + copied;\n"
        "            var chunkNum = Math.floor(absolute / contents.chunkSize);\n"
        "            var chunkOffset = absolute % contents.chunkSize;\n"
        "            var chunk = contents.getter(chunkNum);\n"
        "            var take = Math.min(size - copied, chunk.length - chunkOffset);\n"
        "            buffer.set(chunk.subarray(chunkOffset, chunkOffset + take), offset + copied);\n"
        "            copied += take;\n"
        "          }\n"
        "          return size;\n"
        "        }\n",
        1,
    )

lazy_read_block = (
    "        // use a custom read function\n"
    "        stream_ops.read = (stream, buffer, offset, length, position) => {\n"
    "          FS.forceLoadFile(node);\n"
    "          return writeChunks(stream, buffer, offset, length, position)\n"
    "        };\n"
    "        // use a custom mmap function\n"
)
if lazy_read_block in text and "keep writes sparse" not in text:
    text = text.replace(
        lazy_read_block,
        "        // use a custom read function\n"
        "        stream_ops.read = (stream, buffer, offset, length, position) => {\n"
        "          FS.forceLoadFile(node);\n"
        "          return writeChunks(stream, buffer, offset, length, position)\n"
        "        };\n"
        "        // keep writes sparse instead of expanding a multi-GB lazy file\n"
        "        stream_ops.write = (stream, buffer, offset, length, position) => {\n"
        "          FS.forceLoadFile(node);\n"
        "          if (!length) return 0;\n"
        "          var contents = stream.node.contents;\n"
        "          if (position === undefined) {\n"
        "            position = stream.position;\n"
        "          }\n"
        "          if (contents && contents.set && buffer.subarray) {\n"
        "            contents.set(buffer.subarray(offset, offset + length), position);\n"
        "            stream.node.mtime = stream.node.ctime = Date.now();\n"
        "            return length;\n"
        "          }\n"
        "          return MEMFS.stream_ops.write(stream, buffer, offset, length,\n"
        "                                      position, false);\n"
        "        };\n"
        "        // use a custom mmap function\n",
        1,
    )

ffi_start = text.find("function unbox_small_structs")
ffi_end_marker = "\n\n// Imports from the Wasm binary."
if ffi_start >= 0:
    ffi_end = text.find(ffi_end_marker, ffi_start)
    if ffi_end < 0:
        raise SystemExit("out.js libffi patch end point not found")
    ffi_block = text[ffi_start:ffi_end]
    if "wasm64HeapIndex" not in ffi_block:
        ffi_block = (
            "function wasm64HeapIndex(ptr, shift) { return Math.floor(ptr / Math.pow(2, shift)); }\n"
            "function wasm64AlignDown(ptr, align) { return Math.floor(ptr / align) * align; }\n"
        ) + ffi_block

    ffi_block = re.sub(
        r"\(([A-Za-z_][A-Za-z0-9_]*) \+ ([0-9]+) >> ([123])\)",
        r"(wasm64HeapIndex(\1 + \2, \3))",
        ffi_block,
    )
    ffi_block = re.sub(
        r"\(([A-Za-z_][A-Za-z0-9_]*) >> ([123])\)",
        r"(wasm64HeapIndex(\1, \2))",
        ffi_block,
    )
    ffi_block = re.sub(
        r"\((cur_stack_ptr|cur_ptr) &= \(~\(\(([A-Za-z0-9_]+)\) - 1\)\)\)",
        r"(\1 = wasm64AlignDown(\1, \2))",
        ffi_block,
    )
    text = text[:ffi_start] + ffi_block + text[ffi_end:]
path.write_text(text)
PY
cp "${htdocs}/out.js" "${htdocs}/${artifact_base}.js"

echo "published ${artifact_base} to ${htdocs}"

if [ -n "$port" ]; then
    if [ -z "$container" ]; then
        container="qemu-wasm64-${target}-${port}-httpd"
    fi
    docker rm -f "$container" >/dev/null 2>&1 || true
    docker run -d --name "$container" \
        -p "127.0.0.1:${port}:80" \
        -v "${htdocs}:/usr/local/apache2/htdocs:ro" \
        -v "$(dirname "$htdocs")/httpd-headers.conf:/usr/local/apache2/conf/extra/httpd-headers.conf:ro" \
        --entrypoint /bin/sh httpd \
        -c 'echo "Include conf/extra/httpd-headers.conf" >> /usr/local/apache2/conf/httpd.conf && httpd-foreground'
    echo "serving http://127.0.0.1:${port}/ via ${container}"
fi
