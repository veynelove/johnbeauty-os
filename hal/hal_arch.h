/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS_HAL_ARCH_H
#define _JLOS_HAL_ARCH_H

#include <common/types.h>

void jlos_hal_arch_init(void);
void jlos_hal_kernel_segments_init(void);
void jlos_hal_halt(void);

void jlos_hal_enable_interrupts(void);
void jlos_hal_disable_interrupts(void);

uint32_t jlos_hal_irq_save(void);
void jlos_hal_irq_restore(uint32_t flags);
bool jlos_hal_irqs_disabled(void);

void jlos_hal_cpu_relax(void);

void jlos_hal_uaccess_begin(void);
void jlos_hal_uaccess_end(void);

long jlos_hal_raw_copy_from_user(void *dst, const void *src, size_t n);
long jlos_hal_raw_copy_to_user(void *dst, const void *src, size_t n);

void jlos_hal_arch_display_register(void);
void jlos_hal_arch_display_init_fb(void);

#endif
