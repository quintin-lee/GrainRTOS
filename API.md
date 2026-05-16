# MiniRTOS API 参考手册

## 目录

- [内核初始化](#内核初始化)
- [任务管理](#任务管理)
- [调度器](#调度器)
- [定时器](#定时器)
- [内存管理](#内存管理)
- [消息队列](#消息队列)
- [事件标志组](#事件标志组)
- [信号量](#信号量)
- [工具函数](#工具函数)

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
unsigned char task_create(
    task_func_t task_func,
    unsigned char priority,
    unsigned int stack_size
);
```

创建新任务。

| 参数 | 说明 |
|------|------|
| task_func | 任务函数指针 |
| priority | 优先级 (PRIORITY_HIGH=0, PRIORITY_NORMAL=1, PRIORITY_LOW=2, PRIORITY_IDLE=3) |
| stack_size | 栈大小 (字节) |

**返回值:** 任务 ID (0~MAX_TASKS-1)，失败返回 0xFF (无空闲槽) 或 0xFE (内存不足)

### task_suspend

```c
void task_suspend(unsigned char task_id);
```

挂起指定任务。挂起的任务不会被调度。

### task_resume

```c
void task_resume(unsigned char task_id);
```

恢复挂起的任务，状态变为 READY。

### task_delete

```c
void task_delete(unsigned char task_id);
```

删除任务并释放其栈内存。

### task_delay

```c
void task_delay(unsigned char ticks);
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
unsigned char task_set_priority(
    unsigned char task_id,
    unsigned char priority
);
```

运行时修改任务优先级。

**返回值:** 旧优先级，失败返回 0xFF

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

## 定时器

### get_tick_count

```c
unsigned long get_tick_count(void);
```

获取当前系统节拍计数器值。

**返回值:** 自启动以来的 tick 数

### system_ticks

```c
extern volatile unsigned long system_ticks;
```

全局系统节拍计数器，Timer0 中断中递增。

---

## 内存管理

### mem_init

```c
void mem_init(
    unsigned char __xdata * mem_pool,
    unsigned int pool_size
);
```

初始化内存池。

### mem_alloc

```c
void * mem_alloc(unsigned int size);
```

从内存池分配内存 (bump allocator)。

**返回值:** 分配地址，失败返回 NULL

### mem_free

```c
void mem_free(void * ptr);
```

释放内存。仅支持 LIFO 模式 (释放最后分配的块)。

---

## 消息队列

### queue_init

```c
void queue_init(
    queue_t __xdata * queue,
    unsigned char __xdata * buffer,
    unsigned char size
);
```

初始化消息队列。size 必须为 2 的幂 (2, 4, 8, 16...)。

### queue_send

```c
unsigned char queue_send(
    queue_t __xdata * queue,
    unsigned char data
);
```

发送数据到队列。

**返回值:** 1=成功，0=队列满

### queue_receive

```c
unsigned char queue_receive(
    queue_t __xdata * queue,
    unsigned char * data
);
```

从队列接收数据。

**返回值:** 1=成功，0=队列空

### queue_send_timeout

```c
unsigned char queue_send_timeout(
    queue_t __xdata * queue,
    unsigned char data,
    unsigned char timeout_ticks
);
```

发送数据，超时则放弃。

### queue_receive_timeout

```c
unsigned char queue_receive_timeout(
    queue_t __xdata * queue,
    unsigned char * data,
    unsigned char timeout_ticks
);
```

接收数据，超时则放弃。

### queue_empty / queue_full / queue_count

```c
unsigned char queue_empty(queue_t __xdata * queue);
unsigned char queue_full(queue_t __xdata * queue);
unsigned char queue_count(queue_t __xdata * queue);
```

查询队列状态。

---

## 事件标志组

### event_group_init

```c
void event_group_init(event_group_t __xdata * eg);
```

初始化事件标志组，清零所有标志位。

### event_group_set

```c
void event_group_set(
    event_group_t __xdata * eg,
    unsigned char flags
);
```

置位事件标志。自动唤醒等待这些标志的任务。

### event_group_clear

```c
void event_group_clear(
    event_group_t __xdata * eg,
    unsigned char flags
);
```

清除事件标志。

### event_group_wait

```c
unsigned char event_group_wait(
    event_group_t __xdata * eg,
    unsigned char flags,
    unsigned char wait_all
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
unsigned char event_group_wait_timeout(
    event_group_t __xdata * eg,
    unsigned char flags,
    unsigned char wait_all,
    unsigned char timeout_ticks
);
```

等待事件标志，超时则返回。

**返回值:** WAIT_OK (成功) 或 WAIT_TIMEOUT (超时)

---

## 信号量

### sem_init

```c
void sem_init(
    semaphore_t __xdata * sem,
    unsigned char initial,
    unsigned char max
);
```

初始化信号量。

### sem_take

```c
unsigned char sem_take(semaphore_t __xdata * sem);
```

获取信号量 (计数减 1)。

**返回值:** 1=成功，0=计数为 0

### sem_give

```c
unsigned char sem_give(semaphore_t __xdata * sem);
```

释放信号量 (计数加 1)。

**返回值:** 1=成功，0=已达最大值

### sem_take_timeout

```c
unsigned char sem_take_timeout(
    semaphore_t __xdata * sem,
    unsigned char timeout_ticks
);
```

获取信号量，超时则放弃。

### sem_count

```c
unsigned char sem_count(semaphore_t __xdata * sem);
```

获取当前信号量计数值。

---

## 工具函数

### get_task_state

```c
unsigned char get_task_state(unsigned char task_id);
```

获取任务当前状态。

### get_num_tasks

```c
unsigned char get_num_tasks(void);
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
| PRIORITY_HIGH | 0 | 最高优先级 |
| PRIORITY_NORMAL | 1 | 普通优先级 |
| PRIORITY_LOW | 2 | 低优先级 |
| PRIORITY_IDLE | 3 | 空闲优先级 |

### 事件等待模式

| 常量 | 值 | 说明 |
|------|-----|------|
| EVENT_WAIT_ANY | 0 | 任意标志位满足即唤醒 |
| EVENT_WAIT_ALL | 1 | 所有标志位都满足才唤醒 |

### 等待结果

| 常量 | 值 | 说明 |
|------|-----|------|
| WAIT_OK | 0 | 等待成功 |
| WAIT_TIMEOUT | 1 | 等待超时 |
| WAIT_DELETED | 2 | 等待对象被删除 |
