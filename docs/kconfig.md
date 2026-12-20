# 配置系统

GrainRTOS 提供基于 `dialog` 的 TUI 配置系统，支持按平台和场景一键切换内核功能配置。

## 快速开始

```bash
# 打开 TUI 交互式菜单
./scripts/kconfig.sh

# 或直接应用预设
./scripts/kconfig.sh apply 8051_minimal
./scripts/kconfig.sh apply stm32_full
```

## TUI 菜单

### 主菜单 — 平台选择

```
┌──────────────────────────────────────────────────┐
│             RTOS Kernel Configuration             │
├──────────────────────────────────────────────────┤
│  Select Target Platform:                          │
│                                                   │
│    ┌──────────────────────────────────────────┐  │
│    │  8051   STC89C52RC - Limited RAM/ROM     │  │
│    │  stm32  Cortex-M - More resources        │  │
│    └──────────────────────────────────────────┘  │
│                                                   │
│                <  OK  >    < Cancel >             │
└──────────────────────────────────────────────────┘
        RTOS Kernel Configuration v2.0
```

使用 ↑↓ 键选择平台，Enter 确认，Esc 退出。

### 预设菜单

选择平台后进入预设菜单：

```
┌──────────────────────────────────────────────────┐
│           8051 Platform - Select Preset           │
├──────────────────────────────────────────────────┤
│  Choose a configuration preset:                   │
│                                                   │
│    ┌──────────────────────────────────────────┐  │
│    │  minimal     Scheduler + Memory only     │  │
│    │  standard    + Mutex lock                │  │
│    │  ipc         Queue + Event + Sem + Mutex │  │
│    │  full        All features enabled        │  │
│    │  ---                                     │  │
│    │  custom      Edit configuration manually │  │
│    │  loadfile    Load from config file       │  │
│    └──────────────────────────────────────────┘  │
│                                                   │
│                <  OK  >    < Cancel >             │
└──────────────────────────────────────────────────┘
```

### 自定义配置编辑器

选择 `custom` 后进入表单编辑器，可同时修改所有参数：

```
┌──────────────────────────────────────────────────┐
│         Custom Configuration - 8051              │
├──────────────────────────────────────────────────┤
│  Edit values (0=OFF, 1=ON for features):         │
│                                                   │
│  System clock (Hz):     [11059200            ]   │
│  Tick frequency (Hz):   [100                ]   │
│  Max tasks:             [4                  ]   │
│  Memory pool (bytes):   [128                ]   │
│  Stack size (bytes):    [32                 ]   │
│  Message queue (0/1):   [0                  ]   │
│  Event flags (0/1):     [0                  ]   │
│  Semaphore (0/1):       [0                  ]   │
│  Mutex lock (0/1):      [0                  ]   │
│  Software timer (0/1):  [0                  ]   │
│  Idle sleep (0/1):      [0                  ]   │
│  Watchdog (0/1):        [0                  ]   │
│  Stack canary (0/1):    [0                  ]   │
│  Time-slice (ticks):    [0                  ]   │
│                                                   │
│              <  Apply  >    <  Cancel  >          │
└──────────────────────────────────────────────────┘
```

Tab 键在字段间切换，Enter 确认修改，Apply 保存配置。

### 配置确认

应用配置后显示摘要：

```
┌──────────────────────────────────────────────────┐
│             Configuration Applied                 │
├──────────────────────────────────────────────────┤
│  Configuration Applied!                           │
│                                                   │
│  Source: Preset: 8051_minimal (8051)             │
│  Output: include/hal/hal_config.h                 │
│                                                   │
│  Key Settings:                                    │
│    HAL_FOSC        = 11059200                     │
│    HAL_TICK_HZ     = 100                          │
│    HAL_MAX_TASKS   = 4                            │
│    HAL_MEM_POOL    = 128                          │
│    HAL_STACK_SIZE  = 32                           │
│    HAL_TIME_SLICE  = 0                            │
│                                                   │
│  Features:                                        │
│    [OFF] QUEUE                                    │
│    [OFF] EVENT                                    │
│    [OFF] SEMAPHORE                                │
│    [OFF] MUTEX                                    │
│    [OFF] SOFTWARE_TIMER                           │
│    [OFF] IDLE_SLEEP                               │
│    [OFF] WDT                                      │
│    [OFF] STACK_CANARY                             │
│                                                   │
│                    <  OK  >                       │
└──────────────────────────────────────────────────┘
```

## CLI 命令

### apply — 应用预设

```bash
# 应用预设
./scripts/kconfig.sh apply 8051_minimal
./scripts/kconfig.sh apply stm32_full

# 从文件加载
./scripts/kconfig.sh apply -f configs/my_config.conf
```

### list — 列出预设

```bash
./scripts/kconfig.sh list
```

输出：
```
Available presets:

  8051_full            8051 Full Configuration
  8051_ipc             8051 IPC Configuration
  8051_minimal         8051 Minimal Configuration
  8051_standard        8051 Standard Configuration
  stm32_full           STM32 Full Configuration
  stm32_ipc            STM32 IPC Configuration
  stm32_minimal        STM32 Minimal Configuration
  stm32_standard       STM32 Standard Configuration
```

### show — 查看当前配置

```bash
./scripts/kconfig.sh show
```

### diff — 对比预设

```bash
./scripts/kconfig.sh diff 8051_minimal 8051_full
```

输出：
```
Comparing: 8051_minimal vs 8051_full

  OPTION                    8051_minimal 8051_full
  ------------------------- ------------ ------------
  HAL_FOSC                  11059200     11059200
  HAL_TICK_HZ              100          1000
  HAL_MAX_TASKS            4            8
  HAL_MEM_POOL_SIZE        128          256
  HAL_STACK_SIZE           32           48
  HAL_USE_QUEUE            0            1
  HAL_USE_EVENT            0            1
  ...
```

## 预设配置详解

### 8051 预设

| 预设 | 任务数 | 内存池 | 栈大小 | Tick | 功能 | 适用场景 |
|------|--------|--------|--------|------|------|----------|
| stc89_prod | 3 | 0B (纯静态) | 48B | 50Hz | +WDT/IdleSleep | STC89C52RC 量产精简 |
| minimal | 4 | 128B | 32B | 100Hz | 核心 | 资源极度受限（最多 3 个 32B 动态栈） |
| standard | 4 | 128B | 32B | 100Hz | +Mutex | 一般应用（最多 3 个 32B 动态栈） |
| ipc | 8 | 128B | 32B | 500Hz | +Queue/Event/Sem/Mutex | 多任务协作（8 任务/内存池需外扩 XRAM，动态栈预算另见配置注释） |
| full | 8 | 256B | 48B | 1000Hz | 全部 | 扩展资源（需外扩 XRAM） |

> **内存池预算:** 每个动态任务栈除请求的 `stack_size` 外还有分配器块头/对齐开销。`8051_standard` 与 `8051_minimal` 的 128B 内存池最多容纳 3 个 32B 动态任务栈，因此 `src/main.c` 只创建 3 个动态任务；需要第 4 个任务时请增大 `HAL_MEM_POOL_SIZE`（必要时外扩 XRAM）或使用静态栈配置。`8051_stc89_prod` 使用 3 个 48B 静态栈且不启用堆。

### STM32 预设

| 预设 | 任务数 | 内存池 | 栈大小 | Tick | 功能 | 适用场景 |
|------|--------|--------|--------|------|------|----------|
| minimal | 8 | 256B | 128B | 1000Hz | 核心 | 裸机风格 |
| standard | 16 | 512B | 256B | 1000Hz | +Mutex | 典型应用 |
| ipc | 16 | 1024B | 256B | 1000Hz | +Queue/Event/Sem/Mutex | 多任务通信 |
| full | 32 | 2048B | 512B | 1000Hz | 全部 | 资源充足 |

## 自定义配置文件

配置文件格式为简单的 `KEY=VALUE`：

```ini
# 系统配置
HAL_FOSC=11059200
HAL_TICK_HZ=100
HAL_MAX_TASKS=4

# 内存配置（示例值，按任务数/栈开销预算）
HAL_MEM_POOL_SIZE=128
HAL_STACK_SIZE=32

# 功能开关 (0=禁用, 1=启用)
HAL_USE_QUEUE=0
HAL_USE_EVENT=0
HAL_USE_SEMAPHORE=0
HAL_USE_MUTEX=1
HAL_USE_SOFTWARE_TIMER=0
HAL_USE_IDLE_SLEEP=0
HAL_USE_WDT=0
HAL_USE_MEMORY=1
HAL_USE_TASK_CONTROL=1
HAL_USE_STACK_CANARY=0

# 调度配置
HAL_TIME_SLICE=0
```

创建自定义配置：

```bash
# 从现有预设复制并修改
cp configs/8051_standard.conf configs/my_app.conf
# 编辑 configs/my_app.conf...

# 应用
./scripts/kconfig.sh apply -f configs/my_app.conf
```

## 条件编译机制

所有可选模块的源文件使用 `#if HAL_USE_*` 条件编译：

```c
// src/rtos/queue.c
#include "kernel.h"
#include "rtos/queue.h"

#if HAL_USE_QUEUE
void queue_init(queue_t HAL_XDATA * queue, ...) {
    // ... implementation ...
}
// ... other queue functions ...
#endif /* HAL_USE_QUEUE */
```

头文件通过 `rtos.h` 自动裁剪：

```c
// include/rtos.h
#include "rtos/kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

#if HAL_USE_QUEUE
#include "rtos/queue.h"
#endif

#if HAL_USE_EVENT
#include "rtos/event.h"
#endif
// ...
```

**优势：**
- 无需修改 `platformio.ini` 的 `build_src_filter`
- 未启用的模块编译为空文件，不占用 Flash
- 配置变更只需运行一条命令

## 工作流程

```
./scripts/kconfig.sh apply 8051_minimal
           │
           ▼
  读取 configs/8051_minimal.conf
           │
           ▼
  生成 include/hal/hal_config.h
           │
           ▼
  pio run (编译时自动裁剪未启用模块)
```

## 系统要求

- `dialog` 1.3+ (用于 TUI 模式)
- 安装: `sudo apt install dialog` (Debian/Ubuntu)
- CLI 模式无需额外依赖

## 故障排除

### dialog 未安装

```
Error: 'dialog' is required for TUI mode but not installed.
```

安装 dialog：
```bash
sudo apt install dialog    # Debian/Ubuntu
sudo yum install dialog    # CentOS/RHEL
brew install dialog        # macOS
```

### 预设不存在

```
Error: Preset 'xxx' not found
```

运行 `./scripts/kconfig.sh list` 查看可用预设名称。

### 配置不生效

检查 `include/hal/hal_config.h` 是否已更新：
```bash
./scripts/kconfig.sh show
```

重新编译：
```bash
pio run --target clean
pio run
```
