/**
 * @file hal_iar_8051.h
 * @brief IAR 8051 平台硬件抽象层
 * 
 * 为 IAR 8051 编译器提供硬件抽象。
 * 
 * @par 支持芯片:
 * - STC89C52RC
 * - AT89C52
 * - 其他兼容 8052 的芯片
 * 
 * @par 特性:
 * - 使用 IAR 内联函数控制中断
 * - 支持扩展语言模式
 * 
 * @author RTOS Team
 * @date 2026
 */

#ifndef HAL_IAR_8051_H
#define HAL_IAR_8051_H

#include <io8052.h>

/**
 * @defgroup hal_iar_keywords IAR 编译器关键字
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

/** @brief 无裸函数属性（IAR 使用 pragma 代替） */
#define HAL_NAKED

/** @} */

/**
 * @defgroup hal_iar_memory 内存大小定义
 * @{
 */

/** @brief 内部 RAM 大小（字节） */
#define HAL_RAM_SIZE    256

/** @brief 外部 RAM 大小（字节，STC89C52RC） */
#define HAL_XRAM_SIZE   256

/** @brief Flash 程序存储器大小（字节） */
#define HAL_FLASH_SIZE  8192

/** @} */

/**
 * @defgroup hal_iar_critical 临界区宏
 * @{
 */

/** @brief 启用 IAR 扩展语言模式 */
#pragma language=extended

/** @brief 包含 IAR 内联函数头文件 */
#include <intrinsics.h>

/** @brief 嵌套临界区深度与保存的中断标志 */
extern volatile unsigned char hal_critical_depth;
extern volatile unsigned char hal_saved_irq;

/** @brief 进入临界区（支持嵌套，保存原中断状态） */
#define HAL_ENTER_CRITICAL()  do { \
    unsigned char _prev_ie = __get_interrupt_state(); \
    __disable_interrupt(); \
    if (hal_critical_depth == 0) { hal_saved_irq = _prev_ie; } \
    if (hal_critical_depth < 255) { hal_critical_depth++; } \
} while(0)

/** @brief 退出临界区（支持嵌套，最外层恢复原中断状态） */
#define HAL_EXIT_CRITICAL()   do { \
    if (hal_critical_depth > 0) { \
        hal_critical_depth--; \
        if (hal_critical_depth == 0) { __set_interrupt_state(hal_saved_irq); } \
    } \
} while(0)

/** @} */

/**
 * @defgroup hal_iar_timer Timer0 配置
 * @{
 */

/** @brief Timer0 重载值计算（16 位模式） */
#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))

/** @brief Timer0 高字节重载值 */
#define HAL_TIMER0_HIGH()    ((unsigned char)(HAL_TIMER0_RELOAD() >> 8))

/** @brief Timer0 低字节重载值 */
#define HAL_TIMER0_LOW()     ((unsigned char)(HAL_TIMER0_RELOAD() & 0xFF))

/** @} */

/**
 * @defgroup hal_iar_gpio GPIO 宏
 * @{
 */

/** @brief 设置端口值 */
#define HAL_PORT_SET(port, val)  (port = (val))

/** @brief 读取端口值 */
#define HAL_PORT_READ(port)      (port)

/** @} */

/**
 * @defgroup hal_iar_wdt 看门狗宏
 * @{
 */

/** @brief 初始化看门狗（空操作） */
#define HAL_WDT_INIT()  ((void)0)

/** @brief 喂看门狗（空操作） */
#define HAL_WDT_FEED()  ((void)0)

/** @brief 是否由看门狗复位触发（返回 0） */
#define HAL_WDT_WAS_RESET()  (0)

/** @} */

/**
 * @defgroup hal_iar_power 电源管理
 * @{
 */

/** @brief 进入空闲模式（设置 PCON.0） */
#define HAL_ENTER_IDLE()  (PCON |= 0x01)

/** @} */

/**
 * @defgroup hal_iar_isr 中断向量定义
 * @{
 */

/** @brief Timer0 中断向量号 */
#define HAL_ISR_TIMER0  1

/** @} */

#endif /* HAL_IAR_8051_H */
