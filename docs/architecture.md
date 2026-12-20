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
    hal_u8 HAL_XDATA * stack_ptr;          // 当前栈指针 (运行时变化)
    hal_u8 HAL_XDATA * stack_base;         // 原始分配地址 (用于 mem_free)
    hal_size_t stack_size;                 // 栈大小
    task_func_t task_func;                 // 任务函数入口
} tcb_t;
```

> **stack_ptr vs stack_base:** `stack_ptr` 指向任务当前栈顶，在任务运行过程中会变化；`stack_base` 保存 `mem_alloc()` 返回的原始指针，仅在 `task_delete()` 中用于正确释放内存。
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
  timer0_init() → EA=1 → 加载首个任务栈 → hal_context_restore()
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

**HAL_TIME_SLICE 配置:**

在 `hal_config.h` 中配置时间片长度:

```c
#define HAL_TIME_SLICE  5  // 5 ticks = 50ms @ 100Hz
```

| 值 | 行为 |
|----|------|
| `> 0` | 启用时间片轮转，同优先级任务每 N ticks 轮转一次 |
| `= 0` | 禁用时间片，纯优先级调度 (同优先级任务仅在阻塞时切换) |

默认值 5 ticks 在 100Hz 系统节拍下等于 50ms，适合大多数 8051 应用场景。
对于实时性要求更高的场景可减小该值；对于希望减少上下文切换开销的场景可增大该值。

**抢占触发点:**
- Timer0 ISR 周期抢占 (10ms)
- Timer0 ISR 时间片耗尽抢占 (50ms 默认)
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

### 3.6 事件标志组 (event.c)

每个事件组 1 字节，8 个独立事件位。唤醒信息存储在 TCB 中。

唤醒逻辑：
```
event_group_set(eg, FLAG_A):
  eg->flags |= FLAG_A
  for each task:
    if task.state == WAITING && task.wait_eg == eg:
      set = eg->flags & task.wait_eg_flags
      ok  = (mode == WAIT_ALL) ? (set == flags) : (set != 0)
      if ok:
        eg->flags &= ~set      // 自动清除
        task.state = READY
        task.wait_eg = NULL
```

### 3.7 信号量 (semaphore.c)

计数信号量，支持超时等待。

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
          callback()
          if PERIODIC: remaining = interval
          else: state = EXPIRED
```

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

**位置:** `src/hal/context_sdcc_8051.c`

上下文切换代码已移至 HAL 层，实现芯片相关的寄存器保存/恢复逻辑。

#### 上下文帧格式 (13 字节)

```
中断发生时硬件自动压栈:
  [SP+0]  PCH (PC 高字节)
  [SP+1]  PCL (PC 低字节)
  [SP+2]  PSW

软件保存的寄存器 (hal_context_save):
  [SP+3]  ACC
  [SP+4]  B
  [SP+5]  PSW
  [SP+6]  DPL
  [SP+7]  DPH
  [SP+8]  R0
  [SP+9]  R1
  [SP+10] R2
  [SP+11] R3
  [SP+12] R4
  [SP+13] R5
  [SP+14] R6
  [SP+15] R7
```

#### API

| 函数 | 说明 |
|------|------|
| `hal_context_save()` | 保存当前任务寄存器到栈 (ISR 调用) |
| `hal_context_restore()` | 从栈恢复下一任务寄存器 |
| `hal_context_switch()` | 完整上下文切换流程 |
| `hal_context_init_stack()` | 初始化任务栈帧，设置返回地址 |

#### 切换流程

```
Timer0 ISR 触发:
  1. 硬件自动压栈 PC, PSW
  2. hal_context_save()    → 压栈 ACC, B, PSW, DPL, DPH, R0-R7
  3. hal_context_switch()  → 保存 SP, 调用 scheduler(), 加载新 SP
  4. hal_context_restore() → 弹栈 R7-R0, DPH, DPL, PSW, B, ACC
  5. RETI                  → 弹栈 PC, PSW，跳转到新任务
```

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
| 8051_minimal | 8051 | 4 | 64B | 32B | 核心 |
| 8051_standard | 8051 | 4 | 64B | 32B | 核心+Mutex |
| 8051_ipc | 8051 | 8 | 128B | 32B | 核心+Queue+Event+Sem+Mutex |
| 8051_full | 8051 | 8 | 256B | 48B | 全部 |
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
└── host_stubs.c        # Host 测试模拟实现 (tick, context switch)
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
#elif defined(__ARMCC_VERSION) || defined(__GNUC__)
    #include "hal/hal_stm32.h"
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
│         (40 test cases, 151 asserts)     │
├──────────────────────────────────────────┤
│         test/test_runner.h/c             │
│        (TEST_ASSERT, test_report)        │
├──────────────────────────────────────────┤
│         test/host_stubs.c                │
│  (host_test_tick, hal_context_switch)    │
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
| 上下文切换 | `hal_context_switch()` 直接调用 `scheduler()` |
| 栈初始化 | `hal_context_init_stack()` 空操作 |
| 临界区 | `HAL_ENTER_CRITICAL()` 空操作 (单线程) |
| 定时器 | `sw_timer_process()` 通过 `host_test_tick()` 触发 |

### 8.3 测试覆盖

```bash
bash scripts/run_host_tests.sh
```

输出示例:
```
  Total:  151
  Passed: 151
  Failed: 0
```

---

## 9. 配置矩阵

| 宏 | 默认值 | 说明 |
|----|--------|------|
| HAL_FOSC | 11059200UL | 系统时钟 |
| HAL_TICK_HZ | 100 | 系统节拍频率 |
| HAL_MAX_TASKS | 4 | 最大任务数 |
| HAL_MEM_POOL_SIZE | 64 | 内存池大小 |
| HAL_STACK_SIZE | 32 | 任务栈大小 |
| HAL_TIME_SLICE | 5 | 时间片长度 (ticks)，0=禁用 |

---

## 10. 已知限制

| 限制 | 说明 | 影响 |
|------|------|------|
| 无栈保护 | 无硬件栈溢出检测 | 需合理设置栈大小 (可用 canary 软件检测) |
| Flash 限制 | 8KB Flash 限制功能扩展 | 需通过 hal_config.h 按需启用模块 |
| 单地址空间 | 8051 无 MPU/MMU | 无内存保护，任务可互相干扰 |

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
