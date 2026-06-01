#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  mk-aarch64-baremetal.sh OUTFILE

Builds a tiny AArch64 raw kernel image for QEMU virt.  The image writes a
microtest pass line and a root-style prompt to the PL011 UART at 0x09000000.
EOF
}

if [ "$#" -ne 1 ] || [ "$1" = "-h" ] || [ "$1" = "--help" ]; then
    usage
    exit 2
fi

out=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/start.S" <<'EOF'
        .section .text.boot, "ax"
        .global _start

_start:
        ldr x10, =0x09000000
        ldr x11, =stack_top

        mov sp, x11
        bl run_tests
        cbz w0, fail
        ldr x0, =pass_msg
        bl puts
        b prompt

fail:
        ldr x0, =fail_msg
        bl puts
        b .

prompt:
        ldr x0, =prompt_msg
        bl puts
wait_input:
        bl uart_getc
        cmp w0, #'x'
        b.eq fail
        cmp w0, #'\r'
        b.eq prompt
        cmp w0, #'\n'
        b.eq prompt
        b wait_input

run_tests:
        ldr x0, =0x123456789abcdef0
        ldr x1, =0x0fedcba987654321
        add x2, x0, x1
        sub x3, x0, x1
        eor x2, x2, x3
        ldr x4, =0x2064a8ed3175b9de
        cmp x2, x4
        b.ne tests_fail

        mov w0, #0
        mov w1, #0
1:
        and w2, w1, #3
        cbz w2, 2f
        tbnz w1, #0, 3f
        sub w0, w0, w1
        b 4f
2:
        add w0, w0, w1
        b 4f
3:
        eor w0, w0, w1
4:
        add w1, w1, #1
        cmp w1, #32
        b.ne 1b
        cmn w0, #32
        b.ne tests_fail

        ldr x0, =scratch
        mov w1, #0
5:
        add w2, w1, w1, lsl #1
        add w2, w2, #1
        strb w2, [x0, x1]
        add w1, w1, #1
        cmp w1, #64
        b.ne 5b
        ldrb w1, [x0, #0]
        ldrb w2, [x0, #32]
        cmp w1, #1
        b.ne tests_fail
        cmp w2, #97
        b.ne tests_fail

        ldr x5, =0x0ff0
        mvn x6, x5
        ldr x7, =0xfffffffffffff00f
        cmp x6, x7
        b.ne tests_fail

        ldr x7, =0x0330
        bic x6, x5, x7
        ldr x8, =0x0cc0
        cmp x6, x8
        b.ne tests_fail

        ldr x9, =0x5500
        orn x6, x9, x7
        ldr x8, =0xfffffffffffffdcf
        cmp x6, x8
        b.ne tests_fail

        ldr x18, =scratch
        movz x14, #0x1111
        str x14, [x18, #80]
        ldr x14, [x18, #80]
        movk x14, #0xabcd, lsl #16
        ldr x15, =0xabcd1111
        cmp x14, x15
        b.ne tests_fail

        ldr x15, =0x12f3
        str x15, [x18, #88]
        ldr x15, [x18, #88]
        ubfiz x16, x15, #8, #8
        ldr x17, =0xf300
        cmp x16, x17
        b.ne tests_fail

        ldr w14, =0x12345678
        rev w15, w14
        ldr w16, =0x78563412
        cmp w15, w16
        b.ne tests_fail

        ldr x14, =0x0123456789abcdef
        rev x15, x14
        ldr x16, =0xefcdab8967452301
        cmp x15, x16
        b.ne tests_fail

        ldr x12, =0x0123456789abcdef
        ldr x13, =0xfedcba9876543210
        stp x12, x13, [x18, #96]
        mov x14, #0
        mov x15, #0
        ldp x14, x15, [x18, #96]
        cmp x14, x12
        b.ne tests_fail
        cmp x15, x13
        b.ne tests_fail

        /*
         * Keep an LDXP/STXP pair in the baremetal probe while auditing natural
         * scalar WITHIN16 candidates.  The matrix still treats scalar WITHIN16
         * as forced-only because this path does not expose a standalone
         * memop=0x4xx qemu_ld2/st2 trace in browser wasm64.
         */
        add x19, x18, #112
        ldr x20, =0x1122334455667788
        str x20, [x19]
        ldr x21, =0x99aabbccddeeff00
        str x21, [x19, #8]
        ldxp x20, x21, [x19]
        ldr x22, =0x1122334455667788
        cmp x20, x22
        b.ne tests_fail
        ldr x22, =0x99aabbccddeeff00
        cmp x21, x22
        b.ne tests_fail
        ldr x20, =0x0102030405060708
        ldr x21, =0x1112131415161718
        stxp w22, x20, x21, [x19]
        cbnz w22, tests_fail
        ldp x23, x24, [x19]
        cmp x23, x20
        b.ne tests_fail
        cmp x24, x21
        b.ne tests_fail

        /*
         * Exercise the 128-bit softmmu MMIO helper fallback without relying on
         * a Linux guest.  The PL011 MMIO region implements 32-bit accesses;
         * QEMU's 16-byte MMIO helper splits this ldp/stp into device dispatch
         * callbacks.  Use non-transmit control/status offsets for the store so
         * the test does not print extra UART data.
         */
        ldr x19, =0x09000018
        ldp x20, x21, [x19]
        ldr x19, =0x09000030
        mov x20, #0
        mov x21, #0
        stp x20, x21, [x19]

        mov w0, #1
        ret
tests_fail:
        mov w0, #0
        ret

puts:
        ldrb w1, [x0], #1
        cbz w1, 2f
1:
        ldr w2, [x10, #0x18]
        tbz w2, #5, 3f
        b 1b
3:
        str w1, [x10]
        b puts
2:
        ret

uart_getc:
1:
        ldr w0, [x10, #0x18]
        tbnz w0, #4, 1b
        ldr w0, [x10]
        and w0, w0, #0xff
        ret

pass_msg:
        .asciz "wasm64-aarch64-baremetal: microtests PASS\n"
fail_msg:
        .asciz "wasm64-aarch64-baremetal: microtests FAIL\n"
prompt_msg:
        .asciz "/ # "

        .balign 16
scratch:
        .space 128
stack:
        .space 4096
stack_top:
EOF

cat >"$tmp/link.ld" <<'EOF'
ENTRY(_start)
SECTIONS
{
    . = 0x40080000;
    .text : { *(.text.boot) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(.bss*) *(COMMON) }
}
EOF

aarch64-linux-gnu-gcc -nostdlib -ffreestanding -Wl,-T,"$tmp/link.ld" \
    -o "$tmp/kernel.elf" "$tmp/start.S"
aarch64-linux-gnu-objcopy -O binary "$tmp/kernel.elf" "$out"

echo "wrote $out"
