/*
 * QEMU TCG dedicated browser worker vCPU implementation
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef TCG_ACCEL_OPS_BROWSER_H
#define TCG_ACCEL_OPS_BROWSER_H

#include "system/cpus.h"

void browser_tcg_start_vcpu_thread(CPUState *cpu);
void browser_tcg_kick_vcpu_thread(CPUState *cpu);

#endif /* TCG_ACCEL_OPS_BROWSER_H */
