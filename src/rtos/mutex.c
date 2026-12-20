/**
 * @file mutex.c
 * @brief RTOS 互斥锁实现（带优先级继承）
 * 
 * 实现互斥锁功能，保护共享资源的临界区。
 * 当高优先级任务等待锁时，临时提升持有者的优先级，
 * 防止优先级反转问题。
 * 
 * @par 优先级继承流程:
 * 1. 高优先级任务尝试获取已被低优先级任务持有的锁
 * 2. 将低优先级任务的优先级提升到等待者的级别
 * 3. 低优先级任务更快执行，尽快释放锁
 * 4. 释放锁时恢复低优先级任务的原始优先级
 * 
 * @par 使用场景:
 * - 保护共享数据结构
 * - 临界区互斥访问
 * - 资源独占保护
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "rtos/mutex.h"

#if HAL_USE_MUTEX

/**
 * @brief 初始化互斥锁
 * 
 * 设置锁为未锁定状态，清除持有者信息。
 * 
 * @param mtx  互斥锁指针
 */
void mutex_init(mutex_t HAL_XDATA * mtx) {
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return;
    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    mtx->original_priority = HAL_PRIORITY_IDLE;
    mtx->wait_count = 0;
}

/**
 * @brief 获取互斥锁（非阻塞）
 * 
 * 如果锁空闲，获取并记录持有者信息。
 * 如果锁已被持有，且等待者优先级高于持有者，触发优先级继承。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功获取, 0=锁已被持有
 * 
 * @par 获取流程:
 * 1. 如果锁未锁定，设置 locked=1，记录 owner 和 original_priority
 * 2. 如果锁已锁定，检查等待者优先级是否高于持有者
 * 3. 如果是，提升持有者优先级（优先级继承）
 * 4. 返回获取结果
 * 
 * @note 在临界区内执行
 */
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx) {
    hal_u8 result;
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (!mtx->locked) {
        /* 锁空闲，获取锁 */
        mtx->locked = 1;
        mtx->owner = current_task;
        mtx->original_priority = task_table[current_task].priority;
        result = 1;
    } else {
        /* 锁已被持有，检查是否需要优先级继承 */
        if (mtx->owner != HAL_TASK_ID_INVALID &&
            (hal_u32)mtx->owner < (hal_u32)num_tasks &&
            task_table[current_task].priority < task_table[mtx->owner].priority) {
            /* 等待者优先级更高，提升持有者优先级 */
            task_table[mtx->owner].priority = task_table[current_task].priority;
        }
        result = 0;  /* 获取失败 */
    }
    EXIT_CRITICAL();
    return result;
}

/**
 * @brief 获取互斥锁（带超时）
 *
 * 尝试获取互斥锁，失败期间触发优先级继承并按 tick 轮询等待。
 *
 * @param mtx           互斥锁指针
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功获取, HAL_TIMEOUT=超时
 */
hal_u8 mutex_take_timeout(mutex_t HAL_XDATA * mtx, hal_tick_t timeout_ticks) {
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return HAL_TIMEOUT;

    while (!mutex_take(mtx)) {
        if (timeout_ticks == 0) {
            return HAL_TIMEOUT;
        }
        ENTER_CRITICAL();
        if (mtx->wait_count < 255) {
            mtx->wait_count++;
        }
        EXIT_CRITICAL();

        task_delay(1);

        ENTER_CRITICAL();
        if (mtx->wait_count > 0) {
            mtx->wait_count--;
        }
        EXIT_CRITICAL();
        timeout_ticks--;
    }
    return HAL_OK;
}

/**
 * @brief 释放互斥锁
 * 
 * 只有锁的持有者才能释放锁。
 * 释放时恢复持有者的原始优先级（如果发生过优先级继承）。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功释放, 0=调用者不是锁的持有者
 * 
 * @par 释放流程:
 * 1. 检查调用者是否为持有者
 * 2. 如果不是，返回失败
 * 3. 恢复原始优先级
 * 4. 清除 locked 和 owner
 * 
 * @warning 只有锁的持有者才能释放锁
 */
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx) {
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    /* 检查调用者是否为持有者 */
    if (!mtx->locked || mtx->owner != current_task) {
        EXIT_CRITICAL();
        return 0;
    }
    /* 恢复原始优先级 */
    task_table[current_task].priority = mtx->original_priority;
    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    EXIT_CRITICAL();
    return 1;
}

/**
 * @brief 检查互斥锁状态
 * 
 * @param mtx  互斥锁指针
 * @return 1=已锁定, 0=未锁定
 */
hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx) {
    hal_u8 locked;
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return 0;
    ENTER_CRITICAL();
    locked = mtx->locked;
    EXIT_CRITICAL();
    return locked;
}

/**
 * @brief 获取锁的持有者
 * 
 * @param mtx  互斥锁指针
 * @return 持有者任务 ID，如果未锁定则返回 HAL_TASK_ID_INVALID
 */
hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx) {
    hal_task_id_t owner;
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return HAL_TASK_ID_INVALID;
    ENTER_CRITICAL();
    owner = mtx->owner;
    EXIT_CRITICAL();
    return owner;
}

#endif /* HAL_USE_MUTEX */
