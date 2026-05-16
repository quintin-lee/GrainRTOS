#ifndef MEMORY_H
#define MEMORY_H

#include "hal/hal.h"

// Memory management functions
void mem_init(unsigned char HAL_XDATA * mem_pool, unsigned int pool_size);
void * mem_alloc(unsigned int size);
void mem_free(void * ptr);

#endif
