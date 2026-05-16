/**
 * @file event.c
 * @brief RTOS 事件标志组实现
 * 
 * 提供基于位标志的事件同步机制。
 * 任务可等待任意标志 (EVENT_WAIT_ANY) 或所有标志 (EVENT_WAIT_ALL)。
 * 
 * @par 工作流程:
 * 1. 任务调用 event_group_wait() 设置等待条件并进入等待态
 * 2. 其他任务或 ISR 调用 event_group_set() 设置标志
 * 3. 如果等待条件满足，唤醒等待的任务
 * 4. 被唤醒的任务清除已满足的标志（自动清除模式）
 */

#include "kernel.h"
#include "rtos/event.h"

#if HAL_USE_EVENT

/**
 * @brief 初始化事件标志组
 * 
 * 将所有标志位清零。
 */
void event_group_init(event_group_t HAL_XDATA * eg) {
    eg->flags = 0;
}

/**
 * @brief 设置事件标志
 * 
 * 将指定标志位置 1，并检查是否有等待的任务条件已满足。
 * 如果满足，唤醒任务并清除已使用的标志。
 * 
 * @note 可在中断服务例程中调用
 */
void event_group_set(event_group_t HAL_XDATA * eg, hal_u8 flags) {
    hal_u8 i;

    ENTER_CRITICAL();
    eg->flags |= flags;

    /* 遍历任务表，检查等待该事件组的任务 */
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].wait_eg == eg) {
            hal_u8 set = eg->flags & task_table[i].wait_eg_flags;
            /* 根据等待模式判断条件是否满足 */
            hal_u8 ok = task_table[i].wait_eg_mode == EVENT_WAIT_ALL ?
                (set == task_table[i].wait_eg_flags) : (set != 0);

            if (ok) {
                eg->flags &= ~set;  /* 清除已满足的标志 */
                task_table[i].state = TASK_READY;
                task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
            }
        }
    }
    EXIT_CRITICAL();
}

/**
 * @brief 清除事件标志
 * 
 * 将指定标志位清 0。
 */
void event_group_clear(event_group_t HAL_XDATA * eg, hal_u8 flags) {
    ENTER_CRITICAL();
    eg->flags &= ~flags;
    EXIT_CRITICAL();
}

/**
 * @brief 等待事件标志（阻塞）
 * 
 * 检查条件是否已满足，如果满足立即返回；
 * 否则当前任务进入等待态，直到条件满足或被其他事件唤醒。
 * 
 * @return 满足的标志位掩码
 */
hal_u8 event_group_wait(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all) {
    hal_u8 set_flags;
    hal_u8 satisfied;

    ENTER_CRITICAL();
    set_flags = eg->flags & flags;
    satisfied = (wait_all == EVENT_WAIT_ALL) ?
        (set_flags == flags) : (set_flags != 0);

    if (satisfied) {
        eg->flags &= ~set_flags;  /* 清除已满足的标志 */
        EXIT_CRITICAL();
        return set_flags;
    }

    /* 条件未满足，进入等待态 */
    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    EXIT_CRITICAL();

    scheduler();  /* 触发调度 */

    return eg->flags & flags;
}

/**
 * @brief 等待事件标志（带超时）
 * 
 * 与 event_group_wait() 类似，但增加超时机制。
 * 超时后任务自动转为就绪态。
 * 
 * @return WAIT_OK=事件满足, WAIT_TIMEOUT=超时
 */
hal_u8 event_group_wait_timeout(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks) {
    hal_u8 set_flags;
    hal_u8 satisfied;
    hal_u8 timeout = 0;

    ENTER_CRITICAL();
    set_flags = eg->flags & flags;
    satisfied = (wait_all == EVENT_WAIT_ALL) ?
        (set_flags == flags) : (set_flags != 0);

    if (satisfied) {
        eg->flags &= ~set_flags;
        EXIT_CRITICAL();
        return WAIT_OK;
    }

    /* 设置等待条件并进入等待态 */
    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    task_table[current_task].delay_ticks = timeout_ticks;
    EXIT_CRITICAL();

    scheduler();  /* 触发调度 */

    /* 检查是否超时 */
    if (task_table[current_task].delay_ticks == 0 && task_table[current_task].wait_eg == eg) {
        timeout = 1;
        task_table[current_task].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
    }

    return timeout ? WAIT_TIMEOUT : WAIT_OK;
}

#endif /* HAL_USE_EVENT */
