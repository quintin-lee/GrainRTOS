#include "kernel.h"
#include "rtos/semaphore.h"

// Initialize semaphore
void sem_init(semaphore_t HAL_XDATA * sem, unsigned char initial, unsigned char max) {
    sem->count = initial;
    sem->max_count = max;
}

// Take semaphore
unsigned char sem_take(semaphore_t HAL_XDATA * sem) {
    unsigned char result;

    ENTER_CRITICAL();
    if (sem->count > 0) {
        sem->count--;
        result = 1;
    } else {
        result = 0;
    }
    EXIT_CRITICAL();

    return result;
}

// Give semaphore
unsigned char sem_give(semaphore_t HAL_XDATA * sem) {
    unsigned char result;

    ENTER_CRITICAL();
    if (sem->count < sem->max_count) {
        sem->count++;
        result = 1;
    } else {
        result = 0;
    }
    EXIT_CRITICAL();

    return result;
}

// Take semaphore with timeout
unsigned char sem_take_timeout(semaphore_t HAL_XDATA * sem, unsigned char timeout_ticks) {
    while (!sem_take(sem)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

// Get semaphore count
unsigned char sem_count(semaphore_t HAL_XDATA * sem) {
    return sem->count;
}
