/**
 * @file semaphore.h
 * @brief RTOS 信号量模块
 * 
 * 提供计数信号量功能，用于资源管理和任务同步。
 * 
 * @par 使用场景:
 * - 资源池管理（如缓冲区槽位、外设访问权）
 * - 生产者-消费者同步
 * - 中断与任务间的信号传递
 * 
 * @par 工作原理:
 * - sem_take(): 计数减 1，如果计数为 0 则阻塞等待
 * - sem_give(): 计数加 1，唤醒等待的任务
 *
 * @par 公平性与轮询:
 * - 唤醒按等待任务的有效优先级选择（同优先级按槽位顺序），不保证严格 FIFO；
 *   被唤醒任务重新执行 `sem_take()` 前资源可能被其他就绪任务取走，存在插队与饥饿窗口。
 * - 启用 `HAL_USE_WAIT_QUEUE=1` 时 `sem_take_timeout()` 阻塞在等待队列；
 *   `HAL_USE_WAIT_QUEUE=0` 时按 1 tick 轮询，延迟和 CPU 开销更高。
 */

#ifndef SEMAPHORE_H
#define SEMAPHORE_H

#include "kernel.h"

/**
 * @defgroup semaphore_api 信号量 API
 * @{
 */

/**
 * @brief 初始化信号量
 * 
 * 设置信号量的初始计数和最大计数。
 * 
 * @param sem       信号量指针
 * @param initial   初始计数值（0 表示资源不可用，>0 表示有可用资源）
 * @param max       最大计数值（防止溢出）
 * 
 * @par 示例:
 * @code
 * semaphore_t sem;
 * sem_init(&sem, 1, 1);  // 二值信号量
 * sem_init(&sem, 5, 5);  // 计数信号量，初始有 5 个资源
 * @endcode
 */
void sem_init(semaphore_t HAL_XDATA * sem, hal_u8 initial, hal_u8 max);

/**
 * @brief 获取信号量（非阻塞）
 * 
 * 尝试获取信号量，若计数大于 0 则减 1 并返回成功；
 * 若计数为 0 则立即返回失败。如需等待请使用 sem_take_timeout()。
 * 
 * @param sem  信号量指针
 * @return 1=成功获取, 0=无可用资源
 */
hal_u8 sem_take(semaphore_t HAL_XDATA * sem);

/**
 * @brief 释放信号量
 * 
 * 释放信号量，计数加 1。如果有任务在等待，唤醒优先级最高的等待任务。
 * 
 * @param sem  信号量指针
 * @return 1=成功, 0=信号量已满（达到 max_count）
 * 
 * @note 可在中断服务例程中调用
 */
hal_u8 sem_give(semaphore_t HAL_XDATA * sem);

/**
 * @brief 带超时的获取信号量
 * 
 * 尝试获取信号量，如果不可用则等待指定时间。
 * 超时后自动返回，任务转为就绪态。
 *
 * @note 启用 `HAL_USE_WAIT_QUEUE=1` 时由 `sem_give()` 唤醒等待者；
 *       关闭时以 `task_delay(1)` 每 tick 轮询。唤醒者仍需重新竞争计数，
 *       不保证严格 FIFO。
 * 
 * @param sem           信号量指针
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功获取, HAL_TIMEOUT=超时或参数无效
 */
hal_status_t sem_take_timeout(semaphore_t HAL_XDATA * sem, hal_tick_t timeout_ticks);

/**
 * @brief 获取信号量当前计数
 * 
 * @param sem  信号量指针
 * @return 当前可用资源数
 */
hal_u8 sem_count(semaphore_t HAL_XDATA * sem);

/** @} */

#endif /* SEMAPHORE_H */
