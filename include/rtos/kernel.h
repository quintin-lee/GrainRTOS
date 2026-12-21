/**
 * @file kernel.h
 * @brief RTOS 内核调度器头文件
 * 
 * 提供任务管理的核心功能，包括：
 * - 任务创建、删除、挂起、恢复
 * - 基于优先级的抢占式调度
 * - 时间片轮转调度（同级任务）
 * - 任务延时与主动让出
 * - 临界区保护
 * 
 * @architecture 支持 8051 (SDCC/IAR) 和 STM32 (Cortex-M)
 * @note 本文件为公共接口，内部实现见 kernel.c
 */

#ifndef KERNEL_H
#define KERNEL_H

#include "hal/hal.h"

#if !HAL_USE_MEMORY && !HAL_USE_STATIC_TASK
#error "HAL_USE_STATIC_TASK must be 1 when HAL_USE_MEMORY is 0"
#endif

#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
#include <reent.h>
#endif

/**
 * @defgroup task_states 任务状态
 * @brief 定义任务在其生命周期中可能处于的状态
 * @{
 */
#define TASK_READY     0  ///< 就绪态：任务已准备好运行，等待调度器分配 CPU
#define TASK_RUNNING   1  ///< 运行态：任务正在 CPU 上执行
#define TASK_WAITING   2  ///< 等待态：任务正在等待某个事件（延时、信号量、队列等）
#define TASK_SUSPENDED 3  ///< 挂起态：任务被显式挂起，不会被调度器选中
#define TASK_DELETED   4  ///< 已删除态：任务已被删除，其槽位可被复用
/** @} */

/**
 * @defgroup event_wait_modes 事件等待模式
 * @brief 定义任务等待多个事件标志时的行为
 * @{
 */
/** @brief 事件等待模式：任意或全部标志 */
#define EVENT_WAIT_ANY 0  ///< 任意事件：任一等待的标志置位即唤醒任务
#define EVENT_WAIT_ALL 1  ///< 所有事件：所有等待的标志均置位才唤醒任务
/** @} */

#if HAL_USE_WAIT_QUEUE
/** @defgroup wait_obj_types IPC 等待对象类型 @{ */
#define WAIT_OBJ_NONE     0
#define WAIT_OBJ_SEM      1
#define WAIT_OBJ_QUEUE_TX 2
#define WAIT_OBJ_QUEUE_RX 3
#define WAIT_OBJ_MUTEX    4
#define WAIT_OBJ_TIMER    5
/** @} */
#endif

/** @brief 系统最大任务数，由 HAL 层配置决定 */
#define MAX_TASKS HAL_MAX_TASKS

/**
 * @defgroup critical_section 临界区宏
 * @brief 提供原子操作保护，防止中断打断关键代码段
 * @{
 */
#define ENTER_CRITICAL()  hal_enter_critical()  ///< 进入临界区（关闭中断）
#define EXIT_CRITICAL()   hal_exit_critical()   ///< 退出临界区（恢复中断）
/** @} */

/**
 * @defgroup power_management 电源管理宏
 * @brief 低功耗和看门狗操作接口
 * @{
 */
#define ENTER_IDLE()      hal_enter_idle()      ///< 进入空闲/低功耗模式
#define INIT_WDT()        hal_wdt_init()        ///< 初始化看门狗
#define FEED_WDT()        hal_wdt_feed()        ///< 喂看门狗，防止系统复位
/** @} */

/**
 * @struct event_group_t
 * @brief 事件标志组
 * 
 * 用于任务间的事件同步。每个位代表一个独立的事件标志，
 * 任务可等待任意标志 (EVENT_WAIT_ANY) 或所有标志 (EVENT_WAIT_ALL)。
 * 
 * @note 当前实现支持最多 8 个事件标志 (hal_u8)
 */
typedef struct {
    hal_u8 flags;  ///< 事件标志位，每位代表一个独立事件
} event_group_t;

/**
 * @struct semaphore_t
 * @brief 计数信号量
 * 
 * 用于资源计数和任务同步。count 表示当前可用资源数，
 * max_count 限制信号量的最大值，防止溢出。
 * 
 * @par 使用场景:
 * - 资源池管理（如缓冲区槽位）
 * - 生产者-消费者同步
 */
typedef struct {
    hal_u8 count;       ///< 当前可用资源计数
    hal_u8 max_count;   ///< 信号量最大计数值
} semaphore_t;

/** @brief 任务函数指针类型，指向无参数无返回值的任务入口函数 */
typedef hal_func_ptr_t task_func_t;

#if HAL_USE_MUTEX
typedef struct mutex_s mutex_t;
#endif

/**
 * @struct tcb_t
 * @brief 任务控制块 (Task Control Block)
 * 
 * 存储单个任务的所有运行时信息，是调度器管理任务的核心数据结构。
 * 每个任务在 task_table 中占用一个 TCB 条目。
 * 
 * @par 内存布局:
 * - stack_base 指向动态分配的栈内存起始地址
 * - stack_ptr 为平台栈状态指针：STM32 指向当前保存的 PSP；8051/Host
 *   指向 XDATA 初始快照帧基址（8051 运行时快照长度由端口单独维护）
 * - 栈增长方向由具体架构决定（8051 通常向下增长）
 */
typedef struct {
    hal_task_id_t id;                ///< 任务唯一标识符（task_table 中的索引）
    hal_u8 state;                    ///< 当前任务状态（见 @ref task_states）
    hal_priority_t priority;         ///< 任务有效优先级（含优先级继承，数值越小优先级越高）
#if HAL_USE_MUTEX
    hal_priority_t base_priority;    ///< 任务基础优先级（不受优先级继承影响）
    mutex_t HAL_XDATA * owned_mutexes; ///< 当前任务持有的互斥锁链表头
    mutex_t HAL_XDATA * wait_mtx;    ///< 当前正在等待的互斥锁（用于链式优先级继承）
#endif
    hal_tick_t delay_ticks;          ///< 剩余延时 ticks，为 0 时任务从等待态转为就绪态
#if HAL_TIME_SLICE > 0
    hal_tick_t time_slice;           ///< 时间片轮转剩余 ticks，用于同级任务公平调度
#endif
#if HAL_USE_EVENT
    event_group_t HAL_XDATA * wait_eg;      ///< 等待的事件标志组指针（NULL 表示未等待事件）
    hal_u8 wait_eg_flags;            ///< 期望等待的事件标志掩码
    hal_u8 wait_eg_mode;             ///< 等待模式：EVENT_WAIT_ANY 或 EVENT_WAIT_ALL
#endif
#if HAL_USE_WAIT_QUEUE
    void HAL_XDATA * wait_obj;       ///< 等待中的 IPC 对象指针（NULL 表示未等待）
    hal_u8 wait_obj_type;            ///< 等待对象类型（见 @ref wait_obj_types）
#endif
    hal_u8 HAL_XDATA * stack_ptr;    ///< 平台栈状态指针（STM32: 当前 PSP；8051/Host: 初始快照帧基址）
    hal_u8 HAL_XDATA * stack_base;   ///< 栈内存基地址（用于释放内存）
    hal_size_t stack_size;           ///< 栈内存大小（字节）
    task_func_t task_func;           ///< 任务入口函数指针
#if HAL_USE_STATIC_TASK && HAL_USE_MEMORY
    hal_u8 is_static_stack;          ///< 1=静态栈（删除/复用时不调用 mem_free）
#endif
#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
    struct _reent reent;             ///< 任务专属 newlib 重入状态（_impure_ptr）
#endif
#if HAL_USE_TASK_STATS
    hal_u32 switch_count;            ///< 该任务被调度切入执行的累计次数
#endif
} tcb_t;

#if HAL_USE_ASSERT
/** @brief 断言失败钩子（GCC/Clang 下为弱符号，可由应用覆盖） */
void hal_assert_failed(const char * file, hal_u16 line);
#define HAL_ASSERT(expr) \
    do { if (!(expr)) { hal_assert_failed(__FILE__, (hal_u16)(__LINE__)); } } while (0)
#else
#define HAL_ASSERT(expr) ((void)0)
#endif

/**
 * @defgroup kernel_functions 内核函数
 * @brief RTOS 内核提供的公共 API
 * @{
 */

/**
 * @brief 初始化内核
 * 
 * 清空任务表，将所有 TCB 条目重置为默认状态。
 * 必须在创建任何任务之前调用，且仅调用一次。
 * 
 * @par 调用时机:
 * - main() 函数开头，硬件初始化之后
 * 
 * @warning 调用后会清除所有已有任务状态
 */
void kernel_init(void);

/**
 * @brief 创建新任务
 * 
 * 在任务表中找到一个空闲槽位，分配栈空间，初始化 TCB，
 * 并将任务置于就绪态。新任务将在下一次调度时获得 CPU。
 * 
 * @param task_func   任务入口函数指针
 * @param priority    任务优先级（[HAL_PRIORITY_HIGHEST, HAL_PRIORITY_IDLE]，数值越小优先级越高）
 * @param stack_size  任务栈大小（字节）
 * @return 成功返回任务 ID，失败返回 HAL_TASK_ID_INVALID
 * 
 * @par 失败原因:
 * - 任务函数为空、优先级超出 [HAL_PRIORITY_HIGHEST, HAL_PRIORITY_IDLE]
 * - 栈大小不足或平台上下文初始化失败
 * - 任务表已满（达到 MAX_TASKS）
 * - 内存分配失败（栈空间不足）
 * 
 * @note 该函数在临界区内执行，保证原子性
 */
#if HAL_USE_MEMORY
hal_task_id_t task_create(task_func_t task_func, hal_priority_t priority, hal_size_t stack_size);
#endif

#if HAL_USE_STATIC_TASK
/**
 * @brief 使用静态栈缓冲区创建任务（零动态内存分配，避免堆碎片）
 *
 * @param task_func   任务入口函数指针
 * @param priority    任务优先级（[HAL_PRIORITY_HIGHEST, HAL_PRIORITY_IDLE]，数值越小优先级越高）
 * @param stack_buf   调用方提供的静态栈缓冲区
 * @param stack_size  栈缓冲区大小（字节，>= 平台最小栈帧大小）
 * @return 成功返回任务 ID，失败返回 HAL_TASK_ID_INVALID
 */
hal_task_id_t task_create_static(task_func_t task_func, hal_priority_t priority,
                                 hal_u8 HAL_XDATA * stack_buf, hal_size_t stack_size);
#endif

#if HAL_USE_TASK_CONTROL
/**
 * @brief 挂起指定任务
 * 
 * 将任务从调度器中移除，使其不再被调度执行。
 * 挂起的任务保持其优先级、延时等状态，可通过 task_resume() 恢复。
 * 若任务正在等待互斥锁，挂起时会注销等待登记并重算相关优先级继承。
 * 
 * @param task_id 要挂起的任务 ID
 * 
 * @note 如果挂起当前任务，将立即触发上下文切换
 */
void task_suspend(hal_task_id_t task_id);

/**
 * @brief 恢复指定任务
 * 
 * 将挂起态的任务重新置为就绪态，使其参与调度。
 * 同时清除任务的延时计数、等待事件及互斥锁等待登记，并重算相关优先级继承。
 * 
 * @param task_id 要恢复的任务 ID
 */
void task_resume(hal_task_id_t task_id);

/**
 * @brief 删除指定任务
 * 
 * 永久移除任务，释放其栈内存，并将 TCB 槽位标记为可复用。
 * 删除后的任务 ID 可被新创建的任务复用。
 * 
 * @param task_id 要删除的任务 ID
 * 
 * @warning 删除当前任务会立即触发上下文切换；动态栈在切换后的下一次
 *          调度器执行时回收（复用槽位前也会兜底回收）
 * @warning 删除任务后其栈内存将被释放，确保没有其他引用
 * @warning 系统不创建独立 idle 任务。若删除最后一个可运行任务，或所有任务
 *          永久阻塞且无人唤醒，应用逻辑将无法继续执行（8051 端口只能停留在
 *          HAL 空闲等待；STM32 端口虽提供静态 idle 栈兜底，但不会恢复应用任务）。
 *          应用必须至少保留一个可运行任务。
 */
void task_delete(hal_task_id_t task_id);
#endif /* HAL_USE_TASK_CONTROL */

/**
 * @brief 延时当前任务
 * 
 * 将当前任务置为等待态，经过指定 ticks 后自动转为就绪态。
 * 这是释放 CPU 给其他任务的主要方式。
 * 
 * @param ticks 延时时长（系统 tick 数）
 * 
 * @par 示例:
 * @code
 * task_delay(100);  // 延时 100 ticks
 * @endcode
 * 
 * @note ticks 为 0 时直接返回，不触发切换
 */
void task_delay(hal_tick_t ticks);

/**
 * @brief 主动让出 CPU
 * 
 * 保存当前上下文并立即触发调度器选择下一个任务执行。
 * 用于任务希望主动放弃剩余时间片的场景。
 * 
 * @note 调用后当前任务转入就绪态并立即请求调度；可切换到同优先级的其他就绪任务，
 *       不受 HAL_TIME_SLICE 是否启用或当前时间片是否到期限制
 */
void task_yield(void);

#if HAL_USE_TASK_CONTROL
/**
 * @brief 设置任务优先级
 * 
 * 动态修改任务的优先级。优先级变化会影响调度器的决策。
 * 
 * @param task_id   目标任务 ID
 * @param priority  新优先级值（[HAL_PRIORITY_HIGHEST, HAL_PRIORITY_IDLE]）
 * @return 任务原来的优先级；无效任务返回 HAL_PRIORITY_IDLE，无效优先级不修改任务
 */
hal_priority_t task_set_priority(hal_task_id_t task_id, hal_priority_t priority);
#endif

/**
 * @brief 调度器核心函数
 * 
 * 基于优先级和时间片轮转算法选择下一个要执行的任务。
 * 通常由系统 tick 中断调用，实现抢占式调度。
 * 
 * @par 调度策略:
 * 1. 递减当前任务的时间片
 * 2. 查找最高优先级的就绪任务
 * 3. 如果时间片耗尽，在同优先级任务间轮转
 * 4. 执行上下文切换
 * 
 * @warning 该函数在中断上下文中调用，不应被应用代码直接调用
 */
void scheduler(void);

/**
 * @brief 启动 RTOS
 * 
 * 初始化系统定时器，使能全局中断，加载第一个任务的上下文并开始执行。
 * 调用此函数后，控制权交给 RTOS 调度器，main() 函数不再返回。
 * 
 * @par 启动流程:
 * 1. 初始化硬件定时器（产生系统 tick）
 * 2. 使能全局中断
 * 3. 找到第一个就绪任务
 * 4. 恢复其上下文，开始执行
 * 
 * @note 在主机测试模式 (HOST_TEST) 下，此函数仅设置 rtos_running 标志
 * @warning 调用前必须至少创建一个就绪任务；系统没有独立 idle 任务可兜底。
 *          若任务表为空或无任何就绪任务，调度器无法进入有效的应用任务。
 */
void start_rtos(void);

/** @} */

/**
 * @defgroup utility_functions 工具函数
 * @brief 查询系统状态的辅助函数
 * @{
 */

#if HAL_USE_TASK_CONTROL
/**
 * @brief 获取任务当前状态
 * 
 * @param task_id 任务 ID
 * @return 任务状态（见 @ref task_states）
 * @note 该函数在临界区内读取状态，保证一致性
 */
hal_u8 get_task_state(hal_task_id_t task_id);

/**
 * @brief 获取系统中任务总数
 * 
 * @return 已创建的任务数量（包括已删除但未复用的槽位）
 */
hal_u8 get_num_tasks(void);
#endif

#if HAL_USE_MUTEX
/** @brief 释放指定任务持有的全部互斥锁（供 task_delete() 内部调用） */
void mutex_release_all_for_task(hal_task_id_t task_id);

/** @brief 根据基础优先级与持有锁列表重新计算有效优先级 */
void mutex_recalc_priority_for_task(hal_task_id_t task_id);

/** @brief 取消指定任务的互斥锁等待登记并重算相关 PI（供内核生命周期管理调用） */
void mutex_cancel_wait_for_task(hal_task_id_t task_id);

#if HAL_USE_MUTEX
/** @brief 等待者优先级变化后同步更新其等待锁的继承优先级 */
void mutex_on_waiter_priority_changed(hal_task_id_t task_id);
#endif
#endif

#if HAL_USE_WAIT_QUEUE
/** @brief 在临界区内登记当前任务等待指定 IPC 对象 */
void kernel_wait_on(void HAL_XDATA * obj, hal_u8 type, hal_tick_t timeout_ticks);

/** @brief 在临界区内清除当前任务的 IPC 等待登记 */
void kernel_wait_clear(hal_task_id_t task_id);

/** @brief 在临界区内唤醒等待指定 IPC 对象的最高优先级任务，返回 1 表示已唤醒 */
hal_u8 kernel_wake_one(void HAL_XDATA * obj, hal_u8 type);
#endif

/** @} */

/**
 * @defgroup internal_variables 内部变量
 * @brief 供 RTOS 内部模块使用的全局变量
 * @warning 应用代码不应直接访问这些变量
 * @{
 */

extern tcb_t HAL_XDATA task_table[MAX_TASKS];   ///< 全局任务表，存储所有任务的 TCB
extern hal_task_id_t current_task;              ///< 当前正在运行的任务 ID
extern hal_u8 num_tasks;                        ///< 系统中任务总数
extern hal_u8 rtos_running;                     ///< RTOS 运行标志（0=未启动, 1=运行中）

/** @} */

/**
 * @defgroup context_switch 上下文切换函数
 * @brief 底层架构相关的上下文保存/恢复函数
 * @{
 */

/** @brief 保存当前任务的 CPU 寄存器状态到其栈中 */
void context_save(void);

/** @brief 从指定任务的栈中恢复 CPU 寄存器状态 */
void context_restore(void);

/** @brief 执行完整的上下文切换（保存当前 + 恢复下一个） */
void context_switch(void);

#if HAL_USE_TASK_STATS
/** @brief 获取指定任务被调度切入执行的累计次数 */
hal_u32 task_get_switch_count(hal_task_id_t task_id);

/** @brief 获取内核累计上下文切换总次数 */
hal_u32 kernel_get_total_switches(void);
#endif

/**
 * @brief 初始化任务栈
 * 
 * 在栈顶构建初始上下文帧，设置任务入口函数地址和初始寄存器值。
 * 新任务首次被调度时，context_restore() 会从这个帧中恢复并开始执行。
 * 
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 * @param task_func  任务入口函数
 */
void context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, task_func_t task_func);

/** @} */

#endif /* KERNEL_H */
