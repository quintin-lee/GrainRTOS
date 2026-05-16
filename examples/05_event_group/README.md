# Example 05: Event Group

## 概述

本示例演示事件标志组的使用，展示事件驱动的任务同步机制。

## 演示内容

- 事件标志置位和清除 (`event_group_set` / `event_group_clear`)
- 等待特定事件 (EVENT_WAIT_ANY / EVENT_WAIT_ALL)
- 事件驱动的任务同步
- 多任务间的事件通知

## 需要启用的模块

在 `hal_config.h` 中确认以下配置:

```c
#define HAL_USE_EVENT  1  // 必须启用
```

同时在 `platformio.ini` 的 `build_src_filter` 中移除 `-<rtos/event.c>` 排除项。

## 构建说明

1. 将 `examples/05_event_group/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/05_event_group/main.c src/main.c
   ```

2. 确保 `platformio.ini` 包含 event.c:
   ```ini
   build_src_filter =
     +<*>
     -<rtos/queue.c>
     -<rtos/semaphore.c>
     -<rtos/software_timer.c>
   ```

3. 编译:
   ```bash
   pio run
   ```

## 预期行为

- **传感器任务** (高优先级): 每 50ms 置位 `EVENT_DATA_READY`
- **按键任务** (普通优先级): 检测按键 (P3.2)，按下时置位 `EVENT_BUTTON_PRESSED`
- **处理任务** (低优先级): 等待任意事件发生，根据事件类型执行不同操作
  - `EVENT_DATA_READY` → 翻转 P1.0
  - `EVENT_BUTTON_PRESSED` → 翻转 P2.0

处理任务在 `event_group_wait()` 中阻塞，直到有事件发生才被唤醒，实现高效的事件驱动架构。

## 代码结构

```
sys_events (8 位事件标志组)
  ├── EVENT_BUTTON_PRESSED (0x01)
  ├── EVENT_DATA_READY     (0x02)
  └── EVENT_TIMEOUT        (0x04)

task_sensor (HAL_PRIORITY_HIGH)
  └── 每 50ms: event_group_set(EVENT_DATA_READY)

task_button (HAL_PRIORITY_NORMAL)
  └── 检测按键: event_group_set(EVENT_BUTTON_PRESSED)

task_handler (HAL_PRIORITY_LOW)
  └── event_group_wait(BUTTON | DATA, EVENT_WAIT_ANY)
      ├── if DATA_READY:     翻转 P1.0
      └── if BUTTON_PRESSED: 翻转 P2.0
```

## 等待模式

| 模式 | 行为 |
|------|------|
| `EVENT_WAIT_ANY` | 任意一个指定标志位置位即唤醒 |
| `EVENT_WAIT_ALL` | 所有指定标志位都置位才唤醒 |

事件满足条件后，已触发的标志位会自动清除。
