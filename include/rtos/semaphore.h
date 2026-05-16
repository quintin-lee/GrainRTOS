#ifndef SEMAPHORE_H
#define SEMAPHORE_H

#include "kernel.h"

// Semaphore functions
void sem_init(semaphore_t HAL_XDATA * sem, unsigned char initial, unsigned char max);
unsigned char sem_take(semaphore_t HAL_XDATA * sem);
unsigned char sem_give(semaphore_t HAL_XDATA * sem);
unsigned char sem_take_timeout(semaphore_t HAL_XDATA * sem, unsigned char timeout_ticks);
unsigned char sem_count(semaphore_t HAL_XDATA * sem);

#endif
