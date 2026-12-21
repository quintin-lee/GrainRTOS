# GrainRTOS

[![PlatformIO](https://img.shields.io/badge/PlatformIO-STC89C52RC-blue)](https://platformio.org/)
[![SDCC](https://img.shields.io/badge/Compiler-SDCC%204.1.0-green)](https://sdcc.sourceforge.net/)
[![License](https://img.shields.io/badge/License-MIT-yellow)](LICENSE)
[![Tests](https://img.shields.io/badge/Tests-145%20cases%2F761%20asserts-brightgreen)](scripts/run_host_tests.sh)

针对 8051 微控制器设计的轻量级**抢占式**实时操作系统，通过 HAL 层支持跨平台移植 (8051/STM32)。

## 特性

| 特性 | 说明 |
|------|------|
| 调度方式 | **抢占式**优先级调度 (Timer ISR 触发) + 同优先级轮转 (`HAL_TIME_SLICE>0` 按 tick 时间片；`task_yield()` 可主动同级轮转) |
| 最大任务数 | 4 (可配置) |
| 优先级 | 5 级 (HIGHEST ~ IDLE) |
| 系统节拍 | Timer0 100Hz 中断 |
| 任务状态 | READY, RUNNING, WAITING, SUSPENDED, DELETED |
| IPC | 消息队列、事件标志组、信号量、**互斥量 (优先级继承)** |
| 软件定时器 | 单次/周期模式 (4 槽位) |
| 超时支持 | 队列/事件/信号量/互斥量均支持超时等待 |
| 内存管理 | **首次适配动态分配器 (First-Fit，支持对齐、越界与双释放保护)** |
| 栈保护 | **Canary 检测 (软件，通过 `HAL_USE_STACK_CANARY` 控制)** |
| Flash 占用 | ~7.1KB (PlatformIO 7254/8192B；`check_sdcc_size.sh` 门禁 6818/8192B、XRAM 207/256B；STC89C52RC `8051_standard`) |
| HAL 层 | 支持多平台 (8051 SDCC/Keil/IAR, STM32 Cortex-M, Host x86) |
| 测试 | **Host-based 单元 + 集成测试 (x86/Linux，默认 145 用例 / 761 断言；daemon 模式 146 / 797，ASAN/UBSAN 通过)** |

## 快速开始

### 环境要求

- [PlatformIO](https://platformio.org/)
- SDCC 4.1.0+ (自动安装)
- GCC (用于 Host-based 测试)

### 构建

```bash
# 编译 8051 固件
pio run

# 构建 + 仿真 + 生成 compile_commands.json
bash scripts/build_and_simulate.sh

# 验证任务切换
bash scripts/verify_task_switch.sh

# 运行 Host-based 单元测试 (x86/Linux)
bash scripts/run_host_tests.sh
```

### 运行 Host-based 测试

```bash
# 在 x86/Linux 上运行单元测试 (无需硬件)
bash scripts/run_host_tests.sh
```

测试覆盖 120 个单元测试用例 + 26 个集成测试用例（`Test 19` daemon 模式与 wait-queue 用例为条件编译）：默认配置运行 145 个用例 / 761 个断言，裁剪 `HAL_USE_WAIT_QUEUE=0` 运行 144 个用例 / 734 个断言，启用 `HAL_USE_TIMER_DAEMON=1` 运行 146 个用例 / 797 个断言。支持 `HOST_SANITIZE=1` 与 `HOST_TEST_FLAGS` 裁剪组合验证；CI 还运行 `scripts/check_static_analysis.sh`（cppcheck + 严格 GCC 告警门禁）与 8051 汇编退出顺序检查。

| 模块 | 覆盖内容 |
|------|----------|
| Memory | 分配/释放/碎片/耗尽/全分配全释放/越界与 16 位地址边界保护 |
| Kernel | 创建/删除/挂起/恢复/调度/优先级校验/边界 |
| Timer | 节拍计数/延时唤醒/多任务延时 |
| Mutex | 基础锁/双重获取/非持有者释放/优先级继承/多锁遍历/链式 PI 回退/超时清理 |
| Semaphore | 基础操作/耗尽/最大值限制 |
| Event | 置位清除/WAIT ANY/WAIT ALL/阻塞唤醒/超时命中 flags/广播共享语义 |
| Queue | 收发/FIFO/满条件/回绕/空接收 |
| Software Timer | 创建/单次/周期/停止重启/删除/多定时器/池限制/daemon 延迟分发与积压 |
| **Integration** | **任务切换/事件驱动/多任务协作/PI 链式继承与回退/等待队列/静态任务/回归护栏/HAL 栈校验** |

### 集成测试覆盖

| Phase | 测试 | 说明 |
|-------|------|------|
| Phase 1 | 任务创建和执行 | 验证任务创建、状态管理、基本执行 |
| | 任务延时和唤醒 | 验证 task_delay() 阻塞和 tick 到期唤醒 |
| | 任务 yield 和轮换 | 验证 `task_yield()` 主动切换并同级轮转（含 `HAL_TIME_SLICE=0`） |
| | 优先级范围校验 | 验证创建/恢复/设置优先级拒绝越界值 |
| | 优先级抢占 | 验证高优先级任务抢占低优先级 |
| | 时间片轮转 | 验证同优先级任务时间片轮转 |
| Phase 2 | 事件组阻塞/唤醒 | 验证 EVENT_WAIT_ANY 模式 |
| | 事件组 WAIT_ALL | 验证多事件标志同时等待 |
| | 信号量生产者-消费者 | 验证 sem_take/give 同步模式 |
| | 队列 FIFO IPC | 验证 queue_send/receive FIFO 顺序 |
| | 事件超时 | 验证 event_group_wait_timeout() 超时机制 |
| Phase 3 | 多任务+多IPC | 验证协调器+工人+收集器协作场景 |
| | 优先级+事件组合 | 验证不同优先级任务通过事件同步 |
| | 定时器+任务延时 | 验证软件定时器与任务延时交互 |
| | 压力测试 | 验证 4 任务长时间运行稳定性 |
| Phase 4 | 互斥锁多锁与链式 PI | 验证多锁乱序释放、链式继承、删除释放、即时 yield |
| | IPC 等待队列与 NULL 守卫 | 验证优先级唤醒、保留超时重试与空指针防护 |
| | 静态任务与可观测性 | 验证 `task_create_static()`、栈高水位、tick 回绕宏 |
| | 审查回归护栏 | 验证 8B 对齐、canary 边界检测、timer 模式校验、HAL 栈槽校验、互斥锁多锁超时/挂起清理与 PI 边角 |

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

### 使用互斥量

```c
mutex_t mtx;

void main(void) {
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
    mutex_init(&mtx);

    task_create(task1, HAL_PRIORITY_HIGH, 32);
    task_create(task2, HAL_PRIORITY_LOW, 32);
    start_rtos();
}

void task1(void) {
    while (1) {
        if (mutex_take(&mtx)) {
            // 临界区操作
            mutex_give(&mtx);
        }
        task_delay(100);
    }
}
```

## 文档

| 文档 | 说明 |
|------|------|
| [快速开始](docs/quick-start.md) | 环境搭建、构建、运行示例 |
| [配置系统](docs/kconfig.md) | TUI 菜单、预设配置、自定义配置 |
| [架构设计](docs/architecture.md) | 系统架构、模块设计、内存布局 |
| [API 参考](docs/api-reference.md) | 完整的 API 函数参考 |
| [移植指南](docs/porting.md) | 移植到新芯片/编译器的指南 |

## 项目结构

```
├── include/
│   ├── rtos.h              # 伞形头文件
│   ├── rtos/               # RTOS 模块头文件
│   │   ├── kernel.h        # 核心内核
│   │   ├── timer.h         # 系统节拍
│   │   ├── memory.h        # 内存管理
│   │   ├── mutex.h         # 互斥量
│   │   ├── software_timer.h # 软件定时器
│   │   ├── queue.h         # 消息队列
│   │   ├── event.h         # 事件标志组
│   │   └── semaphore.h     # 信号量
│   └── hal/                # 硬件抽象层
│       ├── hal.h           # HAL 主接口
│       ├── hal_config.h    # 集中配置 (kconfig.sh 生成)
│       ├── hal_types.h     # 统一类型定义
│       ├── hal_gpio.h      # GPIO 操作宏
│       ├── hal_sdcc_8051.h # SDCC 8051 实现
│       ├── hal_keil_8051.h # Keil C51 实现
│       ├── hal_stm32.h     # STM32 Cortex-M 实现
│       └── hal_host.h      # Host/x86 测试实现
├── src/
│   ├── main.c              # 应用入口
│   ├── hal/                # HAL 实现 (芯片相关)
│   │   ├── context_sdcc_8051.c
│   │   └── context_stm32.c
│   └── rtos/               # RTOS 模块实现 (芯片无关)
│       ├── kernel.c
│       ├── timer.c
│       ├── memory.c
│       ├── mutex.c
│       ├── software_timer.c
│       ├── queue.c
│       ├── event.c
│       └── semaphore.c
├── configs/                # 预设配置文件
│   ├── 8051_minimal.conf
│   ├── 8051_standard.conf
│   ├── 8051_ipc.conf
│   ├── 8051_full.conf
│   ├── stm32_minimal.conf
│   ├── stm32_standard.conf
│   ├── stm32_ipc.conf
│   └── stm32_full.conf
├── scripts/                # 构建和配置脚本
│   ├── kconfig.sh          # TUI/CLI 配置工具
│   ├── build_and_simulate.sh
│   ├── verify_task_switch.sh
│   └── run_host_tests.sh   # Host-based 测试
├── test/                   # 测试代码
│   ├── test_rtos.c         # 单元测试用例 (120 cases)
│   ├── test_integration.c  # 集成测试用例 (26 cases, 条件编译)
│   ├── test_runner.h/c     # 测试框架
│   └── context_host.c      # Host 上下文与 tick 模拟实现
├── docs/                   # 文档
├── examples/               # 示例代码
└── platformio.ini          # 构建配置
```

## 支持的平台

| 平台 | 编译器 | 架构 | 上下文切换 | 状态 |
|------|--------|------|-----------|------|
| STC89C52RC | SDCC | 8051 | Timer0 ISR | ✅ 自动构建/体积门禁 + uCsim 冒烟（非真机/完整指令验证） |
| STC89C52RC | Keil C51 | 8051 | Timer0 ISR | 🧪 Experimental（未在商业编译器验证） |
| STC89C52RC | IAR 8051 | 8051 | Timer0 ISR | 🧪 Experimental（未在商业编译器验证） |
| STM32F103 / F407 | ARM GCC | Cortex-M3 / M4F | PendSV | ✅ 编译/链接门禁验证（含示例，待真机；历史模拟器结果未纳入仓库自动化） |
| Host (x86) | GCC | x86_64 | N/A | ✅ 测试用 |

## 配置

### TUI 交互式配置 (推荐)

```bash
# 打开 TUI 菜单 (需要 dialog)
./scripts/kconfig.sh

# 或直接指定预设
./scripts/kconfig.sh apply 8051_minimal
./scripts/kconfig.sh apply stm32_full
```

**预设列表:**

| 预设 | 平台 | 功能 | 适用场景 |
|------|------|------|----------|
| `8051_minimal` | 8051 | 调度器+内存 | 资源极度受限 |
| `8051_standard` | 8051 | +互斥锁 | 一般 8051 应用 |
| `8051_ipc` | 8051 | +队列/事件/信号量 | 多任务协作 |
| `8051_full` | 8051 | 全部功能 | 扩展资源 8051 |
| `stm32_minimal` | STM32 | 调度器+内存 | 裸机风格应用 |
| `stm32_standard` | STM32 | +互斥锁 | 典型 STM32 应用 |
| `stm32_ipc` | STM32 | +队列/事件/信号量 | 多任务通信 |
| `stm32_full` | STM32 | 全部功能 | 资源充足应用 |

### CLI 命令

```bash
./scripts/kconfig.sh list                          # 列出所有预设
./scripts/kconfig.sh apply <preset>                # 应用预设
./scripts/kconfig.sh apply -f my_config.conf       # 自定义文件
./scripts/kconfig.sh show                          # 查看当前配置
./scripts/kconfig.sh diff 8051_minimal 8051_full   # 对比预设
```

### 手动配置

直接编辑 `include/hal/hal_config.h` (会被 kconfig.sh 覆盖):

```c
#define HAL_USE_QUEUE           0   // 消息队列
#define HAL_USE_EVENT           0   // 事件标志组
#define HAL_USE_SEMAPHORE       0   // 信号量
#define HAL_USE_MUTEX           1   // 互斥量 (带优先级继承)
#define HAL_USE_SOFTWARE_TIMER  0   // 软件定时器
#define HAL_USE_STACK_CANARY    0   // 栈溢出检测
```

> 所有源文件已通过 `#if HAL_USE_*` 条件编译自动裁剪，无需修改 `platformio.ini`。

## 许可证

MIT License
