/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/sunshine_star.h>
#include <kernel/exception_recover.h>
#include <kernel/timek.h>
#include <hal/smp.h>

#define JLOS_KERNEL_LOG_SUBSYS "sunstar"
#include <kernel/printk.h>

#define JLOS_SUNSHINE_STAR_NMI_DIVIDER  200

DEFINE_PER_CPU(uint64_t, jlos_cpu_sstar_tick_seq);
DEFINE_PER_CPU(uint64_t, jlos_cpu_sstar_nmi_count);
DEFINE_PER_CPU(uint64_t, jlos_cpu_sstar_last_seq);
DEFINE_PER_CPU(bool, jlos_cpu_sstar_armed);
DEFINE_PER_CPU(bool, jlos_cpu_sstar_reported);

void jlos_sunshine_star_tick(void)
{
    uint64_t seq = ++(*this_cpu_ptr(jlos_cpu_sstar_tick_seq));
    uint32_t cpu = jlos_hal_get_cpu_id();

    if ((seq % 500U) == 0) {
        uint64_t now = jlos_timek_get_monotonic_ns();
        printk_raw("[dbg] star cpu=%u seq=%u t=%ums\n", cpu,
            (uint32_t)seq, (uint32_t)(now / 1000000ULL));
    }
    if ((seq % 2000U) == 0) {
        printk_raw("[dbg] star dump cpu=%u\n", cpu);
        jlos_dump_stack();
    }
}

void jlos_sunshine_star_nmi_check(uintptr_t frame, uintptr_t arch_state)
{
    uint32_t cpu = jlos_hal_get_cpu_id();
    uint64_t nmi_count = ++(*this_cpu_ptr(jlos_cpu_sstar_nmi_count));
    if (nmi_count % JLOS_SUNSHINE_STAR_NMI_DIVIDER) {
        return;
    }
    uint64_t seq = *this_cpu_ptr(jlos_cpu_sstar_tick_seq);
    bool *armed = this_cpu_ptr(jlos_cpu_sstar_armed);
    if (*armed && seq == *this_cpu_ptr(jlos_cpu_sstar_last_seq)) {
        if (!*(this_cpu_ptr(jlos_cpu_sstar_reported))) {
            *this_cpu_ptr(jlos_cpu_sstar_reported) = true;
            printk_err("sstar on cpu %u, no tick within %u nmis\n", cpu, (uint32_t)JLOS_SUNSHINE_STAR_NMI_DIVIDER);
            jlos_dump_stack_from(frame);
            jlos_arch_dump_regs(arch_state);
        }
    } else {
        *this_cpu_ptr(jlos_cpu_sstar_reported) = false;
    }
    *this_cpu_ptr(jlos_cpu_sstar_last_seq) = seq;
    *armed = true;
}
