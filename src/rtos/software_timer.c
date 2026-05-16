#include "rtos/software_timer.h"

// Software timer pool
static software_timer_t HAL_XDATA timer_pool[SOFTWARE_TIMER_MAX];

// Initialize software timer module
void sw_timer_init(void) {
    hal_u8 i;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        timer_pool[i].state = TIMER_STATE_UNUSED;
        timer_pool[i].mode = TIMER_MODE_ONE_SHOT;
        timer_pool[i].interval = 0;
        timer_pool[i].remaining = 0;
        timer_pool[i].callback = (timer_callback_t)HAL_NULL;
    }
}

// Create a software timer
// Returns: timer ID (0~SOFTWARE_TIMER_MAX-1), or HAL_TASK_ID_INVALID on failure
hal_u8 sw_timer_create(hal_tick_t interval, hal_u8 mode, timer_callback_t callback) {
    hal_u8 i;

    if (callback == (timer_callback_t)HAL_NULL || interval == 0) {
        return HAL_TASK_ID_INVALID;
    }

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_UNUSED) {
            timer_pool[i].state = TIMER_STATE_RUNNING;
            timer_pool[i].mode = mode;
            timer_pool[i].interval = interval;
            timer_pool[i].remaining = interval;
            timer_pool[i].callback = callback;
            return i;
        }
    }

    return HAL_TASK_ID_INVALID;  // No free timer slot
}

// Start/restart a timer
void sw_timer_start(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    if (timer_pool[timer_id].state != TIMER_STATE_UNUSED) {
        timer_pool[timer_id].remaining = timer_pool[timer_id].interval;
        timer_pool[timer_id].state = TIMER_STATE_RUNNING;
    }
}

// Stop a timer
void sw_timer_stop(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    timer_pool[timer_id].state = TIMER_STATE_EXPIRED;
}

// Delete a timer
void sw_timer_delete(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return;

    timer_pool[timer_id].state = TIMER_STATE_UNUSED;
    timer_pool[timer_id].callback = (timer_callback_t)HAL_NULL;
}

// Get timer state
hal_u8 sw_timer_get_state(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return TIMER_STATE_UNUSED;

    return timer_pool[timer_id].state;
}

// Get remaining ticks
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id) {
    if (timer_id >= SOFTWARE_TIMER_MAX) return 0;

    return timer_pool[timer_id].remaining;
}

// Process timers (decrement remaining ticks and trigger callbacks)
void sw_timer_process(void) {
    hal_u8 i;

    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        if (timer_pool[i].state == TIMER_STATE_RUNNING) {
            if (timer_pool[i].remaining > 0) {
                timer_pool[i].remaining--;
            }

            if (timer_pool[i].remaining == 0) {
                // Timer expired, call callback
                if (timer_pool[i].callback != (timer_callback_t)HAL_NULL) {
                    timer_pool[i].callback();
                }

                if (timer_pool[i].mode == TIMER_MODE_PERIODIC) {
                    // Restart periodic timer
                    timer_pool[i].remaining = timer_pool[i].interval;
                } else {
                    // One-shot timer: mark as expired
                    timer_pool[i].state = TIMER_STATE_EXPIRED;
                }
            }
        }
    }
}
