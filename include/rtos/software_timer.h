/**
 * @file software_timer.h
 * @brief RTOS 软件定时器模块
 * 
 * 提供基于系统 tick 的软件定时器功能。
 * 支持单次触发和周期触发两种模式。
 * 
 * @par 工作原理:
 * 定时器在系统 tick 中断中被轮询检查，当剩余时间减到 0 时触发。
 * - HAL_USE_TIMER_DAEMON=0：回调直接在 tick ISR 中执行，应尽量简短，
 *   禁止调用可能阻塞或依赖中断的 API。
 * - HAL_USE_TIMER_DAEMON=1：回调由守护任务在任务上下文延迟分发，
 *   不在 tick ISR 中执行。
 * 
 * @par 使用场景:
 * - 周期性任务（如传感器采样、LED 闪烁）
 * - 超时检测
 * - 延时执行
 * 
 * @warning 默认（非 daemon）模式下回调运行在中断上下文，不应调用阻塞 API；
 *          启用 HAL_USE_TIMER_DAEMON 后回调在 daemon 任务上下文运行，但
 *          仍应与共享数据做好临界区保护。
 */

#ifndef SOFTWARE_TIMER_H
#define SOFTWARE_TIMER_H

#include "hal/hal.h"

/** @brief 系统支持的最大软件定时器数量 */
#define SOFTWARE_TIMER_MAX  4

#if HAL_USE_TIMER_DAEMON
/** @brief 软件定时器守护任务优先级（默认 HIGH） */
#ifndef HAL_TIMER_DAEMON_PRIORITY
#define HAL_TIMER_DAEMON_PRIORITY  HAL_PRIORITY_HIGH
#endif

/** @brief 软件定时器守护任务栈大小（字节）
 *  @note 8051 端口需容纳 16B 上下文帧及 daemon 调用帧，默认 96B；
 *        非 8051 平台默认 256B。 */
#ifndef HAL_TIMER_DAEMON_STACK_SIZE
#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
#define HAL_TIMER_DAEMON_STACK_SIZE  96
#else
#define HAL_TIMER_DAEMON_STACK_SIZE  256
#endif
#endif

/** @brief 守护任务单批最大分发轮数
 *  每轮每槽最多分发 1 个 pending；达到上限仍有积压时守护任务会延时
 *  1 tick 让出 CPU，避免高频定时器持续积压时饿死低优先级任务。 */
#ifndef HAL_TIMER_DAEMON_BATCH_ROUNDS
#define HAL_TIMER_DAEMON_BATCH_ROUNDS  8
#endif
#if (HAL_TIMER_DAEMON_BATCH_ROUNDS < 1) || (HAL_TIMER_DAEMON_BATCH_ROUNDS > 63)
#error "HAL_TIMER_DAEMON_BATCH_ROUNDS must be in range 1..63"
#endif
#endif

/** @brief 定时器回调函数类型，无参数无返回值 */
typedef void (*timer_callback_t)(void);

/**
 * @defgroup timer_states 定时器状态
 * @{
 */
#define TIMER_STATE_UNUSED   0  ///< 未使用：定时器槽位空闲
#define TIMER_STATE_RUNNING  1  ///< 运行中：定时器正在倒计时
#define TIMER_STATE_EXPIRED  2  ///< 已到期：单次定时器已触发（等待删除或重启）
/** @} */

/**
 * @defgroup timer_modes 定时器模式
 * @{
 */
#define TIMER_MODE_ONE_SHOT    0  ///< 单次模式：触发后停止
#define TIMER_MODE_PERIODIC    1  ///< 周期模式：触发后自动重装并继续
/** @} */

/**
 * @struct software_timer_t
 * @brief 软件定时器控制结构
 */
typedef struct {
    hal_u8 state;                  ///< 定时器状态（见 @ref timer_states）
    hal_u8 mode;                   ///< 定时器模式（见 @ref timer_modes）
    hal_tick_t interval;           ///< 定时器间隔（tick 数）
    hal_tick_t remaining;          ///< 剩余 tick 数
#if HAL_USE_TIMER_DAEMON
    hal_u8 pending_count;          ///< 待由 daemon 任务执行的到期次数
#endif
    timer_callback_t callback;     ///< 到期回调函数
} software_timer_t;

/**
 * @defgroup sw_timer_api 软件定时器 API
 * @{
 */

/**
 * @brief 初始化软件定时器模块
 * 
 * 将所有定时器槽位标记为未使用。
 * 必须在创建任何定时器之前调用。
 */
void sw_timer_init(void);

/**
 * @brief 创建软件定时器
 * 
 * 找到一个空闲的定时器槽位，配置间隔、模式和回调函数。
 * 创建的定时器初始状态为运行中，会自动开始倒计时。
 * 
 * @param interval  定时器间隔（tick 数）
 * @param mode      定时器模式（TIMER_MODE_ONE_SHOT 或 TIMER_MODE_PERIODIC）
 * @param callback  到期回调函数
 * @return 定时器 ID (0 ~ SOFTWARE_TIMER_MAX-1)，失败返回 HAL_TASK_ID_INVALID
 */
hal_u8 sw_timer_create(hal_tick_t interval, hal_u8 mode, timer_callback_t callback);

/**
 * @brief 启动/重启定时器
 * 
 * 将定时器的剩余时间设置为 interval，开始倒计时。
 * 如果定时器已在运行，则重新开始倒计时；daemon 模式下会清除该定时器
 * 尚未分发的旧 pending 计数，确保重启后只按新周期触发。
 * 
 * @param timer_id  定时器 ID
 */
void sw_timer_start(hal_u8 timer_id);

/**
 * @brief 停止定时器
 * 
 * 停止定时器倒计时/分发（状态设为 TIMER_STATE_EXPIRED）。
 * 启用 daemon 模式时会同时清除尚未执行的待分发回调计数。
 * 可通过 sw_timer_start() 重新装入 interval 并重启。
 * 
 * @param timer_id  定时器 ID
 */
void sw_timer_stop(hal_u8 timer_id);

/**
 * @brief 删除定时器
 * 
 * 永久移除定时器，释放其槽位供新定时器使用。
 * 
 * @param timer_id  定时器 ID
 */
void sw_timer_delete(hal_u8 timer_id);

/**
 * @brief 获取定时器状态
 * 
 * @param timer_id  定时器 ID
 * @return 定时器状态（见 @ref timer_states）
 */
hal_u8 sw_timer_get_state(hal_u8 timer_id);

/**
 * @brief 获取定时器剩余时间
 * 
 * @param timer_id  定时器 ID
 * @return 剩余 tick 数
 */
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id);

/**
 * @brief 处理定时器更新
 * 
 * 遍历所有定时器，递减运行中定时器的剩余时间。
 * 当剩余时间为 0 时，执行回调函数并根据模式处理。
 * 
 * @note 该函数由系统 tick ISR 调用，应用代码不应直接调用
 * @warning 非 daemon 模式下回调直接在中断上下文执行，应保持简短且不可调用
 *          阻塞 API；daemon 模式下本函数仅在临界区内登记 `pending_count`
 *          （每槽上限 255），由守护任务在任务上下文分发。
 */
void sw_timer_process(void);

#if HAL_USE_TIMER_DAEMON
/**
 * @brief 启动软件定时器守护任务（幂等，优先使用静态栈）
 *
 * @return 守护任务 ID，失败返回 HAL_TASK_ID_INVALID
 */
hal_task_id_t sw_timer_start_daemon(void);

/**
 * @brief 在任务上下文中分发当前所有待处理的定时器回调（单轮快照）
 *
 * 每个槽位在单次调用中最多分发 1 个 pending，因此积压 `N` 次到期时需调用
 * `N` 轮（或由 daemon 任务循环调用）才能清空；回调在临界区外执行。
 * 缺少轮询/调度可能导致积压回调延迟执行。
 *
 * @return 本轮实际执行的回调数量
 */
hal_u8 sw_timer_dispatch_pending(void);

/**
 * @brief 有界批量分发待处理回调
 *
 * 最多执行 `HAL_TIMER_DAEMON_BATCH_ROUNDS` 轮 `sw_timer_dispatch_pending()`，
 * 单批最多分发 `HAL_TIMER_DAEMON_BATCH_ROUNDS * SOFTWARE_TIMER_MAX` 个回调。
 * 仍有积压时由守护任务在批间延时让出 CPU。
 *
 * @return 本批实际执行的回调总数
 */
hal_u8 sw_timer_dispatch_batch(void);

/**
 * @brief 获取软件定时器守护任务 ID
 *
 * @return 守护任务 ID，未启动返回 HAL_TASK_ID_INVALID
 */
hal_task_id_t sw_timer_get_daemon_id(void);
#endif

/** @} */

#endif /* SOFTWARE_TIMER_H */
