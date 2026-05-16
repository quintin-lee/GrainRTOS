/**
 * @file queue.c
 * @brief RTOS 消息队列实现
 * 
 * 使用环形缓冲区实现 FIFO 消息队列。
 * 通过位掩码优化索引计算（要求缓冲区大小为 2 的幂次）。
 * 
 * @par 线程安全:
 * 所有操作在临界区内执行，保证多任务/中断环境下的安全性。
 */

#include "kernel.h"
#include "rtos/queue.h"

#if HAL_USE_QUEUE

/**
 * @brief 初始化队列
 * 
 * 设置缓冲区、大小掩码和初始状态。
 * size 必须为 2 的幂次。
 */
void queue_init(queue_t HAL_XDATA * queue, hal_u8 HAL_XDATA * buffer, hal_u8 size) {
    queue->buffer = buffer;
    queue->size_mask = size - 1;  /* 位掩码，用于快速取模 */
    queue->front = 0;
    queue->rear = 0;
    queue->count = 0;
    queue->max_count = size;
}

/**
 * @brief 发送数据到队列
 * 
 * 将单字节数据写入队尾。队列满时立即返回失败。
 */
hal_u8 queue_send(queue_t HAL_XDATA * queue, hal_u8 data) {
    hal_u8 result;

    ENTER_CRITICAL();
    if (queue->count >= queue->max_count) {
        result = 0;  /* 队列已满 */
    } else {
        queue->buffer[queue->rear & queue->size_mask] = data;
        queue->rear = (queue->rear + 1) & queue->size_mask;  /* 环形递增 */
        queue->count++;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

/**
 * @brief 从队列接收数据
 * 
 * 从队首读取单字节数据。队列为空时立即返回失败。
 */
hal_u8 queue_receive(queue_t HAL_XDATA * queue, hal_u8 * data) {
    hal_u8 result;

    ENTER_CRITICAL();
    if (queue->count == 0) {
        result = 0;  /* 队列为空 */
    } else {
        *data = queue->buffer[queue->front & queue->size_mask];
        queue->front = (queue->front + 1) & queue->size_mask;  /* 环形递增 */
        queue->count--;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

/**
 * @brief 带超时的发送
 * 
 * 循环尝试发送，每次失败后延时 1 tick，直到成功或超时。
 */
hal_u8 queue_send_timeout(queue_t HAL_XDATA * queue, hal_u8 data, hal_tick_t timeout_ticks) {
    while (!queue_send(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

/**
 * @brief 带超时的接收
 * 
 * 循环尝试接收，每次失败后延时 1 tick，直到成功或超时。
 */
hal_u8 queue_receive_timeout(queue_t HAL_XDATA * queue, hal_u8 * data, hal_tick_t timeout_ticks) {
    while (!queue_receive(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

/**
 * @brief 检查队列是否为空
 */
hal_u8 queue_empty(queue_t HAL_XDATA * queue) {
    return queue->count == 0;
}

/**
 * @brief 检查队列是否已满
 */
hal_u8 queue_full(queue_t HAL_XDATA * queue) {
    return queue->count >= queue->max_count;
}

/**
 * @brief 获取队列中消息数量
 */
hal_u8 queue_count(queue_t HAL_XDATA * queue) {
    return queue->count;
}

#endif /* HAL_USE_QUEUE */
