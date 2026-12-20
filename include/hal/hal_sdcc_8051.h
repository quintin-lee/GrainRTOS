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
 * @defgroup hal_sdcc_wdt 看门狗宏 (STC89C52RC 内部硬件 WDT)
 * @{
 */

/** @brief STC89C52RC 硬件看门狗控制寄存器 (AT89C52 无此寄存器) */
__sfr __at (0xE1) HAL_STC89_WDT_CONTR;

#define HAL_WDT_FLAG_BIT    0x80U  ///< WDT_FLAG: 看门狗溢出复位标志
#define HAL_WDT_EN_BIT      0x20U  ///< EN_WDT:   使能看门狗
#define HAL_WDT_CLR_BIT     0x10U  ///< CLR_WDT:  喂狗清零（硬件自动清此位）
#define HAL_WDT_IDLE_BIT    0x08U  ///< IDLE_WDT: 空闲模式下继续计数

/** @brief 预分频系数 PS2..PS0 (5 => 64*32768*12/11.0592MHz ≈ 2.27s @ 12T) */
#ifndef HAL_WDT_PRESCALER
#define HAL_WDT_PRESCALER   5U
#endif

/** @brief 空闲模式是否继续计数 (0=暂停计数, 1=继续计数) */
#ifndef HAL_WDT_IDLE_COUNT
#define HAL_WDT_IDLE_COUNT  0
#endif

#define HAL_WDT_CONFIG_VAL \
    ((unsigned char)(HAL_WDT_EN_BIT | HAL_WDT_CLR_BIT | \
                     (HAL_WDT_IDLE_COUNT ? HAL_WDT_IDLE_BIT : 0x00U) | \
                     ((unsigned char)(HAL_WDT_PRESCALER) & 0x07U)))

#if HAL_USE_WDT
/** @brief 初始化并启动 STC89C52RC 硬件看门狗 */
#define HAL_WDT_INIT()      (HAL_STC89_WDT_CONTR = HAL_WDT_CONFIG_VAL)
/** @brief 喂 STC89C52RC 硬件看门狗 */
#define HAL_WDT_FEED()      (HAL_STC89_WDT_CONTR = HAL_WDT_CONFIG_VAL)
/** @brief 判断上次复位是否由看门狗溢出触发 */
#define HAL_WDT_WAS_RESET() ((HAL_STC89_WDT_CONTR & HAL_WDT_FLAG_BIT) != 0)
#else
#define HAL_WDT_INIT()      ((void)0)
#define HAL_WDT_FEED()      ((void)0)
#define HAL_WDT_WAS_RESET() (0)
#endif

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
