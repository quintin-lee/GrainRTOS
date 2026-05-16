#ifndef MEMORY_H
#define MEMORY_H

#include "hal/hal.h"

// ============================================================
// Ring Buffer Memory Allocator
// ============================================================
// Supports arbitrary order allocation/freeing.
// Uses a free list with block headers to track allocated/free blocks.

// Block header (stored before each block in the pool)
typedef struct mem_block {
    hal_size_t size;           // Block size (excluding header)
    hal_u8 is_free;            // 1 if free, 0 if allocated
    struct mem_block HAL_XDATA * next;  // Next block in memory (not free list)
} mem_block_t;

// Memory pool configuration
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t pool_size);

// Allocate memory (first-fit)
hal_ptr_t mem_alloc(hal_size_t size);

// Free memory (supports any order)
void mem_free(hal_ptr_t ptr);

// Get available memory
hal_size_t mem_available(void);

// ============================================================
// Stack Canary (optional)
// ============================================================
// Enable stack overflow detection by defining HAL_USE_STACK_CANARY

#ifdef HAL_USE_STACK_CANARY

#define STACK_CANARY_VALUE  0xA5

// Initialize canary in task stack
void mem_init_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size);

// Check if canary is intact (returns 1 if OK, 0 if overflowed)
hal_u8 mem_check_stack_canary(hal_u8 HAL_XDATA * stack, hal_size_t stack_size);

#endif

#endif
