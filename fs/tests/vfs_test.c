/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <kernel/test.h>
#include <fs/vfs.h>
#include <hal/atomic.h>

#define JLOS_KERNEL_LOG_SUBSYS "t_vfs"
#include <kernel/printk.h>

#define VFS_TEST_FILE   "/hello.elf"

JLOS_TEST(vfs, file_open_refcount)
{
    jlos_vfs_file_t *f = jlos_vfs_open(VFS_TEST_FILE, JLOS_VFS_O_RDONLY, 0);
    if (!f) {
        printk_info("skip: %s not available\n", VFS_TEST_FILE);
        return;
    }
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 1);

    jlos_vfs_file_get(f);
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 2);

    /* 第一次 close 只减引用，不能释放对象 */
    JLOS_TEST_EQ(jlos_vfs_close(f), 0);
    JLOS_TEST_EQ(jlos_atomic_read(&f->ref_count), 1);

    uint8_t magic[4];
    JLOS_TEST_TRUE(jlos_vfs_read(f, magic, sizeof(magic)) == (int)sizeof(magic));
    JLOS_TEST_TRUE(magic[0] == 0x7F && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F');

    /* 最后一个引用释放 */
    JLOS_TEST_EQ(jlos_vfs_close(f), 0);
    JLOS_TEST_TRUE(1);
}
