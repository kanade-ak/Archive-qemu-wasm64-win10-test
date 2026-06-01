#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-x86-flake-probe.sh [options]

Options:
  --artifact-root DIR       Artifact root. Default:
                            /home/kokoa/src/artifacts-x86-flake-probe-YYYYmmdd-HHMMSS
  --iterations N            Number of smoke iterations. Default: 20
  --pattern NAME            one of: alternating, memory64-1, memory64-2,
                            memory64-1-then-2, memory64-2-then-1.
                            Default: alternating
  --build-dir DIR           x86_64 browser pack/build directory. Default:
                            /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
  --module FILE             Module file. Default:
                            contrib/wasm64-browser/module-x86_64.js
  --browser NAME            chromium or firefox. Default: chromium
  --server MODE             auto, docker, or python. Default: auto
  --timeout-ms MS           Overall prompt wait per iteration. Default: 180000
  --prompt-timeout-ms MS    Prompt wait per iteration. Default: 90000
  --max-root-prompt-ms MS   Fail when prompt is later than this. Default: 30000
  --instantiate-num N       QEMU_WASM64_INSTANTIATE_NUM runtime override.
  --amplify                 Shortcut for --instantiate-num 2147483647.
  --op-stats-every N        Enable op stats every Nth iteration. Default: 0
  --keep-going              Continue after a failed iteration.
  --dry-run                 Print commands and write summary without executing.
  -h, --help                Show this help.

The probe wraps run-browser-smoke.sh, writes one artifact directory per
iteration, and generates aggregate TSV/JSON summaries plus extracted failure
signatures. It is intentionally x86_64-only so it can amplify the historical
sequential matrix flake without mixing other target state into the run.
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

artifact_root=
iterations=20
pattern=alternating
build_dir=/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-part4-pack
module_file="${repo_dir}/contrib/wasm64-browser/module-x86_64.js"
browser=chromium
server=auto
timeout_ms=180000
prompt_timeout_ms=90000
max_root_prompt_ms=30000
instantiate_num=
op_stats_every=0
keep_going=0
dry_run=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --artifact-root) artifact_root=$2; shift 2 ;;
        --iterations) iterations=$2; shift 2 ;;
        --pattern) pattern=$2; shift 2 ;;
        --build-dir) build_dir=$2; shift 2 ;;
        --module) module_file=$2; shift 2 ;;
        --browser) browser=$2; shift 2 ;;
        --server) server=$2; shift 2 ;;
        --timeout-ms) timeout_ms=$2; shift 2 ;;
        --prompt-timeout-ms) prompt_timeout_ms=$2; shift 2 ;;
        --max-root-prompt-ms) max_root_prompt_ms=$2; shift 2 ;;
        --instantiate-num) instantiate_num=$2; shift 2 ;;
        --amplify) instantiate_num=2147483647; shift ;;
        --op-stats-every) op_stats_every=$2; shift 2 ;;
        --keep-going) keep_going=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

case "$iterations" in
    ''|*[!0-9]*) echo "--iterations must be a positive integer" >&2; exit 2 ;;
esac
if [ "$iterations" -lt 1 ]; then
    echo "--iterations must be at least 1" >&2
    exit 2
fi
case "$op_stats_every" in
    ''|*[!0-9]*) echo "--op-stats-every must be a non-negative integer" >&2; exit 2 ;;
esac

case "$pattern" in
    alternating|memory64-1|memory64-2|memory64-1-then-2|memory64-2-then-1) ;;
    *) echo "unknown pattern: $pattern" >&2; usage >&2; exit 2 ;;
esac

if [ -z "$artifact_root" ]; then
    artifact_root="/home/kokoa/src/artifacts-x86-flake-probe-$(date +%Y%m%d-%H%M%S)"
fi

if [ ! -d "$build_dir" ]; then
    echo "missing build directory: $build_dir" >&2
    exit 1
fi
if [ ! -f "$module_file" ]; then
    echo "missing module file: $module_file" >&2
    exit 1
fi

memory64_for_iteration() {
    local iter=$1

    case "$pattern" in
        memory64-1) echo 1 ;;
        memory64-2) echo 2 ;;
        alternating|memory64-1-then-2)
            if [ $((iter % 2)) -eq 1 ]; then
                echo 1
            else
                echo 2
            fi
            ;;
        memory64-2-then-1)
            if [ $((iter % 2)) -eq 1 ]; then
                echo 2
            else
                echo 1
            fi
            ;;
    esac
}

write_pack_hashes() {
    local out=$1
    local artifact_base=qemu-system-x86_64
    {
        printf 'file\tsize\tsha256\n'
        for file in \
            "${artifact_base}.js" \
            "${artifact_base}.wasm" \
            "${artifact_base}.data" \
            load.js
        do
            local path="${build_dir}/${file}"
            if [ -f "$path" ]; then
                local size hash
                size=$(stat -c '%s' "$path")
                hash=$(sha256sum "$path" | awk '{print $1}')
                printf '%s\t%s\t%s\n' "$path" "$size" "$hash"
            else
                printf '%s\tMISSING\tMISSING\n' "$path"
            fi
        done
    } >"$out"
}

mkdir -p "$artifact_root"

summary_tsv="${artifact_root}/summary.tsv"
summary_json="${artifact_root}/summary.json"
failures_dir="${artifact_root}/failures"
mkdir -p "$failures_dir"

write_pack_hashes "${artifact_root}/pack-hashes.tsv"

{
    echo "date=$(date -Is)"
    echo "repo=$repo_dir"
    echo "pattern=$pattern"
    echo "iterations=$iterations"
    echo "build_dir=$build_dir"
    echo "module=$module_file"
    echo "browser=$browser"
    echo "server=$server"
    echo "timeout_ms=$timeout_ms"
    echo "prompt_timeout_ms=$prompt_timeout_ms"
    echo "max_root_prompt_ms=$max_root_prompt_ms"
    echo "instantiate_num=$instantiate_num"
    echo "op_stats_every=$op_stats_every"
    git -C "$repo_dir" log --oneline -1
} >"${artifact_root}/metadata.txt"

printf 'iteration\tentry\tmemory64_mode\tstatus\texit_code\troot_prompt\troot_prompt_ms\tfailure_reason\tsignatures\tartifact_dir\n' >"$summary_tsv"

failures=0

for iter in $(seq 1 "$iterations"); do
    memory64_mode=$(memory64_for_iteration "$iter")
    entry="x86_64-memory64-${memory64_mode}"
    artifact_dir="${artifact_root}/$(printf '%03d-%s' "$iter" "$entry")"
    mkdir -p "$artifact_dir"
    write_pack_hashes "${artifact_dir}/pack-hashes.tsv"

    {
        echo "iteration=$iter"
        echo "entry=$entry"
        echo "memory64_mode=$memory64_mode"
        echo "pattern=$pattern"
        echo "date=$(date -Is)"
        echo "build_dir=$build_dir"
        echo "module=$module_file"
        echo "instantiate_num=$instantiate_num"
        git -C "$repo_dir" log --oneline -1
    } >"${artifact_dir}/flake-probe-metadata.txt"

    cmd=(
        "${script_dir}/run-browser-smoke.sh"
        --build-dir "$build_dir"
        --target x86_64
        --module "$module_file"
        --memory64-mode "$memory64_mode"
        --env QEMU_WASM64_TB_OP_SELFTEST=1
        --browser "$browser"
        --server "$server"
        --timeout-ms "$timeout_ms"
        --prompt-timeout-ms "$prompt_timeout_ms"
        --max-root-prompt-ms "$max_root_prompt_ms"
        --artifact-dir "$artifact_dir"
    )
    if [ -n "$instantiate_num" ]; then
        cmd+=(--instantiate-num "$instantiate_num")
    fi
    if [ "$op_stats_every" -gt 0 ] && [ $((iter % op_stats_every)) -eq 0 ]; then
        cmd+=(--enable-op-stats)
    fi

    printf '[wasm64-x86-flake-probe] iteration=%s/%s entry=%s artifact_dir=%s\n' \
        "$iter" "$iterations" "$entry" "$artifact_dir"
    printf '[wasm64-x86-flake-probe] command='
    printf '%q ' "${cmd[@]}"
    printf '\n'

    rc=0
    if [ "$dry_run" -eq 0 ]; then
        set +e
        "${cmd[@]}"
        rc=$?
        set -e
    else
        {
            printf 'dry-run command='
            printf '%q ' "${cmd[@]}"
            printf '\n'
        } >"${artifact_dir}/dry-run.txt"
    fi

    row=$(
        python3 - "$artifact_dir" "$iter" "$entry" "$memory64_mode" "$rc" <<'PY'
import json
import re
import sys
from pathlib import Path

artifact_dir = Path(sys.argv[1])
iteration = sys.argv[2]
entry = sys.argv[3]
memory64_mode = sys.argv[4]
exit_code = int(sys.argv[5])

summary_path = artifact_dir / "summary.json"
terminal_path = artifact_dir / "terminal.txt"
console_path = artifact_dir / "console.txt"
smoke_log_path = artifact_dir / "smoke.log"

summary = {}
if summary_path.exists():
    try:
        summary = json.loads(summary_path.read_text(errors="replace"))
    except Exception as exc:
        summary = {"summaryParseError": str(exc)}

texts = []
for path in (terminal_path, console_path, smoke_log_path):
    if path.exists():
        texts.append(path.read_text(errors="replace"))
joined = "\n".join(texts)

patterns = [
    ("kernel-bug", r"\bkernel BUG\b|------------\[ cut here \]------------"),
    ("kernel-panic", r"\bKernel panic\b|not syncing:"),
    ("page-fault", r"\bpage fault\b|BUG: unable to handle page fault|Oops:"),
    ("copy-fpstate", r"copy_fpstate_to_sigframe"),
    ("rt-sigaction", r"rt_sigaction"),
    ("exit-to-user", r"exit_to_user_mode_prepare|arch_do_signal_or_restart"),
    ("wasm-linkerror", r"LinkError:"),
    ("wasm-runtimeerror", r"RuntimeError:"),
    ("browser-pageerror", r"pageerror:"),
    ("prompt-timeout", r"timeout|Timeout"),
]
signatures = [name for name, pat in patterns if re.search(pat, joined, re.I)]

root_prompt = summary.get("rootPrompt")
root_prompt_ms = summary.get("rootPromptMs")
max_root_prompt_ms = summary.get("maxRootPromptMs")
failed = exit_code != 0 or bool(signatures)
status = "FAIL" if failed else "PASS"
failure_reason = ""
if signatures:
    failure_reason = "signature"
elif exit_code != 0:
    if root_prompt is True and isinstance(root_prompt_ms, int) and \
       isinstance(max_root_prompt_ms, int) and \
       root_prompt_ms > max_root_prompt_ms:
        failure_reason = "prompt-budget"
    else:
        failure_reason = "runner-exit"

sig_text = ",".join(signatures)
(artifact_dir / "failure-signature.txt").write_text(
    "\n".join(signatures) + ("\n" if signatures else ""),
)

row = [
    iteration,
    entry,
    memory64_mode,
    status,
    str(exit_code),
    "" if root_prompt is None else str(root_prompt).lower(),
    "" if root_prompt_ms is None else str(root_prompt_ms),
    failure_reason,
    sig_text,
    str(artifact_dir),
]
print("\t".join(row))
PY
    )

    printf '%s\n' "$row" >>"$summary_tsv"
    status=$(printf '%s\n' "$row" | awk -F'\t' '{print $4}')
    if [ "$status" != PASS ]; then
        failures=$((failures + 1))
        cp "${artifact_dir}/flake-probe-metadata.txt" \
            "${failures_dir}/$(printf '%03d-%s-metadata.txt' "$iter" "$entry")"
        cp "${artifact_dir}/failure-signature.txt" \
            "${failures_dir}/$(printf '%03d-%s-signature.txt' "$iter" "$entry")"
        if [ "$keep_going" -eq 0 ]; then
            echo "[wasm64-x86-flake-probe] failed iteration=$iter entry=$entry" >&2
            break
        fi
    fi
done

python3 - "$artifact_root" "$summary_tsv" "$summary_json" "$failures" <<'PY'
import csv
import json
import sys
from pathlib import Path

artifact_root = Path(sys.argv[1])
summary_tsv = Path(sys.argv[2])
summary_json = Path(sys.argv[3])
failures = int(sys.argv[4])

with summary_tsv.open(newline="") as f:
    rows = list(csv.DictReader(f, delimiter="\t"))

def prompt_ms(row):
    value = row.get("root_prompt_ms") or ""
    try:
        return int(value)
    except ValueError:
        return None

prompt_values = [v for v in (prompt_ms(row) for row in rows) if v is not None]
by_memory64 = {}
signature_counts = {}
failure_reason_counts = {}
for row in rows:
    mode = row["memory64_mode"]
    bucket = by_memory64.setdefault(mode, {"total": 0, "passes": 0,
                                          "failures": 0, "rootPromptMs": []})
    bucket["total"] += 1
    if row["status"] == "PASS":
        bucket["passes"] += 1
    else:
        bucket["failures"] += 1
    ms = prompt_ms(row)
    if ms is not None:
        bucket["rootPromptMs"].append(ms)
    for sig in filter(None, (row.get("signatures") or "").split(",")):
        signature_counts[sig] = signature_counts.get(sig, 0) + 1
    reason = row.get("failure_reason") or ""
    if reason:
        failure_reason_counts[reason] = failure_reason_counts.get(reason, 0) + 1

def summarize_prompt(values):
    if not values:
        return None
    values = sorted(values)
    return {
        "count": len(values),
        "min": values[0],
        "max": values[-1],
        "avg": sum(values) / len(values),
    }

for bucket in by_memory64.values():
    bucket["rootPromptMsSummary"] = summarize_prompt(bucket.pop("rootPromptMs"))

result = {
    "artifactRoot": str(artifact_root),
    "total": len(rows),
    "failures": failures,
    "passes": sum(1 for row in rows if row["status"] == "PASS"),
    "rootPromptMsSummary": summarize_prompt(prompt_values),
    "byMemory64Mode": by_memory64,
    "signatureCounts": signature_counts,
    "failureReasonCounts": failure_reason_counts,
    "failureRows": [row for row in rows if row["status"] != "PASS"],
    "rows": rows,
}
summary_json.write_text(json.dumps(result, indent=2) + "\n")
print(f"[wasm64-x86-flake-probe] artifact_root={artifact_root}")
print(f"[wasm64-x86-flake-probe] summary_tsv={summary_tsv}")
print(f"[wasm64-x86-flake-probe] summary_json={summary_json}")
print(f"[wasm64-x86-flake-probe] failures={failures}")
PY

if [ "$failures" -ne 0 ]; then
    exit 1
fi
