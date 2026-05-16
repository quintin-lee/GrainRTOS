# Example 06: Semaphore

## 概述

本示例演示计数信号量的使用，展示资源池管理模式。

## 演示内容

- 计数信号量初始化 (`sem_init`)
- 信号量获取和释放 (`sem_take` / `sem_give`)
- 资源池管理
- 多消费者竞争资源

## 需要启用的模块

在 `hal_config.h` 中确认以下配置:

```c
#define HAL_USE_SEMAPHORE  1  // 必须启用
```

同时在 `platformio.ini` 的 `build_src_filter` 中移除 `-<rtos/semaphore.c>` 排除项。

## 构建说明

1. 将 `examples/06_semaphore/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/06_semaphore/main.c src/main.c
   ```

2. 确保 `platformio.ini` 包含 semaphore.c:
   ```ini
   build_src_filter =
     +<*>
     -<rtos/queue.c>
     -<rtos/event.c>
     -<rtos/software_timer.c>
   ```

3. 编译:
   ```bash
   pio run
   ```

## 预期行为

- **生产者任务** (高优先级): 每 30ms 释放信号量，向资源池添加资源 (最多 3 个)
- **消费者任务 1** (普通优先级): 每 20ms 获取信号量，使用资源后翻转 P1.0
- **消费者任务 2** (低优先级): 每 25ms 获取信号量，使用资源后翻转 P2.0

信号量初始值为 0，最大值为 3。生产者先运行产生资源，两个消费者竞争获取资源。当资源耗尽时，`sem_take()` 返回 0，消费者跳过本次执行。

## 代码结构

```
resource_sem (initial=0, max=3)
resources[3] (资源池)

task_producer (HAL_PRIORITY_HIGH)
  ├── sem_give()         // 计数 +1
  ├── resources[i%3] = i
  └── task_delay(30)

task_consumer1 (HAL_PRIORITY_NORMAL)
  ├── sem_take()         // 计数 -1
  ├── 使用资源
  ├── 翻转 P1.0
  └── task_delay(20)

task_consumer2 (HAL_PRIORITY_LOW)
  ├── sem_take()         // 计数 -1
  ├── 使用资源
  ├── 翻转 P2.0
  └── task_delay(25)
```

## 信号量 vs 互斥量

| 特性 | 信号量 | 互斥量 |
|------|--------|--------|
| 用途 | 资源计数/同步 | 互斥访问共享资源 |
| 计数 | 可大于 1 | 固定为 0 或 1 |
| 优先级继承 | 无 | 有 |
| 典型场景 | 资源池、生产者-消费者 | 临界区保护 |
