#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  mk-aarch64-initramfs.sh OUTFILE

Builds a tiny aarch64 initramfs containing a static /init.  The init process
runs small arithmetic, branch, memory, atomic, syscall, and stack-pair checks,
then prints a root-style prompt for browser smoke tests.
EOF
}

if [ "$#" -ne 1 ] || [ "$1" = "-h" ] || [ "$1" = "--help" ]; then
    usage
    if [ "$#" -eq 1 ] && { [ "$1" = "-h" ] || [ "$1" = "--help" ]; }; then
        exit 0
    fi
    exit 2
fi

out=$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/init.c" <<'EOF'
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <setjmp.h>
#include <signal.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

void wasm64_stackpair_probe(uint64_t delta);
void wasm64_pair_unaligned_probe(void *addr, uint64_t out[2]);
void wasm64_pair_exclusive_probe(uint64_t *addr, uint64_t expect_lo,
                                 uint64_t expect_hi, uint64_t new_lo,
                                 uint64_t new_hi, uint64_t out[3]);
void wasm64_asimd_q_probe(const void *src, void *dst);
void wasm64_faulting_stp_post_probe(void *addr);
void wasm64_faulting_ldp_post_probe(void *addr);

#define PAIR_UNALIGNED_LO 0x0102030405060708ULL
#define PAIR_UNALIGNED_HI 0x1112131415161718ULL
#define PAIR_STP_FIRST    0x1122334455667788ULL
#define PAIR_LDP_MARKER0  0xfeedfacecafebeefULL
#define PAIR_LDP_MARKER1  0x0badf00d12345678ULL
#define PAIR_UNTOUCHED    0xa5a5a5a5a5a5a5a5ULL
#define PAIR_EXCL_OLD_LO  0x1020304050607080ULL
#define PAIR_EXCL_OLD_HI  0x90a0b0c0d0e0f000ULL
#define PAIR_EXCL_NEW_LO  0x1122334455667788ULL
#define PAIR_EXCL_NEW_HI  0x99aabbccddeeff00ULL
#define PAIR_EXCL_BAD_LO  0x3141592653589793ULL
#define PAIR_EXCL_BAD_HI  0x2718281828459045ULL
#define HELPER_Q_LO       0x0123456789abcdefULL
#define HELPER_Q_HI       0xfedcba9876543210ULL

static sigjmp_buf pair_fault_env;
static volatile sig_atomic_t pair_fault_armed;
static volatile sig_atomic_t pair_fault_sig;
static volatile uintptr_t pair_fault_addr;
static volatile uint64_t pair_fault_x0;
static volatile uint64_t pair_fault_x4;
static volatile uint64_t pair_fault_x5;
static int helper_fault_cmdline;

static void pair_fault_handler(int sig, siginfo_t *si, void *opaque)
{
    ucontext_t *uc = opaque;

    if (!pair_fault_armed) {
        _exit(128 + sig);
    }
    pair_fault_sig = sig;
    pair_fault_addr = (uintptr_t)si->si_addr;
    pair_fault_x0 = uc->uc_mcontext.regs[0];
    pair_fault_x4 = uc->uc_mcontext.regs[4];
    pair_fault_x5 = uc->uc_mcontext.regs[5];
    pair_fault_armed = 0;
    siglongjmp(pair_fault_env, 1);
}

static int install_pair_fault_handler(struct sigaction *old_segv,
                                      struct sigaction *old_bus)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = pair_fault_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_SIGINFO;
    return sigaction(SIGSEGV, &sa, old_segv) == 0 &&
           sigaction(SIGBUS, &sa, old_bus) == 0;
}

static int fault_was_second_page(uint8_t *map, long page_size)
{
    uintptr_t base = (uintptr_t)map;

    return pair_fault_sig == SIGSEGV &&
           pair_fault_addr >= base + (uintptr_t)page_size &&
           pair_fault_addr < base + (uintptr_t)(page_size * 2);
}

static int fault_was_first_page(uint8_t *map, long page_size)
{
    uintptr_t base = (uintptr_t)map;

    return pair_fault_sig == SIGSEGV &&
           pair_fault_addr >= base &&
           pair_fault_addr < base + (uintptr_t)page_size;
}

static int test_arithmetic(void)
{
    volatile uint64_t a = 0x123456789abcdef0ULL;
    volatile uint64_t b = 0x0fedcba987654321ULL;
    uint64_t c = (a + b) ^ (a - b);
    uint64_t d = ((a & b) | (~a & 0xff00ff00ff00ff00ULL)) >> 3;
    return c == 0x2064a8ed3175b9deULL && d == 0x1de49d651ce48c64ULL;
}

static int test_branch(void)
{
    int acc = 0;

    for (int i = 0; i < 32; i++) {
        if ((i & 3) == 0) {
            acc += i;
        } else if (i & 1) {
            acc ^= i;
        } else {
            acc -= i;
        }
    }
    return acc == -32;
}

static int test_memory(void)
{
    uint8_t buf[64];

    memset(buf, 0, sizeof(buf));
    for (int i = 0; i < 64; i++) {
        buf[i] = (uint8_t)(i * 3 + 1);
    }
    memmove(buf + 7, buf, 33);
    return buf[7] == 1 && buf[39] == 97 && memcmp(buf + 7, buf, 7) == 0;
}

static int test_atomics(void)
{
    atomic_uint v = 3;

    atomic_fetch_add_explicit(&v, 7, memory_order_seq_cst);
    return atomic_load_explicit(&v, memory_order_seq_cst) == 10;
}

static int test_stackpair(void)
{
    /*
     * Keep this as an AArch64 stp/ldp pair. It protects the wasm64 browser
     * regression where an i128 softmmu helper fault restored to the TB start
     * and repeatedly re-executed a dynamic stack adjustment.
     */
    wasm64_stackpair_probe(64 * 1024);
    wasm64_stackpair_probe(128 * 1024);
    puts("wasm64-aarch64-init: stackpair PASS");
    return 1;
}

static int helper_fault_mode(void)
{
    return helper_fault_cmdline;
}

static int test_i128_pair_edge_cases(void)
{
    struct sigaction old_segv, old_bus;
    long page_size = sysconf(_SC_PAGESIZE);
    uint8_t *map;
    uint8_t *cross;
    uint64_t out[2] = { 0, 0 };
    uint64_t word;
    int helper_fault = helper_fault_mode();
    int ok = 0;

    if (page_size <= 0) {
        return 0;
    }

    map = mmap(NULL, (size_t)page_size * 2, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map == MAP_FAILED) {
        return 0;
    }

    if (!install_pair_fault_handler(&old_segv, &old_bus)) {
        goto out_unmap;
    }

    /*
     * A 64-bit register pair is only required to be 8-byte aligned.  This
     * catches an accidental 16-byte alignment requirement when i128 accesses
     * are split for wasm64.
     */
    wasm64_pair_unaligned_probe(map + 8, out);
    if (out[0] != PAIR_UNALIGNED_LO || out[1] != PAIR_UNALIGNED_HI) {
        goto out_restore;
    }

    if (mprotect(map + page_size, (size_t)page_size, PROT_NONE) != 0) {
        goto out_restore;
    }
    cross = map + page_size - 8;

    /*
     * Store-pair crossing into an unmapped page must fault on the second
     * doubleword.  In pair-safe mode the first doubleword is a separate
     * 8-byte memory operation and must be committed before the second fault.
     * In helper-fault mode the forced strong i128 helper performs the full
     * 16-byte lookup first, so no partial store is permitted.
     */
    memset(cross, 0xa5, 8);
    pair_fault_sig = 0;
    pair_fault_armed = 1;
    if (sigsetjmp(pair_fault_env, 1) == 0) {
        wasm64_faulting_stp_post_probe(cross);
        pair_fault_armed = 0;
        goto out_restore;
    }
    memcpy(&word, cross, sizeof(word));
    if (!fault_was_second_page(map, page_size) ||
        pair_fault_x0 != (uintptr_t)cross ||
        word != (helper_fault ? PAIR_UNTOUCHED : PAIR_STP_FIRST)) {
        printf("wasm64-aarch64-init: i128-fault-debug second-store "
               "helper=%d sig=%d addr=%p x0=0x%llx cross=%p word=0x%llx\n",
               helper_fault, pair_fault_sig, (void *)pair_fault_addr,
               (unsigned long long)pair_fault_x0, cross,
               (unsigned long long)word);
        goto out_restore;
    }

    /*
     * Load-pair crossing into an unmapped page must not publish a partial
     * architectural register update, and post-index writeback must not run.
     */
    word = 0x8877665544332211ULL;
    memcpy(cross, &word, sizeof(word));
    pair_fault_sig = 0;
    pair_fault_armed = 1;
    if (sigsetjmp(pair_fault_env, 1) == 0) {
        wasm64_faulting_ldp_post_probe(cross);
        pair_fault_armed = 0;
        goto out_restore;
    }
    if (!fault_was_second_page(map, page_size) ||
        pair_fault_x0 != (uintptr_t)cross ||
        pair_fault_x4 != PAIR_LDP_MARKER0 ||
        pair_fault_x5 != PAIR_LDP_MARKER1) {
        printf("wasm64-aarch64-init: i128-fault-debug second-load "
               "helper=%d sig=%d addr=%p x0=0x%llx cross=%p "
               "x4=0x%llx x5=0x%llx\n",
               helper_fault, pair_fault_sig, (void *)pair_fault_addr,
               (unsigned long long)pair_fault_x0, cross,
               (unsigned long long)pair_fault_x4,
               (unsigned long long)pair_fault_x5);
        goto out_restore;
    }

    if (mprotect(map + page_size, (size_t)page_size,
                 PROT_READ | PROT_WRITE) != 0) {
        goto out_restore;
    }
    if (mprotect(map, (size_t)page_size, PROT_NONE) != 0) {
        goto out_restore;
    }
    cross = map + page_size - 8;
    word = 0x5566778899aabbccULL;
    memcpy(map + page_size, &word, sizeof(word));

    /*
     * If the first doubleword faults, the second doubleword must not be
     * committed and post-index writeback must not run.
     */
    pair_fault_sig = 0;
    pair_fault_armed = 1;
    if (sigsetjmp(pair_fault_env, 1) == 0) {
        wasm64_faulting_stp_post_probe(cross);
        pair_fault_armed = 0;
        goto out_restore;
    }
    memcpy(&word, map + page_size, sizeof(word));
    if (!fault_was_first_page(map, page_size) ||
        pair_fault_x0 != (uintptr_t)cross ||
        word != 0x5566778899aabbccULL) {
        printf("wasm64-aarch64-init: i128-fault-debug first-store "
               "helper=%d sig=%d addr=%p x0=0x%llx cross=%p word=0x%llx\n",
               helper_fault, pair_fault_sig, (void *)pair_fault_addr,
               (unsigned long long)pair_fault_x0, cross,
               (unsigned long long)word);
        goto out_restore;
    }

    /*
     * A first-doubleword load fault also must not publish architectural
     * registers, even though the second doubleword address is accessible.
     */
    pair_fault_sig = 0;
    pair_fault_armed = 1;
    if (sigsetjmp(pair_fault_env, 1) == 0) {
        wasm64_faulting_ldp_post_probe(cross);
        pair_fault_armed = 0;
        goto out_restore;
    }
    if (!fault_was_first_page(map, page_size) ||
        pair_fault_x0 != (uintptr_t)cross ||
        pair_fault_x4 != PAIR_LDP_MARKER0 ||
        pair_fault_x5 != PAIR_LDP_MARKER1) {
        printf("wasm64-aarch64-init: i128-fault-debug first-load "
               "helper=%d sig=%d addr=%p x0=0x%llx cross=%p "
               "x4=0x%llx x5=0x%llx\n",
               helper_fault, pair_fault_sig, (void *)pair_fault_addr,
               (unsigned long long)pair_fault_x0, cross,
               (unsigned long long)pair_fault_x4,
               (unsigned long long)pair_fault_x5);
        goto out_restore;
    }

    puts("wasm64-aarch64-init: i128-pair-edge PASS");
    puts("wasm64-aarch64-init: i128-fault-order PASS");
    if (helper_fault) {
        puts("wasm64-aarch64-init: i128-helper-fault-order PASS");
    }
    ok = 1;

out_restore:
    sigaction(SIGSEGV, &old_segv, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
out_unmap:
    munmap(map, (size_t)page_size * 2);
    return ok;
}

static int test_i128_exclusive_pair(void)
{
    struct pair_cell {
        uint64_t lo;
        uint64_t hi;
    } __attribute__((aligned(16))) cell;
    uint64_t out[3] = { 0, 0, 0 };

    cell.lo = PAIR_EXCL_OLD_LO;
    cell.hi = PAIR_EXCL_OLD_HI;
    wasm64_pair_exclusive_probe(&cell.lo, PAIR_EXCL_OLD_LO,
                                PAIR_EXCL_OLD_HI, PAIR_EXCL_NEW_LO,
                                PAIR_EXCL_NEW_HI, out);
    if (out[0] != PAIR_EXCL_OLD_LO || out[1] != PAIR_EXCL_OLD_HI ||
        out[2] != 0 || cell.lo != PAIR_EXCL_NEW_LO ||
        cell.hi != PAIR_EXCL_NEW_HI) {
        return 0;
    }

    out[0] = out[1] = out[2] = 0;
    wasm64_pair_exclusive_probe(&cell.lo, PAIR_EXCL_BAD_LO,
                                PAIR_EXCL_BAD_HI, PAIR_EXCL_OLD_LO,
                                PAIR_EXCL_OLD_HI, out);
    if (out[0] != PAIR_EXCL_NEW_LO || out[1] != PAIR_EXCL_NEW_HI ||
        out[2] != 2 || cell.lo != PAIR_EXCL_NEW_LO ||
        cell.hi != PAIR_EXCL_NEW_HI) {
        return 0;
    }

    puts("wasm64-aarch64-init: i128-exclusive PASS");
    return 1;
}

static int test_i128_asimd_q(void)
{
    struct qcell {
        uint64_t lo;
        uint64_t hi;
    } __attribute__((aligned(16))) src, dst;

    src.lo = HELPER_Q_LO;
    src.hi = HELPER_Q_HI;
    dst.lo = 0;
    dst.hi = 0;

    /*
     * AArch64 ASIMD LDR/STR Q lowers as a 128-bit pair-safe access.  Keep a
     * lane/order check here so the initramfs covers the scalar pair, exclusive
     * pair, and vector pair cases used by the wasm64 full-gate smoke.
     */
    wasm64_asimd_q_probe(&src, &dst);
    if (dst.lo != HELPER_Q_LO || dst.hi != HELPER_Q_HI) {
        return 0;
    }

    puts("wasm64-aarch64-init: i128-asimd-q PASS");
    return 1;
}

static void prompt_loop(void)
{
    char buf[80];

    puts("wasm64-aarch64-init: microtests PASS");
    fputs("/ # ", stdout);
    fflush(stdout);
    while (1) {
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf) - 1);
        if (n <= 0) {
            usleep(10000);
            continue;
        }
        buf[n] = 0;
        if (strncmp(buf, "exit", 4) == 0) {
            puts("halt");
            fflush(stdout);
            while (1) {
                pause();
            }
        }
        fputs("/ # ", stdout);
        fflush(stdout);
    }
}

int main(int argc, char **argv, char **envp)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "wasm64_i128_helper_fault=1") == 0) {
            helper_fault_cmdline = 1;
        }
    }
    for (char **p = envp; p && *p; p++) {
        if (strcmp(*p, "wasm64_i128_helper_fault=1") == 0) {
            helper_fault_cmdline = 1;
        }
    }

    int ok = test_arithmetic() && test_branch() && test_memory() &&
             test_atomics() && test_stackpair() &&
             test_i128_pair_edge_cases() &&
             test_i128_exclusive_pair() &&
             test_i128_asimd_q() &&
             write(STDOUT_FILENO, "", 0) == 0;

    if (!ok) {
        puts("wasm64-aarch64-init: microtests FAIL");
        fflush(stdout);
        while (1) {
            pause();
        }
    }
    prompt_loop();
    return 0;
}
EOF

cat >"$tmp/stackpair.S" <<'EOF'
    .text
    .align 2
    .global wasm64_stackpair_probe
    .type wasm64_stackpair_probe, %function
wasm64_stackpair_probe:
    mov x12, x0
    sub sp, sp, x12
    stp x29, x30, [sp]
    ldp x29, x30, [sp]
    add sp, sp, x12
    ret
    .size wasm64_stackpair_probe, . - wasm64_stackpair_probe

    .global wasm64_pair_unaligned_probe
    .type wasm64_pair_unaligned_probe, %function
wasm64_pair_unaligned_probe:
    ldr x2, =0x0102030405060708
    ldr x3, =0x1112131415161718
    stp x2, x3, [x0]
    mov x2, xzr
    mov x3, xzr
    ldp x2, x3, [x0]
    stp x2, x3, [x1]
    ret
    .size wasm64_pair_unaligned_probe, . - wasm64_pair_unaligned_probe

    .global wasm64_asimd_q_probe
    .type wasm64_asimd_q_probe, %function
wasm64_asimd_q_probe:
    ldr q0, [x0]
    str q0, [x1]
    ret
    .size wasm64_asimd_q_probe, . - wasm64_asimd_q_probe

    .global wasm64_pair_exclusive_probe
    .type wasm64_pair_exclusive_probe, %function
wasm64_pair_exclusive_probe:
    mov x9, x5
    ldxp x6, x7, [x0]
    stp x6, x7, [x9]
    cmp x6, x1
    b.ne 1f
    cmp x7, x2
    b.ne 1f
    stxp w8, x3, x4, [x0]
    str x8, [x9, #16]
    ret
1:
    mov x8, #2
    str x8, [x9, #16]
    clrex
    ret
    .size wasm64_pair_exclusive_probe, . - wasm64_pair_exclusive_probe

    .global wasm64_faulting_stp_post_probe
    .type wasm64_faulting_stp_post_probe, %function
wasm64_faulting_stp_post_probe:
    ldr x2, =0x1122334455667788
    ldr x3, =0x99aabbccddeeff00
    stp x2, x3, [x0], #16
    ret
    .size wasm64_faulting_stp_post_probe, . - wasm64_faulting_stp_post_probe

    .global wasm64_faulting_ldp_post_probe
    .type wasm64_faulting_ldp_post_probe, %function
wasm64_faulting_ldp_post_probe:
    ldr x4, =0xfeedfacecafebeef
    ldr x5, =0x0badf00d12345678
    ldp x4, x5, [x0], #16
    ret
    .size wasm64_faulting_ldp_post_probe, . - wasm64_faulting_ldp_post_probe
EOF

aarch64-linux-gnu-gcc -static -O2 -pipe -o "$tmp/init" \
    "$tmp/init.c" "$tmp/stackpair.S"

mkdir -p "$tmp/root/dev" "$tmp/root/proc" "$tmp/root/sys" "$tmp/root/tmp"
cp "$tmp/init" "$tmp/root/init"
chmod 0755 "$tmp/root/init"
(
    cd "$tmp/root"
    find . -print0 | cpio --null -o --format=newc >"$out"
)

echo "wrote $out"
