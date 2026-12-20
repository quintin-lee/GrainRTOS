/**
 * @file queue.h
 * @brief RTOS 消息队列模块
 * 
 * 提供任务间的消息传递机制，使用环形缓冲区实现。
 * 队列大小为 2 的幂次时性能最优（使用位掩码代替取模运算）。
 * 
 * @par 使用场景:
 * - 任务间数据传输
 * - 中断服务例程向任务发送数据
 * - 生产者-消费者模式
 * 
 * @par 线程安全:
 * 队列操作需在临界区内执行，或由调用者保证互斥访问
 *
 * @par 调度与公平性:
 * - 队列存储本身为 FIFO（环形缓冲区），但带超时的阻塞发送/接收按等待任务
 *   有效优先级选择唤醒对象，不保证严格 FIFO；唤醒后需重新检查队列并重试，
 *   其他就绪任务可能先入队/出队（插队与饥饿窗口）。
 * - `HAL_USE_WAIT_QUEUE=1` 时阻塞在等待队列上；`=0` 时 `queue_*_timeout()`
 *   以 `task_delay(1)` 每 tick 轮询，响应延迟与 CPU 开销更高。
 */

#ifndef QUEUE_H
#define QUEUE_H

#include "hal/hal.h"

/**
 * @struct queue_t
 * @brief 消息队列控制结构
 * 
 * 使用环形缓冲区 (Ring Buffer) 实现 FIFO 消息队列。
 * front 指向队首（读取位置），rear 指向队尾（写入位置）。
 * 
 * @par 索引计算:
 * 当 size 为 2 的幂次时，使用 (index & size_mask) 代替 (index % size) 提高性能
 */
typedef struct {
    hal_u8 HAL_XDATA * buffer;   ///< 队列数据缓冲区
    hal_u8 size_mask;            ///< 大小掩码 (size - 1)，用于快速取模
    hal_u8 front;                ///< 队首索引（下一个读取位置）
    hal_u8 rear;                 ///< 队尾索引（下一个写入位置）
    hal_u8 count;                ///< 当前队列中的消息数量
    hal_u8 max_count;            ///< 队列最大容量
} queue_t;

/**
 * @defgroup queue_api 队列 API
 * @{
 */

/**
 * @brief 初始化队列
 * 
 * 设置队列的缓冲区、大小掩码和初始状态。
 * 
 * @param queue   队列控制块指针
 * @param buffer  数据缓冲区（大小必须为 2 的幂次）
 * @param size    缓冲区大小（必须为 2 的幂次，如 4, 8, 16, 32...）
 * 
 * @note size 必须为 2 的幂次，否则 size_mask 计算不正确
 */
void queue_init(queue_t HAL_XDATA * queue, hal_u8 HAL_XDATA * buffer, hal_u8 size);

/**
 * @brief 发送消息到队列
 * 
 * 将单个字节数据写入队列尾部。如果队列已满，立即返回失败。
 * 
 * @param queue  队列指针
 * @param data   要发送的数据
 * @return 1=成功, 0=队列已满
 */
hal_u8 queue_send(queue_t HAL_XDATA * queue, hal_u8 data);

/**
 * @brief 从队列接收消息
 * 
 * 从队列头部读取一个字节。如果队列为空，立即返回失败。
 * 
 * @param queue  队列指针
 * @param data   输出参数，存储读取的数据
 * @return 1=成功, 0=队列为空
 */
hal_u8 queue_receive(queue_t HAL_XDATA * queue, hal_u8 * data);

/**
 * @brief 带超时的发送
 * 
 * 尝试发送数据，如果队列已满则等待直到有空间或超时。
 * 等待期间当前任务会被挂起，让出 CPU。
 *
 * @note `HAL_USE_WAIT_QUEUE=1` 时阻塞等待并由接收者唤醒；否则按 1 tick 轮询。
 *       唤醒后需重新检查队列，不保证严格 FIFO 或优先唤醒者先成功发送。
 * 
 * @param queue         队列指针
 * @param data          要发送的数据
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功, HAL_TIMEOUT=超时或参数无效
 */
hal_status_t queue_send_timeout(queue_t HAL_XDATA * queue, hal_u8 data, hal_tick_t timeout_ticks);

/**
 * @brief 带超时的接收
 * 
 * 尝试接收数据，如果队列为空则等待直到有数据或超时。
 * 等待期间当前任务会被挂起，让出 CPU。
 *
 * @note `HAL_USE_WAIT_QUEUE=1` 时阻塞等待并由发送者唤醒；否则按 1 tick 轮询。
 *       唤醒后需重新检查队列，不保证严格 FIFO 或唤醒者先取得数据。
 * 
 * @param queue         队列指针
 * @param data          输出参数，存储读取的数据
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功, HAL_TIMEOUT=超时或参数无效
 */
hal_status_t queue_receive_timeout(queue_t HAL_XDATA * queue, hal_u8 * data, hal_tick_t timeout_ticks);

/**
 * @brief 检查队列是否为空
 * 
 * @param queue  队列指针
 * @return 1=空, 0=非空
 */
hal_u8 queue_empty(queue_t HAL_XDATA * queue);

/**
 * @brief 检查队列是否已满
 * 
 * @param queue  队列指针
 * @return 1=已满, 0=未满
 */
hal_u8 queue_full(queue_t HAL_XDATA * queue);

/**
 * @brief 获取队列中消息数量
 * 
 * @param queue  队列指针
 * @return 当前待读取的消息数
 */
hal_u8 queue_count(queue_t HAL_XDATA * queue);

/** @} */

#endif /* QUEUE_H */
