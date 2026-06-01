/*
 *  x86 segmentation related helpers: (system-only code)
 *  TSS, interrupts, system calls, jumps and call/task gates, descriptors
 *
 *  Copyright (c) 2003 Fabrice Bellard
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "qemu/main-loop.h"
#include "cpu.h"
#include "exec/helper-proto.h"
#include "accel/tcg/cpu-ldst.h"
#include "tcg/helper-tcg.h"
#include "../seg_helper.h"

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
#include <emscripten/em_js.h>

EM_JS(void, x86_interrupt_js_stats,
      (int event, int raw_request, int pending_request, int intno), {
    const stats = globalThis.__qemuWasm64X86InterruptStats ||
      (globalThis.__qemuWasm64X86InterruptStats = {
        total: 0,
        pendingChecked: 0,
        hardDelivered: 0,
        otherDelivered: 0,
        nonePending: 0,
        recent: [],
      });
    const names = [
      'pendingChecked',
      'hardDelivered',
      'otherDelivered',
      'nonePending',
    ];
    const name = names[Number(event) | 0] || 'unknown';
    stats.total++;
    stats[name] = (stats[name] || 0) + 1;
    stats.last = {
      seq: Number(stats.total) | 0,
      event: name,
      rawRequest: Number(raw_request) | 0,
      pendingRequest: Number(pending_request) | 0,
      intno: Number(intno) | 0,
      at: Date.now(),
    };
    const env = globalThis.__qemuWasm64Env || {};
    const recentTrace = /^(1|true|on|yes)$/i.test(
      String(env.QEMU_WASM64_INPUT_RECENT_TRACE || ""));
    stats.recent.push(stats.last);
    const maxRecent = recentTrace ? 4096 : 512;
    while (stats.recent.length > maxRecent) {
      stats.recent.shift();
    }
    if (!stats.byPendingRequest) {
      stats.byPendingRequest = {};
    }
    const key = String(Number(pending_request) | 0);
    stats.byPendingRequest[key] = (stats.byPendingRequest[key] || 0) + 1;
    if ((Number(intno) | 0) >= 0) {
      if (!stats.byIntno) {
        stats.byIntno = {};
      }
      const intnoKey = String(Number(intno) | 0);
      stats.byIntno[intnoKey] = (stats.byIntno[intnoKey] || 0) + 1;
    }
});

EM_JS(void, x86_hardirq_state_js_stats,
      (int phase, int raw_request, int pending_request, int intno,
       uint32_t eip_lo, uint32_t eip_hi, uint32_t eflags, uint32_t hflags), {
    const stats = globalThis.__qemuWasm64X86InterruptStats ||
      (globalThis.__qemuWasm64X86InterruptStats = {
        total: 0,
        pendingChecked: 0,
        hardDelivered: 0,
        otherDelivered: 0,
        nonePending: 0,
        recent: [],
      });
    const phaseName = (Number(phase) | 0) === 0 ? 'before' : 'after';
    const rip = `0x${((BigInt(Number(eip_hi) >>> 0) << 32n) |
      BigInt(Number(eip_lo) >>> 0)).toString(16)}`;
    const entry = {
      seq: (stats.hardStateTotal = (stats.hardStateTotal || 0) + 1),
      phase: phaseName,
      rawRequest: Number(raw_request) | 0,
      pendingRequest: Number(pending_request) | 0,
      intno: Number(intno) | 0,
      rip,
      eflags: `0x${(Number(eflags) >>> 0).toString(16)}`,
      hflags: `0x${(Number(hflags) >>> 0).toString(16)}`,
      at: Date.now(),
    };
    stats.lastHardState = entry;
    if (!stats.hardStateRecent) {
      stats.hardStateRecent = [];
    }
    stats.hardStateRecent.push(entry);
    const env = globalThis.__qemuWasm64Env || {};
    const maxRecent = Math.max(1, Number(
      env.QEMU_WASM64_X86_IRQ_STATE_RECENT_MAX || 256) | 0);
    while (stats.hardStateRecent.length > maxRecent) {
      stats.hardStateRecent.shift();
    }
    if (!stats.hardStateByIntno) {
      stats.hardStateByIntno = {};
    }
    const intnoKey = String(Number(intno) | 0);
    const bucket = stats.hardStateByIntno[intnoKey] ||
      (stats.hardStateByIntno[intnoKey] = { before: 0, after: 0 });
    bucket[phaseName] = (bucket[phaseName] || 0) + 1;
    bucket.last = entry;
});
#else
static void x86_interrupt_js_stats(int event, int raw_request,
                                   int pending_request, int intno)
{
}

static void x86_hardirq_state_js_stats(int phase, int raw_request,
                                       int pending_request, int intno,
                                       uint32_t eip_lo, uint32_t eip_hi,
                                       uint32_t eflags, uint32_t hflags)
{
}
#endif

void helper_syscall(CPUX86State *env, int next_eip_addend)
{
    int selector;

    if (!(env->efer & MSR_EFER_SCE)) {
        raise_exception_err_ra(env, EXCP06_ILLOP, 0, GETPC());
    }
    selector = (env->star >> 32) & 0xffff;
#ifdef TARGET_X86_64
    if (env->hflags & HF_LMA_MASK) {
        int code64;

        env->regs[R_ECX] = env->eip + next_eip_addend;
        env->regs[11] = cpu_compute_eflags(env) & ~RF_MASK;

        code64 = env->hflags & HF_CS64_MASK;

        env->eflags &= ~(env->fmask | RF_MASK);
        cpu_load_eflags(env, env->eflags, 0);
        cpu_x86_load_seg_cache(env, R_CS, selector & 0xfffc,
                           0, 0xffffffff,
                               DESC_G_MASK | DESC_P_MASK |
                               DESC_S_MASK |
                               DESC_CS_MASK | DESC_R_MASK | DESC_A_MASK |
                               DESC_L_MASK);
        cpu_x86_load_seg_cache(env, R_SS, (selector + 8) & 0xfffc,
                               0, 0xffffffff,
                               DESC_G_MASK | DESC_B_MASK | DESC_P_MASK |
                               DESC_S_MASK |
                               DESC_W_MASK | DESC_A_MASK);
        if (code64) {
            env->eip = env->lstar;
        } else {
            env->eip = env->cstar;
        }
    } else
#endif
    {
        env->regs[R_ECX] = (uint32_t)(env->eip + next_eip_addend);

        env->eflags &= ~(IF_MASK | RF_MASK | VM_MASK);
        cpu_x86_load_seg_cache(env, R_CS, selector & 0xfffc,
                           0, 0xffffffff,
                               DESC_G_MASK | DESC_B_MASK | DESC_P_MASK |
                               DESC_S_MASK |
                               DESC_CS_MASK | DESC_R_MASK | DESC_A_MASK);
        cpu_x86_load_seg_cache(env, R_SS, (selector + 8) & 0xfffc,
                               0, 0xffffffff,
                               DESC_G_MASK | DESC_B_MASK | DESC_P_MASK |
                               DESC_S_MASK |
                               DESC_W_MASK | DESC_A_MASK);
        env->eip = (uint32_t)env->star;
    }
}

void handle_even_inj(CPUX86State *env, int intno, int is_int,
                     int error_code, int is_hw, int rm)
{
    CPUState *cs = env_cpu(env);
    uint32_t event_inj = x86_ldl_phys(cs, env->vm_vmcb + offsetof(struct vmcb,
                                                          control.event_inj));

    if (!(event_inj & SVM_EVTINJ_VALID)) {
        int type;

        if (is_int) {
            type = SVM_EVTINJ_TYPE_SOFT;
        } else {
            type = SVM_EVTINJ_TYPE_EXEPT;
        }
        event_inj = intno | type | SVM_EVTINJ_VALID;
        if (!rm && exception_has_error_code(intno)) {
            event_inj |= SVM_EVTINJ_VALID_ERR;
            x86_stl_phys(cs, env->vm_vmcb + offsetof(struct vmcb,
                                             control.event_inj_err),
                     error_code);
        }
        x86_stl_phys(cs,
                 env->vm_vmcb + offsetof(struct vmcb, control.event_inj),
                 event_inj);
    }
}

void x86_cpu_do_interrupt(CPUState *cs)
{
    X86CPU *cpu = X86_CPU(cs);
    CPUX86State *env = &cpu->env;

    if (cs->exception_index == EXCP_VMEXIT) {
        assert(env->old_exception == -1);
        do_vmexit(env);
    } else {
        do_interrupt_all(cpu, cs->exception_index,
                         env->exception_is_int,
                         env->error_code,
                         env->exception_next_eip, 0);
        /* successfully delivered */
        env->old_exception = -1;
    }
}

bool x86_cpu_exec_halt(CPUState *cpu)
{
    X86CPU *x86_cpu = X86_CPU(cpu);
    CPUX86State *env = &x86_cpu->env;

    if (cpu_test_interrupt(cpu, CPU_INTERRUPT_POLL)) {
        bql_lock();
        apic_poll_irq(x86_cpu->apic_state);
        cpu_reset_interrupt(cpu, CPU_INTERRUPT_POLL);
        bql_unlock();
    }

    if (!cpu_has_work(cpu)) {
        return false;
    }

    /* Complete HLT instruction.  */
    if (env->eflags & TF_MASK) {
        env->dr[6] |= DR6_BS;
        do_interrupt_all(x86_cpu, EXCP01_DB, 0, 0, env->eip, 0);
    }
    return true;
}

bool x86_need_replay_interrupt(int interrupt_request)
{
    /*
     * CPU_INTERRUPT_POLL is a virtual event which gets converted into a
     * "real" interrupt event later. It does not need to be recorded for
     * replay purposes.
     */
    return !(interrupt_request & CPU_INTERRUPT_POLL);
}

bool x86_cpu_exec_interrupt(CPUState *cs, int interrupt_request)
{
    X86CPU *cpu = X86_CPU(cs);
    CPUX86State *env = &cpu->env;
    int raw_interrupt_request = interrupt_request;
    int intno;

    interrupt_request = x86_cpu_pending_interrupt(cs, interrupt_request);
    if (!interrupt_request) {
        x86_interrupt_js_stats(3, raw_interrupt_request, 0, -1);
        return false;
    }
    x86_interrupt_js_stats(0, raw_interrupt_request, interrupt_request, -1);

    /* Don't process multiple interrupt requests in a single call.
     * This is required to make icount-driven execution deterministic.
     */
    switch (interrupt_request) {
    case CPU_INTERRUPT_POLL:
        cpu_reset_interrupt(cs, CPU_INTERRUPT_POLL);
        apic_poll_irq(cpu->apic_state);
        break;
    case CPU_INTERRUPT_SIPI:
        cpu_reset_interrupt(cs, CPU_INTERRUPT_SIPI);
        do_cpu_sipi(cpu);
        break;
    case CPU_INTERRUPT_SMI:
        cpu_svm_check_intercept_param(env, SVM_EXIT_SMI, 0, 0);
        cpu_reset_interrupt(cs, CPU_INTERRUPT_SMI);
        do_smm_enter(cpu);
        break;
    case CPU_INTERRUPT_NMI:
        cpu_svm_check_intercept_param(env, SVM_EXIT_NMI, 0, 0);
        cpu_reset_interrupt(cs, CPU_INTERRUPT_NMI);
        env->hflags2 |= HF2_NMI_MASK;
        do_interrupt_x86_hardirq(env, EXCP02_NMI, 1);
        break;
    case CPU_INTERRUPT_MCE:
        cpu_reset_interrupt(cs, CPU_INTERRUPT_MCE);
        do_interrupt_x86_hardirq(env, EXCP12_MCHK, 0);
        break;
    case CPU_INTERRUPT_HARD:
        cpu_svm_check_intercept_param(env, SVM_EXIT_INTR, 0, 0);
        cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD | CPU_INTERRUPT_VIRQ);
        intno = cpu_get_pic_interrupt(env);
        x86_interrupt_js_stats(1, raw_interrupt_request, interrupt_request,
                               intno);
        qemu_log_mask(CPU_LOG_INT,
                      "Servicing hardware INT=0x%02x\n", intno);
        {
            uint64_t rip = env->eip;
            x86_hardirq_state_js_stats(0, raw_interrupt_request,
                                       interrupt_request, intno,
                                       (uint32_t)rip, (uint32_t)(rip >> 32),
                                       (uint32_t)env->eflags,
                                       (uint32_t)env->hflags);
            do_interrupt_x86_hardirq(env, intno, 1);
            rip = env->eip;
            x86_hardirq_state_js_stats(1, raw_interrupt_request,
                                       interrupt_request, intno,
                                       (uint32_t)rip, (uint32_t)(rip >> 32),
                                       (uint32_t)env->eflags,
                                       (uint32_t)env->hflags);
        }
        break;
    case CPU_INTERRUPT_VIRQ:
        cpu_svm_check_intercept_param(env, SVM_EXIT_VINTR, 0, 0);
        intno = x86_ldl_phys(cs, env->vm_vmcb
                             + offsetof(struct vmcb, control.int_vector));
        qemu_log_mask(CPU_LOG_INT,
                      "Servicing virtual hardware INT=0x%02x\n", intno);
        do_interrupt_x86_hardirq(env, intno, 1);
        cpu_reset_interrupt(cs, CPU_INTERRUPT_VIRQ);
        env->int_ctl &= ~V_IRQ_MASK;
        break;
    }

    if (interrupt_request != CPU_INTERRUPT_HARD) {
        x86_interrupt_js_stats(2, raw_interrupt_request, interrupt_request,
                               -1);
    }

    /* Ensure that no TB jump will be modified as the program flow was changed.  */
    return true;
}

/* check if Port I/O is allowed in TSS */
void helper_check_io(CPUX86State *env, uint32_t addr, uint32_t size)
{
    uintptr_t retaddr = GETPC();
    uint32_t io_offset, val, mask;

    /* TSS must be a valid 32 bit one */
    if (!(env->tr.flags & DESC_P_MASK) ||
        ((env->tr.flags >> DESC_TYPE_SHIFT) & 0xf) != 9 ||
        env->tr.limit < 103) {
        goto fail;
    }
    io_offset = cpu_lduw_kernel_ra(env, env->tr.base + 0x66, retaddr);
    io_offset += (addr >> 3);
    /* Note: the check needs two bytes */
    if ((io_offset + 1) > env->tr.limit) {
        goto fail;
    }
    val = cpu_lduw_kernel_ra(env, env->tr.base + io_offset, retaddr);
    val >>= (addr & 7);
    mask = (1 << size) - 1;
    /* all bits must be zero to allow the I/O */
    if ((val & mask) != 0) {
    fail:
        raise_exception_err_ra(env, EXCP0D_GPF, 0, retaddr);
    }
}
