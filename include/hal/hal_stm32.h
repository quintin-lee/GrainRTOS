/**
 * @file hal_stm32.h
 * @brief STM32 (Cortex-M) 平台硬件抽象层
 * 
 * 为 STM32 系列 MCU 提供硬件抽象，使用 STM32Cube 框架。
 * 
 * @par 支持芯片:
 * - STM32F103C8T6 (Cortex-M3)
 * - STM32F407VE (Cortex-M4)
 * 
 * @par 特性:
 * - 统一地址空间（无哈佛架构修饰符）
 * - 使用 SysTick 作为系统 tick 定时器
 * - 使用 PRIMASK 控制临界区
 * - 支持 WFI/WFE 低功耗模式
 * 
 * @author RTOS Team
 * @date 2026
 */

#ifndef HAL_STM32_H
#define HAL_STM32_H

#include <stdint.h>
#include <stddef.h>

/**
 * @defgroup hal_stm32_device 设备头文件
 * @{
 */

/** @brief 根据芯片型号包含对应的设备头文件 */
#if defined(STM32F103xB)
    #include "stm32f1xx.h"
#elif defined(STM32F407xx)
    #include "stm32f4xx.h"
#else
    #warning "Unknown STM32 device, using STM32F103xB defaults"
    #include "stm32f1xx.h"
    #define STM32F103xB
#endif

/** @} */

/**
 * @defgroup hal_stm32_keywords 编译器关键字
 * @{
 */

/** @brief 代码空间修饰符（Cortex-M 使用统一地址空间） */
#define HAL_CODE        const

/** @brief 外部 RAM 修饰符（空，Cortex-M 无哈佛架构） */
#define HAL_XDATA

/** @brief 内部 RAM 修饰符（空） */
#define HAL_IDATA

/** @brief 直接寻址 RAM 修饰符（空） */
#define HAL_DATA

/** @brief 位变量类型（空） */
#define HAL_BIT_TYPE

/** @brief 中断修饰符（空，Cortex-M 使用 NVIC） */
#define HAL_INTERRUPT

/** @brief 裸函数属性（用于上下文切换） */
#define HAL_NAKED       __attribute__((naked))

/** @} */

/**
 * @defgroup hal_stm32_memory 内存大小定义
 * @{
 */

#if defined(STM32F407xx)
/** @brief SRAM 大小（字节，STM32F407VE/VG 主 SRAM） */
#define HAL_RAM_SIZE    131072
/** @brief 外部 RAM 大小（通常无外部 RAM） */
#define HAL_XRAM_SIZE   0
/** @brief Flash 大小（字节，STM32F407VE） */
#define HAL_FLASH_SIZE  524288
#else
/** @brief SRAM 大小（字节，以 STM32F103C8T6 为例） */
#define HAL_RAM_SIZE    20480
/** @brief 外部 RAM 大小（通常无外部 RAM） */
#define HAL_XRAM_SIZE   0
/** @brief Flash 大小（字节，以 STM32F103C8T6 为例） */
#define HAL_FLASH_SIZE  65536
#endif

/** @} */

/**
 * @defgroup hal_stm32_critical 临界区宏
 * @{
 */

/** @brief 嵌套临界区深度与保存的中断屏蔽寄存器值 */
extern volatile uint32_t hal_critical_depth;
extern volatile uint32_t hal_saved_irq;

/**
 * @brief 可选 BASEPRI 临界区模式（默认 0=PRIMASK，兼容无 __NVIC_PRIO_BITS 环境）
 *
 * 启用 HAL_USE_BASEPRI=1 后，临界区仅屏蔽优先级值 >= HAL_MAX_SYSCALL_INTERRUPT_PRIORITY
 * 的中断，允许更高优先级外设中断继续实时响应（这些 ISR 不得调用 RTOS API）。
 */
#ifndef HAL_USE_BASEPRI
#define HAL_USE_BASEPRI  0
#endif

#if HAL_USE_BASEPRI && defined(__NVIC_PRIO_BITS)
#ifndef HAL_MAX_SYSCALL_INTERRUPT_PRIORITY
#define HAL_MAX_SYSCALL_INTERRUPT_PRIORITY  ((uint32_t)(5U << (8U - __NVIC_PRIO_BITS)))
#endif

static inline void hal_enter_critical_stm32(void) {
    uint32_t basepri;
    __asm volatile(
        "mrs %0, basepri\n\t"
        "msr basepri_max, %1\n\t"
        "dsb\n\t"
        "isb"
        : "=&r"(basepri)
        : "r"(HAL_MAX_SYSCALL_INTERRUPT_PRIORITY)
        : "memory"
    );
    if (hal_critical_depth == 0) {
        hal_saved_irq = basepri;
    }
    if (hal_critical_depth < 0xFFFFFFFFUL) {
        hal_critical_depth++;
    }
}

static inline void hal_exit_critical_stm32(void) {
    if (hal_critical_depth > 0) {
        hal_critical_depth--;
        if (hal_critical_depth == 0) {
            __asm volatile(
                "msr basepri, %0\n\t"
                "isb"
                :
                : "r"(hal_saved_irq)
                : "memory"
            );
        }
    }
}
#else
/**
 * @brief 进入临界区（支持嵌套，保存并关闭 PRIMASK）
 */
static inline void hal_enter_critical_stm32(void) {
    uint32_t primask;
    __asm volatile("mrs %0, primask\n\tcpsid i" : "=r"(primask) : : "memory");
    if (hal_critical_depth == 0) {
        hal_saved_irq = primask;
    }
    if (hal_critical_depth < 0xFFFFFFFFUL) {
        hal_critical_depth++;
    }
}

/**
 * @brief 退出临界区（支持嵌套，最外层恢复 PRIMASK）
 */
static inline void hal_exit_critical_stm32(void) {
    if (hal_critical_depth > 0) {
        hal_critical_depth--;
        if (hal_critical_depth == 0) {
            __asm volatile("msr primask, %0" : : "r"(hal_saved_irq) : "memory");
        }
    }
}
#endif /* HAL_USE_BASEPRI */

/**
 * @brief SysTick 中断优先级（传给 NVIC_SetPriority，为未左移的 CMSIS 数值 0..((1<<__NVIC_PRIO_BITS)-1)）
 *
 * 注意：HAL_MAX_SYSCALL_INTERRUPT_PRIORITY 是左移后的 BASEPRI 寄存器值，二者单位不同。
 */
#ifndef HAL_SYSTICK_PRIORITY
#if defined(__NVIC_PRIO_BITS)
#define HAL_SYSTICK_PRIORITY  ((uint32_t)((1U << __NVIC_PRIO_BITS) - 2U))
#else
#define HAL_SYSTICK_PRIORITY  0xFEU
#endif
#endif

/** @brief 进入临界区宏 */
#define HAL_ENTER_CRITICAL()  hal_enter_critical_stm32()

/** @brief 退出临界区宏 */
#define HAL_EXIT_CRITICAL()   hal_exit_critical_stm32()

/** @} */

/**
 * @defgroup hal_stm32_timer 定时器配置
 * @{
 */

/**
 * @brief SysTick 重载值计算
 * 
 * 计算公式：Reload = SystemCoreClock / TICK_HZ
 */
#define HAL_TIMER_RELOAD()  (SystemCoreClock / HAL_TICK_HZ)

/** @} */

/**
 * @defgroup hal_stm32_gpio GPIO 宏
 * @{
 */

/** @brief 设置端口值（STM32 HAL 风格） */
#define HAL_PORT_SET(port, val)  (port->ODR = (val))

/** @brief 读取端口值 */
#define HAL_PORT_READ(port)      (port->IDR)

/** @} */

/**
 * @defgroup hal_stm32_wdt 看门狗宏
 * @{
 */

/** @brief 初始化看门狗（IWDG，当前为空操作） */
#define HAL_WDT_INIT()  ((void)0)

/** @brief 喂看门狗（IWDG，当前为空操作） */
#define HAL_WDT_FEED()  ((void)0)

/** @brief 是否由看门狗复位触发（当前返回 0） */
#define HAL_WDT_WAS_RESET()  (0)

/** @} */

/**
 * @defgroup hal_stm32_power 电源管理
 * @{
 */

/** @brief 进入空闲模式（WFI 指令） */
#define HAL_ENTER_IDLE()  __asm volatile("wfi")

/** @} */

/**
 * @defgroup hal_stm32_types 类型定义
 * @{
 */

/** @brief 8 位无符号整数 */
typedef uint8_t   hal_u8;

/** @brief 8 位有符号整数 */
typedef int8_t    hal_s8;

/** @brief 16 位无符号整数 */
typedef uint16_t  hal_u16;

/** @brief 16 位有符号整数 */
typedef int16_t   hal_s16;

/** @brief 32 位无符号整数 */
typedef uint32_t  hal_u32;

/** @brief 32 位有符号整数 */
typedef int32_t   hal_s32;

/** @brief 无符号尺寸类型 */
typedef uint32_t  hal_size_t;

/** @brief tick 计数器类型（长计数） */
typedef uint32_t  hal_tick_count_t;

/** @brief tick 计数类型（短延时） */
typedef uint32_t  hal_tick_t;

/** @brief 函数指针类型（用于任务入口） */
typedef void (*hal_func_ptr_t)(void);

/** @brief 通用指针 */
typedef void*     hal_ptr_t;

/** @brief 任务 ID 类型 */
typedef int       hal_task_id_t;

/** @brief 优先级类型 */
typedef hal_u8    hal_priority_t;

/** @} */

/**
 * @defgroup hal_stm32_constants 常量定义
 * @{
 */

/** @brief 布尔类型 */
typedef hal_u8    hal_bool;
#define HAL_TRUE  ((hal_bool)1)
#define HAL_FALSE ((hal_bool)0)

/** @brief 位操作宏 */
#define HAL_BIT(n)              ((hal_u8)(1U << (n)))
#define HAL_SET_BIT(var, n)     ((var) |= HAL_BIT(n))
#define HAL_CLEAR_BIT(var, n)   ((var) &= ~HAL_BIT(n))
#define HAL_TOGGLE_BIT(var, n)  ((var) ^= HAL_BIT(n))
#define HAL_CHECK_BIT(var, n)   (((var) & HAL_BIT(n)) != 0)

/** @brief 无效任务 ID */
#define HAL_TASK_ID_INVALID  (-1)

/** @brief 空指针 */
#define HAL_NULL             ((void*)0)

/** @} */

/**
 * @defgroup hal_stm32_priority 优先级常量
 * @{
 */

/** @brief 最高优先级 */
#define HAL_PRIORITY_HIGHEST  ((hal_priority_t)0)

/** @brief 高优先级 */
#define HAL_PRIORITY_HIGH     ((hal_priority_t)1)

/** @brief 普通优先级 */
#define HAL_PRIORITY_NORMAL   ((hal_priority_t)2)

/** @brief 低优先级 */
#define HAL_PRIORITY_LOW      ((hal_priority_t)3)

/** @brief 空闲优先级（最低） */
#define HAL_PRIORITY_IDLE     ((hal_priority_t)4)

/** @} */

/**
 * @defgroup hal_stm32_status 状态码
 * @{
 */

/** @brief 统一状态码类型 */
typedef hal_u8 hal_status_t;

/** @brief 操作成功 */
#define HAL_OK              ((hal_status_t)0x00)

/** @brief 操作失败 */
#define HAL_ERROR           ((hal_status_t)0x01)

/** @brief 资源忙 */
#define HAL_BUSY            ((hal_status_t)0x02)

/** @brief 操作超时 */
#define HAL_TIMEOUT         ((hal_status_t)0x03)

/** @brief 无数据 */
#define HAL_NO_DATA         ((hal_status_t)0x04)

/** @brief 参数无效 */
#define HAL_INVALID_PARAM   ((hal_status_t)0x05)

/** @brief 内存不足 */
#define HAL_NO_MEMORY       ((hal_status_t)0x06)

/** @} */

/**
 * @defgroup hal_stm32_isr 中断向量
 * @{
 */

/** @brief ISR 向量（Cortex-M 由启动代码处理，不需要定义） */
#define HAL_ISR_TIMER0

/** @} */

#endif /* HAL_STM32_H */
