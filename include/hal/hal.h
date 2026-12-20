/**
 * @file hal.h
 * @brief 硬件抽象层 (Hardware Abstraction Layer) 主头文件
 * 
 * HAL 层抽象了不同 MCU 和编译器的硬件细节，使 RTOS 核心代码可跨平台移植。
 * 
 * @par 支持的平台:
 * - 8051 (SDCC / Keil C51 / IAR)
 * - STM32 (Cortex-M, ARMCC / GCC)
 * - 主机测试模式 (HOST_TEST)
 * 
 * @par 架构设计:
 * @code
 * +------------------+
 * |   RTOS 核心模块   |
 * +------------------+
 * |      HAL API     |  <-- 统一接口
 * +------------------+
 * | 平台特定实现      |  <-- SDCC / Keil / IAR / STM32
 * +------------------+
 * |      硬件         |
 * +------------------+
 * @endcode
 */

#ifndef HAL_H
#define HAL_H

#include "hal/hal_config.h"

/* 根据编译器/平台包含对应的头文件 */
#if defined(HOST_TEST)
    #include "hal/hal_host.h"
#elif defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
    #include "hal/hal_types.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
    #include "hal/hal_types.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
    #include "hal/hal_types.h"
#elif defined(__ARMCC_VERSION) || defined(STM32F103xB) || defined(STM32F407xx) || defined(USE_HAL_DRIVER)
    /* STM32: hal_stm32.h 已包含所有类型定义 */
    #include "hal/hal_stm32.h"
#else
    #error "Unknown platform: define HOST_TEST, an 8051 compiler macro (__SDCC/SDCC/__KEIL__/__C51__/__IAR__), or STM32 device macros"
#endif

#include "hal/hal_gpio.h"

/**
 * @defgroup hal_timer HAL 定时器 API
 * @{
 */

/** @brief 初始化硬件定时器（产生系统 tick） */
void hal_timer_init(void);

#ifdef HOST_TEST
/** @brief 定时器中断服务例程（仅主机测试模拟桩实现） */
void hal_timer_isr(void);
#endif

/** @brief 获取系统 tick 计数 */
hal_tick_count_t hal_get_tick_count(void);

/** @} */

/**
 * @defgroup hal_critical HAL 临界区 API
 * @{
 */

/** @brief 进入临界区（关闭中断） */
#define hal_enter_critical() HAL_ENTER_CRITICAL()

/** @brief 退出临界区（恢复中断） */
#define hal_exit_critical()  HAL_EXIT_CRITICAL()

/** @} */

/**
 * @defgroup hal_gpio HAL GPIO API
 * @{
 */

/** @brief 设置端口值 */
#define hal_port_set(port, value)   HAL_PORT_SET(port, value)

/** @brief 读取端口值 */
#define hal_port_read(port)         HAL_PORT_READ(port)

/** @} */

/**
 * @defgroup hal_watchdog HAL 看门狗 API
 * @{
 */

/** @brief 初始化并启动看门狗 */
#define hal_wdt_init() HAL_WDT_INIT()

/** @brief 喂看门狗 */
#define hal_wdt_feed() HAL_WDT_FEED()

/** @brief 查询上次复位是否由看门狗触发 */
#define hal_wdt_was_reset() HAL_WDT_WAS_RESET()

/** @} */

/**
 * @defgroup hal_power HAL 电源管理 API
 * @{
 */

/** @brief 进入空闲/低功耗模式 */
#define hal_enter_idle() HAL_ENTER_IDLE()

/** @} */

/**
 * @defgroup hal_context HAL 上下文切换 API
 * @{
 */

/** @brief 保存当前任务的 CPU 上下文到栈中 */
void hal_context_save(void);

/** @brief 从栈中恢复 CPU 上下文 */
void hal_context_restore(void);

/** @brief 执行完整的上下文切换 */
void hal_context_switch(void);

/**
 * @brief 初始化任务栈
 * 
 * 在栈顶构建初始上下文帧，设置任务入口函数。
 */
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);

/**
 * @brief 按指定 TCB 槽位初始化任务栈（避免底层隐式扫描 task_table）
 *
 * @return HAL_OK 成功；参数/槽位无效或平台栈帧容量不足时返回 HAL_INVALID_PARAM
 */
hal_status_t hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);

/** @} */

#endif /* HAL_H */
