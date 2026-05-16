#ifndef HAL_H
#define HAL_H

// ============================================================
// Hardware Abstraction Layer (HAL)
// ============================================================
// This layer abstracts hardware-specific details to enable
// portability across different MCUs and compilers.

#include "hal/hal_config.h"

// Include compiler/platform-specific definitions
#if defined(HOST_TEST)
    #include "hal/hal_host.h"
#elif defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
    #include "hal/hal_types.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
    #include "hal/hal_types.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
    #include "hal/hal_types.h"
#elif defined(__ARMCC_VERSION) || defined(__GNUC__)
    // STM32: hal_stm32.h includes all type definitions
    #include "hal/hal_stm32.h"
#else
    #warning "Unknown compiler, using SDCC 8051 defaults"
    #include "hal/hal_sdcc_8051.h"
    #include "hal/hal_types.h"
#endif

#include "hal/hal_gpio.h"

// ============================================================
// HAL API - Timer
// ============================================================

void hal_timer_init(void);
void hal_timer_isr(void);
hal_tick_count_t hal_get_tick_count(void);

// ============================================================
// HAL API - Critical Sections
// ============================================================

#define hal_enter_critical() HAL_ENTER_CRITICAL()
#define hal_exit_critical()  HAL_EXIT_CRITICAL()

// ============================================================
// HAL API - GPIO
// ============================================================

#define hal_port_set(port, value)   HAL_PORT_SET(port, value)
#define hal_port_read(port)         HAL_PORT_READ(port)

// ============================================================
// HAL API - Watchdog
// ============================================================

#define hal_wdt_feed() HAL_WDT_FEED()

// ============================================================
// HAL API - Power Management
// ============================================================

#define hal_enter_idle() HAL_ENTER_IDLE()

// ============================================================
// HAL API - Context Switching
// ============================================================

void hal_context_save(void);
void hal_context_restore(void);
void hal_context_switch(void);
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func);

#endif
