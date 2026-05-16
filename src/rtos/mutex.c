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
 */

#include "rtos/mutex.h"

#if HAL_USE_MUTEX

/**
 * @brief 初始化互斥锁
 * 
 * 设置锁为未锁定状态，清除持有者信息。
 */
void mutex_init(mutex_t HAL_XDATA * mtx) {
    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    mtx->original_priority = HAL_PRIORITY_IDLE;
}

/**
 * @brief 获取互斥锁（非阻塞）
 * 
 * 如果锁空闲，获取并记录持有者信息。
 * 如果锁已被持有，且等待者优先级高于持有者，触发优先级继承。
 */
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx) {
    hal_u8 result;
    ENTER_CRITICAL();
    if (!mtx->locked) {
        /* 锁空闲，获取锁 */
        mtx->locked = 1;
        mtx->owner = current_task;
        mtx->original_priority = task_table[current_task].priority;
        result = 1;
    } else {
        /* 锁已被持有，检查是否需要优先级继承 */
        if (task_table[current_task].priority < task_table[mtx->owner].priority) {
            /* 等待者优先级更高，提升持有者优先级 */
            task_table[mtx->owner].priority = task_table[current_task].priority;
        }
        result = 0;  /* 获取失败 */
    }
    EXIT_CRITICAL();
    return result;
}

/**
 * @brief 释放互斥锁
 * 
 * 只有锁的持有者才能释放锁。
 * 释放时恢复持有者的原始优先级（如果发生过优先级继承）。
 */
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx) {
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
 */
hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx) {
    return mtx->locked;
}

/**
 * @brief 获取锁的持有者
 */
hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx) {
    return mtx->owner;
}

#endif /* HAL_USE_MUTEX */
