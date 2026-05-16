# API 参考手册

## 目录

- [内核初始化](#内核初始化)
- [任务管理](#任务管理)
- [调度器](#调度器)
- [上下文切换](#上下文切换)
- [定时器](#定时器)
- [内存管理](#内存管理)
- [消息队列](#消息队列)
- [事件标志组](#事件标志组)
- [信号量](#信号量)
- [互斥量](#互斥量)
- [软件定时器](#软件定时器)
- [工具函数](#工具函数)
- [常量定义](#常量定义)

---

## 内核初始化

### kernel_init

```c
void kernel_init(void);
```

初始化 RTOS 内核，重置所有任务控制块和全局状态。

**必须在所有其他 RTOS 函数调用前执行。**

---

## 任务管理

### task_create

```c
hal_task_id_t task_create(
    task_func_t task_func,
    hal_priority_t priority,
    hal_size_t stack_size
);
```

创建新任务。

| 参数 | 说明 |
|------|------|
| task_func | 任务函数指针 |
| priority | 优先级 (HAL_PRIORITY_HIGH=1, HAL_PRIORITY_NORMAL=2, HAL_PRIORITY_LOW=3, HAL_PRIORITY_IDLE=4) |
| stack_size | 栈大小 (字节) |

**返回值:** 任务 ID (0~MAX_TASKS-1)，失败返回 HAL_TASK_ID_INVALID

### task_suspend

```c
void task_suspend(hal_task_id_t task_id);
```

挂起指定任务。挂起的任务不会被调度。

### task_resume

```c
void task_resume(hal_task_id_t task_id);
```

恢复挂起的任务，状态变为 READY。

### task_delete

```c
void task_delete(hal_task_id_t task_id);
```

删除任务并释放其栈内存。

### task_delay

```c
void task_delay(hal_tick_t ticks);
```

当前任务延时。延时期间任务进入 WAITING 状态，让出 CPU。

| 参数 | 说明 |
|------|------|
| ticks | 延时系统节拍数 (1 tick = 10ms @ 100Hz) |

### task_yield

```c
void task_yield(void);
```

主动让出 CPU，触发调度器选择下一个就绪任务。

### task_set_priority

```c
hal_priority_t task_set_priority(
    hal_task_id_t task_id,
    hal_priority_t priority
);
```

运行时修改任务优先级。

**返回值:** 旧优先级

---

## 调度器

### scheduler

```c
void scheduler(void);
```

手动触发任务调度。选择最高优先级的就绪任务执行。

### start_rtos

```c
void start_rtos(void);
```

启动 RTOS 调度器。初始化 Timer0 并开启全局中断。

**此函数不会返回。**

---

## 上下文切换

上下文切换函数位于 HAL 层，由内核和定时器中断自动调用，通常不需要应用层直接调用。

**实现文件:**
- 8051: `src/hal/context_sdcc_8051.c`
- STM32: `src/hal/context_stm32.c`

### hal_context_save

```c
void hal_context_save(void);
```

保存当前任务的寄存器到栈。在中断上下文中调用，压栈 ACC, B, PSW, DPL, DPH, R0-R7。

**注意:** 此函数使用 `__naked` 属性，不包含函数入口/退出代码。

### hal_context_restore

```c
void hal_context_restore(void);
```

从栈恢复下一任务的寄存器。弹出 R7-R0, DPH, DPL, PSW, B, ACC。

**注意:** 此函数使用 `__naked` 属性，返回时直接跳转到恢复的 PC。

### hal_context_switch

```c
void hal_context_switch(void);
```

完整的上下文切换流程：
1. 保存当前栈指针到当前任务的 TCB
2. 调用 `scheduler()` 选择下一任务
3. 加载下一任务的栈指针到 SP
4. 调用 `hal_context_restore()` 恢复下一任务上下文

### hal_context_init_stack

```c
void hal_context_init_stack(
    hal_u8 HAL_XDATA * stack,
    hal_size_t stack_size,
    hal_func_ptr_t task_func
);
```

初始化任务栈帧，设置返回地址为 `task_func`。在 `task_create()` 中调用。

| 参数 | 说明 |
|------|------|
| stack | 任务栈缓冲区起始地址 |
| stack_size | 栈缓冲区大小 (字节) |
| task_func | 任务函数入口地址 |

---

## 定时器

### get_tick_count

```c
hal_tick_count_t get_tick_count(void);
```

获取当前系统节拍计数器值。

**返回值:** 自启动以来的 tick 数

### system_ticks

```c
extern volatile hal_tick_count_t system_ticks;
```

全局系统节拍计数器，Timer0 中断中递增。

---

## 内存管理

内存管理使用环形缓冲区分配器 (First-Fit)，支持任意顺序释放和自动合并相邻空闲块。

### mem_init

```c
void mem_init(
    hal_u8 HAL_XDATA * mem_pool,
    hal_size_t pool_size
);
```

初始化内存池，创建初始空闲块。

### mem_alloc

```c
hal_ptr_t mem_alloc(hal_size_t size);
```

从内存池分配内存。使用 First-Fit 算法查找第一个足够大的空闲块，必要时分割块。

**返回值:** 分配地址，失败返回 HAL_NULL

### mem_free

```c
void mem_free(hal_ptr_t ptr);
```

释放内存。支持任意顺序释放，自动合并相邻空闲块以减少碎片。

### mem_available

```c
hal_size_t mem_available(void);
```

获取当前可用内存总量 (所有空闲块大小之和)。

**返回值:** 可用字节数

### mem_init_stack_canary

```c
void mem_init_stack_canary(
    hal_u8 HAL_XDATA * stack,
    hal_size_t stack_size
);
```

在任务栈中填充 canary 值 (0xA5)。需启用 `HAL_USE_STACK_CANARY`。

### mem_check_stack_canary

```c
hal_u8 mem_check_stack_canary(
    hal_u8 HAL_XDATA * stack,
    hal_size_t stack_size
);
```

检查任务栈 canary 是否完整，检测栈溢出。

**返回值:** 1=栈正常，0=检测到溢出

---

## 消息队列

### queue_init

```c
void queue_init(
    queue_t HAL_XDATA * queue,
    hal_u8 HAL_XDATA * buffer,
    hal_u8 size
);
```

初始化消息队列。size 必须为 2 的幂 (2, 4, 8, 16...)。

### queue_send

```c
hal_u8 queue_send(
    queue_t HAL_XDATA * queue,
    hal_u8 data
);
```

发送数据到队列。

**返回值:** 1=成功，0=队列满

### queue_receive

```c
hal_u8 queue_receive(
    queue_t HAL_XDATA * queue,
    hal_u8 * data
);
```

从队列接收数据。

**返回值:** 1=成功，0=队列空

### queue_send_timeout

```c
hal_u8 queue_send_timeout(
    queue_t HAL_XDATA * queue,
    hal_u8 data,
    hal_tick_t timeout_ticks
);
```

发送数据，超时则放弃。

### queue_receive_timeout

```c
hal_u8 queue_receive_timeout(
    queue_t HAL_XDATA * queue,
    hal_u8 * data,
    hal_tick_t timeout_ticks
);
```

接收数据，超时则放弃。

### queue_empty / queue_full / queue_count

```c
hal_u8 queue_empty(queue_t HAL_XDATA * queue);
hal_u8 queue_full(queue_t HAL_XDATA * queue);
hal_u8 queue_count(queue_t HAL_XDATA * queue);
```

查询队列状态。

---

## 事件标志组

### event_group_init

```c
void event_group_init(event_group_t HAL_XDATA * eg);
```

初始化事件标志组，清零所有标志位。

### event_group_set

```c
void event_group_set(
    event_group_t HAL_XDATA * eg,
    hal_u8 flags
);
```

置位事件标志。自动唤醒等待这些标志的任务。

### event_group_clear

```c
void event_group_clear(
    event_group_t HAL_XDATA * eg,
    hal_u8 flags
);
```

清除事件标志。

### event_group_wait

```c
hal_u8 event_group_wait(
    event_group_t HAL_XDATA * eg,
    hal_u8 flags,
    hal_u8 wait_all
);
```

等待事件标志。满足条件时自动清除并返回触发的标志。

| 参数 | 说明 |
|------|------|
| flags | 等待的标志位掩码 |
| wait_all | EVENT_WAIT_ANY (任意一个) 或 EVENT_WAIT_ALL (全部) |

**返回值:** 触发的标志位，0 表示未满足

### event_group_wait_timeout

```c
hal_u8 event_group_wait_timeout(
    event_group_t HAL_XDATA * eg,
    hal_u8 flags,
    hal_u8 wait_all,
    hal_tick_t timeout_ticks
);
```

等待事件标志，超时则返回。

**返回值:** WAIT_OK (成功) 或 WAIT_TIMEOUT (超时)

---

## 信号量

### sem_init

```c
void sem_init(
    semaphore_t HAL_XDATA * sem,
    hal_u8 initial,
    hal_u8 max
);
```

初始化信号量。

### sem_take

```c
hal_u8 sem_take(semaphore_t HAL_XDATA * sem);
```

获取信号量 (计数减 1)。

**返回值:** 1=成功，0=计数为 0

### sem_give

```c
hal_u8 sem_give(semaphore_t HAL_XDATA * sem);
```

释放信号量 (计数加 1)。

**返回值:** 1=成功，0=已达最大值

### sem_take_timeout

```c
hal_u8 sem_take_timeout(
    semaphore_t HAL_XDATA * sem,
    hal_tick_t timeout_ticks
);
```

获取信号量，超时则放弃。

### sem_count

```c
hal_u8 sem_count(semaphore_t HAL_XDATA * sem);
```

获取当前信号量计数值。

---

## 互斥量

互斥量 (Mutex) 提供带优先级继承的互斥锁，防止优先级反转问题。

**需要启用:** `#define HAL_USE_MUTEX 1` (在 `hal_config.h` 中)

### mutex_init

```c
void mutex_init(mutex_t HAL_XDATA * mtx);
```

初始化互斥量为未锁定状态。

| 参数 | 说明 |
|------|------|
| mtx | 互斥量指针 |

### mutex_take

```c
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx);
```

尝试获取互斥量 (非阻塞)。如果互斥量已被其他任务持有，会触发优先级继承——临时提升持有者任务的优先级到当前任务的级别。

**返回值:** 1=成功，0=已被其他任务持有

### mutex_take_timeout

```c
hal_u8 mutex_take_timeout(
    mutex_t HAL_XDATA * mtx,
    hal_tick_t timeout_ticks
);
```

尝试获取互斥量，超时则放弃。内部通过轮询方式实现，每次失败后延时 1 tick。

**返回值:** WAIT_OK (成功) 或 WAIT_TIMEOUT (超时)

### mutex_give

```c
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx);
```

释放互斥量。仅持有者任务可以释放。释放后恢复持有者任务的原始优先级。

**返回值:** 1=成功，0=当前任务不是持有者

### mutex_is_locked

```c
hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx);
```

查询互斥量是否被锁定。

**返回值:** 1=已锁定，0=未锁定

### mutex_get_owner

```c
hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx);
```

获取当前持有互斥量的任务 ID。

**返回值:** 任务 ID，未锁定时返回 HAL_TASK_ID_INVALID

---

## 软件定时器

软件定时器基于系统节拍运行，支持单次和周期模式。

**需要启用:** `#define HAL_USE_SOFTWARE_TIMER 1` (在 `hal_config.h` 中)

### sw_timer_init

```c
void sw_timer_init(void);
```

初始化软件定时器模块，重置所有定时器槽位。

### sw_timer_create

```c
hal_u8 sw_timer_create(
    hal_tick_t interval,
    hal_u8 mode,
    timer_callback_t callback
);
```

创建并启动一个软件定时器。

| 参数 | 说明 |
|------|------|
| interval | 定时器间隔 (tick 数) |
| mode | TIMER_MODE_ONE_SHOT (单次) 或 TIMER_MODE_PERIODIC (周期) |
| callback | 定时器到期时的回调函数 |

**返回值:** 定时器 ID (0~SOFTWARE_TIMER_MAX-1)，失败返回 HAL_TASK_ID_INVALID

### sw_timer_start

```c
void sw_timer_start(hal_u8 timer_id);
```

启动或重启指定定时器，重置剩余时间为间隔值。

### sw_timer_stop

```c
void sw_timer_stop(hal_u8 timer_id);
```

停止指定定时器，状态变为 EXPIRED。

### sw_timer_delete

```c
void sw_timer_delete(hal_u8 timer_id);
```

删除指定定时器，释放槽位供新定时器使用。

### sw_timer_get_state

```c
hal_u8 sw_timer_get_state(hal_u8 timer_id);
```

获取定时器当前状态。

**返回值:** TIMER_STATE_UNUSED / TIMER_STATE_RUNNING / TIMER_STATE_EXPIRED

### sw_timer_get_remaining

```c
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id);
```

获取定时器剩余 tick 数。

### sw_timer_process

```c
void sw_timer_process(void);
```

处理所有软件定时器。在系统 tick ISR 中自动调用，或手动调用。

递减运行中定时器的剩余时间，到期时执行回调函数。

---

## 工具函数

### get_task_state

```c
hal_u8 get_task_state(hal_task_id_t task_id);
```

获取任务当前状态。

### get_num_tasks

```c
hal_u8 get_num_tasks(void);
```

获取已创建的任务数量。

---

## 常量定义

### 任务状态

| 常量 | 值 | 说明 |
|------|-----|------|
| TASK_READY | 0 | 就绪，可调度 |
| TASK_RUNNING | 1 | 正在执行 |
| TASK_WAITING | 2 | 等待延时或事件 |
| TASK_SUSPENDED | 3 | 被挂起 |
| TASK_DELETED | 4 | 已删除 |

### 优先级

| 常量 | 值 | 说明 |
|------|-----|------|
| HAL_PRIORITY_HIGHEST | 0 | 最高优先级 |
| HAL_PRIORITY_HIGH | 1 | 高优先级 |
| HAL_PRIORITY_NORMAL | 2 | 普通优先级 |
| HAL_PRIORITY_LOW | 3 | 低优先级 |
| HAL_PRIORITY_IDLE | 4 | 空闲优先级 |

### 事件等待模式

| 常量 | 值 | 说明 |
|------|-----|------|
| EVENT_WAIT_ANY | 0 | 任意标志位满足即唤醒 |
| EVENT_WAIT_ALL | 1 | 所有标志位都满足才唤醒 |

### 等待结果

| 常量 | 值 | 说明 |
|------|-----|------|
| WAIT_OK | HAL_OK | 等待成功 |
| WAIT_TIMEOUT | HAL_TIMEOUT | 等待超时 |
| WAIT_DELETED | HAL_NO_DATA | 等待对象被删除 |

### HAL 状态码

| 常量 | 值 | 说明 |
|------|-----|------|
| HAL_OK | 0x00 | 操作成功 |
| HAL_ERROR | 0x01 | 操作失败 |
| HAL_BUSY | 0x02 | 资源忙 |
| HAL_TIMEOUT | 0x03 | 超时 |
| HAL_NO_DATA | 0x04 | 无数据 |
| HAL_INVALID_PARAM | 0x05 | 无效参数 |
| HAL_NO_MEMORY | 0x06 | 内存不足 |
