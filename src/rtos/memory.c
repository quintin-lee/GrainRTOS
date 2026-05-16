#include "memory.h"

// Memory management variables
static unsigned char __xdata * mem_pool_start;
static unsigned int mem_pool_size;
static unsigned char __xdata * mem_alloc_ptr;

// Initialize memory pool
void mem_init(unsigned char __xdata * mem_pool, unsigned int pool_size) {
    mem_pool_start = mem_pool;
    mem_pool_size = pool_size;
    mem_alloc_ptr = mem_pool;
}

// Allocate memory (bump allocator)
void * mem_alloc(unsigned int size) {
    unsigned char __xdata * allocated;

    if (mem_alloc_ptr == (unsigned char __xdata *)0) {
        return (void *)0;
    }

    allocated = mem_alloc_ptr;
    if ((unsigned int)(mem_alloc_ptr - mem_pool_start) + size <= mem_pool_size) {
        mem_alloc_ptr += size;
        return (void __xdata *)allocated;
    }

    return (void *)0;
}

// Free memory (only works for last allocation)
void mem_free(void * ptr) {
    if (ptr == (void *)0) return;
    unsigned char __xdata * p = (unsigned char __xdata *)ptr;

    if (p <= mem_alloc_ptr) {
        mem_alloc_ptr = p;
    }
}
