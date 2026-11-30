/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS_HAL_SPINLOCK_H
#define _JLOS_HAL_SPINLOCK_H

#include <common/types.h>
#include <include/config.h>
#include <hal/barrier.h>

#define JLOS_SPINLOCK_INIT  { .lock_word = { { 0, 0 } } }

#define JLOS_SPIN_TIMEOUT_SPINS 20000000

typedef struct {
    volatile uint16_t next;
    volatile uint16_t owner;
} jlos_ticket_t;

typedef union {
    jlos_ticket_t     tickets;
    volatile uint32_t value;
} jlos_lock_word_t;

#if KERNEL_CONFIG_DEBUG_SPINLOCK
typedef struct {
    volatile uint32_t   owner_cpu;
    void                *owner_task;
    uintptr_t           owner_pc;
    uintptr_t           owner_fp;
    uint64_t            acquire_ticks;
    uint32_t            irq_flag;
} jlos_spinlock_debug_t;
#endif

typedef struct {
    jlos_lock_word_t        lock_word;
#if KERNEL_CONFIG_DEBUG_SPINLOCK
    jlos_spinlock_debug_t   debug;
#endif
} jlos_spinlock_t;

extern void jlos_spinlock_init(jlos_spinlock_t *lock);
extern void jlos_spinlock_destroy(jlos_spinlock_t *lock);

extern void jlos_spin_lock(jlos_spinlock_t *lock);
extern void jlos_spin_unlock(jlos_spinlock_t *lock);

extern uint32_t jlos_spin_lock_irqsave(jlos_spinlock_t *lock);
extern void jlos_spin_unlock_irqrestore(jlos_spinlock_t *lock, uint32_t flags);

extern uint16_t jlos_arch_spin_fetch_next(jlos_spinlock_t *lock);
extern uint16_t jlos_arch_spin_load_owner(jlos_spinlock_t *lock);
extern void jlos_arch_spin_store_owner(jlos_spinlock_t *lock, uint16_t owner);
extern void jlos_arch_spin_cpu_relax(void);
extern void jlos_arch_spin_irq_save(uint32_t *flags);
extern void jlos_arch_spin_irq_restore(uint32_t flags);

#if KERNEL_CONFIG_DEBUG_SPINLOCK
extern void jlos_spinlock_timeout_report(jlos_spinlock_t *lock, uint32_t spins);
#endif

#endif
