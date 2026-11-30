/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _COMMON_TYPES_H
#define _COMMON_TYPES_H

#include <include/config.h>

typedef unsigned char               uint8_t;
typedef unsigned short              uint16_t;
typedef unsigned int                uint32_t;
typedef unsigned long long int      uint64_t;

typedef signed char                 int8_t;
typedef short                       int16_t;
typedef int                         int32_t;
typedef long long int               int64_t;

typedef const char *                string;
typedef unsigned long               size_t;
typedef unsigned long               uintptr_t;

#define JLOS_HEAP_START             ((uint8_t)(10 * 1024 * 1024))
#define JLOS_HEAP_RESERVED_SIZE     ((size_t)(10 * 1024))
#define JLOS_NET_MAX_SLOTS          65535
#define JLOS_NET_HASH_CHAIN_NUM     64

#define JLOS_NS_PER_SEC             1000'0000'00ULL
#define JLOS_NS_PER_MS              1000'000ULL
#define JLOS_NS_PER_US              1000ULL
#define JLOS_US_PER_SEC             1000'000ULL

#define BYTES_TO_BE32(x4, x3, x2, x1) \
    ((((uint32_t)(x4) & 0xFF) << 24) | \
     (((uint32_t)(x3) & 0xFF) << 16) | \
     (((uint32_t)(x2) & 0xFF) << 8)  | \
      ((uint32_t)(x1) & 0xFF))

#define JLOS_EXCEPT_CEIL(a, b)                  (((a) + (b) - 1) / (b))
#define JLOS_ARRAY_LIMIT_RANGE(idx, range)      (((idx) + 1) % (range))
#define JLOS_ALIGN_UP(addr, align)              (((addr) + (align) - 1) & ~((align) - 1))
#define JLOS_ALIGN_DOWN(addr, align)            ((uintptr_t)(addr) & ~((align) - 1))

#define offsetof(type, member)                  __builtin_offsetof(type, member)

#define container_of(ptr, type, member) ({ \
    const typeof(((type *)0)->member) *__mptr = (ptr); \
    (type *)((char *)__mptr - offsetof(type, member)); \
})

#define JLOS_CAP_UPPER(val, max)                ((val) < (max) ? (val) : (max))
#define JLOS_CAP_UPPER_SET(val, max) \
    do { \
        if ((val) > (max)) { \
            (val) = (max); \
        } \
    } while (0)

void jlos_memset(void *ptr, uint8_t value, size_t size);
void *jlos_memcpy(void *dst, const void *src, size_t size);
size_t jlos_strlcpy(char *dst, const char *src, size_t dsize);
size_t jlos_strlen(const char *s);
int jlos_strcmp(const char *a, const char *b);
int jlos_strncmp(const char *a, const char *b, size_t n);
char *jlos_strchr(const char *s, char c);
int jlos_memcmp(const void *a, const void *b, size_t n);
void *jlos_memmove(void *dst, const void *src, size_t n);

uint32_t jlos_popcount32(uint32_t x);

#endif