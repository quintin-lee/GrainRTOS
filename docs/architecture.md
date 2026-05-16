# 架构设计

## 1. 概述

MiniRTOS 是为 8051 微控制器设计的**抢占式多任务内核**，通过硬件抽象层 (HAL) 实现跨平台移植。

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
    hal_u8 HAL_XDATA * stack_ptr;          // 栈指针
    hal_size_t stack_size;                 // 栈大小
    task_func_t task_func;                 // 任务函数入口
} tcb_t;                                   // 15 字节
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

**算法:** 固定优先级轮询 + 抢占式上下文切换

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

**抢占触发点:**
- Timer0 ISR 周期抢占 (10ms)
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

**设计:** 线性 bump allocator

```
初始化后:
┌────────────────────────────────┐
│  mem_pool (64 bytes)            │
│  mem_alloc_ptr ─► 全部可用      │
└────────────────────────────────┘

分配 2 次后 (2 × 32B):
┌──────────┬─────────────────────┐
│ allocated│  free               │
│  (64B)   │  (0B)               │
└──────────┴─────────────────────┘
           ▲
     mem_alloc_ptr
```

**限制:** 仅支持 LIFO 释放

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

### 3.8 上下文切换 (context_sdcc_8051.c)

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

## 4. HAL 层设计

### 4.1 目录结构

```
include/hal/
├── hal.h              # HAL 主入口（自动检测编译器）
├── hal_config.h       # 集中配置
├── hal_types.h        # 统一类型定义
├── hal_gpio.h         # GPIO 操作宏
├── hal_sdcc_8051.h    # SDCC 8051 参考实现
└── hal_keil_8051.h    # Keil C51 参考实现

src/hal/
└── context_sdcc_8051.c # SDCC 8051 上下文切换实现
```

### 4.2 自动编译器检测

```c
#if defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
#endif
```

### 4.3 抽象内容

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

## 5. 配置矩阵

| 宏 | 默认值 | 说明 |
|----|--------|------|
| HAL_FOSC | 11059200UL | 系统时钟 |
| HAL_TICK_HZ | 100 | 系统节拍频率 |
| HAL_MAX_TASKS | 4 | 最大任务数 |
| HAL_MEM_POOL_SIZE | 64 | 内存池大小 |
| HAL_STACK_SIZE | 32 | 任务栈大小 |

---

## 6. 已知限制

| 限制 | 说明 | 影响 |
|------|------|------|
| LIFO 内存释放 | mem_free 仅释放最后分配的块 | 需要谨慎管理内存生命周期 |
| 无栈保护 | 无栈溢出检测 | 需合理设置栈大小 |
| 同优先级轮询 | 同优先级任务按顺序执行 | 不支持时间片轮转 |
| Flash 限制 | 8KB Flash 限制功能扩展 | 需精简代码或使用更大芯片 |

---

## 7. 改进路线

| 阶段 | 改进项 | 难度 | 状态 |
|------|--------|------|------|
| P0 | 抢占式上下文切换 (Timer ISR) | 高 | ✅ 已完成 |
| P1 | 环形缓冲区内存分配器 | 中 | 待办 |
| P1 | 栈溢出检测 (canary) | 低 | 待办 |
| P2 | 互斥量 (Mutex) | 中 | 待办 |
| P2 | STM32 HAL 实现 | 中 | 待办 |
| P3 | 软件定时器 | 高 | 待办 |
