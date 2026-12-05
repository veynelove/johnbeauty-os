/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/preempt.h>
#include <kernel/multitask.h>
#include <hal/atomic.h>
#include <hal/barrier.h>
#include <hal/context.h>
#include <hal/hal_arch.h>
#include <hal/smp.h>

#define JLOS_KERNEL_LOG_SUBSYS "preempt"
#include <kernel/printk.h>

static jlos_atomic_t s_might_sleep_warned = JLOS_ATOMIC_INIT(0);

void jlos_preempt_disable(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return;
    }
    task->preempt_count++;
    jlos_barrier();
}

void jlos_preempt_enable(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return;
    }
    if (task->preempt_count == 0) {
        printk_err("preempt underflow pid = %u, name = %s\n", task->pid, task->name);
        return;
    }
    task->preempt_count--;
    jlos_barrier();
    if (task->preempt_count || task->in_schedule || jlos_in_interrupt() || jlos_hal_irqs_disabled()) {
        return;
    }
    if (task->status != JLOS_TASK_RUNNING || !jlos_hal_need_resched()) {
        return;
    }
    if (g_task_manager_ptr) {
        jlos_task_manager_schedule(g_task_manager_ptr);
    }
}

uint32_t jlos_preempt_count(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    return task ? task->preempt_count : 0;
}

bool jlos_in_interrupt(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    return task ? (task->irq_depth > 0) : false;
}

bool jlos_can_sleep(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return false;
    }
    return task->preempt_count == 0 && task->irq_depth == 0 && !task->in_schedule;
}

void jlos_might_sleep(const char *where)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return;
    }
    if (jlos_can_sleep()) {
        return;
    }
    if (jlos_atomic_xchg(&s_might_sleep_warned, 1)) {
        return;
    }
    printk_err("might_sleep in atomic: %s, pid = %u, preempt = %u, irq = %u, sched = %u\n",
        where ? where : "?", task->pid, task->preempt_count, task->irq_depth, task->in_schedule ? 1U : 0U);
}

void jlos_irq_enter(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return;
    }
    task->irq_depth++;
    jlos_barrier();
}

void jlos_irq_exit(void)
{
    jlos_task_t *task = jlos_hal_current_task();
    if (!task) {
        return;
    }
    if (task->irq_depth == 0) {
        printk_err("irq_depth underflow pid = %u, name = %s\n", task->pid, task->name);
        return;
    }
    task->irq_depth--;
    jlos_barrier();
}
