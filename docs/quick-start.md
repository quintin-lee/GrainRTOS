# 快速开始

## 硬件平台

| 项目 | 说明 |
|------|------|
| MCU | STC89C52RC (8051 架构) |
| 内部 RAM | 256 字节 (idata) |
| 外部 RAM (xdata) | 256 字节 |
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

默认配置覆盖 120 个单元测试用例与 26 个集成测试用例（daemon 与 wait-queue 用例为条件编译）：默认运行 145 个用例 / 761 个断言；裁剪 `HAL_USE_WAIT_QUEUE=0` 为 144 个用例 / 734 个断言；启用 `HAL_USE_TIMER_DAEMON=1` 为 146 个用例 / 797 个断言。

| 模块 | 测试内容 |
|------|----------|
| Memory | 分配/释放/碎片/耗尽/合并 |
| Kernel | 创建/删除/挂起/恢复/调度/优先级校验 |
| Timer | 节拍计数/延时唤醒 |
| Mutex | 基础锁/优先级继承/多锁遍历/超时与挂起清理 |
| Semaphore | 计数/耗尽/最大值 |
| Event | 置位清除/WAIT ANY/WAIT ALL |
| Queue | FIFO/回绕/满条件 |
| Software Timer | 单次/周期/多定时器/daemon 延迟分发 |
| Integration | 多任务调度/事件驱动/IPC/栈校验/回归护栏 |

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
hal_u8 HAL_XDATA memory_pool[128];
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

8051 使用 XDATA 保存任务栈帧，任务运行期间共用 IDATA 工作栈并在切换时快照/恢复。`8051_standard` 默认 `HAL_MEM_POOL_SIZE=128`；考虑分配器块头、对齐与栈帧开销，最多容纳 3 个 32B 动态任务栈，因此 `src/main.c` 创建 3 个任务。需要第 4 个动态任务时应扩大内存池（必要时外扩 XRAM）或改用静态栈配置。

## Flash 使用统计

`8051_standard` 实测约占 6.7KB Flash（`scripts/check_sdcc_size.sh`：6818/8192B，XRAM 207/256B；PlatformIO 构建约为 7254/8192B）。`8051_stc89_prod` 纯静态量产配置占 2709/3584B Flash、XRAM 184/224B。启用可选模块前请用该脚本核对 Flash/XRAM 预算。

## 配置系统

GrainRTOS 提供基于 `dialog` 的 TUI 配置工具，支持按平台和场景一键切换配置。

### TUI 交互式菜单

```bash
./scripts/kconfig.sh
```

运行后进入图形菜单：
1. **选择平台** — 8051 或 STM32
2. **选择预设** — minimal / standard / ipc / full
3. **自定义编辑** — 使用表单修改每个参数
4. **加载文件** — 从 `.conf` 文件导入配置

### 预设列表

| 预设 | 平台 | 功能 | 资源/说明 |
|------|------|------|-----------|
| `8051_minimal` | 8051 | 调度器+内存 | 128B 池最多 3 个 32B 动态栈 |
| `8051_standard` | 8051 | +互斥锁 | 标准体积门禁约 6.7KB / 8KB Flash（6818/8192B） |
| `8051_ipc` | 8051 | +队列/事件/信号量/互斥锁 | 8 任务上限，128B 池仅容 3 个 32B 动态栈，需评估池/XRAM |
| `8051_full` | 8051 | 全部功能 | 8 任务/256B 池/48B 栈，需外扩 XRAM |
| `stm32_minimal` | STM32 | 调度器+内存 | 8 任务/256B 池/128B 栈 |
| `stm32_standard` | STM32 | +互斥锁 | 16 任务/512B 池/256B 栈 |
| `stm32_ipc` | STM32 | +队列/事件/信号量/互斥锁 | 16 任务/1024B 池/256B 栈 |
| `stm32_full` | STM32 | 全部功能 | 32 任务/2048B 池/512B 栈 |
| `8051_stc89_prod` | 8051 | 纯静态栈+WDT+Idle | 3×48B 静态栈，2709/3584B Flash，184/224B XRAM |

### CLI 快速切换

```bash
./scripts/kconfig.sh apply 8051_minimal     # 8051 最小配置
./scripts/kconfig.sh apply stm32_full       # STM32 全功能
./scripts/kconfig.sh show                   # 查看当前配置
./scripts/kconfig.sh diff 8051_minimal 8051_full  # 对比差异
```

### 配置参数说明

| 宏 | 说明 | 8051 典型值 | STM32 典型值 |
|----|------|------------|-------------|
| HAL_FOSC | 系统时钟 (Hz) | 11059200 | 72000000 |
| HAL_TICK_HZ | 系统节拍频率 | 100 | 1000 |
| HAL_MAX_TASKS | 最大任务数 | 4~8 | 16~32 |
| HAL_MEM_POOL_SIZE | 内存池大小 | 64~256 | 512~2048 |
| HAL_STACK_SIZE | 任务栈大小 | 32~48 | 128~512 |
| HAL_TIME_SLICE | 时间片 (ticks) | 0~10 | 10 |

> 所有源文件已通过 `#if HAL_USE_*` 条件编译自动裁剪，**无需修改 `platformio.ini`**。

## 配置参数

在 `include/hal/hal_config.h` 中修改:

```c
// 系统配置
#define HAL_FOSC          11059200UL   // 系统时钟 (Hz)
#define HAL_TICK_HZ       100          // 系统节拍频率 (Hz)
#define HAL_MAX_TASKS     4            // 最大任务数
#define HAL_MEM_POOL_SIZE 128          // 内存池大小
#define HAL_STACK_SIZE    32           // 任务栈大小
#define HAL_TIME_SLICE    0            // 时间片长度 (ticks)，0=禁用 tick 时间片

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

1. **使用 kconfig 切换到更小的预设**:
   ```bash
   ./scripts/kconfig.sh apply 8051_minimal
   ```

2. **使用 TUI 自定义配置** — 禁用不需要的模块:
   ```bash
   ./scripts/kconfig.sh
   # 选择 8051 → Custom → 将不需要的功能设为 0
   ```

3. **手动编辑预设文件** — 修改 `configs/8051_*.conf`:
   ```ini
   HAL_USE_QUEUE=0
   HAL_USE_EVENT=0
   HAL_USE_SEMAPHORE=0
   HAL_USE_SOFTWARE_TIMER=0
   ```
   然后应用: `./scripts/kconfig.sh apply -f configs/8051_minimal.conf`

4. **减小内存池和栈大小**:
   ```bash
   ./scripts/kconfig.sh
   # 选择 8051 → Custom → 减小 HAL_MEM_POOL_SIZE 和 HAL_STACK_SIZE
   ```

5. **检查当前 Flash 使用** — 编译后查看输出:
   ```
   Flash: [========= ]  88.5% (used 7254 bytes from 8192 bytes)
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

2. **优先级继承机制** — GrainRTOS 的互斥量内置优先级继承:
   - 当高优先级任务等待 mutex 时，自动提升持有者的优先级
   - 持有者释放 mutex 后，恢复原始优先级
   - 确保持有者不被中优先级任务抢占

3. **避免嵌套锁** — 不要在持有 mutex 时再获取另一个 mutex，可能导致死锁。

### 如何启用/禁用模块

**使用 kconfig (推荐):**

```bash
# 方法 1: TUI 菜单
./scripts/kconfig.sh
# 选择平台 → Custom → 修改功能开关 → Apply

# 方法 2: CLI 切换预设
./scripts/kconfig.sh apply 8051_full    # 启用全部
./scripts/kconfig.sh apply 8051_minimal # 仅核心

# 方法 3: 自定义配置文件
cp configs/8051_standard.conf configs/my_config.conf
# 编辑 my_config.conf，修改 HAL_USE_* 值
./scripts/kconfig.sh apply -f configs/my_config.conf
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
