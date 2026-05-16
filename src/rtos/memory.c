#include "rtos/memory.h"

// Memory management variables
static hal_u8 HAL_XDATA * mem_pool_start;
static hal_size_t mem_pool_size;
static hal_u8 HAL_XDATA * mem_alloc_ptr;

// Initialize memory pool
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t pool_size) {
    mem_pool_start = mem_pool;
    mem_pool_size = pool_size;
    mem_alloc_ptr = mem_pool;
}

// Allocate memory (bump allocator)
hal_ptr_t mem_alloc(hal_size_t size) {
    hal_u8 HAL_XDATA * allocated;

    if (mem_alloc_ptr == (hal_u8 HAL_XDATA *)HAL_NULL) {
        return HAL_NULL;
    }

    allocated = mem_alloc_ptr;
    if ((hal_size_t)(mem_alloc_ptr - mem_pool_start) + size <= mem_pool_size) {
        mem_alloc_ptr += size;
        return (hal_ptr_t)allocated;
    }

    return HAL_NULL;
}

// Free memory (only works for last allocation)
void mem_free(hal_ptr_t ptr) {
    if (ptr == HAL_NULL) return;
    hal_u8 HAL_XDATA * p = (hal_u8 HAL_XDATA *)ptr;

    if (p <= mem_alloc_ptr) {
        mem_alloc_ptr = p;
    }
}
