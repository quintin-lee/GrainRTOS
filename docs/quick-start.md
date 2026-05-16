# 快速开始

## 硬件平台

| 项目 | 说明 |
|------|------|
| MCU | STC89C52RC (8051 架构) |
| 内部 RAM | 256 字节 (idata) |
| 外部 RAM (xdata) | 512 字节 |
| Flash | 8KB |
| 开发环境 | PlatformIO + SDCC |
| 编译模型 | model-small |
| 调度模式 | **抢占式** (Timer0 ISR 触发上下文切换) |

## 环境搭建

### 1. 安装 PlatformIO

```bash
# 使用 pip 安装
pip install platformio

# 或使用 PlatformIO IDE (VS Code 扩展)
```

### 2. 克隆项目

```bash
git clone <repository-url>
cd os
```

### 3. 构建项目

```bash
# 编译
pio run

# 清理构建产物
pio run --target clean

# 构建并生成 compile_commands.json (用于 IDE 代码导航)
bash scripts/build_and_simulate.sh
```

### 4. 仿真测试

```bash
# 运行 ucSim 仿真
bash scripts/build_and_simulate.sh

# 验证任务切换
bash scripts/verify_task_switch.sh
```

### 5. Host-based 单元测试

```bash
# 在 x86/Linux 上运行单元测试 (无需 8051 硬件)
bash scripts/run_host_tests.sh
```

测试覆盖 8 个模块、40 个用例、151 个断言:

| 模块 | 用例数 | 测试内容 |
|------|--------|----------|
| Memory | 7 | 分配/释放/碎片/耗尽 |
| Kernel | 8 | 创建/删除/挂起/恢复/调度/优先级 |
| Timer | 3 | 节拍计数/延时唤醒 |
| Mutex | 4 | 基础锁/优先级继承 |
| Semaphore | 3 | 计数/耗尽/最大值 |
| Event | 4 | 置位清除/WAIT ANY/WAIT ALL |
| Queue | 5 | FIFO/回绕/满条件 |
| Software Timer | 8 | 单次/周期/多定时器 |

**工作原理:** 通过 `hal_host.h` 提供硬件 stub 实现，`host_test_tick()` 模拟系统节拍，`hal_context_switch()` 直接调用调度器。所有 RTOS 模块逻辑在 x86 上完全可测试。

## 编写应用程序

### 最小示例

```c
#include <8052.h>
#include "rtos.h"

void led_task(void) {
    while (1) {
        P1 ^= 0x01;      // 翻转 LED
        task_delay(50);  // 延时 50 ticks (500ms @ 100Hz)
    }
}

void main(void) {
    kernel_init();                                    // 1. 初始化内核
    mem_init(memory_pool, sizeof(memory_pool));       // 2. 初始化内存

    task_create(led_task, HAL_PRIORITY_HIGH, 32);     // 3. 创建任务
    start_rtos();                                     // 4. 启动调度器

    while (1);                                        // 永不执行
}
```

### 完整示例 (多任务 + IPC)

```c
#include <8052.h>
#include "rtos.h"

#define STACK_SIZE 32

// 全局资源
hal_u8 HAL_XDATA memory_pool[64];
hal_u8 HAL_XDATA queue_buffer[4];
queue_t HAL_XDATA msg_queue;
semaphore_t HAL_XDATA data_sem;

// 任务 1: 生产者
void producer_task(void) {
    hal_u8 count = 0;
    while (1) {
        if (!queue_full(&msg_queue)) {
            queue_send(&msg_queue, count);
            sem_give(&data_sem);
            count++;
        }
        task_delay(100);
    }
}

// 任务 2: 消费者
void consumer_task(void) {
    hal_u8 data;
    while (1) {
        if (sem_take(&data_sem)) {
            queue_receive(&msg_queue, &data);
            P2 = data;  // 输出到端口
        }
        task_delay(10);
    }
}

void main(void) {
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));

    queue_init(&msg_queue, queue_buffer, sizeof(queue_buffer));
    sem_init(&data_sem, 0, 10);

    task_create(producer_task, HAL_PRIORITY_NORMAL, STACK_SIZE);
    task_create(consumer_task, HAL_PRIORITY_NORMAL, STACK_SIZE);

    start_rtos();
    while (1);
}
```

## 构建命令

| 命令 | 说明 |
|------|------|
| `pio run` | 编译项目 |
| `pio run --target clean` | 清理构建产物 |
| `pio run --target upload` | 上传到目标板 |
| `pio run --target compiledb` | 生成 compile_commands.json |
| `bash scripts/build_and_simulate.sh` | 构建 + 仿真 |
| `bash scripts/verify_task_switch.sh` | 验证任务切换 |

## 内存布局

```
+-------------------+ 0x0000 (xdata)
|   内存池 (64B)     |   mem_pool
+-------------------+
| 任务1 栈 (32B)     |   task1_stack
+-------------------+
| 任务2 栈 (32B)     |   task2_stack
+-------------------+
| 任务3 栈 (32B)     |   task3_stack
+-------------------+
| 任务4 栈 (32B)     |   task4_stack
+-------------------+
| 消息队列缓冲 (4B)  |   queue_buffer
+-------------------+
|      空闲          |
+-------------------+ 0x0200 (xdata end)
```

## xdata 使用统计

| 项目 | 大小 |
|------|------|
| task_table (4 × 15B) | 60B |
| memory_pool | 64B |
| queue_buffer | 4B |
| 任务栈 (4 × 32B) | 128B |
| 全局变量 | ~10B |
| **合计** | **~266B / 512B** |

## Flash 使用统计

| 项目 | 大小 |
|------|------|
| RTOS 核心 (kernel, timer, memory) | ~3KB |
| HAL (context_sdcc_8051 + headers) | ~1.5KB |
| Mutex (优先级继承) | ~0.5KB |
| 应用代码 (main.c) | ~0.5KB |
| **合计** | **~5.5KB / 8KB (67.8%)** |

> **注意:** Queue/Event/Semaphore/Software Timer 模块因 Flash 限制默认在 `platformio.ini` 中排除。可通过修改 `hal_config.h` 中的功能开关和 `platformio.ini` 的 `build_src_filter` 按需启用。

## 配置参数

在 `include/hal/hal_config.h` 中修改:

```c
// 系统配置
#define HAL_FOSC          11059200UL   // 系统时钟 (Hz)
#define HAL_TICK_HZ       100          // 系统节拍频率 (Hz)
#define HAL_MAX_TASKS     4            // 最大任务数
#define HAL_MEM_POOL_SIZE 64           // 内存池大小
#define HAL_STACK_SIZE    32           // 任务栈大小

// 功能开关 (按需启用以节省 Flash)
#define HAL_USE_QUEUE           0      // 消息队列
#define HAL_USE_EVENT           0      // 事件标志组
#define HAL_USE_SEMAPHORE       0      // 信号量
#define HAL_USE_MUTEX           1      // 互斥量 (带优先级继承)
#define HAL_USE_SOFTWARE_TIMER  0      // 软件定时器
#define HAL_USE_STACK_CANARY    0      // 栈溢出检测
#define HAL_USE_IDLE_SLEEP      0      // 空闲模式省电
#define HAL_USE_WDT             0      // 看门狗
```

> 启用模块后，需在 `platformio.ini` 的 `build_src_filter` 中移除对应的排除项。

## 下一步

- 阅读 [架构设计](architecture.md) 了解系统内部
- 查阅 [API 参考](api-reference.md) 了解所有函数
- 参考 [移植指南](porting.md) 移植到其他芯片
