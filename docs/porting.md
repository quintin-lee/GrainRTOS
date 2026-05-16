# 移植指南

## 概述

MiniRTOS 通过硬件抽象层 (HAL) 实现跨平台移植。移植到新芯片只需实现对应的 HAL 文件。

## 目录结构

```
include/hal/
├── hal.h              # HAL 主入口（自动检测编译器）
├── hal_config.h       # 集中配置
├── hal_types.h        # 统一类型定义
├── hal_sdcc_8051.h    # SDCC 8051 参考实现
└── hal_keil_8051.h    # Keil C51 参考实现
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

### 3. 配置 hal_config.h

```c
// 系统时钟 (Hz)
#define HAL_FOSC 11059200UL

// 系统节拍频率 (Hz)
#define HAL_TICK_HZ 100

// 最大任务数
#define HAL_MAX_TASKS 4

// 内存池大小
#define HAL_MEM_POOL_SIZE 64

// 任务栈大小
#define HAL_STACK_SIZE 32

// 功能开关
#define HAL_USE_QUEUE      1
#define HAL_USE_EVENT      1
#define HAL_USE_SEMAPHORE  1
#define HAL_USE_IDLE_SLEEP 0
#define HAL_USE_WDT        0
```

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
| 简单寄存器保存 | 完整寄存器栈帧 (R0-R3, R12, LR, PC, xPSR) |

### Keil C51 移植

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

## 验证移植

1. 编译通过
2. 运行 `scripts/verify_task_switch.sh`
3. 确认所有 7 项测试通过

## 常见问题

### Q: 如何确认临界区实现正确？

确保 `HAL_ENTER_CRITICAL()` 和 `HAL_EXIT_CRITICAL()` 正确开关全局中断，且支持嵌套。

### Q: 内存修饰符必须实现吗？

对于统一地址空间的芯片 (如 ARM)，`HAL_XDATA` 等可以定义为空。

### Q: 定时器必须用 Timer0 吗？

可以使用任何定时器，只需确保 `HAL_TIMER0_HIGH/LOW` 返回正确的重载值。

### Q: 如何处理不同编译器类型大小差异？

在 `hal_types.h` 中针对编译器定义类型，或使用 `stdint.h` 标准类型。
