/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <arch/x86/nmi.h>
#include <arch/x86/cpu_state.h>
#include <kernel/sunshine_star.h>

void jlos_arch_nmi_handler(uintptr_t arch_state)
{
    const jlos_x86_regs_t *r = (const jlos_x86_regs_t *)arch_state;

#ifdef CONFIG_X86_64
    jlos_sunshine_star_nmi_check((uintptr_t)r->rbp, arch_state);
#else
    jlos_sunshine_star_nmi_check((uintptr_t)r->ebp, arch_state);
#endif
}
