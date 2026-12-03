/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/test.h>
#include <kernel/multitask.h>
#include <kernel/memory_manager.h>
#include <fs/vfs.h>
#include <net/socket.h>
#include <hal/atomic.h>

#define JLOS_KERNEL_LOG_SUBSYS "t_fd"
#include <kernel/printk.h>

static jlos_vfs_file_t *fake_file_create(void)
{
    jlos_vfs_file_t *f = (jlos_vfs_file_t *)jlos_kalloc(sizeof(*f));
    if (!f) {
        return nullptr;
    }
    jlos_memset(f, 0, sizeof(*f));
    jlos_atomic_set(&f->ref_count, 1);
    return f;
}

JLOS_TEST(fd, object_refcount)
{
    /* 合成 file：get/put 只动引用计数 */
    jlos_vfs_file_t *f = fake_file_create();
    JLOS_ASSERT_NOT_NULL(f);
    jlos_vfs_file_get(f);
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 2);
    jlos_vfs_file_put(f);
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 1);
    jlos_vfs_file_put(f);       /* 释放 */

    jlos_socket_t *s = jlos_socket_create(JLOS_SOCKET_DOMAIN_INET, JLOS_SOCKET_DGRAM, 0);
    JLOS_ASSERT_NOT_NULL(s);
    jlos_socket_get(s);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 2);
    jlos_socket_put(s);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 1);
    JLOS_TEST_EQ(jlos_socket_bind(s, 0, 0), 0);
    jlos_socket_put(s);
    JLOS_TEST_TRUE(1);
}

JLOS_TEST(fd, table_put_dispatch)
{
    jlos_task_t *fake = (jlos_task_t *)jlos_kalloc(sizeof(*fake));
    JLOS_ASSERT_NOT_NULL(fake);
    jlos_memset(fake, 0, sizeof(*fake));
    fake->fds = (jlos_task_fd_t *)jlos_kalloc(sizeof(jlos_task_fd_t) * JLOS_TASK_FDS_NUM);
    JLOS_ASSERT_NOT_NULL(fake->fds);
    jlos_memset(fake->fds, 0, sizeof(jlos_task_fd_t) * JLOS_TASK_FDS_NUM);

    jlos_vfs_file_t *f = fake_file_create();
    JLOS_ASSERT_NOT_NULL(f);
    jlos_vfs_file_get(f);       /* 模拟 fork 增加引用，ref = 2 */
    fake->fds[3].type = JLOS_TASK_FD_FILE;
    fake->fds[3].obj = f;

    jlos_socket_t *s = jlos_socket_create(JLOS_SOCKET_DOMAIN_INET, JLOS_SOCKET_DGRAM, 0);
    JLOS_ASSERT_NOT_NULL(s);
    jlos_socket_get(s);         /* 模拟 fork 增加引用，ref = 2 */
    fake->fds[4].type = JLOS_TASK_FD_NET_SOCKET;
    fake->fds[4].obj = s;

    jlos_task_fd_table_put(fake);

    /* 退出只应减引用，不应释放父进程仍持有的对象 */
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 1);
    JLOS_TEST_EQ(jlos_atomic_read(&s->ref_count), 1);
    JLOS_TEST_EQ(fake->fds[3].type, JLOS_TASK_FD_UNUSED);
    JLOS_TEST_EQ(fake->fds[4].type, JLOS_TASK_FD_UNUSED);
    JLOS_TEST_NULL(fake->fds[3].obj);
    JLOS_TEST_NULL(fake->fds[4].obj);

    /* 幂等：再调用一次不应重复释放 */
    jlos_task_fd_table_put(fake);

    jlos_vfs_file_put(f);
    jlos_socket_put(s);
    jlos_kfree(fake->fds);
    jlos_kfree(fake);
    JLOS_TEST_TRUE(1);
}
