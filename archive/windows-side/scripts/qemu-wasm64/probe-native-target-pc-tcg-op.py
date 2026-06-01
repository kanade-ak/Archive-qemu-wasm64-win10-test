#!/usr/bin/env python3
import argparse
import json
import os
import re
import socket
import subprocess
import sys
import time
from pathlib import Path


DEFAULT_QEMU = "/home/kokoa/src/build-qemu-upstream-wasm64-step1-native-x86_64/qemu-system-x86_64"
DEFAULT_BIOS = "/home/kokoa/src/qemu-upstream-wasm64-step1/pc-bios"
DEFAULT_RAW = "/home/kokoa/src/win10-worker-runtime-checkpoint-ok-ready-20260520-r3/win10-m1-worker-runtime-ok-ready-checkpoint.raw"
DEFAULT_MIG = "/home/kokoa/src/win10-worker-runtime-checkpoint-ok-ready-20260520-r3/m1-worker-runtime-ok-ready-checkpoint.mig"


def qmp_recv(sock, timeout=10.0):
    sock.settimeout(timeout)
    data = b""
    while not data.endswith(b"\r\n"):
        chunk = sock.recv(65536)
        if not chunk:
            break
        data += chunk
    lines = [line for line in data.decode("utf-8", "replace").splitlines() if line]
    return [json.loads(line) for line in lines]


def qmp_cmd(sock, cmd, args=None, ident=None):
    msg = {"execute": cmd}
    if args is not None:
        msg["arguments"] = args
    if ident is not None:
        msg["id"] = ident
    sock.sendall((json.dumps(msg) + "\r\n").encode("utf-8"))
    replies = qmp_recv(sock)
    return replies[-1] if replies else None


def parse_log(text, target_pc):
    blocks = []
    current = None
    section = None

    for line in text.splitlines():
        if line == "IN: " or line.startswith("IN:"):
            if current:
                blocks.append(current)
            current = {"in": [], "op": [], "opOpt": []}
            section = "in"
            continue
        if current is None:
            continue
        if line.startswith("OP:"):
            section = "op"
            continue
        if line.startswith("OP after optimization"):
            section = "opOpt"
            continue
        current[section].append(line)
    if current:
        blocks.append(current)

    for block in blocks:
        block["op"] = [line for line in block["op"]
                       if not line.startswith("Restarting code generation")]
        block["opOpt"] = [line for line in block["opOpt"]
                          if not line.startswith("Restarting code generation")]
        in_text = "\n".join(block["in"])
        match = re.search(r"0x([0-9a-fA-F]+):", in_text)
        block["startPc"] = f"0x{int(match.group(1), 16):x}" if match else None
        block["inText"] = in_text
        block["opText"] = "\n".join(block["op"]).strip()
        block["opOptText"] = "\n".join(block["opOpt"]).strip()

    def summarize_ops(op_text):
        lines = [line.rstrip() for line in op_text.splitlines()
                 if line.strip()
                 and not line.lstrip().startswith("----")
                 and not line.startswith("Restarting code generation")]
        op_counts = {}
        helper_calls = {}
        qemu_mem = []
        vector_lines = []
        branch = []
        for line in lines:
            stripped = line.strip()
            op = stripped.split(None, 1)[0]
            op_counts[op] = op_counts.get(op, 0) + 1
            if op == "call":
                m = re.match(r"call\s+([^,\s]+)", stripped)
                if m:
                    helper_calls[m.group(1)] = helper_calls.get(m.group(1), 0) + 1
            if op.startswith("qemu_ld") or op.startswith("qemu_st"):
                qemu_mem.append(stripped)
            if "_vec" in op or op in {"ld_vec", "st_vec"}:
                vector_lines.append(stripped)
            if op in {"brcond_i32", "brcond_i64", "goto_tb", "exit_tb"}:
                branch.append(stripped)
        return {
            "lineCount": len(lines),
            "opCounts": op_counts,
            "helperCalls": helper_calls,
            "qemuMemoryOps": qemu_mem,
            "vectorOpsSample": vector_lines[:80],
            "vectorOpCount": len(vector_lines),
            "branchOps": branch,
        }

    for block in blocks:
        block["op"] = summarize_ops(block["opText"])
        block["opOpt"] = summarize_ops(block["opOptText"])

    target = f"0x{int(target_pc, 16):x}"
    target_blocks = [b for b in blocks if b["startPc"] == target]
    return {
        "blockCount": len(blocks),
        "blockStartPcs": [b["startPc"] for b in blocks],
        "blocks": blocks,
        "targetBlockCount": len(target_blocks),
        "primaryTargetBlock": target_blocks[0] if target_blocks else None,
    }


def write_md(path, result):
    parsed = result["parsedLog"]
    primary = parsed.get("primaryTargetBlock")
    lines = [
        f"# native target-PC TCG op dump {result['revisionLabel']}",
        "",
        f"Generated: {result['generatedAtJst']}",
        f"Target PC: `{result['targetPc']}`",
        f"Debug filter: `{result['dfilter']}`",
        "",
        "## Result",
        "",
        f"- log bytes: {result['logBytes']}",
        f"- total filtered blocks: {parsed['blockCount']}",
        f"- target start-PC blocks: {parsed['targetBlockCount']}",
        f"- primary block present: {primary is not None}",
        "",
    ]
    if primary:
        opt = primary["opOpt"]
        lines += [
            "## Optimized TCG Summary",
            "",
            f"- optimized op lines: {opt['lineCount']}",
            f"- qemu memory ops: {len(opt['qemuMemoryOps'])}",
            f"- vector ops: {opt['vectorOpCount']}",
            "",
            "qemu memory ops:",
        ]
        lines += [f"- `{op}`" for op in opt["qemuMemoryOps"]]
        lines += ["", "helper calls:"]
        if opt["helperCalls"]:
            lines += [f"- `{name}`: {count}" for name, count in sorted(opt["helperCalls"].items())]
        else:
            lines += ["- none"]
        lines += ["", "branch/control ops:"]
        lines += [f"- `{op}`" for op in opt["branchOps"]]
        lines += [
            "",
            "## Primary Optimized TCG",
            "",
            "```text",
            primary["opOptText"],
            "```",
        ]
    blocks = parsed.get("blocks", [])
    if blocks:
        lines += [
            "",
            "## All Filtered Blocks",
            "",
            "| start PC | optimized lines | qemu memory ops | vector ops | helper calls |",
            "| --- | ---: | ---: | ---: | ---: |",
        ]
        for block in blocks:
            opt = block["opOpt"]
            lines.append(
                f"| `{block['startPc']}` | {opt['lineCount']} | "
                f"{len(opt['qemuMemoryOps'])} | {opt['vectorOpCount']} | "
                f"{sum(opt['helperCalls'].values())} |"
            )
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--revision-label", required=True)
    ap.add_argument("--target-pc", required=True)
    ap.add_argument("--target-end", required=True)
    ap.add_argument("--out-dir", default="/mnt/e/win/measurements/qemu-wasm64/2026-05-25")
    ap.add_argument("--qemu", default=DEFAULT_QEMU)
    ap.add_argument("--bios", default=DEFAULT_BIOS)
    ap.add_argument("--raw", default=DEFAULT_RAW)
    ap.add_argument("--migration", default=DEFAULT_MIG)
    ap.add_argument("--click-x", type=int, default=17439)
    ap.add_argument("--click-y", type=int, default=21290)
    ap.add_argument("--post-click-seconds", type=float, default=8.0)
    args = ap.parse_args()

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    stem = f"qemu-postdiff-followup-native-tcg-op-{args.revision_label}"
    log_path = out_dir / f"{stem}.log"
    json_path = out_dir / f"{stem}.json"
    md_path = out_dir / f"{stem}.md"
    qmp_path = f"/tmp/codex-{args.revision_label}-native-tcg-op-{os.getpid()}.qmp"
    dfilter = f"{args.target_pc}..{args.target_end}"

    cmd = [
        args.qemu,
        "-display", "none",
        "-m", "2048M",
        "-L", args.bios,
        "-machine", "pc-i440fx-8.2",
        "-accel", "tcg,tb-size=500",
        "-cpu", "qemu64,+sse2,+nx,+lahf-lm,+cx16",
        "-smp", "1",
        "-nic", "none",
        "-rtc", "base=localtime",
        "-boot", "order=c,menu=on,strict=off,reboot-timeout=-1",
        "-device", "qemu-xhci",
        "-device", "usb-kbd",
        "-device", "usb-tablet",
        "-vga", "std",
        "-drive", f"file={args.raw},format=raw,if=ide,snapshot=on,cache=unsafe",
        "-serial", "none",
        "-monitor", "none",
        "-qmp", f"unix:{qmp_path},server=on,wait=off",
        "-incoming", f"file:{args.migration}",
        "-d", "in_asm,op,op_opt",
        "-dfilter", dfilter,
        "-D", str(log_path),
    ]

    try:
        os.unlink(qmp_path)
    except FileNotFoundError:
        pass

    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    try:
        deadline = time.time() + 60
        while not os.path.exists(qmp_path):
            if proc.poll() is not None:
                raise RuntimeError(f"QEMU exited early: {proc.stderr.read()}")
            if time.time() > deadline:
                raise TimeoutError("QMP socket did not appear")
            time.sleep(0.05)

        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        sock.connect(qmp_path)
        greeting = qmp_recv(sock)[0]
        capabilities = qmp_cmd(sock, "qmp_capabilities", ident="cmd-1")

        statuses = []
        paused_gva2gpa = None
        for i in range(120):
            st = qmp_cmd(sock, "query-status", ident=f"status-{i}")
            status = st.get("return", {}).get("status")
            statuses.append(status)
            if status == "paused":
                g = qmp_cmd(sock, "human-monitor-command",
                            {"command-line": f"gva2gpa {args.target_pc}"},
                            ident="gva2gpa-paused")
                paused_gva2gpa = g.get("return")
                break
            time.sleep(0.25)
        else:
            raise TimeoutError(f"VM did not reach paused state: {statuses[-8:]}")

        cont = qmp_cmd(sock, "cont", ident="cmd-cont")
        time.sleep(0.5)
        events = [
            {"type": "abs", "data": {"axis": "x", "value": args.click_x}},
            {"type": "abs", "data": {"axis": "y", "value": args.click_y}},
            {"type": "btn", "data": {"button": "left", "down": True}},
            {"type": "btn", "data": {"button": "left", "down": False}},
        ]
        click = qmp_cmd(sock, "input-send-event", {"events": events}, ident="cmd-click")
        time.sleep(args.post_click_seconds)
        status_after = qmp_cmd(sock, "query-status", ident="status-after")
        qmp_cmd(sock, "quit", ident="cmd-quit")
        sock.close()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait(timeout=5)

        log_text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.exists() else ""
        generated = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        generated_jst = time.strftime("%Y-%m-%d %H:%M JST", time.gmtime(time.time() + 9 * 3600))
        result = {
            "schemaVersion": "qemu-wasm64-native-target-tcg-op-v1",
            "revisionLabel": args.revision_label,
            "generatedAt": generated,
            "generatedAtJst": generated_jst,
            "targetPc": args.target_pc,
            "targetEnd": args.target_end,
            "dfilter": dfilter,
            "qemu": args.qemu,
            "bios": args.bios,
            "raw": args.raw,
            "migration": args.migration,
            "args": cmd,
            "click": {"absX": args.click_x, "absY": args.click_y},
            "logPath": str(log_path),
            "greeting": greeting,
            "capabilities": capabilities,
            "statusesBeforeCont": statuses,
            "pausedGva2Gpa": paused_gva2gpa,
            "cont": cont,
            "clickReply": click,
            "statusAfterProbe": status_after.get("return") if status_after else None,
            "logBytes": log_path.stat().st_size if log_path.exists() else 0,
            "parsedLog": parse_log(log_text, args.target_pc),
        }
        json_path.write_text(json.dumps(result, indent=2), encoding="utf-8")
        write_md(md_path, result)
        print(json_path)
        print(md_path)
        return 0
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
        try:
            os.unlink(qmp_path)
        except FileNotFoundError:
            pass


if __name__ == "__main__":
    sys.exit(main())
