/**
 * @file hal_types.h
 * @brief HAL 统一类型定义
 * 
 * 为 RTOS 模块提供跨平台兼容的类型系统。
 * 所有 RTOS 代码使用 hal_* 前缀的类型，而非直接使用编译器内置类型。
 * 
 * @par 设计原则:
 * - 类型大小明确（8/16/32 位）
 * - 与编译器无关
 * - 支持哈佛架构（代码/数据空间分离）
 */

#ifndef HAL_TYPES_H
#define HAL_TYPES_H

/**
 * @defgroup hal_stdint 标准整数类型
 * @{
 */

#ifdef HOST_TEST
/* Host tests must match 8051/STM32 integer widths: x86_64 `unsigned long` is 64-bit. */
#include <stdint.h>

typedef uint8_t             hal_u8;   ///< 8 位无符号整数
typedef int8_t              hal_s8;   ///< 8 位有符号整数
typedef uint16_t            hal_u16;  ///< 16 位无符号整数
typedef int16_t             hal_s16;  ///< 16 位有符号整数
typedef uint32_t            hal_u32;  ///< 32 位无符号整数
typedef int32_t             hal_s32;  ///< 32 位有符号整数
#else
typedef unsigned char       hal_u8;   ///< 8 位无符号整数
typedef signed char         hal_s8;   ///< 8 位有符号整数
typedef unsigned short      hal_u16;  ///< 16 位无符号整数
typedef signed short        hal_s16;  ///< 16 位有符号整数
typedef unsigned long       hal_u32;  ///< 32 位无符号整数
typedef signed long         hal_s32;  ///< 32 位有符号整数
#endif

/** @} */

/**
 * @defgroup hal_bool 布尔类型
 * @{
 */

typedef hal_u8              hal_bool;
#define HAL_TRUE            ((hal_bool)1)   ///< 真
#define HAL_FALSE           ((hal_bool)0)   ///< 假

/** @} */

/**
 * @defgroup hal_status 状态/结果类型
 * @{
 */

typedef hal_u8              hal_status_t;

#define HAL_OK              ((hal_status_t)0x00)  ///< 操作成功
#define HAL_ERROR           ((hal_status_t)0x01)  ///< 操作失败
#define HAL_BUSY            ((hal_status_t)0x02)  ///< 资源忙
#define HAL_TIMEOUT         ((hal_status_t)0x03)  ///< 操作超时
#define HAL_NO_DATA         ((hal_status_t)0x04)  ///< 无数据
#define HAL_INVALID_PARAM   ((hal_status_t)0x05)  ///< 参数无效
#define HAL_NO_MEMORY       ((hal_status_t)0x06)  ///< 内存不足

/** @} */

/**
 * @defgroup hal_task_types 任务相关类型
 * @{
 */

typedef hal_u8              hal_task_id_t;       ///< 任务 ID 类型
typedef hal_u8              hal_priority_t;      ///< 优先级类型
typedef hal_u8              hal_tick_t;          ///< tick 计数类型（短延时）
typedef hal_u32             hal_tick_count_t;    ///< tick 计数器类型（长计数）

/** @brief 无效任务 ID */
#define HAL_TASK_ID_INVALID ((hal_task_id_t)0xFF)

/** @} */

/**
 * @defgroup hal_priority 优先级常量
 * 
 * 数值越小优先级越高，0 为最高优先级。
 * @{
 */

#define HAL_PRIORITY_HIGHEST    ((hal_priority_t)0x00)  ///< 最高优先级
#define HAL_PRIORITY_HIGH       ((hal_priority_t)0x01)  ///< 高优先级
#define HAL_PRIORITY_NORMAL     ((hal_priority_t)0x02)  ///< 普通优先级
#define HAL_PRIORITY_LOW        ((hal_priority_t)0x03)  ///< 低优先级
#define HAL_PRIORITY_IDLE       ((hal_priority_t)0x04)  ///< 空闲优先级（最低）
#define HAL_PRIORITY_LOWEST     HAL_PRIORITY_IDLE       ///< 最低优先级别名

/** @} */

/**
 * @defgroup hal_pointer 指针类型
 * @{
 */

typedef void *                hal_ptr_t;        ///< 通用指针
typedef const void *          hal_cptr_t;       ///< 只读指针
typedef void (*hal_func_ptr_t)(void);           ///< 函数指针（用于任务入口）

/** @} */

/**
 * @defgroup hal_size 尺寸类型
 * @{
 */

typedef hal_u16             hal_size_t;   ///< 无符号尺寸类型
typedef hal_s16             hal_ssize_t;  ///< 有符号尺寸类型

/** @} */

/**
 * @defgroup hal_bits 位操作宏
 * @{
 */

#define HAL_BIT(n)          ((hal_u8)(1U << (n)))     ///< 生成第 n 位为 1 的掩码
#define HAL_BIT0            HAL_BIT(0)
#define HAL_BIT1            HAL_BIT(1)
#define HAL_BIT2            HAL_BIT(2)
#define HAL_BIT3            HAL_BIT(3)
#define HAL_BIT4            HAL_BIT(4)
#define HAL_BIT5            HAL_BIT(5)
#define HAL_BIT6            HAL_BIT(6)
#define HAL_BIT7            HAL_BIT(7)

#define HAL_SET_BIT(var, n)     ((var) |= HAL_BIT(n))    ///< 设置位
#define HAL_CLEAR_BIT(var, n)   ((var) &= ~HAL_BIT(n))   ///< 清除位
#define HAL_TOGGLE_BIT(var, n)  ((var) ^= HAL_BIT(n))    ///< 翻转位
#define HAL_CHECK_BIT(var, n)   (((var) & HAL_BIT(n)) != 0)  ///< 检查位

/** @} */

/**
 * @defgroup hal_utils 工具宏
 * @{
 */

#define HAL_MIN(a, b)       (((a) < (b)) ? (a) : (b))           ///< 取较小值
#define HAL_MAX(a, b)       (((a) > (b)) ? (a) : (b))           ///< 取较大值
#define HAL_ABS(x)          (((x) < 0) ? (-(x)) : (x))          ///< 绝对值
#define HAL_CLAMP(x, lo, hi) HAL_MIN(HAL_MAX((x), (lo)), (hi))  ///< 限制范围
#define HAL_ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))    ///< 数组元素个数

/** @} */

/** @brief 空指针定义 */
#ifndef HAL_NULL
#define HAL_NULL            ((hal_ptr_t)0)
#endif

#endif /* HAL_TYPES_H */
