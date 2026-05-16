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
 */

#include "rtos/memory.h"

/** @brief 内存池起始地址 */
static hal_u8 HAL_XDATA * pool_start;

/** @brief 内存池总大小 */
static hal_size_t pool_size;

/** @brief 第一个内存块（链表头） */
static mem_block_t HAL_XDATA * first_block;

/**
 * @brief 初始化内存池
 * 
 * 将整个内存区域格式化为一个大的空闲块。
 */
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t size) {
    pool_start = mem_pool;
    pool_size = size;

    /* 创建初始空闲块，覆盖整个内存池 */
    first_block = (mem_block_t HAL_XDATA *)mem_pool;
    first_block->size = size - sizeof(mem_block_t);
    first_block->is_free = 1;
    first_block->next = (mem_block_t HAL_XDATA *)HAL_NULL;
}

/**
 * @brief 分配内存（首次适配）
 * 
 * 遍历块链表，找到第一个满足大小的空闲块。
 * 如果块大小超出需求且剩余空间足以容纳新块头部，则分割块。
 */
hal_ptr_t mem_alloc(hal_size_t size) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * new_block;

    if (size == 0) return HAL_NULL;

    block = first_block;
    while (block != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (block->is_free && block->size >= size) {
            /* 找到合适的块 */
            /* 如果剩余空间足够创建一个新块，则分割 */
            if (block->size > size + sizeof(mem_block_t)) {
                new_block = (mem_block_t HAL_XDATA *)((hal_u8 HAL_XDATA *)block + sizeof(mem_block_t) + size);
                new_block->size = block->size - size - sizeof(mem_block_t);
                new_block->is_free = 1;
                new_block->next = block->next;
                block->size = size;
                block->next = new_block;
            }
            block->is_free = 0;
            /* 返回数据区指针（跳过头部） */
            return (hal_ptr_t)((hal_u8 HAL_XDATA *)block + sizeof(mem_block_t));
        }
        block = block->next;
    }

    return HAL_NULL;  /* 未找到合适的块 */
}

/**
 * @brief 释放内存
 * 
 * 标记块为空闲，并尝试与相邻的空闲块合并以减少碎片。
 * 合并分两步：先与后一块合并，再与前一块合并。
 */
void mem_free(hal_ptr_t ptr) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * prev;

    if (ptr == HAL_NULL) return;

    /* 获取块头部（在分配指针之前） */
    block = (mem_block_t HAL_XDATA *)((hal_u8 HAL_XDATA *)ptr - sizeof(mem_block_t));
    block->is_free = 1;

    /* 如果后一个块也是空闲的，合并 */
    if (block->next != (mem_block_t HAL_XDATA *)HAL_NULL && block->next->is_free) {
        block->size += sizeof(mem_block_t) + block->next->size;
        block->next = block->next->next;
    }

    /* 查找前一个块，如果也是空闲的，合并 */
    prev = first_block;
    while (prev != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (prev->next == block) {
            if (prev->is_free) {
                prev->size += sizeof(mem_block_t) + block->size;
                prev->next = block->next;
            }
            break;
        }
        prev = prev->next;
    }
}

/**
 * @brief 获取可用内存总量
 * 
 * 遍历所有块，累加空闲块的大小。
 */
hal_size_t mem_available(void) {
    mem_block_t HAL_XDATA * block;
    hal_size_t available = 0;

    block = first_block;
    while (block != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (block->is_free) {
            available += block->size;
        }
        block = block->next;
    }
    return available;
}

/**
 * @defgroup stack_canary_impl 栈溢出检测实现
 * @{
 */

#ifdef HAL_USE_STACK_CANARY

/**
 * @brief 初始化栈金丝雀
 * 
 * 用特定值填充整个栈区域，用于后续检测栈是否溢出。
 */
void mem_init_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t i;
    for (i = 0; i < stack_size; i++) {
        stack[i] = STACK_CANARY_VALUE;
    }
}

/**
 * @brief 检查栈金丝雀
 * 
 * 从栈底开始扫描，第一个被修改的字节表示栈使用到的位置。
 * 如果栈底值被修改，说明发生了栈溢出。
 */
hal_u8 mem_check_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t i;
    for (i = 0; i < stack_size; i++) {
        if (stack[i] != STACK_CANARY_VALUE) {
            return 0;  /* 检测到栈溢出 */
        }
    }
    return 1;  /* 栈正常 */
}

#endif /* HAL_USE_STACK_CANARY */

/** @} */
