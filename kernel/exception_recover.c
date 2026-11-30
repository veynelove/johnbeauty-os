/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/exception_recover.h>
#include <kernel/initcall.h>
#include <kernel/kallsyms.h>
#include <kernel/multitask.h>
#include <dsa/search.h>
#include <dsa/sort.h>

#define JLOS_KERNEL_LOG_SUBSYS "excr"
#include <kernel/printk.h>

static int jlos_extable_order_cmp(const void *a, const void *b)
{
    uintptr_t ia = ((const jlos_er_extable_entry_t *)a)->insn;
    uintptr_t ib = ((const jlos_er_extable_entry_t *)b)->insn;
    if (ia < ib) {
        return -1;
    }
    if (ia > ib) {
        return 1;
    }
    return 0;
}

static void jlos_extable_sort_init(void)
{
    jlos_heap_sort(__start_ex_table, JLOS_ER_EXTABLE_SIZE, sizeof(jlos_er_extable_entry_t), jlos_extable_order_cmp);
}

static int jlos_extable_cmp(const void *key, const void *elem)
{
    uintptr_t k = *(const uintptr_t *)key;
    uintptr_t e = ((const jlos_er_extable_entry_t *)elem)->insn;
    if (k < e) {
        return -1;
    }
    if (k > e) {
        return 1;
    }
    return 0;
}

static uint32_t jlos_stack_walk(uintptr_t fp, uintptr_t *frames, uint32_t max_frames)
{
    uint32_t count = 0;
    jlos_task_t *task = jlos_hal_current_task();
    uintptr_t stack_low = task ? (uintptr_t)task->stack : 0;
    uintptr_t stack_high = task ? (uintptr_t)task->stack + task->stack_size : 0;
    while (count < max_frames) {
        if (fp == 0 || (fp & (sizeof(uintptr_t) - 1))) {
            break;
        }
        if (stack_low && (fp < stack_low || fp + 2 * sizeof(uintptr_t) > stack_high)) {
            break;
        }
        uintptr_t ret = ((const uintptr_t *)fp)[1];
        uintptr_t next = ((const uintptr_t *)fp)[0];
        if (ret == 0) {
            break;
        }
        frames[count++] = ret;
        if (next <= fp) {
            break;
        }
        fp = next;
    }
    return count;
}

uintptr_t jlos_er_extable_lookup(uintptr_t fault_insn)
{
    jlos_er_extable_entry_t *e = jlos_bsearch(&fault_insn, __start_ex_table, JLOS_ER_EXTABLE_SIZE, sizeof(jlos_er_extable_entry_t), jlos_extable_cmp);
    return e ? e->fixup : 0;
}

void jlos_dump_stack_from(uintptr_t frame)
{
    uintptr_t frames[JLOS_STACKTRACE_MAX_FRAMES];
    uint32_t count = jlos_stack_walk(frame, frames, JLOS_STACKTRACE_MAX_FRAMES);

    printk_raw("--- stack trace ---\n");
    for (uint32_t i = 0; i < count; i++) {
        jlos_kallsyms_print(frames[i]);
    }
}

void jlos_dump_stack(void)
{
    jlos_dump_stack_from(jlos_arch_read_frame_pointer());
}

JLOS_INITCALL(JLOS_INITCALL_CORE, jlos_extable_sort_init);
