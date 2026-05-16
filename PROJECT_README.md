# Simple RTOS for 8051 Microcontrollers

基于 **STC89C52RC** 芯片的轻量级实时操作系统，专为 8051 架构微控制器设计。

## 硬件平台

| 项目 | 说明 |
|------|------|
| MCU | STC89C52RC (8051 架构) |
| 内部 RAM | 256 字节 (idata) |
| 外部 RAM (xdata) | 512 字节 |
| 开发环境 | PlatformIO + intel_mcs51 工具链 |
| 编译模型 | model-small (变量默认在 idata) |

## 功能特性

- **抢占式多任务调度** — 基于优先级的轮询调度，支持最多 8 个并发任务
- **三级优先级** — HIGH (0)、NORMAL (1)、LOW (2)
- **四种任务状态** — READY、RUNNING、WAITING、SUSPENDED
- **消息队列通信** — 基于循环缓冲区的异步任务间通信
- **简易内存管理** — 线性分配的内存管理器

## 快速开始

### 构建

```bash
# 编译项目
pio run

# 上传到目标板
pio run --target upload
```

### 编写应用程序

```c
#include <8052.h>
#include "rtos.h"

#define STACK_SIZE 64

// 任务函数
void my_task(void) {
    while (1) {
        P1 = 0x00;       // 点亮 LED
        task_delay(100);
        P1 = 0xFF;       // 熄灭 LED
        task_delay(100);
    }
}

void main(void) {
    rtos_init();                          // 1. 初始化 RTOS 内核
    mem_init(memory_pool, sizeof(memory_pool)); // 2. 初始化内存管理器
    task_create(my_task, PRIORITY_HIGH, STACK_SIZE); // 3. 创建任务
    start_rtos();                         // 4. 启动调度器
    while (1);
}
```

## API 参考

### 内核初始化

| 函数 | 描述 |
|------|------|
| `rtos_init()` | 初始化 RTOS 内核，重置所有 TCB 和状态变量 |

### 任务管理

| 函数 | 描述 |
|------|------|
| `task_create(func, priority, stack_size)` | 创建新任务，返回任务 ID |
| `task_suspend(task_id)` | 挂起指定任务 |
| `task_resume(task_id)` | 恢复指定任务 |
| `task_delay(ticks)` | 当前任务延时等待 |
| `start_rtos()` | 启动 RTOS 调度器 |
| `scheduler()` | 手动触发任务切换 |

### 内存管理

| 函数 | 描述 |
|------|------|
| `mem_init(pool, size)` | 初始化内存池 |
| `mem_alloc(size)` | 分配指定大小的内存块 |
| `mem_free(ptr)` | 释放内存块 |

### 消息队列

| 函数 | 描述 |
|------|------|
| `queue_init(queue, buffer, size)` | 初始化消息队列 |
| `queue_send(queue, data)` | 发送一个字节到队列，成功返回 1，队列满返回 0 |
| `queue_receive(queue, &data)` | 从队列接收一个字节，成功返回 1，队列空返回 0 |

## 内存布局

```
+-------------------+ 0x0000 (xdata)
|   内存池 (128B)    |   mem_pool
+-------------------+
| 任务1 栈 (32B)     |   task1_stack
+-------------------+
| 任务2 栈 (32B)     |   task2_stack
+-------------------+
| 任务3 栈 (32B)     |   task3_stack
+-------------------+
| 消息队列缓冲 (8B)   |   queue_buffer
+-------------------+
|      空闲          |
+-------------------+ 0x0200 (xdata end)
```

## 项目结构

```
├── include/           # 头文件
│   ├── README
│   └── rtos.h         # RTOS 类型定义与 API 声明
├── src/               # 源代码
│   ├── main.c         # 示例应用
│   └── rtos.c         # RTOS 内核实现
├── examples/          # 使用示例
│   └── basic_usage.c
├── lib/               # 库目录
├── test/              # 测试目录
├── platformio.ini     # 构建配置
├── PROJECT_README.md  # 本文档
└── ARCHITECTURE.md    # 架构设计文档
```

## 限制与注意事项

1. **无硬件上下文切换** — 当前版本通过函数调用顺序执行任务，未实现基于栈指针切换的真正多任务
2. **无时钟中断** — 缺少 Timer 中断驱动的时间片轮转和延时唤醒
3. **内存不可回收** — `mem_free()` 为空实现，分配的内存无法归还
4. **最大 8 个任务** — 受 `MAX_TASKS` 宏限制
5. **栈空间有限** — 8051 片上 RAM 仅 256 字节，任务栈需分配在 xdata 区
