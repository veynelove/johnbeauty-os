/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hal/smp.h>
#include <arch/x86/smp.h>
#include <arch/x86/lapic.h>
#include <arch/x86/acpi.h>
#include <kernel/page_frame_allocator.h>

#define JLOS_KERNEL_LOG_SUBSYS "smp"
#include <kernel/printk.h>

extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack[];
extern uint8_t __per_cpu_start[];
extern uint8_t __per_cpu_end[];

DEFINE_PER_CPU(uint32_t,       jlos_cpu_id);
DEFINE_PER_CPU(uint32_t,       jlos_cpu_lapic_id);
DEFINE_PER_CPU(void *,         jlos_cpu_lapic_base);
DEFINE_PER_CPU(jlos_mmu_t,     jlos_cpu_gdt);
DEFINE_PER_CPU(jlos_x86_tss_t, jlos_cpu_tss);
DEFINE_PER_CPU(void *,         jlos_cpu_kernel_stack);
DEFINE_PER_CPU(void *,         jlos_cpu_kernel_stack_bottom);
DEFINE_PER_CPU(uint32_t,       jlos_cpu_kernel_stack_size);
DEFINE_PER_CPU(bool,           jlos_cpu_online);
DEFINE_PER_CPU(uintptr_t,    jlos_cpu_tlb_flush_va);
DEFINE_PER_CPU(bool,           jlos_cpu_tlb_flush_done);
DEFINE_PER_CPU(bool,           jlos_cpu_need_resched);

static uintptr_t s_per_cpu_offsets[JLOS_MAX_CPUS];
static uint32_t s_num_cpus = 1;
static uint32_t s_cpu_apic_ids[JLOS_MAX_CPUS];

static bool s_percpu_ready = false;

bool jlos_smp_percpu_ready(void)
{
    return s_percpu_ready;
}

void jlos_smp_init(void)
{
    jlos_memset(s_per_cpu_offsets, 0, sizeof(s_per_cpu_offsets));
    s_per_cpu_offsets[0] = 0;

    jlos_cpu_id = 0;
    jlos_cpu_online = true;
    jlos_cpu_kernel_stack = kernel_stack;
    jlos_cpu_kernel_stack_bottom = kernel_stack_bottom;
    jlos_cpu_kernel_stack_size = (uint32_t)(kernel_stack - kernel_stack_bottom);
    s_percpu_ready = true;
}

uint32_t jlos_hal_get_cpu_id(void)
{
    return this_cpu_read(jlos_cpu_id);
}

uint32_t jlos_hal_num_cpus(void)
{
    return s_num_cpus;
}

uintptr_t jlos_smp_per_cpu_offset(uint32_t cpu)
{
    if (cpu >= JLOS_MAX_CPUS) {
        return 0;
    }
    return s_per_cpu_offsets[cpu];
}

void jlos_arch_smp_set_num_cpus(uint32_t n)
{
    if (n > JLOS_MAX_CPUS) {
        n = JLOS_MAX_CPUS;
    }
    s_num_cpus = n;
}

void jlos_arch_smp_set_cpu_apic_id(uint32_t cpu, uint32_t apic_id)
{
    if (cpu >= JLOS_MAX_CPUS) {
        return;
    }
    s_cpu_apic_ids[cpu] = apic_id;
}

uint32_t jlos_arch_smp_cpu_apic_id(uint32_t cpu)
{
    if (cpu >= JLOS_MAX_CPUS) {
        return 0;
    }
    return s_cpu_apic_ids[cpu];
}

static void jlos_smp_alloc_percpu_areas(void)
{
    uint32_t size = (uint32_t)(__per_cpu_end - __per_cpu_start);
    uint32_t num_frames = JLOS_EXCEPT_CEIL(size, JLOS_PAGE_SIZE);
    for (uint32_t cpu = 1; cpu < s_num_cpus; cpu++) {
        void *area = jlos_page_frame_alloc_n(num_frames);
        if (!area) {
            printk_err("percpu area alloc failed for cpu %u\n", cpu);
            continue;
        }
        jlos_memset(area, 0, num_frames * JLOS_PAGE_SIZE);
        s_per_cpu_offsets[cpu] = (uintptr_t)((uint8_t *)area - __per_cpu_start);
    }
}

void jlos_smp_setup_percpu(void)
{
    jlos_acpi_scan_cpus();
    jlos_smp_alloc_percpu_areas();
}

bool jlos_hal_need_resched(void)
{
    return this_cpu_read(jlos_cpu_need_resched);
}

void jlos_hal_set_need_resched(bool val)
{
    this_cpu_write(jlos_cpu_need_resched, val);
}

void jlos_hal_set_need_resched_on(uint32_t cpu, bool val)
{
    per_cpu_write_cpu(jlos_cpu_need_resched, cpu, val);
    if (cpu != jlos_hal_get_cpu_id()) {
        jlos_arch_smp_send_ipi(cpu, JLOS_ARCH_IPI_RESCHEDULE_VECTOR);
    }
}
