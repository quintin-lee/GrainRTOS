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

#if HAL_USE_TIMER_DAEMON
#include "rtos/kernel.h"
#endif

/** @brief 软件定时器池，存储所有定时器实例 */
static software_timer_t HAL_XDATA timer_pool[SOFTWARE_TIMER_MAX];

#if HAL_USE_TIMER_DAEMON
static volatile hal_task_id_t sw_timer_daemon_id = HAL_TASK_ID_INVALID;
static volatile hal_u8 sw_timer_pending_any = 0;

#if HAL_USE_STATIC_TASK
#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
static hal_u8 HAL_XDATA sw_timer_daemon_stack[HAL_TIMER_DAEMON_STACK_SIZE];
#else
static hal_u8 __attribute__((aligned(8))) sw_timer_daemon_stack[HAL_TIMER_DAEMON_STACK_SIZE];
#endif
#endif
#endif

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
#if HAL_USE_TIMER_DAEMON
        timer_pool[i].pending_count = 0;
#endif
        timer_pool[i].callback = (timer_callback_t)HAL_NULL;
    }
#if HAL_USE_TIMER_DAEMON
    sw_timer_daemon_id = HAL_TASK_ID_INVALID;
    sw_timer_pending_any = 0;
#endif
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
#if HAL_USE_TIMER_DAEMON
            timer_pool[i].pending_count = 0;
#endif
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
#if HAL_USE_TIMER_DAEMON
        /* 重启使旧到期事件失效，避免旧 pending 与新周期重复触发 */
        timer_pool[timer_id].pending_count = 0;
#endif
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
    if (timer_pool[timer_id].state != TIMER_STATE_UNUSED) {
        timer_pool[timer_id].state = TIMER_STATE_EXPIRED;
#if HAL_USE_TIMER_DAEMON
        /* 已到期但尚未分发的单次定时器也可能有 pending_count，需一并清除 */
        timer_pool[timer_id].pending_count = 0;
#endif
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
#if HAL_USE_TIMER_DAEMON
    timer_pool[timer_id].pending_count = 0;
#endif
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
 * @warning 非 daemon 模式下回调在中断上下文中执行，应保持简短且不可阻塞；
 *          daemon 模式仅登记 pending_count，由守护任务在任务上下文分发
 */
void sw_timer_process(void) {
    hal_u8 i;
#if HAL_USE_TIMER_DAEMON
    hal_u8 woke = 0;

    hal_enter_critical();
#endif

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_RUNNING) {
            if (timer_pool[i].remaining > 0) {
                timer_pool[i].remaining--;
            }

            if (timer_pool[i].remaining == 0) {
#if HAL_USE_TIMER_DAEMON
                if (timer_pool[i].mode == TIMER_MODE_PERIODIC) {
                    timer_pool[i].remaining = timer_pool[i].interval;
                } else {
                    timer_pool[i].state = TIMER_STATE_EXPIRED;
                }
                if (timer_pool[i].pending_count < 255) {
                    timer_pool[i].pending_count++;
                }
                sw_timer_pending_any = 1;
                woke = 1;
#else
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
#endif
            }
        }
    }

#if HAL_USE_TIMER_DAEMON
    if (woke && sw_timer_daemon_id != HAL_TASK_ID_INVALID &&
        (hal_u32)sw_timer_daemon_id < (hal_u32)num_tasks &&
        task_table[sw_timer_daemon_id].state == TASK_WAITING) {
#if HAL_USE_WAIT_QUEUE
        if (task_table[sw_timer_daemon_id].wait_obj == (void HAL_XDATA *)&sw_timer_pending_any &&
            task_table[sw_timer_daemon_id].wait_obj_type == WAIT_OBJ_TIMER) {
            kernel_wait_clear(sw_timer_daemon_id);
            task_table[sw_timer_daemon_id].state = TASK_READY;
        }
#else
        if (task_table[sw_timer_daemon_id].delay_ticks == 0
#if HAL_USE_EVENT
            && task_table[sw_timer_daemon_id].wait_eg == (event_group_t HAL_XDATA *)HAL_NULL
#endif
        ) {
            task_table[sw_timer_daemon_id].state = TASK_READY;
        }
#endif
    }
    hal_exit_critical();
#endif
}

#if HAL_USE_TIMER_DAEMON
hal_u8 sw_timer_dispatch_pending(void) {
    hal_u8 i;
    hal_u8 dispatched = 0;
    hal_u8 any_left = 0;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        timer_callback_t cb = (timer_callback_t)HAL_NULL;

        hal_enter_critical();
        if (timer_pool[i].pending_count > 0) {
            timer_pool[i].pending_count--;
            cb = timer_pool[i].callback;
        }
        hal_exit_critical();

        if (cb != (timer_callback_t)HAL_NULL) {
            cb();
            dispatched++;
        }
    }

    hal_enter_critical();
    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].pending_count > 0) {
            any_left = 1;
            break;
        }
    }
    sw_timer_pending_any = any_left;
    hal_exit_critical();

    return dispatched;
}

hal_u8 sw_timer_dispatch_batch(void) {
    hal_u8 total = 0;
    hal_u8 round;

    for (round = 0; round < HAL_TIMER_DAEMON_BATCH_ROUNDS; round++) {
        hal_u8 dispatched = sw_timer_dispatch_pending();
        if (dispatched == 0) {
            break;
        }
        total = (hal_u8)(total + dispatched);
    }
    return total;
}

static void sw_timer_daemon_task(void) {
    while (1) {
        hal_u8 handled = sw_timer_dispatch_batch();

        if (handled > 0) {
            hal_u8 more;
            hal_enter_critical();
            more = sw_timer_pending_any;
            hal_exit_critical();
            if (more) {
                /* 达到批量上限仍有积压：阻塞 1 tick，让同/低优先级任务运行 */
                task_delay(1);
            }
            continue;
        }

        hal_enter_critical();
        if (!sw_timer_pending_any) {
#if HAL_USE_WAIT_QUEUE
            kernel_wait_on((void HAL_XDATA *)&sw_timer_pending_any, WAIT_OBJ_TIMER, 0);
#else
            task_table[current_task].delay_ticks = 0;
            task_table[current_task].state = TASK_WAITING;
#endif
            hal_exit_critical();
            task_yield();
        } else {
            hal_exit_critical();
        }
    }
}

hal_task_id_t sw_timer_start_daemon(void) {
    hal_task_id_t id;

    hal_enter_critical();
    if (sw_timer_daemon_id != HAL_TASK_ID_INVALID &&
        (hal_u32)sw_timer_daemon_id < (hal_u32)num_tasks &&
        task_table[sw_timer_daemon_id].state != TASK_DELETED &&
        task_table[sw_timer_daemon_id].task_func == sw_timer_daemon_task) {
        id = sw_timer_daemon_id;
        hal_exit_critical();
        return id;
    }

#if HAL_USE_STATIC_TASK
    id = task_create_static(
        sw_timer_daemon_task,
        HAL_TIMER_DAEMON_PRIORITY,
        sw_timer_daemon_stack,
        HAL_TIMER_DAEMON_STACK_SIZE
    );
#else
    id = task_create(
        sw_timer_daemon_task,
        HAL_TIMER_DAEMON_PRIORITY,
        HAL_TIMER_DAEMON_STACK_SIZE
    );
#endif
    sw_timer_daemon_id = id;
    hal_exit_critical();
    return id;
}

hal_task_id_t sw_timer_get_daemon_id(void) {
    return sw_timer_daemon_id;
}
#endif /* HAL_USE_TIMER_DAEMON */

#endif /* HAL_USE_SOFTWARE_TIMER */
