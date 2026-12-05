/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/sync.h>
#include <include/config.h>
#include <hal/smp.h>
#include <hal/context.h>
#include <kernel/timek.h>
#include <kernel/multitask.h>
#include <kernel/exception_recover.h>
#include <kernel/preempt.h>

#define JLOS_KERNEL_LOG_SUBSYS "sync"
#include <kernel/printk.h>

extern jlos_task_manager_t *g_task_manager_ptr;

static bool s_spinlock_null_warned = false;

static void jlos_spinlock_null_warn(void)
{
    if (!s_spinlock_null_warned) {
        s_spinlock_null_warned = true;
        printk_raw("spinlock null\n");
    }
}

void jlos_spinlock_init(jlos_spinlock_t *lock)
{
    if (!lock) {
        return;
    }
    lock->lock_word.value = 0;
}

void jlos_spinlock_destroy(jlos_spinlock_t *lock)
{
    if (!lock) {
        return;
    }
    lock->lock_word.value = 0;
}

#if KERNEL_CONFIG_DEBUG_SPINLOCK
static void jlos_spin_debug_acquire(jlos_spinlock_t *lock, uint32_t irq_flag, uintptr_t pc)
{
    if (!jlos_smp_percpu_ready()) {
        return;
    }
    lock->debug.owner_cpu      = jlos_hal_get_cpu_id();
    lock->debug.owner_task     = jlos_hal_current_task();
    lock->debug.owner_pc       = pc;
    lock->debug.owner_fp       = jlos_arch_read_frame_pointer();
    lock->debug.acquire_ticks = jlos_timek_get_ticks();
    lock->debug.irq_flag       = irq_flag;
}
#endif

static void jlos_spin_acquire(jlos_spinlock_t *lock, uint32_t irq_flag)
{
    uint16_t my_ticket = jlos_arch_spin_fetch_next(lock);
#if KERNEL_CONFIG_DEBUG_SPINLOCK
    uint32_t spins = 0;
#endif
    while (jlos_arch_spin_load_owner(lock) != my_ticket) {
        jlos_arch_spin_cpu_relax();
#if KERNEL_CONFIG_DEBUG_SPINLOCK
        spins++;
        if (spins >= JLOS_SPIN_TIMEOUT_SPINS) {
            jlos_spinlock_timeout_report(lock, spins);
            spins = 0;
        }
#endif
    }
    jlos_mb();
#if KERNEL_CONFIG_DEBUG_SPINLOCK
    jlos_spin_debug_acquire(lock, irq_flag, (uintptr_t)__builtin_return_address(0));
#else
    (void)irq_flag;
#endif
}

static void jlos_spin_release(jlos_spinlock_t *lock)
{
    jlos_mb();
#if KERNEL_CONFIG_DEBUG_SPINLOCK
    lock->debug.owner_task = nullptr;
#endif
    jlos_arch_spin_store_owner(lock, lock->lock_word.tickets.owner + 1);
}

void jlos_spin_lock(jlos_spinlock_t *lock)
{
    if (!lock) {
        jlos_spinlock_null_warn();
        return;
    }
    jlos_preempt_disable();
    jlos_spin_acquire(lock, 0);
}

void jlos_spin_unlock(jlos_spinlock_t *lock)
{
    if (!lock) {
        return;
    }
    jlos_spin_release(lock);
    jlos_preempt_enable();
}

uint32_t jlos_spin_lock_irqsave(jlos_spinlock_t *lock)
{
    if (!lock) {
        jlos_spinlock_null_warn();
        return 0;
    }
    uint32_t flags;
    jlos_arch_spin_irq_save(&flags);
    jlos_preempt_disable();
    jlos_spin_acquire(lock, 1);
    return flags;
}

void jlos_spin_unlock_irqrestore(jlos_spinlock_t *lock, uint32_t flags)
{
    if (!lock) {
        return;
    }
    jlos_spin_release(lock);
    jlos_arch_spin_irq_restore(flags);
    jlos_preempt_enable();
}

#if KERNEL_CONFIG_DEBUG_SPINLOCK
void jlos_spinlock_timeout_report(jlos_spinlock_t *lock, uint32_t spins)
{
    jlos_task_t *owner = (jlos_task_t *)lock->debug.owner_task;
    uint64_t now = jlos_timek_get_ticks();

    printk_raw("spinlock timeout: lock=%p spins=%u\n", (void *)lock, spins);
    if (!lock->debug.owner_task) {
        printk_raw("  no owner recorded, waiting for ticket owner=%u\n", lock->lock_word.tickets.owner);
        return;
    }
    printk_raw("  owner cpu=%u task=%s pc=0x%lx held_ticks=%llu irq=%u\n",
               lock->debug.owner_cpu, owner->name, (unsigned long)lock->debug.owner_pc,
               (unsigned long long)(now - lock->debug.acquire_ticks), lock->debug.irq_flag);
    jlos_dump_stack_from(lock->debug.owner_fp);
}
#endif

static void wait_enqueue(jlos_list_head_t *q, jlos_task_t *task)
{
    jlos_list_add_tail(&task->wait_node, q);
}

static jlos_task_t *wait_dequeue(jlos_list_head_t *q)
{
    if (jlos_list_empty(q)) {
        return nullptr;
    }
    jlos_task_t *task = container_of(q->next, jlos_task_t, wait_node);
    jlos_list_del_init(&task->wait_node);
    return task;
}

void jlos_semaphore_init(jlos_semaphore_t *sem, int32_t init_count)
{
    sem->resource_count = init_count;
    jlos_list_init(&sem->wait_queue);
    jlos_spinlock_init(&sem->lock);
}

void jlos_semaphore_wait(jlos_semaphore_t *sem)
{
    if (!jlos_can_sleep()) {
        jlos_might_sleep("semaphore_wait");
        return;
    }
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&sem->lock);
    sem->resource_count--;
    if (sem->resource_count >= 0) {
        jlos_spin_unlock_irqrestore(&sem->lock, flags);
        return;
    }
    wait_enqueue(&sem->wait_queue, current_task);

    jlos_task_status_switch(current_task, JLOS_TASK_BLOCKED, 0, 0);
    jlos_spin_unlock_irqrestore(&sem->lock, flags);
    jlos_task_manager_schedule(g_task_manager_ptr);
}

void jlos_semaphore_post(jlos_semaphore_t *sem)
{
    uint32_t flags = jlos_spin_lock_irqsave(&sem->lock);
    sem->resource_count++;
    if (sem->resource_count > 0) {
        jlos_spin_unlock_irqrestore(&sem->lock, flags);
        return;
    }
    jlos_task_t *wait = wait_dequeue(&sem->wait_queue);
    if (wait && wait->status == JLOS_TASK_BLOCKED) {
        jlos_task_wakeup(wait);
    }
    jlos_spin_unlock_irqrestore(&sem->lock, flags);
}

void jlos_mutex_init(jlos_mutex_t *mutex)
{
    mutex->locked = 0;
    mutex->owner = nullptr;
    mutex->recursion = 0;
    jlos_list_init(&mutex->wait_queue);
    jlos_spinlock_init(&mutex->lock);
}

void jlos_mutex_lock(jlos_mutex_t *mutex)
{
    if (!jlos_can_sleep()) {
        jlos_might_sleep("mutex_lock");
        return;
    }
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&mutex->lock);
    if (mutex->owner == current_task) {
        mutex->recursion++;
        jlos_spin_unlock_irqrestore(&mutex->lock, flags);
        return;
    }
    if (!mutex->locked) {
        mutex->locked = 1;
        mutex->owner = current_task;
        mutex->recursion = 1;
        jlos_spin_unlock_irqrestore(&mutex->lock, flags);
        return;
    }
    wait_enqueue(&mutex->wait_queue, current_task);
    
    jlos_task_status_switch(current_task, JLOS_TASK_BLOCKED, 0, 0);
    jlos_spin_unlock_irqrestore(&mutex->lock, flags);
    jlos_task_manager_schedule(g_task_manager_ptr);
}

void jlos_mutex_unlock(jlos_mutex_t *mutex)
{
    uint32_t flags = jlos_spin_lock_irqsave(&mutex->lock);
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || mutex->owner != current_task) {
        jlos_spin_unlock_irqrestore(&mutex->lock, flags);
        return;
    }
    mutex->recursion--;
    if (mutex->recursion > 0) {
        jlos_spin_unlock_irqrestore(&mutex->lock, flags);
        return;
    }
    mutex->owner = nullptr;
    mutex->locked = 0;
    jlos_task_t *wait = wait_dequeue(&mutex->wait_queue);
    if (wait && wait->status == JLOS_TASK_BLOCKED) {
        mutex->locked = 1;
        mutex->owner = wait;
        mutex->recursion = 1;
        jlos_task_wakeup(wait);
    }
    jlos_spin_unlock_irqrestore(&mutex->lock, flags);
}

void jlos_cond_init(jlos_cond_t *cond)
{
    jlos_list_init(&cond->wait_queue);
    jlos_spinlock_init(&cond->lock);
}

void jlos_cond_wait(jlos_cond_t *cond, jlos_mutex_t *mutex)
{
    if (!jlos_can_sleep()) {
        jlos_might_sleep("cond_wait");
        return;
    }
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&cond->lock);
    wait_enqueue(&cond->wait_queue, current_task);

    jlos_task_status_switch(current_task, JLOS_TASK_BLOCKED, 0, 0);
    jlos_spin_unlock_irqrestore(&cond->lock, flags);
    jlos_mutex_unlock(mutex);
    jlos_task_manager_schedule(g_task_manager_ptr);
    jlos_mutex_lock(mutex);
}

void jlos_cond_signal(jlos_cond_t *cond)
{
    uint32_t flags = jlos_spin_lock_irqsave(&cond->lock);
    jlos_task_t *wait = wait_dequeue(&cond->wait_queue);
    if (wait && wait->status == JLOS_TASK_BLOCKED) {
        jlos_task_wakeup(wait);
    }
    jlos_spin_unlock_irqrestore(&cond->lock, flags);
}

void jlos_cond_broadcast(jlos_cond_t *cond)
{
    uint32_t flags = jlos_spin_lock_irqsave(&cond->lock);
    jlos_task_t *wait = nullptr;
    while ((wait = wait_dequeue(&cond->wait_queue))) {
        if (wait->status == JLOS_TASK_BLOCKED) {
            jlos_task_wakeup(wait);
        }
    }
    jlos_spin_unlock_irqrestore(&cond->lock, flags);
}
