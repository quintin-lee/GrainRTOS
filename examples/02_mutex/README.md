# Example 02: Mutex with Priority Inheritance

## 概述

本示例演示互斥量 (Mutex) 的使用以及优先级继承机制如何防止优先级反转问题。

## 演示内容

- 互斥量的锁定和释放 (`mutex_take` / `mutex_give`)
- 共享资源保护
- 优先级继承防止优先级反转
- 三个不同优先级任务的协作

## 需要启用的模块

在 `hal_config.h` 中确认以下配置:

```c
#define HAL_USE_MUTEX  1  // 必须启用
```

## 构建说明

1. 将 `examples/02_mutex/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/02_mutex/main.c src/main.c
   ```

2. 编译:
   ```bash
   pio run
   ```

3. 上传到目标板 (可选):
   ```bash
   pio run --target upload
   ```

## 预期行为

- **高优先级任务** (`task_high`): 每 20ms 尝试获取 mutex，修改共享资源后释放
- **中优先级任务** (`task_medium`): 每 10ms 翻转 P1.1，不使用 mutex
- **低优先级任务** (`task_low`): 每 50ms 获取 mutex，读取共享资源并输出到 P2

**优先级继承效果:** 当高优先级任务等待 mutex 时，低优先级持有者会被临时提升到高优先级，防止被中优先级任务抢占，从而避免优先级反转。

## 代码结构

```
shared_mutex (保护 shared_resource)

task_high (HAL_PRIORITY_HIGH)
  ├── mutex_take(&shared_mutex)
  ├── shared_resource++
  ├── task_delay(5)
  └── mutex_give(&shared_mutex)

task_medium (HAL_PRIORITY_NORMAL)
  └── 翻转 P1.1 (不使用 mutex)

task_low (HAL_PRIORITY_LOW)
  ├── mutex_take(&shared_mutex)
  ├── 读取 shared_resource → P2
  └── mutex_give(&shared_mutex)
```

## 优先级反转场景说明

```
无优先级继承:
  Task_L 持有 mutex → Task_H 等待 → Task_M 抢占 Task_L
  → Task_H 被间接阻塞 (优先级反转!)

有优先级继承:
  Task_L 持有 mutex → Task_H 等待 → Task_L 优先级提升到 HIGH
  → Task_M 无法抢占 Task_L → Task_L 快速释放 mutex → Task_H 执行
```
