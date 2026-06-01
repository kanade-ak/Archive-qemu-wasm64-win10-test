#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  mk-s390x-i128-bswap-probe.sh [--format raw|elf] OUTFILE

Builds a tiny raw s390x softmmu image that executes LPQ/STPQ, verifies the
resulting byte image with scalar string compares, and then loops over the same
self-check. Those instructions lower to MO_BE|MO_128 memory operations, which
exercise the wasm64 full-i128 byteswap path when the guest runs on a
little-endian browser host.

Required tools:
  s390x-linux-gnu-as
  s390x-linux-gnu-ld
  s390x-linux-gnu-objcopy
EOF
}

format=raw
while [ "$#" -gt 0 ]; do
    case "$1" in
        --format) format=$2; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) break ;;
    esac
done

case "$format" in
    raw|elf) ;;
    *) echo "unknown format: $format" >&2; usage >&2; exit 2 ;;
esac

if [ "$#" -ne 1 ]; then
    usage
    exit 2
fi

for tool in s390x-linux-gnu-as s390x-linux-gnu-ld s390x-linux-gnu-objcopy; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "missing tool: $tool" >&2
        exit 1
    fi
done

out=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/start.S" <<'EOF'
        .section .text, "ax"
        .globl _start

_start:
        larl %r2, data

        lpq  %r4, 0(%r2)
        stpq %r4, 16(%r2)
        clc  16(16,%r2),0(%r2)
        jne  fail
        lpq  %r6, 16(%r2)
        stpq %r6, 32(%r2)
        clc  32(16,%r2),0(%r2)
        jne  fail

pass_loop:
        lpq  %r4, 0(%r2)
        stpq %r4, 16(%r2)
        clc  16(16,%r2),0(%r2)
        jne  fail
        j pass_loop

fail:
        j fail

        .balign 16
data:
        .quad 0x0011223344556677
        .quad 0x8899aabbccddeeff
        .quad 0x0000000000000000
        .quad 0x0000000000000000
        .quad 0x0000000000000000
        .quad 0x0000000000000000
EOF

cat >"$tmp/link.ld" <<'EOF'
ENTRY(_start)
SECTIONS
{
    . = 0x10000;
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
}
EOF

s390x-linux-gnu-as -march=z13 -o "$tmp/probe.o" "$tmp/start.S"
s390x-linux-gnu-ld -T "$tmp/link.ld" -o "$tmp/probe.elf" "$tmp/probe.o"
if [ "$format" = elf ]; then
    cp "$tmp/probe.elf" "$out"
else
    s390x-linux-gnu-objcopy -O binary "$tmp/probe.elf" "$out"
fi

echo "wrote $out"
