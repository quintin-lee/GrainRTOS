/**
 * @file kernel.c
 * @brief RTOS 内核调度器实现
 * 
 * 实现基于优先级的抢占式调度器，支持时间片轮转。
 * 
 * @par 调度策略:
 * 1. 优先级调度：数值越小优先级越高
 * 2. 时间片轮转：同级任务共享 CPU，每个任务分配固定时间片
 * 3. 抢占式：系统 tick 中断触发调度，高优先级任务可抢占低优先级
 * 
 * @par 任务状态流转:
 * @code
 * 创建 -> READY <-> RUNNING -> SUSPENDED
 *               |                    |
 *               v                    v
 *           WAITING (delay)       READY (resume)
 *               |
 *               v
 *           DELETED
 * @endcode
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

#if HAL_USE_SOFTWARE_TIMER && HAL_USE_TIMER_DAEMON
#include "rtos/software_timer.h"
#endif

#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
#include <string.h>
#endif

/**
 * @defgroup kernel_globals 内核全局变量
 * @{
 */

/** @brief 全局任务表，存储所有任务的 TCB */
tcb_t HAL_XDATA task_table[MAX_TASKS];

/** @brief 当前正在运行的任务 ID */
hal_task_id_t current_task = 0;

/** @brief 系统中任务总数（包括已删除但未复用的槽位） */
hal_u8 num_tasks = 0;

/** @brief 嵌套临界区深度与保存的中断状态 */
#if defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION)
volatile hal_u32 hal_critical_depth = 0;
volatile hal_u32 hal_saved_irq = 0;
#else
volatile unsigned char hal_critical_depth = 0;
volatile unsigned char hal_saved_irq = 0;
#endif

/** @brief 安全校验任务 ID（兼容有符号/无符号 hal_task_id_t） */
#define IS_VALID_TASK_ID(id) ((id) != HAL_TASK_ID_INVALID && (hal_u32)(id) < (hal_u32)num_tasks)

/** @brief RTOS 运行标志（0=未启动, 1=运行中） */
hal_u8 rtos_running = 0;
#if HAL_USE_TASK_STATS
static volatile hal_u32 kernel_total_switches = 0;
#endif
#if HAL_USE_MEMORY && HAL_USE_TASK_CONTROL
/** @brief 有自删除任务的动态栈等待下一次调度后回收 */
static hal_u8 deferred_stack_reap = 0;
#endif

/** @} */

/**
 * @brief 初始化内核
 * 
 * 清空任务表，将所有 TCB 条目重置为默认状态。
 * 必须在创建任何任务之前调用。
 * 
 * @par 初始化内容:
 * - 所有任务状态设为 TASK_DELETED
 * - 优先级设为 HAL_PRIORITY_IDLE
 * - 时间片设为 HAL_TIME_SLICE
 * - 清空等待事件和栈指针
 * 
 * @warning 调用后会清除所有已有任务状态
 * @note 此函数应在 main() 中硬件初始化后调用
 */
void kernel_init(void) {
    hal_u8 i;

    for (i = 0; i < MAX_TASKS; i++) {
        task_table[i].id = i;
        task_table[i].state = TASK_DELETED;
        task_table[i].priority = HAL_PRIORITY_IDLE;
#if HAL_USE_MUTEX
        task_table[i].base_priority = HAL_PRIORITY_IDLE;
        task_table[i].owned_mutexes = (mutex_t HAL_XDATA *)HAL_NULL;
        task_table[i].wait_mtx = (mutex_t HAL_XDATA *)HAL_NULL;
#endif
        task_table[i].delay_ticks = 0;
#if HAL_TIME_SLICE > 0
        task_table[i].time_slice = HAL_TIME_SLICE;
#endif
#if HAL_USE_EVENT
        task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        task_table[i].wait_eg_flags = 0;
        task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
#endif
#if HAL_USE_WAIT_QUEUE
        task_table[i].wait_obj = (void HAL_XDATA *)HAL_NULL;
        task_table[i].wait_obj_type = WAIT_OBJ_NONE;
#endif
        task_table[i].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].stack_size = 0;
        task_table[i].task_func = (task_func_t)HAL_NULL;
#if HAL_USE_STATIC_TASK && HAL_USE_MEMORY
        task_table[i].is_static_stack = 0;
#endif
#if HAL_USE_TASK_STATS
        task_table[i].switch_count = 0;
#endif
    }

    current_task = 0;
    num_tasks = 0;
    rtos_running = 0;
#if HAL_USE_TASK_STATS
    kernel_total_switches = 0;
#endif
#if HAL_USE_MEMORY && HAL_USE_TASK_CONTROL
    deferred_stack_reap = 0;
#endif
    hal_critical_depth = 0;
    hal_saved_irq = 0;
}

/**
 * @brief 创建新任务
 * 
 * 找到空闲槽位，分配栈空间，初始化 TCB 和栈帧。
 * 
 * @param task_func   任务入口函数指针
 * @param priority    任务优先级（数值越小优先级越高）
 * @param stack_size  任务栈大小（字节）
 * @return 成功返回任务 ID，失败返回 HAL_TASK_ID_INVALID
 * 
 * @par 创建流程:
 * 1. 进入临界区
 * 2. 查找空闲槽位（TASK_DELETED 或 task_func 为 NULL）
 * 3. 分配栈内存
 * 4. 初始化栈金丝雀（如果启用）
 * 5. 初始化栈帧
 * 6. 设置 TCB 字段
 * 7. 退出临界区
 * 
 * @note 该函数在临界区内执行，保证原子性
 * @warning 栈大小应至少能容纳上下文帧（SDCC 8051 为 16 字节）
 */
#if HAL_USE_STATIC_TASK
static hal_task_id_t task_init_slot(hal_u8 i, task_func_t task_func, hal_priority_t priority,
                                    hal_u8 HAL_XDATA * stack, hal_size_t stack_size
#if HAL_USE_MEMORY
                                    , hal_u8 is_static
#endif
                                    ) {
#if HAL_USE_STACK_CANARY
    mem_init_stack_canary(stack, stack_size);
#endif

    if (hal_context_init_stack_slot((hal_task_id_t)i, stack, stack_size, task_func) != HAL_OK) {
        return HAL_TASK_ID_INVALID;
    }

#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
    _REENT_INIT_PTR(&task_table[i].reent);
#endif

    task_table[i].stack_base = stack;
    task_table[i].stack_size = stack_size;
    task_table[i].id = i;
    task_table[i].state = TASK_READY;
    task_table[i].priority = priority;
#if HAL_USE_MUTEX
    task_table[i].base_priority = priority;
    task_table[i].owned_mutexes = (mutex_t HAL_XDATA *)HAL_NULL;
    task_table[i].wait_mtx = (mutex_t HAL_XDATA *)HAL_NULL;
#endif
    task_table[i].delay_ticks = 0;
#if HAL_TIME_SLICE > 0
    task_table[i].time_slice = HAL_TIME_SLICE;
#endif
#if HAL_USE_EVENT
    task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
    task_table[i].wait_eg_flags = 0;
    task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
#endif
#if HAL_USE_WAIT_QUEUE
    task_table[i].wait_obj = (void HAL_XDATA *)HAL_NULL;
    task_table[i].wait_obj_type = WAIT_OBJ_NONE;
#endif
    task_table[i].task_func = task_func;
#if HAL_USE_MEMORY
    task_table[i].is_static_stack = is_static;
#endif
#if HAL_USE_TASK_STATS
    task_table[i].switch_count = 0;
#endif

    if (i >= num_tasks) {
        num_tasks = i + 1;
    }
    return i;
}

#if HAL_USE_MEMORY
hal_task_id_t task_create(task_func_t task_func, hal_priority_t priority, hal_size_t stack_size) {
    hal_u8 i;
    hal_u8 HAL_XDATA * stack;

    if (task_func == (task_func_t)HAL_NULL || stack_size < 16 ||
        priority > HAL_PRIORITY_IDLE) {
        return HAL_TASK_ID_INVALID;
    }

    ENTER_CRITICAL();
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            break;
        }
    }
    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
    if (task_table[i].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
        if (!task_table[i].is_static_stack) {
            mem_free(task_table[i].stack_base);
        }
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].is_static_stack = 0;
    }
    stack = (hal_u8 HAL_XDATA *)mem_alloc(stack_size);
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
    if (task_init_slot(i, task_func, priority, stack, stack_size, 0) == HAL_TASK_ID_INVALID) {
        mem_free(stack);
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
    EXIT_CRITICAL();
    return i;
}
#endif

hal_task_id_t task_create_static(task_func_t task_func, hal_priority_t priority,
                                 hal_u8 HAL_XDATA * stack_buf, hal_size_t stack_size) {
    hal_u8 i;

    if (task_func == (task_func_t)HAL_NULL ||
        stack_buf == (hal_u8 HAL_XDATA *)HAL_NULL ||
        stack_size < 16 || priority > HAL_PRIORITY_IDLE) {
        return HAL_TASK_ID_INVALID;
    }

    ENTER_CRITICAL();
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            break;
        }
    }
    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
#if HAL_USE_MEMORY
    if (task_table[i].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
        if (!task_table[i].is_static_stack) {
            mem_free(task_table[i].stack_base);
        }
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].is_static_stack = 0;
    }
    if (task_init_slot(i, task_func, priority, stack_buf, stack_size, 1) == HAL_TASK_ID_INVALID) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
#else
    if (task_init_slot(i, task_func, priority, stack_buf, stack_size) == HAL_TASK_ID_INVALID) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }
#endif
    EXIT_CRITICAL();
    return i;
}
#else
hal_task_id_t task_create(task_func_t task_func, hal_priority_t priority, hal_size_t stack_size) {
    hal_u8 i;
    hal_u8 HAL_XDATA * stack;

    if (task_func == (task_func_t)HAL_NULL || stack_size < 16 ||
        priority > HAL_PRIORITY_IDLE) {
        return HAL_TASK_ID_INVALID;
    }

    ENTER_CRITICAL();

    /* 查找空闲槽位 */
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            break;
        }
    }

    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;  /* 任务表已满 */
    }

    /* 若复用尚未被调度器回收的已删除槽位，先兜底回收旧栈 */
    if (task_table[i].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
        mem_free(task_table[i].stack_base);
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
    }

    /* 分配栈内存 */
    stack = (hal_u8 HAL_XDATA *)mem_alloc(stack_size);
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;  /* 内存不足 */
    }

#if HAL_USE_STACK_CANARY
    mem_init_stack_canary(stack, stack_size);
#endif

    /* 初始化栈帧（显式传入目标槽位，消除底层隐式扫描耦合） */
    if (hal_context_init_stack_slot((hal_task_id_t)i, stack, stack_size, task_func) != HAL_OK) {
        mem_free(stack);
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }

#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
    _REENT_INIT_PTR(&task_table[i].reent);
#endif

    /* 保存原始分配指针用于后续释放 */
    task_table[i].stack_base = stack;

    /* stack_ptr 由 hal_context_init_stack_slot() 按平台语义设置 */
    task_table[i].stack_size = stack_size;
    task_table[i].id = i;
    task_table[i].state = TASK_READY;
    task_table[i].priority = priority;
#if HAL_USE_MUTEX
    task_table[i].base_priority = priority;
    task_table[i].owned_mutexes = (mutex_t HAL_XDATA *)HAL_NULL;
    task_table[i].wait_mtx = (mutex_t HAL_XDATA *)HAL_NULL;
#endif
    task_table[i].delay_ticks = 0;
#if HAL_TIME_SLICE > 0
    task_table[i].time_slice = HAL_TIME_SLICE;
#endif
#if HAL_USE_EVENT
    task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
    task_table[i].wait_eg_flags = 0;
    task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
#endif
#if HAL_USE_WAIT_QUEUE
    task_table[i].wait_obj = (void HAL_XDATA *)HAL_NULL;
    task_table[i].wait_obj_type = WAIT_OBJ_NONE;
#endif
    task_table[i].task_func = task_func;
#if HAL_USE_TASK_STATS
    task_table[i].switch_count = 0;
#endif

    if (i >= num_tasks) {
        num_tasks = i + 1;
    }

    EXIT_CRITICAL();
    return i;
}
#endif

#if HAL_USE_TASK_CONTROL
/**
 * @brief 挂起任务
 * 
 * 将任务从调度器中移除。如果挂起当前任务，立即触发切换。
 * 
 * @param task_id 要挂起的任务 ID
 * 
 * @par 行为:
 * - 挂起的任务保持其所有状态（优先级、延时等）
 * - 可通过 task_resume() 恢复
 * - 如果挂起当前任务，立即调用 task_yield() 触发上下文切换
 * 
 * @note 在临界区内执行
 */
void task_suspend(hal_task_id_t task_id) {
    hal_u8 need_yield = 0;

    ENTER_CRITICAL();
    if (IS_VALID_TASK_ID(task_id) && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
#if HAL_USE_MUTEX
        mutex_cancel_wait_for_task(task_id);
#endif
        if (task_table[task_id].state == TASK_RUNNING && task_id == current_task) {
            task_table[task_id].state = TASK_SUSPENDED;
            need_yield = 1;
        } else {
            task_table[task_id].state = TASK_SUSPENDED;
        }
    }
    EXIT_CRITICAL();

    if (need_yield) {
        task_yield();  /* 临界区外触发上下文切换 */
    }
}

/**
 * @brief 恢复任务
 * 
 * 将挂起态任务转为就绪态，清除等待状态。
 * 
 * @param task_id 要恢复的任务 ID
 * 
 * @par 恢复内容:
 * - 状态设为 TASK_READY
 * - 清除延时计数
 * - 重置时间片
 * - 清除等待事件
 * 
 * @note 在临界区内执行
 */
void task_resume(hal_task_id_t task_id) {
    ENTER_CRITICAL();
    if (IS_VALID_TASK_ID(task_id) && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        if (task_table[task_id].state == TASK_SUSPENDED) {
#if HAL_USE_MUTEX
            mutex_cancel_wait_for_task(task_id);
#endif
            task_table[task_id].state = TASK_READY;
            task_table[task_id].delay_ticks = 0;
#if HAL_TIME_SLICE > 0
            task_table[task_id].time_slice = HAL_TIME_SLICE;
#endif
#if HAL_USE_EVENT
            task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
            task_table[task_id].wait_eg_flags = 0;
#endif
#if HAL_USE_WAIT_QUEUE
            task_table[task_id].wait_obj = (void HAL_XDATA *)HAL_NULL;
            task_table[task_id].wait_obj_type = WAIT_OBJ_NONE;
#endif
        }
    }
    EXIT_CRITICAL();
}

/**
 * @brief 删除任务
 * 
 * 释放栈内存，清空 TCB，槽位可被复用。
 * 如果删除当前任务，立即触发切换。
 * 
 * @param task_id 要删除的任务 ID
 * 
 * @par 删除流程:
 * 1. 释放栈内存（mem_free）
 * 2. 状态设为 TASK_DELETED
 * 3. 清空 task_func、栈指针、延时等字段
 * 4. 如果是当前任务，触发上下文切换
 * 
 * @warning 删除当前任务会立即触发上下文切换
 * @warning 删除任务后其栈内存将被释放，确保没有其他引用
 */
void task_delete(hal_task_id_t task_id) {
    hal_u8 need_yield = 0;

    ENTER_CRITICAL();
    if (IS_VALID_TASK_ID(task_id) && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        /* 正在运行的当前任务不能在切换前释放自身栈，切换后由调度器回收 */
#if HAL_USE_MUTEX
        mutex_release_all_for_task(task_id);
#endif
        if (task_id == current_task && rtos_running) {
            need_yield = 1;
#if HAL_USE_MEMORY
            if (task_table[task_id].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
                deferred_stack_reap = 1;
            }
#endif
        } else if (task_table[task_id].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
#if HAL_USE_MEMORY
#if HAL_USE_STATIC_TASK
            if (!task_table[task_id].is_static_stack) {
                mem_free(task_table[task_id].stack_base);
            }
            task_table[task_id].is_static_stack = 0;
#else
            mem_free(task_table[task_id].stack_base);
#endif
#endif /* HAL_USE_MEMORY */
            task_table[task_id].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
        }

        task_table[task_id].state = TASK_DELETED;
        task_table[task_id].task_func = (task_func_t)HAL_NULL;
        task_table[task_id].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[task_id].stack_size = 0;
        task_table[task_id].delay_ticks = 0;
#if HAL_USE_EVENT
        task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
#endif
#if HAL_USE_WAIT_QUEUE
        task_table[task_id].wait_obj = (void HAL_XDATA *)HAL_NULL;
        task_table[task_id].wait_obj_type = WAIT_OBJ_NONE;
#endif
    }
    EXIT_CRITICAL();

    if (need_yield) {
        task_yield();
    }
}
#endif /* HAL_USE_TASK_CONTROL */

/**
 * @brief 延时当前任务
 * 
 * 设置延时 ticks，将任务置为等待态。
 * 
 * @param ticks 延时时长（系统 tick 数）
 * 
 * @par 行为:
 * - ticks 为 0 时直接返回，不触发切换
 * - 任务状态设为 TASK_WAITING
 * - 调用 task_yield() 触发调度
 * - 系统 tick 中断会递减 delay_ticks，到期后自动转为就绪态
 * 
 * @note ticks 为 0 时直接返回，不触发切换
 */
void task_delay(hal_tick_t ticks) {
    if (ticks == 0) return;

    ENTER_CRITICAL();
    task_table[current_task].delay_ticks = ticks;
    task_table[current_task].state = TASK_WAITING;
    EXIT_CRITICAL();

    task_yield();
}

/**
 * @brief 主动让出 CPU
 * 
 * 保存当前上下文并触发调度器选择下一个任务。
 * 
 * @par 调用场景:
 * - 任务完成阶段性工作，希望其他任务运行
 * - 等待某个条件满足前主动放弃 CPU
 * - 挂起/删除当前任务时
 * 
 * @note 调用后会立即切换到其他任务，当前任务保持就绪态（除非被挂起/删除）
 */
void task_yield(void) {
    /* 8051 cooperative switching clears/restores EA only around the switch;
     * yielding inside a critical section would prematurely re-enable IRQs. */
    HAL_ASSERT(hal_critical_depth == 0);

    /* Voluntarily give up the CPU: keep the current task runnable so the
     * scheduler can rotate to another READY task of equal priority even when
     * time slicing is disabled or the current slice has not expired. */
    ENTER_CRITICAL();
    if (IS_VALID_TASK_ID(current_task) &&
        task_table[current_task].state == TASK_RUNNING) {
        task_table[current_task].state = TASK_READY;
    }
    EXIT_CRITICAL();

#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    hal_context_switch();   /* 8051: 保存/切换/恢复一体化（汇编入口） */
#else
    hal_context_save();     /* 保存当前任务上下文 */
    hal_context_switch();   /* 切换到下一个任务 */
#endif
}

#if HAL_USE_TASK_CONTROL
/**
 * @brief 设置任务优先级
 * 
 * 动态修改任务优先级。
 * 
 * @param task_id   目标任务 ID
 * @param priority  新优先级值
 * @return 任务原来的优先级
 * 
 * @note 优先级变化会影响调度器的决策
 * @warning 不应在临界区外修改其他任务的优先级
 */
hal_priority_t task_set_priority(hal_task_id_t task_id, hal_priority_t priority) {
    hal_priority_t old_priority;
    ENTER_CRITICAL();
    if (!IS_VALID_TASK_ID(task_id) || task_table[task_id].task_func == (task_func_t)HAL_NULL) {
        EXIT_CRITICAL();
        return HAL_PRIORITY_IDLE;
    }
    old_priority = task_table[task_id].priority;
    if (priority > HAL_PRIORITY_IDLE) {
        EXIT_CRITICAL();
        return old_priority;
    }
#if HAL_USE_MUTEX
    task_table[task_id].base_priority = priority;
    mutex_recalc_priority_for_task(task_id);
    mutex_on_waiter_priority_changed(task_id);
#else
    task_table[task_id].priority = priority;
#endif
    EXIT_CRITICAL();
#if defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION)
    if (rtos_running) {
        hal_context_switch();
    }
#endif
    return old_priority;
}
#endif /* HAL_USE_TASK_CONTROL */

#if HAL_USE_MEMORY && HAL_USE_TASK_CONTROL
static void kernel_reclaim_deferred_stacks(void) {
    hal_u8 i;
    hal_u8 pending = 0;

    if (!deferred_stack_reap) {
        return;
    }

    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state != TASK_DELETED ||
            task_table[i].stack_base == (hal_u8 HAL_XDATA *)HAL_NULL) {
            continue;
        }
        if ((hal_task_id_t)i == current_task) {
            pending = 1;
            continue;
        }
#if HAL_USE_STATIC_TASK
        if (!task_table[i].is_static_stack) {
            mem_free(task_table[i].stack_base);
        }
        task_table[i].is_static_stack = 0;
#else
        mem_free(task_table[i].stack_base);
#endif
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
    }
    deferred_stack_reap = pending;
}
#endif

/**
 * @brief 调度器核心函数
 * 
 * 基于优先级和时间片轮转选择下一个任务。
 * 通常由系统 tick 中断调用。
 * 
 * @par 调度流程:
 * 1. 递减当前任务时间片
 * 2. 遍历任务表查找最高优先级就绪任务
 * 3. 如果时间片耗尽，在同优先级任务间轮转
 * 4. 执行上下文切换
 * 
 * @par 调度策略:
 * - 优先级高的任务优先执行（数值越小优先级越高）
 * - 同优先级任务按时间片轮转
 * - 时间片由 HAL_TIME_SLICE 配置（0 表示禁用轮转）
 * 
 * @warning 该函数在中断上下文中调用，不应被应用代码直接调用
 */
void scheduler(void) {
    hal_task_id_t next_task = HAL_TASK_ID_INVALID;
    hal_u8 i;
    hal_u8 current_runnable;
#if HAL_TIME_SLICE > 0
    hal_u8 can_rr;
#endif
    hal_priority_t best_priority;

    if (num_tasks == 0) {
        return;
    }

    current_runnable = (task_table[current_task].state == TASK_RUNNING) ? 1 : 0;

#if HAL_TIME_SLICE > 0
    /* 递减当前任务时间片 */
    if (current_runnable) {
        if (task_table[current_task].time_slice > 0) {
            task_table[current_task].time_slice--;
        }
    }

    can_rr = (current_runnable && task_table[current_task].time_slice == 0) ? 1 : 0;
#endif
    best_priority = current_runnable ? task_table[current_task].priority : 0xFF;

    /* 全表扫描查找最高优先级就绪任务（同优先级按轮转顺序） */
    for (i = 0; i < num_tasks; i++) {
        hal_task_id_t candidate = (hal_task_id_t)((current_task + 1 + i) % num_tasks);
        if (task_table[candidate].state != TASK_READY) {
            continue;
        }

        if (next_task == HAL_TASK_ID_INVALID) {
            if (!current_runnable ||
                task_table[candidate].priority < best_priority
#if HAL_TIME_SLICE > 0
                || (can_rr && task_table[candidate].priority == best_priority)
#endif
            ) {
                best_priority = task_table[candidate].priority;
                next_task = candidate;
            }
        } else if (task_table[candidate].priority < best_priority) {
            best_priority = task_table[candidate].priority;
            next_task = candidate;
        }
    }

    /* 切换到新任务（若当前任务已非运行态，即使选回自身也需置为 RUNNING） */
    if (next_task != HAL_TASK_ID_INVALID &&
        (next_task != current_task || !current_runnable)) {
        if (task_table[current_task].state == TASK_RUNNING) {
            task_table[current_task].state = TASK_READY;
        }
        task_table[next_task].state = TASK_RUNNING;
#if HAL_TIME_SLICE > 0
        task_table[next_task].time_slice = HAL_TIME_SLICE;  /* 重置时间片 */
#endif
        current_task = next_task;
#if HAL_USE_TASK_STATS
        task_table[next_task].switch_count++;
        kernel_total_switches++;
#endif
    }

#if HAL_USE_MEMORY && HAL_USE_TASK_CONTROL
    kernel_reclaim_deferred_stacks();
#endif
}

#if HAL_USE_ASSERT
#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak))
#endif
void hal_assert_failed(const char * file, hal_u16 line) {
    (void)file;
    (void)line;
    ENTER_CRITICAL();
    while (1) {
        /* Override hal_assert_failed() in application to log/reset */
    }
}
#endif

#if HAL_USE_TASK_STATS
hal_u32 task_get_switch_count(hal_task_id_t task_id) {
    hal_u32 count;
    if (!IS_VALID_TASK_ID(task_id)) {
        return 0;
    }
    ENTER_CRITICAL();
    count = task_table[task_id].switch_count;
    EXIT_CRITICAL();
    return count;
}

hal_u32 kernel_get_total_switches(void) {
    hal_u32 count;
    ENTER_CRITICAL();
    count = kernel_total_switches;
    EXIT_CRITICAL();
    return count;
}
#endif

/**
 * @brief 启动 RTOS
 * 
 * 初始化硬件定时器，使能中断，加载第一个任务上下文并开始执行。
 * 调用后控制权交给 RTOS，main() 不再返回。
 * 
 * @par 启动流程:
 * 1. 初始化系统 tick 定时器
 * 2. 使能全局中断
 * 3. 设置第一个就绪任务为运行态
 * 4. 加载栈指针并恢复上下文
 * 5. 开始执行第一个任务
 * 
 * @note 在主机测试模式 (HOST_TEST) 下，此函数仅设置 rtos_running 标志
 * @warning 调用此函数后控制权交给 RTOS，不应返回
 */
#ifndef HOST_TEST
void start_rtos(void) {
    if (num_tasks == 0) return;

    /* Create software timer daemon BEFORE enabling the tick timer or setting
     * rtos_running so an early tick IRQ cannot preempt before sw_timer_daemon_id
     * is published (which would leave it invalid and strand a frame on MSP). */
#if HAL_USE_SOFTWARE_TIMER && HAL_USE_TIMER_DAEMON
    (void)sw_timer_start_daemon();
#endif

    /* 初始化系统 tick 定时器（使能抢占式中断） */
#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    /* 8051: 保持 EA=0（不修改 hal_critical_depth），直至 hal_start_first_task() 执行 setb ea */
    EA = 0;
#if defined(__SDCC) || defined(SDCC)
    extern void hal_sdcc_capture_stack_base(void);
    hal_sdcc_capture_stack_base();
#elif defined(__KEIL__) || defined(__C51__)
    extern void hal_keil_capture_stack_base(void);
    hal_keil_capture_stack_base();
#else
    extern void hal_iar_capture_stack_base(void);
    hal_iar_capture_stack_base();
#endif
    extern void hal_start_first_task(void);
    timer0_init();
#else
    /* STM32: 保持 PRIMASK=1（不修改 hal_critical_depth），直至 hal_stm32_start_first_task() 开中断 */
    __asm volatile("cpsid i" : : : "memory");
    hal_timer_init();
#endif

    rtos_running = 1;

    /* 复用 scheduler() 选择优先级最高的就绪任务作为首个运行任务 */
    scheduler();

#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    /* 8051: 将首任务栈帧载入 IDATA，弹出寄存器并跳转 */
    hal_start_first_task();
#else
    /* STM32: 保持 MSP 有效并触发 PendSV 启动首个任务 */
    extern void hal_stm32_start_first_task(void);
    hal_stm32_start_first_task();
#endif

    /* 正常情况不会到达这里 */
    while (rtos_running) {
        if (HAL_USE_IDLE_SLEEP) {
            ENTER_IDLE();
        }
    }
}
#else
void start_rtos(void) {
    /* 主机测试模式：调度器由手动驱动 */
    rtos_running = 1;
}
#endif

#if HAL_USE_TASK_CONTROL
/**
 * @brief 获取任务状态
 * 
 * @param task_id 任务 ID
 * @return 任务状态（见 @ref task_states）
 * 
 * @note 该函数在临界区内读取状态，保证一致性
 */
hal_u8 get_task_state(hal_task_id_t task_id) {
    hal_u8 state;
    ENTER_CRITICAL();
    if (!IS_VALID_TASK_ID(task_id)) {
        EXIT_CRITICAL();
        return TASK_DELETED;
    }
    state = task_table[task_id].state;
    EXIT_CRITICAL();
    return state;
}

/**
 * @brief 获取任务总数
 * 
 * @return 已创建的任务数量（包括已删除但未复用的槽位）
 */
hal_u8 get_num_tasks(void) {
    hal_u8 count;
    ENTER_CRITICAL();
    count = num_tasks;
    EXIT_CRITICAL();
    return count;
}
#endif /* HAL_USE_TASK_CONTROL */

#if HAL_USE_WAIT_QUEUE
void kernel_wait_on(void HAL_XDATA * obj, hal_u8 type, hal_tick_t timeout_ticks) {
    task_table[current_task].wait_obj = obj;
    task_table[current_task].wait_obj_type = type;
    task_table[current_task].delay_ticks = timeout_ticks;
    task_table[current_task].state = TASK_WAITING;
}

void kernel_wait_clear(hal_task_id_t task_id) {
    if (IS_VALID_TASK_ID(task_id)) {
        task_table[task_id].wait_obj = (void HAL_XDATA *)HAL_NULL;
        task_table[task_id].wait_obj_type = WAIT_OBJ_NONE;
    }
}

hal_u8 kernel_wake_one(void HAL_XDATA * obj, hal_u8 type) {
    hal_u8 i;
    hal_task_id_t best = HAL_TASK_ID_INVALID;
    hal_priority_t best_prio = 0xFF;

    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING &&
            task_table[i].wait_obj == obj &&
            task_table[i].wait_obj_type == type) {
            if (best == HAL_TASK_ID_INVALID || task_table[i].priority < best_prio) {
                best = (hal_task_id_t)i;
                best_prio = task_table[i].priority;
            }
        }
    }

    if (best != HAL_TASK_ID_INVALID) {
        /* 保留 delay_ticks 以便唤醒后资源被高优先级任务抢占时按剩余超时重试 */
        task_table[best].wait_obj = (void HAL_XDATA *)HAL_NULL;
        task_table[best].wait_obj_type = WAIT_OBJ_NONE;
        task_table[best].state = TASK_READY;
        return 1;
    }
    return 0;
}
#endif
