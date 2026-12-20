/**
 * @file hal_host.h
 * @brief 主机测试模式硬件抽象层 (x86/Linux)
 * 
 * 为 x86/Linux 主机环境提供类型定义和硬件依赖函数的存根声明，
 * 使 RTOS 模块可以在主机上进行单元测试。
 * 
 * @par 特性:
 * - 无地址空间修饰符（统一地址空间）
 * - 临界区为空操作（单线程测试环境）
 * - GPIO/看门狗/电源管理为空操作
 * - 提供模拟 tick 和调度的辅助函数
 * 
 * @par 使用方法:
 * 编译时定义 HOST_TEST 宏，链接 test/context_host.c 即可
 * 
 * @author RTOS Team
 * @date 2026
 */

#ifndef HAL_HOST_H
#define HAL_HOST_H

#include <stdint.h>
#include <stddef.h>

/** @brief 包含共享类型定义、状态码、优先级常量等 */
#include "hal/hal_types.h"

/**
 * @defgroup hal_host_keywords 地址空间修饰符
 * @{
 */

/** @brief 代码空间修饰符（主机环境为空） */
#define HAL_CODE

/** @brief 外部 RAM 修饰符（主机环境为空） */
#define HAL_XDATA

/** @brief 内部 RAM 修饰符（主机环境为空） */
#define HAL_IDATA

/** @brief 直接寻址 RAM 修饰符（主机环境为空） */
#define HAL_DATA

/** @brief 位变量类型（主机环境为空） */
#define HAL_BIT_TYPE

/** @brief 中断修饰符（主机环境为空） */
#define HAL_INTERRUPT

/** @brief 裸函数属性（主机环境为空） */
#define HAL_NAKED

/** @} */

/**
 * @defgroup hal_host_critical 临界区宏
 * @{
 */

/** @brief 进入临界区（单线程测试环境为空操作） */
#define HAL_ENTER_CRITICAL()  do {} while(0)

/** @brief 退出临界区（单线程测试环境为空操作） */
#define HAL_EXIT_CRITICAL()   do {} while(0)

/** @} */

/**
 * @defgroup hal_host_peripherals 外设宏
 * @{
 */

/** @brief 设置端口值（主机环境为空操作） */
#define HAL_PORT_SET(port, val)  do {} while(0)

/** @brief 读取端口值（主机环境返回 0） */
#define HAL_PORT_READ(port)      (0)

/** @brief 初始化看门狗（主机环境为空操作） */
#define HAL_WDT_INIT()           do {} while(0)

/** @brief 喂看门狗（主机环境为空操作） */
#define HAL_WDT_FEED()           do {} while(0)

/** @brief 是否由看门狗复位触发（主机环境返回 0） */
#define HAL_WDT_WAS_RESET()      (0)

/** @brief 进入空闲模式（主机环境为空操作） */
#define HAL_ENTER_IDLE()         do {} while(0)

/** @} */

/**
 * @defgroup hal_host_isr 中断向量
 * @{
 */

/** @brief ISR 向量（主机环境不需要） */
#define HAL_ISR_TIMER0

/** @} */

/**
 * @defgroup hal_host_simulation 主机测试模拟辅助函数
 * @{
 */

/**
 * @brief 模拟一个系统 tick
 * 
 * 递减延时、处理定时器、运行调度器。
 */
void host_test_tick(void);

/**
 * @brief 模拟 N 个系统 tick
 * 
 * @param n tick 数量
 */
void host_test_tick_n(uint32_t n);

/**
 * @brief 模拟 task_yield
 * 
 * 运行调度器选择下一个任务。
 */
void host_test_yield(void);

/**
 * @brief 模拟 task_delay
 * 
 * 推进 tick 并运行调度器。
 * 
 * @param ticks 延时 tick 数
 */
void host_test_delay(uint32_t ticks);

/**
 * @brief 重置模拟状态
 * 
 * 清空所有任务、重置 tick 计数器等。
 */
void host_test_reset(void);

/** @} */

/**
 * @defgroup hal_host_stubs 存根函数声明
 * @{
 */

/**
 * @brief 初始化任务栈（存根）
 * 
 * @param stack      栈内存基地址
 * @param stack_size 栈大小
 * @param task_func  任务入口函数
 */
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);

/** @brief 保存上下文（存根） */
void hal_context_save(void);

/** @brief 切换上下文（存根） */
void hal_context_switch(void);

/** @brief 恢复上下文（存根） */
void hal_context_restore(void);

/** @brief 初始化定时器（存根） */
void hal_timer_init(void);

/** @brief 获取 tick 计数（存根） */
hal_tick_count_t hal_get_tick_count(void);

/** @} */

/**
 * @defgroup host_context_inspection 上下文检查辅助函数
 * @{
 */

/**
 * @brief 获取任务的模拟 SFR 状态
 *
 * @param task_id 任务 ID
 * @return 指向任务模拟 SFR 的指针（无效 ID 返回 NULL）
 */
const void * host_test_get_sfrs(hal_task_id_t task_id);

/**
 * @brief 获取当前模拟 SFR 状态
 *
 * @return 指向当前 SFR 的指针
 */
const void * host_test_get_current_sfrs(void);

/**
 * @brief 设置模拟 ACC 寄存器
 *
 * @param value ACC 值
 */
void host_test_set_acc(hal_u8 value);

/**
 * @brief 获取模拟 ACC 寄存器
 *
 * @return 当前 ACC 值
 */
hal_u8 host_test_get_acc(void);

/**
 * @brief 获取任务的模拟栈指针
 *
 * @param task_id 任务 ID
 * @return 任务 TCB 中记录的栈指针（无效 ID 返回 NULL）
 */
const hal_u8 * host_test_get_stack_ptr(hal_task_id_t task_id);

/**
 * @brief 获取任务的模拟栈基址
 *
 * @param task_id 任务 ID
 * @return 任务 TCB 中记录的栈基址（无效 ID 返回 NULL）
 */
const hal_u8 * host_test_get_stack_base(hal_task_id_t task_id);

/**
 * @brief 验证上下文帧完整性
 *
 * @param task_id 任务 ID
 * @return HAL_TRUE 如果帧有效，HAL_FALSE 否则
 */
hal_bool host_test_verify_context_frame(hal_task_id_t task_id);

/** @} */

#endif /* HAL_HOST_H */
