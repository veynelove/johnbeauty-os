/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/kallsyms.h>
#include <dsa/search.h>

#define JLOS_KERNEL_LOG_SUBSYS "ksym"
#include <kernel/printk.h>

extern const uintptr_t      jlos_kallsyms_addresses[];
extern const char *const    jlos_kallsyms_names[];
extern const uint32_t       jlos_kallsyms_count;

static int jlos_kallsyms_cmp(const void *key, const void *elem)
{
    uintptr_t address = *(const uintptr_t *)key;
    uintptr_t entry = *(const uintptr_t *)elem;
    if (address < entry) {
        return -1;
    }
    if (address > entry) {
        return 1;
    }
    return 0;
}

bool jlos_kallsyms_lookup(uintptr_t address, jlos_kallsyms_symbol_t *symbol)
{
    if (jlos_kallsyms_count == 0) {
        return false;
    }
    uintptr_t *found =
        (uintptr_t *)jlos_upper_bound(&address, jlos_kallsyms_addresses, jlos_kallsyms_count, sizeof(uintptr_t), jlos_kallsyms_cmp);
    if (found == jlos_kallsyms_addresses) {
        return false;
    }
    uintptr_t index = (uintptr_t)(found - jlos_kallsyms_addresses) - 1;
    symbol->name = jlos_kallsyms_names[index];
    symbol->offset = address - jlos_kallsyms_addresses[index];
    return true;
}

void jlos_kallsyms_print(uintptr_t address)
{
    jlos_kallsyms_symbol_t symbol;
    if (!jlos_kallsyms_lookup(address, &symbol)) {
#if defined(CONFIG_X86_64) || defined(CONFIG_ARM64)
        printk_raw("unknown 0x%x%08x\n", (uint32_t)(address >> 32), (uint32_t)address);
#else
        printk_raw("unknown 0x%x\n", (uint32_t)address);
#endif
        return;
    }
    if (symbol.offset) {
        printk_raw("%s + 0x%x\n", symbol.name, (uint32_t)symbol.offset);
    } else {
        printk_raw("%s\n", symbol.name);
    }
}
