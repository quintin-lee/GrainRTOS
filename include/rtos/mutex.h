/**
 * @file mutex.h
 * @brief RTOS 互斥锁模块（带优先级继承）
 * 
 * 提供互斥锁功能，保护共享资源的临界区。
 * 实现优先级继承机制，有效防止优先级反转问题。
 * 
 * @par 优先级反转问题:
 * 当低优先级任务持有锁，高优先级任务等待该锁时，
 * 中优先级任务可能抢占低优先级任务，导致高优先级任务被间接阻塞。
 * 
 * @par 优先级继承解决方案:
 * 当高优先级任务等待锁时，临时提升持有锁任务的优先级到等待者的级别，
 * 确保持有锁任务能尽快执行完毕并释放锁。
 * 
 * @par 使用场景:
 * - 保护共享数据结构
 * - 临界区互斥访问
 * - 资源独占保护
 *
 * @par 调度与公平性:
 * - `mutex_give()` 按等待任务的有效优先级选择唤醒对象（同优先级按槽位顺序），
 *   不保证严格 FIFO。被唤醒任务恢复后需重新竞争锁，期间可能被其他就绪任务插队，
 *   因此不保证无饥饿；时间敏感场景应避免依赖唤醒顺序。
 * - 启用 `HAL_USE_WAIT_QUEUE=1` 时超时等待阻塞在等待队列上；
 *   `HAL_USE_WAIT_QUEUE=0` 时 `mutex_take_timeout()` 以 `task_delay(1)` 每 tick 轮询，
 *   响应延迟与 CPU 唤醒开销更高。
 */

#ifndef MUTEX_H
#define MUTEX_H

#include "kernel.h"

#if HAL_USE_MUTEX

/**
 * @struct mutex_s
 * @brief 互斥锁控制结构
 * 
 * 包含锁状态、持有者信息和多锁/链式优先级继承所需的字段。
 */
struct mutex_s {
    hal_u8 locked;                        ///< 锁状态：0=未锁定, 1=已锁定
    hal_task_id_t owner;                  ///< 持有锁的任务 ID
    hal_priority_t wait_prio;             ///< 等待该锁的最高优先级（0xFF 表示无提权等待者）
    hal_u8 wait_count;                    ///< 等待该锁的任务数量
    struct mutex_s HAL_XDATA * next_owned; ///< 同一持有者持有的下一个互斥锁
};

/**
 * @defgroup mutex_api 互斥锁 API
 * @{
 */

/**
 * @brief 初始化互斥锁
 * 
 * 将锁设置为未锁定状态，清除持有者信息。
 * 
 * @param mtx  互斥锁指针
 */
void mutex_init(mutex_t HAL_XDATA * mtx);

/**
 * @brief 获取互斥锁（非阻塞）
 * 
 * 尝试获取锁，如果锁已被其他任务持有，立即返回失败。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功获取, 0=锁已被持有
 * @note 锁已被他人持有时会立即触发优先级继承（见单元测试约定）
 */
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx);

/**
 * @brief 获取互斥锁（带超时）
 * 
 * 尝试获取锁，如果锁已被持有则等待指定时间。
 * 等待期间会触发优先级继承机制。
 *
 * @note `HAL_USE_WAIT_QUEUE=1` 时在等待队列上阻塞并由释放者唤醒；
 *       `HAL_USE_WAIT_QUEUE=0` 时按 1 tick 轮询。超时/取消只清理当前等待
 *       登记并沿等待链回退优先级继承；唤醒后仍需重新竞争锁。
 * 
 * @param mtx           互斥锁指针
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功获取, HAL_TIMEOUT=超时
 */
hal_status_t mutex_take_timeout(mutex_t HAL_XDATA * mtx, hal_tick_t timeout_ticks);

/**
 * @brief 释放互斥锁
 * 
 * 释放锁并恢复持有者的原始优先级（如果发生过优先级继承）。
 * 如果有任务在等待，唤醒有效优先级最高的等待任务；被唤醒任务需重新竞争锁，
 * 不保证严格 FIFO，其他就绪任务可能先获取锁（见模块公平性说明）。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功释放, 0=调用者不是锁的持有者
 * 
 * @warning 只有锁的持有者才能释放锁
 */
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx);

/**
 * @brief 检查互斥锁是否被持有
 * 
 * @param mtx  互斥锁指针
 * @return 1=已锁定, 0=未锁定
 */
hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx);

/**
 * @brief 获取互斥锁的当前持有者
 * 
 * @param mtx  互斥锁指针
 * @return 持有者任务 ID，如果未锁定则返回 HAL_TASK_ID_INVALID
 */
hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx);

#endif /* HAL_USE_MUTEX */

/** @} */

#endif /* MUTEX_H */
