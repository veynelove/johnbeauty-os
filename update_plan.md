# JohnSunshine OS 内核架构升级计划

版本: v4.7 | 日期: 2026-11-30 | 作者: JohnLove

> v4.7 变更（2026-11-30）：新增「实测问题清单与解决方案」——基于 x86-64/arm64 4 核实测与源码核对，按 P0/P1/P2 分级列出全部已知问题、证据位置与解决方案，并给出分阶段落地路线。
> v4.6 变更（2026-11-14）：文档精简——历史归档迁至 `history_update.md`；保留规划参考（里程碑总览、架构升级总览、C23 特性分析、已知遗留）。
> 历史记录见 `history_update.md`。

***

## 优化原则

1. **核心功能对齐生产级：多架构可移植、多核可扩展、运行稳定、基础路径性能优秀。**
2. **经典结构优先，性能优先。** 
3. **拒绝"最小修改"思维。** 
4. **稳定性 > 性能 > 改动大小。**
5. **面向未来多核/SMP 设计，HAL 层先做抽象，架构相关代码不侵入内核子系统。**
6. **各子系统按依赖顺序升级，底层先于上层；先修正确性与锁粒度，再做数据结构优化。**
7. **命名遵循 JLOS 规范（`jlos_<subsystem>_<action>`），日志只写错误类型 tag，不重复时间戳/子系统/函数名（由框架自动封装）。**
8. **生产级内核, vmplayer测试，目标运行在硬件上**
9. **魔法字面量用语义宏命名**：裸数值（如 512/256/1024）用有语义的宏替代（如 `JLOS_BLOCK_SECTOR_SIZE`、`JLOS_IDT_ENTRIES`）；KB/MB 等计算机科学定义好的单位换算（如 `1024` KB→字节、`4*1024*1024` 4MB 对齐）不需定义宏。
10. **方案直接对齐成熟系统已验证的最终形态，不给过渡/演进路径**：Linux 等成熟系统已走过并验证的最终结构（如 page cache 统一）直接作为目标落地；不做「先分离再统一」式历史演进，不为迁就现有过渡代码退回折中方案。返工是必要成本，绕路才浪费时间。
11. **AIOS 无崩溃约束**：崩溃理论不允许——内核**绝不采用 `halt`/`panic` 式终止**。任何异常/错误场景都必须有恢复处理（错误隔离、子系统重启、降级运行、状态回滚），保证系统持续运行。断言语义 = **记录 + 恢复/告警**，**绝不终止**；外部输入用错误码（EFAULT/EINVAL）。
12. **不以收益或工作量作为取舍依据**：经典结构 + 性能优先是唯一准绳；即使当前负载小、短期收益不明显、改动较大，只要经典结构正确、性能更优就照做，不做收益/工作量导向的折中或过渡方案。
13. **一个源文件 = 一个子系统；新增文件必须归属明确子系统**：顶层目录（`kernel/`、`fs/`、`net/`、`hal/`、`drivers/`、`dsa/`、`arch/`、`common/`）下每个 `.c` 对应一个明确的（子）子系统，不得存在"无处安放的零散工具"文件。新增文件前必须能回答"它属于哪个（子）子系统"；归属判定看**语义 + 唯一消费者 + 生命周期 + 内聚/规模**，不看谁生产数据。确为新子系统才单开，否则并入所属子系统文件。
14. **命名缩写规则——代码符号慎缩写、日志可缩写**：函数/结构体/类型/全局变量等**代码符号**须用可读的全称或业界通行缩写（**隐晦缩写会阻塞代码理解**，如 `daemon` 不写成 `dmn`、`kthread` 不写成 `kthd`）；而**日志内容与线程显示名可用缩写**——日志不参与代码逻辑、含义可由对应代码反查，缩写能让日志更简洁（如 `kth_daemon`）。

***

## 升级方向（长期愿景）

| 方向 | 说明 | 前置依赖 | 备注 |
| --- | --- | --- | --- |
| **AIOS（AI Operating System）** | 从「生产级内核」演进为面向 AI/机器人负载的操作系统内核；硬约束：无崩溃、只做错误恢复 | P1-P4 地基 + 实时调度类 + tickless/hrtimer + 底半部 + 低延迟 IPC + 可靠资源保障 | 用户明确规划做 AIOS |
| **内核态机器人子系统** | 内核完善后在内核态引入机器人子系统（调度/控制/感知/执行器配套） | AIOS 地基 + 实时性 + 资源隔离 + 确定性调度 | 后续独立阶段，与 P1-P5 并行不冲突 |

***
## 里程碑总览

| 模块           | 完成项                                                                                           | 验证                                         |
| -------------- | ------------------------------------------------------------------------------------------------ | -------------------------------------------- |
| 网络驱动       | AMD AM79C973 初始化（CSR/BCR 配置、描述符环、IRQ 处理）                                          | ERR=0，收发稳定                              |
| ARP            | 请求/响应 + 非阻塞查找缓存                                                                       | ARP 缓存正常更新                             |
| IPv4           | 路由 + 校验和 + 收发封装                                                                         | 正常收发                                     |
| ICMP           | Echo Request/Reply（完整 payload 校验）                                                          | ping 可正常工作                              |
| UDP            | 非阻塞 send/recv + Socket 管理                                                                   | 收发正常，无 ERR=1 循环                      |
| TCP            | 完整状态机 + 三次握手/四次挥手 + SYN/FIN 序列号处理                                              | curl 直连成功                                |
| HTTP           | HTTP/1.1 响应 + Content-Length + 正确 header                                                     | curl -v 原生解析 200 OK                      |
| 虚拟内存       | 3:1 高半核分页 + 内核/用户地址空间隔离 + per-context lock + COW + context\_clone 浅拷贝          | 动态映射，ring3 用户进程正常运行             |
| 内存管理       | Buddy PFA + Bootstrap Allocator + Linux 风格虚拟布局 + 批量 expand\_heap + 修复 prev 合并方向    | 256MB                     |
| 系统调用       | exit/fork/read/write/get\_errno/get\_pid/yield/sleep/wait\_pid/brk/pipe/fd\_close                | per-thread errno + wait\_pid 退出码          |
| 多任务调度     | MLFQ 四级反馈队列 + 老化升级 + 抢占/协作可切换 + pid hash table + O(1) zombie 清理               | 时间片轮转正常，交互型优先                   |
| 同步原语       | 信号量 + 互斥锁(可重入+所有权传递) + 条件变量                                                    | spinlock 关中断保护                          |
| IPC            | 管道(堆分配环形缓冲+引用计数) + 消息队列(柔性数组)                                               | FIFO 顺序，close/destroy 分离                |
| 用户进程       | ring3 用户态进程 + 用户栈(64KB多页)映射 + TSS 特权级切换 + fork COW + exit stub 修复             | Hello from ring3 + Wake up 验证通过          |
| FPU/SSE        | Lazy 上下文切换 (CR0.TS + #NM handler) + FXSAVE/FXRSTOR + HAL ext\_state 抽象层 + 干净模板初始化 | multitask\_test + ring3 正常运行             |
| 多任务测试基线 | fork copy\_thread+ret\_from\_fork 经典范式 + buddy 经典顺序构造 + wait/wake 阻塞 + PF 按需分页   | MEMORY/MULTITASK ALL PASSED, TEST1-4 全 PASS |
| VMA/mmap 阶段1 | VMA 结构统一 brk/stack + page\_fault/fork/destroy VMA 驱动 + mmap 接口预留 + COW 批量锁优化 `jlos_paging_cow_range` | 四套测试 + rbtree 5 项 ALL PASSED    |
| 红黑树 DSA     | CLRS 风格红黑树（哨兵 nil 节点 + 侵入式 container\_of），find/find\_le/insert/remove/遍历           | rbtree 5 项 ALL PASSED                |
| Initcall 机制  | 6 级 initcall（CORE/SUBSYS/DEVICE/LATE/POST/TEST）+ 链接器段 + `jlos_do_initcalls()` 替代 call\_constructors | 全部子系统自动注册，ALL PASSED        |
| Framebuffer Console | VBE 1024×768×32 framebuffer + 8×16 ASCII 字体 + 软件光标(erase/draw) + 鼠标光标(invert) | 1024×768 显示，键盘/鼠标正常          |
| 输入子系统     | keyboard/mouse 驱动自动注册 + 事件回调（console 键盘输入 + 鼠标光标移动）                        | initcall DEVICE 级自动注册             |
| HAL 层重构     | timer B2 链表选优 + serial/dma/pci/ext\_state A 分层 + 职责归属 + 去 drivers 依赖                | 编译通过 + 全测试 PASSED               |
| F4 文件系统    | VFS 抽象 + FAT32 驱动 + MBR 分区层 + 块设备抽象 + dsa 补充 + init 集成                            | FAT32 挂载成功，hello.elf 可读        |
| ELF 加载器     | ELF32 EXEC + i386 校验 + PT\_LOAD 按页映射 + VMA 计入                                             | filesystem/elf.h + elf.c              |
| execve 系统调用 | execve + argv/envp 栈布局（System V ABI x86 32-bit）+ copy\_from\_user 拷贝                      | argc/argv 正确传递，hello.elf 运行   |
| 用户态子项目   | jlcy/ 独立子项目 + crt0.S 汇编入口 + user\_syscall stub + 0x08048000 经典基址                    | hello.elf 编译 + 链接 + 运行通过      |
| MM-5 SSE2 优化 | weak/strong 链接模式 + SSE2 32B 宽写 + CR4.OSFXSR 安全检查 + movdqu 栈保存                       | memset/memcpy 性能提升，ALL PASSED    |
| F14 Console 历史回看 | 日志环形缓冲(512行×256列) + Shift+PgUp/PgDn + render_view + framebuffer 列数适配(128×48) | 历史回看正常，光标不覆盖日志          |
| F15 串口宏开关 | `JLOS_SERIAL_ECHO` 编译期宏 + \b 不输出串口（日志 append-only）                                  | 串口日志无 BS 字样                    |
| hrtimer 高精度定时器 | 红黑树 + PIT oneshot + 周期性 tick hrtimer + sleeper/nanosleep syscall（REL + monotonic） | 编译通过，IRQ0 精简为 hrtimer+tick_and_schedule |
| 测试体系改造 | initcall TEST 级别自注册 + 测试迁移到各子系统 tests/ + tag 规范化(t_xxx) + config.h→include/ | 编译通过，kernel.c 删硬编码调用列表    |
| 文件系统缓存 | 统一 page cache：per-inode address_space + get_block + readpage/writepage + 删 buffer_cache + dirent 走 dir->address_space | file_test ALL PASSED |
| 网络缓冲区 | sk_buff 统一缓冲区（head/data/tail/end 四指针 + refcount + 分档分配）+ 发送/接收路径零拷贝 + csum_partial/csum_fold | DHCP/ARP/ICMP/UDP/TCP/HTTP 全通，全测试 ALL PASSED |
| 文件 I/O 系统调用 | open/close/read/write/lseek/unlink syscall + FAT32 create/write/unlink | file_test ALL PASSED |
| 信号机制 | signal/kill/sigreturn syscall + signal_pending / signal_handlers 数组 | signal_test ALL PASSED |
| 线程支持 | clone 共享地址空间 + fork COW（ret_from_fork） | fork/clone 压测通过 |
| DHCP/DNS | DHCP 状态机（DISCOVER/OFFER/REQUEST/ACK）+ DNS 解析器（option 6 取服务器） | BOUND 绑定 IP，ping/curl 通过 |
| 内部测试框架 | section-based 自注册（JLOS_TEST 宏 + .jlos_test 段）+ 12 套件 54 用例 + 汇总表格 | 54 passed 0 failed |
| 内核 bug 修复 | jlos_task_sleep_until 缺 schedule + sync 唤醒缺 rq_enqueue/need_resched | 测试驱动发现并修复 |
| printk 宽度修饰 | flags(-/0) + width 解析 + printk_fmt_uint/int + emit_padded | 汇总表格列对齐 |
| SMP 多核支持 | per-CPU 基础 + LAPIC + ACPI/AP 启动 + IPI/TLB shootdown + 调度器 SMP 化 + 锁优化 + IOAPIC | VMware 4 核 54/54 全 PASS |
| SMP 竞态修复 | 时间系统（s_ticks 4 倍速 + monotonic_ns 竞态）+ fork 子进程生命周期（enqueue 延后）+ zombie reaping（per-CPU prev_task） | 54/54 全 PASS |
| C23 标准升级 | -std=gnu2x + nullptr/[[noreturn]]/static_assert/typeof + 删 types.h 冲突定义 + \_\_typeof\_\_→typeof + NULL→nullptr + \_\_attribute\_\_((noreturn))→[[noreturn]] + \_Static\_assert→static_assert | 54/54 全 PASS |
| slab per-CPU 加锁修复 | per-CPU lock 串行化 pop/push + limbo 哨兵（owner=-2）转移中页 + s_slab_lock→cs->lock 锁序 + reap_all_zombies prev_task 占用检查防无限循环 | 54/54 全 PASS |
| 64 位化升级 | x86-64 long mode：4 级页表（PML4/PDPT/PD/PT）+ 64 位 GDT/IDT/TSS + syscall 指令 + ELF64 + 同目录 #ifdef（CONFIG_X86_32/CONFIG_X86_64）+ jlcy syscall ABI 64 位化 | 双架构 0 警告 0 错误，VMware 4 核 54/54 全 PASS |
| 64 位化运行时修复 | fork 子进程 rax 返回值（64 位分支遗漏设 0）+ signal_handlers uintptr_t 升级 + mmap_arg_struct_t.addr uintptr_t + 中断处理链返回类型 uintptr_t + signal frame 偏移 sizeof(uintptr_t) | 54/54 全 PASS |
| ARM64 架构移植 | AArch64 启动链（boot.S EL2→EL1 + 早期页表 + FDT/boot-info + PL011）+ 真实分页 + 中断/异常/信号/syscall + 惰性 FPU（用户态 FP 启用）+ 通用 NIC 抽象（hal/net.h）+ virtio-net | 单核 54/54（QEMU virt/gic-v3） |
| ARM64 SMP | per-CPU 基础设施 + PSCI AP 启动 + GIC per-CPU redistributor + SGI IPI + TLB shootdown + per-CPU tick + AP idle 栈分离 | `-smp 4` 54/54 全 PASS |
| ARM64 A/B 优化 | A：FPU owner per-CPU + PAN/uaccess；B：ASID + memcpy/memset 汇编 + 2MB 大页 + reschedule IPI 合并 | 单核与 -smp 4 均 54/54 |

***

## 架构升级总览（v2.5 核心）

```mermaid
graph TD
    P0["Phase 0: Buddy PFA ✅"]
    P1["Phase 1: Paging 修复 ✅"]
    P2["Phase 2: Memory Manager ✅"]
    P3["Phase 3: Multitask ✅"]
    P4["Phase 4: SMP 预留 ✅"]
    P6["Phase 6: Console/Display + Initcall ✅"]
    P7["Phase 7: HAL 架构重构 ✅"]
    P8["Phase 8: 文件系统 + ELF + execve ✅"]

    P0 --> P1
    P1 --> P2
    P2 --> P3
    P0 --> P6
    P1 --> P6
    P3 --> P4
    P2 --> P4
    P6 --> P4
    P0 --> P7
    P1 --> P7
    P7 --> P8
    P6 --> P8
    P8 --> P4
```

> **原则**：先修 BUG，再做优化；底层改好，上层才好改。

***

## 已知遗留（低优先或需更大重构）

| #   | 问题                       | 说明                                                                               |
| --- | -------------------------- | ---------------------------------------------------------------------------------- |
| A4  | MLFQ 不 starvation-free    | CFS weighted fair queuing 更经典但复杂度高；当前可接受                             |

***

## 实测问题清单与解决方案（2026-11-30 审计）

> **依据**：x86-64 / arm64 QEMU 4 核实测 `56/56`；x86-32 构建通过（VMware 手工运行）；逐文件源码核对。审计时未修改任何源码。
> **分级**：P0 = 正确性/死锁/内存安全；P1 = 生产级能力缺口；P2 = 安全加固与工程化。

### 0. 验证基线

| 项 | 实测结果 |
| --- | --- |
| x86-64 构建 / 运行 | PASS / QEMU 4 核 **56/56** |
| arm64 构建 / 运行 | PASS / QEMU `virt,gic-version=3` 4 核 **56/56** |
| x86-32 构建 / 运行 | PASS / 仅构建，VMware 手工 |
| 串口错误 | x86-64 无 `[E]/[W]`；arm64 仅 `ata primary device init failed`（virt 无 ATA，预期） |
| 代码规模 | 约 35k LOC（arch 12.1k、kernel 9.3k、net 3.1k、fs 2.9k、hal 2.4k、dsa 1.6k、drivers 1.3k、jlcy 1.2k、common 0.8k） |
| 工作区 | 最后提交 2026-11-08；44 个已跟踪文件修改 + 9 个新增文件未提交（自旋锁下沉、kallsyms、NMI/sunshine_star、TCP 改动等） |

### 1. P0 — 正确性 / 死锁 / 内存安全

| 编号 | 问题 | 证据（文件:行） | 影响 | 解决方案 |
| --- | --- | --- | --- | --- |
| P0-1 | 抢占模型不完整：无 `preempt_count`、无 `in_interrupt`；`jlos_spin_lock` 不关中断，仅靠“临界区一律 irqsave”的隐式约定 | `include/config.h:15`；`kernel/sync.c:60`；`kernel/hrtimer.c:51`；`arch/x86/interrupts.c:336`；`arch/arm64/interrupts.c:85` | 任何“持非 irqsave 锁被定时器抢占 → 另一任务等锁”即永久自旋；抢占内核无法安全演进 | 引入 `preempt_count` 与 `in_interrupt()`；`jlos_spin_lock/unlock` 在可抢占上下文自动 `preempt_disable/enable`；禁止在 `preempt_count>0` 时睡眠；加调试断言 |
| P0-2 | 调度器把 `prev` 入队后才保存上下文；其他 CPU 的负载均衡可把“正在切换的 `prev`”偷走并立即运行 → 同一任务双跑、`sp` 被覆盖 | `kernel/multitask.c:644-736`（入队 :665、切换 :733）；`kernel/multitask.c:990-1050`（偷取） | **arm64 SMP 死锁最可疑根因**：CPU0/CPU1 同时自旋、CPU2/3 空闲 | 任务增加 `on_cpu`/`on_rq` 状态；偷取只允许 `on_cpu==0 && on_rq==1`；`schedule()` 改为“先保存上下文再入队”或引入 `jlos_task_prepare_switch()`；偷取后发 resched IPI |
| P0-3 | runqueue 计数无锁读取，负载均衡与入队/唤醒并发修改 | `kernel/multitask.c:1000-1017` | 负载均衡误判、任务迁移竞态 | 在 `rq->lock` 下读取/迁移；`t->cpu` 迁移与 `rq_enqueue` 原子化 |
| P0-4 | 任务状态迁移未串行化：wakeup 先改状态再入队，block 先改状态再摘链，二者可并发 | `kernel/multitask.c:1161-1177`；`120-133` | 重复入队、丢唤醒、链表节点双挂 | 用单把 `rq->lock`（或 per-task lock）覆盖“状态 + runqueue”迁移；定义合法状态机并在调试构建断言 |
| P0-5 | 任务退出/被信号杀死时不从 sem/mutex/cond/pipe 等待队列摘除 | `kernel/sync.c:160-290`；`kernel/multitask.c:940-968` | 后续 post/signal 对已释放任务 `wakeup` → 链表 UAF | 退出路径统一调用 `jlos_task_dequeue_all_waiters()`；等待节点带 owner/有效性校验 |
| P0-6 | 持 `manager_lock` 调用 `jlos_kfree`（锁序反转风险） | `kernel/multitask.c:673-686` | 与内存管理器 ABBA | 回收任务对象移到锁外；明确锁序 `manager_lock → rq->lock`，禁止 `manager_lock → mm_lock` |
| P0-7 | 多处 `halt` 违反 AIOS“无崩溃”硬约束 | `kernel/page_frame_allocator.c:395-470`（double free/over-release）；`kernel/memory_manager.c:114-140`（初始堆 OOM）；`kernel/paging.c:195-210`（缺 task/mm 缺页）；`kernel/multitask.c:965-968`（schedule 意外返回） | 任一异常即整机停死 | 全部改为“记录 + 错误码/降级/子系统重启”；分配失败返回 NULL；缺页无法恢复时只杀当前任务；增加内核级 watchdog 自愈 |
| P0-8 | fork 复制 fd 表但不加引用计数；仅 PIPE 做 `ref_inc`，FILE/NET_SOCKET 原样共享；子进程 close 无条件 `jlos_socket_destroy` | `kernel/multitask.c:818-862`；`kernel/syscall.c:239-243`；`net/socket.c:258-276` | 父子共享 socket/file 时 double free / UAF | 统一为经典 `struct jlos_file { refcount; f_op; private_data; flags; offset; }`；fork 增引用、close 减引用、归零才 destroy；pipe/file/socket 全部接入 |

### 2. P1 — 生产级能力缺口

| 编号 | 问题 | 证据（文件:行） | 影响 | 解决方案 |
| --- | --- | --- | --- | --- |
| P1-1 | TCP 只有接收窗口通告，无发送侧 `cwnd/ssthresh/snd_wnd/inflight` | `net/tcp.c:128-130`；全文件无相关字段 | 无拥塞控制，弱网/大流量吞吐与公平性差 | 实现发送缓冲 + 拥塞窗口 + 接收窗口 + in-flight 记账；慢启动/拥塞避免 |
| P1-2 | socket 接收队列只做上限检查，满了丢段，无回压到 TCP 窗口 | `net/socket.c:24` | 应用不读时对端持续重传/丢包 | 接收窗口按应用未读量动态收缩；满时通告 0 窗口并等待应用读取后更新 |
| P1-3 | 缺 `dup/dup2/fcntl/fsync/msync` 等 ABI | `hal/syscall_abi.h`（编号止于 36） | 无法复制 fd、无法显式落盘、无法控制 fd 标志 | 扩 syscall 表；与 P0-8 的 `struct jlos_file` 一起落地 |
| P1-4 | `sync_all` 持 `s_page_lock`（irqsave）遍历 LRU 并执行阻塞块 I/O | `fs/page_cache.c:329-336`；`drivers/ata.c:57-176` | 关中断 + 持自旋锁下 PIO 忙等，触发看门狗/死锁，阻塞本 CPU 全部中断 | 持锁只摘链/取引用，解锁后再回写；回写失败重新挂脏页并限流 |
| P1-5 | 无后台回写线程、无脏页比例限流；仅缓存超限或显式 sync 才回写 | `fs/page_cache.c:305-336` | 突发写入延迟尖峰；掉电丢数据窗口大 | 增加 flusher 内核线程 + 脏页阈值/周期回写 + `fsync` 语义 |
| P1-6 | 块层为同步 PIO 轮询，无请求队列/合并/plug/电梯/IRQ 完成 | `drivers/ata.c:57-176`；`hal/block.h` | 吞吐低、CPU 空转、无法并发 | 引入 `bio/request` 队列 + plug/合并 + noop/deadline 电梯；ATA 改 IRQ 完成或至少移出临界区 |
| P1-7 | 无全局页回收/OOM 策略；页缓存 shrink 仅由 `page_put` 阈值触发，不由分配压力驱动 | `kernel/page_frame_allocator.c:346-370`；`fs/page_cache.c:273` | 内存压力下分配失败，缺少可恢复策略 | 分配器压力回调 → 页缓存/LRU 回收；OOM 选择牺牲者并降级，绝不 halt |
| P1-8 | per-CPU 页缓存依赖“关中断即不发生 CPU 迁移”的隐式假设 | `kernel/page_frame_allocator.c:346-370` | 引入抢占临界区后 per-CPU 链表会被跨 CPU 破坏 | 与 P0-1 一并：`preempt_disable` 保护 per-CPU 数据；或改用 per-CPU 锁 |
| P1-9 | 等待队列无超时/可中断等待；阻塞任务无法被信号安全打断 | `kernel/sync.c:160-290` | 死等、无法响应 SIGKILL、资源泄漏 | 增加 `jlos_wait_event_timeout/interruptible`；返回 `-ERESTARTSYS` 并由 syscall 层重入 |
| P1-10 | 互斥锁无优先级继承/优先级天花板 | `kernel/sync.c:240-290` | 高优先级任务被低优先级持锁者阻塞（优先级反转），不满足 AIOS 实时性 | 实现 PI mutex（owner 记录 + 等待链传播）；或 RT 调度类下用优先级天花板 |
| P1-11 | TCP 重传为“每段固定超时”，无 RTT 估计、无快速重传/恢复 | `net/tcp.c:14-83` | 超时过短/过长，恢复慢 | RTT/RTO（RFC6298）+ 3 次重复 ACK 快速重传 + 快速恢复 |
| P1-12 | 页缓存 `sync_all` 不筛选脏页，逐页回写 | `fs/page_cache.c:329-336` | 全量同步放大 I/O | 只回写 `JLOS_FS_PAGE_DIRTY`；维护脏页链表 |
| P1-13 | FAT32 无日志/一致性恢复；崩溃后可能目录/簇链损坏 | `fs/fat32.c` | 掉电/崩溃后文件系统不可靠 | 短期：写顺序 + fsync + 启动 fsck-lite；长期：日志或 COW 元数据 |
| P1-14 | 网络栈无分片重组/路径 MTU；大包依赖上层 | `net/ipv4.c`、`net/tcp.c` | 大报文场景失败 | 实现 IP 分片/重组与 MSS 协商（可放 P2） |

### 3. P2 — 安全加固与工程化

| 编号 | 问题 | 证据（文件:行） | 影响 | 解决方案 |
| --- | --- | --- | --- | --- |
| P2-1 | 无 SMEP/SMAP/KPTI；仅 NX | 全仓 grep 无 `smep/smap`；`arch/x86/paging.c:55` | 内核执行用户页/访问用户页不受硬件限制，提权面大 | 检测 CPU 能力后开启 CR4.SMEP/SMAP；uaccess 用 STAC/CLAC；评估 KPTI |
| P2-2 | 用户指针访问未统一走 uaccess，无异常表；`syscall_open` 逐字节拷贝 | `kernel/syscall.c:262-275` | 坏指针可能在内核态缺页，效率低 | 建立 `copy_from_user/copy_to_user` + 异常表（ARM64 用 extable，x86 用 fixup）；批量拷贝 |
| P2-3 | 无凭据/权限模型（无 uid/gid/cred） | 全仓无 `uid/gid/cred` | 任意进程可访问任意文件/资源 | 引入 `cred` + VFS 权限检查 + syscall 校验 |
| P2-4 | 无 lockdep / KASAN / 故障注入 | 全仓无相关设施 | 并发与内存错误只能靠现象定位，回归成本高 | lockdep-lite（锁序 + IRQ 状态）、slab 红区/栈 canary、可配置分配失败注入 |
| P2-5 | 测试以 smoke 为主，无并发/压力/fuzz | `kernel/tests`、`net/tests`、`drivers/tests` | 56/56 掩盖竞态与边界缺陷 | 增加 4 核压力（fork/exit/socket/sleep/IO 循环）、长稳、随机参数 fuzz |
| P2-6 | 无头文件依赖跟踪（未用 `-MMD`） | `Makefile` | 改头文件必须 `make clean`，迭代慢且易假通过 | 引入 `-MMD -MP` 与 `.d` 包含；或构建系统检测头文件变更 |
| P2-7 | 死代码/调试残留：`jlos_sunshine_star_tick` 无调用；`[dbg]` 周期打印；`DEBUG_SPINLOCK=0` | `kernel/sunshine_star.c:22`；`include/config.h:20` | 锁死诊断能力实际未启用；日志噪声 | 接入 tick 到定时器；去掉周期打印改按需；调试配置独立 |
| P2-8 | `build/`、`.security/` 未跟踪；`.gitignore` 被改为忽略 `clangd_build/` | `git status`；`.gitignore` | 构建脚本/安全配置丢失或误入库 | 明确 `build/`、`.security/` 是否入库；更新 `.gitignore` 并提交 |
| P2-9 | x86-32 QEMU 兼容性：4 核 `memory_manager_init` triple fault；单核 `ring3_nanosleep` 挂起 | 历史记录；`out/x86_32` | 32 位无法在 QEMU 自动回归 | 以 VMware 为准；定位 QEMU TCG 差异（页表/中断），加 32 位专用 QEMU 参数 |
| P2-10 | x86 hardlockup 依赖 PMU+LVTPC NMI，VMware vPMU 不确定、QEMU TCG 不模拟 | `arch/x86/nmi.c` | 硬锁检测在虚拟化环境不可用 | 提供 PIT/HPET 兜底 watchdog；检测 PMU 可用性降级 |
| P2-11 | arm64 pseudo-NMI 依赖 GICv3 系统寄存器迁移 | `arch/arm64/gic.c` | 硬锁检测在 arm64 未落地 | 完成 GICv3 sysreg（ICC_*）迁移 + 优先级 NMI |
| P2-12 | 无 tickless / 底半部 / 线程化 IRQ | `kernel/timek.c`、各 IRQ 路径 | 空闲功耗高、中断延迟不可控，AIOS 实时性不足 | hrtimer 动态 tick + softirq/workqueue 底半部 + threaded IRQ |
| P2-13 | `jlos_spin_lock(NULL)` 静默返回，调用方继续执行 | `kernel/sync.c:60-66` | 空锁保护形同虚设，难发现 | 调试构建记录并返回错误；关键路径加 `BUG_ON` 语义（记录 + 降级） |
| P2-14 | 文档与提交严重滞后：工作区 44 文件改动、`update_plan.md` 大幅重写均未提交 | `git status`；`git diff --stat` | 无法回溯、review 困难、回滚风险 | 按逻辑拆分提交（spinlock / kallsyms / nmi / tcp / docs），每步构建+回归 |

### 4. 分阶段落地路线

| 阶段 | 内容 | 验收标准 |
| --- | --- | --- |
| **P0 正确性**（1–2 周） | P0-1～P0-8：调度不变量（on_cpu/on_rq/状态机）、preempt_count、等待队列生命周期、`struct jlos_file` 引用计数、去 halt 化、锁序修正 | 3 架构构建通过；x86-64/arm64 56/56；新增 4 核压力 30 分钟 0 挂起；lockdep 0 告警；无 halt 触发 |
| **P1 质量基建**（2–3 周） | P2-4/P2-5/P2-6/P2-7：lockdep、KASAN-lite、故障注入、压力测试、`-MMD`、调试设施接线 | 注入分配失败不崩；并发用例可重复；增量构建正确；CI 一键回归 |
| **P2 网络/存储**（3–4 周） | P1-1～P1-8、P1-11～P1-14：TCP 拥塞/流控/RTT、socket 回压、块层请求队列、页缓存回写线程、fsync/msync | 丢包/延迟注入下 TCP 稳定；大文件吞吐达标；`sync_all` 不再锁内 I/O；压力下无长关中断 |
| **P3 内存/扩展**（3–4 周） | P1-7/P1-8/P1-9/P1-10、P2-12：压力驱动回收、OOM 策略、可中断等待、PI mutex、tickless/底半部 | 内存压力下可恢复；实时任务无优先级反转；空闲低功耗 |
| **P4 AIOS 地基**（后续） | 确定性调度类、低延迟 IPC、资源隔离、watchdog 自愈、内核态机器人子系统挂载点 | 长稳无崩溃；关键任务确定性时延达标 |

### 5. 立即可执行动作（按性价比）

1. **先提交当前在途改造**（按 spinlock / kallsyms / nmi / tcp / docs 拆分），再开 P0 分支，避免 diff 继续膨胀。
2. **启用死锁诊断**：打开 `KERNEL_CONFIG_DEBUG_SPINLOCK`，把 `jlos_sunshine_star_tick` 接到定时器，4 核压力下抓 owner PC/栈。
3. **优先修 P0-8（fd 引用计数）与 P0-2（on_cpu 防偷取）**：改动局部、收益确定。
4. **修 P1-4（`sync_all` 锁内 I/O）**：小改动，直接消除看门狗级隐患。
5. **建立 `make test-stress` + 串口日志归档**，作为后续所有阶段的回归门槛。

***

## C23 标准升级特性分析（基于 JLOS freestanding 实际情况）

**实际约束**：`-nostdlib -fno-builtin -ffreestanding`，不链接 libc/libgcc，不包含标准头文件（`common/types.h` 自定义所有类型）。内核已有自己的 `jlos_memset`/`jlos_memcpy`/`jlos_strlen`/`jlos_popcount32`（查表法）等实现。

**GCC 版本结论**：GCC 13.3 `-std=gnu2x` 已覆盖 JLOS 需要的全部 C23 特性，**暂不升级 GCC**。唯一缺失的 `#embed`（需 GCC 15+）是便利特性非核心，当前手动 C 数组能工作。`-std=gnu2x`（草案名）与 `-std=gnu23`（最终标准名，需 GCC 14+）语义基本相同。硬件兼容性无差异——GCC 版本不影响目标架构（`-m32`/`-m64` 均支持）。

**判断标准**：前置条件=无副作用+不会带来安全问题；使用好处=提升代码阅读清晰度 / 让内核更优雅、安全、提升性能、简化冗余。

**表 1：必须用在内核内的 C23 新特性**（GCC 13.3 `-std=gnu2x` 全部 ✅）

| 特性 | 说明 | 好处 |
|------|------|------|
| `nullptrptr` | 类型安全空指针常量（独立类型 `nullptrptr_t`） | 消除 `nullptr` 被定义为 `((void*)0)` 的整数/指针歧义，类型安全 |
| `constexpr` | 编译期常量对象 | 比 `#define` 有类型信息且调试器可见；比 `static const` 明确编译期求值；可用于数组维度、位域宽度 |
| `typeof`/`typeof_unqual` | 标准化类型推断 | `container_of` 宏从依赖 GCC `__typeof__` 扩展变为标准 C，多架构可移植 |
| `[[noreturn]]` | 函数不返回 | 替代 `_Noreturn`/`[[noreturn]]`，标准化属性语法 |
| `[[maybe_unused]]` | 抑制未使用警告 | 条件编译中未使用的变量/参数，明确标注意图 |
| `[[fallthrough]]` | switch 穿透标注 | 替代 `/* fall through */` 注释，编译器认可，消除 `-Wimplicit-fallthrough` 警告 |
| `[[nodiscard]]` | 返回值不可忽略 | 忽略返回值时编译警告，安全检查（如 `jlos_paging_map` 返回错误码被忽略） |
| `[[deprecated]]` | 标记弃用 | 弃用 API 时编译警告，迁移引导 |
| 数字分隔符 `'` | `1'000'000` / `0xFFFF'FFFF` | 长数字可读性大幅提升，内核页表/地址常量受益 |
| 二进制字面量 `0b` | `0b1010'1010` | 位掩码比十六进制更直观，内核中断/页表标志位受益 |
| `enum : type` | 枚举显式底层类型 | `enum irq_level : uint8_t {...}` 明确内存布局，避免枚举溢出，控制结构体大小 |
| `#elifdef`/`#elifndef` | 简化条件编译 | `#elifdef CONFIG_X86_64` 比 `#elif defined(CONFIG_X86_64)` 简洁，配合 32/64 位 #ifdef |
| `__VA_OPT__` | 可变参数宏优化 | `#define LOG(fmt, ...) kprintf(fmt __VA_OPT__(,) __VA_ARGS__)` 消除 `## __VA_ARGS__` GCC 扩展 hack |
| 空初始化器 `{}` | 零初始化 | `jlos_pde_t pde = {};` 比 `= {0}` 语义更明确 |
| `static_assert`（无消息） | 编译期断言 | `static_assert(sizeof(jlos_task_t) <= 64);` 比 `_Static_assert(..., "msg")` 简洁 |
| `alignas`/`alignof` | 对齐关键字 | `alignas(64) char cache_line[64];` 比 `_Alignas(64)` 简洁，不再需要 `<stdalign.h>` |

**表 2：不能用在内核里的 C23 新特性**

| 特性 | 不能用的原因 |
|------|-------------|
| `#embed` | GCC 13.3 不支持（需 15+）。特性本身无副作用，当前工具链不可用，将来 GCC 15+ 后再评估 |
| `_BitInt(N)` | GCC 13.3 不支持（需 14+）。且 freestanding 无 libgcc，算术运算可能回退调用 libgcc，有链接失败风险 |
| `[[unsequenced]]`/`[[reproducible]]` | GCC 13.3 识别但忽略（`-Wattributes` 警告）。标注错误会导致未定义行为——安全风险大于优化收益 |
| `<stdbit.h>` | freestanding 不引用标准头文件。且 `stdc_leading_zeros` 等可能回退调用 libgcc，已有查表法 `jlos_popcount32` 替代 |
| `<stdckdint.h>` | freestanding 不引用标准头文件。`ckd_add` 等虽是内建不依赖 libgcc，但需包含标准头，与自包含类型系统冲突 |
| `<stdatomic.h>` | freestanding 不引用标准头文件。已有 `hal/atomic.h` 用 GCC `__atomic` 内建，功能完整 |
| `thread_local` | 内核不用 C 线程模型。用 `DEFINE_PER_CPU` + GS 段实现 per-CPU 变量，语义不同（per-CPU 非 per-thread） |
| `memccpy`/`strdup`/`strndup` | freestanding 不使用标准库。已有 `jlos_strlcpy`/`jlos_strlen`/`jlos_strcmp` 等自己的实现 |

**表 3：必须覆盖 C11 的 C23 特性**（C11 做法 → C23 替代）

| C11 做法 | C23 替代 | JLOS 当前用法 |
|----------|----------|--------------|
| `#define nullptr ((void*)0)` | `nullptrptr` | `common/types.h:24` |
| `typedef unsigned char bool` + `#define true/false` | `bool`/`true`/`false` 关键字 | `common/types.h:21-23` |
| `__typeof__((type *)0)->member)` | `typeof(...)` | `common/types.h:48` container_of |
| `_Static_assert(cond, "msg")` | `static_assert(cond)` | JLOS 已有 `_Static_assert` 用法 |
| `_Alignas(64)`/`_Alignof(type)` | `alignas(64)`/`alignof(type)` | JLOS 用 `__attribute__((aligned(64)))` |
| `_Noreturn` | `[[noreturn]]` | JLOS 用 `[[noreturn]]` |
| `#define CONST 4096` | `constexpr int CONST = 4096` | JLOS 大量用 `#define` 常量 |
| `int arr[4] = {0}` | `int arr[4] = {}` | JLOS 有 `= {0}` 用法 |
| `## __VA_ARGS__` hack | `__VA_OPT__(,)` | 消除 GCC 扩展 hack |
| K&R 函数声明 | 移除（C23 强制原型） | JLOS 应已全部用原型声明 |
| 隐式函数声明（C11 警告） | 错误（C23） | `-Wall -Wextra` 已捕获 |
| VLA（C11 必须） | VLA 可选（C23） | 可禁用 VLA，消除栈溢出风险 |

**注意**：C23 标准属性**不包含** `packed`/`aligned`/`section`/`weak`/`noinline` 等 GCC 专属属性，这些仍需 `__attribute__((...))`——内核中大量使用，无法完全替代。`bool` 关键字类型是 `_Bool`（1 字节），与当前 `unsigned char` 一致，无 ABI 影响。`size_t` 仍需自己定义（不包含 `<stddef.h>`），64 位化时改为 `typedef uint64_t size_t`。

**升级方式**：~~Makefile `-std=gnu11` → `-std=gnu2x`（内核 + jlcy），删除 `common/types.h` 中被 C23 关键字取代的 `bool`/`true`/`false`/`nullptr` 定义（避免与关键字冲突），逐步采用 C23 特性。~~ **已完成（2026-10-15）**：-std=gnu2x 落地 + nullptr/[[noreturn]]/static_assert/typeof 核心特性采用 + types.h 冲突定义删除。constexpr/[[maybe_unused]]/[[fallthrough]]/[[nodiscard]]/enum : type/数字分隔符/二进制字面量/alignas 等为编码风格层面，写新代码时自然采用，不作为升级步骤批量改造。

***

## 参考资料

1. Intel x86 Architecture Manual
2. OSDEV Wiki：<https://wiki.osdev.org/>
3. 《Operating Systems: Three Easy Pieces》
4. 《Modern Operating Systems》 - Andrew Tanenbaum
5. Linux kernel source (buddy allocator, SLUB, scheduler)
6. FreeBSD VM system design
