/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS_KERNEL_PREEMPT_H
#define _JLOS_KERNEL_PREEMPT_H

#include <common/types.h>

void jlos_preempt_disable(void);
void jlos_preempt_enable(void);
uint32_t jlos_preempt_count(void);

bool jlos_in_interrupt(void);
bool jlos_can_sleep(void);
void jlos_might_sleep(const char *where);
void jlos_irq_enter(void);
void jlos_irq_exit(void);

#endif
