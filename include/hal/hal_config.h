/**
 * @file hal_config.h
 * @brief HAL 层配置文件
 * 
 * 包含芯片特定的硬件参数和功能开关。
 * 根据目标硬件修改这些值。
 * 
 * @par 配置说明:
 * 所有配置宏使用 #ifndef 保护，允许在编译命令行中覆盖默认值。
 * 
 * @par 示例配置:
 * @code
 * # 8051 @ 11.0592MHz, 100Hz tick
 * -DHAL_FOSC=11059200UL -DHAL_TICK_HZ=100
 * 
 * # 启用互斥锁和软件定时器
 * -DHAL_USE_MUTEX=1 -DHAL_USE_SOFTWARE_TIMER=1
 * @endcode
 */

#ifndef HAL_CONFIG_H
#define HAL_CONFIG_H

/**
 * @defgroup hal_system 系统配置
 * @{
 */

/** @brief 系统时钟频率 (Hz)，默认 11.0592MHz (8051 标准晶振) */
#ifndef HAL_FOSC
#define HAL_FOSC 11059200UL
#endif

/** @brief 系统 tick 频率 (Hz)，默认 100Hz (10ms 周期) */
#ifndef HAL_TICK_HZ
#define HAL_TICK_HZ 100
#endif

/** @brief 最大任务数，默认 4 */
#ifndef HAL_MAX_TASKS
#define HAL_MAX_TASKS 4
#endif

/** @} */

/**
 * @defgroup hal_memory 内存配置
 * @{
 */

/** @brief 内存池大小 (字节)，默认 64 */
#ifndef HAL_MEM_POOL_SIZE
#define HAL_MEM_POOL_SIZE 64
#endif

/** @brief 每任务栈大小 (字节)，默认 32 */
#ifndef HAL_STACK_SIZE
#define HAL_STACK_SIZE 32
#endif

/** @} */

/**
 * @defgroup hal_features 功能开关
 * @{
 */

/** @brief 启用消息队列 (0=禁用, 1=启用) */
#ifndef HAL_USE_QUEUE
#define HAL_USE_QUEUE      0
#endif

/** @brief 启用事件标志组 (0=禁用, 1=启用) */
#ifndef HAL_USE_EVENT
#define HAL_USE_EVENT      0
#endif

/** @brief 启用信号量 (0=禁用, 1=启用) */
#ifndef HAL_USE_SEMAPHORE
#define HAL_USE_SEMAPHORE  0
#endif

/** @brief 启用互斥锁 (0=禁用, 1=启用) */
#ifndef HAL_USE_MUTEX
#define HAL_USE_MUTEX      1
#endif

/** @brief 启用软件定时器 (0=禁用, 1=启用) */
#ifndef HAL_USE_SOFTWARE_TIMER
#define HAL_USE_SOFTWARE_TIMER  0
#endif

/** @brief 空闲任务进入低功耗模式 (0=禁用, 1=启用) */
#ifndef HAL_USE_IDLE_SLEEP
#define HAL_USE_IDLE_SLEEP 0
#endif

/** @brief 启用看门狗支持 (0=禁用, 1=启用) */
#ifndef HAL_USE_WDT
#define HAL_USE_WDT        0
#endif

/** @brief 启用栈溢出检测 (0=禁用, 1=启用) */
#ifndef HAL_USE_STACK_CANARY
#define HAL_USE_STACK_CANARY  0
#endif

/** @} */

/**
 * @defgroup hal_scheduling 调度配置
 * @{
 */

/**
 * @brief 时间片轮转调度周期 (tick 数)
 * 
 * 设置为 0 禁用时间片抢占（纯优先级调度）。
 * 默认 5 ticks = 50ms @ 100Hz
 */
#ifndef HAL_TIME_SLICE
#define HAL_TIME_SLICE  5
#endif

/** @} */

#endif /* HAL_CONFIG_H */
