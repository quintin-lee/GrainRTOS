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
 * @par 使用场景:
 * - 周期性任务（如传感器采样、LED 闪烁）
 * - 超时检测
 * - 延时执行
 * 
 * @warning 回调函数在中断上下文中执行，应尽量简短，避免阻塞操作
 * @author RTOS Team
 * @date 2026
 */

#include "rtos/software_timer.h"

#if HAL_USE_SOFTWARE_TIMER

/** @brief 软件定时器池，存储所有定时器实例 */
static software_timer_t HAL_XDATA timer_pool[SOFTWARE_TIMER_MAX];

/**
 * @brief 初始化软件定时器模块
 * 
 * 将所有定时器槽位标记为未使用。
 * 
 * @note 必须在创建任何定时器之前调用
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
 * 
 * @param interval  定时器间隔（tick 数）
 * @param mode      定时器模式（TIMER_MODE_ONE_SHOT 或 TIMER_MODE_PERIODIC）
 * @param callback  到期回调函数
 * @return 定时器 ID (0 ~ SOFTWARE_TIMER_MAX-1)，失败返回 HAL_TASK_ID_INVALID
 * 
 * @par 创建流程:
 * 1. 检查回调和间隔有效性
 * 2. 查找空闲槽位（state == TIMER_STATE_UNUSED）
 * 3. 配置定时器字段
 * 4. 设置状态为 TIMER_STATE_RUNNING
 * 
 * @note 创建的定时器初始状态为运行中，无需调用 sw_timer_start()
 */
hal_u8 sw_timer_create(hal_tick_t interval, hal_u8 mode, timer_callback_t callback) {
    hal_u8 i;

    if (callback == (timer_callback_t)HAL_NULL || interval == 0 ||
        (mode != TIMER_MODE_ONE_SHOT && mode != TIMER_MODE_PERIODIC)) {
        return HAL_TASK_ID_INVALID;
    }

    hal_enter_critical();
    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_UNUSED) {
            timer_pool[i].state = TIMER_STATE_RUNNING;
            timer_pool[i].mode = mode;
            timer_pool[i].interval = interval;
            timer_pool[i].remaining = interval;
            timer_pool[i].callback = callback;
            hal_exit_critical();
            return i;
        }
    }

    hal_exit_critical();
    return HAL_TASK_ID_INVALID;  /* 无空闲槽位 */
}

/**
 * @brief 启动/重启定时器
 * 
 * 重置剩余时间为间隔值，开始倒计时。
 * 
 * @param timer_id  定时器 ID
 * 
 * @note 如果定时器已在运行，则重新开始倒计时
 */
void sw_timer_start(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    hal_enter_critical();
    if (timer_pool[timer_id].state != TIMER_STATE_UNUSED) {
        timer_pool[timer_id].remaining = timer_pool[timer_id].interval;
        timer_pool[timer_id].state = TIMER_STATE_RUNNING;
    }
    hal_exit_critical();
}

/**
 * @brief 停止定时器
 * 
 * 暂停定时器，标记为已到期状态。
 * 
 * @param timer_id  定时器 ID
 * 
 * @note 可通过 sw_timer_start() 恢复
 */
void sw_timer_stop(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    hal_enter_critical();
    if (timer_pool[timer_id].state == TIMER_STATE_RUNNING) {
        timer_pool[timer_id].state = TIMER_STATE_EXPIRED;
    }
    hal_exit_critical();
}

/**
 * @brief 删除定时器
 * 
 * 释放定时器槽位供新定时器使用。
 * 
 * @param timer_id  定时器 ID
 * 
 * @note 删除后槽位可被新定时器复用
 */
void sw_timer_delete(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    hal_enter_critical();
    timer_pool[timer_id].state = TIMER_STATE_UNUSED;
    timer_pool[timer_id].callback = (timer_callback_t)HAL_NULL;
    hal_exit_critical();
}

/**
 * @brief 获取定时器状态
 * 
 * @param timer_id  定时器 ID
 * @return 定时器状态（见 @ref timer_states）
 */
hal_u8 sw_timer_get_state(hal_u8 timer_id) {
    hal_u8 state;
    if (timer_id >= SOFTWARE_TIMER_MAX) return TIMER_STATE_UNUSED;

    hal_enter_critical();
    state = timer_pool[timer_id].state;
    hal_exit_critical();
    return state;
}

/**
 * @brief 获取定时器剩余时间
 * 
 * @param timer_id  定时器 ID
 * @return 剩余 tick 数
 */
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id) {
    hal_tick_t rem;
    if (timer_id >= SOFTWARE_TIMER_MAX) return 0;

    hal_enter_critical();
    rem = timer_pool[timer_id].remaining;
    hal_exit_critical();
    return rem;
}

/**
 * @brief 处理定时器更新
 * 
 * 遍历所有定时器，递减运行中定时器的剩余时间。
 * 到期时执行回调，并根据模式处理：
 * - 周期模式：重装剩余时间继续运行
 * - 单次模式：标记为已到期
 * 
 * @par 处理流程:
 * 1. 遍历所有定时器
 * 2. 如果状态为 RUNNING 且 remaining > 0，递减
 * 3. 如果 remaining == 0，执行回调
 * 4. 根据模式处理：PERIODIC 重装，ONE_SHOT 标记为 EXPIRED
 * 
 * @note 该函数由系统 tick ISR 调用
 * @warning 回调在中断上下文中执行，应保持简短
 */
void sw_timer_process(void) {
    hal_u8 i;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_RUNNING) {
            if (timer_pool[i].remaining > 0) {
                timer_pool[i].remaining--;
            }

            if (timer_pool[i].remaining == 0) {
                timer_callback_t cb = timer_pool[i].callback;

                /* 先更新状态/重装，避免回调内 stop/delete 被覆盖 */
                if (timer_pool[i].mode == TIMER_MODE_PERIODIC) {
                    timer_pool[i].remaining = timer_pool[i].interval;
                } else {
                    timer_pool[i].state = TIMER_STATE_EXPIRED;
                }

                if (cb != (timer_callback_t)HAL_NULL) {
                    cb();
                }
            }
        }
    }
}

#endif /* HAL_USE_SOFTWARE_TIMER */
