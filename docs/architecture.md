# 架构设计

## 1. 概述

GrainRTOS 是为 8051 微控制器设计的**抢占式多任务内核**，通过硬件抽象层 (HAL) 实现跨平台移植。

### 设计目标

- **最小资源占用** — 适配 8051 的 RAM/Flash 限制
- **确定性调度** — 固定优先级的可预期调度行为
- **模块化** — 内核、内存、通信、事件机制彼此独立
- **可移植性** — HAL 层支持多编译器/芯片
- **抢占式调度** — Timer ISR 触发上下文切换，支持任务抢占

---

## 2. 系统架构

```
┌─────────────────────────────────────────────┐
│               Application Layer              │
│         (main.c, examples/*.c)               │
├─────────────────────────────────────────────┤
│              RTOS Modules                    │
│  ┌──────────┐  ┌──────────┐  ┌───────────┐  │
│  │  Kernel  │  │  Memory  │  │  Timer    │  │
│  │ (kernel) │  │ (memory) │  │ (timer)   │  │
│  └──────────┘  └──────────┘  └───────────┘  │
│  ┌──────────┐  ┌──────────┐  ┌───────────┐  │
│  │  Queue   │  │  Event   │  │ Semaphore │  │
│  │ (queue)  │  │ (event)  │  │(semaphore)│  │
│  └──────────┘  └──────────┘  └───────────┘  │
├─────────────────────────────────────────────┤
│            Hardware Abstraction Layer        │
│  ┌────────────┐  ┌────────────┐  ┌───────┐  │
│  │ hal_config │  │ hal_types  │  │ hal_  │  │
│  │            │  │            │  │ sdcc  │  │
│  └────────────┘  └────────────┘  └───────┘  │
│  ┌───────────────────────────────────────┐  │
│  │  Context Switch (context_sdcc_8051.c) │  │
│  │  hal_context_save/restore/switch()    │  │
│  └───────────────────────────────────────┘  │
├─────────────────────────────────────────────┤
│            STC89C52RC Hardware               │
│      (Timer, UART, GPIO, Interrupt)          │
└─────────────────────────────────────────────┘
```

---

## 3. 核心模块

### 3.1 内核模块 (kernel.c)

#### 任务控制块 (TCB)

```c
typedef struct {
    hal_task_id_t id;                      // 任务 ID
    hal_u8 state;                          // 任务状态
    hal_priority_t priority;               // 优先级
    hal_tick_t delay_ticks;                // 延时计数
    event_group_t HAL_XDATA * wait_eg;     // 等待的事件组
    hal_u8 wait_eg_flags;                  // 等待的掩码
    hal_u8 wait_eg_mode;                   // 等待模式
    hal_u8 HAL_XDATA * stack_ptr;          // 平台栈状态指针 (STM32: PSP; 8051/Host: 帧基址)
    hal_u8 HAL_XDATA * stack_base;         // 原始分配地址 (用于 mem_free)
    hal_size_t stack_size;                 // 栈大小
    task_func_t task_func;                 // 任务函数入口
} tcb_t;
```

> **stack_ptr vs stack_base:** `stack_ptr` 对 STM32 表示当前保存的 PSP，对 8051/Host 表示 XDATA 初始快照帧基址（8051 运行时快照长度由端口 `task_sp_len` 维护）；`stack_base` 保存 `mem_alloc()` 返回的原始指针，用于正确释放内存。
```

#### 任务状态机

```
                    ┌──────────┐
         ┌────────►│  READY   │◄──────────┐
         │         └────┬─────┘           │
         │              │ scheduler()     │
         │              ▼                 │
         │         ┌──────────┐           │
         │         │ RUNNING  │           │
         │         └────┬─────┘           │
         │              │                 │
         │    task_     │   task_resume() │
         │   delay()    │                 │
         │   ┌──────────┤                 │
         │   ▼          ▼   event_        │
         │  ┌──────┐ ┌───────┐ group_set()│
         │  │WAIT  │ │EVENT  │────────────┘
         │  │TIME  │ │WAIT   │
         │  └──────┘ └───────┘
         │              ▲                 │
         │     task_suspend()             │
         │              │                 │
         │              ▼                 │
         │         ┌──────────┐           │
         └─────────┤SUSPENDED │           │
                   └──────────┘
```

### 3.2 调度器

**算法:** 固定优先级 + 时间片轮转 (Time-Slice Round-Robin) + 抢占式上下文切换

```
Timer0 ISR (100Hz):
  1. 重载 TH0/TL0
  2. 递增 system_ticks
  3. 设置 tick_flag
  4. 处理任务延时
  5. 调用 hal_context_switch()
      ├── hal_context_save()    // 保存当前任务寄存器
      ├── scheduler()           // 选择最高优先级就绪任务
      └── hal_context_restore() // 恢复下一任务寄存器

start_rtos() 初始化:
  timer0_init() → rtos_running=1 → scheduler() 选择首任务
  → hal_start_first_task() 恢复全部寄存器后在末尾 setb ea; ret 原子开中断
```

**调度规则:**
1. 始终选择最高优先级 (数值最小) 的就绪任务
2. 同优先级任务按时间片轮转方式调度 (round-robin)
3. 仅当当前任务状态为 RUNNING 时才将其标记为 READY，避免错误唤醒 WAITING 任务

**时间片轮转 (Time-Slice Round-Robin):**

每个任务创建时分配一个时间片计数器 (`time_slice`)，初始值为 `HAL_TIME_SLICE`。
每次 Timer0 ISR 触发调度时，当前 RUNNING 任务的时间片递减。当时间片耗尽 (归零) 时，
调度器会寻找下一个同优先级的就绪任务并切换，实现同优先级任务间的公平调度。

```
时间片工作流程:
  每次 tick ISR:
    if (current_task.state == RUNNING && HAL_TIME_SLICE > 0):
      current_task.time_slice--

  调度决策:
    for each candidate task:
      if candidate.priority < current.priority:
        switch → 更高优先级任务抢占
      else if candidate.priority == current.priority &&
              current.time_slice == 0:
        switch → 时间片耗尽，轮转到同优先级下一任务

  切换发生时:
    next_task.time_slice = HAL_TIME_SLICE  // 重置时间片
```

**协作式主动让出 (`task_yield()`):**

`task_yield()` 在上下文切换前将 RUNNING 的当前任务标记为 READY（其它状态保持不变），
因此即使 `HAL_TIME_SLICE=0` 或当前时间片尚未耗尽，也能立即轮转到下一个同优先级 READY 任务。
调度器本身只在 `HAL_TIME_SLICE>0` 且时间片耗尽时由 tick 驱动同优先级轮转。

**HAL_TIME_SLICE 配置:**

在 `hal_config.h` 中配置时间片长度:

```c
#define HAL_TIME_SLICE  0  // 0 = 禁用 tick 时间片（8051_standard 默认）；task_yield() 仍可同级轮转
```

| 值 | 行为 |
|----|------|
| `> 0` | 启用 tick 驱动的时间片轮转，同优先级任务每 N ticks 轮转一次 |
| `= 0` | 禁用 tick 时间片；抢占仍基于优先级，同优先级任务仅在阻塞或显式 `task_yield()` 时切换 |

8051_standard 默认 0 以节省 Flash/切换开销；需要 tick 公平轮转时可设为 5~10 ticks。
对于实时性要求更高的场景可减小该值；对于希望减少上下文切换开销的场景可增大该值。

**抢占触发点:**
- Timer0 ISR 周期抢占 (10ms)
- Timer0 ISR 时间片耗尽抢占 (`HAL_TIME_SLICE>0` 时按配置生效)
- `task_yield()` 主动让出
- `task_delay()` / `event_group_wait()` / `semaphore_wait()` 阻塞让出

**协作式放权 (fallback):**
```
  while (rtos_running)
    for each task i:
      if WAITING:
        ├── EVENT WAIT: 跳过（由 event_group_set 唤醒）
        └── TIME WAIT:  delay_ticks--，归零则 READY
      if READY:
         调用 task_func()
         task_func 内调用 task_delay/event_group_wait 放权
```

### 3.3 定时器 (timer.c)

Timer0 16 位模式，100Hz 系统节拍：

```
FOSC = 11.0592MHz
Machine cycle = 12/FOSC = 1.085μs
10ms = 9216 cycles
Reload = 65536 - 9216 = 56320 = 0xDC00
```

ISR 流程：
1. 重载 TH0/TL0
2. 递增 system_ticks
3. 设置 tick_flag
4. 处理任务延时
5. **调用 `hal_context_switch()` 触发抢占式调度**

### 3.4 内存管理 (memory.c)

**设计:** 环形缓冲区内存分配器 (First-Fit)

```
内存池布局:
  [Header][Block1][Header][Block2][Header][Block3]...

初始化后:
  ┌────────────────────────────────┐
  │  Header (free, size=N)         │
  │  全部可用空间                   │
  └────────────────────────────────┘

分配 2 次后:
  ┌──────────┬──────────┬──────────┐
  │ Header   │ Block1   │ Header   │ Block2   │ Header   │
  │ (used)   │ (32B)    │ (used)   │ (32B)    │ (free)   │
  └──────────┴──────────┴──────────┴──────────┴──────────┘
```

**特性:**
- 支持任意顺序释放 (不再限制为 LIFO)
- 自动合并相邻空闲块，减少碎片
- 提供 `mem_available()` 查询可用内存

**栈溢出检测 (Canary):**
启用 `HAL_USE_STACK_CANARY` 后，任务栈初始化时填充 `0xA5` 标记，可通过 `mem_check_stack_canary()` 检测溢出。

### 3.5 消息队列 (queue.c)

**设计:** 循环缓冲区，2 的幂尺寸优化

```
初始 (空):
  front=0, rear=0, count=0
  [ ][ ][ ][ ]

发送 3 个数据:
  front=0, rear=3, count=3
  [A][B][C][ ]

接收 2 个数据:
  front=2, rear=3, count=1
  [A][B][C][ ]
        ▲front
```

使用 `& size_mask` 替代 `%` 运算提升性能。

数据存储保持 FIFO；阻塞发送/接收的等待者按有效优先级唤醒且需重试，不保证严格 FIFO，可能被其他就绪任务插队。`HAL_USE_WAIT_QUEUE=0` 时超时接口按每 tick 轮询，响应延迟和 CPU 开销更高。

### 3.6 事件标志组 (event.c)

每个事件组 1 字节，8 个独立事件位。唤醒信息存储在 TCB 中。

唤醒逻辑（广播语义：先判断所有等待者，再统一清除命中位）：
```
event_group_set(eg, FLAG_A):
  eg->flags |= FLAG_A
  flags_to_clear = 0
  for each task:
    if task.state == WAITING && task.wait_eg == eg:
      set = eg->flags & task.wait_eg_flags
      ok  = (mode == WAIT_ALL) ? (set == flags) : (set != 0)
      if ok:
        flags_to_clear |= set
        task.wait_eg_flags = set   // 每个被唤醒者获得相同命中位
        task.delay_ticks = 0
        task.state = READY
        task.wait_eg = NULL
  eg->flags &= ~flags_to_clear     // 统一清除一次
```

多个等待同一标志的任务会被同时唤醒并共享命中位，不是多消费者队列语义。
`event_group_wait_timeout_ex()` 可输出实际命中的 flags；旧 `event_group_wait_timeout()`
保留为传 `NULL` 的兼容包装，超时路径会清理等待字段。

### 3.7 信号量 (semaphore.c)

计数信号量，支持超时等待。`sem_give()` 唤醒最高有效优先级等待者（同优先级按槽位顺序），
被唤醒者需重新执行 `sem_take()`，不保证严格 FIFO/无饥饿；`HAL_USE_WAIT_QUEUE=0`
时超时接口以 `task_delay(1)` 每 tick 轮询。

### 3.8 互斥量 (mutex.c)

**设计:** 带优先级继承的互斥锁，防止优先级反转。

```
优先级反转场景:
  Task_L (低优先级) 持有 mutex
  Task_H (高优先级) 等待 mutex → 阻塞
  Task_M (中优先级) 抢占 Task_L → Task_H 无法获得 mutex

优先级继承解决:
  Task_H 等待时，临时提升 Task_L 优先级到 Task_H 级别
  Task_L 释放 mutex 后，恢复原始优先级
```

多锁/链式等待（High → m2(owner Mid) → m1(owner Low)）沿 `task.wait_mtx`
双向传播：获取时向上提升，超时/取消/挂起/删除时调用
`mutex_recalc_wait_prio()` 从锁开始按 `wait_prio → owner priority → owner.wait_mtx`
最多 `MAX_TASKS` 层向上重算，避免残留优先级膨胀；`task_set_priority()` 调整等待者
优先级也会触发整链重算。`HAL_USE_WAIT_QUEUE=0` 时超时接口按 1 tick 轮询。

**API:**

| 函数 | 说明 |
|------|------|
| `mutex_init()` | 初始化互斥量 |
| `mutex_take()` | 获取锁 (非阻塞) |
| `mutex_take_timeout()` | 获取锁 (带超时) |
| `mutex_give()` | 释放锁 |
| `mutex_is_locked()` | 查询锁状态 |
| `mutex_get_owner()` | 获取持有者任务 ID |

### 3.9 软件定时器 (software_timer.c)

**设计:** 基于系统节拍的软件定时器，支持单次和周期模式。

```
定时器池 (SOFTWARE_TIMER_MAX = 4):
  ┌─────────┬─────────┬─────────┬─────────┐
  │ Timer 0 │ Timer 1 │ Timer 2 │ Timer 3 │
  │ state   │ state   │ state   │ state   │
  │ interval│ interval│ interval│ interval│
  │ remaining│remaining│remaining│remaining│
  │ callback│ callback│ callback│ callback│
  └─────────┴─────────┴─────────┴─────────┘

处理流程 (sw_timer_process):
  每个 tick 调用:
    for each timer:
      if RUNNING and remaining > 0:
        remaining--
        if remaining == 0:
          非 daemon 模式: 直接调用 callback()
          daemon 模式: pending_count++、置 pending_any 并唤醒 daemon 任务
          if PERIODIC: remaining = interval
          else: state = EXPIRED

sw_timer_stop():
  对非 UNUSED 槽位置 EXPIRED 并清零 pending_count（含已到期单次定时器的待分发回调；
  UNUSED 槽位保持 UNUSED）。

sw_timer_start():
  重装 remaining=interval 并置 RUNNING；daemon 模式下同时清零 pending_count，
  丢弃旧到期事件，避免重启后旧回调与新周期重复触发。
```

- 非 daemon 模式回调在 tick ISR 中执行，必须短小且不得阻塞/调用可能睡眠的 API。
- `HAL_USE_TIMER_DAEMON=1` 时回调由 daemon 任务在任务上下文延迟分发；8051 默认
  `HAL_TIMER_DAEMON_STACK_SIZE=96`（16B 上下文帧加调用栈余量），其他平台 256B。
- `sw_timer_dispatch_pending()` 每槽每次调用最多分发 1 个 pending（`pending_count`
  上限 255）；`sw_timer_dispatch_batch()` 每批最多执行
  `HAL_TIMER_DAEMON_BATCH_ROUNDS`（默认 8）轮。daemon 任务调用 batch，若达到批量
  上限后仍有积压则 `task_delay(1)` 让出 CPU，避免高频定时器长期积压时饿死低优先级
  任务（测试覆盖 2/5 次积压逐轮分发、重启清 pending、有界批量与 stop 清除）。回调
  在临界区外执行；`sw_timer_stop/delete/start` 清 `pending_count`，但不会撤销已进入
  分发取回调的当次执行。
- 超时任务由 tick 置 READY 后，`wait_mtx/wait_obj/wait_eg` 等字段可能保留到包装函数
  恢复运行时清理；挂起/删除/恢复路径会显式取消等待登记，避免长期残留。

**API:**

| 函数 | 说明 |
|------|------|
| `sw_timer_init()` | 初始化定时器模块 |
| `sw_timer_create()` | 创建定时器 (返回 ID) |
| `sw_timer_start()` | 启动/重启定时器 |
| `sw_timer_stop()` | 停止定时器 |
| `sw_timer_delete()` | 删除定时器 |
| `sw_timer_get_state()` | 获取状态 |
| `sw_timer_get_remaining()` | 获取剩余 tick 数 |
| `sw_timer_process()` | 处理定时器 (在 tick ISR 中调用) |

### 3.10 上下文切换 (context_sdcc_8051.c)

**位置:** `src/hal/context_sdcc_8051.c`（Keil/IAR 端口为 15B 帧 Experimental 实现）

8051 的硬件 SP 仅 8 位且只索引内部 IDATA，无法直接指向 XDATA 任务栈。SDCC 端口采用
“共享 IDATA 工作栈 + XDATA 快照交换”方案：

- 首个任务启动前记录 `hal_idata_stack_base = SP + 1`；所有任务运行期间共享一段 IDATA 工作区。
- 上下文切换时把活动区间 `IDATA[base .. SP]` 快照到当前任务的 XDATA `stack_base`（长度保存在
  `task_sp_len`），再运行 `scheduler()`，随后将下一任务的 XDATA 快照拷回 IDATA 并设置 SP。
- 溢出检查：IDATA 活动长度超过 `task_stack_size` 时触发溢出路径，避免截断/越界写。
- SDCC 端口要求所有任务和中断使用寄存器 bank 0（禁止 `__using(1..3)`）。

#### 初始栈帧格式 (SDCC 8051，16 字节，XDATA 升序)

```
[0]  PCL (task_func 低字节)
[1]  PCH (task_func 高字节)
[2]  ACC = 0
[3]  B   = 0
[4]  PSW = 0 (bank 0)
[5]  DPL = 0
[6]  DPH = 0
[7..14] R0..R7 = 0
[15] BP = 0
```

协作切换 `hal_context_switch()` 以 naked 汇编压入 14 个寄存器（ACC、B、PSW、DPL、DPH、R0-R7、BP），
调用快照/调度/恢复路径后弹出寄存器并返回。非 SDCC 端口的 15B 帧 (PC+13 寄存器) 仍为 Experimental，
尚未在商业 Keil/IAR 工具链上验证。

#### STM32 (Cortex-M) 与 Host 端口

- STM32：初始任务帧 17 words = 68B（硬件 8 words 帧 + EXC_RETURN + R4-R11），由 `hal_context_init_stack_slot()`
  校验对齐/上下界后写入；PendSV 切换时校验保存和恢复的 PSP 是否位于对应任务栈 `[base, base+size)` 内，
  越界走栈溢出 hook/回退路径。
- Host：`test/context_host.c` 仅构建 11 字节模拟帧（PCH/PCL/PSW/R0-R7）并让 `hal_context_switch()` 直接调用 `scheduler()`，
  `host_test_verify_context_frame()` 会校验帧位置与内容；用于逻辑/金丝雀测试，不是真实寄存器切换或指令级仿真。

#### HAL 上下文 API

| 函数 | 说明 |
|------|------|
| `hal_context_save()` | 兼容/保存入口（SDCC 的保存内联在切换汇编中；STM32 为空实现） |
| `hal_context_restore()` | 兼容/恢复入口（同上） |
| `hal_context_switch()` | 触发完整上下文切换（8051 快照交换 / STM32 PendSV / Host 调度模拟） |
| `hal_context_init_stack_slot()` | 按 TCB 槽位校验并初始化平台栈帧，返回 `HAL_OK` 或 `HAL_INVALID_PARAM` |

---

## 5. 配置系统

### 5.1 架构设计

GrainRTOS 使用基于 `dialog` 的 TUI 配置系统，支持按平台一键切换配置。

```
┌─────────────────────────────────────────────────┐
│              kconfig.sh (TUI/CLI)               │
├─────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌──────────────────────────┐  │
│  │ TUI Menu    │  │ CLI Commands             │  │
│  │ (dialog)    │  │ apply/list/show/diff     │  │
│  └──────┬──────┘  └──────────┬───────────────┘  │
│         │                    │                   │
│         ▼                    ▼                   │
│  ┌──────────────────────────────────────┐       │
│  │        configs/*.conf                │       │
│  │  8051_minimal  8051_standard         │       │
│  │  8051_ipc      8051_full             │       │
│  │  stm32_minimal stm32_standard        │       │
│  │  stm32_ipc     stm32_full            │       │
│  └──────────────────┬───────────────────┘       │
│                     │ generate                   │
│                     ▼                            │
│         include/hal/hal_config.h                 │
└─────────────────────────────────────────────────┘
         │ #include
         ▼
┌─────────────────────────────────────────────────┐
│              RTOS Source Files                   │
│  ┌──────────────────────────────────────────┐   │
│  │ #if HAL_USE_QUEUE                        │   │
│  │   // queue.c implementation              │   │
│  │ #endif                                   │   │
│  └──────────────────────────────────────────┘   │
└─────────────────────────────────────────────────┘
```

### 5.2 预设配置

| 预设 | 平台 | 任务数 | 内存池 | 栈大小 | 启用功能 |
|------|------|--------|--------|--------|----------|
| 8051_minimal | 8051 | 4 | 128B | 32B | 核心（最多 3 个 32B 动态任务栈） |
| 8051_standard | 8051 | 4 | 128B | 32B | 核心+Mutex（最多 3 个 32B 动态任务栈） |
| 8051_ipc | 8051 | 8 | 128B | 32B | 核心+Queue+Event+Sem+Mutex（8 任务配置需外扩 XRAM，动态栈预算见配置注释） |
| 8051_full | 8051 | 8 | 256B | 48B | 全部（需外扩 XRAM） |
| 8051_stc89_prod | 8051 | 3 | 0B（静态 3×48B） | 48B | 核心+WDT+Idle Sleep，50Hz |
| stm32_minimal | STM32 | 8 | 256B | 128B | 核心 |
| stm32_standard | STM32 | 16 | 512B | 256B | 核心+Mutex |
| stm32_ipc | STM32 | 16 | 1024B | 256B | 核心+Queue+Event+Sem+Mutex |
| stm32_full | STM32 | 32 | 2048B | 512B | 全部 |

### 5.3 条件编译机制

所有可选模块的源文件使用 `#if HAL_USE_*` 条件编译：

```c
// src/rtos/queue.c
#include "kernel.h"
#include "rtos/queue.h"

#if HAL_USE_QUEUE
// ... queue implementation ...
#endif /* HAL_USE_QUEUE */
```

这种方式的优势：
- 无需修改 `platformio.ini` 的 `build_src_filter`
- 未启用的模块编译为空文件，不占用 Flash
- 头文件通过 `rtos.h` 中的 `#if` 自动裁剪

### 5.4 自定义配置

创建自定义配置文件：

```bash
# 从现有预设复制
cp configs/8051_standard.conf configs/my_app.conf

# 编辑参数
# HAL_FOSC=11059200
# HAL_TICK_HZ=500
# HAL_USE_QUEUE=1
# ...

# 应用配置
./scripts/kconfig.sh apply -f configs/my_app.conf
```

---

## 6. HAL 层设计

### 6.1 目录结构

```
include/hal/
├── hal.h              # HAL 主入口（自动检测编译器）
├── hal_config.h       # 集中配置
├── hal_types.h        # 统一类型定义
├── hal_gpio.h         # GPIO 操作宏
├── hal_sdcc_8051.h    # SDCC 8051 参考实现
├── hal_keil_8051.h    # Keil C51 参考实现
├── hal_iar_8051.h     # IAR 8051 参考实现
├── hal_stm32.h        # STM32 (Cortex-M) 参考实现
└── hal_host.h         # Host/x86 测试实现

src/hal/
├── context_sdcc_8051.c # SDCC 8051 上下文切换实现
├── context_keil_8051.c # Keil C51 上下文切换实现
├── context_iar_8051.c  # IAR 8051 上下文切换实现
└── context_stm32.c     # STM32 (Cortex-M) PendSV 上下文切换

test/
└── context_host.c      # Host 测试上下文与 tick 模拟实现
```

### 6.2 自动编译器检测

```c
#if defined(HOST_TEST)
    #include "hal/hal_host.h"
#elif defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
#elif defined(__ARMCC_VERSION) || defined(STM32F103xB) || defined(STM32F407xx) || defined(USE_HAL_DRIVER)
    #include "hal/hal_stm32.h"
#else
    #error "Unknown platform: define HOST_TEST, an 8051 compiler macro, or STM32 device macros"
#endif
```

### 6.3 抽象内容

| 抽象项 | 宏/函数 | 说明 |
|--------|---------|------|
| 编译器关键字 | HAL_XDATA, HAL_CODE | 内存空间修饰符 |
| 类型定义 | hal_u8, hal_u16, hal_u32 | 统一整数类型 |
| 临界区 | HAL_ENTER_CRITICAL() | 中断开关 |
| 定时器 | HAL_TIMER0_HIGH/LOW() | 重载值计算 |
| GPIO | HAL_PORT_SET/READ() | 端口操作 |
| 看门狗 | HAL_WDT_FEED() | 喂狗操作 |
| 电源 | HAL_ENTER_IDLE() | 空闲模式 |
| **上下文切换** | hal_context_save/restore/switch() | 寄存器保存/恢复 |

---

## 8. Host-based 测试

### 8.1 测试架构

Host-based 测试在 x86/Linux 上运行，无需任何硬件或模拟器。通过 `hal_host.h` 提供硬件相关的 stub 实现，使所有 RTOS 模块可以编译并在主机上运行。

```
┌──────────────────────────────────────────┐
│           test/test_rtos.c               │
│  120 unit + 26 integration cases         │
│  default: 145 cases / 761 asserts        │
│  minimal: 144 cases / 734 asserts        │
│  daemon:  146 cases / 797 asserts        │
├──────────────────────────────────────────┤
│         test/test_runner.h/c             │
│        (TEST_ASSERT, test_report)        │
├──────────────────────────────────────────┤
│         test/context_host.c              │
│ (host_test_tick, scheduler stub, 11B     │
│  simulated frame; not real switch)       │
├──────────────────────────────────────────┤
│           RTOS Modules (src/rtos/)       │
│  kernel, memory, timer, mutex, sem,      │
│  event, queue, software_timer            │
├──────────────────────────────────────────┤
│         include/hal/hal_host.h           │
│  (stub types, no-op critical sections)   │
└──────────────────────────────────────────┘
```

### 8.2 模拟机制

| 硬件功能 | Host 模拟方式 |
|----------|--------------|
| 系统节拍 | `host_test_tick()` 手动递增 `system_ticks` |
| 上下文切换 | `hal_context_switch()` 直接调用 `scheduler()`，不保存/恢复真实 CPU 寄存器 |
| 栈初始化 | `hal_context_init_stack_slot()` 校验槽位/大小并写入 11B 模拟帧，返回状态码 |
| 临界区 | `HAL_ENTER_CRITICAL()` 空操作 (单线程) |
| 定时器 | `sw_timer_process()` 通过 `host_test_tick()` 触发 |

### 8.3 测试覆盖

```bash
bash scripts/run_host_tests.sh
```

output示例:
```
  Total:  761
  Passed: 761
  Failed: 0
```

CI 在 Host 测试前还会执行 `scripts/check_static_analysis.sh`（cppcheck
`warning/performance/portability` + 严格 GCC `-Wconversion/-Wsign-conversion/
-Wcast-qual/-Wpedantic/-Werror` 编译检查生产源与 `hal_gpio` 宏/内联函数）以及
`scripts/check_8051_context_order.sh`（8051 汇编退出顺序检查）。

注意：Host 测试验证调度/状态机/IPC 逻辑与模拟栈帧，不替代真实 8051 指令/寄存器切换或真机验证。

---

## 9. 配置矩阵

| 宏 | 默认值 (`8051_standard`) | 说明 |
|----|--------|------|
| HAL_FOSC | 11059200UL | 系统时钟 |
| HAL_TICK_HZ | 100 | 系统节拍频率 |
| HAL_MAX_TASKS | 4 | 最大任务数 |
| HAL_MEM_POOL_SIZE | 128 | 内存池大小（最多容纳 3 个 32B 动态任务栈） |
| HAL_STACK_SIZE | 32 | 任务栈大小 |
| HAL_TIME_SLICE | 0 | 时间片长度 (ticks)，0=禁用 tick 时间片 |

---

## 10. 已知限制

| 限制 | 说明 | 影响 |
|------|------|------|
| 无栈保护 | 无硬件栈溢出检测 | 需合理设置栈大小 (可用 canary 软件检测；手工检查，非自动) |
| Flash 限制 | 8KB Flash 限制功能扩展 | 需通过 hal_config.h 按需启用模块 |
| 单地址空间 | 8051 无 MPU/MMU | 无内存保护，任务可互相干扰 |
| 8051 共享 IDATA 栈 | 上下文切换依赖 bank 0 与 IDATA 快照；切换前清 EA，全部 POP 完成后紧邻 `RET` 恢复 EA | 业务任务须在 EA=1 且在临界区外调用 `task_yield()`，中断不得切换寄存器 bank |
| Keil/IAR 端口 | 仅 mock 语法/汇编配对检查 | Experimental，未在商业编译器/真机验证 |
| Host 测试桩 | 不执行真实寄存器切换 | 需配合 uCsim 冒烟与真机/目标验证 |
| 无独立 idle 任务 | 全阻塞依赖 8051 idle-wait 循环；STM32 有静态 idle 栈兜底但不会恢复应用任务 | 必须至少保留一个可运行任务；删除最后一个任务/全阻塞后应用无法推进 |
| 同步唤醒与轮询 | mutex/sem/queue 按有效优先级唤醒且唤醒后重试，非严格 FIFO，可插队/饥饿；`HAL_USE_WAIT_QUEUE=0` 每 tick 轮询 | 不保证唤醒顺序/无饥饿；裁剪模式延迟与 CPU 开销更高 |
| 事件组广播 | 一次 set 唤醒所有满足者并共享命中位，统一清位一次 | 多等待者会同时消费同一事件；非独占队列语义 |
| 定时器 daemon 积压 | 每槽每次 `dispatch` 最多 1 个 pending，上限 255；每批最多 `HAL_TIMER_DAEMON_BATCH_ROUNDS` 轮，仍有积压则延时 1 tick 让出 CPU | 高频/长时间不调度会延迟回调但不会以满优先级永久饿死低优先级任务；非 daemon 回调运行在 ISR 上下文 |
| 内存池预算 | `8051_standard` 128B 池只能容纳 3 个 32B 动态栈；`mem_free` 用差值范围检查避免 16 位回绕，`mem_available` 饱和加 | 第 4 个动态任务需扩池或外扩 XRAM；损坏元数据仍需上层防护 |
| 16 位地址/长度 | 8051 `task_sp_len` 为 8 位（快照上限 255B）；指针/大小受 `hal_size_t` 限制 | 栈/池尺寸须满足配置与预算，真机压力验证不可省略 |
| Pulse/外部模拟器记录 | 仓库无对应脚本或可复现日志 | 不计入自动化验证，需真机/自行复现 |

---

## 11. 改进路线

| 阶段 | 改进项 | 难度 | 状态 |
|------|--------|------|------|
| P0 | 抢占式上下文切换 (Timer ISR) | 高 | ✅ 已完成 |
| P1 | 环形缓冲区内存分配器 | 中 | ✅ 已完成 |
| P1 | 栈溢出检测 (canary) | 低 | ✅ 已完成 |
| P2 | 互斥量 (Mutex) | 中 | ✅ 已完成 |
| P2 | STM32 HAL 实现 | 中 | ✅ 已完成 |
| P3 | 软件定时器 | 高 | ✅ 已完成 |
| P4 | Host-based 单元测试 | 中 | ✅ 已完成 |
| P4 | 同优先级轮转调度 | 低 | ✅ 已完成 |
| P4 | TCB stack_base 修复 | 低 | ✅ 已完成 |
| P4 | 时间片轮转调度 (Time-Slice) | 中 | ✅ 已完成 |
| P5 | 完整 IPC 模块 (Queue/Event/Semaphore) | 中 | ✅ 已完成 |
