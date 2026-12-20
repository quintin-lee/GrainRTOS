/**
 * @file memory.h
 * @brief RTOS 内存管理模块
 * 
 * 提供嵌入式环境下的动态内存分配功能，专为资源受限的 8051/STM32 设计。
 * 
 * @par 核心特性:
 * - 环形缓冲区分配器 (Ring Buffer Allocator)
 * - 支持任意顺序的分配和释放
 * - 首次适配 (First-Fit) 算法
 * - 可选的栈溢出检测 (Stack Canary)
 * 
 * @par 内存布局:
 * 每个分配块前有一个 mem_block_t 头部：
 * +-------------------+
 * | mem_block_t header|
 * +-------------------+
 * | 用户数据区         |
 * +-------------------+
 * 
 * @note 该分配器会产生外部碎片，建议定期整理或使用静态内存池
 */

#ifndef MEMORY_H
#define MEMORY_H

#include "hal/hal.h"

#if HAL_USE_MEMORY

/**
 * @struct mem_block_t
 * @brief 内存块头部结构
 * 
 * 存储在每个内存块（无论已分配或空闲）的起始位置，用于管理块的大小和链表关系。
 * 所有块在物理内存中是连续的，通过 next 指针形成链表。
 */
typedef struct mem_block {
    hal_size_t size;                          ///< 块大小（不包含头部本身）
    hal_u8 is_free;                           ///< 空闲标志：1=空闲可分配, 0=已分配
    struct mem_block HAL_XDATA * next;        ///< 指向物理相邻的下一个块（非空闲链表）
} mem_block_t;

/**
 * @defgroup memory_api 内存管理 API
 * @{
 */

/**
 * @brief 初始化内存池
 * 
 * 将给定的内存区域格式化为一个初始的空闲块，建立链表结构。
 * 必须在调用 mem_alloc() 之前调用。
 * 
 * @param mem_pool   内存池起始地址（由用户或链接脚本提供）
 * @param pool_size  内存池总大小（字节）
 */
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t pool_size);

/**
 * @brief 分配内存（首次适配）
 * 
 * 遍历空闲块链表，找到第一个足够大的空闲块并分割。
 * 如果块大小刚好满足需求或剩余空间不足以容纳新块头部，则整个块分配给用户。
 * 
 * @param size  需要分配的字节数
 * @return 成功返回指向用户数据区的指针，失败返回 HAL_NULL
 * 
 * @note 返回的指针已跳过 mem_block_t 头部，用户可直接使用
 * @warning 分配大小不应超过内存池总大小
 */
hal_ptr_t mem_alloc(hal_size_t size);

/**
 * @brief 释放内存
 * 
 * 将已分配的块标记为空闲。支持任意顺序释放，不要求 LIFO。
 * 释放后会尝试与相邻的空闲块合并，减少外部碎片。
 * 
 * @param ptr  之前由 mem_alloc() 返回的指针
 * 
 * @warning 不要重复释放同一指针
 * @warning 不要释放未由 mem_alloc() 返回的地址
 */
void mem_free(hal_ptr_t ptr);

/**
 * @brief 获取可用内存总量
 * 
 * @return 当前所有空闲块的总字节数（不包含头部开销）
 * 
 * @note 返回值是碎片化的总和，不一定能分配单个大块
 */
hal_size_t mem_available(void);

/** @} */

#endif /* HAL_USE_MEMORY */

/**
 * @defgroup stack_canary 栈溢出检测
 * @brief 可选功能，需在 hal_config.h 中定义 HAL_USE_STACK_CANARY
 * @{
 */

#if HAL_USE_STACK_CANARY

/** @brief 栈金丝雀值，用于检测栈溢出 */
#define STACK_CANARY_VALUE  0xA5

/**
 * @brief 初始化栈金丝雀
 * 
 * 在任务栈的末尾填充特定的金丝雀值 (0xA5)。
 * 任务创建时调用，用于后续检测栈是否溢出。
 * 
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 */
void mem_init_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size);

/**
 * @brief 检查栈金丝雀是否被破坏
 * 
 * 遍历栈末尾的金丝雀区域，如果任何字节被修改，说明发生了栈溢出。
 * 建议在空闲任务或调试时定期调用。
 * 
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 * @return 1=金丝雀完整（栈未溢出）, 0=金丝雀被破坏（栈溢出）
 */
hal_u8 mem_check_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size);

/**
 * @brief 查询栈高水位（自栈未增长端起连续保持金丝雀值的剩余可用字节数）
 *
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 * @return 最少剩余可用字节数（0 表示已触底或疑似溢出）
 */
hal_size_t mem_get_stack_high_water(hal_u8 HAL_XDATA * stack, hal_size_t stack_size);

#endif /* HAL_USE_STACK_CANARY */

/** @} */

#endif /* MEMORY_H */
