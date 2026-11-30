/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS_KERNEL_SUNSHINE_STAR_H
#define _JLOS_KERNEL_SUNSHINE_STAR_H

#include <common/types.h>

void jlos_sunshine_star_tick(void);
void jlos_sunshine_star_nmi_check(uintptr_t frame, uintptr_t arch_state);

#endif
