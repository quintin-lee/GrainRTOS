#include "rtos/memory.h"

// Memory management variables
static unsigned char HAL_XDATA * mem_pool_start;
static unsigned int mem_pool_size;
static unsigned char HAL_XDATA * mem_alloc_ptr;

// Initialize memory pool
void mem_init(unsigned char HAL_XDATA * mem_pool, unsigned int pool_size) {
    mem_pool_start = mem_pool;
    mem_pool_size = pool_size;
    mem_alloc_ptr = mem_pool;
}

// Allocate memory (bump allocator)
void * mem_alloc(unsigned int size) {
    unsigned char HAL_XDATA * allocated;

    if (mem_alloc_ptr == (unsigned char HAL_XDATA *)0) {
        return (void *)0;
    }

    allocated = mem_alloc_ptr;
    if ((unsigned int)(mem_alloc_ptr - mem_pool_start) + size <= mem_pool_size) {
        mem_alloc_ptr += size;
        return (void HAL_XDATA *)allocated;
    }

    return (void *)0;
}

// Free memory (only works for last allocation)
void mem_free(void * ptr) {
    if (ptr == (void *)0) return;
    unsigned char HAL_XDATA * p = (unsigned char HAL_XDATA *)ptr;

    if (p <= mem_alloc_ptr) {
        mem_alloc_ptr = p;
    }
}
