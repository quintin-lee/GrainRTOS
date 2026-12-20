/**
 * @file event.h
 * @brief RTOS 事件标志组模块
 * 
 * 提供基于位标志的事件同步机制。
 * 任务可等待单个或多个事件标志的组合。
 * 
 * @par 使用场景:
 * - 多条件同步（等待多个事件同时发生）
 * - 中断通知任务（ISR 设置标志，任务等待处理）
 * - 状态机事件驱动
 * 
 * @par 等待模式:
 * - EVENT_WAIT_ANY: 任一标志置位即唤醒
 * - EVENT_WAIT_ALL: 所有标志均置位才唤醒
 */

#ifndef EVENT_H
#define EVENT_H

#include "kernel.h"

/**
 * @defgroup wait_result 等待结果码
 * @{
 */
#define WAIT_OK        HAL_OK       ///< 等待成功（事件已满足）
#define WAIT_TIMEOUT   HAL_TIMEOUT  ///< 等待超时
#define WAIT_DELETED   HAL_NO_DATA  ///< 等待对象被删除
/** @} */

/**
 * @defgroup event_api 事件标志组 API
 * @{
 */

/**
 * @brief 初始化事件标志组
 * 
 * 将所有标志位清零。
 * 
 * @param eg  事件标志组指针
 */
void event_group_init(event_group_t HAL_XDATA * eg);

/**
 * @brief 设置事件标志
 * 
 * 将指定标志位置 1。如果有任务在等待这些标志且条件满足，
 * 则唤醒这些任务（广播语义，多个等待者共享同一命中位）。
 *
 * @param eg     事件标志组指针
 * @param flags  要设置的标志位掩码
 *
 * @note 可在中断服务例程中调用
 */
void event_group_set(event_group_t HAL_XDATA * eg, hal_u8 flags);

/**
 * @brief 清除事件标志
 * 
 * 将指定的标志位清 0。
 * 
 * @param eg     事件标志组指针
 * @param flags  要清除的标志位掩码
 */
void event_group_clear(event_group_t HAL_XDATA * eg, hal_u8 flags);

/**
 * @brief 等待事件标志（阻塞）
 * 
 * 等待指定的标志位被设置。根据 wait_all 参数决定是等待任意标志还是所有标志。
 * 如果条件已满足，立即返回；否则当前任务进入等待态。
 * 
 * @param eg        事件标志组指针
 * @param flags     期望等待的标志位掩码
 * @param wait_all  等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
 * @return 实际满足并命中的标志位掩码（参数无效返回 0）
 * 
 * @par 示例:
 * @code
 * // 等待事件 1 或 事件 2 发生
 * event_group_wait(&eg, 0x03, EVENT_WAIT_ANY);
 * 
 * // 等待事件 1 和 事件 2 同时发生
 * event_group_wait(&eg, 0x03, EVENT_WAIT_ALL);
 * @endcode
 */
hal_u8 event_group_wait(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all);

/**
 * @brief 等待事件标志（带超时）
 * 
 * 与 event_group_wait() 类似，但增加超时机制。
 * 超时后任务自动转为就绪态。
 * 
 * @param eg            事件标志组指针
 * @param flags         期望等待的标志位掩码
 * @param wait_all      等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
 * @param timeout_ticks 超时时间（tick 数）
 * @return WAIT_OK (HAL_OK)=事件满足, WAIT_TIMEOUT (HAL_TIMEOUT)=超时或参数无效
 *
 * @note 为兼容接口，不返回实际命中的标志位；需要命中位请使用
 *       event_group_wait_timeout_ex()。成功后会自动清除已命中位。
 */
hal_status_t event_group_wait_timeout(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks);

/**
 * @brief 等待事件标志（带超时）并返回实际命中标志位
 *
 * 与 event_group_wait_timeout() 行为相同，但成功时将实际满足的标志位
 * 写入 matched_flags。超时或参数无效时返回 WAIT_TIMEOUT，且 *matched_flags=0。
 *
 * @param eg            事件标志组指针
 * @param flags         期望等待的标志位掩码
 * @param wait_all      等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
 * @param timeout_ticks 超时时间（tick 数）
 * @param matched_flags 输出实际命中位；可为 NULL（不关心命中位时）
 * @return WAIT_OK=事件满足, WAIT_TIMEOUT=超时或参数无效
 *
 * @note 事件组采用广播消费语义：event_group_set() 会同时唤醒所有条件
 *       已满足的等待任务，它们可能收到同一命中位，但被消费的标志位只会
 *       被统一清除一次。它不是单消费者队列，应用需自行协调共享事件。
 */
hal_status_t event_group_wait_timeout_ex(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks, hal_u8 * matched_flags);

/** @} */

#endif /* EVENT_H */
