#ifndef SEMAPHORE_H
#define SEMAPHORE_H

#include "kernel.h"

// Semaphore functions
void sem_init(semaphore_t HAL_XDATA * sem, hal_u8 initial, hal_u8 max);
hal_u8 sem_take(semaphore_t HAL_XDATA * sem);
hal_u8 sem_give(semaphore_t HAL_XDATA * sem);
hal_u8 sem_take_timeout(semaphore_t HAL_XDATA * sem, hal_tick_t timeout_ticks);
hal_u8 sem_count(semaphore_t HAL_XDATA * sem);

#endif
