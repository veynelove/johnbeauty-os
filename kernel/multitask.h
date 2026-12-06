/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _JLOS__KERNEL_MULTITASK_H
#define _JLOS__KERNEL_MULTITASK_H

#include <common/types.h>
#include <hal/mmu.h>
#include <hal/cpu_state.h>
#include <hal/ext_state.h>
#include <hal/syscall_abi.h>
#include <hal/smp.h>
#include <hal/context.h>
#include <hal/spinlock.h>
#include <hal/paging.h>
#include <dsa/list.h>
#include <dsa/hash_chain.h>
#include <dsa/timer_wheel.h>
#include <kernel/vma.h>

#define JLOS_CLONE_VM               0x1

#define JLOS_TASK_STACK_SIZE        16384
#define JLOS_TASK_NAME_SIZE         32

#define JLOS_TASK_MLFQ_LEVELS       4
#define JLOS_TASK_MLFQ_AGING_TICKS  200

#define JLOS_TASK_FDS_NUM           16
#define JLOS_TASK_DEFAULT_MAX_NUM   256

#define JLOS_TASK_FD_READ_ONLY      1
#define JLOS_TASK_FD_WRITE_ONLY     2
#define JLOS_TASK_FD_READ_WRITE     3

#define JLOS_TASK_USER_BRK_START    0x08000000
#define JLOS_TASK_USER_BRK_SIZE     0x01000000
#define JLOS_TASK_USER_BRK_LIMIT    (JLOS_TASK_USER_BRK_START + JLOS_TASK_USER_BRK_SIZE)

#define JLOS_TASK_USER_STACK_TOP    0xBFFFF000
#define JLOS_TASK_USER_STACK_SIZE   0x00010000

#define JLOS_TASK_USER_MMAP_BASE    0x40000000
#define JLOS_TASK_USER_MMAP_LIMIT   0xBFF00000

#define JLOS_KERN_WRITABLE_MIN      KERNEL_DIRECT_MAP_BASE
#define JLOS_KERN_ADDR_OF(p)        ((uintptr_t)(p))
#define JLOS_KERN_PTR_VALID(p,sz)   ((JLOS_KERN_ADDR_OF(p) >= JLOS_KERN_WRITABLE_MIN) && (JLOS_KERN_ADDR_OF(p) + (sz) > JLOS_KERN_ADDR_OF(p)))

#define JLOS_TASK_PID_HASH_SIZE     256

#define JLOS_EXECVE_MAX_ARGS        256
#define JLOS_EXECVE_MAX_STRLEN      256

#define JLOS_TASK_READ_CPU(t)       jlos_read_once(&(t)->cpu)
#define JLOS_TASK_WRITE_CPU(t, c)   jlos_write_once(&(t)->cpu, (c))

extern uint32_t _kernel_end;

typedef enum {
    JLOS_TASK_READY         = 0,
    JLOS_TASK_RUNNING       = 1,
    JLOS_TASK_BLOCKED       = 2,
    JLOS_TASK_WAITING       = 4,
    JLOS_TASK_ZOMBIE        = 5,
} jlos_task_status;

typedef enum {
    TASK_EXIT_DEFAULT       = 0,
    TASK_EXIT_PAGE_FAULT    = 1,
} jlos_task_exit_code;

enum jlos_task_errno {
    TASK_ERR_NOMEM          = 1,
    TASK_ERR_INVAL          = 2,
    TASK_ERR_NOT_FOUND      = 3,
    TASK_ERR_NO_CHILD       = 4,
};

typedef enum {
    JLOS_TASK_FD_UNUSED     = 0,
    JLOS_TASK_FD_PIPE       = 1,
    JLOS_TASK_FD_CONSOLE    = 2,
    JLOS_TASK_FD_FILE       = 3,
    JLOS_TASK_FD_NET_SOCKET = 4,
} jlos_task_fd_type_t;

typedef struct {
    jlos_task_fd_type_t type;
    void                *obj;
    uint8_t             flags;
} jlos_task_fd_t;

typedef struct jlos_paging_context jlos_paging_context_t;
struct jlos_task;
struct jlos_wait_queue;
typedef void (*jlos_wait_cancel_fn)(struct jlos_task *task, void *ctx);

typedef struct jlos_task {
    volatile uint32_t           status;
    char                        name[JLOS_TASK_NAME_SIZE];
    uint8_t                     *stack;
    uint32_t                    stack_size;
    uint8_t                     *user_stack;
    uint32_t                    user_stack_size;
    jlos_cpu_state_t            cpustate;
    jlos_arch_sp_t              sp;
    uint32_t                    pid;
    uint32_t                    parent_pid;
    jlos_task_exit_code         exit_code;
    bool                        is_user_process;
    jlos_mm_t                   *mm;
    bool                        sleeping;
    bool                        yield;
    int32_t                     errno;
    uint32_t                    waiting_pid;
    uint32_t                    priority;
    uint32_t                    remain_slice;
    uint32_t                    default_slice;
    uint32_t                    last_ready_tick;
    jlos_task_fd_t              *fds;
    jlos_list_head_t            wait_node;
    struct jlos_wait_queue      *wait_queue;
    jlos_wait_cancel_fn         wait_cancel;
    void                        *wait_ctx;
    jlos_hash_node_t            pid_hash_node;
    jlos_timer_wheel_node_t     sleep_node;
    jlos_list_head_t            zombie_node;
    jlos_list_head_t            rq_node;
    int32_t                     slot_idx;
    jlos_arch_ext_state_t       ext_state;
    jlos_cpu_state_t            *syscall_tf;
    uint32_t                    signal_pending;
    uintptr_t                   signal_handlers[JLOS_SIGNAL_NUM];
    uint32_t                    cpu;
    volatile bool               on_cpu;
    volatile bool               on_rq;
    uint32_t                    preempt_count;
    uint32_t                    irq_depth;
    bool                        in_schedule;
    void                        *kthread;
} __attribute__((aligned(JLOS_ARCH_EXT_STATE_ALIGN))) jlos_task_t;

typedef struct {
    jlos_spinlock_t         lock;
    struct {
    jlos_list_head_t head;
    uint32_t count;
    }                       queue[JLOS_TASK_MLFQ_LEVELS];
    uint32_t                nonempty;
} jlos_task_runqueue_t;

typedef struct {
    jlos_spinlock_t         manager_lock;
    jlos_task_t             **tasks;
    uint32_t                max_tasks;
    jlos_hash_chain_t       pid_hash;
    uint32_t                num_tasks;
    jlos_list_head_t        zombie_head;
    jlos_timer_wheel_t      sleep_wheel;
    jlos_task_runqueue_t    rq[JLOS_MAX_CPUS];
    jlos_task_t             *idle_task[JLOS_MAX_CPUS];
} jlos_task_manager_t;

typedef struct jlos_wait_queue {
    jlos_spinlock_t     lock;
    jlos_list_head_t    head;
} jlos_wait_queue_t;

extern jlos_task_manager_t *g_task_manager_ptr;

int32_t jlos_task_init(jlos_task_t* self, jlos_mmu_t *mmu, void (*entrypoint)(void), const char *name);
int32_t jlos_task_init_user(jlos_task_t* self, jlos_mmu_t *mmu, void (*entrypoint)(void), const char *name);
void jlos_task_free(jlos_task_manager_t *self, jlos_task_t *task);
int32_t jlos_task_reap_child(jlos_task_manager_t *self, uint32_t pid, jlos_task_t *parent, int32_t *exit_code_out);
void jlos_task_reap_all_zombies(jlos_task_manager_t *self);
int32_t jlos_task_wait_or_reap(jlos_task_manager_t *self, uint32_t pid, jlos_task_t *parent, int32_t *exit_code_out);
bool jlos_task_check_zombie_exit(jlos_task_manager_t *self, uint32_t pid, uint32_t expected_exit);
int32_t jlos_task_fd_malloc(jlos_task_t *task, jlos_task_fd_type_t type);
jlos_task_fd_t *jlos_task_fd_get(jlos_task_t *task, int32_t fd);
void jlos_task_fd_free(jlos_task_t *task, int32_t fd);
void jlos_task_fd_table_put(jlos_task_t *task);

void jlos_task_status_switch(jlos_task_t *t, jlos_task_status to, uint32_t wait_pid, uint32_t zombie_exit_code);

int32_t jlos_signal_send(jlos_task_t *t, uint32_t sig);
void jlos_signal_check_deliver(jlos_task_t *t, jlos_cpu_state_t *tf);

void jlos_task_sleep_until(jlos_task_manager_t *self, uint32_t wake_tick);
const char *jlos_task_status_map_str(uint32_t status);
void jlos_task_wakeup(jlos_task_t *task);
void jlos_task_sleep_hrtimer(jlos_task_manager_t *self, uint64_t ns);

void jlos_task_manager_init();
void jlos_task_manager_destroy(jlos_task_manager_t* self);
bool jlos_task_manager_add_task(jlos_task_manager_t* self, jlos_task_t *task);
void jlos_task_manager_schedule(jlos_task_manager_t* self);
jlos_task_t *jlos_task_manager_find_pid(jlos_task_manager_t *self, uint32_t pid);
jlos_task_t *jlos_task_manager_curr_task_on_tick(jlos_task_manager_t *self);
void jlos_task_manager_tick_and_schedule(jlos_task_manager_t *self);

jlos_task_t *jlos_process_fork(jlos_task_manager_t *self, jlos_task_t *parent, const jlos_cpu_state_t *parent_trapframe);
jlos_task_t *jlos_process_clone(jlos_task_manager_t *self,
    jlos_task_t *parent, const jlos_cpu_state_t *parent_trapframe, uint32_t clone_flags, uint32_t child_stack);
[[noreturn]] void jlos_process_exit(jlos_task_t *task, uint32_t exit_code);

bool jlos_need_resched(void);
void jlos_sched_set_need_resched(void);
void jlos_sched_wake_waiter(jlos_task_manager_t *self, uint32_t exited_pid);
void jlos_sched_balance(jlos_task_manager_t *self);
void jlos_sched_set_need_resched_on(uint32_t cpu);
void jlos_sched_init_cpu(void);
void jlos_sched_finish_switch(void);

int jlos_process_exec_elf(jlos_task_t *task, const char *path, int argc, char *const argv[], char *const envp[]);
void jlos_arch_exec_return(jlos_paging_context_t *pc, uintptr_t entry, uintptr_t stack_top);

void jlos_wait_queue_init(jlos_wait_queue_t *queue);
void jlos_wait_cancel_task(jlos_task_t *task);
void jlos_wait_prepare_locked(jlos_wait_queue_t *queue, jlos_task_t *task, jlos_wait_cancel_fn cancel, void *ctx);
jlos_task_t *jlos_wait_dequeue_locked(jlos_wait_queue_t *queue);

#endif
