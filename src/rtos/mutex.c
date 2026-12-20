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
 * @brief 计算任务的有效优先级（基础优先级与所有持有锁最高等待优先级的最小值）
 *
 * @note 必须在临界区内调用
 */
void mutex_recalc_priority_for_task(hal_task_id_t task_id) {
    hal_priority_t best;
    mutex_t HAL_XDATA * m;

    if (task_id == HAL_TASK_ID_INVALID || (hal_u32)task_id >= (hal_u32)num_tasks) {
        return;
    }

    best = task_table[task_id].base_priority;
    m = task_table[task_id].owned_mutexes;
    while (m != (mutex_t HAL_XDATA *)HAL_NULL) {
        if (m->wait_prio < best) {
            best = m->wait_prio;
        }
        m = m->next_owned;
    }
    task_table[task_id].priority = best;
}

/**
 * @brief 沿 owner -> wait_mtx -> owner 链向上传递优先级继承
 *
 * @note 必须在临界区内调用；最多传播 MAX_TASKS 层防止成环死循环
 */
static void mutex_boost_chain(hal_task_id_t owner, hal_priority_t prio) {
    hal_u8 depth = 0;

    while (owner != HAL_TASK_ID_INVALID &&
           (hal_u32)owner < (hal_u32)num_tasks &&
           depth < MAX_TASKS) {
        mutex_t HAL_XDATA * next_mtx;
        if (prio < task_table[owner].priority) {
            task_table[owner].priority = prio;
        } else {
            break;
        }
        next_mtx = task_table[owner].wait_mtx;
        if (next_mtx == (mutex_t HAL_XDATA *)HAL_NULL || !next_mtx->locked) {
            break;
        }
        if (prio < next_mtx->wait_prio) {
            next_mtx->wait_prio = prio;
        }
        owner = next_mtx->owner;
        depth++;
    }
}

/**
 * @brief 重新计算 wait_prio 并沿 owner -> wait_mtx 链向上传播优先级变化
 *
 * 先重新计算当前锁的 wait_prio 与直接持有者的有效优先级；若持有者自己
 * 也在等待另一把锁，则继续重算上游锁及其持有者，确保等待超时/取消时
 * 继承优先级也能沿整条链回退。
 *
 * @note 必须在临界区内调用；最多传播 MAX_TASKS 层防止成环死循环
 */
static void mutex_recalc_wait_prio(mutex_t HAL_XDATA * mtx) {
    hal_u8 depth = 0;
    hal_u8 i;

    while (mtx != (mutex_t HAL_XDATA *)HAL_NULL && depth < MAX_TASKS) {
        hal_priority_t best = 0xFF;
        hal_task_id_t owner;

        for (i = 0; i < num_tasks; i++) {
            if (task_table[i].state == TASK_WAITING && task_table[i].wait_mtx == mtx) {
                if (task_table[i].priority < best) {
                    best = task_table[i].priority;
                }
            }
        }

        mtx->wait_prio = best;
        if (!mtx->locked) {
            break;
        }

        owner = mtx->owner;
        if (owner == HAL_TASK_ID_INVALID || (hal_u32)owner >= (hal_u32)num_tasks) {
            break;
        }

        mutex_recalc_priority_for_task(owner);
        mtx = task_table[owner].wait_mtx;
        depth++;
    }
}

/**
 * @brief 取消任务的互斥锁等待登记并重算相关 PI
 *
 * @note 必须在临界区内调用
 */
void mutex_cancel_wait_for_task(hal_task_id_t task_id) {
    mutex_t HAL_XDATA * waiting;

    if (task_id == HAL_TASK_ID_INVALID || (hal_u32)task_id >= (hal_u32)num_tasks) {
        return;
    }

    waiting = task_table[task_id].wait_mtx;
    if (waiting == (mutex_t HAL_XDATA *)HAL_NULL) {
        return;
    }

    task_table[task_id].wait_mtx = (mutex_t HAL_XDATA *)HAL_NULL;
    if (waiting->wait_count > 0) {
        waiting->wait_count--;
    }
    mutex_recalc_wait_prio(waiting);
}

void mutex_on_waiter_priority_changed(hal_task_id_t task_id) {
    mutex_t HAL_XDATA * waiting;

    if (task_id == HAL_TASK_ID_INVALID || (hal_u32)task_id >= (hal_u32)num_tasks) {
        return;
    }

    waiting = task_table[task_id].wait_mtx;
    if (waiting != (mutex_t HAL_XDATA *)HAL_NULL && waiting->locked) {
        hal_priority_t prio = task_table[task_id].priority;
        mutex_recalc_wait_prio(waiting);
        if (prio < waiting->wait_prio) {
            waiting->wait_prio = prio;
        }
        mutex_boost_chain(waiting->owner, waiting->wait_prio);
    }
}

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
    mtx->wait_prio = 0xFF;
    mtx->wait_count = 0;
    mtx->next_owned = (mutex_t HAL_XDATA *)HAL_NULL;
}

/**
 * @brief 获取互斥锁（非阻塞）
 * 
 * 如果锁空闲，获取并记录持有者信息及持有链表。
 * 如果锁已被持有，且等待者优先级高于持有者，触发链式优先级继承。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功获取, 0=锁已被持有
 * 
 * @note 在临界区内执行
 */
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx) {
    hal_u8 result;
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    if (!mtx->locked) {
        /* 锁空闲，获取锁并加入持有链表；仍登记在等待链上的任务可能尚未被唤醒，
         * 必须重新扫描并继承其优先级，避免 WAIT_QUEUE=0 轮询窗口内丢失 PI。 */
        mtx->locked = 1;
        mtx->owner = current_task;
        mtx->wait_prio = 0xFF;
        mtx->next_owned = task_table[current_task].owned_mutexes;
        task_table[current_task].owned_mutexes = mtx;
        mutex_recalc_wait_prio(mtx);
        result = 1;
    } else {
        /* 锁已被他人持有，记录等待优先级并沿依赖链提升持有者优先级 */
        if (mtx->owner != HAL_TASK_ID_INVALID &&
            mtx->owner != current_task &&
            (hal_u32)mtx->owner < (hal_u32)num_tasks) {
            hal_priority_t waiter_prio = task_table[current_task].priority;
            if (waiter_prio < mtx->wait_prio) {
                mtx->wait_prio = waiter_prio;
            }
            mutex_boost_chain(mtx->owner, waiter_prio);
        }
        result = 0;  /* 获取失败 */
    }
    EXIT_CRITICAL();
    return result;
}

/**
 * @brief 获取互斥锁（带超时）
 *
 * 尝试获取互斥锁，失败期间登记 wait_mtx 以支持链式优先级继承并按 tick 轮询等待。
 *
 * @param mtx           互斥锁指针
 * @param timeout_ticks 超时时间（tick 数）
 * @return HAL_OK=成功获取, HAL_TIMEOUT=超时
 */
hal_status_t mutex_take_timeout(mutex_t HAL_XDATA * mtx, hal_tick_t timeout_ticks) {
    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return HAL_TIMEOUT;

    while (!mutex_take(mtx)) {
#if HAL_USE_WAIT_QUEUE
        hal_tick_t remaining;
#endif
        if (timeout_ticks == 0) {
            ENTER_CRITICAL();
            mutex_recalc_wait_prio(mtx);
            EXIT_CRITICAL();
            return HAL_TIMEOUT;
        }
        ENTER_CRITICAL();
        if (!mtx->locked) {
            EXIT_CRITICAL();
            continue;
        }
        if (mtx->wait_count < 255) {
            mtx->wait_count++;
        }
        task_table[current_task].wait_mtx = mtx;
#if HAL_USE_WAIT_QUEUE
        kernel_wait_on(mtx, WAIT_OBJ_MUTEX, timeout_ticks);
        EXIT_CRITICAL();

        task_yield();

        ENTER_CRITICAL();
#ifdef HOST_TEST
        if (task_table[current_task].state == TASK_WAITING) {
            kernel_wait_clear(current_task);
            task_table[current_task].delay_ticks = 0;
            mutex_cancel_wait_for_task(current_task);
            EXIT_CRITICAL();
            return HAL_TIMEOUT;
        }
#endif
        kernel_wait_clear(current_task);
        remaining = task_table[current_task].delay_ticks;
#else
        EXIT_CRITICAL();

        task_delay(1);

        ENTER_CRITICAL();
#endif
        mutex_cancel_wait_for_task(current_task);
#if HAL_USE_WAIT_QUEUE
        if (remaining == 0) {
            if (mutex_take(mtx)) {
                EXIT_CRITICAL();
                return HAL_OK;
            }
            /* Final failed attempt must not leave a transient PI boost behind. */
            mutex_recalc_wait_prio(mtx);
            EXIT_CRITICAL();
            return HAL_TIMEOUT;
        }
        EXIT_CRITICAL();
        timeout_ticks = remaining;
#else
        EXIT_CRITICAL();
        timeout_ticks--;
#endif
    }
    return HAL_OK;
}

/**
 * @brief 释放互斥锁
 * 
 * 只有锁的持有者才能释放锁。
 * 释放时从持有链表摘除并依据剩余持有锁重算优先级，避免多锁覆盖或泄漏；
 * 若发生降级或有任务正在等待，临界区外触发 task_yield()。
 * 
 * @param mtx  互斥锁指针
 * @return 1=成功释放, 0=调用者不是锁的持有者
 * 
 * @warning 只有锁的持有者才能释放锁
 */
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx) {
    hal_u8 need_yield = 0;
    hal_priority_t old_prio;
    mutex_t HAL_XDATA * curr;
    mutex_t HAL_XDATA * prev = (mutex_t HAL_XDATA *)HAL_NULL;

    if (mtx == (mutex_t HAL_XDATA *)HAL_NULL) return 0;

    ENTER_CRITICAL();
    /* 检查调用者是否为持有者 */
    if (!mtx->locked || mtx->owner != current_task) {
        EXIT_CRITICAL();
        return 0;
    }

    /* 从当前任务的持有链表中移除该锁 */
    curr = task_table[current_task].owned_mutexes;
    while (curr != (mutex_t HAL_XDATA *)HAL_NULL && curr != mtx) {
        prev = curr;
        curr = curr->next_owned;
    }
    if (curr == mtx) {
        if (prev == (mutex_t HAL_XDATA *)HAL_NULL) {
            task_table[current_task].owned_mutexes = mtx->next_owned;
        } else {
            prev->next_owned = mtx->next_owned;
        }
    }

    mtx->locked = 0;
    mtx->owner = HAL_TASK_ID_INVALID;
    mtx->wait_prio = 0xFF;
    mtx->next_owned = (mutex_t HAL_XDATA *)HAL_NULL;

    old_prio = task_table[current_task].priority;
    mutex_recalc_priority_for_task(current_task);

#if HAL_USE_WAIT_QUEUE
    if (kernel_wake_one(mtx, WAIT_OBJ_MUTEX)) {
        need_yield = 1;
    }
#endif
    if (mtx->wait_count > 0 || task_table[current_task].priority > old_prio) {
        need_yield = 1;
    }
    EXIT_CRITICAL();

    if (need_yield && rtos_running) {
        task_yield();
    }
    return 1;
}

/**
 * @brief 释放指定任务持有的所有互斥锁（防止 task_delete 导致死锁）
 *
 * @note 必须在临界区内调用
 */
void mutex_release_all_for_task(hal_task_id_t task_id) {
    mutex_t HAL_XDATA * m;

    if (task_id == HAL_TASK_ID_INVALID || (hal_u32)task_id >= (hal_u32)num_tasks) {
        return;
    }

    mutex_cancel_wait_for_task(task_id);

    m = task_table[task_id].owned_mutexes;
    task_table[task_id].owned_mutexes = (mutex_t HAL_XDATA *)HAL_NULL;

    while (m != (mutex_t HAL_XDATA *)HAL_NULL) {
        mutex_t HAL_XDATA * next = m->next_owned;
        m->locked = 0;
        m->owner = HAL_TASK_ID_INVALID;
        m->wait_prio = 0xFF;
        m->next_owned = (mutex_t HAL_XDATA *)HAL_NULL;
#if HAL_USE_WAIT_QUEUE
        (void)kernel_wake_one(m, WAIT_OBJ_MUTEX);
#endif
        m = next;
    }
    task_table[task_id].priority = task_table[task_id].base_priority;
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
