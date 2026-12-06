/**
 * Copyright 2026 veyne.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hal/context.h>
#include <hal/cpu_state.h>
#include <hal/hal.h>
#include <hal/hal_arch.h>
#include <hal/paging.h>
#include <hal/signal.h>
#include <kernel/multitask.h>
#include <kernel/memory_manager.h>
#include <kernel/page_frame_allocator.h>
#include <kernel/paging.h>
#include <kernel/ipc.h>
#include <kernel/initcall.h>
#include <kernel/timek.h>
#include <kernel/hrtimer.h>
#include <kernel/kthread.h>
#include <kernel/preempt.h>
#include <fs/elf.h>
#include <fs/vfs.h>
#include <net/socket.h>

#define JLOS_KERNEL_LOG_SUBSYS "sched"
#include <kernel/printk.h>

static jlos_task_manager_t      s_task_manager;
jlos_task_manager_t             *g_task_manager_ptr = &s_task_manager;

static jlos_atomic_t            s_next_pid;
static jlos_atomic_t            s_bad_transition_warned = JLOS_ATOMIC_INIT(0);
static jlos_memory_slab_cache_t *s_task_cache;
static jlos_memory_slab_cache_t *s_task_fds_cache;

static inline uint32_t clamp_pri(uint32_t p)
{
    return p < JLOS_TASK_MLFQ_LEVELS ? p : (JLOS_TASK_MLFQ_LEVELS - 1);
}

static int pid_hash_cmp(const void *key, const void *node)
{
    uint32_t pid = *(const uint32_t *)key;
    const jlos_task_t *t = container_of(node, const jlos_task_t, pid_hash_node);
    return (t->pid == pid) ? 0 : 1;
}

static void rq_insert_locked(jlos_task_runqueue_t *rq, jlos_task_t *t)
{
    if (t->on_rq) {
        return;
    }
    uint32_t level = clamp_pri(t->priority);
    jlos_list_add_tail(&t->rq_node, &rq->queue[level].head);
    rq->queue[level].count++;
    rq->nonempty |= (1U << level);
    t->on_rq = true;
}

static void rq_remove_locked(jlos_task_runqueue_t *rq, jlos_task_t *t)
{
    if (!t->on_rq) {
        return;
    }
    uint32_t level = clamp_pri(t->priority);
    jlos_list_del_init(&t->rq_node);
    if (rq->queue[level].count > 0) {
        rq->queue[level].count--;
    }
    if (rq->queue[level].count == 0) {
        rq->nonempty &= ~(1U << level);
    }
    t->on_rq = false;
}

static uint32_t task_rq_lock(jlos_task_manager_t *self, jlos_task_t *t, uint32_t *cpu_out)
{
    for (;;) {
        uint32_t cpu = JLOS_TASK_READ_CPU(t);
        uint32_t ncpu = jlos_hal_num_cpus();
        if (cpu >= ncpu) {
            cpu = 0;
            JLOS_TASK_WRITE_CPU(t, cpu);
        }
        uint32_t flags = jlos_spin_lock_irqsave(&self->rq[cpu].lock);
        if (JLOS_TASK_READ_CPU(t) == cpu) {
            *cpu_out = cpu;
            return flags;
        } 
        jlos_spin_unlock_irqrestore(&self->rq[cpu].lock, flags);
    }
}

static bool task_transition_allowed(uint32_t from, uint32_t to)
{
    switch (to) {
        case JLOS_TASK_READY:
            return from == JLOS_TASK_READY || from == JLOS_TASK_RUNNING || from == JLOS_TASK_BLOCKED || from == JLOS_TASK_WAITING;
        case JLOS_TASK_RUNNING:
            return from == JLOS_TASK_READY || from == JLOS_TASK_RUNNING;
        case JLOS_TASK_BLOCKED:
            return from == JLOS_TASK_RUNNING || from == JLOS_TASK_READY;
        case JLOS_TASK_WAITING:
            return from == JLOS_TASK_RUNNING || from == JLOS_TASK_READY;
        case JLOS_TASK_ZOMBIE:
            return from != JLOS_TASK_ZOMBIE;
        default:
            return false;
    }
}

static void task_bad_transition(jlos_task_t *t, uint32_t from, uint32_t to)
{
    if (jlos_atomic_xchg(&s_bad_transition_warned, 1)) {
        return;
    }
    printk_err("bad task transition pid = %u, %s -> %s\n", t->pid, jlos_task_status_map_str(from), jlos_task_status_map_str(to));
}

static void task_rq_unlock(jlos_task_manager_t *self, uint32_t cpu, uint32_t flags)
{
    jlos_spin_unlock_irqrestore(&self->rq[cpu].lock, flags);
}

static void rq_enqueue(jlos_task_manager_t *self, jlos_task_t *t)
{
    jlos_task_runqueue_t *rq = &self->rq[t->cpu];
    uint32_t level = clamp_pri(t->priority);
    uint32_t flags = jlos_spin_lock_irqsave(&rq->lock);
    if (t->on_rq || t->status != JLOS_TASK_READY) {
        jlos_spin_unlock_irqrestore(&rq->lock, flags);
        return;
    }
    jlos_list_add_tail(&t->rq_node, &rq->queue[level].head);
    rq->queue[level].count++;
    rq->nonempty |= (1U << level);
    t->on_rq = true;
    jlos_spin_unlock_irqrestore(&rq->lock, flags);
}

static jlos_task_t *rq_dequeue(jlos_task_manager_t *self)
{
    jlos_task_runqueue_t *rq = &self->rq[jlos_hal_get_cpu_id()];
    jlos_task_t *current = jlos_hal_current_task();
    jlos_task_t *picked = nullptr;
    uint32_t picked_level = 0;
    uint32_t flags = jlos_spin_lock_irqsave(&rq->lock);
    for (uint32_t l = 0; l < JLOS_TASK_MLFQ_LEVELS && !picked; l++) {
        if (!(rq->nonempty & (1U << l))) {
            continue;
        }
        jlos_list_head_t *pos;
        jlos_list_for_each(pos, &rq->queue[l].head) {
            jlos_task_t *t = container_of(pos, jlos_task_t, rq_node);
            if (t->on_cpu && t != current) {
                continue;
            }
            rq_remove_locked(rq, t);
            picked = t;
            picked_level = l;
            break;
        }
    }
    jlos_spin_unlock_irqrestore(&rq->lock, flags);
    if (!picked) {
        return nullptr;
    }
    uint32_t now = jlos_timek_get_ticks();
    uint32_t boost = (now - picked->last_ready_tick) / JLOS_TASK_MLFQ_AGING_TICKS;
    boost = JLOS_CAP_UPPER(boost, (uint32_t)picked_level);
    picked_level -= boost;
    picked->priority = picked_level;
    picked->default_slice = (2U << picked_level);
    picked->last_ready_tick = now;
    return picked;
}

void jlos_task_status_switch(jlos_task_t *t, jlos_task_status to, uint32_t wait_pid, uint32_t zombie_exit_code)
{
    jlos_task_manager_t *self = g_task_manager_ptr;
    if (!self || !t) {
        return;
    }
    uint32_t cpu;
    uint32_t flags = task_rq_lock(self, t, &cpu);
    uint32_t from = t->status;
    if (!task_transition_allowed(from, to)) {
        task_bad_transition(t, from, to);
        task_rq_unlock(self, cpu, flags);
        return;
    }
    switch (to) {
        case JLOS_TASK_READY:
            t->status = JLOS_TASK_READY;
            t->last_ready_tick = jlos_timek_get_ticks();
            t->yield = false;
            if (!t->on_rq) {
                rq_insert_locked(&self->rq[cpu], t);
            }
            break;
        case JLOS_TASK_RUNNING:
            if (t->on_rq) {
                rq_remove_locked(&self->rq[cpu], t);
            }
            t->status = JLOS_TASK_RUNNING;
            t->on_cpu = true;
            t->remain_slice = t->default_slice;
            t->yield = false;
            break;
        case JLOS_TASK_BLOCKED:
            if (t->on_rq) {
                rq_remove_locked(&self->rq[cpu], t);
            }
            t->status = JLOS_TASK_BLOCKED;
            break;
        case JLOS_TASK_WAITING:
            if (t->on_rq) {
                rq_remove_locked(&self->rq[cpu], t);
            }
            t->status = JLOS_TASK_WAITING;
            t->waiting_pid = wait_pid;
            break;
        case JLOS_TASK_ZOMBIE:
            if (t->on_rq) {
                rq_remove_locked(&self->rq[cpu], t);
            }
            t->status = JLOS_TASK_ZOMBIE;
            t->exit_code = zombie_exit_code;
            break;
        default:
            break;
    }
    task_rq_unlock(self, cpu, flags);
    if (to == JLOS_TASK_READY && from != JLOS_TASK_READY) {
        jlos_sched_set_need_resched_on(cpu);
    }
}

static void task_reset_run_state(jlos_task_t *t)
{
    t->pid_hash_node.next = nullptr;
    t->pid_hash_node.pprev = nullptr;
    jlos_list_init(&t->wait_node);
    jlos_write_once(&t->wait_queue, nullptr);
    t->wait_cancel = nullptr;
    t->wait_ctx = nullptr;
    jlos_list_init(&t->zombie_node);
    jlos_list_init(&t->rq_node);
    jlos_list_init(&t->sleep_node.node);
    t->sleep_node.expires = 0;
    t->slot_idx = -1;
    t->on_cpu = false;
    t->on_rq = false;
    t->preempt_count = 0;
    t->irq_depth = 0;
    t->in_schedule = false;
}

void jlos_task_init_1(jlos_task_t *self, const char *name)
{
    if (name) {
        int i;
        for (i = 0; i < JLOS_TASK_NAME_SIZE && name[i]; i++) {
            self->name[i] = name[i];
        }
        self->name[i] = '\0';
    } else {
        self->name[0] = '\0';
    }
    self->status = JLOS_TASK_READY;
    self->pid = (uint32_t)jlos_atomic_inc_return(&s_next_pid);
    self->parent_pid = 0;
    self->exit_code = TASK_EXIT_DEFAULT;
    self->mm = nullptr;
    self->sleeping = false;
    self->errno = 0;
    self->waiting_pid = self->pid;
    self->syscall_tf = nullptr;
    self->signal_pending = 0;
    jlos_memset(self->signal_handlers, 0, sizeof(self->signal_handlers));
    self->priority = 0;
    self->default_slice = (2 << self->priority);
    self->remain_slice = self->default_slice;
    task_reset_run_state(self);
    self->cpu = jlos_hal_get_cpu_id();
    self->kthread = nullptr;
    jlos_arch_task_ext_init(self);
}

int32_t jlos_task_init(jlos_task_t* self, jlos_mmu_t *mmu, void (*entrypoint)(void), const char *name)
{
    jlos_task_init_1(self, name);
    self->stack = (uint8_t *)jlos_kalloc(JLOS_TASK_STACK_SIZE);
    if (!self->stack) {
        return -TASK_ERR_NOMEM;
    }
    self->stack_size = JLOS_TASK_STACK_SIZE;
    self->is_user_process = false;
    self->user_stack = nullptr;
    self->user_stack_size = 0;
    self->fds = nullptr;
    jlos_memset(self->stack, 0, JLOS_TASK_STACK_SIZE);

    jlos_cpu_state_init(&self->cpustate);
    jlos_arch_task_init_arch(&self->cpustate, mmu, entrypoint, self->stack, self->stack_size);
    return 0;
}

static int32_t jlos_task_create_user_mm(jlos_task_t *self)
{
    if (!self) {
        return -TASK_ERR_NOMEM;
    }
    self->mm = jlos_mm_create();
    if (!self->mm) {
        return -TASK_ERR_NOMEM;
    }
    jlos_arch_paging_context_tables_clone(self->mm->pc, &s_kernel_paging_context);
    self->mm->brk_start = JLOS_TASK_USER_BRK_START;
    self->mm->brk_end = self->mm->brk_start;
    self->mm->brk_limit = JLOS_TASK_USER_BRK_LIMIT;
    return 0;
}

static int32_t jlos_task_create_user_stack(jlos_task_t *self)
{
    if (!self || !self->mm) {
        return -TASK_ERR_NOMEM;
    }
    uintptr_t stack_base = JLOS_TASK_USER_STACK_TOP - JLOS_TASK_USER_STACK_SIZE;
    self->user_stack = (uint8_t *)stack_base;
    self->user_stack_size = JLOS_TASK_USER_STACK_SIZE;
    jlos_vma_add(self->mm, stack_base,
        JLOS_TASK_USER_STACK_TOP + JLOS_PAGE_FRAME_SIZE, JLOS_VMA_WRITE | JLOS_VMA_USER | JLOS_VMA_EXEC, JLOS_VMA_TYPE_STACK);
    return 0;
}

int32_t jlos_task_init_user(jlos_task_t* self, jlos_mmu_t *mmu, void (*entrypoint)(void), const char *name)
{
    jlos_task_init_1(self, name);
    self->stack = (uint8_t *)jlos_kalloc(JLOS_TASK_STACK_SIZE);
    if (!self->stack) {
        return -TASK_ERR_NOMEM;
    }
    self->stack_size = JLOS_TASK_STACK_SIZE;
    self->fds = (jlos_task_fd_t *)jlos_memory_slab_cache_alloc(s_task_fds_cache);
    if (self->fds) {
        for (uint32_t i = 0; i < 3 && i < JLOS_TASK_FDS_NUM; i++) {
            self->fds[i].type = JLOS_TASK_FD_CONSOLE;
            self->fds[i].obj = nullptr;
            self->fds[i].flags = i ? JLOS_TASK_FD_WRITE_ONLY : JLOS_TASK_FD_READ_ONLY;
        }
        for (uint32_t i = 3; i < JLOS_TASK_FDS_NUM; i++) {
            self->fds[i].type = JLOS_TASK_FD_UNUSED;
            self->fds[i].obj = nullptr;
            self->fds[i].flags = 0;
        }
    }
    self->is_user_process = true;
    jlos_memset(self->stack, 0, JLOS_TASK_STACK_SIZE);

    int32_t ret = jlos_task_create_user_mm(self);
    if (ret < 0) {
        if (self->mm) {
            jlos_mm_destroy(self->mm);
            self->mm = nullptr;
        }
        jlos_kfree(self->fds);
        jlos_kfree(self->stack);
        return ret;
    }
    ret = jlos_task_create_user_stack(self);
    if (ret < 0) {
        jlos_mm_destroy(self->mm);
        self->mm = nullptr;
        jlos_kfree(self->fds);
        jlos_kfree(self->stack);
        return ret;
    }
    jlos_cpu_state_init(&self->cpustate);
    jlos_arch_task_init_arch_user(&self->cpustate, mmu, entrypoint,
        self->stack, self->stack_size, JLOS_TASK_USER_STACK_TOP);
    return 0;
}

static void jlos_task_unmap_user_stack(jlos_task_t *task)
{
    if (!task->user_stack) {
        return;
    }
    uintptr_t base = JLOS_PAGE_ALIGN_DOWN((uintptr_t)task->user_stack);
    uintptr_t top = base + task->user_stack_size;
    if (task->mm) {
        jlos_vma_remove_range(task->mm, base, top);
    } else {
        for (uint32_t addr = base; addr < top; addr += JLOS_PAGE_FRAME_SIZE) {
            jlos_paging_unmap(jlos_hal_paging_get_active_context(), addr);
        }
    }
    task->user_stack = nullptr;
}

static bool task_unlink_locked(jlos_task_manager_t *self, jlos_task_t *task)
{
    if (!self || !task) {
        return false;
    }
    if (jlos_hal_is_task_in_use(task)) {
        return false;
    }
    jlos_hash_chain_remove(&self->pid_hash, &task->pid_hash_node);
    jlos_timer_wheel_del(&task->sleep_node);
    if (!jlos_list_empty(&task->zombie_node)) {
        jlos_list_del_init(&task->zombie_node);
    }
    int32_t idx = task->slot_idx;
    if (idx >= 0 && (uint32_t)idx < self->num_tasks && self->tasks[idx] == task) {
        self->tasks[idx] = self->tasks[self->num_tasks - 1];
        if (self->tasks[idx]) {
            self->tasks[idx]->slot_idx = idx;
        }
        self->tasks[self->num_tasks - 1] = nullptr;
        self->num_tasks--;
    }
    task->slot_idx = -1;
    return true;
}

static void task_destroy(jlos_task_t *task)
{
    if (!task) {
        return;
    }
    jlos_arch_task_ext_destroy(task);
    if (task->stack && task->pid) {
        jlos_kfree(task->stack);
        task->stack = nullptr;
    }
    if (task->mm) {
        jlos_mm_destroy(task->mm);
        task->mm = nullptr;
    } else {
        jlos_task_unmap_user_stack(task);
    }
    if (task->fds) {
        jlos_kfree(task->fds);
        task->fds = nullptr;
    }
    if (jlos_hal_current_task() == task) {
        jlos_hal_set_current_task(nullptr);
    }
    if (!jlos_list_empty(&task->wait_node) || jlos_read_once(&task->wait_queue)) {
        printk_err("free: pid = %u still linked on wait queue\n", task->pid);
    }
    jlos_list_del_init(&task->wait_node);
    task->wait_queue = nullptr;
    task->wait_cancel = nullptr;
    task->wait_ctx = nullptr;
    jlos_list_del_init(&task->rq_node);
    jlos_kthread_release(task);
    jlos_kfree(task);
}

void jlos_task_free(jlos_task_manager_t *self, jlos_task_t *task)
{
    if (!self || !task) {
        return;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    bool ok = task_unlink_locked(self, task);
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    if (ok) {
        task_destroy(task);
    }
}

static jlos_task_t *find_pid_locked(jlos_task_manager_t *self, uint32_t pid)
{
    jlos_hash_node_t *node = jlos_hash_chain_see(&self->pid_hash, &pid);
    if (!node) {
        return nullptr;
    }
    return container_of(node, jlos_task_t, pid_hash_node);
}

int32_t jlos_task_reap_child(jlos_task_manager_t *self, uint32_t pid, jlos_task_t *parent, int32_t *exit_code_out)
{
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    jlos_task_t *target = find_pid_locked(self, pid);
    if (!target || target->parent_pid != parent->pid || target->status != JLOS_TASK_ZOMBIE) {
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        return -TASK_ERR_INVAL;
    }
    uint32_t reaped_pid = target->pid;
    if (exit_code_out) {
        *exit_code_out = target->exit_code;
    }

    bool ok = task_unlink_locked(self, target);
    if (!ok && jlos_list_empty(&target->zombie_node)) {
        jlos_list_add(&target->zombie_node, &self->zombie_head);
    }
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    if (ok) {
        task_destroy(target);
    }
    return (int32_t)reaped_pid;
}

void jlos_task_reap_all_zombies(jlos_task_manager_t *self)
{
    if (!self) {
        return;
    }
    for (;;) {
        jlos_task_t *victim = nullptr;
        uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
        for (uint32_t i = 1; i < self->num_tasks; i++) {
            jlos_task_t *t = self->tasks[i];
            if (!t) {
                continue;
            }
            bool is_idle = false;
            for (uint32_t c = 0; c < JLOS_MAX_CPUS; c++) {
                if (t == self->idle_task[c]) {
                    is_idle = true;
                    break;
                }
            }
            if (is_idle || t->status != JLOS_TASK_ZOMBIE) {
                continue;
            }
            if (t->kthread && !jlos_kthread_can_release(t)) {
                continue;
            }
            if (!task_unlink_locked(self, t)) {
                if (jlos_list_empty(&t->zombie_node)) {
                    jlos_list_add(&t->zombie_node, &self->zombie_head);
                }
                continue;
            }
            victim = t;
            break;
        }
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        if (!victim) {
            break;
        }
        task_destroy(victim);
    }
}

int32_t jlos_task_wait_or_reap(jlos_task_manager_t *self, uint32_t pid, jlos_task_t *parent, int32_t *exit_code_out)
{
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    jlos_task_t *target = find_pid_locked(self, pid);
    if (!target) {
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        return -TASK_ERR_NOT_FOUND;
    }
    if (target->parent_pid != parent->pid) {
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        return -TASK_ERR_NO_CHILD;
    }
    if (target->status == JLOS_TASK_ZOMBIE) {
        uint32_t reaped_pid = target->pid;
        if (exit_code_out) {
            *exit_code_out = target->exit_code;
        }
        bool ok = task_unlink_locked(self, target);
        if (!ok && jlos_list_empty(&target->zombie_node)) {
            jlos_list_add(&target->zombie_node, &self->zombie_head);
        }
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        if (ok) {
            task_destroy(target);
        }
        return (int32_t)reaped_pid;
    }
    jlos_task_status_switch(parent, JLOS_TASK_WAITING, pid, 0);
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    return 0;
}

bool jlos_task_check_zombie_exit(jlos_task_manager_t *self, uint32_t pid, uint32_t expected_exit)
{
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    jlos_task_t *target = find_pid_locked(self, pid);
    bool result = false;
    if (target && target->status == JLOS_TASK_ZOMBIE && (uint32_t)target->exit_code == expected_exit) {
        result = true;
    }
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    return result;
}

int32_t jlos_task_fd_malloc(jlos_task_t *task, jlos_task_fd_type_t type)
{
    for (int i = 3; i < JLOS_TASK_FDS_NUM; i++) {
        if (task->fds[i].type == JLOS_TASK_FD_UNUSED) {
            task->fds[i].type = type;
            return i;
        }
    }
    return -1;
}

jlos_task_fd_t *jlos_task_fd_get(jlos_task_t *task, int32_t fd)
{
    if (fd < 0 || fd >= JLOS_TASK_FDS_NUM) {
        return nullptr;
    }
    if (task->fds[fd].type == JLOS_TASK_FD_UNUSED) {
        return nullptr;
    }
    return &task->fds[fd];
}
void jlos_task_fd_free(jlos_task_t *task, int32_t fd)
{
    if (fd < 0 || fd >= JLOS_TASK_FDS_NUM) {
        return;
    }
    task->fds[fd].type = JLOS_TASK_FD_UNUSED;
    task->fds[fd].obj = nullptr;
    task->fds[fd].flags = 0;
}

void jlos_task_fd_table_put(jlos_task_t *task)
{
    if (!task || !task->fds) {
        return;
    }
    for (int i = 0; i < JLOS_TASK_FDS_NUM; i++) {
        jlos_task_fd_t *e = &task->fds[i];
        switch (e->type) {
            case JLOS_TASK_FD_PIPE:
                if (e->obj) {
                    jlos_pipe_close((jlos_pipe_t *)e->obj);
                    jlos_pipe_ref_dec((jlos_pipe_t *)e->obj);
                }
                break;
            case JLOS_TASK_FD_FILE:
                if (e->obj) {
                    jlos_vfs_close((jlos_vfs_file_t *)e->obj);
                }
                break;
            case JLOS_TASK_FD_NET_SOCKET:
                if (e->obj) {
                    jlos_socket_put((jlos_socket_t *)e->obj);
                }
                break;
            default:
                break;
        }
        e->type = JLOS_TASK_FD_UNUSED;
        e->obj = nullptr;
        e->flags = 0;
    }
}

static jlos_task_t *jlos_idle_task_alloc(void)
{
    uint8_t *stack_base = nullptr;
    uint32_t stack_size = 0;
    jlos_arch_boot_stack_info(&stack_base, &stack_size);

    jlos_task_t *idle = (jlos_task_t *)jlos_kalloc(sizeof(jlos_task_t));
    if (!idle) {
        return nullptr;
    }
    jlos_task_init_1(idle, "idle");
    idle->mm = nullptr;
    idle->is_user_process = false;
    idle->fds = nullptr;
    idle->user_stack = nullptr;
    idle->user_stack_size = 0;
    idle->stack = stack_base;
    idle->stack_size = stack_size;
    jlos_task_status_switch(idle, JLOS_TASK_RUNNING, 0, 0);
    return idle;
}

void jlos_task_manager_init()
{
    jlos_task_manager_t *self = &s_task_manager;
    self->max_tasks = JLOS_TASK_DEFAULT_MAX_NUM;
    self->tasks = (jlos_task_t **)jlos_kalloc(sizeof(jlos_task_t *) * self->max_tasks);
    if (!self->tasks) {
        goto halt;
    }
    jlos_memset(self->tasks, 0, sizeof(jlos_task_t *) * self->max_tasks);

    jlos_atomic_set(&s_next_pid, 1);
    jlos_spinlock_init(&self->manager_lock);
    jlos_hash_chain_init(&self->pid_hash, JLOS_TASK_PID_HASH_SIZE, jlos_hash_uint32, pid_hash_cmp);
    jlos_list_init(&self->zombie_head);
    jlos_timer_wheel_init(&self->sleep_wheel, jlos_timek_get_ticks());
    for (uint32_t c = 0; c < JLOS_MAX_CPUS; c++) {
        jlos_task_runqueue_t *rq = &self->rq[c];
        jlos_spinlock_init(&rq->lock);
        rq->nonempty = 0;
        for (uint32_t l = 0; l < JLOS_TASK_MLFQ_LEVELS; l++) {
            jlos_list_init(&rq->queue[l].head);
            rq->queue[l].count = 0;
        }
    }
    self->idle_task[0] = jlos_idle_task_alloc();
    if (!self->idle_task[0]) {
        goto halt;
    }
    self->idle_task[0]->pid = 0;
    self->tasks[0] = self->idle_task[0];
    self->idle_task[0]->slot_idx = 0;
    self->num_tasks = 1;
    jlos_hash_chain_insert(&self->pid_hash, &self->idle_task[0]->pid, &self->idle_task[0]->pid_hash_node);
    jlos_hal_set_current_task(self->idle_task[0]);
    return;
halt:
    for (;;) {
        jlos_hal_halt();
    }
}

void jlos_task_manager_destroy(jlos_task_manager_t* self)
{
    if (!self) {
        return;
    }
    for (;;) {
        uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
        if (self->num_tasks == 0) {
            jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
            break;
        }
        jlos_task_t *t = self->tasks[self->num_tasks - 1];
        jlos_hash_chain_remove(&self->pid_hash, &t->pid_hash_node);
        jlos_timer_wheel_del(&t->sleep_node);
        if (!jlos_list_empty(&t->zombie_node)) {
            jlos_list_del_init(&t->zombie_node);
        }
        self->tasks[self->num_tasks - 1] = nullptr;
        self->num_tasks--;
        t->slot_idx = -1;
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
        task_destroy(t);
    }
    jlos_hash_chain_destroy(&self->pid_hash);
    jlos_kfree(self->tasks);
    self->tasks = nullptr;
    self->max_tasks = 0;
    g_task_manager_ptr = nullptr;
}

jlos_task_t *jlos_task_manager_find_pid(jlos_task_manager_t *self, uint32_t pid)
{
    if (!self) {
        return nullptr;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    jlos_task_t *t = find_pid_locked(self, pid);
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    return t;
}

bool jlos_task_manager_add_task(jlos_task_manager_t* self, jlos_task_t *task)
{
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    if (self->num_tasks >= self->max_tasks) {
        uint32_t new_max = self->max_tasks << 1;
        jlos_task_t **new_tasks = (jlos_task_t **)jlos_kalloc(sizeof(jlos_task_t *) * new_max);
        if (!new_tasks) {
            jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
            return false;
        }
        jlos_memcpy(new_tasks, self->tasks, sizeof(jlos_task_t *) * self->max_tasks);
        jlos_memset(new_tasks + self->max_tasks, 0, sizeof(jlos_task_t *) * (new_max - self->max_tasks));
        jlos_kfree(self->tasks);
        self->tasks = new_tasks;
        self->max_tasks = new_max;
    }
    self->tasks[self->num_tasks] = task;
    task->slot_idx = self->num_tasks;
    self->num_tasks++;
    jlos_hash_chain_insert(&self->pid_hash, &task->pid, &task->pid_hash_node);
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    return true;
}

static void sleep_expire(jlos_timer_wheel_node_t *node, void *ctx)
{
    jlos_task_t *t = container_of(node, jlos_task_t, sleep_node);
    t->sleeping = false;
    if (t->status == JLOS_TASK_BLOCKED) {
        jlos_task_status_switch(t, JLOS_TASK_READY, 0, 0);
    }
    (void)ctx;
}

void jlos_task_manager_schedule(jlos_task_manager_t* self)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!self || !current_task) {
        return;
    }
    if (current_task->preempt_count > 0) {
        jlos_hal_set_need_resched(true);
        return;
    }

    uint32_t sched_eflags = jlos_hal_irq_save();
    current_task->in_schedule = true;

    jlos_task_t *prev = current_task;
    if (prev->status == JLOS_TASK_RUNNING) {
        if (prev->sleeping) {
            jlos_task_status_switch(prev, JLOS_TASK_BLOCKED, 0, 0);
        } else if (prev != self->idle_task[jlos_hal_get_cpu_id()]) {
            if (prev->yield || !prev->remain_slice) {
                if (!prev->remain_slice && prev->priority < JLOS_TASK_MLFQ_LEVELS - 1) {
                    prev->priority++;
                    prev->default_slice = (2U << prev->priority);
                }
            }
            jlos_task_status_switch(prev, JLOS_TASK_READY, 0, 0);
        }
    }

    jlos_list_head_t reap_list;
    jlos_list_init(&reap_list);
    {
        uint32_t mgr_flags = jlos_spin_lock_irqsave(&self->manager_lock);
        if (!jlos_list_empty(&self->zombie_head)) {
            jlos_list_head_t *pos, *n;
            jlos_list_for_each_safe(pos, n, &self->zombie_head) {
                jlos_task_t *z = container_of(pos, jlos_task_t, zombie_node);
                if (z == prev || jlos_hal_is_task_in_use(z)) {
                    continue;
                }
                jlos_list_del_init(&z->zombie_node);
                if (!task_unlink_locked(self, z)) {
                    jlos_list_add_tail(&z->zombie_node, &self->zombie_head);
                    continue;
                }
                jlos_list_add_tail(&z->zombie_node, &reap_list);
            }
        }
        jlos_timer_wheel_advance(&self->sleep_wheel, jlos_timek_get_ticks(), sleep_expire, self);
        jlos_spin_unlock_irqrestore(&self->manager_lock, mgr_flags);
    }
    {
        jlos_list_head_t *pos, *n;
        jlos_list_for_each_safe(pos, n, &reap_list) {
            jlos_task_t *z = container_of(pos, jlos_task_t, zombie_node);
            jlos_list_del_init(&z->zombie_node);
            task_destroy(z);
        }
    }

    jlos_task_t *next = rq_dequeue(self);
    if (!next) {
        jlos_sched_balance(self);
        next = rq_dequeue(self);
    }
    if (!next) {
        next = self->idle_task[jlos_hal_get_cpu_id()];
    }
    if (next == prev) {
        jlos_task_status_switch(prev, JLOS_TASK_RUNNING, 0, 0);
        jlos_hal_set_need_resched(false);
        prev->in_schedule = false;
        jlos_hal_irq_restore(sched_eflags);
        return;
    }
    
    int32_t idx;
    {
        uint32_t mgr_flags = jlos_spin_lock_irqsave(&self->manager_lock);
        idx = next->slot_idx;
        if (idx < 0 || (uint32_t)idx >= self->num_tasks || self->tasks[idx] != next) {
            idx = -1;
            for (uint32_t i = 0; i < self->num_tasks; i++) {
                if (self->tasks[i] == next) {
                    idx = i;
                    next->slot_idx = i;
                    break;
                }
            }
        }
        jlos_spin_unlock_irqrestore(&self->manager_lock, mgr_flags);
    }

    if (idx < 0) {
        printk_err("next = %p not in tasks[], fallback failed\n", next);
        jlos_task_status_switch(prev, JLOS_TASK_RUNNING, 0, 0);
        prev->in_schedule = false;
        jlos_hal_irq_restore(sched_eflags);
        return;
    }

    jlos_paging_switch(next->mm ? next->mm->pc : &s_kernel_paging_context);
    jlos_arch_tss_set_ctx((uintptr_t)(next->stack + next->stack_size));
    jlos_arch_task_ext_switch();
    
    jlos_hal_set_prev_task(prev);
    jlos_hal_set_current_task(next);
    jlos_task_status_switch(next, JLOS_TASK_RUNNING, 0, 0);
    jlos_hal_set_need_resched(false);

    jlos_hal_context_switch(&prev->sp.value, next->sp.value);
    jlos_sched_finish_switch();
    current_task = jlos_hal_current_task();
    if (current_task) {
        current_task->in_schedule = false;
    }
    jlos_hal_irq_restore(sched_eflags);
}

jlos_task_t *jlos_task_manager_curr_task_on_tick(jlos_task_manager_t *self)
{
    if (!self) {
        return nullptr;
    }
    jlos_task_t *curr = jlos_hal_current_task();
    if (!curr) {
        return nullptr;
    }
    if (curr == self->idle_task[jlos_hal_get_cpu_id()]) {
        return nullptr;
    }
    if (curr && curr->status == JLOS_TASK_RUNNING) {
        if (curr->remain_slice > 0) {
            curr->remain_slice--;
        }
    }
    return curr;
}

void jlos_task_manager_tick_and_schedule(jlos_task_manager_t *self)
{
    jlos_task_t *curr = jlos_task_manager_curr_task_on_tick(self);
    bool resched = jlos_hal_need_resched();
    if (!curr || curr->status != JLOS_TASK_RUNNING || (KERNEL_CONFIG_PREEMPTIVE && !curr->remain_slice)) {
        resched = true;
    }
    if (curr && curr->preempt_count > 0) {
        if (resched) {
            jlos_hal_set_need_resched(true);
        }
        return;
    }
    if (resched) {
        jlos_task_manager_schedule(self);
    }
}

static jlos_task_t *jlos_process_fork_inner(jlos_task_manager_t *self, jlos_task_t *parent, const jlos_cpu_state_t *parent_trapframe, uint32_t clone_flags, uint32_t child_stack)
{
    jlos_task_t *child = (jlos_task_t *)jlos_memory_slab_cache_alloc(s_task_cache);
    if (!child) {
        return nullptr;
    }
    if (!JLOS_KERN_PTR_VALID(child, sizeof(jlos_task_t))) {
        printk_err("[fk-OV] task=%p (sz=%u) below writable min; rollback OOM\n",
               child, sizeof(jlos_task_t));
        jlos_kfree(child);
        return nullptr;
    }
    *child = *parent;
    child->status = JLOS_TASK_BLOCKED;
    jlos_arch_task_ext_init(child);
    child->stack = (uint8_t *)jlos_kalloc(JLOS_TASK_STACK_SIZE);
    child->stack_size = JLOS_TASK_STACK_SIZE;
    if (child->stack) {
        if (!JLOS_KERN_PTR_VALID(child->stack, JLOS_TASK_STACK_SIZE)) {
            printk_err("[fk-OV] stack=%p (sz=%u) below writable min; rollback OOM\n",
                   child->stack, (unsigned)JLOS_TASK_STACK_SIZE);
            jlos_kfree(child->stack);
            child->stack = nullptr;
        }
    }

    child->pid = (uint32_t)jlos_atomic_inc_return(&s_next_pid);
    child->parent_pid = parent->pid;
    child->waiting_pid = child->pid;
    child->sleeping = false;
    child->errno = 0;
    child->syscall_tf = nullptr;
    child->signal_pending = 0;
    child->exit_code = TASK_EXIT_DEFAULT;
    child->remain_slice = parent->default_slice;
    child->kthread = nullptr;
    task_reset_run_state(child);

    if (parent->fds) {
        child->fds = (jlos_task_fd_t *)jlos_memory_slab_cache_alloc(s_task_fds_cache);
        if (child->fds) {
            jlos_memcpy(child->fds, parent->fds, sizeof(jlos_task_fd_t) * JLOS_TASK_FDS_NUM);
        } else {
            child->fds = nullptr;
        }
    } else {
        child->fds = nullptr;
    }

    if (!child->stack || (parent->fds && !child->fds)) {
        goto ROLLBACK_OOM;
    }

    if (clone_flags & JLOS_CLONE_VM) {
        child->mm = parent->mm;
        jlos_mm_ref_inc(child->mm);
    } else {
        if (child->is_user_process && jlos_task_create_user_mm(child) < 0) {
            goto ROLLBACK_OOM;
        }
        if (parent->mm && child->mm) {
            jlos_mm_clone_user(child->mm, parent->mm);
        }
    }

    jlos_arch_task_copy_thread(child, parent_trapframe, child->stack, child->stack_size, child_stack);

    if (child->fds) {
        for (int i = 0; i < JLOS_TASK_FDS_NUM; i++) {
            jlos_task_fd_t *e = &child->fds[i];
            if (!e->obj) {
                continue;
            }
            switch (e->type) {
                case JLOS_TASK_FD_PIPE:
                    jlos_pipe_ref_inc((jlos_pipe_t *)e->obj);
                    break;
                case JLOS_TASK_FD_FILE:
                    jlos_vfs_file_get((jlos_vfs_file_t *)e->obj);
                    break;
                case JLOS_TASK_FD_NET_SOCKET:
                    jlos_socket_get((jlos_socket_t *)e->obj);
                    break;
                default:
                    break;
            }
        }
    }
    if (!jlos_task_manager_add_task(self, child)) {
        jlos_task_fd_table_put(child);
        jlos_kfree(child->stack);
        jlos_kfree(child->fds);
        if (child->mm) {
            jlos_mm_destroy(child->mm);
            child->mm = nullptr;
        }
        jlos_kfree(child);
        return nullptr;
    }
    jlos_task_status_switch(child, JLOS_TASK_READY, 0, 0);
    return child;

ROLLBACK_OOM:
    jlos_kfree(child->stack);
    jlos_kfree(child->fds);
    jlos_kfree(child);
    return nullptr;
}

jlos_task_t *jlos_process_fork(jlos_task_manager_t *self, jlos_task_t *parent, const jlos_cpu_state_t *parent_trapframe)
{
    
    return jlos_process_fork_inner(self, parent, parent_trapframe, 0, 0);
    
}

jlos_task_t *jlos_process_clone(jlos_task_manager_t *self, jlos_task_t *parent, const jlos_cpu_state_t *parent_trapframe,
    uint32_t clone_flags, uint32_t child_stack)
{
    return jlos_process_fork_inner(self, parent, parent_trapframe, clone_flags, child_stack);
}

static void wake_waiter_locked(jlos_task_manager_t *self, uint32_t exited_pid)
{
    jlos_task_t *exited = find_pid_locked(self, exited_pid);
    if (exited) {
        if (exited->parent_pid && exited->parent_pid != exited_pid) {
            jlos_task_t *parent = find_pid_locked(self, exited->parent_pid);
            if (parent && parent->status == JLOS_TASK_WAITING && parent->waiting_pid == exited_pid) {
                parent->waiting_pid = parent->pid;
                jlos_task_status_switch(parent, JLOS_TASK_READY, 0, 0);
            }
        }
    }
}

[[noreturn]] void jlos_process_exit(jlos_task_t *task, uint32_t exit_code)
{

    if (!task || !g_task_manager_ptr) {
        goto halt;
    }
    jlos_task_fd_table_put(task);
    jlos_wait_cancel_task(task);

    uint32_t exit_flags = jlos_hal_irq_save();
    jlos_task_status_switch(task, JLOS_TASK_ZOMBIE, 0, exit_code);
    {
        jlos_task_manager_t *mgr = g_task_manager_ptr;
        uint32_t flags = jlos_spin_lock_irqsave(&mgr->manager_lock);
        jlos_task_t *parent = find_pid_locked(mgr, task->parent_pid);
        if (parent && parent->status != JLOS_TASK_ZOMBIE) {
            wake_waiter_locked(mgr, task->pid);
        } else {
            jlos_list_add(&task->zombie_node, &mgr->zombie_head);
        }
        jlos_spin_unlock_irqrestore(&mgr->manager_lock, flags);
    }
    jlos_hal_set_need_resched(true);
    jlos_task_manager_schedule(g_task_manager_ptr);
    
    jlos_hal_irq_restore(exit_flags);
    printk_err("exit: BUG pid=%u returned from schedule!\n", task->pid);
halt:
    for (;;) {
        jlos_hal_halt();
    }
}

bool jlos_need_resched(void)
{
    return g_task_manager_ptr && jlos_hal_need_resched();
}

void jlos_sched_set_need_resched(void)
{
    if (g_task_manager_ptr) {
        jlos_hal_set_need_resched(true);
    }
}

void jlos_sched_set_need_resched_on(uint32_t cpu)
{
    if (g_task_manager_ptr) {
        jlos_hal_set_need_resched_on(cpu, true);
    }
}

void jlos_sched_wake_waiter(jlos_task_manager_t *self, uint32_t exited_pid)
{
    if (!self) {
        return;
    }
    uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
    wake_waiter_locked(self, exited_pid);
    jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
}

static uint32_t rq_task_count(jlos_task_manager_t *self, uint32_t cpu)
{
    jlos_task_runqueue_t *rq = &self->rq[cpu];
    uint32_t fl = jlos_spin_lock_irqsave(&rq->lock);
    uint32_t count = 0;
    for (uint32_t l = 0; l < JLOS_TASK_MLFQ_LEVELS; l++) {
        count += rq->queue[l].count;
    }
    jlos_spin_unlock_irqrestore(&rq->lock, fl);
    return count;
}

static jlos_task_t *rq_steal_cpu(jlos_task_manager_t *self, uint32_t victim, uint32_t target)
{
    jlos_task_runqueue_t *rq = &self->rq[victim];
    jlos_task_t *picked = nullptr;
    uint32_t flags = jlos_spin_lock_irqsave(&rq->lock);
    for (uint32_t l = 0; l < JLOS_TASK_MLFQ_LEVELS && !picked; l++) {
        if (!(rq->nonempty & (1U << l))) {
            continue;
        }
        jlos_list_head_t *pos;
        jlos_list_for_each(pos, &rq->queue[l].head) {
            jlos_task_t *t = container_of(pos, jlos_task_t, rq_node);
            if (t->on_cpu) {
                continue;
            }
            jlos_list_del_init(&t->rq_node);
            if (--rq->queue[l].count == 0) {
                rq->nonempty &= ~(1U << l);
            }
            t->on_rq = false;
            JLOS_TASK_WRITE_CPU(t, target);
            picked = t;
            break;
        }
    }
    jlos_spin_unlock_irqrestore(&rq->lock, flags);
    return picked;
}

void jlos_sched_balance(jlos_task_manager_t *self)
{
    if (!self || jlos_hal_num_cpus() <= 1) {
        return;
    }
    uint32_t cpu = jlos_hal_get_cpu_id();
    uint32_t busiest = cpu;
    uint32_t max_count = 0;
    for (uint32_t c = 0; c < jlos_hal_num_cpus(); c++) {
        if (c == cpu) {
            continue;
        }
        uint32_t count = rq_task_count(self, c);
        if (count > max_count) {
            max_count = count;
            busiest = c;
        }
    }
    if (busiest == cpu || max_count == 0) {
        return;
    }
    jlos_task_t *t = rq_steal_cpu(self, busiest, cpu);
    if (t) {
        rq_enqueue(self, t);
    }
}

void jlos_sched_init_cpu(void)
{
    jlos_task_manager_t *self = g_task_manager_ptr;
    if (!self) {
        return;
    }
    uint32_t cpu = jlos_hal_get_cpu_id();
    if (self->idle_task[cpu]) {
        return;
    }
    jlos_task_t *idle = jlos_idle_task_alloc();
    if (!idle) {
        for (;;) {
            jlos_hal_halt();
        }
    }
    jlos_task_manager_add_task(self, idle);
    self->idle_task[cpu] = idle;
    jlos_hal_set_current_task(idle);
}

int32_t jlos_signal_send(jlos_task_t *t, uint32_t sig)
{
    if (!t || sig == 0 || sig >= JLOS_SIGNAL_NUM) {
        return -1;
    }
    if (sig == JLOS_SIGKILL) {
        if (t->status == JLOS_TASK_ZOMBIE) {
            return 0;
        }
        if (t == jlos_hal_current_task()) {
            jlos_process_exit(t, sig);
        }
        t->signal_pending |= (1u << sig);
        jlos_task_wakeup(t);
        return 0;
    }
    t->signal_pending |= (1u << sig);
    return 0;
}

void jlos_signal_check_deliver(jlos_task_t *t, jlos_cpu_state_t *tf)
{
    if (!t || !tf) {
        return;
    }
    uint32_t pend = t->signal_pending;
    while (pend) {
        uint32_t sig = __builtin_ctz(pend);
        pend &= ~(1u << sig);
        t->signal_pending &= ~(1u << sig);
        if (sig == 0) {
            continue;
        }
        uintptr_t h = t->signal_handlers[sig];
        if (h == 1) {
            continue;
        }
        if (h != 0) {
            jlos_arch_signal_frame_setup(tf, sig, h);
            return;
        }
        if (sig == JLOS_SIGKILL || sig == JLOS_SIGSEGV || sig == JLOS_SIGTERM) {
            jlos_process_exit(t, sig);
        }
    }
}

void jlos_task_sleep_until(jlos_task_manager_t *self, uint32_t wake_tick)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!self || !current_task) {
        return;
    }
    if (!jlos_can_sleep()) {
        jlos_might_sleep("task_sleep_until");
        return;
    }
    current_task->sleep_node.expires = wake_tick;
    current_task->sleeping = true;
    jlos_task_status_switch(current_task, JLOS_TASK_BLOCKED, 0, 0);
    {
        uint32_t flags = jlos_spin_lock_irqsave(&self->manager_lock);
        jlos_timer_wheel_del(&current_task->sleep_node);
        jlos_timer_wheel_add(&self->sleep_wheel, &current_task->sleep_node);
        jlos_spin_unlock_irqrestore(&self->manager_lock, flags);
    }

    jlos_task_manager_schedule(self);
}

const char *jlos_task_status_map_str(uint32_t status)
{
    switch (status) {
        case JLOS_TASK_READY :
            return "ready";
        case JLOS_TASK_RUNNING :
            return "running";
        case JLOS_TASK_BLOCKED :
            return "blocked";
        case JLOS_TASK_ZOMBIE :
            return "zombie";
        case JLOS_TASK_WAITING :
            return "waiting";
        default:
            break;
    }
    return "error";
}

void jlos_task_wakeup(jlos_task_t *task)
{
    if (!task) {
        return;
    }
    if (task->sleeping) {
        task->sleeping = false;
        if (g_task_manager_ptr) {
            uint32_t flags = jlos_spin_lock_irqsave(&g_task_manager_ptr->manager_lock);
            jlos_timer_wheel_del(&task->sleep_node);
            jlos_spin_unlock_irqrestore(&g_task_manager_ptr->manager_lock, flags);
        }
    }
    if (task->status == JLOS_TASK_RUNNING || task->status == JLOS_TASK_ZOMBIE) {
        return;
    }
    jlos_wait_cancel_task(task);
    jlos_task_status_switch(task, JLOS_TASK_READY, 0, 0);
}

static int nanosleep_wakeup(jlos_hrtimer_t *timer)
{
    jlos_hrtimer_sleeper_t *sleeper = container_of(timer, jlos_hrtimer_sleeper_t, timer);
    jlos_task_t *task = sleeper->task;
    sleeper->task = nullptr;
    if (task) {
        jlos_task_wakeup(task);
    }
    return 0;
}

void jlos_task_sleep_hrtimer(jlos_task_manager_t *self, uint64_t ns)
{
    jlos_task_t *current_task = jlos_hal_current_task();
    if (!self || !current_task) {
        return;
    }
    if (!jlos_can_sleep()) {
        jlos_might_sleep("task_sleep_hrtimer");
        return;
    }
    jlos_hrtimer_sleeper_t sleeper;
    sleeper.task = current_task;
    jlos_hrtimer_init(&sleeper.timer, nanosleep_wakeup, nullptr);
    current_task->sleeping = true;
    jlos_task_status_switch(current_task, JLOS_TASK_BLOCKED, 0, 0);
    jlos_hrtimer_start(jlos_hrtimer_get_base(), &sleeper.timer, ns, 0, JLOS_HRTIMER_MODE_REL);
    jlos_task_manager_schedule(self);
}

static uintptr_t jlos_exec_setup_user_stack(jlos_task_t *task, int argc, char *const argv[], char *const envp[])
{
    uintptr_t stack_base = JLOS_TASK_USER_STACK_TOP - JLOS_TASK_USER_STACK_SIZE;
    for (uintptr_t addr = stack_base; addr <= JLOS_TASK_USER_STACK_TOP; addr += JLOS_PAGE_FRAME_SIZE) {
        void *frame = jlos_page_frame_malloc();
        if (!frame) {
            return 0;
        }
        if (!jlos_paging_map(task->mm->pc, addr, VIRT_TO_PHYS(frame), JLOS_PG_USER_RW | JLOS_PG_EXEC)) {
            jlos_page_frame_free(frame);
            return 0;
        }
    }
    jlos_paging_switch(task->mm->pc);
    jlos_hal_uaccess_begin();
    uintptr_t sp = JLOS_TASK_USER_STACK_TOP;
    uintptr_t envp_addrs[JLOS_EXECVE_MAX_ARGS];
    int envc = 0;
    if (envp) {
        for (int i = 0; envp[i] && i < JLOS_EXECVE_MAX_ARGS; i++) {
            size_t len = jlos_strlen(envp[i]) + 1;
            sp -= len;
            jlos_memcpy((void *)sp, envp[i], len);
            envp_addrs[i] = sp;
            envc = i + 1;
        }
    }
    uintptr_t argv_addr[JLOS_EXECVE_MAX_ARGS];
    int eff_argc = 0;
    if (argv) {
        for (int i = 0; i < argc && i < JLOS_EXECVE_MAX_ARGS; i++) {
            size_t len = jlos_strlen(argv[i]) + 1;
            sp -= len;
            jlos_memcpy((void *)sp, argv[i], len);
            argv_addr[i] = sp;
            eff_argc = i + 1;
        }
    }
    size_t ptr_size = sizeof(uintptr_t);
    sp &= ~(ptr_size - 1);
    sp -= ptr_size;
    *(uintptr_t *)sp = 0;

    for (int i = envc - 1; i >= 0; i--) {
        sp -= ptr_size;
        *(uintptr_t *)sp = envp_addrs[i];
    }
    sp -= ptr_size;
    *(uintptr_t *)sp = 0;
    for (int i = eff_argc - 1; i >= 0; i--) {
        sp -= ptr_size;
        *(uintptr_t *)sp = argv_addr[i];
    }
    sp -= ptr_size;
    *(int *)sp = eff_argc;

    jlos_hal_uaccess_end();
    return sp;
}

int jlos_process_exec_elf(jlos_task_t *task, const char *path, int argc, char *const argv[], char *const envp[])
{
    jlos_vfs_file_t *file = jlos_vfs_open(path, JLOS_VFS_O_RDONLY, 0);
    if (!file) {
        printk_err("failed to open %s\n", path);
        return -1;
    }
    if (g_task_manager_ptr) {
        uint32_t flags = jlos_spin_lock_irqsave(&g_task_manager_ptr->manager_lock);
        jlos_hash_chain_remove(&g_task_manager_ptr->pid_hash, &task->pid_hash_node);
        jlos_spin_unlock_irqrestore(&g_task_manager_ptr->manager_lock, flags);
    }
    if (task->mm) {
        jlos_mm_destroy(task->mm);
        task->mm = nullptr;
    }
    jlos_task_unmap_user_stack(task);
    if (!task->stack) {
        task->stack = (uint8_t *)jlos_kalloc(JLOS_TASK_STACK_SIZE);
        if (!task->stack) {
            jlos_vfs_close(file);
            jlos_process_exit(task, TASK_EXIT_PAGE_FAULT);
            return -1;
        }
        task->stack_size = JLOS_TASK_STACK_SIZE;
        jlos_memset(task->stack, 0, JLOS_TASK_STACK_SIZE);
    }
    
    task->mm = jlos_mm_create();
    if (!task->mm) {
        jlos_vfs_close(file);
        jlos_process_exit(task, TASK_EXIT_PAGE_FAULT);
        return -1;
    }
    
    jlos_arch_paging_context_tables_clone(task->mm->pc, &s_kernel_paging_context);

    uintptr_t entry;
    if (!jlos_elf_load(task->mm, file, &entry)) {
        printk_err("elf_load failed\n");
        jlos_vfs_close(file);
        jlos_mm_destroy(task->mm);
        task->mm = nullptr;
        jlos_process_exit(task, TASK_EXIT_PAGE_FAULT);
        return -1;
    }
    jlos_vfs_close(file);

    jlos_rbtree_node_t *last = jlos_rbtree_last(&task->mm->vma_tree);
    if (last) {
        jlos_vma_t *vma = jlos_rbtree_entry(last, jlos_vma_t, rb_node);
        task->mm->brk_start = JLOS_PAGE_ALIGN_UP(vma->end);
        task->mm->brk_end = task->mm->brk_start;
        task->mm->brk_limit = JLOS_TASK_USER_BRK_LIMIT;
    }

    jlos_task_create_user_stack(task);
    uintptr_t user_stack_top = jlos_exec_setup_user_stack(task, argc, argv, envp);
    if (user_stack_top == 0) {
        jlos_process_exit(task, TASK_EXIT_PAGE_FAULT);
        return -1;
    }
    task->is_user_process = true;
    task->signal_pending = 0;
    jlos_memset(task->signal_handlers, 0, sizeof(task->signal_handlers));
    if (!task->fds) {
        task->fds = (jlos_task_fd_t *)jlos_memory_slab_cache_alloc(s_task_fds_cache);
        if (task->fds) {
            for (uint32_t i = 0; i < 3 && i < JLOS_TASK_FDS_NUM; i++) {
                task->fds[i].type = JLOS_TASK_FD_CONSOLE;
                task->fds[i].obj = nullptr;
                task->fds[i].flags = i ? JLOS_TASK_FD_WRITE_ONLY : JLOS_TASK_FD_READ_ONLY;
            }
            for (uint32_t i = 3; i < JLOS_TASK_FDS_NUM; i++) {
                task->fds[i].type = JLOS_TASK_FD_UNUSED;
                task->fds[i].obj = nullptr;
                task->fds[i].flags = 0;
            }
        }
    }
    jlos_cpu_state_init(&task->cpustate);
    if (task != jlos_hal_current_task()) {
        jlos_mmu_t *mmu = jlos_mmu_get_kernel();
        jlos_arch_task_init_arch_user(&task->cpustate,
            mmu, (void(*)(void))entry, task->stack, task->stack_size, user_stack_top);
    }

    if (g_task_manager_ptr) {
        uint32_t flags = jlos_spin_lock_irqsave(&g_task_manager_ptr->manager_lock);
        jlos_hash_chain_insert(&g_task_manager_ptr->pid_hash, &task->pid, &task->pid_hash_node);
        jlos_spin_unlock_irqrestore(&g_task_manager_ptr->manager_lock, flags);
    }
    if (task->syscall_tf) {
        jlos_paging_switch(task->mm->pc);
        jlos_cpu_state_set_user_entry(task->syscall_tf, entry, user_stack_top);
        return 0;
    }

    jlos_arch_exec_return(task->mm->pc, entry, user_stack_top);
    return 0;
}

void jlos_sched_finish_switch(void)
{
    jlos_task_t *prev = jlos_hal_prev_task();
    if (!prev) {
        return;
    }
    jlos_task_manager_t *self = g_task_manager_ptr;
    uint32_t cpu = prev->cpu;
    bool need_resched = (prev->status == JLOS_TASK_READY);
    if (self && cpu < jlos_hal_num_cpus()) {
        uint32_t fl = jlos_spin_lock_irqsave(&self->rq[cpu].lock);
        prev->on_cpu = false;
        jlos_spin_unlock_irqrestore(&self->rq[cpu].lock, fl);
    } else {
        prev->on_cpu = false;
    }
    jlos_hal_set_prev_task(nullptr);
    if (need_resched) {
        jlos_sched_set_need_resched_on(cpu);
    }
}

void jlos_wait_queue_init(jlos_wait_queue_t *queue)
{
    if (!queue) {
        return;
    }
    jlos_spinlock_init(&queue->lock);
    jlos_list_init(&queue->head);
}

void jlos_wait_prepare_locked(jlos_wait_queue_t *queue, jlos_task_t *task, jlos_wait_cancel_fn cancel, void *ctx)
{
    jlos_list_add_tail(&task->wait_node, &queue->head);
    jlos_write_once(&task->wait_queue, queue);
    task->wait_cancel = cancel;
    task->wait_ctx = ctx;
}

static void jlos_wait_clear_locked(jlos_task_t *task)
{
    jlos_write_once(&task->wait_queue, nullptr);
    task->wait_cancel = nullptr;
    task->wait_ctx = nullptr;
}

jlos_task_t *jlos_wait_dequeue_locked(jlos_wait_queue_t *queue)
{
    if (jlos_list_empty(&queue->head)) {
        return nullptr;
    }
    jlos_task_t *task = container_of(queue->head.next, jlos_task_t, wait_node);
    jlos_list_del_init(&task->wait_node);
    if (jlos_read_once(&task->wait_queue) == queue) {
        jlos_wait_clear_locked(task);
    }
    return task;
}

static void jlos_wait_cancel_locked(jlos_wait_queue_t *queue, jlos_task_t *task)
{
    if (!jlos_list_empty(&task->wait_node)) {
        jlos_list_del_init(&task->wait_node);
    }
    if (task->wait_cancel) {
        task->wait_cancel(task, task->wait_ctx);
    }
    if (jlos_read_once(&task->wait_queue) == queue) {
        jlos_wait_clear_locked(task);
    }
}

void jlos_wait_cancel_task(jlos_task_t *task)
{
    if (!task) {
        return;
    }
    for (;;) {
        jlos_wait_queue_t *queue = jlos_read_once(&task->wait_queue);
        if (!queue) {
            return;
        }
        uint32_t flags = jlos_spin_lock_irqsave(&queue->lock);
        if (jlos_read_once(&task->wait_queue) != queue) {
            jlos_spin_unlock_irqrestore(&queue->lock, flags);
            continue;
        }
        jlos_wait_cancel_locked(queue, task);
        jlos_spin_unlock_irqrestore(&queue->lock, flags);
        return;
    }
}

static void jlos_task_caches_init(void)
{
    s_task_cache =
        jlos_memory_slab_cache_create("jlos_task", sizeof(jlos_task_t), JLOS_ARCH_EXT_STATE_ALIGN, 0, nullptr, nullptr);
    s_task_fds_cache =
        jlos_memory_slab_cache_create("jlos_task_fds", sizeof(jlos_task_fd_t) * JLOS_TASK_FDS_NUM, sizeof(void *), 0, nullptr, nullptr);
}

JLOS_INITCALL(JLOS_INITCALL_SUBSYS, jlos_task_caches_init);
JLOS_INITCALL(JLOS_INITCALL_CORE, jlos_task_manager_init);
