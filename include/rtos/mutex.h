#ifndef MUTEX_H
#define MUTEX_H

#include "kernel.h"

// ============================================================
// Mutex with Priority Inheritance
// ============================================================
// Prevents priority inversion by temporarily boosting the
// priority of the task holding the mutex when a higher-priority
// task attempts to take it.

typedef struct {
    hal_u8 locked;                      // 0=unlocked, 1=locked
    hal_task_id_t owner;                // Task ID that holds the mutex
    hal_priority_t original_priority;   // Owner's original priority (before inheritance)
    hal_u8 wait_count;                  // Number of tasks waiting
} mutex_t;

// Initialize mutex
void mutex_init(mutex_t HAL_XDATA * mtx);

// Take mutex (non-blocking)
// Returns: 1=success, 0=mutex already locked
hal_u8 mutex_take(mutex_t HAL_XDATA * mtx);

// Take mutex with timeout
// Returns: WAIT_OK or WAIT_TIMEOUT
hal_u8 mutex_take_timeout(mutex_t HAL_XDATA * mtx, hal_tick_t timeout_ticks);

// Release mutex
// Returns: 1=success, 0=not owner
hal_u8 mutex_give(mutex_t HAL_XDATA * mtx);

// Check if mutex is locked
hal_u8 mutex_is_locked(mutex_t HAL_XDATA * mtx);

// Get current owner task ID (HAL_TASK_ID_INVALID if unowned)
hal_task_id_t mutex_get_owner(mutex_t HAL_XDATA * mtx);

#endif
