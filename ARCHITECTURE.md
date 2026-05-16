# 架构设计文档

## 1. 概述

MiniRTOS 是为 8051 微控制器设计的协作式多任务内核，在资源极度受限的环境下提供任务调度、任务间同步通信和事件驱动能力。

### 设计目标

- **最小资源占用** — 适配 8051 的片上 RAM 和外扩 RAM 限制
- **确定性调度** — 固定优先级的可预期调度行为
- **模块化** — 内核、内存管理、通信、事件机制彼此独立
- **可移植性** — 通过 HAL 层支持多编译器/芯片

---

## 2. 系统架构

```
┌─────────────────────────────────────────────┐
│               Application Layer              │
│         (main.c, examples/basic_usage.c)     │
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
│  │ hal_config │  │ hal_sdcc   │  │ hal_  │  │
│  │            │  │ _8051      │  │ keil  │  │
│  └────────────┘  └────────────┘  └───────┘  │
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
    unsigned char id;                      // 任务 ID
    unsigned char state;                   // 任务状态
    unsigned char priority;                // 优先级
    unsigned char delay_ticks;             // 延时计数
    event_group_t HAL_XDATA * wait_eg;     // 等待的事件组
    unsigned char wait_eg_flags;           // 等待的掩码
    unsigned char wait_eg_mode;            // 等待模式
    unsigned char HAL_XDATA * stack_ptr;   // 栈指针
    unsigned int stack_size;               // 栈大小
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

**算法:** 固定优先级轮询 + 协作式放权

```
start_rtos() 主循环:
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
  [ ][ ][ ][ ][ ][ ][ ][ ]

发送 3 个数据:
  front=0, rear=3, count=3
  [A][B][C][ ][ ][ ][ ][ ]

接收 2 个数据:
  front=2, rear=3, count=1
  [A][B][C][ ][ ][ ][ ][ ]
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

---

## 4. 内存布局

```
+-------------------+ 0x0000 (xdata)
|   内存池 (64B)     |   mem_pool
+-------------------+
| 任务1 栈 (32B)     |   task1_stack
+-------------------+
| 任务2 栈 (32B)     |   task2_stack
+-------------------+
| 任务3 栈 (32B)     |   task3_stack
+-------------------+
| 任务4 栈 (32B)     |   task4_stack
+-------------------+
| 消息队列缓冲 (4B)  |   queue_buffer
+-------------------+
|      空闲          |
+-------------------+ 0x0200 (xdata end)
```

**xdata 使用统计:**

| 项目 | 大小 |
|------|------|
| task_table (4 × 15B) | 60B |
| memory_pool | 64B |
| queue_buffer | 4B |
| 任务栈 (4 × 32B) | 128B |
| 全局变量 | ~10B |
| **合计** | **~266B / 512B** |

---

## 5. HAL 层设计

### 5.1 自动编译器检测

```c
#if defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
#endif
```

### 5.2 抽象内容

| 抽象项 | 宏/函数 | 说明 |
|--------|---------|------|
| 编译器关键字 | HAL_XDATA, HAL_CODE | 内存空间修饰符 |
| 临界区 | HAL_ENTER_CRITICAL() | 中断开关 |
| 定时器 | HAL_TIMER0_HIGH/LOW() | 重载值计算 |
| GPIO | HAL_PORT_SET/READ() | 端口操作 |
| 看门狗 | HAL_WDT_FEED() | 喂狗操作 |
| 电源 | HAL_ENTER_IDLE() | 空闲模式 |

---

## 6. 配置矩阵

| 宏 | 默认值 | 说明 |
|----|--------|------|
| HAL_FOSC | 11059200UL | 系统时钟 |
| HAL_TICK_HZ | 100 | 系统节拍频率 |
| HAL_MAX_TASKS | 4 | 最大任务数 |
| HAL_MEM_POOL_SIZE | 64 | 内存池大小 |
| HAL_STACK_SIZE | 32 | 任务栈大小 |

---

## 7. 已知限制

| 限制 | 说明 | 影响 |
|------|------|------|
| 协作式调度 | 任务必须主动让出 CPU | 不适合硬实时场景 |
| LIFO 内存释放 | mem_free 仅释放最后分配的块 | 需要谨慎管理内存生命周期 |
| 无栈保护 | 无栈溢出检测 | 需合理设置栈大小 |
| 单优先级抢占 | 同优先级任务按顺序执行 | 不支持时间片轮转 |

---

## 8. 改进路线

| 阶段 | 改进项 | 难度 | 状态 |
|------|--------|------|------|
| P0 | 抢占式上下文切换 (PendSV/Timer ISR) | 高 | 待办 |
| P1 | 环形缓冲区内存分配器 | 中 | 待办 |
| P1 | 栈溢出检测 (canary) | 低 | 待办 |
| P2 | 互斥量 (Mutex) | 中 | 待办 |
| P2 | STM32 HAL 实现 | 中 | 待办 |
| P3 | 软件定时器 | 高 | 待办 |
