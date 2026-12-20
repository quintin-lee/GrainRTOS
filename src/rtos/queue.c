/**
 * @file queue.c
 * @brief RTOS 消息队列实现
 * 
 * 使用环形缓冲区实现 FIFO 消息队列。
 * 通过位掩码优化索引计算（要求缓冲区大小为 2 的幂次）。
 * 
 * @par 线程安全:
 * 所有操作在临界区内执行，保证多任务/中断环境下的安全性。
 * 
 * @par 使用场景:
 * - 任务间数据传输
 * - 中断服务例程向任务发送数据
 * - 生产者-消费者模式
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "kernel.h"
#include "rtos/queue.h"

#if HAL_USE_QUEUE

/**
 * @brief 初始化队列
 * 
 * 设置缓冲区、大小掩码和初始状态。
 * 
 * @param queue   队列控制块指针
 * @param buffer  数据缓冲区（大小必须为 2 的幂次）
 * @param size    缓冲区大小（必须为 2 的幂次，如 4, 8, 16, 32...）
 * 
 * @par 初始化内容:
 * - 设置 buffer 指针
 * - 计算 size_mask = size - 1（用于快速取模）
 * - 初始化 front、rear 为 0
 * - 设置 count 为 0，max_count 为 size
 * 
 * @note size 必须为 2 的幂次，否则 size_mask 计算不正确
 */
void queue_init(queue_t HAL_XDATA * queue, hal_u8 HAL_XDATA * buffer, hal_u8 size) {
    if (queue == (queue_t HAL_XDATA *)HAL_NULL) return;
    if (buffer == (hal_u8 HAL_XDATA *)HAL_NULL || size == 0 || (size & (size - 1)) != 0) {
        queue->buffer = (hal_u8 HAL_XDATA *)HAL_NULL;
        queue->size_mask = 0;
        queue->front = 0;
        queue->rear = 0;
        queue->count = 0;
        queue->max_count = 0;
        return;
    }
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
 * 
 * @param queue  队列指针
 * @param data   要发送的数据
 * @return 1=成功, 0=队列已满
 * 
 * @par 发送流程:
 * 1. 检查队列是否已满（count >= max_count）
 * 2. 如果未满，写入数据到 rear 位置
 * 3. rear 环形递增：(rear + 1) & size_mask
 * 4. count 加 1
 * 
 * @note 在临界区内执行
 */
hal_u8 queue_send(queue_t HAL_XDATA * queue, hal_u8 data) {
    hal_u8 result;
#if HAL_USE_WAIT_QUEUE
    hal_u8 woke = 0;
#endif
    if (queue == (queue_t HAL_XDATA *)HAL_NULL || queue->buffer == (hal_u8 HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (queue->count >= queue->max_count) {
        result = 0;  /* 队列已满 */
    } else {
        queue->buffer[queue->rear & queue->size_mask] = data;
        queue->rear = (queue->rear + 1) & queue->size_mask;  /* 环形递增 */
        queue->count++;
#if HAL_USE_WAIT_QUEUE
        woke = kernel_wake_one(queue, WAIT_OBJ_QUEUE_RX);
#endif
        result = 1;
    }
    EXIT_CRITICAL();

#if HAL_USE_WAIT_QUEUE && (defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION))
    if (woke && rtos_running) {
        hal_context_switch();
    }
#elif HAL_USE_WAIT_QUEUE
    (void)woke;
#endif

    return result;
}

/**
 * @brief 从队列接收数据
 * 
 * 从队首读取单字节数据。队列为空时立即返回失败。
 * 
 * @param queue  队列指针
 * @param data   输出参数，存储读取的数据
 * @return 1=成功, 0=队列为空
 * 
 * @par 接收流程:
 * 1. 检查队列是否为空（count == 0）
 * 2. 如果不为空，从 front 位置读取数据
 * 3. front 环形递增：(front + 1) & size_mask
 * 4. count 减 1
 * 
 * @note 在临界区内执行
 */
hal_u8 queue_receive(queue_t HAL_XDATA * queue, hal_u8 * data) {
    hal_u8 result;
#if HAL_USE_WAIT_QUEUE
    hal_u8 woke = 0;
#endif
    if (queue == (queue_t HAL_XDATA *)HAL_NULL ||
        queue->buffer == (hal_u8 HAL_XDATA *)HAL_NULL ||
        data == (hal_u8 *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (queue->count == 0) {
        result = 0;  /* 队列为空 */
    } else {
        *data = queue->buffer[queue->front & queue->size_mask];
        queue->front = (queue->front + 1) & queue->size_mask;  /* 环形递增 */
        queue->count--;
#if HAL_USE_WAIT_QUEUE
        woke = kernel_wake_one(queue, WAIT_OBJ_QUEUE_TX);
#endif
        result = 1;
    }
    EXIT_CRITICAL();

#if HAL_USE_WAIT_QUEUE && (defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION))
    if (woke && rtos_running) {
        hal_context_switch();
    }
#elif HAL_USE_WAIT_QUEUE
    (void)woke;
#endif

    return result;
}

/**
 * @brief 带超时的发送
 * 
 * 启用 HAL_USE_WAIT_QUEUE 时阻塞在等待队列上并由 queue_receive() 即时唤醒；
 * 否则按 1 tick 轮询等待。
 */
hal_status_t queue_send_timeout(queue_t HAL_XDATA * queue, hal_u8 data, hal_tick_t timeout_ticks) {
    if (queue == (queue_t HAL_XDATA *)HAL_NULL || queue->buffer == (hal_u8 HAL_XDATA *)HAL_NULL) return HAL_TIMEOUT;
#if HAL_USE_WAIT_QUEUE
    while (!queue_send(queue, data)) {
        hal_tick_t remaining;
        if (timeout_ticks == 0) return HAL_TIMEOUT;

        ENTER_CRITICAL();
        if (queue->count < queue->max_count) {
            EXIT_CRITICAL();
            continue;
        }
        kernel_wait_on(queue, WAIT_OBJ_QUEUE_TX, timeout_ticks);
        EXIT_CRITICAL();

        task_yield();

        ENTER_CRITICAL();
#ifdef HOST_TEST
        if (task_table[current_task].state == TASK_WAITING) {
            kernel_wait_clear(current_task);
            task_table[current_task].delay_ticks = 0;
            EXIT_CRITICAL();
            return HAL_TIMEOUT;
        }
#endif
        kernel_wait_clear(current_task);
        remaining = task_table[current_task].delay_ticks;
        EXIT_CRITICAL();

        if (remaining == 0) {
            return queue_send(queue, data) ? HAL_OK : HAL_TIMEOUT;
        }
        timeout_ticks = remaining;
    }
    return HAL_OK;
#else
    while (!queue_send(queue, data)) {
        if (timeout_ticks == 0) return HAL_TIMEOUT;
        task_delay(1);
        timeout_ticks--;
    }
    return HAL_OK;
#endif
}

/**
 * @brief 带超时的接收
 * 
 * 启用 HAL_USE_WAIT_QUEUE 时阻塞在等待队列上并由 queue_send() 即时唤醒；
 * 否则按 1 tick 轮询等待。
 */
hal_status_t queue_receive_timeout(queue_t HAL_XDATA * queue, hal_u8 * data, hal_tick_t timeout_ticks) {
    if (queue == (queue_t HAL_XDATA *)HAL_NULL ||
        queue->buffer == (hal_u8 HAL_XDATA *)HAL_NULL ||
        data == (hal_u8 *)HAL_NULL) return HAL_TIMEOUT;
#if HAL_USE_WAIT_QUEUE
    while (!queue_receive(queue, data)) {
        hal_tick_t remaining;
        if (timeout_ticks == 0) return HAL_TIMEOUT;

        ENTER_CRITICAL();
        if (queue->count > 0) {
            EXIT_CRITICAL();
            continue;
        }
        kernel_wait_on(queue, WAIT_OBJ_QUEUE_RX, timeout_ticks);
        EXIT_CRITICAL();

        task_yield();

        ENTER_CRITICAL();
#ifdef HOST_TEST
        if (task_table[current_task].state == TASK_WAITING) {
            kernel_wait_clear(current_task);
            task_table[current_task].delay_ticks = 0;
            EXIT_CRITICAL();
            return HAL_TIMEOUT;
        }
#endif
        kernel_wait_clear(current_task);
        remaining = task_table[current_task].delay_ticks;
        EXIT_CRITICAL();

        if (remaining == 0) {
            return queue_receive(queue, data) ? HAL_OK : HAL_TIMEOUT;
        }
        timeout_ticks = remaining;
    }
    return HAL_OK;
#else
    while (!queue_receive(queue, data)) {
        if (timeout_ticks == 0) return HAL_TIMEOUT;
        task_delay(1);
        timeout_ticks--;
    }
    return HAL_OK;
#endif
}

/**
 * @brief 检查队列是否为空
 * 
 * @param queue  队列指针
 * @return 1=空（含 NULL）, 0=非空
 */
hal_u8 queue_empty(queue_t HAL_XDATA * queue) {
    hal_u8 empty;
    if (queue == (queue_t HAL_XDATA *)HAL_NULL) return 1;
    ENTER_CRITICAL();
    empty = (queue->count == 0);
    EXIT_CRITICAL();
    return empty;
}

/**
 * @brief 检查队列是否已满
 * 
 * @param queue  队列指针
 * @return 1=已满, 0=未满（含 NULL）
 */
hal_u8 queue_full(queue_t HAL_XDATA * queue) {
    hal_u8 full;
    if (queue == (queue_t HAL_XDATA *)HAL_NULL) return 0;
    ENTER_CRITICAL();
    full = (queue->count >= queue->max_count);
    EXIT_CRITICAL();
    return full;
}

/**
 * @brief 获取队列中消息数量
 * 
 * @param queue  队列指针
 * @return 当前待读取的消息数（NULL 返回 0）
 */
hal_u8 queue_count(queue_t HAL_XDATA * queue) {
    hal_u8 count;
    if (queue == (queue_t HAL_XDATA *)HAL_NULL) return 0;
    ENTER_CRITICAL();
    count = queue->count;
    EXIT_CRITICAL();
    return count;
}

#endif /* HAL_USE_QUEUE */
