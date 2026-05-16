#ifndef HAL_HOST_H
#define HAL_HOST_H

// ============================================================
// HAL for Host-based Testing (x86/Linux)
// ============================================================
// Provides type definitions and stub declarations for hardware-
// dependent functions so RTOS modules can be tested on x86/Linux.

#include <stdint.h>
#include <stddef.h>

// Include shared type definitions, status codes, priority constants, etc.
#include "hal/hal_types.h"

// Address space modifiers (empty for host)
#define HAL_CODE
#define HAL_XDATA
#define HAL_IDATA
#define HAL_DATA
#define HAL_BIT_TYPE
#define HAL_INTERRUPT
#define HAL_NAKED

// Critical sections (no-op for single-threaded host tests)
#define HAL_ENTER_CRITICAL()  do {} while(0)
#define HAL_EXIT_CRITICAL()   do {} while(0)

// GPIO (no-op for host)
#define HAL_PORT_SET(port, val)  do {} while(0)
#define HAL_PORT_READ(port)      (0)
#define HAL_WDT_FEED()           do {} while(0)
#define HAL_ENTER_IDLE()         do {} while(0)

// Timer ISR (no-op for host)
#define HAL_ISR_TIMER0

// ============================================================
// Host Test Simulation Helpers
// ============================================================

// Simulate one system tick (decrements delays, processes timers)
void host_test_tick(void);

// Simulate N ticks
void host_test_tick_n(uint32_t n);

// Simulate task_yield by running scheduler
void host_test_yield(void);

// Simulate task_delay by advancing ticks and running scheduler
void host_test_delay(uint32_t ticks);

// Reset simulation state
void host_test_reset(void);

// Stub declarations (implemented in host_stubs.c)
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);
void hal_context_save(void);
void hal_context_switch(void);
void hal_context_restore(void);
void hal_timer_init(void);
hal_tick_count_t hal_get_tick_count(void);

#endif
