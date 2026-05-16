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
#define HAL_TIME_SLICE    5            // 时间片长度 (ticks)，0=禁用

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

## 故障排除

### Flash 内存不足

**症状:** 编译失败，提示 `Insufficient ROM/EPROM/FLASH memory` 或 Flash 使用超过 8KB。

**原因:** 8051 (STC89C52RC) 仅有 8KB Flash，启用过多模块会导致代码超出限制。

**解决方法:**

1. **禁用不需要的模块** — 在 `hal_config.h` 中将不用的功能开关设为 0:
   ```c
   #define HAL_USE_QUEUE           0
   #define HAL_USE_EVENT           0
   #define HAL_USE_SEMAPHORE       0
   #define HAL_USE_SOFTWARE_TIMER  0
   ```

2. **更新 `platformio.ini`** — 确保 `build_src_filter` 排除未启用的源文件:
   ```ini
   build_src_filter =
     +<*>
     -<rtos/queue.c>
     -<rtos/event.c>
     -<rtos/semaphore.c>
     -<rtos/software_timer.c>
   ```

3. **减小内存池和栈大小** — 如果 RAM 也紧张:
   ```c
   #define HAL_MEM_POOL_SIZE 48   // 从 64 减小
   #define HAL_STACK_SIZE    24   // 从 32 减小
   ```

4. **检查当前 Flash 使用** — 编译后查看输出:
   ```
   Flash: [======    ]  68.5% (used 5615 bytes from 8192 bytes)
   ```

### 栈溢出检测

**症状:** 系统行为异常、任务崩溃、数据被覆盖，但无明显错误提示。

**原因:** 任务栈大小不足，局部变量或函数调用链过深导致栈溢出。

**解决方法:**

1. **启用 Canary 检测** — 在 `hal_config.h` 中:
   ```c
   #define HAL_USE_STACK_CANARY  1
   ```

2. **定期检查栈状态** — 在调试任务中调用:
   ```c
   if (!mem_check_stack_canary(task_stack, STACK_SIZE)) {
       // 栈溢出! 增大 HAL_STACK_SIZE
   }
   ```

3. **增大栈大小** — 如果检测到溢出:
   ```c
   #define HAL_STACK_SIZE  48  // 从 32 增加到 48
   ```

4. **Canary 原理:** 任务创建时栈填充 `0xA5`，检查时如果发现 `0xA5` 被覆盖，说明栈已溢出。

### 优先级反转

**症状:** 高优先级任务长时间无法执行，系统响应延迟。

**原因:** 低优先级任务持有共享资源锁，中优先级任务抢占了低优先级任务，导致高优先级任务间接被阻塞。

```
优先级反转场景:
  Task_L (低优先级) 持有 mutex
  Task_H (高优先级) 等待 mutex → 阻塞
  Task_M (中优先级) 抢占 Task_L → Task_H 无法获得 mutex
```

**解决方法:**

1. **使用互斥量 (Mutex)** — 启用 `HAL_USE_MUTEX = 1`，使用 `mutex_take()` / `mutex_give()` 保护共享资源:
   ```c
   mutex_t HAL_XDATA shared_mutex;
   mutex_init(&shared_mutex);

   // 在任务中:
   if (mutex_take(&shared_mutex)) {
       // 访问共享资源
       mutex_give(&shared_mutex);
   }
   ```

2. **优先级继承机制** — MiniRTOS 的互斥量内置优先级继承:
   - 当高优先级任务等待 mutex 时，自动提升持有者的优先级
   - 持有者释放 mutex 后，恢复原始优先级
   - 确保持有者不被中优先级任务抢占

3. **避免嵌套锁** — 不要在持有 mutex 时再获取另一个 mutex，可能导致死锁。

### 如何启用/禁用模块

**步骤:**

1. **修改 `hal_config.h`** — 设置功能开关:
   ```c
   #define HAL_USE_QUEUE     1  // 启用队列
   #define HAL_USE_EVENT     1  // 启用事件组
   ```

2. **修改 `platformio.ini`** — 移除对应源文件的排除:
   ```ini
   build_src_filter =
     +<*>
     ; 移除 -<rtos/queue.c> 以启用队列
     ; 移除 -<rtos/event.c> 以启用事件组
     -<rtos/semaphore.c>
     -<rtos/software_timer.c>
   ```

3. **重新编译** — 运行 `pio run` 检查 Flash 使用:
   ```bash
   pio run
   ```

4. **验证功能** — 运行单元测试确保模块正常工作:
   ```bash
   bash scripts/run_host_tests.sh
   ```

**模块 Flash 占用参考:**

| 模块 | 约占用 Flash |
|------|-------------|
| 内核 (kernel + timer + memory) | ~3KB |
| HAL (context switch) | ~1.5KB |
| Mutex | ~0.5KB |
| Queue | ~0.8KB |
| Event | ~0.6KB |
| Semaphore | ~0.4KB |
| Software Timer | ~0.7KB |

## 下一步

- 阅读 [架构设计](architecture.md) 了解系统内部
- 查阅 [API 参考](api-reference.md) 了解所有函数
- 参考 [移植指南](porting.md) 移植到其他芯片
