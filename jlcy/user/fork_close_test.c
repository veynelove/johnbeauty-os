/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 *
 * P0-8 回归：fork 后父子共享 file/socket 的引用计数。
 *
 * 子进程显式 close 继承的 socket，并把继承的 file fd 留给 exit 释放；
 * 父进程在子进程退出后必须仍能读同一个 file、bind 同一个 socket。
 * 若 fork 未增加引用计数，子进程的 close/exit 会释放父进程仍在用的对象，
 * 父进程的 read/bind 会触发 UAF 或失败。
 */

#include <lib/syscall.h>
#include <lib/socket.h>
#include <include/fcntl.h>
#include <include/unistd.h>

#define FORK_CLOSE_OK       42
#define FORK_CLOSE_CHILD    11
#define FORK_CLOSE_FILE     "/hello.elf"
#define FORK_CLOSE_PORT     9001

int main(void)
{
    int32_t file_fd = open(FORK_CLOSE_FILE, O_RDONLY, 0);
    if (file_fd < 0) {
        printf("fork_close: open %s failed %d\n", FORK_CLOSE_FILE, file_fd);
        return 1;
    }

    uint8_t hdr[4];
    if (read(file_fd, hdr, sizeof(hdr)) != (int32_t)sizeof(hdr)) {
        printf("fork_close: initial read failed\n");
        close(file_fd);
        return 2;
    }

    int32_t sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        printf("fork_close: socket failed %d\n", sock_fd);
        close(file_fd);
        return 3;
    }

    int32_t pid = fork();
    if (pid == 0) {
        /* 子进程：确认继承的 fd 有效；socket 显式 close，file 交给 exit 释放 */
        if (lseek(file_fd, 0, SEEK_CUR) < 0) {
            exit(12);
        }
        if (close(sock_fd) != 0) {
            exit(13);
        }
        exit(FORK_CLOSE_CHILD);
    }
    if (pid < 0) {
        printf("fork_close: fork failed %d\n", pid);
        close(sock_fd);
        close(file_fd);
        return 4;
    }

    int32_t code = 0;
    if (wait_pid((uint32_t)pid, &code) != pid || code != FORK_CLOSE_CHILD) {
        printf("fork_close: wait failed code=%d\n", code);
        close(sock_fd);
        close(file_fd);
        return 5;
    }

    /* 子进程 exit 释放了它那份 file 引用，父进程必须仍能读 */
    uint8_t next[4];
    if (read(file_fd, next, sizeof(next)) != (int32_t)sizeof(next)) {
        printf("fork_close: parent read after child exit failed\n");
        close(sock_fd);
        close(file_fd);
        return 6;
    }

    /* 子进程 close 了它那份 socket 引用，父进程必须仍能 bind */
    sockaddr_in_t addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(FORK_CLOSE_PORT);
    addr.sin_addr = INADDR_ANY;
    for (uint32_t i = 0; i < sizeof(addr.sin_zero); i++) {
        addr.sin_zero[i] = 0;
    }
    if (bind(sock_fd, (const sockaddr_t *)&addr, sizeof(addr)) != 0) {
        printf("fork_close: parent bind after child close failed\n");
        close(sock_fd);
        close(file_fd);
        return 7;
    }

    close(sock_fd);
    close(file_fd);
    printf("fork_close: ALL PASSED\n");
    return FORK_CLOSE_OK;
}
