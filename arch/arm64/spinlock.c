/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hal/spinlock.h>

static inline uint16_t jlos_arm64_fetch_add16(volatile uint16_t *p, uint16_t val)
{
    uint16_t old, tmp;
    __asm__ __volatile__(
        "1: ldaxrh %w[old], [%[p]]\n"
        "   add %w[old], %w[old], %w[val]\n"
        "   stxrh %w[tmp], %w[old], [%[p]]\n"
        "   cbnz %w[tmp], 1b\n"
        : [old] "=&r"(old), [tmp] "=&r"(tmp)
        : [p] "r"(p), [val] "r"(val)
        : "memory");
    return old - val;
}

static inline uint16_t jlos_arm64_load_acquire16(volatile uint16_t *p)
{
    uint16_t v;
    __asm__ __volatile__(
        "ldarh %w[v], [%[p]]"
        : [v] "=r"(v)
        : [p] "r"(p)
        : "memory");
    return v;
}

static inline void jlos_arm64_store_release16(volatile uint16_t *p, uint16_t val)
{
    __asm__ __volatile__(
        "stlrh %w[v], [%[p]]"
        :: [p] "r"(p), [v] "r"(val)
        : "memory");
}

uint16_t jlos_arch_spin_fetch_next(jlos_spinlock_t *lock)
{
    return jlos_arm64_fetch_add16(&lock->lock_word.tickets.next, 1);
}

uint16_t jlos_arch_spin_load_owner(jlos_spinlock_t *lock)
{
    return jlos_arm64_load_acquire16(&lock->lock_word.tickets.owner);
}

void jlos_arch_spin_store_owner(jlos_spinlock_t *lock, uint16_t owner)
{
    jlos_arm64_store_release16(&lock->lock_word.tickets.owner, owner);
}

void jlos_arch_spin_cpu_relax(void)
{
    __asm__ __volatile__("yield" ::: "memory");
}

void jlos_arch_spin_irq_save(uint32_t *flags)
{
    uintptr_t daif;
    __asm__ __volatile__("mrs %0, daif" : "=r"(daif));
    __asm__ __volatile__("msr daifset, #2" ::: "memory");
    *flags = (uint32_t)daif;
}

void jlos_arch_spin_irq_restore(uint32_t flags)
{
    uintptr_t daif = (uintptr_t)flags;
    __asm__ __volatile__("msr daif, %0" :: "r"(daif) : "memory");
}
