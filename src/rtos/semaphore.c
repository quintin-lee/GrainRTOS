/**
 * @file semaphore.c
 * @brief RTOS 信号量实现
 * 
 * 提供计数信号量功能，用于资源管理和任务同步。
 * 
 * @par 操作说明:
 * - sem_take(): 尝试获取资源，计数减 1
 * - sem_give(): 释放资源，计数加 1
 * 
 * @par 使用场景:
 * - 资源池管理（如缓冲区槽位、外设访问权）
 * - 生产者-消费者同步
 * - 中断与任务间的信号传递
 * 
 * @note 当前实现为非阻塞版本，超时版本通过轮询实现
 * @author RTOS Team
 * @date 2026
 */

#include "kernel.h"
#include "rtos/semaphore.h"

#if HAL_USE_SEMAPHORE

/**
 * @brief 初始化信号量
 * 
 * 设置初始计数和最大计数。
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
void sem_init(semaphore_t HAL_XDATA * sem, hal_u8 initial, hal_u8 max) {
    if (sem == (semaphore_t HAL_XDATA *)HAL_NULL) return;
    sem->count = (initial > max) ? max : initial;
    sem->max_count = max;
}

/**
 * @brief 获取信号量
 * 
 * 尝试获取信号量，如果计数大于 0 则减 1 并返回成功。
 * 计数为 0 时返回失败（不阻塞）。
 * 
 * @param sem  信号量指针
 * @return 1=成功获取, 0=无可用资源
 * 
 * @note 在临界区内执行
 */
hal_u8 sem_take(semaphore_t HAL_XDATA * sem) {
    hal_u8 result;
    if (sem == (semaphore_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (sem->count > 0) {
        sem->count--;
        result = 1;
    } else {
        result = 0;  /* 无可用资源 */
    }
    EXIT_CRITICAL();

    return result;
}

/**
 * @brief 释放信号量
 * 
 * 释放信号量，计数加 1。如果已达到最大计数，返回失败。
 * 
 * @param sem  信号量指针
 * @return 1=成功, 0=信号量已满（达到 max_count）
 * 
 * @note 在临界区内执行
 * @note 可在中断服务例程中调用
 */
hal_u8 sem_give(semaphore_t HAL_XDATA * sem) {
    hal_u8 result;
#if HAL_USE_WAIT_QUEUE
    hal_u8 woke = 0;
#endif
    if (sem == (semaphore_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (sem->count < sem->max_count) {
        sem->count++;
#if HAL_USE_WAIT_QUEUE
        woke = kernel_wake_one(sem, WAIT_OBJ_SEM);
#endif
        result = 1;
    } else {
        result = 0;  /* 信号量已满 */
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
 * @brief 带超时的获取信号量
 * 
 * 启用 HAL_USE_WAIT_QUEUE 时阻塞在等待队列上并由 sem_give() 即时唤醒；
 * 否则按 1 tick 轮询等待（用于极小资源 8051 配置）。
 * 
 * @param sem           信号量指针
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功获取, HAL_TIMEOUT=超时或参数无效
 */
hal_status_t sem_take_timeout(semaphore_t HAL_XDATA * sem, hal_tick_t timeout_ticks) {
    if (sem == (semaphore_t HAL_XDATA *)HAL_NULL) return HAL_TIMEOUT;
#if HAL_USE_WAIT_QUEUE
    while (!sem_take(sem)) {
        hal_tick_t remaining;
        if (timeout_ticks == 0) return HAL_TIMEOUT;

        ENTER_CRITICAL();
        if (sem->count > 0) {
            sem->count--;
            EXIT_CRITICAL();
            return HAL_OK;
        }
        kernel_wait_on(sem, WAIT_OBJ_SEM, timeout_ticks);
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
            return sem_take(sem) ? HAL_OK : HAL_TIMEOUT;
        }
        timeout_ticks = remaining;
    }
    return HAL_OK;
#else
    while (!sem_take(sem)) {
        if (timeout_ticks == 0) return HAL_TIMEOUT;
        task_delay(1);
        timeout_ticks--;
    }
    return HAL_OK;
#endif
}

/**
 * @brief 获取信号量当前计数
 * 
 * @param sem  信号量指针
 * @return 当前可用资源数（NULL 返回 0）
 */
hal_u8 sem_count(semaphore_t HAL_XDATA * sem) {
    hal_u8 count;
    if (sem == (semaphore_t HAL_XDATA *)HAL_NULL) return 0;
    ENTER_CRITICAL();
    count = sem->count;
    EXIT_CRITICAL();
    return count;
}

#endif /* HAL_USE_SEMAPHORE */
