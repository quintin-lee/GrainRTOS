# Example 01: Basic Task Management

## 概述

本示例演示 GrainRTOS 的基本任务管理功能，包括任务创建、优先级调度和任务延时。

## 演示内容

- 使用不同优先级创建任务
- 任务延时 (`task_delay`) 和 CPU 放权
- 抢占式调度行为
- 多任务并发执行

## 需要启用的模块

在 `hal_config.h` 中确认以下配置 (默认已启用):

```c
#define HAL_USE_MUTEX  1  // 可选，本示例不依赖
```

无需启用额外模块，仅需 RTOS 核心 (kernel, timer, memory)。

## 构建说明

1. 将 `examples/01_basic_task/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/01_basic_task/main.c src/main.c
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

- **高优先级任务** (`task_high_priority`): 每 100ms 翻转 P1.0 (LED1)
- **低优先级任务** (`task_low_priority`): 每 500ms 翻转 P2.0 (LED2)

两个任务并发运行，高优先级任务优先调度。LED1 闪烁频率是 LED2 的 5 倍。

## 代码结构

```
task_high_priority (HAL_PRIORITY_HIGH)
  ├── 翻转 P1.0
  └── task_delay(10)   // 100ms

task_low_priority (HAL_PRIORITY_LOW)
  ├── 翻转 P2.0
  └── task_delay(50)   // 500ms
```
