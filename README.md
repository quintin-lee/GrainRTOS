# MiniRTOS for 8051

[![PlatformIO](https://img.shields.io/badge/PlatformIO-STC89C52RC-blue)](https://platformio.org/)
[![SDCC](https://img.shields.io/badge/Compiler-SDCC%204.1.0-green)](https://sdcc.sourceforge.net/)
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)

针对 8051 微控制器设计的轻量级协作式实时操作系统，在资源极度受限的环境下提供任务调度、IPC 通信和事件驱动能力。

## 特性

| 特性 | 说明 |
|------|------|
| 调度方式 | 协作式优先级调度 |
| 最大任务数 | 4 (可配置) |
| 优先级 | 4 级 (HIGH, NORMAL, LOW, IDLE) |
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

# 清理
pio run --target clean

# 构建并模拟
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

    task_create(led_task, PRIORITY_HIGH, 32);
    start_rtos();

    while (1);
}
```

## 项目结构

```
├── include/
│   ├── rtos.h              # 伞形头文件（应用层入口）
│   ├── rtos/               # RTOS 模块头文件
│   │   ├── kernel.h        # 核心内核
│   │   ├── timer.h         # 系统节拍
│   │   ├── memory.h        # 内存管理
│   │   ├── queue.h         # 消息队列
│   │   ├── event.h         # 事件标志组
│   │   └── semaphore.h     # 信号量
│   └── hal/                # 硬件抽象层
│       ├── hal.h           # HAL 主接口
│       ├── hal_config.h    # 集中配置
│       ├── hal_sdcc_8051.h # SDCC 实现
│       └── hal_keil_8051.h # Keil 实现
├── src/
│   ├── main.c              # 应用入口
│   └── rtos/               # RTOS 模块实现
│       ├── kernel.c
│       ├── timer.c
│       ├── memory.c
│       ├── queue.c
│       ├── event.c
│       └── semaphore.c
├── scripts/
│   ├── build_and_simulate.sh
│   ├── verify_simulation.sh
│   └── verify_task_switch.sh
├── examples/               # 示例代码
├── lib/                    # 外部库
├── test/                   # 测试代码
└── platformio.ini          # 构建配置
```

## 文档

| 文档 | 说明 |
|------|------|
| [ARCHITECTURE.md](ARCHITECTURE.md) | 系统架构设计 |
| [PORTING.md](PORTING.md) | 移植指南 |
| [API.md](API.md) | API 参考手册 |

## 支持的平台

| 编译器 | 架构 | 状态 |
|--------|------|------|
| SDCC | 8051 | ✓ 已实现 |
| Keil C51 | 8051 | ✓ 模板已提供 |
| IAR 8051 | 8051 | 待实现 |

## 许可证

MIT License
