#include "rtos/mutex.h"

void mutex_init(mutex_t HAL_XDATA * mtx) {
    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    mtx->original_priority = HAL_PRIORITY_IDLE;
}

hal_u8 mutex_take(mutex_t HAL_XDATA * mtx) {
    hal_u8 result;
    ENTER_CRITICAL();
    if (!mtx->locked) {
        mtx->locked = 1;
        mtx->owner = current_task;
        mtx->original_priority = task_table[current_task].priority;
        result = 1;
    } else {
        if (task_table[current_task].priority < task_table[mtx->owner].priority) {
            task_table[mtx->owner].priority = task_table[current_task].priority;
        }
        result = 0;
    }
    EXIT_CRITICAL();
    return result;
}

hal_u8 mutex_give(mutex_t HAL_XDATA * mtx) {
    ENTER_CRITICAL();
    if (!mtx->locked || mtx->owner != current_task) {
        EXIT_CRITICAL();
        return 0;
    }
    task_table[current_task].priority = mtx->original_priority;
    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    EXIT_CRITICAL();
    return 1;
}

hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx) {
    return mtx->locked;
}

hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx) {
    return mtx->owner;
}
