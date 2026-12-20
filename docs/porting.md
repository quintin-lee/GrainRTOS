# 移植指南

## 概述

GrainRTOS 通过硬件抽象层 (HAL) 实现跨平台移植。移植到新芯片只需实现对应的 HAL 文件。

## 目录结构

```
include/hal/
├── hal.h              # HAL 主入口（自动检测编译器）
├── hal_config.h       # 集中配置
├── hal_types.h        # 统一类型定义
├── hal_gpio.h         # GPIO 操作宏
├── hal_sdcc_8051.h    # SDCC 8051 参考实现
├── hal_keil_8051.h    # Keil C51 参考实现
├── hal_stm32.h        # STM32 (Cortex-M) 参考实现
└── hal_host.h         # Host/x86 测试实现

src/hal/
├── context_sdcc_8051.c # SDCC 8051 上下文切换实现
├── context_keil_8051.c # Keil C51 上下文切换实现
└── context_stm32.c     # STM32 (Cortex-M) PendSV 上下文切换
```

## 移植步骤

### 1. 创建 HAL 文件

创建 `include/hal/hal_your_platform.h`：

```c
#ifndef HAL_YOUR_PLATFORM_H
#define HAL_YOUR_PLATFORM_H

// 包含芯片头文件
#include "your_chip.h"

// ============================================================
// 编译器关键字
// ============================================================

#define HAL_CODE        __code          // 代码空间修饰符
#define HAL_XDATA       __xdata         // 外部 RAM 修饰符
#define HAL_IDATA       __idata         // 内部 RAM 修饰符
#define HAL_DATA        __data          // 直接寻址 RAM
#define HAL_BIT_TYPE    __bit           // 位变量
#define HAL_INTERRUPT   __interrupt     // 中断函数修饰符

// ============================================================
// 内存大小
// ============================================================

#define HAL_RAM_SIZE    256             // 内部 RAM
#define HAL_XRAM_SIZE   512             // 外部 RAM
#define HAL_FLASH_SIZE  8192            // Flash 大小

// ============================================================
// 临界区
// ============================================================

#define HAL_ENTER_CRITICAL()  do { EA = 0; } while(0)
#define HAL_EXIT_CRITICAL()   do { EA = 1; } while(0)

// ============================================================
// 定时器配置
// ============================================================

#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))
#define HAL_TIMER0_HIGH()    ((hal_u8)(HAL_TIMER0_RELOAD() >> 8))
#define HAL_TIMER0_LOW()     ((hal_u8)(HAL_TIMER0_RELOAD() & 0xFF))

// ============================================================
// GPIO
// ============================================================

#define HAL_PORT_SET(port, val)  (port = (val))
#define HAL_PORT_READ(port)      (port)

// ============================================================
// 看门狗
// ============================================================

#define HAL_WDT_FEED()  ((void)0)

// ============================================================
// 电源管理
// ============================================================

#define HAL_ENTER_IDLE()  (PCON |= 0x01)

// ============================================================
// 中断向量
// ============================================================

#define HAL_ISR_TIMER0  1

#endif
```

### 2. 注册到 HAL 主入口

编辑 `include/hal/hal.h`，添加编译器检测：

```c
#elif defined(YOUR_COMPILER_MACRO)
    #include "hal/hal_your_platform.h"
```

### 2.5. 实现上下文切换

创建 `src/hal/context_your_platform.c`，实现以下函数：

```c
// src/hal/context_your_platform.c
#include "hal/hal.h"
#include "rtos/kernel.h"

// 保存当前任务寄存器到栈
void hal_context_save(void) {
    // 芯片相关的寄存器保存逻辑
    // 通常需要保存: ACC, B, PSW, DPL, DPH, R0-R7
}

// 从栈恢复下一任务寄存器
void hal_context_restore(void) {
    // 芯片相关的寄存器恢复逻辑
    // 按相反顺序弹出寄存器
}

// 完整上下文切换流程
void hal_context_switch(void) {
    extern tcb_t task_table[];
    extern hal_task_id_t current_task;
    extern void scheduler(void);

    // 1. 保存当前 SP
    task_table[current_task].stack_ptr = (hal_u8 HAL_XDATA *)SP;

    // 2. 调用调度器
    scheduler();

    // 3. 加载下一任务 SP
    SP = (hal_u8)(task_table[current_task].stack_ptr);

    // 4. 恢复下一任务上下文
    hal_context_restore();
}

// 初始化任务栈帧
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 HAL_XDATA * sp = stack + stack_size - 1;

    // 清零寄存器区域
    *sp-- = 0x00;  // R7
    // ... 其他寄存器
    *sp-- = 0x00;  // R0
    *sp-- = 0x00;  // PSW

    // 设置返回地址 (任务函数入口)
    hal_u16 addr = (hal_u16)task_func;
    *sp-- = (hal_u8)(addr & 0xFF);   // PCL
    *sp-- = (hal_u8)(addr >> 8);      // PCH
}
```

在 `include/hal/hal.h` 中声明这些函数：

```c
// HAL API - Context Switching
void hal_context_save(void);
void hal_context_restore(void);
void hal_context_switch(void);
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);
```

### 3. 配置 hal_config.h

```c
// 系统时钟 (Hz)
#define HAL_FOSC 11059200UL

// 系统节拍频率 (Hz)
#define HAL_TICK_HZ 100

// 最大任务数
#define HAL_MAX_TASKS 4

// 内存池大小
#define HAL_MEM_POOL_SIZE 128

// 任务栈大小
#define HAL_STACK_SIZE 32

// 功能开关 (使用 #ifndef 保护，允许命令行 -D 覆盖)
#define HAL_USE_QUEUE      1
#define HAL_USE_EVENT      1
#define HAL_USE_SEMAPHORE  1
#define HAL_USE_IDLE_SLEEP 0
#define HAL_USE_WDT        0
```

> **注意:** `hal_config.h` 中所有功能开关均使用 `#ifndef` 保护，允许在编译命令行通过 `-DHAL_USE_QUEUE=1` 等方式覆盖默认值。这在 Host-based 测试中用于启用所有模块。

### 4. 配置 hal_types.h (可选)

如果编译器支持 `stdint.h`，可以使用标准类型：

```c
// 在 hal_types.h 中取消注释:
#include <stdint.h>
typedef uint8_t   hal_u8;
typedef int8_t    hal_s8;
typedef uint16_t  hal_u16;
typedef int16_t   hal_s16;
typedef uint32_t  hal_u32;
typedef int32_t   hal_s32;
```

## 平台示例

### STM32 (Cortex-M) 移植要点

STM32 与 8051 架构差异较大，需要额外工作：

```c
// hal_stm32.h 示例
#define HAL_CODE        const           // Cortex-M 统一地址空间
#define HAL_XDATA                       // 无修饰符
#define HAL_IDATA
#define HAL_DATA
#define HAL_BIT_TYPE
#define HAL_INTERRUPT                   // 使用 NVIC

#define HAL_ENTER_CRITICAL()  __disable_irq()
#define HAL_EXIT_CRITICAL()   __enable_irq()

// 使用 SysTick 替代 Timer0
#define HAL_TICK_HZ       1000          // 1kHz
```

**上下文切换差异：**

| 8051 | STM32 |
|------|-------|
| 修改 SP 寄存器 | PendSV 异常处理 |
| 8 位栈指针 | MSP/PSP 双栈指针 |
| 共享 IDATA + XDATA 快照切换 (16B 初始帧，bank 0) | 完整寄存器栈帧 (R0-R3, R12, LR, PC, xPSR + R4-R11，68B 初始帧) |
| `hal_context_save()` 使用 `__naked` 内联汇编 | 使用 `__attribute__((naked))` 或纯汇编 |
| RETI 返回任务 | 异常返回 (BX LR with EXC_RETURN) |

**STM32 上下文切换示例框架：**

```c
// src/hal/context_stm32.c
void hal_context_save(void) {
    // 由 PendSV Handler 自动处理
}

void PendSV_Handler(void) __attribute__((naked)) {
    __asm volatile(
        "mrs r0, psp\n"
        "stmdb r0!, {r4-r11}\n"
        "str r0, [r1]\n"         // 保存 PSP 到当前任务 TCB
        // ... 调用 scheduler
        "ldr r0, [r1]\n"         // 加载下一任务 PSP
        "ldmia r0!, {r4-r11}\n"
        "msr psp, r0\n"
        "bx lr\n"
    );
}
```

### Keil C51 移植（Experimental）

> **状态：Experimental / 未在商业 Keil C51/A51 工具链上验证。** 当前仅通过 mock 头文件完成了 C 语法与汇编配对检查，切勿直接用于量产，需先在真实 Keil 环境完成汇编、链接与仿真测试。

Keil 与 SDCC 语法略有不同：

```c
// hal_keil_8051.h
#define HAL_CODE        code
#define HAL_XDATA       xdata
#define HAL_IDATA       idata
#define HAL_DATA        data
#define HAL_BIT_TYPE    bit
#define HAL_INTERRUPT   interrupt
```

**上下文切换实现 (`src/hal/context_keil_8051.c`):**

Keil C51 使用 `#pragma asm` / `#pragma endasm` 进行内联汇编，并使用 `#pragma NOAREGS` 防止寄存器优化：

```c
#pragma NOAREGS
void hal_context_save(void) {
    #pragma asm
        push acc
        push b
        push psw
        push dpl
        push dph
        push ar0
        push ar1
        push ar2
        push ar3
        push ar4
        push ar5
        push ar6
        push ar7
    #pragma endasm
}
```

**Keil 项目配置步骤:**

1. 打开 Keil uVision
2. 创建新项目，添加 `src/rtos/*.c`、`src/main.c`、`src/hal/context_keil_8051.c` 和 **`src/hal/port_keil_8051.a51`**（排除 SDCC/IAR/STM32 版本）
3. 添加包含路径: `include/`, `include/rtos/`, `include/hal/`
4. 在预处理器定义中添加 `__KEIL__` 或 `__C51__`
5. 保持所有任务与中断使用 **register bank 0**（不要写 `using 1..3`）
6. **关键**：Keil C51 默认对局部变量做静态 overlay 分配；跨任务共用的辅助函数请标记 `reentrant`，或在 BL51/LX51 中配置 `OVERLAY (* ~ (task1, task2, ...))`
7. 16 位栈指针已拆为端序无关的 `HAL_NEXT_XPTR_LO` / `HAL_NEXT_XPTR_HI`（兼容 Keil 大端整数）
8. 注意：当前 Linux 验证环境未安装商业 Keil C51/A51，需在 Keil 工具链上完成最终汇编、链接 map 核对（无参函数大写符号名）与仿真验证

### IAR 8051 移植（Experimental）

> **状态：Experimental / 未在商业 IAR EW8051/A8051 工具链上验证。** 当前仅通过 mock 头文件完成了 C 语法与汇编配对检查，切勿直接用于量产，需先在真实 IAR 环境完成汇编、链接与仿真测试。

IAR Embedded Workbench for 8051 使用独立的 A8051 汇编模块 `src/hal/port_iar_8051.s51` 与 C 运行时 `src/hal/context_iar_8051.c`（15 字节升序栈帧：2B PC + 13 个寄存器，不含 SDCC `_bp`）。

**IAR 项目配置步骤:**

1. 打开 IAR Embedded Workbench for 8051
2. 创建新项目，添加 `src/rtos/*.c`、`src/main.c`、`src/hal/context_iar_8051.c` 和 **`src/hal/port_iar_8051.s51`**（排除 SDCC/Keil/STM32 版本）
3. 添加包含路径: `include/`, `include/rtos/`, `include/hal/`
4. 在预处理器定义中添加 `__IAR__`
5. 选择 classic/near/tiny/small **2 字节 PC** 代码模型（若使用 banked/far 模型需将 `CONTEXT_FRAME_SIZE` 扩展为含 bank 字节）
6. 保持所有任务与中断使用 **register bank 0**（不要写 `__using(1..3)`）
7. 若多个任务共享辅助函数，请在 IAR 中启用 reentrant stack locals
8. 注意：当前 Linux 验证环境未安装商业 IAR A8051，需在 IAR 工具链上完成最终汇编、链接与仿真验证

## 验证移植

1. 编译通过: `pio run`
2. 确认 Flash 使用率在芯片限制内 (STC89C52RC: 8KB)
3. 运行 ucSim 仿真: `bash scripts/build_and_simulate.sh`
4. 验证任务切换: `bash scripts/verify_task_switch.sh`
5. 运行 Host-based 测试: `bash scripts/run_host_tests.sh` (确保 RTOS 逻辑正确)
6. 确认所有测试项通过

## 常见问题

### Q: 如何确认临界区实现正确？

确保 `HAL_ENTER_CRITICAL()` 和 `HAL_EXIT_CRITICAL()` 正确开关全局中断，且支持嵌套。

### Q: 内存修饰符必须实现吗？

对于统一地址空间的芯片 (如 ARM)，`HAL_XDATA` 等可以定义为空。

### Q: 定时器必须用 Timer0 吗？

可以使用任何定时器，只需确保 `HAL_TIMER0_HIGH/LOW` 返回正确的重载值。

### Q: 如何处理不同编译器类型大小差异？

在 `hal_types.h` 中针对编译器定义类型，或使用 `stdint.h` 标准类型。
