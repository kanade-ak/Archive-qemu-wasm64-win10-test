#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  mk-ppc64-i128-bswap-probe.sh [--format raw|elf] OUTFILE

Builds a tiny raw ppc64 softmmu image that executes LQ/STQ, verifies the
resulting two 64-bit lanes with scalar loads, and then loops over the same
self-check. For a big-endian ppc64 guest on a little-endian browser host, those
DEF_MEMOP(MO_128) operations exercise the wasm64 full-i128 byteswap path.

Required tools:
  powerpc64-linux-gnu-as
  powerpc64-linux-gnu-ld
  powerpc64-linux-gnu-objcopy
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

for tool in powerpc64-linux-gnu-as powerpc64-linux-gnu-ld powerpc64-linux-gnu-objcopy; do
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
        lis 3, data@ha
        addi 3, 3, data@l

        lq  4, 0(3)
        stq 4, 16(3)
        ld  8, 0(3)
        ld  9, 16(3)
        cmpd 8, 9
        bne fail
        ld  8, 8(3)
        ld  9, 24(3)
        cmpd 8, 9
        bne fail
        lq  6, 16(3)
        stq 6, 32(3)
        ld  8, 0(3)
        ld  9, 32(3)
        cmpd 8, 9
        bne fail
        ld  8, 8(3)
        ld  9, 40(3)
        cmpd 8, 9
        bne fail

pass_loop:
        lq  4, 0(3)
        stq 4, 16(3)
        ld  8, 0(3)
        ld  9, 16(3)
        cmpd 8, 9
        bne fail
        ld  8, 8(3)
        ld  9, 24(3)
        cmpd 8, 9
        bne fail
        b pass_loop

fail:
        b fail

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
    . = 0xe20;
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
}
EOF

powerpc64-linux-gnu-as -a64 -mpower8 -o "$tmp/probe.o" "$tmp/start.S"
powerpc64-linux-gnu-ld -T "$tmp/link.ld" -o "$tmp/probe.elf" "$tmp/probe.o"
if [ "$format" = elf ]; then
    cp "$tmp/probe.elf" "$out"
else
    powerpc64-linux-gnu-objcopy -O binary "$tmp/probe.elf" "$out"
fi

echo "wrote $out"
