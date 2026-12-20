/**
 * @file timer.h
 * @brief RTOS 系统定时器模块
 * 
 * 提供系统 tick 时钟，是 RTOS 调度的心跳来源。
 * 在 8051 平台上使用 Timer0 产生定时中断，在 STM32 上使用 SysTick。
 * 
 * @par 功能:
 * - 维护全局 tick 计数器
 * - 产生周期性中断驱动调度器
 * - 更新任务延时计数
 * 
 * @note tick 频率由 HAL 层的 HAL_TICKS_PER_SECOND 配置决定
 */

#ifndef TIMER_H
#define TIMER_H

#include "hal/hal.h"

/**
 * @defgroup timer_variables 定时器全局变量
 * @{
 */

/** @brief 系统 tick 计数器，自 RTOS 启动以来的总 tick 数 */
extern volatile hal_tick_count_t system_ticks;

/** @brief tick 标志位，主循环可轮询此标志判断是否经过了一个 tick */
extern volatile hal_u8 tick_flag;

/** @} */

/**
 * @defgroup timer_api 定时器 API
 * @{
 */

/**
 * @brief 初始化 Timer0
 * 
 * 配置 8051 的 Timer0 为模式 1（16 位定时器），设置重载值以产生
 * 固定频率的中断（通常 1ms 或 10ms）。
 * 
 * @note 仅在中断向量中使用，应用代码不应直接调用
 */
void timer0_init(void);

/**
 * @brief Timer0 中断服务例程
 * 
 * 每次 Timer0 溢出时执行，负责：
 * 1. 重装定时器初值
 * 2. 递增 system_ticks
 * 3. 设置 tick_flag
 * 4. 调用 scheduler() 进行任务调度
 * 5. 更新所有等待任务的 delay_ticks
 * 
 * @note 该函数由硬件中断自动调用，使用 HAL_INTERRUPT 和 HAL_ISR_TIMER0 修饰
 */
#if defined(__SDCC) || defined(SDCC)
void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0;
#else
void timer0_isr(void);
#endif

/** @brief 计算经过的 tick 数（对无符号计数器回绕安全） */
#define HAL_TICKS_SINCE(now, start)  ((hal_tick_count_t)((hal_tick_count_t)(now) - (hal_tick_count_t)(start)))

/** @brief 判断时间戳 a 是否早于 b（对无符号计数器回绕安全，差值须小于半周期） */
#define HAL_TICK_BEFORE(a, b) \
    ((hal_tick_count_t)((hal_tick_count_t)(a) - (hal_tick_count_t)(b)) > ((hal_tick_count_t)(~((hal_tick_count_t)0)) >> 1))

/**
 * @brief 获取当前 tick 计数
 * 
 * @return 自 RTOS 启动以来的 tick 总数
 * 
 * @note 该函数是原子操作，适合用于超时判断和时间戳记录
 */
hal_tick_count_t get_tick_count(void);

/**
 * @brief 处理 tick 更新
 * 
 * 遍历任务表，递减所有等待态任务的 delay_ticks。
 * 当 delay_ticks 减到 0 时，将任务从等待态转为就绪态。
 * 
 * @note 通常由 timer0_isr() 内部调用
 */
void timer_process_ticks(void);

/** @} */

#endif /* TIMER_H */
