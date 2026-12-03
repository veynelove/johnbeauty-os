/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hal/kernel_syscall.h>
#include <hal/hal_arch.h>
#include <hal/paging.h>
#include <hal/signal.h>
#include <fs/vfs.h>
#include <kernel/syscall.h>
#include <kernel/paging.h>
#include <kernel/memory_manager.h>
#include <kernel/ipc.h>
#include <kernel/page_frame_allocator.h>
#include <kernel/initcall.h>
#include <kernel/multitask.h>
#include <kernel/timek.h>
#include <net/socket.h>

#define JLOS_KERNEL_LOG_SUBSYS "syscall"
#include <kernel/printk.h>

extern jlos_task_manager_t      *g_task_manager_ptr;

static jlos_syscall_handler_t   s_syscall_handler;
jlos_syscall_handler_t          *s_syscall_handler_ptr = &s_syscall_handler;

static int32_t syscall_write(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    int32_t fd = (int32_t)arg1;
    void *user_buf = (void *)arg2;
    uint32_t len = arg3;
    if (len > JLOS_SYSCALL_WRITE_BUF_SIZE_MAX) {
        len = JLOS_SYSCALL_WRITE_BUF_SIZE_MAX;
    }
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    if (!fd_entry) {
        return - SYSCALL_ENINVAL;
    }
    if (fd_entry->type == JLOS_TASK_FD_CONSOLE && len < JLOS_SYSCALL_WRITE_BUF_SIZE_MAX) {
        len += 1;
    }
    uint8_t stack_buf[256];
    uint8_t *buf = nullptr;
    uint32_t alloc_len = len;
    if (alloc_len <= sizeof(stack_buf)) {
        buf = stack_buf;
    } else {
        buf = (uint8_t *)jlos_kalloc(len);
        if (!buf) {
            return -SYSCALL_ENOMEM;
        }
    }
    if (!jlos_copy_from_user(buf, user_buf, len)) {
        if (buf != stack_buf) {
            jlos_kfree(buf);
        }
        return -SYSCALL_EFAULT;
    }

    switch (fd_entry->type) {
        case JLOS_TASK_FD_CONSOLE : {
            buf[len - 1] = '\0';
            printf((const char *)buf);
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            return len;
        }
        case JLOS_TASK_FD_PIPE : {
            jlos_pipe_t *pipe = (jlos_pipe_t *)fd_entry->obj;
            uint32_t written = jlos_pipe_write(pipe, buf, len);
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            return written;
        }
        case JLOS_TASK_FD_FILE : {
            jlos_vfs_file_t *file = (jlos_vfs_file_t *)fd_entry->obj;
            int32_t written = jlos_vfs_write(file, buf, len);
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            if (written < 0) {
                return - SYSCALL_EIO;
            }
            return written;
        }
        default :
            break;
    }
    
    if (buf != stack_buf) {
        jlos_kfree(buf);
    }
    return -SYSCALL_ENINVAL;
}

static int32_t syscall_read(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    int32_t fd = (int32_t)arg1;
    void *user_buf = (void *)arg2;
    uint32_t len = arg3;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    if (!fd_entry) {
        return -SYSCALL_ENOMEM;
    }
    if (fd_entry->type == JLOS_TASK_FD_PIPE) {
        jlos_pipe_t *pipe = (jlos_pipe_t *)fd_entry->obj;
        uint8_t stack_buf[256];
        uint8_t *buf = nullptr;
        if (len <= sizeof(stack_buf)) {
            buf = stack_buf;
        } else {
            buf = (uint8_t *)jlos_kalloc(len);
            if (!buf) {
                return -SYSCALL_ENOMEM;
            }
        }
        uint32_t read = jlos_pipe_read(pipe, buf, len);
        if (!jlos_copy_to_user(user_buf, buf, read)) {
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            return -SYSCALL_EFAULT;
        }
        if (buf != stack_buf) {
            jlos_kfree(buf);
        }
        return read;
    }
    if (fd_entry->type == JLOS_TASK_FD_FILE) {
        jlos_vfs_file_t *file = (jlos_vfs_file_t *)fd_entry->obj;
        uint8_t stack_buf[256];
        uint8_t *buf = nullptr;
        if (len <= sizeof(stack_buf)) {
            buf = stack_buf;
        } else {
            buf = (uint8_t *)jlos_kalloc(len);
            if (!buf) {
                return -SYSCALL_ENOMEM;
            }
        }
        int32_t read = jlos_vfs_read(file, buf, len);
        if (read < 0) {
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            return -SYSCALL_EIO;
        }
        if (!jlos_copy_to_user(user_buf, buf, (uint32_t)read)) {
            if (buf != stack_buf) {
                jlos_kfree(buf);
            }
            return -SYSCALL_EFAULT;
        }
        if (buf != stack_buf) {
            jlos_kfree(buf);
        }
        return read;
    }
    return -SYSCALL_ENINVAL;
}

static int32_t syscall_create_pipe(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_pipe_t *pipe = (jlos_pipe_t *)jlos_kalloc(sizeof(jlos_pipe_t));
    if (!pipe) {
        return -SYSCALL_ENOMEM;
    }
    jlos_pipe_init(pipe, 0);
    int32_t fd_read = jlos_task_fd_malloc(current_task, JLOS_TASK_FD_PIPE);
    if (fd_read < 0) {
        jlos_pipe_destroy(pipe);
        return -SYSCALL_ENOMEM;
    }
    int32_t fd_write = jlos_task_fd_malloc(current_task, JLOS_TASK_FD_PIPE);
    if (fd_write < 0) {
        jlos_task_fd_free(current_task, fd_read);
        jlos_pipe_destroy(pipe);
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_r = jlos_task_fd_get(current_task, fd_read);
    fd_r->type = JLOS_TASK_FD_PIPE;
    fd_r->obj = pipe;
    fd_r->flags = JLOS_TASK_FD_READ_ONLY;
    jlos_task_fd_t *fd_w = jlos_task_fd_get(current_task, fd_write);
    fd_w->type = JLOS_TASK_FD_PIPE;
    fd_w->obj = pipe;
    fd_w->flags = JLOS_TASK_FD_WRITE_ONLY;
    jlos_pipe_ref_inc(pipe);
    int32_t fds[2] = {fd_read, fd_write};
    if (!jlos_copy_to_user((void *)arg1, fds, sizeof(fds))) {
        jlos_task_fd_free(current_task, fd_read);
        jlos_task_fd_free(current_task, fd_write);
        jlos_pipe_destroy(pipe);
        return -SYSCALL_EFAULT;
    }
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_task_fd_close(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    int32_t fd = (int32_t)arg1;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    if (!fd_entry) {
        return -SYSCALL_ENINVAL;
    }
    switch (fd_entry->type) {
        case JLOS_TASK_FD_PIPE:
            jlos_pipe_t *pipe = (jlos_pipe_t *)fd_entry->obj;
            if (pipe) {
                jlos_pipe_close(pipe);
                jlos_pipe_ref_dec(pipe);
            }
            break;
        case JLOS_TASK_FD_FILE: {
            jlos_vfs_file_t *file = (jlos_vfs_file_t *)fd_entry->obj;
            if (file) {
                jlos_vfs_close(file);
            }
            break;
        }
        case JLOS_TASK_FD_NET_SOCKET:
            if (fd_entry->obj) {
                jlos_socket_put((jlos_socket_t *)fd_entry->obj);
            }
            break;
        default:
            break;
    }
    jlos_task_fd_free(current_task, fd);
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_open(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    char kernel_path[JLOS_VFS_PATH_MAX];
    for (uint32_t i = 0; i < JLOS_VFS_PATH_MAX; i++) {
        if (!jlos_copy_from_user(&kernel_path[i], (const void *)(arg1 + i), 1)) {
            return -SYSCALL_EFAULT;
        }
        if (kernel_path[i] == '\0') {
            break;
        }
    }
    kernel_path[JLOS_VFS_PATH_MAX - 1] = '\0';
    jlos_vfs_file_t *file = jlos_vfs_open(kernel_path, arg2, arg3);
    if (!file) {
        return -SYSCALL_ENOENT;
    }
    int32_t fd = jlos_task_fd_malloc(current_task, JLOS_TASK_FD_FILE);
    if (fd < 0) {
        jlos_vfs_close(file);
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    fd_entry->type = JLOS_TASK_FD_FILE;
    fd_entry->obj = file;
    switch (arg2 & JLOS_VFS_O_ACCMODE) {
        case JLOS_VFS_O_WRONLY :
            fd_entry->flags = JLOS_TASK_FD_WRITE_ONLY;
            break;
        case JLOS_VFS_O_RDWR :
            fd_entry->flags = JLOS_TASK_FD_READ_WRITE;
            break;
        default:
            fd_entry->flags = JLOS_TASK_FD_READ_ONLY;
            break;
    }
    return fd;
}

static int32_t syscall_lseek(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    int32_t fd = (int32_t)arg1;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    if (!fd_entry || fd_entry->type != JLOS_TASK_FD_FILE) {
        return -SYSCALL_ENINVAL;
    }
    jlos_vfs_file_t *file = (jlos_vfs_file_t *)fd_entry->obj;
    int32_t result = jlos_vfs_lseek(file, (int32_t)arg2, (int32_t)arg3);
    if (result < 0) {
        return -SYSCALL_ENINVAL;
    }
    return result;
}

static int32_t syscall_fork(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg1;
    (void)arg2;
    (void)arg3;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !g_task_manager_ptr) {
        return -SYSCALL_ENOMEM;
    }
    jlos_cpu_state_t *tf = current_task->syscall_tf;
    if (!tf) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_t *child = jlos_process_fork(g_task_manager_ptr, current_task, tf);
    if (!child) {
        return -SYSCALL_ENOMEM;
    }
    return (int32_t)child->pid;
}

static int32_t syscall_clone(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    uint32_t clone_flags = arg1;
    uint32_t child_stack = arg2;
    (void)arg3;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !g_task_manager_ptr) {
        return -SYSCALL_ENOMEM;
    }
    jlos_cpu_state_t *tf = current_task->syscall_tf;
    if (!tf) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_t *child =
        jlos_process_clone(g_task_manager_ptr, current_task, tf, clone_flags, child_stack);
    if (!child) {
        return -SYSCALL_ENOMEM;
    }
    return (int32_t)child->pid;
}

static int32_t syscall_unlink(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    if (!jlos_hal_current_task()) {
        return -SYSCALL_ENOMEM;
    }
    char kernel_path[JLOS_VFS_PATH_MAX];
    for (uint32_t i = 0; i < JLOS_VFS_PATH_MAX; i++) {
        if (!jlos_copy_from_user(&kernel_path[i], (const void *)(arg1 + i), 1)) {
            return -SYSCALL_EFAULT;
        }
        if (kernel_path[i] == '\0') {
            break;
        }
    }
    kernel_path[JLOS_VFS_PATH_MAX - 1] = '\0';
    if (jlos_vfs_unlink(kernel_path) != 0) {
        return -SYSCALL_ENOENT;
    }
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_task_brk(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->mm) {
        return -SYSCALL_ENOMEM;
    }
    jlos_mm_t *mm = current_task->mm;
    if (arg1 == 0) {
        return (int32_t)mm->brk_end;
    }
    uint32_t new_brk = arg1;
    if (new_brk < mm->brk_start || new_brk > mm->brk_limit) {
        return (int32_t)mm->brk_end;
    }
    uint32_t old_brk = mm->brk_end;
    
    if (new_brk > old_brk) {
        jlos_vma_grow_tail(mm,
            mm->brk_start, new_brk, JLOS_VMA_WRITE | JLOS_VMA_USER, JLOS_VMA_TYPE_BRK);
    } else if (new_brk < old_brk) {
        jlos_vma_shrink_tail(mm, new_brk, JLOS_VMA_TYPE_BRK);
    }
    mm->brk_end = new_brk;
    (void)arg2;
    (void)arg3;
    return (int32_t)new_brk;
}

static int32_t syscall_mmap(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg2;
    (void)arg3;

    struct {
        uintptr_t addr;
        uint32_t len;
        uint32_t prot;
        uint32_t flags;
        uint32_t fd;
        uint32_t offset;
    } args;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->mm) {
        return -SYSCALL_ENOMEM;
    }
    if (!jlos_copy_from_user(&args, (const void *)arg1, sizeof(args))) {
        return -SYSCALL_EFAULT;
    }
    if (args.len == 0 || args.prot == 0) {
        return -SYSCALL_ENINVAL;
    }
    if (!(args.flags & JLOS_MMAP_ANON)) {
        return -SYSCALL_ENOSYS;
    }
    uint32_t len = JLOS_PAGE_ALIGN_UP(args.len);
    jlos_mm_t *mm = current_task->mm;

    uintptr_t addr;
    if (args.flags & JLOS_MMAP_FIXED) {
        if (args.addr & (JLOS_PAGE_FRAME_SIZE - 1)) {
            return -SYSCALL_ENINVAL;
        }
        if (args.addr + len < args.addr || !jlos_access_ok((const void *)args.addr, len)) {
            return -SYSCALL_ENINVAL;
        }
        addr = args.addr;
        jlos_vma_remove_range(mm, addr, addr + len);
    } else {
        uintptr_t hint = args.addr ? args.addr : 0;
        addr = jlos_vma_find_free_area(mm, JLOS_TASK_USER_MMAP_BASE, JLOS_TASK_USER_MMAP_LIMIT, hint, len);
        if (!addr) {
            return -SYSCALL_ENOMEM;
        }
    }
    uint32_t vma_flags = JLOS_VMA_USER;
    if (args.prot & JLOS_PROT_READ)     vma_flags |= JLOS_VMA_READ;
    if (args.prot & JLOS_PROT_WRITE)    vma_flags |= JLOS_VMA_WRITE;
    if (args.prot & JLOS_PROT_EXEC)     vma_flags |= JLOS_VMA_EXEC;
    if (!jlos_vma_add(mm, addr, addr + len, vma_flags, JLOS_VMA_TYPE_ANON)) {
        return -SYSCALL_ENOMEM;
    }


    return (int32_t)addr;
}

static int32_t syscall_munmap(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg3;

    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->mm) {
        return -SYSCALL_ENOMEM;
    }
    uint32_t addr = arg1;
    uint32_t len = arg2;
    if (len == 0 || (addr & (JLOS_PAGE_FRAME_SIZE - 1))) {
        return -SYSCALL_ENINVAL;
    }
    jlos_vma_remove_range(current_task->mm, addr, addr + len);

    return 0;
}

static int syscall_copy_strings(uint32_t user_ptr_arr, char *kernel_ptrs[], char *strbuf, size_t *strbuf_off, int *count)
{
    if (!user_ptr_arr) {
        return 0;
    }
    *count = 0;
    for (int i = 0; i < JLOS_EXECVE_MAX_ARGS; i++) {
        kernel_ptrs[i] = nullptr;
    }
    for (int i = 0; i < JLOS_EXECVE_MAX_ARGS; i++) {
        uintptr_t user_str;
        if (!jlos_copy_from_user(&user_str, (const void *)(user_ptr_arr + i * sizeof(uintptr_t)), sizeof(uintptr_t))) {
            return - SYSCALL_EFAULT;
        }
        if (user_str == 0) {
            break;
        }
        if (*strbuf_off + JLOS_EXECVE_MAX_STRLEN > (size_t)JLOS_EXECVE_MAX_ARGS * JLOS_EXECVE_MAX_STRLEN) {
            return - SYSCALL_EPBIG;
        }
        char *kstr = strbuf + *strbuf_off;
        for (uint32_t j = 0; j < JLOS_EXECVE_MAX_STRLEN; j++) {
            if (!jlos_copy_from_user(&kstr[j], (const void *)(user_str + j), 1)) {
                return -SYSCALL_EFAULT;
            }
            if (kstr[j] == '\0') {
                break;
            }
        }
        kstr[JLOS_EXECVE_MAX_STRLEN - 1] = '\0';
        *strbuf_off += jlos_strlen(kstr) + 1;
        kernel_ptrs[i] = kstr;
        *count = i + 1;
    }
    return 0;
}

static int32_t syscall_execve(uintptr_t path, uintptr_t argv, uintptr_t envp)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENINVAL;
    }
    char kernel_path[JLOS_VFS_PATH_MAX];
    for (uint32_t i = 0; i < JLOS_VFS_PATH_MAX; i++) {
        if (!jlos_copy_from_user(&kernel_path[i], (const void *)(path + i), 1)) {
            return -SYSCALL_EFAULT;
        }
        if (kernel_path[i] == '\0') {
            break;
        }
    }
    kernel_path[JLOS_VFS_PATH_MAX - 1] = '\0';
    char *strbuf = (char *)jlos_kalloc(((size_t)JLOS_EXECVE_MAX_ARGS * JLOS_EXECVE_MAX_STRLEN));
    if (!strbuf) {
        return -SYSCALL_ENOMEM;
    }
    size_t strbuf_off = 0;
    char *kernel_argv[JLOS_EXECVE_MAX_ARGS];
    char *kernel_envp[JLOS_EXECVE_MAX_ARGS];
    int argc = 0;
    int envc = 0;
    int err = syscall_copy_strings(argv, kernel_argv, strbuf, &strbuf_off, &argc);
    if (err == 0) {
        err = syscall_copy_strings(envp, kernel_envp, strbuf, &strbuf_off, &envc);
    }
    if (err < 0) {
        jlos_kfree(strbuf);
        return err;
    }
    int ret = jlos_process_exec_elf(current_task, kernel_path, argc, kernel_argv, kernel_envp);
    jlos_kfree(strbuf);
    return ret;
}

static int32_t syscall_exit(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    jlos_process_exit(current_task, arg1);
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_yield(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    current_task->yield = true;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_get_pid(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return current_task->pid;
}

static int32_t syscall_sleep(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    if (!jlos_hal_current_task()) {
        return -SYSCALL_ENOMEM;
    }
    jlos_task_sleep_until(g_task_manager_ptr, jlos_timek_get_ticks() + arg1);
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_nanosleep(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg2;
    (void)arg3;
    if (!arg1) {
        return -SYSCALL_EFAULT;
    }
    uint32_t ts[2];
    if (!jlos_copy_from_user(ts, (const void *)arg1, sizeof(ts))) {
        return -SYSCALL_EFAULT;
    }
    if (ts[1] >= JLOS_NS_PER_SEC) {
        return -SYSCALL_ENINVAL;
    }
    uint64_t ns = (uint64_t)ts[0] * JLOS_NS_PER_SEC + ts[1];
    jlos_task_sleep_hrtimer(g_task_manager_ptr, ns);
    return 0;
}

static int32_t syscall_get_errno(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return current_task->errno;
}

static int32_t syscall_get_ticks(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return (int32_t)jlos_timek_get_ticks();
}

static int32_t syscall_gettimeofday(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    uint64_t ns = jlos_timek_get_realtime_ns();
    uint32_t tv[2];
    tv[0] = (uint32_t)(ns / JLOS_NS_PER_SEC);
    tv[1] = (uint32_t)((ns % JLOS_NS_PER_SEC) / JLOS_NS_PER_US);
    if (arg1 && !jlos_copy_to_user((void *)arg1, tv, sizeof(tv))) {
        return -SYSCALL_EFAULT;
    }
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_clock_gettime(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    uint64_t ns;
    if (arg1 == 0) {
        ns = jlos_timek_get_realtime_ns();
    } else {
        ns = jlos_timek_get_monotonic_ns();
    }
    uint32_t ts[2];
    ts[0] = (uint32_t)(ns / JLOS_NS_PER_SEC);
    ts[1] = (uint32_t)(ns % JLOS_NS_PER_SEC);
    if (arg2 && !jlos_copy_to_user((void *)arg2, ts, sizeof(ts))) {
        return -SYSCALL_EFAULT;
    }
    (void)arg3;
    return 0;
}

static int32_t syscall_settimeofday(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg2;
    (void)arg3;
    if (!arg1) {
        return -SYSCALL_EFAULT;
    }
    uint32_t tv[2];
    if (!jlos_copy_from_user(tv, (const void *)arg1, sizeof(tv))) {
        return -SYSCALL_EFAULT;
    }
    if (tv[1] >= JLOS_US_PER_SEC) {
        return -SYSCALL_ENINVAL;
    }
    uint64_t ns = (uint64_t)tv[0] * JLOS_NS_PER_SEC + (uint64_t)tv[1] * JLOS_NS_PER_US;
    jlos_timek_set_realtime(ns);
    return 0;
}

static int32_t syscall_clock_settime(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg3;
    if (arg1 != 0) {
        return -SYSCALL_ENINVAL;
    }
    if (!arg2) {
        return -SYSCALL_EFAULT;
    }
    uint32_t ts[2];
    if (!jlos_copy_from_user(ts, (const void *)arg2, sizeof(ts))) {
        return -SYSCALL_EFAULT;
    }
    if (ts[1] >= JLOS_NS_PER_SEC) {
        return -SYSCALL_ENINVAL;
    }
    uint64_t ns = (uint64_t)ts[0] * JLOS_NS_PER_SEC + ts[1];
    jlos_timek_set_realtime(ns);
    return 0;
}

static int32_t syscall_get_tasks_info(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    if (!g_task_manager_ptr) {
        return - SYSCALL_ENOMEM;
    }
    printk_info("--- task list ---\n");
    for (uint32_t i = 0; i < g_task_manager_ptr->num_tasks; i++) {
        jlos_task_t *t = g_task_manager_ptr->tasks[i];
        if (t) {
            printk_info("[%d] name = %s, pid = %u, status = %s, task_type = %s\n", i, t->name,
                t->pid, jlos_task_status_map_str(t->status), t->is_user_process ? "user" : "kernel");
        }
    }
    printk_info("---\n");
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return 0;
}

static int32_t syscall_wait_pid(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    uint32_t target_pid = arg1;
    int32_t *exit_code = (int32_t *)arg2;
    (void)arg3;

    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !g_task_manager_ptr) {
        return -SYSCALL_ENOMEM;
    }
    for (;;) {
        int32_t code = 0;
        int32_t ret = jlos_task_wait_or_reap(g_task_manager_ptr, target_pid, current_task, &code);
        if (ret > 0) {
            if (exit_code && !jlos_copy_to_user(exit_code, &code, sizeof(int32_t))) {
                return -SYSCALL_EFAULT;
            }
            return ret;
        }
        if (ret == -TASK_ERR_NOT_FOUND || ret == -TASK_ERR_NO_CHILD) {
            return -SYSCALL_ENINVAL;
        }
        jlos_task_manager_schedule(g_task_manager_ptr);
    }
    return 0;
}

static int32_t syscall_signal(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg3;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    uint32_t sig = arg1;
    if (sig == 0 || sig >= JLOS_SIGNAL_NUM) {
        return -SYSCALL_ENINVAL;
    }
    uintptr_t old = current_task->signal_handlers[sig];
    current_task->signal_handlers[sig] = arg2;
    return (int32_t)old;
}

static int32_t syscall_kill(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg3;
    if (!g_task_manager_ptr) {
        return -SYSCALL_ENOMEM;
    }
    uint32_t pid = arg1;
    uint32_t sig = arg2;
    if (sig == 0 || sig >= JLOS_SIGNAL_NUM) {
        return -SYSCALL_ENINVAL;
    }
    jlos_task_t *target = jlos_task_manager_find_pid(g_task_manager_ptr, pid);
    if (!target) {
        return -SYSCALL_ENINVAL;
    }
    return jlos_signal_send(target, sig);
}

static int32_t syscall_sigreturn(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg1;
    (void)arg2;
    (void)arg3;
    jlos_task_t *me = jlos_hal_current_task();
    if (!me || !me->syscall_tf) {
        return -SYSCALL_ENINVAL;
    }
    jlos_arch_signal_frame_restore(me->syscall_tf);
    return jlos_cpu_state_get_retval(me->syscall_tf);
}

static jlos_socket_t *syscall_socket_get(jlos_task_t *task, int32_t fd)
{
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(task, fd);
    if (!fd_entry || fd_entry->type != JLOS_TASK_FD_NET_SOCKET) {
        return nullptr;
    }
    return (jlos_socket_t *)fd_entry->obj;
}

static int32_t syscall_socket(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = jlos_socket_create((uint32_t)arg1, (uint32_t)arg2, (uint32_t)arg3);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    int32_t fd = jlos_task_fd_malloc(current_task, JLOS_TASK_FD_NET_SOCKET);
    if (fd < 0) {
        jlos_socket_put(socket);
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    fd_entry->obj = socket;
    fd_entry->type = JLOS_TASK_FD_NET_SOCKET;
    return fd;
}

static int32_t syscall_bind(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    if (jlos_socket_bind(socket, (uint32_t)arg2, (uint16_t)arg3)) {
        return -SYSCALL_ENINVAL;
    }
    return 0;
}

static int32_t syscall_listen(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    (void)arg3;
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    if (jlos_socket_listen(socket, (int32_t)arg2)) {
        return -SYSCALL_EIO;
    }
    return 0;
}

static int32_t syscall_accept(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    jlos_socket_t *child = jlos_socket_accept(socket);
    if (!child) {
        return -SYSCALL_EIO;
    }
    int32_t fd = jlos_task_fd_malloc(current_task, JLOS_TASK_FD_NET_SOCKET);
    if (fd < 0) {
        jlos_socket_put(child);
        return -SYSCALL_ENOMEM;
    }
    jlos_task_fd_t *fd_entry = jlos_task_fd_get(current_task, fd);
    fd_entry->obj = child;
    fd_entry->flags = JLOS_TASK_FD_READ_WRITE;
    if (arg2) {
        uint32_t peer_ip = 0;
        uint16_t peer_port = 0;
        jlos_socket_getpeer_name(child, &peer_ip, &peer_port);
        jlos_sockaddr_in_t peer;
        peer.family = JLOS_SOCKET_DOMAIN_INET;
        peer.port = peer_port;
        peer.addr = peer_ip;
        jlos_memset(peer.zero, 0, sizeof(peer.zero));
        uint32_t peer_len = sizeof(jlos_sockaddr_in_t);
        if (arg3 && !jlos_copy_to_user((void *)arg3, &peer_len, sizeof(peer_len))) {
            return -SYSCALL_EFAULT;
        }
        if (!jlos_copy_to_user((void *)arg2, &peer, sizeof(peer))) {
            return -SYSCALL_EFAULT;
        }
    }
    return fd;
}

static int32_t syscall_connect(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    if (jlos_socket_connect(socket, (uintptr_t)arg2, (uint16_t)arg3)) {
        return -SYSCALL_EIO;
    }
    return 0;
}

static int32_t syscall_send(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    uint32_t len = (uint32_t)arg3;
    if (len == 0 || len > JLOS_SYSCALL_WRITE_BUF_SIZE_MAX) {
        return -SYSCALL_EPBIG;
    }
    void *buf = jlos_kalloc(len);
    if (!buf) {
        return -SYSCALL_ENOMEM;
    }
    if (!jlos_copy_from_user(buf, (const void *)arg2, len)) {
        jlos_kfree(buf);
        return -SYSCALL_EFAULT;
    }
    int32_t sent = jlos_socket_send(socket, buf, len);
    jlos_kfree(buf);
    if (sent < 0) {
        return -SYSCALL_EIO;
    }
    return sent;
}

static int32_t syscall_recv(uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task || !current_task->fds) {
        return -SYSCALL_ENOMEM;
    }
    jlos_socket_t *socket = syscall_socket_get(current_task, (int32_t)arg1);
    if (!socket) {
        return -SYSCALL_ENINVAL;
    }
    uint32_t len = (uint32_t)arg3;
    if (len == 0 || len > JLOS_SYSCALL_WRITE_BUF_SIZE_MAX) {
        return -SYSCALL_EPBIG;
    }
    void *buf = jlos_kalloc(len);
    if (!buf) {
        return -SYSCALL_ENOMEM;
    }
    int32_t n = jlos_socket_recv(socket, buf, len);
    if (n < 0) {
        jlos_kfree(buf);
        return -SYSCALL_EIO;
    }
    if (!jlos_copy_to_user((void *)arg2, buf, (size_t)n)) {
        jlos_kfree(buf);
        return -SYSCALL_EFAULT;
    }
    jlos_kfree(buf);
    return n;
}

void jlos_syscall_register(uint8_t num, jlos_syscall_func_t handler)
{
    if (!s_syscall_handler_ptr) {
        return;
    }
    s_syscall_handler_ptr->dispatch[num] = handler;
}

static int32_t s_syscall_dispatch(uint32_t num, uintptr_t a1, uintptr_t a2, uintptr_t a3)
{
    return jlos_syscall_do_dispatch(s_syscall_handler_ptr, num, a1, a2, a3);
}

static uintptr_t s_syscall_resched_do(uintptr_t ctx)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (current_task) {
        current_task->yield = false;
        jlos_task_manager_schedule(g_task_manager_ptr);
    }
    return ctx;
}

void jlos_syscall_handler_init(void)
{
    jlos_syscall_handler_t *self = &s_syscall_handler;
    self->interrupt_manager = jlos_active_irq_manager;
    self->interrupt_number = KERNEL_SYSCALL_INTERRUPT_NUM;
    jlos_irq_handler_init((jlos_irq_handler_t *)self, jlos_active_irq_manager, KERNEL_SYSCALL_INTERRUPT_NUM);
    
    self->handle_interrupt = (jlos_syscall_handle_interrupt_func_t)jlos_hal_syscall_entry;
    jlos_hal_syscall_dispatch = s_syscall_dispatch;
    jlos_hal_syscall_resched_check = jlos_syscall_need_resched;
    jlos_hal_syscall_resched_do = s_syscall_resched_do;

    for (int i = 0; i < JLOS_SYSCALL_MAX; i++) {
        self->dispatch[i] = 0;
    }
    jlos_syscall_register(JLOS_SYSCALL_WRITE, syscall_write);
    jlos_syscall_register(JLOS_SYSCALL_READ, syscall_read);
    jlos_syscall_register(JLOS_SYSCALL_YIELD, syscall_yield);
    jlos_syscall_register(JLOS_SYSCALL_EXIT, syscall_exit);
    jlos_syscall_register(JLOS_SYSCALL_GET_PID, syscall_get_pid);
    jlos_syscall_register(JLOS_SYSCALL_SLEEP, syscall_sleep);
    jlos_syscall_register(JLOS_SYSCALL_GET_ERRNO, syscall_get_errno);
    jlos_syscall_register(JLOS_SYSCALL_GET_TICKS, syscall_get_ticks);
    jlos_syscall_register(JLOS_SYSCALL_GET_TASKS_INFO, syscall_get_tasks_info);
    jlos_syscall_register(JLOS_SYSCALL_WAIT_PID, syscall_wait_pid);
    jlos_syscall_register(JLOS_SYSCALL_CREATE_PIPE, syscall_create_pipe);
    jlos_syscall_register(JLOS_SYSCALL_TASK_FD_CLOSE, syscall_task_fd_close);
    jlos_syscall_register(JLOS_SYSCALL_TASK_BRK, syscall_task_brk);
    jlos_syscall_register(JLOS_SYSCALL_MMAP, syscall_mmap);
    jlos_syscall_register(JLOS_SYSCALL_MUNMAP, syscall_munmap);
    jlos_syscall_register(JLOS_SYSCALL_EXECVE, syscall_execve);
    jlos_syscall_register(JLOS_SYSCALL_OPEN, syscall_open);
    jlos_syscall_register(JLOS_SYSCALL_LSEEK, syscall_lseek);
    jlos_syscall_register(JLOS_SYSCALL_UNLINK, syscall_unlink);
    jlos_syscall_register(JLOS_SYSCALL_FORK, syscall_fork);
    jlos_syscall_register(JLOS_SYSCALL_CLONE, syscall_clone);
    jlos_syscall_register(JLOS_SYSCALL_SIGNAL, syscall_signal);
    jlos_syscall_register(JLOS_SYSCALL_KILL, syscall_kill);
    jlos_syscall_register(JLOS_SYSCALL_SIGRETURN, syscall_sigreturn);
    jlos_syscall_register(JLOS_SYSCALL_GETTIMEOFDAY, syscall_gettimeofday);
    jlos_syscall_register(JLOS_SYSCALL_CLOCK_GETTIME, syscall_clock_gettime);
    jlos_syscall_register(JLOS_SYSCALL_SETTIMEOFDAY, syscall_settimeofday);
    jlos_syscall_register(JLOS_SYSCALL_CLOCK_SETTIME, syscall_clock_settime);
    jlos_syscall_register(JLOS_SYSCALL_NANOSLEEP, syscall_nanosleep);
    jlos_syscall_register(JLOS_SYSCALL_SOCKET, syscall_socket);
    jlos_syscall_register(JLOS_SYSCALL_BIND, syscall_bind);
    jlos_syscall_register(JLOS_SYSCALL_LISTEN, syscall_listen);
    jlos_syscall_register(JLOS_SYSCALL_ACCEPT, syscall_accept);
    jlos_syscall_register(JLOS_SYSCALL_CONNECT, syscall_connect);
    jlos_syscall_register(JLOS_SYSCALL_SEND, syscall_send);
    jlos_syscall_register(JLOS_SYSCALL_RECV, syscall_recv);
}

void jlos_syscall_handler_destroy(jlos_syscall_handler_t* self)
{
    (void)self;
}

int32_t jlos_syscall_do_dispatch(jlos_syscall_handler_t *self, uint32_t syscall_num, uintptr_t arg1, uintptr_t arg2,
    uintptr_t arg3)
{
    int32_t result = - SYSCALL_ENOSYS;
    if (syscall_num < JLOS_SYSCALL_MAX && self->dispatch[syscall_num]) {
        result = self->dispatch[syscall_num](arg1, arg2, arg3);
    }
    jlos_task_t *current_task = jlos_hal_current_task();
    if (current_task) {
        current_task->errno = (result < 0) ? -result : 0;
        return (result < 0) ? -1 : result;
    }
    return result;
}

bool jlos_syscall_need_resched()
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!current_task) {
        return false;
    }
    if (jlos_need_resched()) {
        return true;
    }
    if (current_task->status == JLOS_TASK_ZOMBIE || current_task->status == JLOS_TASK_WAITING
    || current_task->sleeping || current_task->yield) {
        return true;
    }
    return false;
}

bool jlos_access_ok(const void *addr, size_t n)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    jlos_paging_context_t *ctx =
        current_task && current_task->mm ? current_task->mm->pc : jlos_hal_paging_get_active_context();
    return jlos_paging_is_user_accessible(ctx, (uintptr_t)addr, n);
}

bool jlos_copy_from_user(void *dst, const void *usr_src, size_t n)
{
    if (!jlos_access_ok(usr_src, n)) {
        return false;
    }
    jlos_hal_uaccess_begin();
    long left = jlos_hal_raw_copy_from_user(dst, usr_src, n);
    jlos_hal_uaccess_end();
    return left == 0;
}

bool jlos_copy_to_user(void *usr_dst, const void *ker_src, size_t n)
{
    if (!jlos_access_ok(usr_dst, n)) {
        return false;
    }
    jlos_hal_uaccess_begin();
    long left = jlos_hal_raw_copy_to_user(usr_dst, ker_src, n);
    jlos_hal_uaccess_end();
    return left == 0;
}

JLOS_INITCALL(JLOS_INITCALL_DEVICE, jlos_syscall_handler_init);
