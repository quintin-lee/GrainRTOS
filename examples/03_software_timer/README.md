# Example 03: Software Timer

## 概述

本示例演示软件定时器的使用，包括单次定时器和周期定时器。

## 演示内容

- 周期定时器 (`TIMER_MODE_PERIODIC`)
- 单次定时器 (`TIMER_MODE_ONE_SHOT`)
- 定时器回调函数
- 定时器状态查询和重启

## 需要启用的模块

在 `hal_config.h` 中确认以下配置:

```c
#define HAL_USE_SOFTWARE_TIMER  1  // 必须启用
```

同时在 `platformio.ini` 的 `build_src_filter` 中移除 `-<rtos/software_timer.c>` 排除项。

## 构建说明

1. 将 `examples/03_software_timer/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/03_software_timer/main.c src/main.c
   ```

2. 确保 `platformio.ini` 包含 software_timer.c:
   ```ini
   build_src_filter =
     +<*>
     -<rtos/queue.c>
     -<rtos/event.c>
     -<rtos/semaphore.c>
   ```

3. 编译:
   ```bash
   pio run
   ```

## 预期行为

- **周期定时器** (100 ticks = 1 秒): 每秒翻转 P1.0 (LED1)
- **单次定时器** (50 ticks = 0.5 秒): 首次 0.5 秒后翻转 P2.0 (LED2)，监控任务检测到 EXPIRED 状态后重启

LED1 以 1 秒周期稳定闪烁，LED2 每 0.5 秒闪烁一次 (由监控任务重启)。

## 代码结构

```
sw_timer_init()
  │
  ├── sw_timer_create(100, PERIODIC, periodic_timer_callback)
  │     └── 每 100 ticks 翻转 P1.0
  │
  └── sw_timer_create(50, ONE_SHOT, one_shot_callback)
        └── 50 ticks 后翻转 P2.0 (单次)

task_monitor
  ├── 查询定时器状态
  ├── 检测单次定时器 EXPIRED
  └── 重启单次定时器
```

## API 使用要点

| 函数 | 用途 |
|------|------|
| `sw_timer_init()` | 初始化定时器模块 (必须最先调用) |
| `sw_timer_create()` | 创建定时器，返回 ID |
| `sw_timer_start()` | 启动/重启已停止或到期的定时器 |
| `sw_timer_get_state()` | 查询状态: UNUSED/RUNNING/EXPIRED |
| `sw_timer_stop()` | 停止运行中的定时器 |
| `sw_timer_delete()` | 删除定时器，释放槽位 |
