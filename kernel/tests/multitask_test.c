/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/test.h>
#include <kernel/multitask.h>
#include <kernel/memory_manager.h>
#include <kernel/paging.h>
#include <kernel/page_frame_allocator.h>
#include <kernel/timek.h>
#include <kernel/exception_recover.h>
#include <hal/mmu.h>
#include <hal/hal.h>
#include <hal/context.h>
#include <hal/atomic.h>


#define JLOS_KERNEL_LOG_SUBSYS "t_sched"
#include <kernel/printk.h>

static jlos_task_manager_t *s_mgr;

static jlos_task_t *spawn_kernel_task(void (*fn)(void), const char *name)
{
    jlos_mmu_t *mmu = jlos_mmu_get_kernel();
    jlos_task_t *t = (jlos_task_t *)jlos_kalloc(sizeof(*t));
    if (!t) {
        return nullptr;
    }
    if (jlos_task_init(t, mmu, fn, name) < 0) {
        jlos_kfree(t);
        return nullptr;
    }
    if (!jlos_task_manager_add_task(s_mgr, t)) {
        jlos_task_free(s_mgr, t);
        return nullptr;
    }
    jlos_task_status_switch(t, JLOS_TASK_READY, 0, 0);
    return t;
}

static void reap_zombies(void)
{
    jlos_task_reap_all_zombies(s_mgr);
}

static void kernel_task_exit(void)
{
    jlos_task_t *me = jlos_task_manager_curr_task_on_tick(s_mgr);
    if (me) {
        jlos_process_exit(me, 0);
    }
}

static volatile int g_alt_a = 0, g_alt_b = 0;

static void alt_entry_a(void)
{
    for (int i = 0; i < 500; i++) {
        g_alt_a++;
        for (volatile int k = 0; k < 200; k++);
    }
    kernel_task_exit();
}

static void alt_entry_b(void)
{
    for (int i = 0; i < 500; i++) {
        g_alt_b++;
        for (volatile int k = 0; k < 200; k++);
    }
    kernel_task_exit();
}

static void fork_test_entry(void)
{
    char *argv[] = {"/fork_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/fork_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_loader_entry(void)
{
    char *argv[] = {"/hello.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/hello.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_file_test_entry(void)
{
    char *argv[] = {"/file_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/file_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_socket_test_entry(void)
{
    char *argv[] = {"/socket_echo_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/socket_echo_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_signal_test_entry(void)
{
    char *argv[] = {"/signal_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/signal_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_mmap_test_entry(void)
{
    char *argv[] = {"/mmap_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/mmap_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_nanosleep_test_entry(void)
{
    char *argv[] = {"/nanosleep_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/nanosleep_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static void ring3_fork_close_test_entry(void)
{
    char *argv[] = {"/fork_close_test.elf", nullptr};
    char *envp[] = {nullptr};
    jlos_task_t *current_task = jlos_hal_current_task();
    int ret = jlos_process_exec_elf(current_task, "/fork_close_test.elf", 1, argv, envp);
    if (ret < 0) {
        jlos_process_exit(current_task, 0);
    }
}

static volatile int g_sleep_short_done = 0;
static volatile uint32_t g_sleep_short_wake_tick = 0;

static void sleep_short_entry(void)
{
    uint32_t target = jlos_timek_get_ticks() + 50;
    jlos_task_sleep_until(g_task_manager_ptr, target);
    g_sleep_short_wake_tick = jlos_timek_get_ticks();
    g_sleep_short_done = 1;
    kernel_task_exit();
}

static volatile int g_sleep_cascade_done = 0;
static volatile uint32_t g_sleep_cascade_wake_tick = 0;

static void sleep_cascade_entry(void)
{
    uint32_t target = jlos_timek_get_ticks() + 300;
    jlos_task_sleep_until(g_task_manager_ptr, target);
    g_sleep_cascade_wake_tick = jlos_timek_get_ticks();
    g_sleep_cascade_done = 1;
    kernel_task_exit();
}

JLOS_TEST(multitask, schedule_alternation)
{
    s_mgr = g_task_manager_ptr;
    g_alt_a = 0;
    g_alt_b = 0;
    JLOS_ASSERT_NOT_NULL(spawn_kernel_task(alt_entry_a, "mt_alt_a"));
    JLOS_ASSERT_NOT_NULL(spawn_kernel_task(alt_entry_b, "mt_alt_b"));

    uint32_t t0 = jlos_timek_get_ticks();
    while (!(g_alt_a >= 500 && g_alt_b >= 500) && jlos_timek_get_ticks() - t0 < 5000) {
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_GE(g_alt_a, 500);
    JLOS_TEST_GE(g_alt_b, 500);
    reap_zombies();
}

JLOS_TEST(multitask, fork_pressure)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(fork_test_entry, "mt_fork");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_smoke)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_loader_entry, "mt_ring3");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 7)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_file)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_file_test_entry, "mt_file");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_socket)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_socket_test_entry, "mt_socket");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 8000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_signal)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_signal_test_entry, "mt_signal");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_mmap)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_mmap_test_entry, "mt_mmap");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, ring3_nanosleep)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_nanosleep_test_entry, "mt_nanosleep");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, sleep_until_short)
{
    s_mgr = g_task_manager_ptr;
    g_sleep_short_done = 0;
    uint32_t t0 = jlos_timek_get_ticks();
    JLOS_ASSERT_NOT_NULL(spawn_kernel_task(sleep_short_entry, "mt_sleep_s"));

    while (!g_sleep_short_done && jlos_timek_get_ticks() - t0 < 500) {
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(g_sleep_short_done);
    if (g_sleep_short_done) {
        JLOS_TEST_GE(g_sleep_short_wake_tick, t0 + 50);
    }
    reap_zombies();
}

JLOS_TEST(multitask, sleep_until_cascade)
{
    s_mgr = g_task_manager_ptr;
    g_sleep_cascade_done = 0;
    uint32_t t0 = jlos_timek_get_ticks();

    JLOS_ASSERT_NOT_NULL(spawn_kernel_task(sleep_cascade_entry, "mt_sleep_c"));

    while (!g_sleep_cascade_done && jlos_timek_get_ticks() - t0 < 1000) {
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(g_sleep_cascade_done);
    if (g_sleep_cascade_done) {
        JLOS_TEST_GE(g_sleep_cascade_wake_tick, t0 + 300);
    }
    reap_zombies();
}

#define STRESS_TASKS    8
#define STRESS_ITERS    500

static volatile uint32_t g_stress_count[STRESS_TASKS];
static jlos_atomic_t     g_stress_claim;

static void stress_task_entry(void)
{
    uint32_t idx = (uint32_t)jlos_atomic_inc_return(&g_stress_claim) - 1;
    if (idx >= STRESS_TASKS) {
        idx = STRESS_TASKS - 1;
    }

    for (uint32_t i = 0; i < STRESS_ITERS; i++) {
        g_stress_count[idx]++;
        jlos_task_t *me = jlos_hal_current_task();
        me->yield = true;
        jlos_task_manager_schedule(g_task_manager_ptr);
    }
    kernel_task_exit();
}

JLOS_TEST(multitask, smp_steal_stress)
{
    s_mgr = g_task_manager_ptr;
    jlos_atomic_set(&g_stress_claim, 0);
    for (uint32_t i = 0; i < STRESS_TASKS; i++) {
        g_stress_count[i] = 0;
    }

    for (uint32_t i = 0; i < STRESS_TASKS; i++) {
        JLOS_ASSERT_NOT_NULL(spawn_kernel_task(stress_task_entry, "mt_stress"));
    }

    uint32_t t0 = jlos_timek_get_ticks();
    bool all_done = false;
    while (!all_done && jlos_timek_get_ticks() - t0 < 1000) {
        all_done = true;
        for (uint32_t i = 0; i < STRESS_TASKS; i++) {
            if (g_stress_count[i] < STRESS_ITERS) {
                all_done = false;
                break;
            }
        }
        if (!all_done) {
            for (volatile int k = 0; k < 20000; k++);
        }
    }

    for (uint32_t i = 0; i < STRESS_TASKS; i++) {
        JLOS_TEST_EQ(g_stress_count[i], STRESS_ITERS);
    }
    reap_zombies();
}

JLOS_TEST(multitask, ring3_fork_close)
{
    s_mgr = g_task_manager_ptr;
    jlos_task_t *t = spawn_kernel_task(ring3_fork_close_test_entry, "mt_fork_close");
    JLOS_ASSERT_NOT_NULL(t);
    uint32_t pid = t->pid;
    int exited = 0;

    uint32_t t0 = jlos_timek_get_ticks();
    while (!exited && jlos_timek_get_ticks() - t0 < 5000) {
        if (jlos_task_check_zombie_exit(s_mgr, pid, 42)) {
            exited = 1;
        }
        for (volatile int k = 0; k < 20000; k++);
    }
    JLOS_TEST_TRUE(exited);
    reap_zombies();
}

JLOS_TEST(multitask, dump_stack)
{
    jlos_dump_stack();
    JLOS_TEST_TRUE(1);
}

static void reap_batch_entry(void)
{
    kernel_task_exit();
}

JLOS_TEST(multitask, reap_batch_returns_to_baseline)
{
    s_mgr = g_task_manager_ptr;
    uint32_t base = s_mgr->num_tasks;

    for (int i = 0; i < 8; i++) {
        JLOS_ASSERT_NOT_NULL(spawn_kernel_task(reap_batch_entry, "mt_reap_batch"));
    }

    uint32_t t0 = jlos_timek_get_ticks();
    while (s_mgr->num_tasks > base && jlos_timek_get_ticks() - t0 < 500) {
        jlos_task_reap_all_zombies(s_mgr);
        for (volatile int k = 0; k < 1000; k++);
    }
    JLOS_TEST_EQ(s_mgr->num_tasks, base);
}
