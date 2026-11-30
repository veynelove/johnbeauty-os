/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hal/spinlock.h>

uint16_t jlos_arch_spin_fetch_next(jlos_spinlock_t *lock)
{
    uint16_t my_ticket;
    __asm__ __volatile__(
        "movw $1, %%ax\n\t"
        "lock xaddw %%ax, %1\n\t"
        : "=a"(my_ticket), "+m"(lock->lock_word.tickets.next)
        : : "memory"
    );
    return my_ticket;
}

uint16_t jlos_arch_spin_load_owner(jlos_spinlock_t *lock)
{
    return lock->lock_word.tickets.owner;
}

void jlos_arch_spin_store_owner(jlos_spinlock_t *lock, uint16_t owner)
{
    lock->lock_word.tickets.owner = owner;
}

void jlos_arch_spin_cpu_relax(void)
{
    __asm__ __volatile__("pause" ::: "memory");
}

void jlos_arch_spin_irq_save(uint32_t *flags)
{
#ifdef CONFIG_X86_64
    uint64_t tmp;
    __asm__ __volatile__("pushfq; popq %0; cli" : "=r"(tmp) :: "memory");
    *flags = (uint32_t)tmp;
#else
    __asm__ __volatile__("pushf; pop %0; cli" : "=r"(*flags) :: "memory");
#endif
}

void jlos_arch_spin_irq_restore(uint32_t flags)
{
#ifdef CONFIG_X86_64
    __asm__ __volatile__("pushq %0; popfq" :: "r"((uint64_t)flags) : "memory", "cc");
#else
    __asm__ __volatile__("push %0; popf" :: "r"(flags) : "memory", "cc");
#endif
}
