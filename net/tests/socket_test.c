/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/test.h>
#include <net/socket.h>
#include <hal/atomic.h>

#define JLOS_KERNEL_LOG_SUBSYS "t_socket"
#include <kernel/printk.h>

JLOS_TEST(socket, refcount)
{
    jlos_socket_t *s = jlos_socket_create(JLOS_SOCKET_DOMAIN_INET, JLOS_SOCKET_DGRAM, 0);
    JLOS_ASSERT_NOT_NULL(s);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 1);

    jlos_socket_get(s);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 2);

    jlos_socket_put(s);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 1);

    /* 还剩一个引用，对象必须仍然可用 */
    JLOS_TEST_EQ(jlos_socket_bind(s, 0, 0), 0);

    /* 最后一个引用释放，对象销毁；不应崩溃或重复释放 */
    jlos_socket_put(s);
    JLOS_TEST_TRUE(1);
}

JLOS_TEST(socket, create_destroy)
{
    for (int i = 0; i < 64; i++) {
        jlos_socket_t *s = jlos_socket_create(JLOS_SOCKET_DOMAIN_INET, JLOS_SOCKET_DGRAM, 0);
        JLOS_ASSERT_NOT_NULL(s);
        jlos_socket_put(s);
    }
    JLOS_TEST_TRUE(1);
}
