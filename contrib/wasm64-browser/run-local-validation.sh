#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  run-local-validation.sh --patch-dir DIR [options]

Options:
  --base REV             Patch apply-check base. Default: aa15257
  --artifact-root DIR    Artifact root for smoke results.
  --smoke MODE           Smoke mode passed to run-smoke-matrix.sh:
                         required, short, stats, long, all, or none.
                         Default: required
  --browser NAME         chromium or firefox. Default: chromium
  --server MODE          auto, docker, or python. Default: auto
  --keep-going           Continue smoke matrix after failed entries
  --skip-apply-check     Do not run git am apply-check
  --skip-direct-op-check Do not run wasm64 direct-op backlog allowlist check
  --dry-run              Print smoke commands without executing browser smoke
EOF
}

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)

patch_dir=
base=aa15257
artifact_root=
smoke_mode=required
browser=chromium
server=auto
keep_going=0
skip_apply_check=0
skip_direct_op_check=0
dry_run=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --patch-dir) patch_dir=$2; shift 2 ;;
        --base) base=$2; shift 2 ;;
        --artifact-root) artifact_root=$2; shift 2 ;;
        --smoke) smoke_mode=$2; shift 2 ;;
        --browser) browser=$2; shift 2 ;;
        --server) server=$2; shift 2 ;;
        --keep-going) keep_going=1; shift ;;
        --skip-apply-check) skip_apply_check=1; shift ;;
        --skip-direct-op-check) skip_direct_op_check=1; shift ;;
        --dry-run) dry_run=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "$artifact_root" ]; then
    artifact_root="/home/kokoa/src/artifacts-part5-validation-$(date +%Y%m%d-%H%M%S)"
fi
mkdir -p "$artifact_root"

if [ "$skip_direct_op_check" -eq 0 ]; then
    echo "[wasm64-local-validation] direct-op-check"
    "${script_dir}/check-direct-op-backlog.sh" \
        >"${artifact_root}/direct-op-check.log" 2>&1
    cat "${artifact_root}/direct-op-check.log"
fi

if [ "$skip_apply_check" -eq 0 ]; then
    if [ -z "$patch_dir" ]; then
        echo "--patch-dir is required unless --skip-apply-check is used" >&2
        exit 2
    fi
    if [ ! -d "$patch_dir" ]; then
        echo "missing patch directory: $patch_dir" >&2
        exit 1
    fi

    mapfile -t patch_files < <(
        find "$patch_dir" -maxdepth 1 -type f -name '*.patch' \
            ! -name '0000-*' | sort
    )
    if [ "${#patch_files[@]}" -eq 0 ]; then
        echo "no patch files found in $patch_dir" >&2
        exit 1
    fi

    apply_worktree="${artifact_root}/applycheck-worktree"
    if [ -e "$apply_worktree" ]; then
        echo "apply-check worktree path already exists: $apply_worktree" >&2
        exit 1
    fi

    cleanup_apply_worktree() {
        git -C "$repo_dir" worktree remove --force "$apply_worktree" >/dev/null 2>&1 || true
    }
    trap cleanup_apply_worktree EXIT

    echo "[wasm64-local-validation] apply-check base=${base}"
    echo "[wasm64-local-validation] patch_dir=${patch_dir}"
    git -C "$repo_dir" worktree add --detach "$apply_worktree" "$base" \
        >"${artifact_root}/apply-check.log" 2>&1
    git -C "$apply_worktree" am "${patch_files[@]}" \
        >>"${artifact_root}/apply-check.log" 2>&1
    git -C "$apply_worktree" status --short \
        >"${artifact_root}/apply-check-status.txt"
    git -C "$apply_worktree" log --oneline -3 \
        >"${artifact_root}/apply-check-log.txt"
    cleanup_apply_worktree
    trap - EXIT
    echo "[wasm64-local-validation] apply-check PASS"
fi

case "$smoke_mode" in
    none)
        echo "[wasm64-local-validation] smoke skipped"
        ;;
    required|short|stats|long|all)
        smoke_args=(
            "${script_dir}/run-smoke-matrix.sh"
            "--${smoke_mode}"
            --artifact-root "${artifact_root}/smoke-${smoke_mode}"
            --browser "$browser"
            --server "$server"
        )
        if [ "$keep_going" -eq 1 ]; then
            smoke_args+=(--keep-going)
        fi
        if [ "$dry_run" -eq 1 ]; then
            smoke_args+=(--dry-run)
        fi
        echo "[wasm64-local-validation] smoke=${smoke_mode}"
        "${smoke_args[@]}"
        ;;
    *)
        echo "unknown smoke mode: $smoke_mode" >&2
        exit 2
        ;;
esac

echo "[wasm64-local-validation] artifact_root=${artifact_root}"
