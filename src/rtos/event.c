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
 * 
 * @par 使用场景:
 * - 多条件同步（等待多个事件同时发生）
 * - 中断通知任务（ISR 设置标志，任务等待处理）
 * - 状态机事件驱动
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "kernel.h"
#include "rtos/event.h"

#if HAL_USE_EVENT

/**
 * @brief 初始化事件标志组
 * 
 * 将所有标志位清零。
 * 
 * @param eg  事件标志组指针
 */
void event_group_init(event_group_t HAL_XDATA * eg) {
    if (eg == (event_group_t HAL_XDATA *)HAL_NULL) return;
    eg->flags = 0;
}

/**
 * @brief 设置事件标志
 * 
 * 将指定标志位置 1，并检查是否有等待的任务条件已满足。
 * 如果满足，唤醒任务并清除已使用的标志。
 * 
 * @param eg     事件标志组指针
 * @param flags  要设置的标志位掩码
 * 
 * @par 处理流程:
 * 1. 设置标志位：eg->flags |= flags
 * 2. 遍历任务表查找等待该事件组的任务
 * 3. 根据等待模式（ANY/ALL）判断条件是否满足
 * 4. 如果满足，清除已使用的标志，唤醒任务
 * 
 * @note 可在中断服务例程中调用
 */
void event_group_set(event_group_t HAL_XDATA * eg, hal_u8 flags) {
    hal_u8 i;
    hal_u8 flags_to_clear = 0;
    hal_u8 woke = 0;

    if (eg == (event_group_t HAL_XDATA *)HAL_NULL) return;

    ENTER_CRITICAL();
    eg->flags |= flags;

    /* 先遍历所有等待任务判断唤醒条件，再统一清除消费的标志（广播语义） */
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].wait_eg == eg) {
            hal_u8 set = eg->flags & task_table[i].wait_eg_flags;
            hal_u8 ok = task_table[i].wait_eg_mode == EVENT_WAIT_ALL ?
                (set == task_table[i].wait_eg_flags) : (set != 0);

            if (ok) {
                flags_to_clear |= set;
                task_table[i].wait_eg_flags = set;  /* 暂存唤醒时命中的标志 */
                task_table[i].delay_ticks = 0;
                task_table[i].state = TASK_READY;
                task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
                woke = 1;
            }
        }
    }
    eg->flags &= ~flags_to_clear;
    EXIT_CRITICAL();

#if defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION)
    if (woke && rtos_running) {
        hal_context_switch();
    }
#else
    (void)woke;
#endif
}

/**
 * @brief 清除事件标志
 * 
 * 将指定的标志位清 0。
 * 
 * @param eg     事件标志组指针
 * @param flags  要清除的标志位掩码
 * 
 * @note 在临界区内执行
 */
void event_group_clear(event_group_t HAL_XDATA * eg, hal_u8 flags) {
    if (eg == (event_group_t HAL_XDATA *)HAL_NULL) return;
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
 * @param eg        事件标志组指针
 * @param flags     期望等待的标志位掩码
 * @param wait_all  等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
 * @return 满足的标志位掩码
 * 
 * @par 行为:
 * - 如果条件已满足，清除标志并立即返回
 * - 否则设置等待条件，进入等待态，触发调度
 * - 被唤醒后返回实际满足的标志
 * 
 * @par 示例:
 * @code
 * // 等待事件 1 或 事件 2 发生
 * event_group_wait(&eg, 0x03, EVENT_WAIT_ANY);
 * 
 * // 等待事件 1 和 事件 2 同时发生
 * event_group_wait(&eg, 0x03, EVENT_WAIT_ALL);
 * @endcode
 */
hal_u8 event_group_wait(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all) {
    hal_u8 set_flags;
    hal_u8 satisfied;
    hal_task_id_t self = current_task;

    if (eg == (event_group_t HAL_XDATA *)HAL_NULL || flags == 0) return 0;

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
    task_table[self].wait_eg = eg;
    task_table[self].wait_eg_flags = flags;
    task_table[self].wait_eg_mode = wait_all;
    task_table[self].state = TASK_WAITING;
    EXIT_CRITICAL();

    task_yield();  /* 触发真实上下文切换 */

    ENTER_CRITICAL();
    set_flags = task_table[self].wait_eg_flags;
    EXIT_CRITICAL();
    return set_flags;
}

/**
 * @brief 等待事件标志（带超时）
 * 
 * 与 event_group_wait() 类似，但增加超时机制。
 * 超时后任务自动转为就绪态。
 * 
 * @param eg            事件标志组指针
 * @param flags         期望等待的标志位掩码
 * @param wait_all      等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
 * @param timeout_ticks 超时时间（tick 数）
 * @param matched_flags 输出实际命中位，可为 NULL
 * @return WAIT_OK=事件满足, WAIT_TIMEOUT=超时或参数无效
 *
 * @par 超时处理:
 * - 成功：返回 WAIT_OK，清除命中标志并写入 *matched_flags
 * - 超时：清除 wait_eg/wait_eg_flags 并返回 WAIT_TIMEOUT，*matched_flags=0
 *
 * @note event_group_set() 为广播语义，多个等待者可共享同一事件命中。
 */
hal_status_t event_group_wait_timeout_ex(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks, hal_u8 * matched_flags) {
    hal_u8 set_flags;
    hal_u8 satisfied;
    hal_u8 timeout = 0;
    hal_task_id_t self = current_task;

    if (matched_flags != HAL_NULL) {
        *matched_flags = 0;
    }
    if (eg == (event_group_t HAL_XDATA *)HAL_NULL || flags == 0) return WAIT_TIMEOUT;

    ENTER_CRITICAL();
    set_flags = eg->flags & flags;
    satisfied = (wait_all == EVENT_WAIT_ALL) ?
        (set_flags == flags) : (set_flags != 0);

    if (satisfied) {
        eg->flags &= ~set_flags;
        if (matched_flags != HAL_NULL) {
            *matched_flags = set_flags;
        }
        EXIT_CRITICAL();
        return WAIT_OK;
    }

    if (timeout_ticks == 0) {
        EXIT_CRITICAL();
        return WAIT_TIMEOUT;
    }

    /* 设置等待条件并进入等待态 */
    task_table[self].wait_eg = eg;
    task_table[self].wait_eg_flags = flags;
    task_table[self].wait_eg_mode = wait_all;
    task_table[self].state = TASK_WAITING;
    task_table[self].delay_ticks = timeout_ticks;
    EXIT_CRITICAL();

    task_yield();  /* 触发真实上下文切换 */

    /* 临界区内检查是否超时或被 suspend/resume 异常唤醒 */
    ENTER_CRITICAL();
    set_flags = task_table[self].wait_eg_flags;
    if ((task_table[self].delay_ticks == 0 && task_table[self].wait_eg == eg) ||
        set_flags == 0) {
        timeout = 1;
        task_table[self].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        task_table[self].wait_eg_flags = 0;
    } else if (matched_flags != HAL_NULL) {
        *matched_flags = set_flags;
    }
    EXIT_CRITICAL();

    return timeout ? WAIT_TIMEOUT : WAIT_OK;
}

/**
 * @brief 等待事件标志（带超时，兼容接口）
 *
 * 不返回实际命中位；需要命中位时使用 event_group_wait_timeout_ex()。
 */
hal_status_t event_group_wait_timeout(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks) {
    return event_group_wait_timeout_ex(eg, flags, wait_all, timeout_ticks, (hal_u8 *)HAL_NULL);
}

#endif /* HAL_USE_EVENT */
