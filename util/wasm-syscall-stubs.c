/*
 * Emscripten syscall shims for the browser build.
 *
 * Emscripten provides weak libc syscall stubs for these calls.  Some of them
 * already return the harmless result QEMU needs, but debug builds print a
 * warning on every call.  Browser GUI workloads call madvise/mprotect often
 * enough that the repeated console writes become visible noise and overhead.
 */

#include "qemu/osdep.h"

#include <emscripten/stack.h>
#include <syscall_arch.h>
#include <sys/resource.h>

void qemu_wasm_syscall_stubs_link_anchor(void);

void qemu_wasm_syscall_stubs_link_anchor(void)
{
}

int __syscall_madvise(intptr_t addr, size_t length, int advice)
{
    return 0;
}

int __syscall_mprotect(size_t addr, size_t length, int prot)
{
    return 0;
}

int __syscall_prlimit64(int pid, int resource,
                        intptr_t new_limit, intptr_t old_limit)
{
    struct rlimit *old = (struct rlimit *)old_limit;

    if (new_limit) {
        return -EPERM;
    }

    if (!old) {
        return 0;
    }

    if (resource == RLIMIT_NOFILE) {
        old->rlim_cur = 4096;
        old->rlim_max = 4096;
    } else if (resource == RLIMIT_STACK) {
        uintptr_t end = emscripten_stack_get_end();
        uintptr_t base = emscripten_stack_get_base();

        old->rlim_cur = base - end;
        old->rlim_max = base - end;
    } else {
        old->rlim_cur = RLIM_INFINITY;
        old->rlim_max = RLIM_INFINITY;
    }

    return 0;
}

int __syscall_pipe2(intptr_t fds, int flags)
{
    return -ENOSYS;
}
