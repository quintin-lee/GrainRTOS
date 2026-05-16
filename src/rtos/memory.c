#include "rtos/memory.h"

// ============================================================
// Ring Buffer Memory Allocator (First-Fit)
// ============================================================
// Memory pool layout:
//   [Header][Block1][Header][Block2][Header][Block3]...
//
// Free blocks are tracked in the pool itself.
// Allocation scans for the first free block that fits.
// Freeing marks a block as free and merges adjacent free blocks.

static hal_u8 HAL_XDATA * pool_start;
static hal_size_t pool_size;
static mem_block_t HAL_XDATA * first_block;

// Initialize memory pool
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t size) {
    pool_start = mem_pool;
    pool_size = size;

    // Create initial free block spanning entire pool
    first_block = (mem_block_t HAL_XDATA *)mem_pool;
    first_block->size = size - sizeof(mem_block_t);
    first_block->is_free = 1;
    first_block->next = (mem_block_t HAL_XDATA *)HAL_NULL;
}

// Allocate memory (first-fit)
hal_ptr_t mem_alloc(hal_size_t size) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * new_block;

    if (size == 0) return HAL_NULL;

    block = first_block;
    while (block != (mem_block_t HAL_XDATA *)HAL_NULL) {
        if (block->is_free && block->size >= size) {
            // Found a suitable block
            // Split if remaining space is large enough for a new block
            if (block->size > size + sizeof(mem_block_t)) {
                new_block = (mem_block_t HAL_XDATA *)((hal_u8 HAL_XDATA *)block + sizeof(mem_block_t) + size);
                new_block->size = block->size - size - sizeof(mem_block_t);
                new_block->is_free = 1;
                new_block->next = block->next;
                block->size = size;
                block->next = new_block;
            }
            block->is_free = 0;
            return (hal_ptr_t)((hal_u8 HAL_XDATA *)block + sizeof(mem_block_t));
        }
        block = block->next;
    }

    return HAL_NULL;  // No suitable block found
}

// Free memory (supports any order, merges adjacent free blocks)
void mem_free(hal_ptr_t ptr) {
    mem_block_t HAL_XDATA * block;
    mem_block_t HAL_XDATA * prev;

    if (ptr == HAL_NULL) return;

    // Get block header (stored before the allocated memory)
    block = (mem_block_t HAL_XDATA *)((hal_u8 HAL_XDATA *)ptr - sizeof(mem_block_t));
    block->is_free = 1;

    // Merge with next block if it's also free
    if (block->next != (mem_block_t HAL_XDATA *)HAL_NULL && block->next->is_free) {
        block->size += sizeof(mem_block_t) + block->next->size;
        block->next = block->next->next;
    }

    // Merge with previous block if it's also free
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

// Get available memory (sum of all free blocks)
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

// ============================================================
// Stack Canary Implementation
// ============================================================
#ifdef HAL_USE_STACK_CANARY

void mem_init_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t i;
    // Fill stack with canary value
    for (i = 0; i < stack_size; i++) {
        stack[i] = STACK_CANARY_VALUE;
    }
}

hal_u8 mem_check_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size) {
    hal_size_t i;
    // Check if canary is intact (scan from bottom of stack)
    for (i = 0; i < stack_size; i++) {
        if (stack[i] != STACK_CANARY_VALUE) {
            return 0;  // Stack overflow detected
        }
    }
    return 1;  // Stack OK
}

#endif
