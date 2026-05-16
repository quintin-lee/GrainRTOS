# MiniRTOS for 8051

[![PlatformIO](https://img.shields.io/badge/PlatformIO-STC89C52RC-blue)](https://platformio.org/)
[![SDCC](https://img.shields.io/badge/Compiler-SDCC%204.1.0-green)](https://sdcc.sourceforge.net/)
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)

针对 8051 微控制器设计的轻量级协作式实时操作系统，通过 HAL 层支持跨平台移植。

## 特性

| 特性 | 说明 |
|------|------|
| 调度方式 | 协作式优先级调度 |
| 最大任务数 | 4 (可配置) |
| 优先级 | 5 级 (HIGHEST ~ IDLE) |
| 系统节拍 | Timer0 100Hz 中断 |
| 任务状态 | READY, RUNNING, WAITING, SUSPENDED, DELETED |
| IPC | 消息队列、事件标志组、信号量 |
| 超时支持 | 队列/事件/信号量均支持超时等待 |
| 内存管理 | Bump allocator (线性分配) |
| Flash 占用 | ~4.5KB (55%) |
| HAL 层 | 支持多编译器移植 (SDCC/Keil/IAR) |

## 快速开始

### 环境要求

- [PlatformIO](https://platformio.org/)
- SDCC 4.1.0+ (自动安装)

### 构建

```bash
# 编译
pio run

# 构建 + 仿真 + 生成 compile_commands.json
bash scripts/build_and_simulate.sh

# 验证任务切换
bash scripts/verify_task_switch.sh
```

### 编写应用

```c
#include <8052.h>
#include "rtos.h"

void led_task(void) {
    while (1) {
        P1 ^= 0x01;
        task_delay(50);
    }
}

void main(void) {
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));

    task_create(led_task, HAL_PRIORITY_HIGH, 32);
    start_rtos();

    while (1);
}
```

## 文档

| 文档 | 说明 |
|------|------|
| [快速开始](docs/quick-start.md) | 环境搭建、构建、运行示例 |
| [架构设计](docs/architecture.md) | 系统架构、模块设计、内存布局 |
| [API 参考](docs/api-reference.md) | 完整的 API 函数参考 |
| [移植指南](docs/porting.md) | 移植到新芯片/编译器的指南 |

## 项目结构

```
├── include/
│   ├── rtos.h              # 伞形头文件
│   ├── rtos/               # RTOS 模块头文件
│   └── hal/                # 硬件抽象层
├── src/
│   ├── main.c              # 应用入口
│   └── rtos/               # RTOS 模块实现
├── scripts/                # 构建和验证脚本
├── docs/                   # 文档
├── examples/               # 示例代码
└── platformio.ini          # 构建配置
```

## 支持的平台

| 编译器 | 架构 | 状态 |
|--------|------|------|
| SDCC | 8051 | ✓ 已实现 |
| Keil C51 | 8051 | ✓ 模板已提供 |
| IAR 8051 | 8051 | 待实现 |

## 许可证

MIT License
