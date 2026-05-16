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
 * @note 当前实现为非阻塞版本，超时版本通过轮询实现
 */

#include "kernel.h"
#include "rtos/semaphore.h"

#if HAL_USE_SEMAPHORE

/**
 * @brief 初始化信号量
 * 
 * 设置初始计数和最大计数。
 */
void sem_init(semaphore_t HAL_XDATA * sem, hal_u8 initial, hal_u8 max) {
    sem->count = initial;
    sem->max_count = max;
}

/**
 * @brief 获取信号量
 * 
 * 尝试获取信号量，如果计数大于 0 则减 1 并返回成功。
 * 计数为 0 时返回失败（不阻塞）。
 */
hal_u8 sem_take(semaphore_t HAL_XDATA * sem) {
    hal_u8 result;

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
 */
hal_u8 sem_give(semaphore_t HAL_XDATA * sem) {
    hal_u8 result;

    ENTER_CRITICAL();
    if (sem->count < sem->max_count) {
        sem->count++;
        result = 1;
    } else {
        result = 0;  /* 信号量已满 */
    }
    EXIT_CRITICAL();

    return result;
}

/**
 * @brief 带超时的获取信号量
 * 
 * 循环尝试获取，每次失败后延时 1 tick，直到成功或超时。
 */
hal_u8 sem_take_timeout(semaphore_t HAL_XDATA * sem, hal_tick_t timeout_ticks) {
    while (!sem_take(sem)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

/**
 * @brief 获取信号量当前计数
 */
hal_u8 sem_count(semaphore_t HAL_XDATA * sem) {
    return sem->count;
}

#endif /* HAL_USE_SEMAPHORE */
