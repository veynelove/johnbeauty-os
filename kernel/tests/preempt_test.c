/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/test.h>
#include <kernel/preempt.h>
#include <kernel/multitask.h>
#include <hal/context.h>

#define JLOS_KERNEL_LOG_SUBSYS "t_preempt"
#include <kernel/printk.h>

static jlos_spinlock_t s_test_lock = JLOS_SPINLOCK_INIT;

JLOS_TEST(preempt, disable_enable)
{
    uint32_t base = jlos_preempt_count();

    jlos_preempt_disable();
    JLOS_TEST_EQ(jlos_preempt_count(), base + 1);

    jlos_preempt_disable();
    JLOS_TEST_EQ(jlos_preempt_count(), base + 2);

    jlos_preempt_enable();
    jlos_preempt_enable();

    JLOS_TEST_EQ(jlos_preempt_count(), base);
}

JLOS_TEST(preempt, irq_depth)
{
    JLOS_TEST_TRUE(jlos_can_sleep());

    jlos_irq_enter();
    JLOS_TEST_FALSE(jlos_can_sleep());
    JLOS_TEST_TRUE(jlos_in_interrupt());

    jlos_irq_exit();
    JLOS_TEST_TRUE(jlos_can_sleep());
    JLOS_TEST_FALSE(jlos_in_interrupt());
}

JLOS_TEST(preempt, spinlock_count)
{
    uint32_t base = jlos_preempt_count();

    jlos_spin_lock(&s_test_lock);
    JLOS_TEST_EQ(jlos_preempt_count(), base + 1);

    jlos_spin_unlock(&s_test_lock);
    JLOS_TEST_EQ(jlos_preempt_count(), base);
}

JLOS_TEST(preempt, schedule_guard)
{
    jlos_task_t *me = jlos_hal_current_task();
    if (!me) {
        return;
    }

    jlos_preempt_disable();
    jlos_task_manager_schedule(g_task_manager_ptr);
    JLOS_TEST_PTR_EQ(jlos_hal_current_task(), me);
    jlos_preempt_enable();
}
