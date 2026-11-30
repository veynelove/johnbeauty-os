/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS_KERNEL_KALLSYMS_H
#define _JLOS_KERNEL_KALLSYMS_H

#include <common/types.h>

typedef struct {
    const char  *name;
    uintptr_t   offset;
} jlos_kallsyms_symbol_t;

bool jlos_kallsyms_lookup(uintptr_t address, jlos_kallsyms_symbol_t *symbol);
void jlos_kallsyms_print(uintptr_t address);

#endif
