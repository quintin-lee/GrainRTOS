#ifndef SOFTWARE_TIMER_H
#define SOFTWARE_TIMER_H

#include "hal/hal.h"

// ============================================================
// Software Timer
// ============================================================
// Supports one-shot and periodic timers.
// Timers are processed in the system tick ISR.

#define SOFTWARE_TIMER_MAX  4  // Maximum number of software timers

// Timer callback type
typedef void (*timer_callback_t)(void);

// Timer states
#define TIMER_STATE_UNUSED   0
#define TIMER_STATE_RUNNING  1
#define TIMER_STATE_EXPIRED  2

// Timer modes
#define TIMER_MODE_ONE_SHOT    0
#define TIMER_MODE_PERIODIC    1

// Software timer structure
typedef struct {
    hal_u8 state;                  // Timer state
    hal_u8 mode;                   // One-shot or periodic
    hal_tick_t interval;           // Timer interval (in ticks)
    hal_tick_t remaining;          // Remaining ticks
    timer_callback_t callback;     // Callback function
} software_timer_t;

// Initialize software timer module
void sw_timer_init(void);

// Create a software timer
// Returns: timer ID (0~SOFTWARE_TIMER_MAX-1), or HAL_TASK_ID_INVALID on failure
hal_u8 sw_timer_create(hal_tick_t interval, hal_u8 mode, timer_callback_t callback);

// Start/restart a timer
void sw_timer_start(hal_u8 timer_id);

// Stop a timer
void sw_timer_stop(hal_u8 timer_id);

// Delete a timer
void sw_timer_delete(hal_u8 timer_id);

// Get timer state
hal_u8 sw_timer_get_state(hal_u8 timer_id);

// Get remaining ticks
hal_tick_t sw_timer_get_remaining(hal_u8 timer_id);

// Process timers (called from tick ISR or main loop)
void sw_timer_process(void);

#endif
