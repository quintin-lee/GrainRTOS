/**
 * @file software_timer.c
 * @brief RTOS 软件定时器实现
 * 
 * 提供基于系统 tick 的软件定时器功能。
 * 支持单次触发 (ONE_SHOT) 和周期触发 (PERIODIC) 两种模式。
 * 
 * @par 工作原理:
 * 定时器在系统 tick 中断中被轮询检查 (sw_timer_process())。
 * 当剩余时间减到 0 时执行回调函数。
 * 
 * @warning 回调函数在中断上下文中执行，应尽量简短，避免阻塞操作
 */

#include "rtos/software_timer.h"

#if HAL_USE_SOFTWARE_TIMER

/** @brief 软件定时器池，存储所有定时器实例 */
static software_timer_t HAL_XDATA timer_pool[SOFTWARE_TIMER_MAX];

/**
 * @brief 初始化软件定时器模块
 * 
 * 将所有定时器槽位标记为未使用。
 */
void sw_timer_init(void) {
    hal_u8 i;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        timer_pool[i].state = TIMER_STATE_UNUSED;
        timer_pool[i].mode = TIMER_MODE_ONE_SHOT;
        timer_pool[i].interval = 0;
        timer_pool[i].remaining = 0;
        timer_pool[i].callback = (timer_callback_t)HAL_NULL;
    }
}

/**
 * @brief 创建软件定时器
 * 
 * 找到空闲槽位，配置间隔、模式和回调函数。
 * 创建的定时器自动启动。
 */
hal_u8 sw_timer_create(hal_tick_t interval, hal_u8 mode, timer_callback_t callback) {
    hal_u8 i;

    if (callback == (timer_callback_t)HAL_NULL || interval == 0) {
        return HAL_TASK_ID_INVALID;
    }

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_UNUSED) {
            timer_pool[i].state = TIMER_STATE_RUNNING;
            timer_pool[i].mode = mode;
            timer_pool[i].interval = interval;
            timer_pool[i].remaining = interval;
            timer_pool[i].callback = callback;
            return i;
        }
    }

    return HAL_TASK_ID_INVALID;  /* 无空闲槽位 */
}

/**
 * @brief 启动/重启定时器
 * 
 * 重置剩余时间为间隔值，开始倒计时。
 */
void sw_timer_start(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    if (timer_pool[timer_id].state != TIMER_STATE_UNUSED) {
        timer_pool[timer_id].remaining = timer_pool[timer_id].interval;
        timer_pool[timer_id].state = TIMER_STATE_RUNNING;
    }
}

/**
 * @brief 停止定时器
 * 
 * 暂停定时器，标记为已到期状态。
 */
void sw_timer_stop(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    timer_pool[timer_id].state = TIMER_STATE_EXPIRED;
}

/**
 * @brief 删除定时器
 * 
 * 释放定时器槽位供新定时器使用。
 */
void sw_timer_delete(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    timer_pool[timer_id].state = TIMER_STATE_UNUSED;
    timer_pool[timer_id].callback = (timer_callback_t)HAL_NULL;
}

/**
 * @brief 获取定时器状态
 */
hal_u8 sw_timer_get_state(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return TIMER_STATE_UNUSED;

    return timer_pool[timer_id].state;
}

/**
 * @brief 获取定时器剩余时间
 */
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return 0;

    return timer_pool[timer_id].remaining;
}

/**
 * @brief 处理定时器更新
 * 
 * 遍历所有定时器，递减运行中定时器的剩余时间。
 * 到期时执行回调，并根据模式处理：
 * - 周期模式：重装剩余时间继续运行
 * - 单次模式：标记为已到期
 * 
 * @note 该函数由系统 tick ISR 调用
 */
void sw_timer_process(void) {
    hal_u8 i;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_RUNNING) {
            if (timer_pool[i].remaining > 0) {
                timer_pool[i].remaining--;
            }

            if (timer_pool[i].remaining == 0) {
                /* 定时器到期，执行回调 */
                if (timer_pool[i].callback != (timer_callback_t)HAL_NULL) {
                    timer_pool[i].callback();
                }

                if (timer_pool[i].mode == TIMER_MODE_PERIODIC) {
                    /* 周期模式：重装并继续 */
                    timer_pool[i].remaining = timer_pool[i].interval;
                } else {
                    /* 单次模式：标记为已到期 */
                    timer_pool[i].state = TIMER_STATE_EXPIRED;
                }
            }
        }
    }
}

#endif /* HAL_USE_SOFTWARE_TIMER */
