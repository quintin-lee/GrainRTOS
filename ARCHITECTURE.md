# 架构设计文档

## 1. 概述

本 RTOS 是为 8051 微控制器设计的协作式多任务内核，在资源极度受限的环境下（256B RAM）提供任务调度、任务间同步通信和事件驱动能力。

### 设计目标

- **最小资源占用** — 适配 8051 的片上 RAM 和外扩 RAM 限制
- **确定性调度** — 固定优先级的可预期调度行为
- **模块化** — 内核、内存管理、通信、事件机制彼此独立

---

## 2. 系统架构

```
┌─────────────────────────────────────────────┐
│               Application Layer              │
│         (main.c, examples/basic_usage.c)     │
├─────────────────────────────────────────────┤
│              Kernel Services                 │
│  ┌──────────┐  ┌──────────┐  ┌───────────┐  │
│  │  Task    │  │  Memory  │  │  Event    │  │
│  │ Manager  │  │ Manager  │  │   Group   │  │
│  └────┬─────┘  └──────────┘  └───────────┘  │
│       │               │                     │
│  ┌────┴─────┐  ┌──────┴──────┐              │
│  │ Scheduler │  │   Queue    │              │
│  └──────────┘  └─────────────┘              │
├─────────────────────────────────────────────┤
│            Hardware Abstraction               │
│         (8052.h, __xdata, sfr)               │
├─────────────────────────────────────────────┤
│            STC89C52RC Hardware                │
│      (Timer, UART, GPIO, Interrupt)          │
└─────────────────────────────────────────────┘
```

---

## 3. 核心模块设计

### 3.1 任务管理器 (Task Manager)

文件: `src/rtos.c:1-84`

#### 任务控制块 (TCB)

```c
typedef struct {
    unsigned char id;                      // 任务 ID (0~MAX_TASKS-1)
    unsigned char state;                   // 当前状态
    unsigned char priority;                // 优先级 (0=最高, 2=最低)
    unsigned int delay_ticks;              // 剩余延时 ticks
    event_group_t __xdata * wait_eg;       // 等待的事件组
    unsigned char wait_eg_flags;           // 等待的事件掩码
    unsigned char wait_eg_mode;            // EVENT_WAIT_ANY / EVENT_WAIT_ALL
    unsigned char __xdata * stack_ptr;     // 栈指针
    unsigned int stack_size;               // 栈大小
    void (*task_func)(void);               // 任务函数入口
} tcb_t;
```

单个 TCB 占用 **16 字节** (xdata)，8 个任务共 **128 字节**。

#### 任务状态机

```
                    ┌──────────┐
         ┌────────►│  READY   │◄──────────┐
         │         └────┬─────┘           │
         │              │ start_rtos()    │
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

- **WAIT TIME**: 由 `start_rtos()` 主循环递减 `delay_ticks`，归零后自动恢复 READY
- **EVENT WAIT**: 由 `event_group_set()` 检查条件，满足后直接恢复 READY
- 调度器主循环跳过事件等待中的任务（不递减 ticks）

#### 关键设计决策

- **TCB 数组静态分配于 xdata** — 避免占用内部 RAM (DSEG)
- **内存池统一管理栈空间** — 任务栈由 `mem_alloc` 从内存池分配，无需用户预声明
- **任务数量上限 8** — 受 xdata 空间约束 (16 × 8 = 128 bytes)

### 3.2 调度器 (Scheduler)

文件: `src/rtos.c:86-141`

#### 调度算法: 协作式优先级轮询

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

#### 调度策略

| 特性 | 说明 |
|------|------|
| 算法 | 固定优先级轮询 + 协作式放权 |
| 触发方式 | 任务函数返回后自动调度下一任务 |
| 延时等待 | `task_delay(n)` → WAITING，主循环递减计数 |
| 事件等待 | `event_group_wait()` → WAITING，由事件设置唤醒 |

### 3.3 内存管理器 (Memory Manager)

文件: `src/rtos.c:143-174`

#### 设计: 线性 bump allocator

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

#### 接口

| 函数 | 行为 |
|------|------|
| `mem_init(pool, size)` | 初始化 `mem_alloc_ptr = pool` |
| `mem_alloc(n)` | 从 `mem_alloc_ptr` 分配 n 字节 |
| `mem_free(ptr)` | 仅释放最后分配的块 (LIFO) |

### 3.4 消息队列 (Message Queue)

文件: `src/rtos.c:176-209`

#### 设计: 循环缓冲区 (Circular Buffer)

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

#### 特性

- 单字节消息元素
- O(1) 入队/出队
- 通过 `count` 区分满和空（无需浪费槽位）
- 非阻塞接口

### 3.5 事件标志组 (Event Group)

文件: `src/rtos.c:211-260`

#### 设计

```c
typedef struct {
    unsigned char flags;    // 8 个事件标志位
} event_group_t;
```

每个事件组仅 1 字节，最多 8 个独立事件位。等待信息存储在 TCB 中而非事件组中。

#### API

| 函数 | 行为 |
|------|------|
| `event_group_init(eg)` | 清零所有标志位 |
| `event_group_set(eg, flags)` | 置位指定标志，扫描任务表唤醒匹配的等待任务 |
| `event_group_clear(eg, flags)` | 清除指定标志 |
| `event_group_wait(eg, flags, mode)` | 检查标志，不满足则阻塞；返回触发标志位并自动清除 |

#### 唤醒逻辑

```
event_group_set(eg, FLAG_A):
  eg->flags |= FLAG_A
  for each task:
    if task.state == WAITING && task.wait_eg == eg:
      set = eg->flags & task.wait_eg_flags
      ok  = (task.wait_eg_mode == WAIT_ALL) ? (set == task.wait_eg_flags) : (set != 0)
      if ok:
        eg->flags &= ~set      // 自动清除已匹配的标志
        task.state = READY      // 唤醒任务
        task.wait_eg = NULL
```

#### 使用模式

```c
// 生产者
event_group_set(&eg, 0x01);

// 消费者（协作式调度）
void consumer(void) {
    unsigned char evt = event_group_wait(&eg, 0x01, EVENT_WAIT_ANY);
    if (evt) {
        // 处理事件...
    }
}
```

---

## 4. 任务生命周期

```
rtos_init()
    │
    ▼
task_create(func, prio, stack_size)
    │  └─ mem_alloc(stack_size)  ← 从内存池分配栈
    │  └─ 初始化 TCB，状态 → READY
    ▼
start_rtos()
    │  └─ 进入调度主循环
    ▼
┌───────────────────────────────┐
│ 调度主循环                      │
│  for each task:               │
│    ├─ WAITING(TIME):          │
│    │    delay_ticks-- → 0 → READY
│    ├─ WAITING(EVENT): skip    │
│    └─ READY: call task_func() │
│         ├─ task_delay(n) → WAIT_TIME
│         ├─ event_group_wait() → WAIT_EVENT
│         └─ return → READY     │
└───────────────────────────────┘
```

---

## 5. 数据流

### 任务间通信 (消息队列)

```
┌──────────┐   queue_send()   ┌────────────┐   queue_receive()   ┌──────────┐
│ producer │ ───────────────► │ msg_queue  │ ─────────────────► │ consumer │
│ task     │                  │ (循环缓冲区) │                    │ task     │
└──────────┘                  └────────────┘                    └──────────┘
```

### 事件驱动 (事件标志组)

```
┌──────────┐  event_group_set()  ┌────────────┐  event_group_wait()  ┌──────────┐
│ producer │ ──────────────────► │ button_evt │ ◄─────────────────── │ consumer │
│ task     │                     │  (8 bits)  │     (block if no)    │ task     │
└──────────┘                     └────────────┘                     └──────────┘
```

### 内存分配流

```
task_create() → mem_alloc(stack_size)
                      │
              mem_alloc_ptr += size
                      │
                返回分配基址 → stack_ptr
```

---

## 6. 配置矩阵

| 宏 | 值 | 说明 |
|----|----|------|
| `MAX_TASKS` | 8 | 最大任务数 |
| `STACK_SIZE` | 32 | 每个任务的栈大小 |
| `PRIORITY_HIGH` | 0 | 高优先级 |
| `PRIORITY_NORMAL` | 1 | 普通优先级 |
| `PRIORITY_LOW` | 2 | 低优先级 |
| xdata 空间 | 512 bytes | 外部 RAM 总大小 |
| 内存池 | 64 bytes | 可动态分配空间 |
| TCB 大小 | 16 bytes | 单个任务控制块 |
| 最大内存开销 | ~270 bytes | task_table + pool + queue + event |

---

## 7. 已知架构限制

### 7.1 缺少真正的上下文切换

调度器仅修改状态标志和顺序调用函数，未实现：
- `SP` 寄存器保存/恢复
- 寄存器组 (R0~R7) 切换
- PSW 保存/恢复
- PC 跳转

**影响**：所有任务按函数调用顺序串行执行，任务内局部变量必须在下次调用前用 `static` 保持。

### 7.2 缺少时钟中断驱动

没有实现定时器中断处理程序：
- 延时精度取决于调度主循环的迭代速度
- 没有时间片轮转
- 所有调度都是协作式（任务必须主动放权）

### 7.3 内存管理有限

- `mem_free()` 仅支持 LIFO 模式（释放最后分配的块）
- 无碎片整理

### 7.4 xdata 空间瓶颈

TCB 增加事件字段后，task_table (128 bytes) + memory_pool (64 bytes) + 队列/事件 (19 bytes) ≈ 211 bytes，剩余约 300 bytes 可分配。

---

## 8. 改进路线

| 阶段 | 改进项 | 难度 | 状态 |
|------|--------|------|------|
| P0 | 实现基于 SP 的上下文切换 (8051 软中断) | 高 | 待办 |
| P0 | 添加 Timer0 中断驱动调度 | 高 | 待办 |
| P1 | 协作式调度主循环 | 低 | ✓ 已完成 |
| P1 | 事件标志组驱动机制 | 中 | ✓ 已完成 |
| P2 | 扩展 xdata 或优化内存布局 | 中 | 待办 |
| P3 | 互斥量/信号量 | 中 | 待办 |

---

## 9. 参考资源

- [STC89C52RC 数据手册](https://www.stcmcudata.com/)
- SDCC (Small Device C Compiler) 手册
- μC/OS-II 事件标志组设计 (参考)
