# JLOS 开发历史日志（history_update.md）

> 本文件为历史归档：完整开发日志（v1.0 起）+ v2.3 及以前历史版本档案 + 2026-11-14 自 update_plan.md 迁入的历史记录（版本变更日志 v3.1–v4.4、Phase 0..10、已解决遗留归档、2026-10-26 扫描快照）。
> 当前计划与待办以 update_plan.md 为准，本文件仅用于追溯。

***

## 2026-11-14 迁入：update_plan.md 历史归档（版本变更日志 v3.1–v4.4 / Phase 0..10 / 已解决遗留归档 / 2026-10-26 扫描快照）

## 版本变更日志（v4.4–v3.1，自 update_plan.md 页首迁出）

> v4.4 变更：**ARM64/AArch64 架构移植完成**（多架构目标 P2 落地）——启动链（boot.S EL2→EL1 + 早期页表 + FDT + PL011）/ 真实分页 / 中断异常 / 信号 / syscall / 惰性 FPU / 通用 NIC 抽象 + virtio-net（udp/http 真实跑通）全通，单核 54/54；**ARM64 SMP 完成**（PSCI AP 启动 + GIC per-CPU + SGI IPI + TLB shootdown + per-CPU tick，`-smp 4` 54/54；QEMU virt/gic-v3 验证，无真机）。关键根因：`.data..percpu` 段被 linker `.data.*` 通配符吞致 per-CPU 机制失效（多核总根因）、ESR 翻译 WnR 漏判 CEL、AP per-CPU 继承 BSP 运行时状态、AP 启动栈/idle 栈共用、AP 自建 identity、GIC SGI 未使能（详见 Phase 10.1）。另完成 arm64 A/B 优化（A: FPU owner per-CPU + PAN/uaccess；B: ASID + memcpy/memset 汇编 + 2MB 大页 + IPI 合并，详见 Phase 10.2）。arm64 0 警告，x86-64/32 0 警告 0 错误。

> v4.3 变更：64 位化 8 步全部完成 + 运行时验证 54/54 全 PASS。关键修复：fork 子进程 rax 返回值（64 位分支遗漏设 0）、signal_handlers uintptr_t 升级、syscall ABI 64 位化（jlcy syscall() 参数 uintptr_t + mmap_arg_struct_t.addr uintptr_t）、中断处理链返回类型 uintptr_t、TSS 104 字节布局、GDT 语义化宏、signal frame 偏移量 sizeof(uintptr_t)。双架构 0 警告 0 错误，VMware 4 核 54/54 全 PASS。

> v4.2 变更：C23 标准升级完成（-std=gnu2x + nullptr/[[noreturn]]/static_assert/typeof + 删除 types.h 冲突定义）；slab per-CPU partial 跨核 free 损坏修复（per-CPU lock + limbo 哨兵 + owner 字段，SLUB 风格加锁版）+ reap_all_zombies 无限循环修复（prev_task 占用检查）；清理诊断 printk + 删除废弃 atomic64 代码。54/54 全 PASS。

> v4.1 变更：确立项目核心愿景——"基于现代计算机世界全面成果，一气呵成、优雅、充分利用近几十年计算机发展成果的内核"（非 Linux 复制品）。后续路线更新：C23 标准升级（先于 64 位化——语言基础设施先于架构变更，64 位化重写代码时直接用现代语法避免返工）；64 位化（P1）采用同目录 + #ifdef 方式（CONFIG_X86_32/CONFIG_X86_64，同时支持 32/64 位，嵌入式场景保留 32 位）。

> v4.0 变更：SMP 8 步全部完成——per-CPU 基础 + LAPIC + ACPI/AP 启动 + 中断改造 + IPI/TLB shootdown + 调度器 SMP 化 + 锁优化 + IOAPIC。衡生竞态修复 3 项：时间系统 SMP 竞态（s_ticks 4 倍速 + monotonic_ns 竞态）、fork 子进程生命周期竞态（rq_enqueue 延后）、zombie reaping 竞态（per-CPU prev_task 防跨核释放）。VMware 4 核 54/54 测试全 PASS。

> v3.9 变更：SMP 升级 Step 1（per-CPU 基础设施：`DEFINE_PER_CPU` + `.data..percpu` section + GS 段访问）与 Step 2（LAPIC 驱动 + fixmap/MMIO/MSR/cache 属性抽象）落地；修复 `jlos_page_frame_get_free` 漏计 per-CPU cache 的记账 bug；确立 SMP 8 步实施计划。

> v3.8 变更：内部测试框架（section-based 自注册 + 12 套件 54 用例全 PASS）+ 修复 jlos_task_sleep_until 缺 schedule + sync 唤醒缺 rq_enqueue/need_resched 两个内核 bug + printk 宽度修饰支持（flags/width 解析）+ 升级优先级纠正（SMP P0 → 64位 P1 → 多架构 P2）。

> v3.7 变更：net 子系统 sk_buff 统一网络缓冲区（head/data/tail/end 四指针 + refcount + 分档分配 + 发送/接收路径零拷贝 + csum_partial/csum_fold 重构）。

> v3.6 变更：FS 缓存统一 page cache（per-inode address_space + get_block + readpage/writepage + 删 buffer_cache + dirent 走 dir->address_space）。

> v3.5 变更：hrtimer 高精度定时器（红黑树 + PIT oneshot + 周期性 tick + sleeper/nanosleep syscall）+ 测试体系改造（initcall TEST 级别自注册 + 测试文件迁移到各子系统 tests/ + tag 规范化 + config.h 移到 include/ + tools/ 目录删除）。

> v3.4 变更：Console 历史回看（F14 日志环形缓冲 + Shift+PgUp/PgDn）+ F15 串口输出宏开关 + framebuffer 列数适配（128×48）。

> v3.3 变更：网络栈 DHCP/DNS 完善（IPv4 广播收发 + 网络配置结构去硬编码 + DHCP 状态机 + DNS 解析器）。

> v3.2 变更：时间子系统升级（clocksource/clock_event_device 分离 + TSC + timekeeping + RTC + wall-clock + 日志真实时间戳 + HAL cpu_relax 抽象）；NTP 同步方案重新设计为用户空间守护进程路线。

> v3.1 变更：与代码逐项核对后修正 5 处过时状态（MM-2 / MT-1 / MT-2 / MT-4 / PAG-5 / F13）；「实施优先级」重写为批次升级路线；开发日志与 v2.3 以前历史档案迁至 history_update.md。

***

## Phase 0: Buddy Page Frame Allocator ✅ 已完成

### 实施结果

| 项                                               | 状态 | 说明                                                    |
| ------------------------------------------------ | ---- | ------------------------------------------------------- |
| Buddy 分配器 (MAX\_ORDER=10, free\_area\[0..10]) | ✅    | 空闲链表节点嵌入物理帧前 8 字节                         |
| Bootstrap Allocator (boot\_alloc)                | ✅    | 按字节分配，page\_alloc 为薄 wrapper                    |
| 两阶段初始化 (boot\_alloc → paging → PFA init)   | ✅    | 经典方案 A                                              |
| 元数据按字节分配 (bitmap/refcount/buddy\_order)  | ✅    | 不再固定 1 页，按实际大小                               |
| mark\_occupied 语义统一                          | ✅    | bitmap=1 + refcount=1 + buddy\_order=INVALID            |
| reserve\_bulk 从 buddy 分配                      | ✅    | 修复 mark\_reserve 循环变量 bug (frame+i)               |
| Linux 风格虚拟布局                               | ✅    | DIRECT\_MAP\_SIZE=896MB, HEAP\_BASE=0xF8000000          |
| 内核堆逐帧映射                                   | ✅    | init\_main + expand\_heap 同构 (物理散、虚拟连)         |
| spinlock 保护                                    | ✅    | s\_pfa\_lock                                            |
| 验证                                             | ✅    | 256MB 全流程通过: ring3 + fork COW + 网络 + 多任务 |

***

## Phase 1: Paging 子系统修复与优化 ✅ 已完成

### 已完成修复

| #      | 项                                                              | 状态 | 位置                   |
| ------ | --------------------------------------------------------------- | ---- | ---------------------- |
| PAG-D1 | PSE 4MB flag 保留 (change\_flags\_1 保留 PS 位)                 | ✅    | paging.c               |
| PAG-D2 | TLB 刷新策略 (非 active context 不刷, active 按 threshold 批量) | ✅    | paging.c               |
| PAG-D3 | Boot allocator 集成 (paging\_init 接收 alloc\_fn)               | ✅    | paging.c               |
| PAG-D4 | Linux 风格虚拟布局 (DIRECT\_MAP\_SIZE=896MB)                    | ✅    | paging.h               |
| PAG-D5 | 内核段权限分离 (.text RO, .data/.bss RW)                        | ✅    | paging.c               |
| PAG-D6 | access\_ok 地址范围 fast check                                  | ✅    | paging.c               |
| PAG-1  | map\_range 回滚用 unmap\_nolock 锁内完成                        | ✅    | paging.c               |
| PAG-2  | Per-context spinlock 替代全局锁                                 | ✅    | paging.h + paging.c    |
| PAG-3  | access\_ok 仅范围检查，删掉页表遍历                             | ✅    | paging.c               |
| PAG-4  | context\_clone 内核 4MB PDE 浅拷贝共享（4KB 内核 PT 仍深拷贝）  | ✅    | paging.c               |
| PAG-5  | context\_destroy 用 num\_page\_tables 短路非 present PDE        | ✅    | paging.c               |
| PAG-8  | COW fault handler 一次锁内完成                                  | ✅    | paging.c               |
| PAG-9  | context\_clone malloc 失败处理                                  | ✅    | paging.c               |
| PAG-11 | fork COW 只遍历 present PDE                                     | ✅    | paging.c + multitask.c |
| PAG-D7 | **flush\_all\_tlb asm 缺 early-clobber（严重 Bug）**：输出约束 `"=r"(cr4)` 允许 GCC 将输入与 `%0` 分配同一寄存器，而 asm 先写 `%0` 再读输入 → 输入被 CR4 值摧毁 → `andl` 退化为 `and %0,%0` 空操作 → PGE 从未翻转，**整个 flush 变空操作**。后果：COW 置 RO 后父进程 TLB 内陈旧 RW 表项存活，写直落共享帧，fork 子进程栈隔离失效（10 子压测间歇 `pressure N FAIL r=0 code=0`，printk 拖慢时序即掩盖）。修复：`"=r"` → `"=&r"` | ✅    | arch/x86/paging.c     |
| PAG-D8 | paging 架构分层：页表原语下沉 arch/x86（pgtable.h + paging_table.c），通用算法留 kernel/paging.c，权限位抽象 `JLOS_PG_*`，ctx 用不透明 `root` 指针（multi-arch 就位） | ✅ | hal/paging.h + arch/x86/paging_table.c |
| PAG-D9 | unmap 用 `jlos_page_frame_refcount_dec` 替代 `free`，对齐 COW refcount 语义（防 fork 后 munmap 共享页误释放） | ✅ | arch/x86/paging_table.c |

***

## Phase 2: Memory Manager 升级 ✅ 已完成

### 已完成修复

| #       | 项                                                                              | 状态 | 位置                     |
| ------- | ------------------------------------------------------------------------------- | ---- | ------------------------ |
| MM-Bug1 | **prev 合并方向错误**（严重 Bug）：header 留在 chunk 地址，size 虚增 → 内存越界 | ✅    | memory\_manager.c free() |
| MM-Bug2 | **next 合并后 self->tail 未更新**：tail 指向被吸收的 chunk → 野指针             | ✅    | memory\_manager.c free() |
| MM-2    | expand\_heap 从逐页 malloc 改为 reserve\_bulk + 批量 map                        | ✅    | memory\_manager.c        |
| MM-2b   | expand\_heap 分配后与 tail 空闲 chunk 合并（减少碎片）                          | ✅    | memory\_manager.c        |

***

## Phase 3: Multitask 调度器升级 ✅ 已完成

### 已完成修复

| #           | 项                                                                                                                                                                                                                                                                                                              | 状态   | 位置                      |
| ----------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------ | ------------------------- |
| MT-Exit     | **exit stub 修复**：asm → C 函数 + cli/sti 原子写 ZOMBIE + 清空 g\_current\_task\_ptr 防野指针                                                                                                                                                                                                                  | ✅      | context\_switch.c         |
| MT-1/5      | **pid hash table**（256 桶，链地址法）：zombie parent 查找 O(n)→O(1)，wait\_pid 查找 O(n)→O(1)                                                                                                                                                                                                                  | ✅      | multitask.h + multitask.c |
| MT-Wait     | WAITING 唤醒用 pid hash 替代 O(n) 扫表                                                                                                                                                                                                                                                                          | ✅      | multitask.c schedule()    |
| MT-7        | exec init\_user 失败已正确 return -1（确认无需改动）                                                                                                                                                                                                                                                            | ✅ 确认 | multitask.c               |
| MT-8        | fork COW 已 skip non-present PDE（确认无需改动）                                                                                                                                                                                                                                                                | ✅ 确认 | multitask.c               |
| MT-SlotIdx  | **slot\_idx 维护 UAF 修复**：free 紧凑删除（末尾搬到被删位置）未更新被搬任务的 slot\_idx → 该任务 slot\_idx 失效 → schedule fallback 失败 → 越界写入错误位置 → tasks\[] stale 指针 → UAF。加 `tasks[idx]==task` 校验 + 搬移后更新被搬任务 slot\_idx                                                             | ✅      | multitask.c               |
| MT-RqUB     | **rq\_dequeue** **`__builtin_ctz(0)`** **UB 修复**：先 ctz 后判空, GCC 在 UB 假设下可能优化掉判空 → runqueue 真空时 ctz 返回垃圾值 → `rq[l]` 越界 → `first=&head`（自指）→ `list_del(head)` 删 head 自己 → runqueue 彻底损坏 → schedule `return cpustate` 死循环卡死。调换为先判空再 ctz                        | ✅      | multitask.c               |
| MT-ForkList | **fork 浅拷贝链表节点修复**：`*child=*parent` 复制了 `rq_node`/`zombie_node`（指向 parent 节点地址, 非 child 自己）只重置了 `pid_hash_node` → `task_on_rq(child)` enqueue 前误判 true + `jlos_task_free` 误判 child 在 zombie 链表。补 `jlos_list_init` 重置两个链表节点                                        | ✅      | multitask.c               |
| MT-TF | **exit 泄漏全局 syscall trapframe（严重 Bug）**：`jlos_process_exit` 经 syscall 路径永不返回 → `s_x86_syscall_entry` 尾部清空 `g_hal_syscall_trapframe` 永不执行 → 全局残留指向已释放栈的死 trapframe → 下一个内核任务 exec 误走 via-trapframe 分支（写死帧 + 返回 0）→ 调用方从 naked stub 掉落 → triple fault（vmplayer 禁用 CPU）。修复：exit 开头补 `g_hal_syscall_trapframe = nullptr` | ✅      | multitask.c + arch/x86/kernel_syscall.c |
| MT-Cleanup  | **冗余字段/死代码清理**：删 `jlos_task_t.fds_size`（边界检查全用 `JLOS_TASK_FDS_NUM` 常量, 该字段仅写不读）+ 删 `set_blocked`/`set_waiting` 中 `yield=true` 死赋值（两函数同时改 status, 进不了 schedule 的 RUNNING 分支读 yield）。`yield` 字段本身保留（`syscall_yield`/`need_resched`/降优先级判断真实使用） | ✅      | multitask.h + multitask.c |

### 设计决策

| 决策                                         | 理由                                                                                        |
| -------------------------------------------- | ------------------------------------------------------------------------------------------- |
| 用 pid hash 替代 parent 指针 + children 链表 | parent 被 free 后 hash 自动返回 nullptr，无悬空指针风险；当前无信号/ptrace，不需要 parent 指针 |
| task struct 仅加 1 个字段 (`next_hash`)      | 不加 `parent`/`children_head`/`next_sibling`/`prev_sibling`，将来加信号系统时再补           |
| 保持 swap-with-last O(1) 删除                | 倒序遍历 + swap 不会跳过元素（已确认正确）                                                  |

***

## Phase 4: SMP 预留 → SMP 实现 ✅ 已完成

本阶段原为 SMP 预留扩展点，现已在 SMP Step 1-8 中全部实现落地。

| 序号 | 任务                                                                               | 涉及文件                   | 复杂度 | 状态 |
| ---- | ---------------------------------------------------------------------------------- | -------------------------- | ------ | ---- |
| 4.1  | PFA: per-CPU frame cache (order-0 batch refill/drain)                              | page\_frame\_allocator.c/h | 中     | ✅   |
| 4.2  | Paging: TLB shootdown IPI 抽象接口 `jlos_hal_paging_tlb_shootdown(cpu_mask, addr)` | hal/paging.h + 实现占位    | 低     | ✅   |
| 4.3  | MM: slab per-CPU freelist 无锁快路径 + batch drain to global                        | memory\_manager.c          | 中     | ✅   |
| 4.4  | Multitask: per-CPU runqueue + task->cpu + task->cpumask                            | multitask.h + multitask.c  | 高     | ✅   |
| 4.5  | HAL: 抽象 `jlos_hal_get_cpu_id()` / `jlos_hal_num_cpus()`                          | hal/smp.h                  | 低     | ✅ section-based per-CPU 实现 |
| 4.6  | Spinlock: ticket lock 替换当前实现（为多核公平性）                                 | hal/spinlock.c             | 中     | ✅   |

***

## SMP 逐步实施（Step 1-8，2026-10-07）

多核支持按 8 步推进（对齐 Linux section-based per-CPU + fixmap/LAPIC/ACPI 最终形态）：

| 步骤    | 内容                                                                 | 状态 |
| ------- | -------------------------------------------------------------------- | ---- |
| Step 1  | per-CPU 基础设施：`DEFINE_PER_CPU` + `.data..percpu` + GS 段访问     | ✅   |
| Step 2  | LAPIC 驱动 + 抽象（fixmap / MMIO 读写 / MSR / cache PCD 属性）       | ✅   |
| Step 3  | ACPI MADT 解析（RSDP→XSDT→MADT 提取 CPU/IOAPIC）+ AP 启动            | ✅   |
| Step 4  | per-CPU GDT/TSS + 中断改造（切 APIC 模式）                           | ✅   |
| Step 5  | IPI + TLB shootdown                                                  | ✅   |
| Step 6  | 调度器 SMP 化                                                        | ✅   |
| Step 7  | 锁粒度优化                                                           | ✅   |
| Step 8  | IOAPIC                                                               | ✅   |

测试策略教训（Step 2 暴露）：记账类接口语义须对齐「系统总量」（`get_free` = buddy + Σper-CPU cache）；测试断言优先用恒等式/不变量（`free + occupied == total`）而非前后差值守恒，避免缺陷藏在不变量里被初始稳态掩盖。

***

## Phase 5: 核心四子系统生产级优化（v3.0）

在 Phase 0-4 基础功能全通 + 经典结构就位后，聚焦**稳定性能 + 多核可扩展 + 多架构可移植**三项目标。按依赖顺序分 4 个子阶段推进，每步独立可回滚。依赖关系：`Phase 5.1（锁粒度+正确性）→ 5.2（性能热点）→ 5.3（经典化/扩展性）→ 5.4（SMP/多架构预留）`。

### 5.1 锁粒度细化 + 正确性收紧（高优，先做，低侵入）

| ID | 任务 | 根因与影响 | 涉及文件 | 复杂度 | 状态 |
| --- | --- | --- | --- | --- | --- |
| ~~PFA-1~~ | ~~拆 `s_pfa_lock` 为 buddy + refcount + owner 三套锁~~ | **已实现**：refcount 用 `jlos_atomic_add_unless`/`cmpxchg` 完全原子化（无锁），owner 独立 `s_owner_lock`，buddy 独立 `s_buddy_lock`，`s_free_frames` 原子计数 | page_frame_allocator.c | — | ✅ 已完成 |
| ~~PFA-6~~ | ~~`set_owner_type` 用独立 `s_owner_lock`~~ | **已实现**：`s_owner_lock` 已保护 owner/type 读写，与 buddy 锁无交叉 | page_frame_allocator.c | — | ✅ 已完成 |
| ~~MM-1a~~ | ~~拆 `s_mm_lock` 为 `s_slab_lock` + `s_heap_lock`~~ | **已实现**：slab 路径用 `s_slab_lock`，heap 路径用 `s_heap_lock`，数据结构无交叉，消除全局串行化 | memory_manager.c | — | ✅ 已完成 |
| ~~MM-2~~ | ~~`kvfree` DIRECT_MAP 区域非 SLAB_OBJ/KV_CONTIG type 加 assertion 日志~~ | **已实现**：非预期 type `printk_err("bad type ...")` + halt 兜底，等价 Linux BUG_ON（memory_manager.c:362-366） | memory_manager.c | — | ✅ 已完成 |
| ~~PAG-7~~ | ~~`jlos_active_paging_context` HAL 化为 per-CPU 访问器~~ | **已实现**：`s_active_paging_context[JLOS_MAX_CPUS]` per-CPU 数组 + get/set 访问器用 `jlos_hal_get_cpu_id()` 索引（arch/x86/paging.c:17/587/594） | arch/x86/paging.c + hal/paging.h | — | ✅ 已完成 |

### 5.2 性能热点（高频路径 O(1) / 跳空扫 / 批量化）

| ID | 任务 | 根因与影响 | 涉及文件 | 复杂度 | 状态 |
| --- | --- | --- | --- | --- | --- |
| ~~PAG-1~~ | ~~`context_destroy` 4MB PDE 批量释放~~ | **已实现**：destroy 对 4MB PDE 已 `free_order(MAX_ORDER)` 单次释放；unmap 4MB 用户区分支 `free_bulk(1024)` 无创建者，属死路径 | paging.c | — | ✅ 已完成 |
| ~~PAG-2~~ | ~~`pt_used_count[1024]` 替 PT 空扫~~ | **已实现**：判空用帧级 `pt_present_count` O(1)，map/unmap/clone/destroy 全程维护；再加一层计数属负优化 | paging.h / paging.c | — | ✅ 已完成 |
| PAG-4 | 内核 4KB PDE 共享（可选细粒度优化） | **核心已实现**：clone 对内核半区 PDE（含 4KB PT 与 4MB PDE）全部浅拷贝共享、destroy 跳过内核半区。剩可选优化：boot 期低直接 4KB 段一次性置 USER、内核 vmalloc/heap 边界 PT boot 期预建 | paging.c + multitask.c | 高 | ✅ 核心已实现（细粒度可选未做） |
| ~~PAG-6~~ | ~~`change_flags_range` 批量 TLB 刷新~~ | **已实现**：< 阈值逐页 flush、≥ 阈值循环外统一 `flush_all_tlb`，非 active context 不刷 | paging.c | — | ✅ 已完成 |
| ~~MT-3~~ | ~~fork COW PT 内层连续 non-present 跳过~~ | **已实现短路**：fork 已 skip 非 present PDE + `pt_present_count==0` 整 PT 跳过；残余仅省分支无内存读收益，正解随 F11 mmap/VMA 按映射区遍历 | multitask.c (fork) | — | ✅ 已完成 |
| ~~MT-1~~ | ~~wait queue + timer 唤醒经典化~~ | **已实现**：sleep 走 `sleep_queue` 有序链表（`wake_tick` 排序插入，`task.wait_node` 即 timer node，multitask.c:739-755）；schedule 到期从队首批量唤醒（multitask.c:491-503），O(到期数) 非全表扫描；wait_pid 走 WAITING + pid hash 直连唤醒 | multitask.c | — | ✅ 已完成 |
| ~~MT-2~~ | ~~exit→zombie 直连父进程唤醒~~ | **已实现**：`jlos_sched_wake_waiter` 用 `parent_pid` + `jlos_task_manager_find_pid`（pid hash O(1)）命中唯一合法 waiter（WAITING && waiting_pid==pid）并 `need_resched`（multitask.c:718-737） | multitask.c | — | ✅ 已完成 |
| MT-5 | **实现 `swtch()` 汇编上下文切换** | 已落地为 Linux/xv6 式单轨切换：`jlos_hal_context_switch(old_sp,new_sp)` 保存/恢复 esp+callee-saved；`schedule()` 改 void 内部 swtch 不再返回 cpustate；中断返回路径从「`movl %eax,%esp` 重建现场」改为「现场冻结在任务内核栈、swtch 切回后就地 iret」；新任务（kernel/user）与 fork 子进程都用 swtch 帧首次进入；阻塞原语（sleep/wait_pid/sem）改主动 schedule 而非 spin。multitask ALL PASSED | arch/x86/switch.s + context_switch.c + interrupts_asm.s + multitask.c + sync.c + syscall.c | 高 | ✅ 已完成 |
| ~~PFA-2~~ | ~~`free_bulk` 两级合并~~ | **已实现**：free_bulk 先收集 refcount→0 的帧到数组，排序后连续合并，一次 `buddy_free_range` 释放 | page_frame_allocator.c | — | ✅ 已完成 |

### 5.3 经典化 / 内存布局 / 扩展性

| ID | 任务 | 根因与影响 | 涉及文件 | 复杂度 | 状态 |
| --- | --- | --- | --- | --- | --- |
| ~~PFA-4~~ | ~~引入 `struct jlos_page` 数组~~ | **已实现**：`s_pages[]` 已是 `jlos_page_t` 数组，含 flags/refcount/order/type/u(free_list|owner)，物理帧数据 100% 留给用户 | page_frame_allocator.h / .c | — | ✅ 已完成 |
| ~~MT-4~~ | ~~`tasks[256]` 静态数组动态化~~ | **已实现**：`tasks` 为 kalloc 动态指针数组 + `max_tasks` 字段，`jlos_task_manager_add_task` 满员倍增扩容（multitask.c:439-450）。**残留**：fork 入口仍检查 `JLOS_TASK_DEFAULT_MAX_NUM` 硬上限（multitask.c:565），fork 路径并发任务数仍限 256，见批次 4 | multitask.h / multitask.c | — | ✅ 大部分完成 |

### 5.4 SMP / 多架构预留接口

| ID | 任务 | 说明 | 涉及文件 | 复杂度 |
| --- | --- | --- | --- | --- |
| ~~PAG-5~~ | ~~HAL 层加 `jlos_hal_paging_global_pages(enable)`（x86 CR4.PGE）+ `jlos_hal_paging_asid_alloc/free`（ARM/RISC-V 留占位，x86 返回 0）；内核页 PTE 统一加 `JLOS_PTE_GLOBAL` 标志~~ | **已实现**：`jlos_hal_paging_enable_global_pages()`（CR4.PGE 置位）+ `asid_alloc/free` 占位（arch/x86/paging.c:90-106）；`JLOS_PDE/PTE_GLOBAL` 已用于内核直接映射（paging.c:481-494）；CR3 切换保留 GLOBAL 位（paging.c:258-298） | hal/paging.h + arch/x86/paging.c | ✅ 已完成 |
| ~~PFA-5~~ | ~~对外多帧 API：`jlos_page_frame_alloc_n(npages)`（合并 reserve_bulk + malloc）/ `jlos_page_frame_free_n(ptr, npages)`~~ | **已实现**：`jlos_page_frame_alloc_n/free_n` 统一多帧 API（page_frame_allocator.c:551/370），malloc/alloc_order/free_order 复用，mm/paging/测试全量切换 | page_frame_allocator.h / .c | ✅ 已完成 |
| ~~MM-5~~ | ~~`memset`/`memcpy` SSE2 32B 宽写~~ | **已实现**：common/types.c 标 weak，arch/x86/lib/memset.s + memcpy.s strong 覆盖，SSE2 安全模式（保存 CR0→clts→保存 xmm0→操作→恢复） | common/types.c + arch/x86/lib/memset.s + memcpy.s | ✅ 已完成 |

***

## Phase 5.5: 四核心子系统深化 + 正确性修复（v3.6）✅ 已完成

对 paging / memory_manager / multitask / page_frame_allocator 四子系统做第二轮经典化扫描后的成果：

| ID | 任务 | 根因与影响 | 涉及文件 | 状态 |
| --- | --- | --- | --- | --- |
| SPIN-1 | spinlock 经典化：去 `recursion_depth`（非递归 ticket lock）+ 补非 irqsave `jlos_spin_lock/unlock`，`irqsave` 变 wrapper | `recursion_depth` 掩盖「持锁期间再抢同锁」的 bug，违背 Linux spinlock 不可重入语义 | hal/spinlock.h + arch/x86/spinlock.c | ✅ |
| SPIN-2 | printk 锁分层：独立 `s_printk_lock`，内层 `jlos_console_putc/puts` 用 `s_console_lock` | printk 外层持 console 锁 + 内层 putc 再抢同锁 = 递归锁嵌套（去递归后死锁，即黑屏根因） | kernel/printk.c + kernel/console.c/h | ✅ |
| PFA-7 | per-CPU cache 补 `percpu_refill`（原只有 drain 无 refill，malloc miss 走 `alloc_n` 每次持 buddy 锁）+ `s_free_frames` 对称记账 | refill 漏减 s_free_frames 致 free 计数虚高；malloc 热路径原持锁取 1 个 | kernel/page_frame_allocator.c | ✅ |
| MT-9 | exit 孤儿 zombie 回收 + schedule skip-prev 防 UAF | 孤儿无父 wait 泄漏 PCB；schedule 在 context_switch 前 free 当前 task 栈 = UAF | kernel/multitask.c | ✅ |
| PAG-8 | PT slab cache（pgtable_cache）评估 | 被 PFA per-CPU refill 替代（per-CPU 无锁快路径 > slab 全局锁），不再单独做 | paging.c | ✅ 结论 |
| MM-6 | slab per-CPU freelist 无锁快路径 | 单核无锁竞争收益为负，SMP 阶段已随 per-CPU runqueue 一起做 | memory_manager.c | ✅ |

验证：spinlock/pfa/multitask 全测试 ALL PASSED。

***

## Phase 6: Console/Display 子系统 + Initcall 机制 ✅ 已完成

### 6.1 Initcall 机制（替代 call_constructors + .init_array）

| 项 | 状态 | 说明 |
| --- | --- | --- |
| 5 级 initcall 宏 (CORE/SUBSYS/DEVICE/LATE/POST/TEST) | ✅ | `kernel/initcall.h`，两层宏 `__JLOS_INITCALL` + `JLOS_INITCALL` 先展开 level 再字符串化 |
| 链接器段定义 | ✅ | `linker.ld` 中 `.initcall0`~`.initcall5` 段 + `__initcallN_start/end` 符号，`ALIGN(4)` 非 `ALIGN(4K)` |
| `jlos_do_initcalls()` | ✅ | `kernel/initcall.c`，按级别顺序遍历 6 个段执行 |
| 删除 `call_constructors` | ✅ | `loader.s` 删除调用 + `kernel.c` 删除函数定义 + `linker.ld` 删除 `.init_array` 段 |
| `john_sunshine_main()` 精简 | ✅ | 仅保留底层依赖链 (hal/mmu/tss/device/pfa/paging) + `jlos_do_initcalls()` + tests + halt |

**Initcall 级别分配：**

| 级别 | 子系统 | 说明 |
| --- | --- | --- |
| CORE (0) | memory\_manager, task\_manager | 最底层基础设施 |
| SUBSYS (1) | irq\_manager, driver\_manager, pci\_subsys | 子系统框架初始化 |
| DEVICE (2) | timer, network, display\_device, input\_device, syscall\_handler | 设备/驱动注册 |
| LATE (3) | driver\_manager\_activate\_all | 驱动激活（依赖 DEVICE 注册完成） |
| POST (4) | irq\_manager\_activate | 中断最终激活（依赖全部初始化完成） |
| TEST (5) | 各子系统测试 | `KERNEL_CONFIG_ENABLE_TESTS` 宏控制，最晚运行 |

### 6.2 Framebuffer Console（VBE 1024×768×32）

| 项 | 状态 | 说明 |
| --- | --- | --- |
| VBE multiboot 请求 | ✅ | `loader.s` 添加 `MULTIBOOT_VIDEO_MODE` 标志 + 9 个视频字段 (1024×768×32) |
| VBE 结构体定义 | ✅ | `common/multiboot.h` 中 `jlos_vbe_mode_info_t` |
| 8×16 ASCII 字体 | ✅ | `arch/x86/font_8x16.h`/`.c`，256 字符 × 16 字节点阵 |
| Framebuffer console 实现 | ✅ | `arch/x86/fb_console.c`：putc\_at/clear/scroll\_up/erase\_cursor/draw\_cursor/get\_info/invert\_at |
| Framebuffer 映射 | ✅ | `jlos_hal_arch_display_init_fb()`：VBE phys\_base → 内核虚拟地址，write-back 缓存（无 CACHE\_DISABLE） |
| 软件光标 erase/draw 模式 | ✅ | framebuffer 无硬件光标，erase = 反转恢复字符底部 2 行，draw = 反转显示光标 |
| 鼠标光标 | ✅ | `fb_invert_at` 反转整个字符块（与光标底部 2 行视觉区分），`visible` 标志防首次 erase 空位置 |
| Display HAL 接口 | ✅ | `hal/display.h`：`GRAPHIC` → `FRAMEBUFFER`，`set_hw_cursor` → `erase_cursor` + `draw_cursor` |
| VGA text ops 保留 | ✅ | `arch/x86/vga_text.c`：erase\_cursor 空操作 + draw\_cursor CRT 寄存器（未激活，备用） |
| Console 软件层 | ✅ | `kernel/console.c`：erase/draw 光标模式 + `\b` 处理 + info 预填默认值 + `display_device_init` initcall |

### 6.3 输入子系统迁移

| 项 | 状态 | 说明 |
| --- | --- | --- |
| `debug_console.c` → `drivers/input/input.c` | ✅ | 键盘/鼠标驱动注册 + 事件回调，`JLOS_INITCALL_DEVICE` 自动注册 |
| 删除 `KERNEL_CONFIG_DEBUG_CONSOLE` | ✅ | `include/config.h` 清理 |
| 删除 `KERNEL_CONFIG_DEBUG_NETWORK` | ✅ | `include/config.h` 清理 |
| 删除 `tools/samples/debug_console.c/.h` | ✅ | 迁移完成，原文件删除 |

### 6.4 Bug 修复

| # | 问题 | 修复 | 文件 |
| --- | --- | --- | --- |
| BC-1 | Backspace scancode 0x0E 缺失 | 添加 `case 0x0E: key_down('\b')` | drivers/keyboard.c |
| BC-2 | `handles[i] = nullptr` 覆盖已注册 handler | 删除冗余清零（BSS 已为零） | arch/x86/interrupts.c |
| BC-3 | syscall initcall 与 IRQ manager 同级，handles 清零覆盖 | syscall 从 SUBSYS 改为 DEVICE | kernel/syscall.c |
| BC-4 | 用户栈 VMA end 不含栈顶 `0xBFFFF000` | 改为 `JLOS_TASK_USER_STACK_TOP + JLOS_PAGE_FRAME_SIZE` (= `0xC0000000`) | kernel/multitask.c |

### 6.5 已知遗留

| # | 问题 | 说明 | 优先级 |
| --- | --- | --- | --- |
| CON-3 | PCI 总线枚举从 HAL 拆到 `drivers/pci/` | arch 无关总线枚举逻辑可上提 drivers 层 | 低 |

***

## Phase 8: 文件系统 + ELF 加载器 + execve + 用户态程序 ✅ 已完成

### 8.1 F4 FAT32 文件系统

| 项 | 状态 | 说明 |
| --- | --- | --- |
| VFS 抽象层 | ✅ | `filesystem/vfs.h/c`：inode/dentry/super\_block/file/fs\_type/mount 抽象 + ops 向量 + inode/dentry hash 缓存 + 路径解析 |
| FAT32 驱动 | ✅ | `filesystem/fat32.h/c`：完整 BPB + 短目录项 + FAT 链遍历 + cluster 读写 |
| MBR 分区层 | ✅ | `filesystem/partition.h/c`：解析 4 个主分区 + FAT32 LBA 类型识别 + partition\_dev 偏移封装 |
| 块设备抽象 | ✅ | `hal/block.h/c`：ops 表转发模式 + uint8\_t priv[64] 不透明私有数据 |
| dsa 补充 | ✅ | `dsa/hash\_chain.h/c` + `dsa/bitmap.h/c` + `dsa/ringbuf.h/c` 供 VFS inode/dentry 缓存使用 |
| init 集成 | ✅ | `kernel/rootfs.c`：ATA 主盘 → MBR 解析 → FAT32 分区 → mount("/")，JLOS\_INITCALL\_LATE 级自动注册 |

### 8.2 ELF 加载器

| 项 | 状态 | 说明 |
| --- | --- | --- |
| ELF32 解析 | ✅ | `filesystem/elf.h/c`：ELF32 header + program header + i386 校验 |
| PT\_LOAD 映射 | ✅ | 按页对齐映射到用户地址空间 + VMA 计入 + 文件内容拷贝 |
| 用户地址布局 | ✅ | 0x08048000 ELF 加载区 + brk 堆 + 0xBFFFF000 用户栈顶 + 0xC0000000 内核空间 |

### 8.3 execve 系统调用

| 项 | 状态 | 说明 |
| --- | --- | --- |
| execve 方案 A | ✅ | 经典做法：复用内核栈，修改 trapframe（eip/cs/user\_esp/user\_ss/eflags），正常 return 由 iret 到新程序 |
| trapframe 修改 | ✅ | `jlos\_cpu\_state\_set\_user\_entry`（hal/cpu\_state.h + arch/x86/cpu\_state.c） |
| 全局 trapframe | ✅ | `g\_hal\_syscall\_trapframe`（hal/kernel\_syscall.c）在 syscall entry 设置/清除 |
| argv/envp 栈布局 | ✅ | System V ABI x86 32-bit 经典栈布局：环境字符串 → 参数字符串 → nullptr → envp\[\] → nullptr → argv\[\] → argc |
| 用户空间拷贝 | ✅ | `syscall\_copy\_strings` 从用户空间拷贝 argv/envp + `jlos\_exec\_setup\_user\_stack` 写入用户栈 |

### 8.4 用户态子项目（jlcy/）

| 项 | 状态 | 说明 |
| --- | --- | --- |
| 独立子项目 | ✅ | `jlcy/` 与内核隔离，Makefile 用 find+patsubst 自动收集 .c/.S |
| crt0.S 汇编入口 | ✅ | `jlcy/lib/x86/crt0.S`：\_start 从 esp 取 argc/argv → call main → exit syscall |
| syscall stub | ✅ | `jlcy/lib/x86/user\_syscall.c`：int $0x80 入口（eax=num, ebx/ecx/edx=args） |
| syscall\_abi.h | ✅ | `jlcy/include/syscall\_abi.h`：syscall 号从 enum 改 #define（C 和汇编通用）+ \_\_ASSEMBLY\_\_ 保护 |
| hello.c 示例 | ✅ | `jlcy/user/hello.c`：int main(int argc, char \*\*argv) 纯 C，get\_pid + printf + return 7 |
| 构建集成 | ✅ | 根 Makefile：jlcy/user/hello.elf → FAT32 镜像 → VMDK 磁盘 → 内核 rootfs 挂载后 execve |

### 8.5 MM-5 SSE2 优化

| 项 | 状态 | 说明 |
| --- | --- | --- |
| weak/strong 链接模式 | ✅ | `common/types.c` 标 `__attribute__((weak))`，`arch/x86/lib/memset.s` + `memcpy.s` strong 覆盖 |
| SSE2 32B 宽写 | ✅ | movdqa/movdqu + pshufd 广播 + 32B 循环（16B×2） |
| CR4.OSFXSR 安全检查 | ✅ | 启动早期 CR4.OSFXSR 未置位时回退字节循环，避免 #UD |
| CR0.TS 安全模式 | ✅ | 保存 CR0 → clts → 保存 xmm0 → SSE2 操作 → 恢复 xmm0 → 恢复 CR0 |
| 栈对齐安全 | ✅ | movdqu 保存 xmm0 到栈（32 位内核栈不保证 16B 对齐） |
| 小尺寸阈值 | ✅ | < 64B 直接字节循环，避免 SSE2 开销 |

### 8.6 验证

```
memory:    ALL PASSED
pfa:       ALL PASSED
paging:    ALL PASSED
multitask: ALL PASSED  (ring3: exited=1, exit_code=7, argc=1, argv[0]=/hello.elf)
```

***

## Phase 8.8: FS 缓存统一 page cache ✅ 已完成（2026-10-05）

将 FS 缓存从裸 sector IO + buffer cache 统一为 Linux 2.4 风格 per-inode page cache。

### 实施结果

| 项目 | 状态 | 说明 |
| ---- | ---- | ---- |
| per-inode address_space | ✅ | `inode->address_space`（文件数据，key=page index）+ `sb->block_mapping`（元数据 FAT/FSINFO） |
| get_block + readpage/writepage | ✅ | `fat32_get_block`（文件内 sector→物理 sector 遍历 FAT 链）+ generic helper（逐 sector 映射 + 读盘 + bh 管理） |
| dirent 走 dir->address_space | ✅ | `dirent_read/write` 用文件内偏移，不走 block_mapping；消除双 page cache 不一致 |
| fi->dir_offset + fi->parent | ✅ | 替代 dir_sector/dir_index；`sync_inode` 用 parent->address_space 回写 |
| 删 buffer_cache | ✅ | `fs/buffer_cache.c/h` 已删，全量切 page cache |
| 验证 | ✅ | file_test ALL PASSED（create/write/read/lseek/unlink/mmap） |

详见 history_update.md 2026-10-05 开发日志。

***

## Phase 8.9: net 子系统 sk_buff 统一网络缓冲区 ✅ 已完成（2026-10-05，阶段 1-4）

将 net 子系统从各层 `kalloc+memcpy` 裸指针传递统一为 Linux 经典 sk_buff 缓冲区，发送/接收路径零拷贝（各层只移动指针）。

### 实施结果

| 项目 | 状态 | 说明 |
| ---- | ---- | ---- |
| sk_buff 结构 + 操作 | ✅ | `net/skbuff.h/c`：四指针 head/data/tail/end + reserve/push/pull/put + 引用计数（refcount + get/free）+ 数据分档分配（≤2048 kalloc，>2048 page_frame_alloc_n） |
| 发送路径改造 | ✅ | ether/ipv4/udp/tcp/icmp/arp send 改用 skb：alloc_skb + skb_put 载荷 + 各层 skb_push 填头部 + NIC DMA + skb_free |
| 接收路径改造 | ✅ | NIC 收帧 alloc_skb+memcpy → 各层 on_received 改 skb + skb_pull 跳过头部 + send_back in-place 回送 |
| csum_partial + csum_fold | ✅ | 替换 check_sum：csum_partial 分段累加 + csum_fold 折叠取反；TCP 用栈上 pseudo header + 分段累加，零临时 kalloc |
| skb_push bug 修复 | ✅ | 删除错误的 `tail -= len`，push 只动 data 不动 tail（否则 skb_len 不随 push 增加，NIC 发包缺头部） |
| TCP 崩溃修复 | ✅ | `arch/x86/lib/memcpy.s` + `memset.s` 入口加 size=0 早期返回（原汇编版无检查，jlos_memcpy(dst,nullptr,0) 解引用 nullptr → triple fault） |
| 阶段 5 推迟 | ⏸ | 队列（backlog/发送）+ clone 在当前架构无消费者（无 softirq/packet socket，NIC 同步发送），推迟至需求出现时 |
| 验证 | ✅ | DHCP/ARP/ICMP/UDP/TCP 全通：三次握手 + HTTP GET/响应 + 四次挥手；所有内核测试全绿 |

详见 history_update.md 2026-10-05 v3.7 开发日志。

***

## Phase 7: HAL 层架构合规重构 ✅ 已完成

### 7.1 分层模式判定

HAL 层三种经典分层做法及判定标准：

| 模式 | 做法 | 适用场景 |
| ---- | ---- | -------- |
| A    | HAL 声明 + arch 定义（编译期绑定） | 单实现、编译期选定架构 |
| B    | ops 表 + 转发（运行时切一个） | 需运行时切换单一实现 |
| B2   | 实例注册链表 + rating 选优（多实例共存） | 多实现共存、按优先级选优 |

**判定关键**：是否需要运行时多实现共存。多架构不构成 B/B2 的理由（编译期链接选不同 arch 目录即可），多核只影响 timer 和 irq。

各子系统决策：

| 子系统 | 模式 | 理由 |
| ------ | ---- | ---- |
| timer  | B2   | 多时钟源共存 + SMP per-cpu timer 演进路径，dsa/list 链表注册 + rating 选优 |
| serial | A    | 16550 单芯片族，编译期绑定 |
| dma    | A    | 8237 遗留 ISA DMA，单实现 |
| pci    | A    | 单配置机制；HAL 拥通用类型 + read16/8/write16/8 位操作，arch 拥 controller 结构 + read32/write32 硬件原语 |
| display| B    | 已有 ops，多后端共存（framebuffer/VGA） |
| block  | B    | 已有 ops，多控制器共存 |
| ext\_state | A | HAL 自定义不透明结构（raw[512]+used），arch 实现 fxsave/fxrstor |

### 7.2 第 1 批：局部修复

| # | 修复 | 文件 |
| - | ---- | ---- |
| L1 | dma.c count 端口 bug + 死代码 + 重复 OR | hal/dma.c |
| L2 | serial.c UART 命名规范化 | hal/serial.c |
| L3 | pci.h 0x80000000u 魔数宏化（JLOS_HAL_PCI_CONFIG_ADDR_ENABLE） | hal/pci.h |
| L4 | block.h/c ATA28 LBA 魔数宏化 | hal/block.h, hal/block.c |
| L5 | device.h/c mmio owner 改 char[24] + jlos_strlcpy 复制 | hal/device.h, hal/device.c |
| L6 | display.c 单语句 if 花括号统一 | hal/display.c |

### 7.3 第 2 批：职责归属

| # | 修复 | 文件 |
| - | ---- | ---- |
| O1 | 4 个 syscall 全局变量移出 hal.c → 新建 hal/kernel_syscall.c | hal/kernel_syscall.c |
| O2 | hal.c 自持 s_hal_info + jlos_hal_info_get_for_init() 替代 g_hal_info extern | hal/hal.c, hal/hal.h |
| O3 | 新建 hal/hal_arch.h 拆出 arch 注入函数声明（11 个文件加 include） | hal/hal_arch.h |
| O4 | user_syscall 移到 user/ 目录 + Makefile 加 user | user/user_syscall.h, user/user_syscall.c, Makefile |

### 7.4 第 3 批：下沉 arch

| # | 修复 | 文件 |
| - | ---- | ---- |
| S1 | timer B2：hal/timer.h 定义 jlos_timer_device + dsa/list 链表注册 + rating 选优；arch/x86/pit.c SUBSYS 级注册 | hal/timer.h, hal/timer.c, arch/x86/pit.c |
| S2 | serial A：hal/serial.h 纯声明，删 hal/serial.c，新建 arch/x86/uart_8250.c | hal/serial.h, arch/x86/uart_8250.c |
| S3 | dma A：hal/dma.h 纯声明，删 hal/dma.c，新建 arch/x86/dma_8237.c | hal/dma.h, arch/x86/dma_8237.c |
| S4 | ext_state A：hal/ext_state.h 自定义 raw[512]+used 结构，arch/x86/fpu.c 改用 raw，删 arch/x86/fpu_state.h | hal/ext_state.h, arch/x86/fpu.c |

### 7.5 第 4 批：PCI 分层 + block 去 drivers

| # | 修复 | 文件 |
| - | ---- | ---- |
| P1 | PCI A 分层：hal/pci.h 自定义类型 + 不透明 controller，hal/pci.c 只留 read16/8/write16/8 通用逻辑 + initcall | hal/pci.h, hal/pci.c |
| P2 | arch/x86/pci.h 定义 controller 结构，arch/x86/pci.c 实现全部 arch 部分，函数名统一 jlos_hal_pci_ 前缀 | arch/x86/pci.h, arch/x86/pci.c |
| P3 | drivers/amd_am79c973 参数类型跟随改名 | drivers/amd_am79c973.h, drivers/amd_am79c973.c |
| P4 | block C1：hal/block.h 去掉 #include drivers/ata.h，union dev_priv 改 uint8_t priv[64] + _Static_assert | hal/block.h, hal/block.c |

### 7.6 PCI read32/write32 由 arch 定义的设计理由

read32 是"发起硬件访问"的原语（地址编码 + 端口操作整体 arch 特有），read16/8 是"在结果上做位操作"的通用算法（调 read32 再移位，所有 arch 复用，避免 DRY 违反）。因此 HAL 拥有 read16/8/write16/8，arch 拥有 read32/write32。

### 7.7 验证

- 编译通过（`make clean && make`）
- 全测试 PASSED：memory/pfa/paging/multitask + 网络栈 + timer 选优生效
- 12 项遗留检查全部通过：hal/ 下无架构宏、无 #include arch、无 #include drivers（仅 block.c .c 文件保留）、无 g_hal_info extern、无 typedef 别名、timer.c 无 PIT 端口、serial.c/dma.c 已删、fpu_state.h 已删、user_syscall 已移走、block.h 不依赖 drivers、ext_state.h 不 include arch

***

## 升级路线（v3.1 批次规划）

P0 阶段（Phase 0/1/2/3/6/7/8）已全部完成，Phase 5 四个子阶段均已收尾（PAG-7 / PFA-5 已核销，MM-3 跳过，仅剩 PAG-4 可选细粒度优化）。剩余工作按依赖与收益分 5 个批次：

| 批次 | 内容 | 理由 | 依赖 |
| ---- | ---- | ---- | ---- |
| ~~**1（P1）**~~ | ~~F5 open/close/read/write/seek syscall + FS-1 FAT32 写支持~~ | **已完成**：open/close/read/write/lseek/unlink syscall + fat32 write/create/unlink + file\_test（write/read match、lseek、unlink+reopen-fail）ALL PASSED | Phase 8 ✅ |
| ~~**2（P1）**~~ | ~~5.1/5.4 接口收尾：PAG-7 + PFA-5~~ | **已完成**：PAG-7 `s_active_paging_context[JLOS_MAX_CPUS]` per-CPU 化（arch/x86/paging.c）；PFA-5 `jlos_page_frame_alloc_n/free_n` 统一多帧 API，mm/paging/测试全量切换 | 无 |
| ~~**3（P1/P2）**~~ | ~~F7 signal/kill + F11 mmap/munmap（匿名映射）~~ | **已完成**：F7 signal/kill（signal\_test ALL PASSED）+ F11 mmap/munmap（mmap\_test ALL PASSED）+ F8 fork/clone（COW + ret\_from\_fork）压测通过 | 批次 2 ✅ |
| ~~**3.5（穿插加固）**~~ | ~~调度器加固三件套：schedule() 入口 cli+eflags 恢复（竞态窗口根治）、IRQ0 EOI 前移到 schedule 之前（消除切换后中断压制）、syscall trapframe 全局改 per-task（wait\_pid 阻塞窗口与 MT-TF 同机制，一并根治）~~ | **已完成**：schedule() 入口 `jlos_hal_irq_save` + 三出口 `irq_restore`（multitask.c:479/527/544/558）；IRQ0 early-EOI 先于 schedule（interrupts.c:306-312→324）；syscall trapframe 已 per-task 化为 `jlos_task_t.syscall_tf`（入口 set/返回 clear/init nullptr/fork clear），exit 经 kfree 隐式回收 | 无 |
| ~~**4（P2）**~~ | ~~经典化收尾~~ | **已完成**：MT-4 残留已不存在（fork 入口无硬上限，max\_tasks 动态翻倍）；FS-3 dentry LRU 淘汰已实现（DCACHE\_MAX=256 + dentry\_shrink）；PAG-4 内核 4KB PDE 浅拷贝共享已实现；MM-3 per-type 专用 cache 跳过（通用 size class 已覆盖，收益太小） | 批次 3 ✅ |
| ~~**5（P3）**~~ | ~~SMP 预留（Phase 4：4.1 per-CPU frame cache / 4.2 TLB shootdown 抽象 / 4.3 per-CPU freelist / 4.4 per-CPU runqueue / 4.5 cpu id 抽象 / 4.6 ticket lock）+ A2/A3 恒等映射与 boot 页表清理~~ | **已完成**：4.1~4.6 全部落地，multitask ALL PASSED；A2（0~1MB 恒等映射）核验无残留，A3（boot_page_dir 4KB）已释放（PFA init 末尾调用 `jlos_arch_paging_free_boot_tables`，refcount_dec 回收） | 批次 4 ✅ |
| ~~**6（P0）**~~ | ~~SMP 实现（Step 1-8：per-CPU + LAPIC + ACPI/AP + 中断改造 + IPI + 调度器 SMP + 锁优化 + IOAPIC）~~ | **已完成**：8 步全部落地 + 3 项衡生竞态修复（时间/fork/zombie reaping），VMware 4 核 54/54 全 PASS | 批次 5 ✅ |
| ~~**7（时间子系统）**~~ | ~~clocksource/clock_event_device 分离 + TSC + timekeeping + RTC + wall-clock + 日志真实时间戳 + HAL cpu_relax 抽象~~ | **已完成**：阶段 1-3 + 4a 全部落地，详见下方时间子系统升级记录 | 无 |
| ~~穿插~~ | ~~F9 DHCP + F10 DNS；F14 日志环形缓冲 + F15 串口宏开关 + CON-1~2 console 遗留~~ | **已完成**：F9/F10 v3.3、F14/F15 v3.4、CON-1/CON-2 已实现，CON-3（PCI 枚举上提）保留 | 无 |

SMP 8 步 + C23 升级 + 64 位化 + **ARM64/AArch64 架构移植（含 SMP 与 A/B 优化）** 均已全部完成。下一阶段：用户态运行时 / socket syscall / 调度器优化 / TCP 修复 / 中断现代化。

***

## 时间子系统升级（2026-09-27，v3.2）

### 阶段 1：clocksource/clock_event_device 分离 + TSC + timekeeping ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| clocksource 抽象 | ✅ | `hal/clocksource.h/c`：name/rating/read/mult/shift/mask/list + 注册/选优/cycles_to_ns |
| clock_event_device 抽象 | ✅ | `hal/clock_event.h/c`：结构体 + `JLOS_HAL_TIME_FREQ_HZ` 宏迁移至此 |
| TSC clocksource | ✅ | `arch/x86/tsc.c`：TSC clocksource + PIT Channel 2 轮询校准（2497 MHz） |
| timekeeping | ✅ | `kernel/timek.h/c`：monotonic ns + realtime ns + tick 计数器，`s_timek_inited` 防重入 |
| 64 位除法 | ✅ | `common/lib/udivdi3.c` weak + `arch/x86/udivdi3.c` strong（divl 指令优化） |
| hal/timer 废弃删除 | ✅ | tick 计数器迁移到 timek，6 个文件 include/调用点改名 |
| gettimeofday/clock_gettime | ✅ | syscall 编号 25/26，调用 `jlos_timek_get_realtime_ns`/`jlos_timek_get_monotonic_ns` |

### 阶段 2：RTC + wall-clock 时间 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| RTC 读取 | ✅ | `arch/x86/rtc.c`：CMOS 端口 0x70/0x71 BCD→bin、12/24h、Unix 时间戳转换 |
| RTC initcall | ✅ | LATE 级，通过 `jlos_timek_set_realtime()` 设置 realtime_base_ns |
| 验证 | ✅ | 读取结果 1790550207 秒 ≈ 2026-09-27 23:03:27，正确 |

### 阶段 3：日志时间戳宏切换 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| `JLOS_KERNEL_LOG_REALTIME` 宏 | ✅ | `include/config.h`：0=tick 相对时间 `[0.010000]`，1=wall-clock `[2026-09-27 14:30:25]` |
| printk_print_prefix | ✅ | `kernel/printk.c`：`#if REALTIME` 走 `printk_put_realtime()`，`#elif PRINT_TIME` 走 tick 格式 |
| printk_put_realtime | ✅ | ns→Unix 秒→年月日时分秒，`printk_utoa` + `printk_put_us_padded` 输出 |
| 早期日志 |B-01-01 00:00:00]` | ✅ | RTC initcall（LATE 级）前 realtime_base_ns=0，显示 Unix epoch，预期行为 |

### 阶段 4a：HAL cpu_relax 抽象 + 修复 arp.c 违规 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| `jlos_hal_cpu_relax()` | ✅ | `hal/hal_arch.h` 声明 + `arch/x86/hal_arch.c` 实现（`pause` 指令） |
| arp.c 修复 | ✅ | `net/arp.c:139` 裸 `__asm__("pause")` 改为 `jlos_hal_cpu_relax()` |
| multitask_te 双时间戳修复 | ✅ | 6 个 subcase 合并两次 printk 为一次，消除续行重复前缀 |

## 网络栈 DHCP/DNS 完善（2026-09-28，v3.3）

### 批次 1：IPv4 广播支持 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| 广播 MAC 宏 | ✅ | `net/etherframe.h`：`JLOS_ETHER_BROADCAST_MAC` |
| 广播 IP 宏 | ✅ | `net/ipv4.h`：`JLOS_IPV4_BROADCAST` + `JLOS_IPV4_FMT` 点分十进制格式化宏 |
| IPv4 接收广播 | ✅ | `net/ipv4.c`：接收端增加 `dst_ip == BROADCAST` 判断 |
| IPv4 发送广播 | ✅ | `net/ipv4.c`：发送端广播地址用广播 MAC，单播走 ARP |

### 批次 2：网络配置结构 + 去硬编码 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| `jlos_network_config_t` | ✅ | `net/network.h`：ip/gateway/subnet_mask/dns_server 四字段 |
| `network_stack_t.config` | ✅ | 网络栈加 config 字段，初始 memset 0（未配置态） |
| 去硬编码 IP | ✅ | `network_init` 不再内置 IP，IP 由 DHCP 或用户空间设置 |
| `jlos_network_apply_config` | ✅ | 将 config 写入网卡驱动 + IPv4 gateway/subnet |
| 删冗余自检 | ✅ | `network_init` 从 238 行精简到 66 行，删除所有字段级自检 |

### 批次 3：DHCP 状态机 ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| DHCP 报文结构 | ✅ | `net/dhcp.h`：`jlos_dhcp_header_t`（240 字节固定部分）+ options 常量 |
| DHCP 客户端 | ✅ | `net/dhcp.c`：DISCOVER/REQUEST 构造 + OFFER/ACK 解析 + 状态转换 |
| xid 生成 | ✅ | discover 时用 `jlos_timek_get_monotonic_ns()` 低 32 位（init 时 timek 未初始化） |
| UDP 广播接收 | ✅ | `net/udp.c`：广播包额外用 {0, port} 查找，匹配 IP=0.0.0.0 的 socket |
| PAD 填充 | ✅ | 填充到 300 字节，兼容老式 DHCP 服务器 |

### 批次 4：DHCP 触发 + DNS ✅

| 项 | 状态 | 说明 |
| --- | --- | --- |
| DHCP 触发 | ✅ | `net/network.c`：POST 级 initcall `network_dhcp_start`，sti 后中断驱动接收 OFFER/ACK |
| DNS 解析器 | ✅ | `net/dns.h/c`：查询构造 + 响应解析 + 同步 resolve（忙等 + monotonic_ns 超时） |
| DNS 服务器地址 | ✅ | 从 DHCP option 6 获取，不硬编码 |
| 边界检查 | ✅ | DNS 响应解析全程 `p + N > end` 检查，防越界 |

### 网卡驱动 DMA 地址修复 ✅

DHCP 调试过程中发现网卡驱动两个历史 bug，导致 RXON=0（接收器未启动）和 MAC 地址截断：

| 项 | 状态 | 说明 |
| --- | --- | --- |
| DMA 地址转换 | ✅ | `amd_am79c973.c`：5 处 DMA 地址（init_block/描述符环/buffer）加 `VIRT_TO_PHYS()`，网卡 DMA 需物理地址非虚拟地址 |
| CPU 访问转回 | ✅ | `amd_am79c973.c`：send/recv 函数 2 处 CPU 访问加 `PHYS_TO_VIRT()`，描述符 address 存物理地址但 CPU 需虚拟地址 |
| MAC 地址截断 | ✅ | `net/network.c`：`uint32_t` → `uint64_t` 接收 MAC 地址，原截断高 16 位致 DHCP chaddr 后 2 字节为 0 |
| IP 格式宏字节序 | ✅ | `net/ipv4.h`：`JLOS_IPV4_FMT` 字节顺序修正，网络字节序 uint32 最低字节是第一个八位组 |

### 验证结果 ✅

VMware Player NAT 模式，DHCP 全流程验证通过：

```
BOUND: ip = 192.168.159.133, mask = 255.255.255.0, gw = 192.168.159.2, dns = 192.168.159.2
```

- `ping 192.168.159.133` — 7/7 packets received, 0% loss
- `curl http://192.168.159.133:1234` — HTTP/1.1 200 OK（内核 HTTP 服务器响应）
- `echo "johnbeauty" | nc -u 192.168.159.133 5678` — UDP 回显正常

### 后续规划（v4.1 路线，基于项目核心子系统扫描）

#### 项目核心愿景

**JLOS 不是 Linux 的复制品。** 目标是做一个基于现代计算机世界全面成果的内核——一气呵成、优雅、充分利用近几十年来计算机发展的成果和经验。相比 Linux 因长期发展而累积的历史包袱，JLOS 从设计之初就采用现代最佳实践：现代 C 标准（C23）、现代硬件特性（64 位/SMP/现代中断控制器）、现代内核设计理念（HAL 分层/经典数据结构/生产级正确性）。

NTP 同步走用户空间守护进程路线（经典做法），内核只提供 syscall。以下按依赖与收益排序：

| 优先级 | 阶段 | 内容 | 依赖 | 备注 |
| --- | --- | --- | --- | --- |
| ~~**高**~~ | ~~SMP 实现~~ | ~~APIC+IPI+per-CPU 激活+AP 启动+负载均衡+锁粒度细化~~ | — | **已完成**：8 步全部落地 + 3 项竞态修复，54/54 全 PASS |
| ~~**高**~~ | ~~C23 标准升级~~ | ~~[[attribute]] + nullptr + constexpr + typeof + 数字分隔符 + 二进制字面量 + enum : type~~ | SMP ✅ | **已完成**：-std=gnu2x + 核心特性落地（nullptr/[[noreturn]]/static_assert/typeof），其余特性（constexpr/[[maybe_unused]]/[[fallthrough]] 等）写新代码时自然采用 |
| ~~**高**~~ | ~~64 位化（P1）~~ | ~~x86-64 long mode：4 级页表 + 64 位 GDT/IDT/TSS + syscall 指令 + ELF64 + 同目录 #ifdef 方式（CONFIG_X86_32/CONFIG_X86_64 同时支持 32/64 位）~~ | C23 ✅ | **已完成**：8 步全部落地 + 运行时验证 54/54 全 PASS。关键修复：fork 子进程 rax、signal_handlers uintptr_t、syscall ABI 64 位化、中断处理链返回类型、TSS 104 字节布局、GDT 语义化宏、signal frame 偏移。嵌入式场景保留 32 位 |
| 中 | 用户态运行时 | malloc/free 用户态堆管理（基于 brk，经典 free-list） | brk（已完成） | 解锁用户态应用开发，NTP 守护进程前置 |
| 中 | 4c | 网络 socket syscall（socket/bind/connect/send/recv/close） | 无 | 向用户空间暴露内核 UDP/TCP 栈，大工程 |
| 中 | 调度器优化 | sleep_queue O(n)→红黑树、zombie 扫描优化、考虑 CFS | hrtimer | 性能热点 |
| 中 | TCP 修复 | send 忙等 spin→睡眠、补全 FSM（LAST_ACK）、拥塞控制 | hrtimer | 功能性 bug |
| 低 | 4d | 用户空间 NTP 客户端 | 4b + 4c | NTP 服务器地址从命令行参数读取 |
| 低 | 中断现代化 | 软中断/tasklet（8259→APIC 随 SMP 一并完成） | SMP ✅ | |
| ~~低~~ | ~~多架构（P2）~~ | ~~ARM64/AArch64 架构支持（凑 x86-64 + ARM64 两套架构；HAL 层已就位）~~ | 64 位化 ✅ | **已完成（v4.4）**：`arch/arm64/` 落地，单核 + `-smp 4`（QEMU qemu-system-aarch64 `virt,gic-v3`）均 54/54；无真机硬件；RISC-V64 暂缓 |

### 实施优先级（历史，已被批次规划取代）

| 优先级 | Phase | 任务                                                                | 依赖        |
| ------ | ----- | ------------------------------------------------------------------- | ----------- |
| **P0** | 0     | Buddy Page Frame Allocator                                          | ✅ 已完成    |
| **P0** | 1     | Paging 全部修复 (per-context lock + clone 浅拷贝 + COW 锁合并等)    | ✅ 已完成    |
| **P0** | 2     | Memory Manager 修复 (prev 合并方向 + tail 更新 + 批量 expand\_heap) | ✅ 已完成    |
| **P0** | 3     | Multitask 升级 (exit stub 修复 + pid hash + O(1) zombie/wait_pid)  | ✅ 已完成    |
| **P0** | 6     | Console/Display 子系统 + Initcall 机制                              | ✅ 已完成    |
| **P0** | 7     | HAL 层架构合规重构（分层模式 + 职责归属 + 下沉 arch + 去 drivers） | ✅ 已完成    |
| **P0** | 8     | 文件系统 + ELF 加载器 + execve + 用户态程序 + SSE2 优化             | ✅ 已完成    |
| **P1** | 5.1   | 锁粒度细化 + 正确性收紧                                             | ✅ 全部核销（PAG-7 → 批次 2 已完成） |
| **P1** | 5.2   | 性能热点                                                            | ✅ MT-1/MT-2 已核销，PAG-4 核心已实现（细粒度可选） |
| **P1** | F5/F7 | open/close/read/write syscall + signal/kill 信号机制                | F5/F7 → 批次 1/3 |
| **P2** | 5.3   | 经典化 / 扩展性                                                     | ✅ MT-4 已核销（残留 fork 上限 → 批次 4），仅剩 MM-3 |
| **P2** | F11/F8 | mmap/munmap syscall + 线程支持（clone）                            | → 批次 3 |
| **P3** | 4.x/5.4 | SMP 预留 + 多架构 HAL 接口                                        | ✅ PAG-5/PFA-5 已核销；4.1~4.6 → 批次 5 已完成；SMP 实现 → 批次 6 已完成 |
| **P3** | F9/F10 | DHCP + DNS 网络栈完善                                              | ✅ 已完成（v3.3） |

***

## Phase 9: 64 位化升级（x86-64 long mode）✅ 已完成（2026-10-19，v4.3）

x86-64 long mode 8 步全部落地，同目录 + #ifdef 方式（CONFIG_X86_32/CONFIG_X86_64）同时支持 32/64 位，嵌入式场景保留 32 位。

### 9.1 八步实施

| 步骤 | 内容 | 状态 |
| ---- | ---- | ---- |
| Step 1 | 引导切换：bootloader 检测 CPUID + long mode 支持 → 进入 long mode（CR0.PG + CR4.PAE + EFER.LME + EFER.LME→LMA） | ✅ |
| Step 2 | 4 级页表：PML4/PDPT/PD/PT + 64 位内存布局（PML4[0] 用户区 / PML4[256] direct map 0xFFFF800000000000 / PML4[511] kernel 0xFFFFFFFF80000000 + heap 0xFFFFFFFF00000000） | ✅ |
| Step 3 | 64 位 GDT/IDT/TSS：GDT 语义化宏（非 magic number）+ TSS 104 字节布局 + IDT 64 位 gate | ✅ |
| Step 4 | 中断入口：64 位中断入口/出口（interrupts_asm.S）+ 中断处理链返回类型 uintptr_t | ✅ |
| Step 5 | 上下文切换：64 位 trapframe（jlos_x86_regs_t 176B = 15 GPR + vector + error + rip + cs + eflags + user_esp + user_ss）+ swtch 汇编 64 位 | ✅ |
| Step 6 | syscall：syscall/sysret 指令 + 参数截断 + jlcy syscall ABI 64 位化 | ✅ |
| Step 7 | SMP 适配：per-CPU GDT/TSS 64 位 + AP 启动 long mode + IPI 64 位 | ✅ |
| Step 8 | ELF/用户态：ELF64 加载器 + jlcy 用户库 64 位 + signal frame 偏移 sizeof(uintptr_t) | ✅ |

### 9.2 关键运行时修复

| # | 问题 | 修复 | 文件 |
| --- | --- | --- | --- |
| BIT64-1 | **fork 子进程 rax 返回值**（严重 Bug）：64 位 `jlos_arch_task_copy_thread` 中子进程 rax 设为 `pregs->rax`（=SYSCALL_FORK syscall number），而 32 位正确设为 0 → 子进程 fork() 返回非零 → 不进入 `pid==0` 分支 → fork_test/signal_test FAIL | `top[14] = 0` | arch/x86/context_switch.c |
| BIT64-2 | **signal_handlers 类型升级**：`uint32_t signal_handlers[]` → `uintptr_t signal_handlers[]`（64 位指针截断） | signal_handlers 字段 + syscall.c/multitask.c 局部变量 | kernel/multitask.h + kernel/syscall.c + kernel/multitask.c |
| BIT64-3 | **syscall ABI 64 位化**：jlcy `syscall()` 参数 `uint32_t` → `uintptr_t`，返回值 `int32_t` → `intptr_t`，所有 wrapper `(uint32_t)ptr` → `(uintptr_t)ptr` + `mmap_arg_struct_t.addr` `uint32_t` → `uintptr_t` | 消除全部 pointer-to-int-cast 警告 | jlcy/include/types.h + jlcy/lib/x86/syscall.c + jlcy/lib/syscall.h + jlcy/include/syscall_abi.h + kernel/syscall.c + jlcy/user/mmap_test.c + jlcy/user/file_test.c |
| BIT64-4 | **中断处理链返回类型**：uintptr_t 升级 | 中断处理函数返回类型 | arch/x86/ |
| BIT64-5 | **TSS 104 字节布局**：64 位 TSS 104 字节布局对齐 | TSS 结构 + GDT 语义化宏 | arch/x86/ |
| BIT64-6 | **GDT 语义化宏**：硬编码用宏替代（非 magic number） | GDT entry 定义 | arch/x86/ |
| BIT64-7 | **signal frame 偏移**：`sizeof(uint32_t)` → `sizeof(uintptr_t)`（64 位信号栈帧偏移） | signal frame setup/restore | arch/x86/signal.c |

### 9.3 64 位内存布局

```
PML4[0]:     用户区      0x0000000000000000 - 0x000007FFFFFFFFFF
PML4[256]:   direct map  0xFFFF800000000000
PML4[511]:   kernel text/data 0xFFFFFFFF80000000
             kernel heap      0xFFFFFFFF00000000
```

- `KERNEL_DIRECT_MAP_BASE = 0xFFFF800000000000`
- `KERNEL_VIRTUAL_BASE = 0xFFFFFFFF80000000`
- 用户栈顶 `JLOS_TASK_USER_STACK_TOP = 0xBFFFF000`（< 4GB，用户代码低地址）

### 9.4 验证

```
双架构编译：0 警告 0 错误（make BITS=32 / make BITS=64）
VMware 4 核：54 passed / 0 failed
```

***

## Phase 10: ARM64 架构移植（已完成，2026-10-26）

QEMU virt/gic-v3 验证（无真机）。进度：A1 启动链、A2 FDT+boot-info、A3 分页真实实现、**单核测试套件 54/54 全 PASS**、惰性 FPU（用户态 FP 已启用）、通用 NIC 抽象 + virtio-net（udp/http 真实跑通）均已完成。

SMP 移植：**Phase A/B/C/D 全部完成**。`-smp 4` 下 AP 1/2/3 online，且**测试套件 54/54 全 PASS**（连续多次稳定）；单核亦 54/54。多核怪象的总根因见 ARM64-16（`.data..percpu` 段被吞致 per-CPU 机制失效），随后 ARM64-17（ESR WnR 漏判 CEL）收尾。

### 10.1 关键运行时修复

| # | 问题 | 修复 | 文件 |
| --- | --- | --- | --- |
| ARM64-1 | **int8_t 跨架构符号性**（严重 Bug）：`typedef char int8_t` 依赖 ABI 符号性——x86-64 plain char 有符号，AArch64（AAPCS64）无符号 → arm64 上 int8_t 实为 0~255：am79c973 `-1` 哨兵变 255 且 `>= 0` 恒真（recv 游标错乱）、mouse console 下溢钳位失效、mouse.c PS/2 delta 符号扩展失效（鼠标单向移动） | `typedef signed char int8_t`（符合 C 标准 int8_t 定义，x86 行为零变化） | common/types.h |
| ARM64-2 | exec-on-self 后 `eret` 到地址 0（`exec return entry 0x0`）：对**当前任务自身** exec 时 `init_arch_user` 在活跃栈顶写初始切换帧，覆盖同帧内 `entry` 局部槽 | 仅对**非当前运行任务**预置切换帧（exec 路径由 `exec_return` 直接 eret） | kernel/multitask.c |
| ARM64-3 | 用户 ELF 文本段取指权限 fault（`ESR 0x8200000f`，UXN）：`elf_flags_to_pte_flags` 从不设 `JLOS_PG_EXEC`；x86 `pte_prot` 不置 NX 故无感，arm64 对非 EXEC 页显式置 UXN | 可执行段（PF_X）加 `JLOS_PG_EXEC` | fs/elf.c |
| ARM64-4 | `ring3_mmap` 页错误被误杀：通用处理器按 **x86 错误码语义**解读 `context->error`，而 arm64 存的是原始 ESR | arm64 侧翻译 ESR（EC/DFSC/WnR）→ present/write/user 位 | arch/arm64/interrupts.c |
| ARM64-5 | paging 单测全 FAIL：arm64 `map_entry` 直接用 `ctx->root`（未分配即失败），x86 有惰性根表分配 | 补 `root_ensure`，user 段惰性分配根表 | arch/arm64/paging.c |
| ARM64-6 | fork/信号子进程 SIGSEGV（退出码 1/2）：COW 路径硬编码 `JLOS_PG_USER_RW` 映射，丢失 EXEC（文本/栈变 NX） | COW 克隆与写时复制按**源页权限**保留 EXEC | kernel/paging.c |
| ARM64-7 | `ring3_signal` FAIL：`arch/arm64/signal.c` 为空 stub（信号帧未实现） | 实现 sigreturn 跳板 + 用户上下文保存/恢复；信号跳板在用户栈故栈需可执行 | arch/arm64/signal.c + kernel/multitask.c |
| ARM64-8 | 用户态执行 FP/SIMD 触发 `EC 0x7`（`pc=0x400030`）：内核未放开 EL0 FP | arm64 惰性 FPU（`CPACR_EL1.FPEN` 只 trap EL0 + `ext_state` 扩到 528B + `EC 0x7` 接 `ext_trap_body`）；jlcy 恢复用户态 FP | arch/arm64/fpu.c + hal/ext_state.h + jlcy/Makefile |
| ARM64-9 | 网络栈与 AMD 驱动硬耦合（`etherframe.h` 直接 include amd 头、backend 为具体类型），arm64 无 NIC | 引入通用 NIC 抽象（`hal/net.h`：`jlos_hal_net_dev_t`+ops+primary_dev，回调走原始 buffer）+ 改 amd/etherframe/network + arm64 virtio-net | hal/net.* + drivers/amd_am79c973.* + net/* + arch/arm64/virtio_net.c |
| ARM64-10 | virtio-net DHCP 首发后 CPU 100% 死等：TX 写成**同步阻塞**等待 `used->idx`，而设备不立即回写（网卡 TX 本质异步） | TX 改**异步**（TX 缓冲池 + 提交即返回 + 下次发送/IRQ 回收），并补 RX 初始 `QueueNotify` | arch/arm64/virtio_net.c |
| ARM64-11 | SMP：`boot_aps` 报 `4 cpus booted` 却无 AP 日志（AP online **假阳性**）：`smp_init` 把 BSP `online=1` 写入 per-CPU 段，`alloc_percpu_areas` **拷贝**后各 AP 也变 1 | AP per-CPU 区**清零**（对齐 x86，不再拷贝）——与 ARM64-13 同根因（拷贝 BSP 运行时 per-CPU 段），现象不同 | arch/arm64/smp.c |
| ARM64-12 | SMP：AP 取指 `Prefetch Abort`（`ESR translation fault L0, FAR=ELR=0x4008028c`）后无 `VBAR` → 无限 abort：`paging.c` 内核页表初始化执行 `__pgtable_start[0]=0`，清掉 boot 期 identity 表；AP 复用 `TTBR0` 后低地址取指失败 | AP 次核入口（MMU off 阶段）**自建 identity 映射**（`L0_T0[0]→L1_IDMAP`，`L1_IDMAP[RAM]→RAM block`） | arch/arm64/boot.S |
| ARM64-13 | SMP：BSP 栈被破坏（`check_pattern` 返回到 0 → `SAVE_FRAME` 用坏 `sp` 递归 **318101 次 Data Abort**）：`alloc_percpu_areas` 拷贝把 BSP 运行时 `current_task`（=BSP idle）等带给了各 AP；AP 在 `sched_init_cpu` **之前**已开中断，定时器 IRQ 以 BSP 任务为“当前”调度 → 破坏 BSP 任务/栈 | AP per-CPU 区**清零** + `ap_main` 把 `daifclr` **后置到 `sched_init_cpu` 之后** | arch/arm64/smp.c + arch/arm64/ap_boot.c |
| ARM64-14 | SMP：AP 的 `ap_main` 运行栈与其 idle 任务栈**共用同一槽**，idle 预置帧覆盖 ap_main 活跃栈 | linker 拆 `__ap_boot_stack`（启动栈）/`__ap_idle_stack`（idle 内核栈），`boot_stack_info` 返回 idle 段 | arch/arm64/linker.lds.S + context_switch.c + smp.c |
| ARM64-15 | SMP：GIC **SGI 未使能**（`jlos_arch_gic_irq_unmask` 只处理 `intid>=16`），目标核收不到 IPI → `tlb_shootdown` 死等 `done` | redistributor 使能 SGI 0-15；`unmask/mask` 覆盖 `intid<32`（SGI+PPI） | arch/arm64/gic.c |
| ARM64-16 | SMP **总根因**：`.data..percpu` 输出段为空 → `percpu size = 0` → `jlos_kalloc(0)` 失败 → 各 AP 的 `per_cpu_offset` 恒 0 → **AP 与 BSP 共用同一 per-CPU 槽**（current_task / hrtimer base / gic rdist / tick 全部串台）→ 多核一切怪象（BSP tick 停摆、栈被破坏、cascade 挂起等）。根因：linker `.data : { *(.data .data.*) }` 中 **`.data.*` 通配符吞掉了 `.data..percpu` 输入段**，使后置的 `.data..percpu` 输出段为空 | 将 `.data..percpu` 输出段移到 `.data` **之前**（顺序匹配优先），段恢复非空（648B），AP offset 各异 | arch/arm64/linker.lds.S |
| ARM64-17 | SMP：`jlos_copy_to_user`（内核写用户页）触发 `ESR 0x9600004f`（EC=0x25 同 EL Data Abort）被**误杀**：`jlos_irq_context_init` 翻译 ESR 时 **WnR 只对 `EC==0x24(LEL)` 取、漏了 `0x25(CEL)`** → 把"内核写 COW 只读页"判成 `write=0` → 走 kill 而非 COW。x86 因错误码天然含写位无此问题 | 数据 abort 的 WnR 对 **LEL/CEL 都取** | arch/arm64/interrupts.c |
| ARM64-18 | arm64：`virtio_net_init_hw` 读 MAC 用**字节偏移** `virtio_reg_read(ctx, JLOS_VIRTIO_REG_CONFIG + i)`（i=0..5）→ 地址 `0x100+i` **未对齐**（i=1 即 `0x101`）→ Device 内存未对齐访问 fault（`kernel pf addr=0xffff00000a003d01`），**带 virtio-net 启动即崩** | 改为**按字对齐读**（读 `0x100`/`0x104` 两个字组合 6 字节 MAC） | arch/arm64/virtio_net.c |

### 10.2 非阻塞优化（稳健性 A + 性能 B，2026-10-26）

| 项 | 内容 | 文件 |
| --- | --- | --- |
| A2 | arm64 惰性 FPU 的 owner 改 **per-CPU**：原为全局 static（SMP 下两核同时用 FP 会互相踩；x86 因用户不用 FP 未暴露，arm64 用户启用 FP 故必须改）；随之去掉全局锁 | arch/arm64/fpu.c |
| A1 | PAN/uaccess：HAL 增 `jlos_hal_uaccess_begin/end`（arm64 按 `ID_AA64PFR0_EL1.PAN` 检测后 `msr pan,#0/#1`，用 `.arch_extension pan`；x86 空实现）；包裹全部内核→用户内存访问点（copy_to/from_user、exec 用户栈、信号帧） | hal/hal_arch.h + arch/{arm64,x86}/hal_arch.c + kernel/syscall.c + kernel/multitask.c + arch/arm64/signal.c |
| B1 | 启用 arm64 **ASID**：`jlos_paging_context_t` 加 `asid`；`tables_clone` 分配、`tables_destroy` 释放；`jlos_hal_paging_switch(root, asid)` 把 8-bit ASID 编码进 TTBR0[63:56]，**切换不再全量 flush** | hal/paging.h + arch/arm64/paging.{h,c} + arch/x86/paging.c + kernel/paging.c |
| B2 | 随 ASID 达成：切页表免全量 flush；TLB shootdown 本就 per-mask/per-va | arch/arm64/paging.c |
| B3 | arm64 `jlos_memcpy/memset` 汇编（`ldp/stp` 16B）覆盖 common 的 weak 版 | arch/arm64/lib/{memcpy,memset}.S |
| B4 | 内核直接映射区 **2MB 块映射**：`map_range_entry` 对内核区（va≥`KERNEL_DIRECT_MAP_BASE`）写 PMD block；用户页保持 4KB（保 COW 语义） | arch/arm64/paging.c |
| B5 | reschedule IPI 仅在 `need_resched` **0→1** 时发送（避免重复 SGI） | arch/arm64/smp.c |

**验证**：单核 54/54、`-smp 4` 54/54；x86-64/32 clean 编译通过。**注意**：改 `hal/paging.h` 结构体布局后必须 **clean 重建**（Makefile 无头文件依赖跟踪，否则旧 .o 用旧布局导致随机崩溃）。

**日志精简（2026-10-26）**：删除 arm64 运行日志中的**无用调试打印**——逐扇区 `xfer`、`elf ehdr`、`ctxsw exec return`、每条 `abort esr`、virtio 枚举/feature、`partition`/`fat32 cluster`/`udp socket` 等内部细节（**直接删语句**，不降级为 debug、不关 `JLOS_KERNEL_DEBUG`）；保留设备 `ready`、时钟选择、`rootfs mounted`、测试结果。日志行数 ~489 → ~138，`-smp 4` 54/54。连带修复 ARM64-18（virtio-net MAC 未对齐 MMIO 读）。

***

## 已解决遗留项归档

> 下列遗留项已在后续阶段解决或决定不做，从各「已知遗留」表移出，统一归档于此：

| 编号 | 问题 | 处理 |
| --- | --- | --- |
| PFA-R1 | 全局单 spinlock 多核瓶颈 | 5.1 拆为 buddy+refcount+owner 三套锁 + 批次 5 per-CPU frame cache |
| PFA-R2 | boot_alloc 用完不释放指针 | 核验无影响：s_boot_heap_ptr 为 static 标量，init 后不再引用，区域已 mark_reserve |
| PAG-7 | 无 page table slab cache | 决定不做：被 PFA per-CPU refill 替代（5.5 PAG-8） |
| MM-3 | 无 per-type cache | 决定不做：通用 size class 已覆盖，收益太小 |
| MT-3 | O(n) 调度选择（4 层 × n 任务） | rq[] per-level 链表 + rq_nonempty bitmap ctz 选层，O(1) |
| MT-4 | 静态 256 task 数组 | tasks 动态指针数组 + add_task 倍增扩容 |
| MT-6 | 单全局 runqueue | 批次 5 per-CPU runqueue（rq[JLOS_MAX_CPUS] + rq_nonempty） |
| CON-1 | 日志无环形缓冲 + 历史查看 | F14 环形缓冲 + render_view + PgUp/PgDn |
| CON-2 | 串口无宏开关 | F15 JLOS_SERIAL_ECHO 编译期宏 + \b 不输出串口 |
| FS-1 | FAT32 只读挂载 | 批次 1 create/write/unlink |
| FS-2 | 无 open/close/read/write syscall | 批次 1 完成 open/close/read/write/lseek/unlink |
| FS-3 | dentry 无 LRU 淘汰 | 批次 4 DCACHE_MAX=256 + dentry_shrink |
| A1 | 用户态代码与内核混编 | jlcy 独立子项目 + ELF 加载器 + execve |
| A2 | 0~1MB 恒等映射残留 | 核验无残留，切换 CR3 后 boot 恒等映射即失效 |
| A3 | boot_page_dir 内存未释放 | PFA init 末尾 free_boot_tables + refcount_dec 回收 |
| BUG-1 | VMA 中间挖洞拆分区间反向 | 已修复：`kernel/vma.c:186-188` |
| BUG-2 | arm64 缺页 `!pte \| !(...)` 不短路 | 已修复：`arch/arm64/paging.c:480` 改 `\|\|` |
| BUG-3 | arm64 页表销毁双重地址转换 | 已修复：`arch/arm64/paging.c:533-540` 统一 `VIRT_TO_PHYS` |
| BUG-4 | x86 2MB 大页释放阶数错配 | 已修复：`arch/x86/paging.c:415` 改 `free_n(..., 512)` |
| BUG-5 | TCP 非 SYN push 20B 但结构 24B | 已不成立：头结构为 20B，按 `tcp_hdr_len` push |
| 审计-2 | pipe refcount 非原子 | 已修复：`kernel/ipc.c:133-144` 原子增减 |
| 审计-2 | inode 每次 lookup 新建 | 已修复：`fs/vfs.c:505` 先查 `s_inode_hash` |
| 审计-2 | ATA 轮询无上限 | 已修复：`drivers/ata.c:58,98` 加超时宏 |
| 审计-2 | COW 未跨核 shootdown | 已修复：`kernel/paging.c:149-153`（其忙等形态见 R-02） |
| 审计-2 | 网络跑硬中断、无 backlog | 已实现：`net/network.c:31-63`（线程化见 R-16） |
| 审计-2 | 老化失效 / 僵尸回收 | 复核为设计自洽（误报），不改 |

***


***

## 全项目生产级差距与后续升级路线（2026-10-26 扫描，历史快照）

> **2026-11-13 归档说明**：本节为 10-26 快照，已被文末《2026-11-13 全项目复核与升级路线》取代。第 1/2 节中 BUG-1~5 及多数高置信项已修复并移入「已解决遗留项归档」，请勿据此排期；其余条目按 R 编号在文末重新登记。

> 依据「优化原则」第 1 条（先修 BUG）与第 5/10 条（对齐成熟系统最终形态），对 kernel/arch/hal/net/fs/drivers/构建 做代码级扫描。以下为**待办路线**，非已完成项。

> **进度（2026-10-27）**：**P0 全部完成** —— 第 1 节 5 条硬 bug 与第 2 节高置信项均已修复并核验（x86 4 核 + arm64 `-smp 4` 均 54/54）。其中「老化失效」「僵尸回收」经逐行复核为**误报**（设计自洽），未改动。P2 跨架构一致性/安全主体完成（见下）。
>
> **进度（2026-10-28）**：**P2 全部完成** —— P2-1 异常表 uaccess（汇编 usercopy + `.ex_table`，查找/排序用新增 `dsa/search.c`、`dsa/sort.c`，基础设施归新子系统 `kernel/exception_recover.c`，中断返回写回 IP）；P2-2 PCID（x86-64 启用 CR4.PCIDE + per-ctx PCID + 复用前全核失效独立原语 `jlos_hal_paging_flush_all_tlb_shootdown`，arm64 复用 `tlbi vmalle1is`）。**三架构均 54/54**（期间修掉 32 位 cdecl `esi/edi` 未保存 bug）。
>
> **进度（2026-10-29）**：**P3-1 kthread 完成** —— 新子系统 `kernel/kthread.c`（内核线程：`create/run/stop/should_stop`；内核线程守护线程 `kthread daemon` 负责异步创建 + 统一父）；`jlos_task_t` 加 `kthread` 指针；`task_free_locked` 释放回调 + `reap_all_zombies` 延迟回收（避免 stop 等待期 use-after-free）。arm64 `-smp 4` 54/54。P3-2 workqueue 进行中。
>
> **进度（2026-11-02）**：**P3-2/3/4/5 全部完成，arm64 `-smp 4` 实测 54/54** —— P3-2 workqueue（per-CPU worker + work 去重 PENDING 位 + barrier flush + system wq）；P3-3 softirq（per-CPU 位图 + 中断退出触发，独立子系统）；P3-4 NAPI（中断 `raise(NET_RX)` → 软中断 poll 主网卡）；P3-5 socket（`net/socket.c` 统一 socket 层 + 接收队列背压 + TCP 接收失败语义对齐 Linux（丢段不 ACK 不 RST / 乱序 DUP ACK / 畸形丢弃 / 真违规才 RST）+ fd 类型 `NET_SOCKET` + syscall 30..36 + `dsa/search.c`、`dsa/sort.c` 算法库 + #14 jlcy 用户态 POSIX socket API 与 accept 地址回填）。期间修：workqueue 缺链接符号、32 位 usercopy `esi/edi` ABI、clangd per-子树 `.clangd` 入口。下一步 #3 全链路运行时验证（前置：内核 loopback 快速路径 + INADDR_ANY 通配）。
>
> **进度（2026-11-03）**：**#3 全链路验证 + TCP 完整化 #4/#5 完成（arm64 55/55）** —— #3 loopback 快速路径（ipv4 127/8 回注 + INADDR_ANY 通配 + port-only hash 根治 bucket 错位）+ `ring3_socket` 用户态 echo 用例（基线 54→55）；#4 TIME_WAIT/CLOSED 终态定时回收（内嵌 hrtimer，TIME_WAIT 60s / CLOSED 1s，TIME_WAIT 分支 FIN-only ACK 消除双 TIME_WAIT ACK 风暴）；#5 accept 多连接 backlog（listener 独立表 `jlos_hash_uint16` + SYN 创建独立连接 socket + accept 队列 + 半连接 3s 超时；**接收缓冲下沉 tcp_socket**（Linux sk_receive_queue 形态），**删除 handler/binding 机制**根治"数据早于绑定"竞态，UDP 保留 handler 模型）；`jlos_list_count` 补 dsa/list.h；ISN 提宏 `JLOS_TCP_INITIAL_SEQUENCE`。遗留：socket fd 引用计数（fork 继承/close 竞态）、accept 队列残留清理、#6 重传+rwnd。
>
> **进度（2026-11-04）**：**TCP 完整化 #6a 完成 + 两个基础设施 bug 修复 + #6b 首项乒乓修复（arm64 55/55）** —— #6a 发送侧重传（`jlos_tcp_retrans_backup/purge/ack/send` + 重传定时器 RTO 1s 指数退避封顶 60s；SYN-ACK 重传 3 次放弃接管半开连接回收；**随机 ISN** `jlos_tcp_initial_sequence`（端口对混哈希⊕单调时钟）替代固定魔数；硬编码全量宏化：`JLOS_IPV4_PROTO_TCP/UDP/ICMP`（ipv4.h）+ `JLOS_TCP_WINDOW_MAX/SEQ_MAX/DATA_OFFSET_SYN/HEADER_LEN_SYN` + `provider_send` 薄壳化 `jlos_tcp_send_segment(retransmit)`）；**hrtimer 中断无锁 bug**（`jlos_hrtimer_interrupt` 无锁操作红黑树与进程持锁 start/cancel 竞争致树损坏死循环——修复为 Linux 形态：持锁摘到期 timer→放锁跑回调→重取锁循环）；**RST 不入重传备份**（原条件漏 RST 致无限重传风暴 + 栈上临时 socket 的 timer 挂全局基 UAF）；**#6b 首项回环 ACK 乒乓修复**——根因链：同步回环递归 + seq 不匹配 else 分支无条件回 ACK（期望不推进无收敛）+ `kalloc(0)` 返回 nullptr 致匹配纯 ACK `enqueue(0)` 必失败破坏唤醒语义 + socket 释放未清 retrans timer 遗悬垂（UAF 读出垃圾 dst 触发 ARP 风暴）。修复：**回环统一以太网帧入口**（ipv4 回环分支封完整帧，`jlos_ether_frame_provider_on_frame_received` 统一 raw/backlog 两路）+ **ACK 不触发 ACK**（RFC 793：seq 匹配纯 ACK 静默；数据段才回 ACK；不匹配数据段回重复 ACK 触发对端重传）+ **socket 释放点统一 `jlos_tcp_socket_release_purge`**（retrans 队列 + retrans timer cancel + receive queue）。**backlog 软中断基础设施已就绪**（network.c per-CPU `input_pkt_queue` + `jlos_netif_rx` 对齐 Linux netif_rx/softnet_data 形态，ipv4.c 一行切换启用），前置依赖：软中断上下文睡眠点审计（TCP 接收路径 semaphore_post/cond_broadcast）——按依赖顺序（优化原则 6）后置。期间修：`this_cpu_ptr` 传参（宏不做取地址）、`jlos_tcp_socket_release_purge` 定义顺序。
>
> **进度（2026-11-04 下午）**：**#6b 追加四层修复 + fork_pressure 回归根因定位 + 形态决策（arm64 55/55 终验）** —— 追加修复：①**backup 跳过条件 bug**（原 `len == 0` 但实参为 total_length ≥ 20，纯 ACK 从 #6a 起一直被备份；FIN 未确认场景纯 ACK 项永滞留 → 每秒重发 → 软中断循环抢 CPU → fork_pressure 饿死；修正为 `len <= sizeof(头) && 无 SYN/FIN`）；②**FIN case 入口统一 `retrans_ack`**（同时关闭 FIN_WAIT1/CLOSE_WAIT/LAST_ACK 分支漏清 FIN 项）；③**TIME_WAIT 分支补 `retrans_ack`**（终态收到的对端 ACK 确认我方 FIN，否则重传项永存）；④**回环统一以太网帧入口**（ipv4 回环封完整帧，etherframe 抽 `jlos_ether_frame_provider_on_frame_received` 统一 raw/注入两路）。**回环乒乓竞态（x86 VMware 实测卡死）根治：ring3_socket 从概率性卡死变稳定 PASS**。**fork_pressure 回归根因（二分定位）**：per-CPU 区分配提前链——alloc 从 LATE boot_aps 提前到 main + arm64 实现 kalloc→PFA，**AP 区失去"BSP 终态快照"搭车初始化**（fpu_owner 等依赖快照的 per-CPU 值在 AP 区异常）；二分排除 hrtimer 改造（回退版仍 FAIL）与打点开销（删净仍 FAIL），alloc 回滚原位 + 同步直调验证 **55/55**。**形态决策**：回环同步直调（统一帧入口）为当前最终形态 55/55；**backlog 软中断基础设施保留**（network.c `jlos_netif_rx`/per-CPU queue/rx_action 全部就绪，ipv4.c 一行切换），启用前置依赖=per-CPU 初始化完整方案（AP 侧自初始化审查替代"快照搭车"）+ 软中断上下文睡眠点审计——按依赖顺序（优化原则 6）后置。期间修：x86 alloc 单页截断隐患（改 alloc_n 多页，备用）。**arm64 `-smp 4` 终验 55/55，三架构编译绿**。遗留：socket fd 引用计数、#6b rwnd/流控 + recv 对端 FIN 返回 0、per-CPU AP 侧自初始化方案、P4 内存完整性。
>
> **进度（2026-11-05）**：**#6b 收尾闭环——FIN/TIME_WAIT 两组 retrans_ack 追加保留 + hrtimer base 归属完整版落地（arm64 55/55）** —— 单变量二分收敛 53/55 卡死源：`close` 路径 FIN case `retrans_ack` → `hrtimer_cancel` 跨 CPU base 锁自旋（`rack cancel in` 无 `out` 硬数据）。**根因链闭环（既有缺陷非回归）**：①TCP 全部 start/cancel 均传当前 CPU base（`jlos_hrtimer_get_base`），socket 被并发客户端 + 进程跨核迁移使用 → 同一 timer 跨 CPU re-start 时 `start` 只从传入 base 摘除，对不在树里的节点执行 `rbtree_remove` → **树损坏 + 节点同挂两树** → interrupt 遍历损坏树持锁死循环 → cancel 自旋；②`jlos_hrtimer_init` 不清 `timer->base`，堆/栈分配 timer 的 base 为垃圾指针 → "init 后未 start 就 cancel"锁垃圾地址。**修复（对齐 Linux `switch_hrtimer_base`/`timer->base` 形态）**：init 补 `timer->base = nullptr` + start 跨 base 摘除（按 base 指针地址序双锁防 AA 死锁，摘旧树置 active=false 后走单锁路径统一插入）+ cancel 按挂载 base（`tbase = timer->base ?: 传入`，先前已落）；FIN case（:418）/TIME_WAIT（:371）两组 `retrans_ack` 追加保留。期间消融教训：cancel tbase 归属与 start 跨 base 摘除必须成对出现（单边实施：版1 无 active/垃圾 base 防护 → hrtimer 套件卡死；简化版无跨 base 摘块 → nanosleep FAIL），以及 `active` 语义 = "挂在 base 树上"（迁移块摘旧树后须置 false，否则单锁路径对新树误 remove 复刻树损坏）。**arm64 `-smp 4` 实测 55/55**（hrtimer 3/3、ring3_socket/fork_pressure 连锁恢复），三架构编译绿。**收尾（同日）**：x86 VMware 复验 **55/55**（双架构闭环）；残留打点清零（tcp.c `psend in`）。**构建隔离三处修复（x86 复验后 arm64 回归暴露）**：x86 构建触发 jlcy disk 后 arm64 QEMU 报 `not aarch64` 假性 FAIL——①`arch/x86/Makefile` jlcy disk 调用补传 `ARCH=x86`（原依赖 jlcy 默认值）；②jlcy `USER_ELFS` 产物从共享路径 `user/%.elf` 迁 `$(OBJ_DIR)/user/`（最终 ELF 与 .o 同层隔离，根除"后构建架构覆盖先构建 ELF → 磁盘依赖时间戳重打包污染"链）；③`OBJ_DIR` 按 ARCH+BITS 隔离（`obj/x86_64` / `obj/x86_32` / `obj/arm64`，对齐内核 objtree 命名规范，根除 x86 64/32 位 .o 互踩）。验证：x86 构建（BUILD_DISK=1）后 arm64 run 仍 55/55，x86-64/aarch64/i386 ELF 各归其位。遗留：`:523` 序号方向混淆修正启用、echo 96KB 大流量轮重启用（待 backlog 异步化 + 软中断睡眠点审计）、per-CPU AP 侧自初始化方案、socket fd 引用计数。
>
> **进度（2026-11-08）**：**backlog 异步化启用 + per-CPU 基建完整闭环（arm64 + x86 双架构 55/55）** —— ①**per-CPU 区分配时序修复**：x86 CPU 枚举（ACPI MADT）从 DEVICE initcall 拆出 `jlos_acpi_scan_cpus`，与区分配合并为 `jlos_smp_setup_percpu`（main 显式调用、PFA 就绪后、initcall 前），解决 x86 `s_num_cpus` 枚举晚于 main 导致 AP 区未分配、boot_aps 防御静默 skip 全部 AP 的单核卡死（arm64 枚举在 boot 链故未暴露）；alloc 改 PFA `alloc_n` 页粒度多页（根除 x86 单页截断 + 页对齐），双架构 boot_aps 保留 offset 缺失防御（err 日志），x86 offset 查表补边界检查。smp 三入口硬时序：`jlos_smp_init`（早于 mmu，BSP 区初值）→ `jlos_smp_setup_percpu`（PFA 后，枚举+分配）→ `jlos_hal_smp_boot_aps`（LATE，AP 启动）。②**backlog 异步化启用**：backlog 队列/lock 从 SUBSYS 全 CPU 循环改每核自 init（`jlos_net_backlog_init_cpu`），softirq 同改（`jlos_softirq_init_cpu`），双架构 ap_main 显式链补调；ipv4 回环分支切 `jlos_netif_rx`（完整以太帧入 per-CPU backlog → softirq rx_action 出队 → etherframe 统一入口）。**软中断睡眠点审计结论**：post/broadcast 为唤醒语义（`jlos_task_wakeup` 只置 SET_READY + 入队 + set_need_resched IPI，不直接调度），wait 全在 syscall 进程上下文——softirq 上下文安全。③**日志收敛**：删除 UDP/TCP/ICMP/ARP/etherframe/eth 驱动热路径每包 debug 打印 40+ 条，保留异常分支 debug 与状态转换 info（DHCP/init），补 SYN-ACK 放弃回收 warn。**验证：arm64 `-smp 4` 与 x86 VMware 均 55/55、AP 1/2/3 online**。遗留：TCP recv 对端 FIN EOF（当前队列空+FIN 后仍阻塞、无返回 0 语义）、真实窗口通告（固定 `JLOS_TCP_WINDOW_MAX`）与发送侧流控（无 snd_wnd/inflight）未实现；echo 96KB 大流量实测（前置已满足）；DHCP 重复 OFFER（实测同一 OFFER 处理 3 次）；per-CPU 区下沉 kernel/percpu.c（架构去重，方案已定）；socket fd 引用计数。
>
> **进度（2026-11-09）**：**P3.5 ① recv EOF 双架构闭环（arm64 + x86 55/55）** —— 语义（对齐 Linux recvmsg）：对端 FIN → CLOSE_WAIT 且接收队列读空 → recv 返回 0（EOF）；RST/异常终止（CLOSED 且未本地关闭）→ -1；本地 close → -1；数据先于 EOF（`!empty` 优先）。修复：RST 分支（tcp.c:367）与 FIN case（内层状态机 switch 之后，覆盖全部 FIN 状态）状态变化点 `jlos_semaphore_post(&receive_wait)` 唤醒；recv 等待循环（socket.c）在同一临界区读 `tcp->state` 判定（计数信号量天然无 lost-wakeup：post 先于 wait 累积计数，wait 立即返回后重判）。echo 用例补 server 侧 EOF 校验（回显后 recv 必须返回 0），覆盖"FIN 先到直接返回"与"阻塞后被 FIN 唤醒"两条路径。**过程中一次落点错误**：FIN/ACK 两 case 形状相似（`switch + skip_payload`），post 误加进 ACK 分支 → arm64 真等待路径永久阻塞（`client: closing` 后无 `server: eof`），x86 因 ACK 冗余 post 残留走"抢跑"路径侥幸通过——判据：FIN 处理时 state 打点始终=4，实为 ACK 分支打点；修正后 **arm64 `-smp 4` 55/55（`server: eof 0`）、x86 VMware 55/55**。下一步：② 真实窗口通告（rwnd）→ ③ 发送侧流控（inflight/snd_wnd 阻塞等 ACK，依赖 EOF 语义）→ ④ echo 96KB 总验收。
>
> **进度（2026-11-09 下午）**：**P3.4-Q1 完成——`make test` 一键回归 + 产物/日志按架构归档** —— ①`build/run_tests.sh` + `make test`：三架构构建（x86-64/x86-32/arm64），**x86-64 与 arm64 由 QEMU 自动跑**（串口日志 `out/<arch>/serial.log`），进度可见（构建行 + 运行中每 10s 报当前套件），超时兜底（`timeout` 包裹，杀进程组），失败自动 tail 日志，退出码 0/1；**x86-32 构建就绪 + VMware 手动运行**（QEMU 32 位兼容性遗留）。②**产物全部迁 `out/<arch>`**：`TARGET_ELF/IMG/BIN/ISO`、`disk*.vmdk/img` 统一归档（根目录不再残留）；jlcy `DISK_DIR` 参数化；`objtree` 定义下沉 arch Makefile（修复 arch 规则中 `objtree` 未定义被展开为根路径 `/johnkernel-*.elf` 的构建错误）。③**QEMU 用户级安装**（无 sudo）：`qemu-system-x86`/`qemu-system-common`/`qemu-system-data`/`seabios`/`vgabios`/`libslirp0` deb 解包至 `~/qemu-x86` + wrapper（`LD_LIBRARY_PATH`、`QEMU_MODULE_DIR`、`-L` BIOS 目录）。④**x86 QEMU 环境适配**：`-m 1024 -smp 4 -cpu max -boot d`；`pcnet,romfile=`（QEMU 未显式指定 NIC 时自动加 e1000 且缺 option ROM）；**必须保留默认 VGA**（`-vga none` 下 grub 无 VBE 模式信息 → framebuffer 初始化用 0 地址卡死）。**验证：`make test` 全绿——x86-64 QEMU 55/55、arm64 QEMU 55/55、三架构构建 PASS**。遗留（P6）：①**32 位 QEMU 兼容性缺陷**——4 核卡在 CORE `memory_manager_init`（triple fault 复位循环）、单核卡在 `ring3_nanosleep`（用户态加载/执行）；VMware 32 位 4 核 55/55 正常，疑 QEMU 32 位 ACPI/APIC/中断模拟差异或 32 位 per-CPU/ring3 缺陷；②**无 VBE/无显示设备时 `jlos_hal_arch_display_init_fb` 未判空 → 卡死**（QEMU `-vga none` 暴露，AIOS 要求降级运行）；③bat 脚本简化（指向 `out/x86_64` 产物、去掉重复 make clean/build）。
>
> **进度（2026-11-09 傍晚）**：**P3.4-Q2 方案 A 重排——回滚跨核心跳版看门狗，按经典顺序重排** —— 首版实现（`kernel/watchdog.c` 跨核 tick 心跳比对）经审查不是经典最终形态：①只检测"某核 tick 停"，**全核 tick 停（BSP 全局时间冻结）无人报警**，缺 hardlockup 能力；②报警无栈回溯/当前任务/寄存器，定位价值不足；③形态偏离 Linux"每核自检"、派生出多检查者去重等额外复杂度。已回滚（删除 `kernel/watchdog.c/h`、`multitask.c` 接入还原，工作区与 HEAD 一致，基线 `make test` 双架构 55/55）。**重排后的 P3.4 顺序**：①**Q0 时间子系统欠账**——全局时间/所有 hrtimer 依赖 BSP tick（`tick_hrtimer_func` 仅 BSP 调 `jlos_timek_on_tick`），改造为每核独立 tick/时钟源（看门狗地基）；②**Q6 前置**——kallsyms + 栈回溯 + 寄存器 dump（看门狗报警的信息来源）；③**Q2 softlockup**——每核 hrtimer 自检 + dump_stack（Linux 形态）；④**Q2b hardlockup**——x86 APIC NMI / arm64 GICv3 伪 NMI（先核查 JLOS GICv3 的 FIQ/伪 NMI 支持程度，不支持则 arm64 先留跨核兜底并记录边界）；⑤Q5 断言分层、Q3 编译期契约、Q4 规范检查、Q7 内存观测。**过程教训**：内核子系统改动须先给完整方案、用户明确授权后再动手（Q2 首版未按此执行，已回滚）；跨核 `monotonic_ns` 不可直接相减（各核时间轴毫秒级偏差 → uint64 回绕假锁死），跨核比较用计数。
>
> **进度（2026-11-10）**：**Q6 Step 1 完成——kallsyms 符号表两阶段链接 + 二分查找（三架构 55/55）** —— 新增 `build/gen_kallsyms.sh`（`nm -n --defined-only` 过滤 TtDdBbRrWw，生成 `.rodata.kallsyms`：地址数组 + 名字指针数组 + count；地址用字符串 `0x%s` 输出避免 awk 64 位整数精度丢失；32 位 `.long`/64 位 `.quad` 按 `JLOS_BITS`）、`kernel/kallsyms.c/h`（`jlos_kallsyms_lookup` **复用 `dsa/search.h` 的 `jlos_upper_bound`**，`jlos_kallsyms_print` 打印 `name + 0xoffset`，未知地址按 64/32 位分支打印）。构建：根 Makefile 两阶段（`vmlinux.stage1` 链接时 `--unresolved-symbols=ignore-all` 解决"kallsyms.c 引用数据表、数据表由 stage1 生成"的鸡生蛋；`cmd_link` 最终链接必须包含 `$(KALLSYMS_OBJ)` 数据对象；`TARGET_BIN` 依赖同步加入）。**踩坑记录**：①手动改坏 Makefile（括号错乱/recipe 挤行/漏依赖/NM tab）→ 格式敏感文件应直接由 AI 改；②`cmd_link` 依赖加了但链接命令漏数据对象（undefined reference 直接原因）；③gen 脚本漏地址数组输出段；④x86_32 `address >> 32` 移位溢出（-Werror）→ 条件编译。**验证**：三架构编译绿；自检 `jlos_kallsyms_print(john_sunshine_main)` 串口输出 `john_sunshine_main`；`make test` x86-64/arm64 55/55。下一步 Q6 Step 2：栈回溯（frame pointer）并入 `exception_recover.c/h`，arch 仅提供帧链读取钩子。
>
> **进度（2026-11-10）**：**Q6 Step 2 完成——frame pointer 栈回溯 + 寄存器 dump 接口（三架构 56/56）** —— 归属按横切层收敛：`kernel/exception_recover.c/h` 承载通用 `jlos_dump_stack()`（帧链遍历逻辑通用——x86 rbp 与 arm64 x29 帧布局相同 `[fp]=prev,[fp+8]=ret`；边界=8B 对齐、有当前任务时校验任务栈范围、帧指针单调递增防环、最大 32 帧）+ 架构钩子声明；`arch/x86/interrupts.c` 与 `arch/arm64/interrupts.c` 各只实现 `jlos_arch_read_frame_pointer()`（1 行内联 asm）与 `jlos_arch_dump_regs()`（x86 按 CONFIG_X86_64/32 **两分支字段**；arm64 regs[31] 72 位打印、循环 `i<28` + x28/x29/x30 单独，修复原 `i<31` 步长 4 访问 regs[31] 越界）。`Makefile` CFLAGS 加 `-fno-omit-frame-pointer`；`build/gen_kallsyms.sh` 补 `.note.GNU-stack`（arm64 `%progbits`/x86 `@progbits`，消除可执行栈警告）。**验证**：三架构编译零错误零警告；`make test` x86-64/arm64 **56/56**；栈输出实测 4 帧完整符号化：`jlos_test_fn_multitask_dump_stack+0xc → jlos_test_run_all+0xcc → jlos_do_initcalls+0x180 → john_sunshine_main+0x94`。寄存器 dump 接口就绪，接入点（异常路径/看门狗）留 Q2/Q5。下一步：Q2 softlockup（每核 hrtimer 自检 + 报警时 dump_stack）。
>
> **Q2③ 流控回归与死锁取证（2026-11-12）** —— ③ 发送侧流控 8 处落地正确（三架构编译绿），但 arm64 稳定回归 **54/56**（ring3_socket 进程未退出 + fork_pressure 级联）；x86-64 TIMEOUT 为 make test 残留 QEMU 抢 CPU 的环境问题（单跑 x86 56/56 正常，`build/run_tests.sh` 清理已加固）。**QEMU monitor 取证（HMP stop + info registers）**：CPU0/CPU1 自旋 `jlos_spin_lock`（spinlock.c:64 ticket 等待）、CPU2/CPU3 在 `jlos_ap_main` idle——**持锁者不在任何核运行 = 持 spinlock 的内核路径被阻塞/丢失**，构成死锁（spinlock 持有期间发生调度/阻塞）。下一步取证：monitor 逐核抓 x0/SP/LR（自旋的锁地址、返回点）+ socket 基址打点（connect/accept 时打印）比对死锁的锁归属；核查 `jlos_semaphore_post` 是否在持锁状态被调（post 内部唤醒/IPI 与持锁交互）。
>
> **Q2③ 流控回滚 + 死锁关闭（2026-11-13）** —— **②③ 已整体回滚**（② 窗口通告+消费后窗口更新 ACK、③ snd_wnd/flow_wait/inflight/入口更新/SYN case/post），`make test` 双架构 **56/56** 基线恢复；Q6 成果（sunshine_star 检测框架、kallsyms、栈回溯、寄存器 dump、vector 2 接入）保留，`sunshine_star_tick` 接入同时摘除（取证已排除其无关性——摘除后回归不变）。**死锁根因定案（未修复，独立待办）**：**持 spinlock 的内核路径在 arm64 多核下可被阻塞/丢失**——QEMU monitor 取证 CPU0/CPU1 自旋 `jlos_spin_lock`、CPU2/CPU3 idle（持锁者不在任何核运行）；③ 的 flow_wait（进程持 retrans_lock 等 state_event）是触发路径，深层机制待 gdb/系统取证。**教训**：引入"阻塞等待"类功能前必须先建立死锁检测能力（Q2 hardlockup）——顺序颠倒导致回归无法快速定位。**待办**：① 死锁根因定位（gdb 系统取证，独立任务）；② GICv3 系统寄存器迁移（arm64 NMI 前置，P3.6）；③ 之后重做 ②③（窗口通告+流控）。P3.5 当前完成至 ① recv EOF；网络主线暂停转 Q5 断言分层等不受阻塞的质量项。
>
> **进度（2026-11-10）**：**Q2 方案 B 路线定案——hardlockup 用 x86 PIT+IOAPIC NMI（Linux 经典 nmi_watchdog 形态），softlockup 暂缓（前置=调度器绑核）** —— 核查推翻此前"PMU+LVTPC NMI"设想：**LVTPC 的 delivery mode 固定 Fixed，不能配 NMI**（Intel SDM），x86 PMU 路线在 JLOS 无 perf 子系统时不可行。定案 **R2**：PIT（18Hz 最低频率，空闲可用）→ IOAPIC redirection entry（GSI2）delivery=NMI + dest mode=logical + dest mask 全核 → 每核 LAPIC LINT1 收周期 NMI（无单点，Linux 2.6 `nmi_watchdog=1` 同款）；NMI handler 内按次数分频（≈180 次≈10s）比较 **per-CPU tick 计数**是否前进 → hardlockup 报警 + `jlos_dump_stack_from(trapframe fp)` + `jlos_arch_dump_regs(frame)`。softlockup 形态（每核 watchdog kthread + tick 检查 touch）前置为**调度器绑核**：JLOS 有负载均衡迁移（`jlos_sched_balance`）但 kthread 无 CPU affinity，线程可能迁移导致检测错位——待 affinity 就绪后补。**NMI 前件已具备**：IDT vector 2 已配（`jlos_handle_exception0x02`，no-error 异常桩）、MSR 接口、LAPIC/IOAPIC MMIO 读写、PIT 空闲。改动清单：通用 `kernel/watchdog.c/h`（per-CPU tick 计数 + NMI 检查/分频/报警 + `jlos_dump_stack_from` 需在 exception_recover 扩展）；`arch/x86/nmi.c/h`（LAPIC LDR/DFR + IOAPIC NMI entry + PIT 周期 + `jlos_arch_nmi_handler`）；接入 `jlos_irq_manager_do_handle` vector 2 分支。验证：正常 56/56 无误报 + **关中断注入 12s 触发 hardlockup 报警**（NMI 独立通道，可真实验证）。
>
> **Q2 命名定案（2026-11-10 用户指示，二次修订）**：检测子系统统一命名 **sunshine_star**（先定 quiet_time，随即改为 sunshine_star；不再使用 watchdog）。代码符号用全称：`kernel/sunshine_star.c/h`、`jlos_sunshine_star_tick()`、`jlos_sunshine_star_nmi_check()`、`JLOS_SUNSHINE_STAR_NMI_DIVIDER`、per-CPU `jlos_cpu_sunshine_star_*`；日志按"日志可缩写"规则 tag 用 `sun`、文案用 `sunshine star on cpu %u, no tick within %u nmis`。硬件术语（NMI/PIT/IOAPIC/LVTPC）与 Linux 历史名 `nmi_watchdog=1` 作为外部参照保留原名，不属本项目命名。未来 softlockup 同族：`JLOS_SUNSHINE_STAR_PERIOD_NS/TIMEOUT_NS`、`jlos_sunshine_star_init_cpu()`、`jlos_sunshine_star_timer_fn()`、`jlos_cpu_sunshine_star_timer/last_ns`。
>
> **Q2 hardlockup 最终形态定案（2026-11-11 用户指示：对齐最终形态、不做中间方案、等前置后再做）** —— 实机验证结论：①NMI 链路（IDT vector 2 → `jlos_arch_nmi_handler` → `jlos_sunshine_star_nmi_check` → 报警 + 被中断现场栈 + 寄存器）**已真实验证通过**（注入 25s 关中断，输出 `sstar on cpu 0` + `john_sunshine_main+0xe5` 栈 + `tsc_read+0x6` PC），该框架保留；②**QEMU 的 `apic_deliver_nmi` 仅按物理 APIC ID 匹配，IOAPIC NMI logical dest（全核）不生效** → PIT+IOAPIC NMI 只能覆盖 BSP；③**该方案属中间形态，按用户指示回滚**（IPI 互 ping 亦不做）。**最终形态**：**x86 = PMU 溢出 + LVTPC delivery=NMI（Linux perf NMI watchdog 同款，每核独立源、无发送者单点）**；**arm64 = GICv3 伪 NMI（ICC_* 系统寄存器 + FIQ + 优先级分组）**。**前置**：x86 需确认虚拟化 PMU 可用性（QEMU/VMware 探针：PERFEVTSEL0+PMC0 计数递增）；arm64 需先完成 GICv3 系统寄存器迁移（P3.6）。**回滚清单**：`arch/x86/nmi.c` 删 `jlos_arch_nmi_init`/PIT/IOAPIC 配置（保留 handler）、`ioapic.c/h` 删 `jlos_ioapic_setup_nmi`+3 宏、`pit.c/h` 删 `jlos_pit_start_periodic`；**保留** `sunshine_star` 检测框架、vector 2 接入、tick 接入（最终形态复用）。前置评估通过后再实现 PMU+LVTPC 或 GICv3 伪 NMI。
>
> **Q2 中间方案清理完成 + PMU 前置探针结果（2026-11-11）** —— ①**清理责任归 AI**：PIT+IOAPIC NMI 是 AI 给出的中间方案，用户无义务回滚；已由 AI 直接清除（`nmi.c` 删 init/PIT/IOAPIC、`ioapic.c/h` 删 setup_nmi+宏、`pit.c/h` 删 start_periodic、并把为 logical NMI 加的 `lapic` LDR/DFR 配置一并删除——该配置还导致 x86 `cond_wait_broadcast` 偶发 kernel page fault，回滚后恢复 56/56 稳定）。仅保留最终形态复用部分（`sunshine_star` 检测框架 + 去重、vector 2 接入、tick 接入、`jlos_arch_nmi_handler`）。三架构编译绿、`make test` 双架构 56/56 稳定。②**PMU 前置探针结果**：QEMU（`-cpu max` TCG）下 `PERFEVTSEL0+PMC0` 计数恒为 0——**QEMU 不模拟 PMU 计数，无法验证**；PMU 可用性必须由 **VMware（硬件虚拟化 + vPMU）** 侧确认（探针代码：`PERFEVTSEL0=0x186` 写 `0x003C|(1<<17)|(1<<22)`、`PMC0=0xC1` 清零 → 忙等 10ms → 读 PMC0，非 0 即可用；AI 已实测还原，未留产品代码）。③**结论**：x86 hardlockup 最终形态（PMU+LVTPC NMI）等待 VMware PMU 前置确认；arm64 等待 GICv3 系统寄存器迁移。**不落地任何过渡 NMI 源**。Q2 其余（softlockup kthread 形态）同样等待调度器绑核前置。

### 1. 已核验的正确性 Bug（逐行核对过源码）

| # | 位置 | 问题 | 影响 |
| --- | --- | --- | --- |
| BUG-1 | kernel/vma.c:186-188 | 中间挖洞拆分 `tail->start=ov_e; tail->end=ov_s`（区间反向），丢失 `[ov_e, 原 end)` | 非法 VMA，mmap 语义错 |
| BUG-2 | arch/arm64/paging.c:475 | `if (!pte \| !(*pte & VALID))` 用按位或（不短路），`pte==NULL` 时 `*pte` 解引用崩溃 | arm64 缺页路径崩溃 |
| BUG-3 | arch/arm64/paging.c:534 | 销毁页表 l1 用 `PHYS_TO_VIRT(l1)`（已是 VA），l2/l3 用 `VIRT_TO_PHYS` —— 二次转换 | 地址错乱 |
| BUG-4 | arch/x86/paging.c:404 | 释放 2MB 大页用 `JLOS_PFA_MAX_ORDER`(=10/4MB)，阶数错配 | refcount 漂移/双释放 |
| BUG-5 | net/tcp.c:339 + net/tcp.h:39-49 | 非 SYN 时 `push(20)` 但结构 24B（含 options），`msg->options=0` 越界写 4 字节到 payload 起始 | TCP 数据包前 4 字节被清零 |

### 2. 高置信 Bug（待逐条复核）

| 位置 | 问题 |
| --- | --- |
| kernel/multitask.c:103-111 vs :78-84 | 老化失效：入队重置 `last_ready_tick`，boost 恒 0，低优先级无保护 |
| kernel/multitask.c:665-679, :920-950 | 僵尸回收缺陷：调度器无条件 free 僵尸（不校验父 wait、不回传 exit code）+ 父在跑时子不入僵尸链 → 泄漏 |
| kernel/syscall.c:916-944 + kernel/paging.c:192-194 | copy_from/to_user 逐字节无异常表，非法用户指针 → 内核 halt（用户可 DoS） |
| net/tcp.c:58-64 | `cond_wait` 可能由接收中断路径调用 → 中断上下文睡眠 |
| drivers/ata.c:57-59, :174-177 | 轮询 BSY 无计数上限，设备异常即死循环 |
| drivers/amd_am79c973.c:259-285 | TX 忙等（50 万次 NOP）且 `current_send_buffer` 无锁，SMP 竞态 |
| kernel/ipc.c:133-145 | pipe refcount 非原子 |
| kernel/multitask.c:1070-1093 | SIGKILL 跨 CPU 直接改目标任务状态，无同步 |
| net/ipv4.c:49,61 / net/tcp.c:244-245 | 用报文 IHL/data_offset 直接 pull，未校验边界 → 畸形包越界 |
| net/ipv4.c:125-130 + net/arp.c:136-144 | ARP 未解析返回广播 MAC 即丢包 → TCP 首 SYN 发不出 |
| fs/vfs.c:498-514 | inode 缓存失效：每次 lookup 新建 inode（不查哈希）→ 泄漏 |
| fs/page_cache.c:329 | `sync_all` 无任何调用者，仅 LRU 淘汰回写 → 掉电丢数据 |
| kernel/paging.c:146-148 | COW 后仅刷 src TLB，未对 dst 所在其他 CPU shootdown |

### 3. 四大代际缺口（对齐生产级内核）

| # | 缺口 | 影响 |
| --- | --- | --- |
| G1 | 无底半部（softirq/tasklet/workqueue/内核线程），网络整栈跑硬中断（drivers/amd_am79c973.c:240、net/etherframe.c:53） | 关中断不可控、延迟/吞吐瓶颈 |
| G2 | 无页回收（reclaim/shrinker/OOM/watermark/swap） | 内存耗尽即杀进程或 halt |
| G3 | 页缓存无后台回写（无 flusher 线程/周期 sync） | 掉电丢数据 |
| G4 | 块层无 request queue/合并/电梯/异步（ATA 全 PIO 逐扇区轮询 hal/block.c:55-80） | I/O 阻塞、无批量/并发 |

### 4. 跨架构不一致（正确性，非优化）

| 项 | x86 | arm64 | 状态 |
| --- | --- | --- | --- |
| paging active context | per-CPU 数组 | per-CPU 数组 | ✅ 已统一 |
| FPU owner | per-CPU 数组 | per-CPU | ✅ 已统一 |
| NX/SMEP/SMAP/PCID | NX + SMEP + SMAP + PCID 已启用 | PXN/UXN/PAN + ASID | ✅ 已统一 |

### 5. 工程化缺口（稳定性基础设施）

| 缺口 | 现状 |
| --- | --- |
| 告警门 | ✅ 已加 `-Werror` |
| 头文件依赖跟踪 | 决定不做（`make clean` 兜底） |
| 崩溃诊断 | 仅 `for(;;) halt()`；归 P3.4-Q6（kallsyms + 栈回溯 + 寄存器 dump，记录 + 恢复） |
| 测试集成 | 无 `make test`；归 P3.4-Q1（三架构回归自动化，解析 summary + 退出码 + 日志归档） |
| CI / sanitizer / kallsyms / 静态分析 / Kconfig | kallsyms 随 Q6、静态分析 Q4 起步；CI/sanitizer/Kconfig 长期 |

### 6. 分阶段实施路线

| 阶段 | 内容 | 验收 |
| --- | --- | --- |
| P0 修 bug | ✅ 完成（2026-10-27）：第 1 节 5 条 + 第 2 节高置信项 | x86/arm64 均 54/54 |
| P1 工程化地基 | `-Werror` 已加；`-MMD` 决定不做；断言分层/`make test`/kallsyms 并入 P3.4 | 回归仍人工判定 |
| P2 跨架构一致性 + 安全 | ✅ 完成（2026-10-28）：arm64 active ctx / x86 FPU per-CPU、NX/SMEP/SMAP、COW 跨核 shootdown、signal uaccess、**异常表 uaccess**、**PCID** | x86-64/x86-32/arm64 均 54/54 |
| P3 底半部 + 网络 | ✅ 主体完成（2026-11-08）：softirq/内核线程/workqueue/NAPI + **backlog 异步化启用** + socket syscall + TCP #6a/#6b（重传/乒乓） | 双架构 55/55，backlog 多核实测通过 |
| P3.4 质量与可靠性地基（与 P3.5 并行，最高优先） | ✅ Q1 `make test` 三架构回归；**重排后顺序**：①Q0 时间子系统欠账（每核独立 tick/时钟源，消除 BSP 单点）；②Q6 前置（kallsyms + 栈回溯 + 寄存器 dump）；③Q2 softlockup（每核 hrtimer 自检 + dump_stack）；④Q2b hardlockup（x86 APIC NMI / arm64 GICv3 伪 NMI，先核查支持）；⑤Q5 断言分层（WARN=记录继续 / BUG=记录+恢复）；⑥Q3 `BUILD_BUG_ON` + 首批契约；⑦Q4 `make check` 规范检查；⑧Q7 内存完整性观测（slab canary/redzone + 分配统计） | 一键回归 + 卡死可定位到函数与栈 + 契约编译期拦截 + 规范检查零违规 |
| P3.5 网络收尾 | ✅ ①recv EOF（2026-11-09 双架构 55/55）；②真实窗口通告（rwnd）、③发送侧流控（inflight/snd_wnd 阻塞等 ACK，复用 state_event）、④echo 96KB 大流量实测、⑤DHCP 重复 OFFER 去重、⑥`:523` 序号行为复查、⑦socket fd 引用计数（fork/close 竞态） | 96KB 回环双向 + EOF/流控用例 |
| P3.6 架构收敛 | per-CPU 区管理下沉 `kernel/percpu.c`（双架构实现去重，arch 只留 GSbase/枚举/AP 启动）、cpuhp 形态 per-CPU 子系统 startup 回调（替代 ap_main 手工链）、**AP hotplug（原长期项上提，依赖 cpuhp）** | 架构代码去重检查 + 三架构 55/55 + hotplug 用例 |
| P4 内存完整性 | 页回收/watermark/OOM + 回写线程（前置：底半部/workqueue 已就绪）+ 块层 request queue | 内存压力/掉电一致性用例 |
| P5 存储与文件系统完善 | hal/block.c 反依赖清理、VFS 完善（inode/dentry 淘汰、page cache 回写）、FAT32 fsync/目录一致性 | 分层合规检查 + 掉电一致性用例 |
| P6 可靠性清扫（穿插进行） | SIGKILL 跨核投递、ARP 非阻塞丢包（SYN 前触发）、eth TX 完成语义/并发、网络异常路径健壮性、剩余生产级差距逐条核验 | 对应用例通过 + 日志零异常 |
| P7 长期 | AIOS 机器人子系统（依赖 Q5/Q6 恢复语义）、GUI/显示、jlcy 独立仓库与用户态生态、新架构/驱动、性能基准、安全隔离 | 分项验收 |

> **断言语义（对齐 AIOS 无崩溃约束）**：断言采用 debug/release 分层编译；动作固定为**记录 + 恢复/告警**，**绝不 halt/panic**。外部输入用错误码，内部不变量用"记录 + 恢复"。详见「升级方向」栏。

***

***


## 2026-10-26（v4.4）ARM64/AArch64 架构移植（SMP + A/B 优化）

### 背景

多架构目标（P2）落地：在已有 x86-64 HAL 分层基座上移植 AArch64，凑齐 x86-64 + ARM64 两套架构；无真机，用 QEMU `qemu-system-aarch64 -M virt,gic-version=3 -cpu max` 验证。

### 阶段 1：启动链与基础子系统（单核 54/54）

- **启动链**：`boot.S`（EL2→EL1 + 早期页表 + PL011）、FDT 解析 + boot-info 接缝、`arch/arm64/paging.c` 真实分页实现。
- **中断/异常**：GICv3 + 向量表；页错误 ESR→通用错误码翻译（EC/DFSC/WnR）。
- **信号**：`arch/arm64/signal.c` 实现 sigreturn 跳板 + 用户上下文保存/恢复。
- **syscall / 惰性 FPU**：`CPACR_EL1.FPEN` 只 trap EL0 + `ext_state` 扩到 528B（FPSIMD）+ `EC 0x7` 接 `ext_trap_body`；jlcy 恢复用户态 FP。
- **网络**：引入通用 NIC 抽象（`hal/net.h`：`jlos_hal_net_dev_t` + ops + primary_dev，回调走原始 buffer，解耦网络栈与驱动），改造 amd/etherframe/network；新增 arm64 `virtio-net`（mmio + 双 virtqueue，TX 异步 + RX IRQ）。
- 结果：单核 54/54，udp/http 真实跑通。

### 阶段 2：SMP（对应 x86 8 步）

- **Phase A**：per-CPU 基础设施（`.data..percpu` 段 + `jlos_smp_per_cpu_offset` + `current/prev task` per-CPU 化）。
- **Phase B**：AP 启动（FDT `/psci`(HVC/SMC) + `psci_cpu_on` + `boot.S` 次核入口 + GIC per-CPU redistributor/CPUIF + AP timer + `jlos_ap_main`）。
- **Phase C**：IPI/TLB（GIC SGI 发送 `icc_sgi1r` + redistributor SGI 使能 + `set_need_resched_on` reschedule SGI + `tlb_shootdown` 广播/等待）。
- **Phase D**：多核稳定性打磨 → `-smp 4` 54/54。

### 阶段 3：A/B 优化

- **A（稳健性）**：惰性 FPU owner 改 per-CPU；PAN/uaccess（HAL `jlos_hal_uaccess_begin/end`，arm64 `msr pan`，x86 空）。
- **B（性能）**：启用 ASID（切换免全量 flush）；arm64 `memcpy/memset` 汇编；内核直接映射区 2MB 大页；reschedule IPI 仅 0→1 发送。

### 关键踩坑（过程，逐条根因/结论见 update_plan.md Phase 10.1 / 10.2）

1. `.data..percpu` 输出段被 linker `.data : { *(.data .data.*) }` 的 `.data.*` 通配符吞掉 → per-CPU 段为空 → `kalloc(0)` 失败 → AP `per_cpu_offset` 恒 0（**多核总根因**）。
2. `arch/arm64/paging.c` 内核页表初始化执行 `__pgtable_start[0]=0`，清掉 boot 期 identity 表 → AP 低地址取指 `Prefetch Abort`。
3. `alloc_percpu_areas` 用 `memcpy` 拷贝 BSP 运行时状态给 AP → 破坏 BSP 栈（318101 次 Data Abort）。
4. AP 启动栈与 idle 内核栈共用槽 → idle 预置帧覆盖 `ap_main` 活跃栈。
5. `jlos_irq_context_init` 翻译 ESR 时 WnR 只判 `EC 0x24(LEL)` 漏 `0x25(CEL)` → 内核写 COW 页被误杀。
6. `memcpy/memset` 汇编用 `subs+b.hs` 循环边界错 → 非 16 倍数越界写 → external abort。
7. 改 `hal/paging.h` 结构体布局后未 clean 重建（Makefile 无头文件依赖跟踪）→ 旧 `.o` 用旧布局随机崩溃。

### 验证

```
单核：54 passed / 0 failed
-smp 4：54 passed / 0 failed（连续多次）
arm64 编译：0 警告；x86-64/32：0 警告 0 错误
```

***

## 2026-10-05（v3.7）net 子系统 sk_buff 统一网络缓冲区（Phase 8.9，阶段 1-4）

### 背景

net 子系统各层用 `uint8_t *data + size` 裸指针传递，一次 UDP 发送经 4 层每层 `kalloc + memcpy` 拼头（3 次分配 + 3 次拷贝），无法零拷贝。统一为 Linux 经典 sk_buff 缓冲区。

### 阶段 1：sk_buff 结构 + 操作函数

- **`net/skbuff.h/c`**：`jlos_net_sk_buff_t`（四指针 head/data/tail/end + 元数据 src/dst ip/port/protocol + list + refcount）+ 操作函数 alloc/free/get/reserve/push/pull/put。
- **数据分档分配**：≤2048B 走 `jlos_kalloc`（slab），>2048B 走 `jlos_page_frame_alloc_n`（页对齐）。描述符用专用 slab cache `skbuff_head_cache`。
- **引用计数**：`refcount` + `skb_get`（inc）+ `skb_free`（dec + 释放）。

### 阶段 2：发送路径改造

- **ether/ipv4 send**：接口改 skb，`skb_push` 填头部，ether 层 `nic_send + skb_free`。
- **udp/tcp/icmp/arp send**：内部 `alloc_skb` + `skb_reserve` 预留头部 + `skb_put` 写载荷 + `skb_push` 填头部。
- **TCP 校验和**：栈上 pseudo header + `csum_partial` 分段累加，零临时 kalloc。

### 阶段 3：接收路径改造

- **NIC 收帧**：`alloc_skb + memcpy` 封装 skb → `on_raw_data_received(skb)`。
- **各层 on_received**：改 skb + `skb_pull` 跳过头部 + 填 skb 元数据。
- **send_back**：ICMP echo/ARP request in-place 修改 skb->data + return true，ether 层 `skb_push` 回头部 + `nic_send + skb_free`。

### csum_partial + csum_fold 重构

- 替换 `check_sum`：`csum_partial(data, len, init_csum)` 分段累加 + `csum_fold(csum)` 折叠取反。
- IP/ICMP/TCP 校验和调用点全部改用新接口（含接收路径 IP/ICMP 校验）。

### skb_push bug 修复

- **根因**：`skb_push` 错误地 `tail -= len`，导致 `skb_len = tail - data` 不随 push 增加。NIC 发送的包缺少所有协议头，server 收到无效包不响应。
- **修复**：删除 `tail -= len`，push 只动 data 不动 tail。

### TCP 崩溃修复

- **现象**：外部 `curl -v http://192.168.159.133:1234` 触发 SYN-ACK 发送时 triple fault。
- **根因**：`arch/x86/lib/memcpy.s` 汇编版缺少 size=0 早期返回。size=0 时直接进入 byte loop，`movb (%esi), %al` 解引用 src=nullptr → 页错误 → triple fault；`decl %edx` 让 0 下溢成 0xFFFFFFFF，循环 4G 次越界写。汇编版覆盖 weak C 版本，C 版本的 size=0 检查不生效。
- **修复**：memcpy.s + memset.s 入口加 `testl %edx, %edx; jz .Lret`。同时补上 `tcp_provider_send` 漏掉的 `ip_handler_send` 调用。

### 阶段 5 推迟

队列（接收 backlog + 发送队列）+ clone 在当前架构无消费者：JLOS 无 softirq/bh 子系统（NIC 硬中断里直接走完整协议栈）、无 packet socket/bridge、NIC 同步发送。引用计数已随阶段 1 落地。阶段 5 推迟至 softirq/packet socket 需求出现时。

### 验证

vmplayer 全绿：DHCP DISC → OFFER → REQ → ACK 绑定 192.168.159.133；ARP/ICMP/UDP 正常；TCP 三次握手 + HTTP GET/响应 + 四次挥手完整通过；所有内核测试（memory/timek/hrtimer/multitask/pfa/paging/ata/rbtree）全绿。

***

## 2026-10-05（v3.6）FS 缓存统一 page cache（Phase 8.8）

### 背景

FAT32 每次读 FAT 扇区走裸 IO，无缓存，重大性能短板。旧实现用 buffer cache（按物理 sector）缓存元数据，文件数据无缓存。

### 阶段 1-3：page cache 基础设施 + 按扇区元数据 I/O

- **page_cache 重写**：`fs/page_cache.h/c`，`jlos_fs_address_space_t`（host + bdev + page_tree 红黑树 + lock + readpage/writepage 回调）+ `jlos_fs_buffer_head_t`（blocknr + state）+ generic helper `jlos_fs_block_read/write_full_page`（逐 sector 调 get_block + 读盘 + bh 管理）。
- **PFA 复用**：page cache 复用 PFA 的 `jlos_page_t`（struct page），不另建描述符。`jlos_page_t` 扩展 type 枚举 FILE_PAGE + union file 分支（lru/node/page_state/bufs）。
- **vfs 集成**：inode 加 `address_space`，super_block 加 `block_mapping`。FAT32 按扇区元数据 I/O（FAT/FSINFO/dire2ent）走 `sb->block_mapping`。
- **删 buffer_cache**：`fs/buffer_cache.c/h` 删除，全量切 page cache。

### 阶段 4.2：per-inode page cache（文件数据走 inode->address_space）

- **fat32_get_block**：文件内逻辑 sector → 物理 sector（遍历 FAT 链），iblock 转 uint32_t 避免 libgcc。
- **fat32_readpage/writepage**：调 generic helper，设为 inode->address_space 回调。
- **read_inner/write_inner 重构**：逐 page 操作（消除 cluster_buf 中转，一次 memcpy）。
- **dir_scan/find_free_slots 重写**：逐 page 遍历目录，hit 用 dirent_offset（文件内字节偏移）。

### 双 page cache bug 修复

- **根因**：`dirent_read/write` 走 `sb->block_mapping`（元数据缓存），`dir_scan` 走 `dir->address_space`（文件数据缓存）。create 写前者但 lookup 读后者的旧缓存，找不到新 dirent。
- **修复**：dirent 读写统一走 `dir->address_space` + dirent_offset（经典 Linux aop：目录是文件，dirent 走目录 inode 的 page cache）。
- `fi->dir_sector/dir_index` → `fi->dir_offset` + `fi->parent`（父目录 inode 引用，destroy_inode 时 put）。
- `dirent_to_inode` 接收 dir + dirent_offset，设 fi->parent/dir_offset；`sync_inode` 用它们回写。
- `find_free_slots` 返回 dirent_offset；create/unlink 用 dirent_offset。
- 删 `fat32_dirent_locate` + `fat32_dirent_advance`（dirent 用 offset 定位，不需要物理位置）。
- `sb->block_mapping` 只缓存真正元数据（FAT 表/FSINFO/boot sector），不缓存 dirent。

### 验证

vmplayer 全绿：file_test ALL PASSED（create + write/read + lseek + unlink + mmap），multitask 8 项 + memory/timek/hrtimer/signal/mmap/paging/ata/rbtree 全通过，网络栈 DHCP/ARP/ICMP 正常。

***

## 2026-09-29（v3.5）hrtimer 高精度定时器 + nanosleep + 测试体系改造

### hrtimer 批次 1：PIT oneshot + clock_event oneshot 接口

- **PIT oneshot 模式**：`arch/x86/pit.c` 加 `pit_set_state_oneshot`（mode 0）+ `pit_set_next_event`（ns→PIT count + clamp 0xFFFF，PIT 16 位最大间隔 ≈ 55ms）+ features 加 ONESHOT。
- **clock_event oneshot 接口**：`hal/clock_event.h/c` 加 `start_oneshot`/`set_next` 接口。

### hrtimer 批次 2：核心结构 + API

- **新建 `kernel/hrtimer.h`/`kernel/hrtimer.c`**：`jlos_hrtimer_t`（node + function + expires + period + base）+ `jlos_hrtimer_base_t`（红黑树 root + current_time_ns）+ API（init/start/cancel/forward）。hrtimer 节点嵌入 `jlos_rbtree_node_t`，按 expires 排序。

### hrtimer 批次 3：中断集成 + 周期性 tick hrtimer

- **hrtimer interrupt**：全局 `s_base` + `jlos_hrtimer_interrupt`（遍历到期 hrtimer → 回调 → forward 周期性 → 重编程 next_event）。
- **s_base 初始化修复**：BSS 零初始化但 `jlos_rbtree_init` 未调用 → root=nullptr → triple fault。加 SUBSYS 级 initcall `hrtimer_base_setup`。
- **tick hrtimer**：`kernel/timek.c` tick hrtimer 实例 + 回调 + `jlos_tick_init` POST 级 initcall。
- **调度记账分离**：`multitask.c` 加 `tick_and_schedule`；`interrupts.c` IRQ0 精简为 `hrtimer_interrupt()` + `tick_and_schedule()`，消除 arch 层耦合。

### hrtimer 批次 4：nanosleep syscall

- **sleeper 结构**：`jlos_hrtimer_sleeper_t`（hrtimer + task 指针），栈上构造（对应 Linux `hrtimer_sleeper`）。
- **统一唤醒原语**：`jlos_task_wakeup`（对应 `wake_up_process`）；`nanosleep_wakeup` 用 `container_of` 反查 sleeper。
- **syscall_nanosleep**：`JLOS_SYSCALL_NANOSLEEP = 29`；用 REL + monotonic（免疫 NTP 校准）。信号中断留后续。

### 测试体系改造

- **initcall TEST 级别**：`JLOS_INITCALL_TEST = 5`；linker.ld 加 `.initcall5` section；initcall.c 加遍历。测试用 initcall 自注册，`KERNEL_CONFIG_ENABLE_TESTS` 宏控制。
- **测试文件迁移**：`tools/tests/` → 各子系统 `tests/`（kernel/tests/、dsa/tests/、drivers/tests/、net/tests/）。
- **tag 规范化**：`"test"` → `t_` + 子系统名（`t_mm`/`t_sched`/`t_paging`/`t_pfa`/`t_rbtree`/`t_ata`/`t_http`/`t_udp`）。
- **签名改无参**：`memory_manager_test`/`multitask_test` 去参数，统一 `void(void)`。
- **config.h 迁移**：`tools/config.h` → `include/config.h`，`tools/` 目录删除。

### 验证

`make clean && make` 编译通过。

***

## 2026-09-28（v3.4）Console 历史回看 + 串口开关

### F15：串口输出宏开关

- **`JLOS_SERIAL_ECHO` 宏**：`tools/config.h` 新增，`1`=同时输出串口+framebuffer，`0`=仅 framebuffer。
- **console.c 包裹**：`console_putc_locked` 中 3 处 `jlos_hal_serial_default_putc` 调用用 `#if JLOS_SERIAL_ECHO` 包裹（\n/\b/普通字符）。
- **\b 串口不输出**：退格是 framebuffer console 的交互操作，串口日志是 append-only 流，\b 在日志里无意义。删除 \b 分支的串口输出，消除串口日志中多余的 "BS" 字样。

### F14：日志环形缓冲 + Shift+PgUp/PgDn 历史回看

- **环形历史缓冲**：`kernel/console.c` 新增 `s_history[512][256]` 行级环形缓冲（`console_cell_t` = 字符+属性），`history_write_cell`/`history_newline` 在 `console_putc_locked` 中同步写入。`s_history_write_idx`/`s_history_line_count`/`s_view_scoll` 管理缓冲区与回看偏移。
- **列上限宏**：`JLOS_CONSOLE_MAX_COLS 256`（`console.h`），history 第二维用它而非 `JLOS_CONSOLE_DEFAULT_COLS=80`。framebuffer 实际 128 列（1024/8），原 80 列导致越界。`jlos_console_init`/`reinit` 加 `s_cols > MAX_COLS` clamp。
- **history_newline 清整行**：清 `JLOS_CONSOLE_MAX_COLS` 列而非 `s_cols`，VGA 阶段（80列）写入的行切到 framebuffer（128列）后也能正确 render。
- **键盘功能键接口**：`drivers/keyboard.h` 加 `jlos_special_key_t` 枚举（PGUP/PGDN）+ `on_special_key` 回调。`drivers/keyboard.c` 处理 scan code 0x49/0x51（Set 1 PgUp/PgDn make code）。
- **input.c 连接滚动**：`console_keyboard_special_key` 调 `jlos_console_scroll_view(±rows)`，一次滚一屏。`jlos_console_get_rows()` 获取行数（s_rows 是 console.c static）。
- **render_view**：从 history 渲染指定偏移的 s_rows 行到 framebuffer。`eff_count = line_count + 1`（当前行 write_idx 总是光标所在行，必须包含），`base_idx` 用环形索引计算。
- **scroll_view/reset_view**：`s_view_scoll` clamp 到 `[0, eff_count - s_rows]`。`jlos_console_putc`/`puts` 入口检测 `s_view_scoll > 0` 自动回实时视图。
- **render 当前空行修复**：`\n` 后当前行是空行（write_idx），`line_count` 包含它但 `latest = line_count - 1` 漏了它，render 把最后一行日志放到光标行导致重叠。修复：`eff_count = line_count + 1` 总是成立，当前空行正确占据最后一行。

### 验证

framebuffer 1024×768（128×48），日志输出后 Shift+PgUp 回看历史、Shift+PgDn 回实时，光标位置正确不覆盖日志。

***

## 2026-09-28（v3.3）网络栈 DHCP/DNS 完善

### 批次 1：IPv4 广播支持

- **广播宏**：`net/etherframe.h` 加 `JLOS_ETHER_BROADCAST_MAC`，`net/ipv4.h` 加 `JLOS_IPV4_BROADCAST`。
- **IPv4 接收**：`net/ipv4.c` 接收端增加 `dst_ip == JLOS_IPV4_BROADCAST` 判断，广播包不再被丢弃。
- **IPv4 发送**：`net/ipv4.c` 发送端广播地址用广播 MAC 直接发送，单播走 ARP 解析。

### 批次 2：网络配置结构 + 去硬编码

- **`jlos_network_config_t`**：`net/network.h` 定义 ip/gateway/subnet_mask/dns_server 四字段，`network_stack_t` 加 config 字段。
- **去硬编码**：`network_init` 不再内置任何 IP，config 初始 memset 0（未配置态），IP 由 DHCP 或用户空间设置。
- **`jlos_network_apply_config`**：将 config 写入网卡驱动 logical_address + IPv4 gateway/subnet。
- **删冗余自检**：`network_init` 从 238 行精简到 66 行，删除所有字段级自检（检查 init 函数是否正确设置 backend/handler/hash 等字段），保留 kalloc 失败和 eth0 nullptr 检查。修复 `gateway_ip_be`/`subnet_be` 未定义引用编译错误。

### 批次 3：DHCP 状态机

- **新建 `net/dhcp.h`/`net/dhcp.c`**：`jlos_dhcp_header_t`（240 字节 BOOTP 固定部分）+ options 常量 + 状态机（INIT→SELECTING→REQUESTING→BOUND）。
- **DISCOVER/REQUEST 构造**：填充 BOOTP 头 + options（msg_type/requested_ip/server_id）+ PAD 填充到 300 字节。
- **OFFER/ACK 解析**：中断回调 `jlos_dhcp_on_message` 检查 op/xid/magic_cookie，解析 options 提取 server_id/yiaddr/subnet_mask/gateway/dns_server。
- **xid 生成**：discover 时用 `jlos_timek_get_monotonic_ns()` 低 32 位。init 在 DEVICE 级，timek 未初始化，xid=0 占位；discover 在 POST 级，timek 已初始化。
- **UDP 广播接收改进**：`net/udp.c` `udp_match_socket` 广播包跳过 IP 精确匹配；`on_internet_protocol_received` 广播包额外用 {0, port} 查找，匹配 IP=0.0.0.0 的 DHCP socket。
- **验证**：DISCOVER 发送 342 字节（14+20+8+300），xid=0x87b413 非零，编译通过。

### 批次 4：DHCP 触发 + DNS

- **DHCP 触发**：`net/network.c` 注册 POST 级 initcall `network_dhcp_start`。DISCOVER 发送不需要中断（广播直发），OFFER 到达时 sti 已执行（微秒 << 毫秒网络延迟），时序安全。
- **新建 `net/dns.h`/`net/dns.c`**：DNS 查询构造（域名编码 + header + Question）+ 响应解析（跳过 Question + 遍历 Answer 找 TYPE=A）+ 同步 `jlos_dns_resolve`（connect 临时 socket → 发查询 → 忙等响应 → disconnect）。
- **DNS 服务器地址**：从 DHCP option 6 获取（`config.dns_server`），不硬编码。
- **超时**：用 `jlos_timek_get_monotonic_ns()` + `JLOS_DNS_TIMEOUT_NS`（2 秒），与 DHCP 一致。
- **边界检查**：DNS 响应解析全程 `p + N > end` 检查，防越界。

### 网卡驱动 DMA 地址修复

DHCP 调试过程中发现网卡驱动两个历史 bug，导致 RXON=0（接收器未启动）和 MAC 地址截断：

- **DMA 地址未转换**：`drivers/amd_am79c973.c` 传给网卡的 DMA 地址（init_block、描述符环、buffer）是虚拟地址（0xC0000000+），但网卡 DMA 需物理地址。5 处加 `VIRT_TO_PHYS()` 转换。修复后 `RXON=1 TXON=1`。
- **CPU 访问未转回**：描述符 address 字段改为物理地址后，send/recv 函数里 CPU 访问需 `PHYS_TO_VIRT()` 转回虚拟地址。2 处修复。首次修复后虚拟机崩溃（CPU 访问物理地址 0x760008 触发页错误），加 `PHYS_TO_VIRT` 后正常。
- **MAC 地址截断**：`net/network.c` 用 `uint32_t` 接收 `jlos_ether_frame_provider_get_mac_address` 的 `uint64_t` 返回值，截断高 16 位（MAC 后 2 字节变 0）。DHCP DISCOVER 的 chaddr 错误，服务器不响应。改为 `uint64_t` 后 OFFER 正常到达。
- **IP 格式宏字节序**：`JLOS_IPV4_FMT` 宏字节顺序反了。网络字节序 uint32 在小端机器上最低字节是第一个八位组，宏应从 `ip & 0xFF` 开始而非 `(ip >> 24) & 0xFF`。

### 验证结果

VMware Player NAT 模式，DHCP 全流程验证通过：

```
BOUND: ip = 192.168.159.133, mask = 255.255.255.0, gw = 192.168.159.2, dns = 192.168.159.2
```

- `ping 192.168.159.133` — 7/7 packets received, 0% loss
- `curl http://192.168.159.133:1234` — HTTP/1.1 200 OK（内核 HTTP 服务器响应）
- `echo "johnbeauty" | nc -u 192.168.159.133 5678` — UDP 回显正常

***

## 2026-09-27（v3.2）时间子系统升级

### 阶段 1：clocksource/clock_event_device 分离 + TSC + timekeeping

- **clocksource 抽象**：新建 `hal/clocksource.h/c`，结构体含 name/rating/read/mult/shift/mask/list，提供注册/选优/cycles_to_ns 接口。clocksource 按 rating 选优，TSC（rating=300）优先于 PIT（rating=100）。

- **clock_event_device 抽象**：新建 `hal/clock_event.h/c`，从 hal/timer.h 迁移 `JLOS_HAL_TIME_FREQ_HZ` 宏。`arch/x86/pit.c` 从 `jlos_timer_device_t` 改为 `jlos_clock_event_device_t`。

- **TSC clocksource**：新建 `arch/x86/tsc.c`，用 PIT Channel 2 轮询法（Linux 2.6 经典方法）校准 TSC 频率。校准结果 2497 MHz，正确。SUBSYS 级 initcall 注册。

- **timekeeping**：新建 `kernel/timek.h/c`，提供 monotonic ns + realtime ns + tick 计数器。`s_timek_inited` 标志保护，因为 on_tick 可能在 clocksource 选优之前被调用。`jlos_timek_init()` 开头加 `if (s_timek_inited) return;` 防止重复初始化覆盖 RTC 设置的 realtime_base_ns。

- **64 位除法**：GCC 在 32 位平台上对 `uint64_t / uint32_t` 生成 `__udivdi3` 调用。JLOS 不链接 libgcc，采用 weak/strong 模式：`common/lib/udivdi3.c` 通用 C 移位-减法实现（weak），`arch/x86/udivdi3.c` 用 `divl` 指令优化（strong）。修复 `__udivmoddi4` 中 `*remainder == dividend` typo（应为赋值）。

- **hal/timer 废弃删除**：tick 计数器迁移到 `kernel/timek.c`，HAL 层不再维护任何计数器。6 个文件 include 和调用点从 `jlos_hal_timer_get_ticks/on_tick/reset_ticks` 改为 `jlos_timek_get_ticks/on_tick/reset_ticks`。`hal/diag.c` 中保留 extern 声明方式。

- **gettimeofday/clock_gettime syscall**：新增 syscall 编号 25/26，调用 `jlos_timek_get_realtime_ns`/`jlos_timek_get_monotonic_ns`。

### 阶段 2：RTC + wall-clock 时间

- **RTC 读取**：新建 `hal/rtc.h` + `arch/x86/rtc.c`，从 CMOS 端口 0x70/0x71 读 BCD 编码时间，等待 UIP=0 后读取。年份假设 year<70→20xx，year>=70→19xx。Unix 时间戳转换。

- **RTC initcall**：LATE 级执行，通过 `jlos_timek_set_realtime()` 设置 realtime_base_ns。读取结果 1790550207 秒 ≈ 2026-09-27 23:03:27，正确。

### 阶段 3：日志时间戳宏切换

- **`JLOS_KERNEL_LOG_REALTIME` 宏**：`tools/config.h` 新增，0=tick 相对时间（`[0.010000]`），1=wall-clock 真实时间（`[2026-09-27 14:30:25]`）。

- **printk_print_prefix 修改**：`kernel/printk.c` 中 `#if JLOS_KERNEL_LOG_REALTIME` 走 `printk_put_realtime()`，`#elif JLOS_KERNEL_LOG_PRINT_TIME` 走 tick 格式。`printk_put_us_padded` 编译条件改为 `PRINT_TIME || REALTIME`。

- **printk_put_realtime 实现**：从 `jlos_timek_get_realtime_ns()` 获取 ns，`ns / 1000000000` → Unix 秒（调用 `__udivdi3`），`unix_sec % 86400` → 时分秒，`unix_sec / 86400` → 天数，逐年减去每年天数得到年份，逐月减去 `days_before_month` 累计值得到月份和日。输出 `[YYYY-MM-DD HH:MM:SS]`。

- **早期日志显示 `[1970-01-01 00:00:00]`**：RTC initcall（LATE 级）前 realtime_base_ns=0，显示 Unix epoch，预期行为。RTC 执行后切换到真实时间。

### 阶段 4a：HAL cpu_relax 抽象 + 修复 arp.c 违规

- **HAL cpu_relax 抽象**：`hal/hal_arch.h` 添加 `void jlos_hal_cpu_relax(void);` 声明，`arch/x86/hal_arch.c` 实现为 `__asm__ __volatile__("pause" ::: "memory");`。各架构实现：x86=`pause`，ARM=`yield`，RISC-V=编译屏障。

- **arp.c 修复**：`net/arp.c:139` 裸 `__asm__ __volatile__("pause" ::: "memory")` 改为 `jlos_hal_cpu_relax()`。`net/arp.c` 添加 `#include <hal/hal_arch.h>`。`arch/x86/spinlock.c:38` 保留裸 `pause`（架构层自身用汇编原语无层次问题）。

- **multitask_te 双时间戳修复**：`printk` 的 `at_line_start` 是局部变量，每次调用都重新输出前缀。`multitask_test.c` 中 6 个 subcase 先 `printk_info("... -> ")` 再 `printk_info("PASS\n")` 产生双时间戳。修复：合并为单次 `printk` 调用。

### 阶段 4 重新设计：NTP 同步改为用户空间路线

- **原方案（否决）**：在内核中实现 SNTP（`net/sntp.c`），编译时宏开关，硬编码 NTP 服务器 IP，`pause` 指令直接写在网络层。

- **否决理由**：① NTP 同步是用户空间守护进程的职责（ntpd/chronyd），内核只提供 syscall；② 编译时宏开关是小内核做法，生产级内核用运行时配置或用户空间服务控制；③ 硬编码 NTP 服务器不符合生产级要求，应从配置文件读取；④ `net/sntp.c` 中裸 `pause` 违反层次分离；⑤ SNTP 不是独立子系统，不应添加 `"sntp"` 日志标志。

- **重新设计**：4b `settimeofday`/`clock_settime` syscall → 4c 网络 socket syscall（大工程）→ 4d 用户空间 NTP 客户端。4c 是关键路径——用户空间目前 0 个网络 syscall，需向用户空间暴露内核 UDP/TCP 栈。

- **验证**：全测试 ALL PASSED，ARP 解析正常，framebuffer 显示正常，日志真实时间戳正确。

***

## 历史版本（v2.3 及以前，保留参考）

### 已完成里程碑（历史）

| 模块       | 完成项                                                                                               | 验证                                      |
| ---------- | ---------------------------------------------------------------------------------------------------- | ----------------------------------------- |
| 虚拟内存   | 3:1 高半核分页 + 内核/用户地址空间隔离 + 页表深拷贝                                                  | 动态映射，ring3 用户进程正常运行          |
| 内存管理   | 动态物理内存探测（GRUB mmap） + 页帧分配器 + 低内存堆(0x50000) + 主堆(动态 4\~64MB) + 16字节最小分配 | 支持不同物理内存大小，MMIO 保留区自动标记 |
| 系统调用   | exit/fork/read/write/get\_errno/get\_pid/yield/sleep/wait\_pid/brk/pipe/fd\_close                    | per-thread errno + wait\_pid 退出码       |
| 多任务调度 | MLFQ 四级反馈队列 + 老化升级 + 抢占/协作可切换                                                       | 时间片轮转正常，交互型优先                |
| 同步原语   | 信号量 + 互斥锁(可重入+所有权传递) + 条件变量                                                        | spinlock 关中断保护                       |
| IPC        | 管道(堆分配环形缓冲+引用计数) + 消息队列(柔性数组)                                                   | FIFO 顺序，close/destroy 分离             |
| 用户进程   | ring3 用户态进程 + 用户栈(64KB多页)映射 + TSS 特权级切换 + fork 用户栈复制                           | Hello from ring3 + Wake up 验证通过       |

### 已解决问题（历史）

| 编号 | 问题                              | 解决版本 | 修复方式                                                   |
| ---- | --------------------------------- | -------- | ---------------------------------------------------------- |
| S1   | syscall\_write printf 格式化漏洞  | v2.2     | 改为 `printk("%s", buf)`，格式化符不再被解释               |
| S3   | fd < 3 魔法数字判断               | v2.2     | 改为 `fd_entry->type == JLOS_TASK_FD_CONSOLE` 显式类型判断 |
| S4   | jlos\_task\_fd\_close pipe 未实现 | v2.2     | 补充引用计数递减 + destroy 完整逻辑                        |
| M1   | 用户栈固定单页（4KB）             | v2.2     | 扩展为 64KB（`JLOS_TASK_USER_STACK_SIZE = 0x10000`）       |
| M2   | fork 用户栈未复制                 | v2.2     | 子进程分配新物理帧 + memcpy 用户栈内容                     |
| —    | 栈切换导致 multiboot 参数丢失     | v2.2     | .boot 段全局变量保存参数，不受切栈和 BSS 清零影响          |
| —    | 连续物理帧分配不验证碎片          | v2.2     | reserve\_bulk 重写为遍历 bitmap 找真正连续空闲帧           |
| —    | 页帧分配器无 OOM 防护             | v2.2     | init\_main 逐级回退 heap\_size，极端情况 halt              |

### 开发日志

#### 2026-09-21（v3.0）

- **Phase 8: 文件系统 + ELF 加载器 + execve + 用户态程序 + SSE2 优化 全部完成**

- **F4 FAT32 文件系统**：VFS 抽象层（inode/dentry/super\_block/file/fs\_type/mount + ops 向量 + hash 缓存 + 路径解析）+ FAT32 驱动（完整 BPB + 短目录项 + FAT 链遍历 + cluster 读写）+ MBR 分区层（4 主分区解析 + LBA 偏移封装）+ 块设备抽象（hal/block.h/c ops 表 + 不透明 priv[64]）+ dsa 补充（hash\_chain/bitmap/ringbuf）+ rootfs init（JLOS\_INITCALL\_LATE 级自动挂载）。

- **ELF 加载器**：ELF32 header + program header + i386 校验 + PT\_LOAD 按页映射 + VMA 计入 + 文件内容拷贝。用户地址布局：0x08048000 ELF 加载区 + brk 堆 + 0xBFFFF000 用户栈顶 + 0xC0000000 内核空间。

- **execve 系统调用（方案 A）**：经典做法——复用内核栈，修改 trapframe（eip/cs/user\_esp/user\_ss/eflags），正常 return 由 iret 到新程序。全局 `g\_hal\_syscall\_trapframe` 在 syscall entry 设置/清除。`jlos\_cpu\_state\_set\_user\_entry` 修改 trapframe。

- **argv/envp 栈布局**：System V ABI x86 32-bit 经典栈布局（环境字符串 → 参数字符串 → nullptr → envp\[\] → nullptr → argv\[\] → argc）。`syscall\_copy\_strings` 从用户空间拷贝 argv/envp + `jlos\_exec\_setup\_user\_stack` 写入用户栈。

- **用户态子项目 jlcy/**：独立子项目与内核隔离。crt0.S 汇编入口（\_start 从 esp 取 argc/argv → call main → exit syscall）+ user\_syscall.c（int $0x80 stub）+ syscall\_abi.h（syscall 号 #define，C 和汇编通用，\_\_ASSEMBLY\_\_ 保护）+ hello.c（int main(int argc, char \*\*argv) 纯 C，get\_pid + printf + return 7）+ user\_linker.ld（0x08048000 经典基址）。构建集成：根 Makefile → jlcy/user/hello.elf → FAT32 镜像 → VMDK → 内核 rootfs 挂载后 execve。

- **MM-5 SSE2 优化**：weak/strong 链接模式（common/types.c 标 weak，arch/x86/lib/memset.s + memcpy.s strong 覆盖）+ SSE2 32B 宽写（movdqa/movdqu + pshufd 广播 + 32B 循环）+ CR4.OSFXSR 安全检查（启动早期未置位时回退字节循环）+ CR0.TS 安全模式（保存 CR0 → clts → 保存 xmm0 → 操作 → 恢复）+ movdqu 栈保存（32 位栈不保证 16B 对齐）+ 小尺寸阈值（< 64B 字节循环）。

- **调试过程**：SSE2 初始版本两次崩溃——① `/* */` 注释 + 无 `l` 后缀导致 `$` 立即数解析错误（改 `#` 注释 + `l` 后缀）；② vCPU triple fault——CR4.OSFXSR 未检查（启动早期 #UD）+ movdqa 栈保存未对齐（#GP）。修复后 ALL PASSED。

- **A1 遗留解决**：用户态代码与内核混编问题通过 jlcy/ 独立子项目 + ELF 加载器 + execve 彻底解决，用户态 ELF 独立链接 0x08048000。

- **验证**：memory/pfa/paging/multitask ALL PASSED（ring3: exited=1, exit\_code=7, argc=1, argv[0]=/hello.elf）。

- 更新计划至 v3.0

#### 2026-09-18（v2.12）

- **HAL 层架构合规重构完成**：分析 hal/ 33 个文件，识别 18 个问题，分 4 批修改全部完成。

- **分层模式判定**：确立 A（hal 声明 + arch 定义）、B（ops 表转发）、B2（实例注册链表 + rating 选优）三种模式。判定关键是"是否需要运行时多实现共存"。多架构不构成 B/B2 理由（编译期链接选不同 arch 目录），多核只影响 timer/irq。

- **第 1 批局部修复**：dma.c count 端口 bug + 死代码 + 重复 OR；serial.c UART 命名；pci.h 0x80000000u 宏化；block.h/c ATA28 LBA 魔数宏化；device.h/c mmio owner 改 char[24] + jlos_strlcpy；display.c 花括号统一。

- **第 2 批职责归属**：新建 hal/kernel_syscall.c 移出 4 个 syscall 全局变量；hal.c 自持 s_hal_info + jlos_hal_info_get_for_init() 替代 g_hal_info extern；新建 hal/hal_arch.h 拆出 arch 注入函数声明（11 个文件加 include）；user_syscall 移到 user/ 目录 + Makefile 加 user。

- **第 3 批下沉 arch**：timer B2（hal/timer.h 定义 jlos_timer_device + dsa/list 链表注册 + rating 选优，arch/x86/pit.c SUBSYS 级注册）；serial A（hal/serial.h 纯声明，删 hal/serial.c，新建 arch/x86/uart_8250.c）；dma A（hal/dma.h 纯声明，删 hal/dma.c，新建 arch/x86/dma_8237.c）；ext_state A（hal/ext_state.h 自定义 raw[512]+used 结构，arch/x86/fpu.c 改用 raw，删 arch/x86/fpu_state.h）。

- **第 4 批 PCI 分层 + block 去 drivers**：PCI A（hal/pci.h 自定义类型 + 不透明 controller，hal/pci.c 只留 read16/8/write16/8 通用逻辑 + initcall，arch/x86/pci.h 定义 controller 结构，arch/x86/pci.c 实现全部 arch 部分，函数名统一 jlos_hal_pci_ 前缀，drivers/amd_am79c973 参数类型跟随改名）；block C1（hal/block.h 去掉 #include drivers/ata.h，union dev_priv 改 uint8_t priv[64] + _Static_assert，hal/block.c 用 block_ata() helper 访问）。

- **PCI read32/write32 由 arch 定义的理由**：read32 是"发起硬件访问"原语（地址编码 + 端口操作整体 arch 特有），read16/8 是"在结果上做位操作"通用算法（调 read32 再移位，所有 arch 复用，避免 DRY 违反）。

- **验证**：编译通过 + 全测试 PASSED（memory/pfa/paging/multitask + 网络栈 + timer 选优生效）。12 项遗留检查全部通过。

- 更新计划至 v2.12

#### 2026-09-17（v2.11）

- **Initcall 机制完成**：新增 `kernel/initcall.h` + `kernel/initcall.c`，5 级 initcall（CORE/SUBSYS/DEVICE/LATE/POST），两层宏展开（`__JLOS_INITCALL` + `JLOS_INITCALL`）先展开 level 再字符串化。`linker.ld` 中 `.initcall0`~`.initcall4` 段替代 `.init_array`，`ALIGN(4)` 非 `ALIGN(4K)` 避免 BSS LMA 不连续。`john_sunshine_main()` 从手动调用各子系统 init 改为 `jlos_do_initcalls()` 一行，`loader.s` 删除 `call_constructors` 调用。10 个子系统按依赖级别自动注册。

- **Framebuffer Console 完成**：`loader.s` 启用 `MULTIBOOT_VIDEO_MODE`（1024×768×32），`common/multiboot.h` 添加 `jlos_vbe_mode_info_t`。`arch/x86/font_8x16.h`/`.c` 256 字符 × 16 字节点阵。`arch/x86/fb_console.c` 完整实现 putc\_at/clear/scroll\_up/erase\_cursor/draw\_cursor/get\_info/invert\_at，软件光标 erase/draw 分离模式（反转字符底部 2 行），鼠标光标反转整个字符块（`visible` 标志防首次 erase）。framebuffer 映射用 write-back 缓存（去掉 CACHE\_DISABLE）。`hal/display.h` 中 `GRAPHIC` → `FRAMEBUFFER`，`set_hw_cursor` → `erase_cursor` + `draw_cursor`。`kernel/console.c` 改为 erase/draw 光标模式 + `\b` 处理 + info 预填默认值 + `display_device_init` initcall（DEVICE 级）。

- **输入子系统迁移**：`tools/samples/debug_console.c` → `drivers/input/input.c`，键盘/鼠标驱动注册 + 事件回调，`JLOS_INITCALL_DEVICE` 自动注册。删除 `KERNEL_CONFIG_DEBUG_CONSOLE` 和 `KERNEL_CONFIG_DEBUG_NETWORK` 宏，删除原 `debug_console.c/.h`。

- **Bug 修复**：① keyboard.c 添加 Backspace scancode 0x0E（原缺失，按键被丢弃）；② interrupts.c 删除冗余 `handles[i] = nullptr` 清零（BSS 已为零，清零覆盖已注册 handler）；③ syscall.c initcall 从 SUBSYS 改为 DEVICE（依赖 IRQ manager 先初始化）；④ multitask.c VMA end 从 `stack_base + stack_size` 改为 `JLOS_TASK_USER_STACK_TOP + JLOS_PAGE_FRAME_SIZE`（`[start,end)` 语义不含栈顶）。

- **方向变更**：原计划阶段 A（VGA 文本模式三层重构 + 日志环形缓冲 + 键盘翻页 + 硬件光标 + 串口宏开关）改为直接实现 framebuffer console（原阶段 B 内容）。VBE framebuffer 与 VGA 文本互斥，一旦 loader.s 请求 VIDEO\_MODE，0xB8000 文本显存失效，因此直接跳到 framebuffer 方案。日志环形缓冲 + 键盘翻页 + 串口宏开关仍为后续待办。

- 全流程验证通过：memory/pfa/paging/multitask ALL PASSED + http/udp server 正常启动

- 更新计划至 v2.11

#### 2026-09-13（v2.10）

- **N1 VMA/mmap 阶段1 完成**：brk + stack 两段硬编码区间统一成 VMA 区间，page\_fault/fork/destroy 改为 VMA 驱动；mmap 只留接口（VMA file/offset 字段 + MMAP/MUNMAP syscall 编号 + stub）。brk 字段从 task 冗余副本统一到 mm；栈首页预映射删除改走 demand paging。

- **Manager 全局化**：7 个 manager（low/main memory\_manager、task\_manager、interrupt\_manager、driver\_manager、pci\_controller、syscall\_handler）从 kernel.c 栈上局部变量改为各自 .c 文件 static 全局变量，init 函数去 self 参数，kernel.c 从 133 行精简到 119 行。

- **修复 memory\_manager bug**：`jlos_memory_manager_init_main` 曾调用操作 `s_low_memory_manager` 的 `jlos_memory_manager_init`，导致 `s_main_memory_manager` 从未初始化；提取 `mm_init` static 内部函数解决。

- **2 个编译警告**：`.note.GNU-stack`（每个 .s 末尾加 `.section .note.GNU-stack,"",%progbits`）+ LINKER RWX LOAD segment（linker.ld 加 PHDRS 分离 boot/code RX 与 data RW）。

- **红黑树 DSA 组件**：新增 `dsa/rbtree.h` + `dsa/rbtree.c`（CLRS 风格，哨兵 nil 节点，侵入式 container\_of），5 项测试全 PASSED。

- **P3 fork/COW 遍历优化**：新增 `jlos_paging_cow_range` 接口（paging.c），src/dst 各加一次锁、一遍遍历完成 refcount\_inc + 映射 dst 为 COW + 改 src 为 COW，替代 `jlos_mm_clone_user` 内层逐页 `get_physical_addr`+`map` 的 2N 次加锁；锁 2N+1→2，遍历 3 遍→1 遍。multitask test 3（fork 10 children）/test 4（ring3 smoke）ALL PASSED。

#### 2026-09-03（v2.9）

- **multitask 字段冗余清理 + 3 个调度稳定性 bug 修复**（解决"首次运行卡死、二次通过"的调度顺序敏感问题, 两次运行 ALL PASSED 稳定）

- **冗余字段/死代码清理**（经典结构优先, 删冗余不允许）:

  - 删除 `jlos_task_t.fds_size` 字段: 边界检查全用 `JLOS_TASK_FDS_NUM` 常量, 该字段仅写不读（唯一"读"处 `i < 3 && i < self->fds_size` 是恒真冗余判断）

  - 删除 `jlos_task_set_blocked`/`jlos_task_set_waiting` 中 `t->yield = true` 死赋值: 两函数同时改 status 为 BLOCKED/WAITING, schedule 读 yield 的唯一位置在 `if (prev->status == JLOS_TASK_RUNNING)` 分支内, BLOCKED/WAITING 进不去, 永远不会被读到

  - `yield` 字段本身保留: `syscall_yield` 系统调用 + `jlos_syscall_need_resched` 检查 + schedule 降优先级判断均真实使用

  - 文件: kernel/multitask.h, kernel/multitask.c

- **Bug 1: slot\_idx 维护 UAF（卡死根因之一）**:

  - 根因: `jlos_task_free` 用"末尾任务搬到被删位置"的紧凑删除, 但**没更新被搬任务的 slot\_idx** → 该任务 slot\_idx 失效 → 下次 `schedule` 用失效 slot\_idx 索引 → `tasks[idx] != next` → 走 O(n) fallback → 若再 free 该任务, idx 越界写入错误位置 → tasks\[] 出现 stale 指针 → UAF

  - 场景验证: `tasks=[idle(s=0), A(s=1), B(s=2), C(s=3)]`, free(A) 后 C 搬到 \[1] 但 C->slot\_idx 仍=3; free(C) 时 idx=3 越界, tasks\[3]=tasks\[2]=B, tasks\[1] 仍指向已 free 的 C → UAF

  - 修复: 加 `tasks[idx]==task` 校验（防失效）+ 搬移后 `tasks[idx]->slot_idx = idx`（维护被搬任务 slot\_idx）

  - 文件: kernel/multitask.c

- **Bug 2: rq\_dequeue** **`__builtin_ctz(0)`** **UB（卡死根因之二）**:

  - 根因: `int l = __builtin_ctz(self->rq_nonempty); if (!self->rq_nonempty) return nullptr;` —— `__builtin_ctz(0)` 是未定义行为, GCC 在 UB 假设下可能优化掉后面的判空检查 → runqueue 真空时 ctz 返回垃圾值 → `self->rq[l]` 越界 → `first=&head`（自指）→ `jlos_list_del(head)` 删 head 自己 → runqueue 链表彻底损坏 → 后续 rq\_dequeue 返回野指针 → schedule `return cpustate` 不切换 → ZOMBIE prev 恢复 halt → 死循环卡死

  - 修复: 调换顺序, 先 `if (!rq_nonempty) return nullptr;` 再 `__builtin_ctz`

  - 文件: kernel/multitask.c

- **Bug 3: fork 浅拷贝链表节点（潜在链表损坏）**:

  - 根因: `jlos_process_fork` 中 `*child = *parent` 整 struct 浅拷贝, 复制了 parent 的 `rq_node` 和 `zombie_node`（指向 parent 的节点地址, 非 child 自己）, 但只重置了 `pid_hash_node`, 没重置 `rq_node`/`zombie_node`

  - 后果: child->rq\_node.next = \&parent->rq\_node → `task_on_rq(child)` 在 enqueue 前误判 true; child->zombie\_node.next = \&parent->zombie\_node → `jlos_task_free` 误判 child 在 zombie 链表执行 list\_del（虽然 list\_del 对自指态 no-op, 但语义错误, 且 parent 之后真进 zombie 链表时 child 的 stale 指针会干扰）

  - 修复: `*child = *parent` 后补 `jlos_list_init(&child->rq_node); jlos_list_init(&child->zombie_node);`

  - 文件: kernel/multitask.c

- 验证: 两次运行 multitask ALL PASSED (TEST1-4 全 PASS), 首次运行卡死问题根除, 调度顺序敏感性消除

- 更新计划至 v2.9

#### 2026-09-01（v2.8）

- **多任务测试基线全部打通**：MEMORY ALL PASSED + MULTITASK ALL PASSED (TEST1-4 全 PASS)

- **TEST 3 fork 子进程页错误链修复**（5 问题串联 → 经典 Linux `copy_thread` + `ret_from_fork` 范式）:

  - 根因 1: K 值用 timer IRQ esp snapshot 估算, C 帧层不确定 100\~320B → 改 `movl %esp,%ecx` 在 fork\_stub 首句抓硬件 esp 作锚点

  - 根因 2: ebx 目标指向 outer return → 栈错位/寄存器覆盖 → ebx = `fork_resume_pc` (asm label1)

  - 根因 3: eflags 条件设 IF=0 → -O2 分支误判死锁 → 无条件硬编码 `0x10246` (IF=1, IOPL=0)

  - 根因 4: 5 个 epilogue slot 未初始化 → retpc=0 triple fault → 显式写 20B slot

  - 根因 5: 未 memcpy 全部 56B cpustate → 9 pop 读到父栈残留 → `__builtin_memcpy(onstack, child_cpustate, 56)`

  - 终极方案: `K_DEAD = -24` (6 args×4 + call retaddr×4 − addl$24 清栈 4B = 0 方差硬编码) + 跳板 `mov $0,%eax; jmp *%ebx` (3 字节窗口 μs 级 IRQ 物理上不可插入)

  - 文件: arch/x86/fork\_stub.c, arch/x86/context\_switch.c, kernel/multitask.c

- **TEST 4 buddy 双重分配修复** (经典 Linux/xv6 顺序构造):

  - 根因: buddy 初始化反向扫描 → 同一物理页入多个 free list → 重叠分配

  - 修复: 经典顺序构造 — 先全插 order-0, 再逐层合并向上

  - 文件: kernel/page\_frame\_allocator.c, kernel/memory\_manager.c

- **TEST 3 父进程 busy-wait 死锁修复** (经典 wait/wake 阻塞语义):

  - 根因: 父 busy-wait budget loop 占满 20ms slice, 子进程饿死无法 exit

  - 修复: 父 `jlos_task_set_waiting(child_pid)` 主动阻塞, 调度器子 ZOMBIE 时自动唤醒父

  - 文件: tools/tests/multitask\_test.c

- **PF handler 简化** (按需分页, 非临时方案):

  - 用户栈 demand paging 是设计内行为, 5 类 PF 日志 (\[PF]/walk/dec/brkmapped/ustkmapped) 啰嗦

  - 精简为只留 `[PF] addr/err/user/ip/pid` 一行总览, 删 walk/dec/mapped 全部

  - 文件: kernel/paging.c

- **测试代码格式统一 + 架构合规**:

  - memory\_test.c: 统一 K\&R 大括号风格, 删冗余空行, 简化日志上下文标签

  - multitask\_test.c: 删除裸写汇编的 `JLOS_INLINE_FORK` 宏, 改用 HAL `jlos_arch_fork_invoke` 接口 (父返回 child\*, 子返回 nullptr, 调用方据此判 is\_child); 保留 omit-frame-pointer (子栈 memcpy 父 ebp 指向父 kstack, 必须 esp 寻址)

- **HAL 层架构合规重构** (HAL 不含汇编, 汇编全在 arch/):

  - 删除 hal/cpu\_state.h 中 `JLOS_ARCH_READ_CURRENT_STACK_PTR()` 宏 (含 `movl %%esp` x86 asm, 无调用方死代码)

  - 删除 hal/context.h 中 `JLOS_ARCH_FORK_*_REG` 寄存器名宏 + `JLOS_FORK_DECL/CALL` 宏 + `jlos_arch_fork_peek_regs` 声明 (全无调用方死代码)

  - 删除 arch/x86/cpu\_state.c 中 `jlos_arch_fork_peek_regs` 实现 + `jlos_cpu_state_dump` 调试函数 (无调用方)

  - 精简 hal/cpu\_state.h 70 行 Pattern A 历史注释为简短接口说明

- **multitask 宏上提**: `JLOS_KERN_*` 边界校验宏从 multitask.c 函数体中间移到 multitask.h

- **PFA 调试代码清理**:

  - 删除 `[buddy-SELFCHECK]` 写后读回验证块 (纯调试, 防 slab\_page\_t/kv\_hdr 复用)

  - 精简 `[buddy-PANIC]` dump (删 32 字节 dump + 链表头 dump, 保留 1 行 panic)

  - 删除 `[pmalloc]` malloc 入口冗余 sanity check (buddy\_remove 已有 panic 检查)

  - 保留 `[buddy-OOB/ALIGN/ASSERT]` 经典 buddy sanity check + halt (等价 Linux BUG\_ON)

- **调试代码清理**:

  - 删除 context\_switch.c 中 RC10\~RC15/K 演化/new\_eip/new\_cs/new\_fl/test3\_ebp/method/p 死变量和调试历史注释

  - 删除 multitask.c 中 K\_PRIM/Pattern A 历史注释 + \[fk-OV] 重复注释

  - 删除 page\_frame\_allocator.c ★ 标记

  - 保留必要错误诊断: \[af-MEMCPY-OOB] / \[fk-OV] / \[buddy-\*] sanity check + halt

- **清理中间产物**: 4 个 `.bak_*` 备份文件 + `.forkrepro/` 反汇编调试目录

- 更新计划至 v2.8

#### 2026-08-23（v2.7）

- **F12 FPU/SSE 上下文切换全部完成（Lazy 模式）**：

  - HAL 抽象层：新增 `hal/ext_state.h`，用 opaque 类型 + 前向声明避免循环依赖，声明 4 个 hook（init/destroy/switch/trap\_body）；ARM/RISC-V 留 `#error` 占位

  - 状态结构：`arch/x86/fpu_state.h` 定义 `struct jlos_arch_ext_state`（512B 16B 对齐 fxsave\_area + used 标志）

  - 4 个 hook 实现（`arch/x86/fpu.c`）：

    - `ext_init`：拷贝干净模板到 task，used=false

    - `ext_destroy`：若 task 是 FPU owner 则清空所有权（锁保护）

    - `ext_switch`：仅置 CR0.TS（lazy 触发，不立即 save/restore）

    - `ext_trap_body`：#NM 处理，开头先 `clts` 防 GCC 生成 SSE 指令递归触发 #NM；owner 不变直接返回，否则 save 旧 owner + restore 新 owner

  - 干净模板 `build_clean_template`：`clts → fninit → ldmxcsr(0x1F80) → fxsave`，幂等（s\_init\_template\_done 守卫）

  - task struct 新增 `ext_state` 字段（16B 对齐），与 parent/children/next\_sibling/next\_hash 独立

  - 调度器接入：init\_1 调 ext\_init、task\_free 调 ext\_destroy、schedule 调 ext\_switch

  - IDT 注册：#NM(0x07) 和 #PF(0x0E) 都在 IRQ 向量转换前分发；均用 IDT\_INTERRUPT\_GATE（IF 自动清零，irqrestore 安全）

  - Boot 初始化：loader.s `CR0=PG|MP|NE(EM=0)`，`CR4=PSE|OSFXSR`

  - 编译选项：Makefile 加 `-mno-sse -mno-mmx -mno-sse2 -mno-3dnow -mno-avx` 防编译器生成 SSE

  - spinlock 实现用 xchgl/pause/pushf，无 SSE 指令，CR0.TS=1 下安全

- 全流程验证通过：multitask\_test + ring3 用户进程 + 网络

- 更新计划至 v2.7

#### 2026-08-20（v2.6）

- **Phase 1 Paging 全部完成**：

  - Per-context spinlock（替代全局锁）

  - context\_clone 内核 PDE 浅拷贝（共享，不深拷贝）

  - context\_clone malloc 失败处理

  - map\_range 回滚用 unmap\_nolock 锁内完成

  - access\_ok 仅范围检查，删掉页表遍历

  - COW fault handler 一次锁内完成

  - fork COW 只遍历 present PDE

  - context\_destroy 用 used\_pde\_count 优化

- **Phase 2 Memory Manager 全部完成**：

  - 修复严重 Bug：free() prev 合并方向错误 → size 虚增 → 内存越界

  - 修复 Bug：free() next 合并后 self->tail 未更新

  - expand\_heap 从逐页 malloc 改为 reserve\_bulk + 批量 map

  - expand\_heap 分配后与 tail 空闲 chunk 合并

- **Phase 3 Multitask 全部完成**：

  - exit stub 修复：asm → C 函数 + cli/sti 原子写 ZOMBIE + 清空 g\_current\_task\_ptr 防野指针

  - pid hash table（256 桶，链地址法）：zombie parent/wait\_pid/WAITING 唤醒全部 O(1)

  - 设计决策：用 pid hash 替代 parent 指针 + children 链表（无悬空指针风险，当前无信号/ptrace 不需要 parent 指针）

  - task struct 仅加 1 个字段 `next_hash`（4 字节）

  - 确认 MT-7（exec 失败处理）和 MT-8（fork COW present PDE）已正确，无需改动

- 全流程验证通过：ring3 + fork COW + sleep/wake + zombie 清理 + 网络 + 多任务

- 更新计划至 v2.6

#### 2026-08-18（v2.5）

- Phase 0 Buddy PFA 全部完成：

  - Bootstrap Allocator (boot\_alloc) 按字节分配

  - 两阶段初始化 (boot\_alloc → paging → PFA init)

  - Buddy 分配器 MAX\_ORDER=10，空闲链表嵌入物理帧

  - mark\_occupied/refcount/buddy\_order 语义统一

  - reserve\_bulk mark\_reserve 循环变量 bug 修复 (frame+i)

- Linux 风格虚拟布局：

  - KERNEL\_DIRECT\_MAP\_SIZE=896MB (0x38000000)

  - KERNEL\_HEAP\_VIRT\_BASE=0xF8000000 (vmalloc 区)

  - init\_main 逐帧 malloc + paging\_map (物理散、虚拟连)

- 完整扫描 paging.c，更新 Phase 1：

  - 确认 6 项已完成 (PSE flag 保留 / TLB 策略 / boot\_alloc 集成 / Linux 布局 / 段权限 / access\_ok)

  - 发现 3 个新问题 (PAG-9 clone 失败静默 / PAG-10 双重 TLB / PAG-11 fork COW 遍历 3GB)

  - 修正 PAG-1 描述 (非 deadlock，是低效回滚)

  - 修正 PAG-4 严重度 (从 🟢 Med → 🔴 Critical，确认是深拷贝而非共享)

- 更新计划至 v2.5

#### 2026-08-13（v2.4）

- 全面审计 PFA / Paging / MemoryManager / Multitask 四个子系统

- 识别出 Phase 0-4 五级架构升级路线

- 确立 Buddy PFA 为最高优先级基础设施重构

- 确立 per-context lock、Zombie O(1) 清理、pid hash 等核心改进项

- 更新计划至 v2.4

#### 2026-08-11（v2.3）

- 完整系统扫描：52 个 C 文件 + 2 个汇编 + 50 个头文件全覆盖

- 发现并分类 5 个 P0 Bug、10 个 P1 代码质量问题、4 个 P2 性能问题、10 个 P3 功能缺失

- JLOS\_ARRAY\_LIMIT\_RANGE 宏 bug（% 优先级高于 +）

- fork brk 重置不完整：子进程 brk 区域物理页未复制

- exec 物理帧泄漏：unmap 后未释放

- Makefile grub.cfg 重复追加

- 制定 Phase 1\~5 实施路线图

- 更新计划至 v2.3

#### 2026-08-11（v2.2）

- 动态物理内存探测完成：GRUB mmap 解析 + MMIO 保留区自动标记 + 动态主堆大小（phys\_end/4，夹 4MB\~64MB）

- 栈切换 bug 修复：loader.s 用 .boot 段全局变量保存 multiboot 参数，防止切栈后参数丢失

- 临时页表扩展：从 16MB 扩展到 64MB，覆盖 GRUB 可能放置 mmap 的物理位置

- 连续物理帧分配重写：reserve\_bulk 改为遍历 bitmap 找真正连续空闲帧，防止 MMIO 区间碎片

- OOM 防护：init\_main 逐级回退 heap\_size，极端情况打印错误 + halt

- 系统调用三项修复：S1 printf 漏洞、S3 fd 类型判断、S4 pipe close 引用计数

- 用户栈扩展：从 4KB 改为 64KB（JLOS\_TASK\_USER\_STACK\_SIZE = 0x10000）

- 页表深拷贝：fork 时分配新页表，不再共享 PTE

- 更新计划至 v2.2

#### 2026-08-09

- 3:1 高半核重构完成：内核映射 0xC0000000，用户空间 0-3GB

- ring3 用户进程完整运行：TSS 特权级切换、用户栈映射、syscall wrapper

- 修复启动期 triple fault：16MB 启动页表、CR0.PG 序列化跳转、mbinfo 指针转换

- 修复 syscall handler 未注册、页故障错误码偏移、.rodata PTE\_USER

- 修复 jlos\_user\_puts 字符串指针被 access\_ok 拒绝（栈缓冲拷贝）

- 清理全部调试代码（串口标记、DBG 宏、临时函数）

- 更新计划至 v2.1

#### 2026-07-31

- 阶段三多任务系统增强完成：MLFQ 调度器、状态机、同步原语、IPC 全部实现

- 全项目结构体成员 m\_ 前缀去除重构完成（71 文件）

- 主堆扩展至 32MB，分页映射扩展至 256MB

- per-thread errno + wait\_pid 退出码实现

- 更新计划至 v2.0

#### 2026-07-01

- 网络栈全部打通：ARP/IPv4/ICMP/UDP/TCP/HTTP 全部验证通过

- TCP 序列号三次握手对齐 Bug 修复完成，curl -v 原生 HTTP/1.1 200 OK

#### 2026-06-23

- 初始化优化计划

- 启动阶段一：虚拟内存管理

