/**
 * @file hal_sdcc_8051.h
 * @brief SDCC 8051 平台硬件抽象层
 * 
 * 为 SDCC 编译器下的 8051 架构提供硬件抽象。
 * 
 * @par 支持芯片:
 * - STC89C52RC
 * - AT89C52
 * - 其他兼容 8052 的芯片
 * 
 * @par 特性:
 * - 内存空间修饰符（__code, __xdata, __idata, __data）
 * - 临界区保护（EA 中断使能位）
 * - Timer0 配置（16 位定时器模式）
 * - 电源管理（空闲模式）
 * 
 * @author RTOS Team
 * @date 2026
 */

#ifndef HAL_SDCC_8051_H
#define HAL_SDCC_8051_H

#include <8052.h>

/**
 * @defgroup hal_sdcc_keywords SDCC 编译器关键字
 * @{
 */

/** @brief 代码空间修饰符（Flash/ROM） */
#define HAL_CODE        __code

/** @brief 外部 RAM 修饰符（XDATA 空间） */
#define HAL_XDATA       __xdata

/** @brief 内部 RAM 修饰符（高 128 字节） */
#define HAL_IDATA       __idata

/** @brief 直接寻址 RAM 修饰符（低 128 字节） */
#define HAL_DATA        __data

/** @brief 位变量类型 */
#define HAL_BIT_TYPE    __bit

/** @brief 中断函数修饰符 */
#define HAL_INTERRUPT   __interrupt

/** @} */

/**
 * @defgroup hal_sdcc_memory 内存大小定义
 * @{
 */

/** @brief 裸函数属性 */
#define HAL_NAKED       __naked

/** @brief 内部 RAM 大小（字节） */
#define HAL_RAM_SIZE    256

/** @brief 外部 RAM 大小（字节，STC89C52RC 为 256B） */
#define HAL_XRAM_SIZE   256

/** @brief Flash 程序存储器大小（字节） */
#define HAL_FLASH_SIZE  8192

/** @} */

/**
 * @defgroup hal_sdcc_critical 临界区宏
 * @{
 */

/** @brief 嵌套临界区函数（节省 8051 Flash 体积，支持保存/恢复 EA） */
extern void hal_enter_critical_8051(void);
extern void hal_exit_critical_8051(void);

/** @brief 进入临界区（支持嵌套，保存原 EA 状态） */
#define HAL_ENTER_CRITICAL()  hal_enter_critical_8051()

/** @brief 退出临界区（支持嵌套，最外层恢复原 EA 状态） */
#define HAL_EXIT_CRITICAL()   hal_exit_critical_8051()

/** @} */

/**
 * @defgroup hal_sdcc_timer Timer0 配置
 * @{
 */

/**
 * @brief Timer0 重载值计算（16 位模式）
 * 
 * 计算公式：Reload = 65536 - (FOSC / 12 / TICK_HZ)
 * 其中 FOSC 为系统时钟频率，TICK_HZ 为 tick 频率
 */
#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))

/** @brief Timer0 高字节重载值 */
#define HAL_TIMER0_HIGH()    ((unsigned char)(HAL_TIMER0_RELOAD() >> 8))

/** @brief Timer0 低字节重载值 */
#define HAL_TIMER0_LOW()     ((unsigned char)(HAL_TIMER0_RELOAD() & 0xFF))

/** @} */

/**
 * @defgroup hal_sdcc_gpio GPIO 宏
 * @{
 */

/** @brief 设置端口值 */
#define HAL_PORT_SET(port, val)  (port = (val))

/** @brief 读取端口值 */
#define HAL_PORT_READ(port)      (port)

/** @} */

/**
 * @defgroup hal_sdcc_wdt 看门狗宏
 * @{
 */

/** @brief 喂看门狗（STC89C52 无硬件看门狗，为空操作） */
#define HAL_WDT_FEED()  ((void)0)

/** @} */

/**
 * @defgroup hal_sdcc_power 电源管理
 * @{
 */

/** @brief 进入空闲模式（设置 PCON.0） */
#define HAL_ENTER_IDLE()  (PCON |= 0x01)

/** @} */

/**
 * @defgroup hal_sdcc_isr 中断向量定义
 * @{
 */

/** @brief Timer0 中断向量号（SDCC 需括号语法） */
#define HAL_ISR_TIMER0  (1)

/** @} */

#endif /* HAL_SDCC_8051_H */
