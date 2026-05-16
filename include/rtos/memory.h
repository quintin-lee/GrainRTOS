#ifndef MEMORY_H
#define MEMORY_H

#include "hal/hal.h"

// Memory management functions
void mem_init(hal_u8 HAL_XDATA * mem_pool, hal_size_t pool_size);
hal_ptr_t mem_alloc(hal_size_t size);
void mem_free(hal_ptr_t ptr);

#endif
