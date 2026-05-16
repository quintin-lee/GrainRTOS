# Simple RTOS for 8051 Microcontrollers

这是一个针对8051微控制器家族设计的简单实时操作系统(RTOS)，实现了以下基本功能：

## 功能特性

### 1. 任务调度 (Task Scheduling)
- 支持多任务创建和管理
- 基于优先级的抢占式调度算法
- 三种任务状态：就绪、运行、等待、挂起
- 三种优先级：高、普通、低

### 2. 异步通信 (Asynchronous Communication)
- 消息队列机制用于任务间通信
- 支持数据的发送和接收操作
- 循环缓冲区实现队列存储

### 3. 内存管理 (Memory Management)
- 简单的动态内存分配
- 支持内存的申请和释放操作

## 使用方法

### 初始化
```c
// 初始化RTOS内核
rtos_init();

// 初始化内存管理器
mem_init(memory_pool, sizeof(memory_pool));

// 初始化消息队列
queue_init(&msg_queue, queue_buffer, sizeof(queue_buffer));
```

### 创建任务
```c
// 创建任务
task_create(my_task_function, PRIORITY_NORMAL, STACK_SIZE);
```

### 启动RTOS
```c
// 启动RTOS调度器
start_rtos();
```

## API 参考

### 核心函数
- `rtos_init()` - 初始化RTOS
- `task_create()` - 创建新任务
- `start_rtos()` - 启动RTOS调度器
- `scheduler()` - 手动触发任务调度

### 任务管理
- `task_suspend(task_id)` - 挂起指定任务
- `task_resume(task_id)` - 恢复指定任务
- `task_delay(ticks)` - 当前任务延时

### 内存管理
- `mem_init(mem_pool, pool_size)` - 初始化内存管理器
- `mem_alloc(size)` - 分配内存
- `mem_free(ptr)` - 释放内存

### 消息队列
- `queue_init(queue, buffer, size)` - 初始化队列
- `queue_send(queue, data)` - 发送数据到队列
- `queue_receive(queue, data)` - 从队列接收数据

## 注意事项

1. 由于8051架构的限制，此RTOS是一个简化的实现
2. 当前版本没有完整的中断处理机制
3. 内存管理是简化的版本，不支持碎片整理
4. 需要根据具体硬件调整时钟节拍机制