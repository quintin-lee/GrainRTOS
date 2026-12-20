/**
 * @file memory.c
 * @brief RTOS 内存管理模块实现
 * 
 * 实现首次适配 (First-Fit) 的动态内存分配器。
 * 内存块在物理上连续，通过链表管理。
 * 
 * @par 内存池布局:
 * @code
 * +-----------+--------+-----------+--------+
 * | Header 1  | Data 1 | Header 2  | Data 2 | ...
 * +-----------+--------+-----------+--------+
 * @endcode
 * 
 * @par 分配策略:
 * 1. 遍历链表找到第一个足够大的空闲块
 * 2. 如果块大小充足，分割为已分配块和新的空闲块
 * 3. 标记为已分配，返回数据区指针
 * 
 * @par 释放策略:
 * 1. 标记块为空闲
 * 2. 尝试与后一个空闲块合并
 * 3. 尝试与前一个空闲块合并
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "rtos/memory.h"

#if HAL_USE_MEMORY

#if defined(STM32F103xB) || defined(STM32F407xx) || defined(__ARMCC_VERSION) || defined(HOST_TEST)
#include <stdint.h>
#define HAL_MEM_ALIGN ((hal_size_t)(sizeof(hal_ptr_t) > 8U ? sizeof(hal_ptr_t) : 8U))
#define MEM_ALIGN_UP(n) ((hal_size_t)(((n) + (HAL_MEM_ALIGN - 1U)) & ~(HAL_MEM_ALIGN - 1U)))
#else
#define MEM_ALIGN_UP(n) (n)
#endif
#define MEM_HEADER_SIZE MEM_ALIGN_UP(sizeof(mem_block_t))

/** @brief 内存池起始地址 */
static hal_u8 HAL_XDATA * pool_start = (hal_u8 HAL_XDATA *)HAL_NULL;

/** @brief 内存池总大小 */
static hal_size_t pool_size = 0;

/** @brief 第一个内存块（链表头） */
static mem_block_t HAL_XDATA * first_block = (mem_block_t HAL_XDATA *)HAL_NULL;

/**
 * @brief 初始化内存池
 * 
 * 将整个内存区域格式化为一个大的空闲块。
 * 
 * @param mem_pool   内存池起始地址（由用户或链接脚本提供）
 * @param size       内存池总大小（字节）
 * 
 * @par 初始化内容:
 * - 设置 pool_start 和 pool_size
 * - 创建第一个空闲块，覆盖整个内存池
 * - 设置块大小为 size - sizeof(mem_block_t)
 * - 标记为空闲，next 指针为 NULL
 * 
 * @note 必须在调用 mem_alloc() 之前调用
 */
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t size) {
    hal_enter_critical();
#ifdef HAL_MEM_ALIGN
    if (mem_pool != (hal_u8 HAL_XDATA *)HAL_NULL) {
        uintptr_t addr = (uintptr_t)mem_pool;
        uintptr_t rem = addr & (HAL_MEM_ALIGN - 1U);
        if (rem != 0) {
            hal_size_t pad = (hal_size_t)(HAL_MEM_ALIGN - rem);
            if (size <= pad) {
                size = 0;
            } else {
                mem_pool += pad;
                size -= pad;
            }
        }
    }
#endif
    if (mem_pool == (hal_u8 HAL_XDATA *)HAL_NULL || size <= MEM_HEADER_SIZE) {
        pool_start = (hal_u8 HAL_XDATA *)HAL_NULL;
        pool_size = 0;
        first_block = (mem_block_t HAL_XDATA *)HAL_NULL;
        hal_exit_critical();
        return;
    }

    pool_start = mem_pool;
    pool_size = size;

    /* 创建初始空闲块，覆盖整个内存池 */
    first_block = (mem_block_t HAL_XDATA *)mem_pool;
    first_block->size = (hal_size_t)(size - MEM_HEADER_SIZE);
    first_block->is_free = 1;
    first_block->next = (mem_block_t HAL_XDATA *)HAL_NULL;
    hal_exit_critical();
}

/**
 * @brief 分配内存（首次适配）
 * 
 * 遍历块链表，找到第一个满足大小的空闲块。
 * 如果块大小超出需求且剩余空间足以容纳新块头部，则分割块。
 * 
 * @param size  需要分配的字节数
 * @return 成功返回指向用户数据区的指针，失败返回 HAL_NULL
 * 
 * @par 分配流程:
 * 1. 遍历链表查找空闲块
 * 2. 如果块大小 >= size，找到合适块
 * 3. 如果剩余空间 > size + sizeof(mem_block_t)，分割块
 * 4. 标记块为已分配
 * 5. 返回数据区指针（跳过头部）
 * 
 * @note 返回的指针已跳过 mem_block_t 头部，用户可直接使用
 * @warning 分配大小不应超过内存池总大小
 */
hal_ptr_t mem_alloc(hal_size_t size) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * new_block;
    hal_size_t aligned_size;

    if (size == 0) return HAL_NULL;
    aligned_size = MEM_ALIGN_UP(size);
    if (aligned_size < size) return HAL_NULL;  /* 防止溢出 */

    hal_enter_critical();
    block = first_block;
    while (block != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (block->is_free && block->size >= aligned_size) {
            /* 找到合适的块 */
            /* 如果剩余空间足够创建一个新块，则分割（避免加法溢出） */
            if (block->size > MEM_HEADER_SIZE &&
                block->size - MEM_HEADER_SIZE > aligned_size) {
                new_block = (mem_block_t HAL_XDATA *)((hal_u8 HAL_XDATA *)block + MEM_HEADER_SIZE + aligned_size);
                new_block->size = (hal_size_t)(block->size - aligned_size - MEM_HEADER_SIZE);
                new_block->is_free = 1;
                new_block->next = block->next;
                block->size = aligned_size;
                block->next = new_block;
            }
            block->is_free = 0;
            hal_exit_critical();
            /* 返回数据区指针（跳过头部） */
            return (hal_ptr_t)((hal_u8 HAL_XDATA *)block + MEM_HEADER_SIZE);
        }
        block = block->next;
    }

    hal_exit_critical();
    return HAL_NULL;  /* 未找到合适的块 */
}

/**
 * @brief 释放内存
 * 
 * 标记块为空闲，并尝试与相邻的空闲块合并以减少碎片。
 * 合并分两步：先与后一块合并，再与前一块合并。
 * 
 * @param ptr  之前由 mem_alloc() 返回的指针
 * 
 * @par 释放流程:
 * 1. 获取块头部（ptr - sizeof(mem_block_t)）
 * 2. 标记为空闲
 * 3. 如果后一个块也是空闲的，合并（大小相加，跳过下一块）
 * 4. 查找前一个块，如果也是空闲的，合并
 * 
 * @warning 不要重复释放同一指针
 * @warning 不要释放未由 mem_alloc() 返回的地址
 */
void mem_free(hal_ptr_t ptr) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * curr;
    mem_block_t HAL_XDATA * prev = (mem_block_t HAL_XDATA *)HAL_NULL;
    hal_u8 HAL_XDATA * byte_ptr;
    hal_size_t offset;

    if (ptr == HAL_NULL || pool_start == (hal_u8 HAL_XDATA *)HAL_NULL) return;

    byte_ptr = (hal_u8 HAL_XDATA *)ptr;
    /* Use pool-relative offset instead of pool_start + pool_size to avoid
     * 16-bit pointer addition wrapping at the top of the XDATA/address space. */
    if (byte_ptr < pool_start) return;
    offset = (hal_size_t)(byte_ptr - pool_start);
    if (offset < MEM_HEADER_SIZE || offset >= pool_size) {
        return;  /* 越界指针 */
    }

    block = (mem_block_t HAL_XDATA *)(byte_ptr - MEM_HEADER_SIZE);

    hal_enter_critical();
    /* 校验块确实在链表中，并防止重复释放 */
    curr = first_block;
    while (curr != (mem_block_t HAL_XDATA *)HAL_NULL && curr != block) {
        prev = curr;
        curr = curr->next;
    }
    if (curr == (mem_block_t HAL_XDATA *)HAL_NULL || block->is_free) {
        hal_exit_critical();
        return;
    }

    block->is_free = 1;

    /* 如果后一个块也是空闲的，合并 */
    if (block->next != (mem_block_t HAL_XDATA *)HAL_NULL && block->next->is_free) {
        block->size = (hal_size_t)(block->size + MEM_HEADER_SIZE + block->next->size);
        block->next = block->next->next;
    }

    /* 如果前一个块也是空闲的，合并 */
    if (prev != (mem_block_t HAL_XDATA *)HAL_NULL && prev->is_free) {
        prev->size = (hal_size_t)(prev->size + MEM_HEADER_SIZE + block->size);
        prev->next = block->next;
    }
    hal_exit_critical();
}

/**
 * @brief 获取可用内存总量
 * 
 * @return 当前所有空闲块的总字节数（不包含头部开销）
 * 
 * @note 返回值是碎片化的总和，不一定能分配单个大块
 */
hal_size_t mem_available(void) {
    mem_block_t HAL_XDATA * block;
    hal_size_t available = 0;
    const hal_size_t max_size = (hal_size_t)~(hal_size_t)0;

    hal_enter_critical();
    block = first_block;
    while (block != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (block->is_free) {
            /* Pool total fits hal_size_t; saturate defensively if metadata is corrupt. */
            if (block->size > (hal_size_t)(max_size - available)) {
                available = max_size;
            } else {
                available += block->size;
            }
        }
        block = block->next;
    }
    hal_exit_critical();
    return available;
}

#endif /* HAL_USE_MEMORY */

/**
 * @defgroup stack_canary_impl 栈溢出检测实现
 * @{
 */

#if HAL_USE_STACK_CANARY

/**
 * @brief 初始化栈金丝雀
 * 
 * 用特定值填充整个栈区域，用于后续检测栈是否溢出。
 * 
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 * 
 * @note 在任务创建时调用
 */
void mem_init_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t i;
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL) {
        return;
    }
    for (i = 0; i < stack_size; i++) {
        stack[i] = STACK_CANARY_VALUE;
    }
}

/**
 * @brief 检查栈金丝雀（仅检测栈增长末端字节，避免对已运行任务误报）
 *
 * @param stack      栈内存基地址
 * @param stack_size 栈大小（字节）
 * @return 1=金丝雀完整（栈未溢出）, 0=金丝雀被破坏（栈溢出）
 */
hal_u8 mem_check_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size == 0) {
        return 0;
    }
#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    /* 8051 XDATA stack snapshot grows upward toward stack[stack_size - 1] */
    return (stack[stack_size - 1] == STACK_CANARY_VALUE) ? 1 : 0;
#else
    /* Cortex-M / Host stack grows downward toward stack[0] */
    return (stack[0] == STACK_CANARY_VALUE) ? 1 : 0;
#endif
}

hal_size_t mem_get_stack_high_water(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t unused = 0;
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size == 0) {
        return 0;
    }
#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    /* 8051 XDATA stack snapshot grows upward from stack[0] */
    while (unused < stack_size && stack[stack_size - 1 - unused] == STACK_CANARY_VALUE) {
        unused++;
    }
#else
    /* Cortex-M / Host stack grows downward toward stack[0] */
    while (unused < stack_size && stack[unused] == STACK_CANARY_VALUE) {
        unused++;
    }
#endif
    return unused;
}

#endif /* HAL_USE_STACK_CANARY */

#if !HAL_USE_MEMORY && !HAL_USE_STACK_CANARY
typedef int hal_memory_empty_tu_t;
#endif

/** @} */
