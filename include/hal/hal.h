#ifndef HAL_H
#define HAL_H

// ============================================================
// Hardware Abstraction Layer (HAL)
// ============================================================
// This layer abstracts hardware-specific details to enable
// portability across different MCUs and compilers.

#include "hal/hal_config.h"

// ============================================================
// Compiler/Architecture Abstraction
// ============================================================

// Include compiler-specific definitions
#if defined(__SDCC) || defined(SDCC)
    #include "hal/hal_sdcc_8051.h"
#elif defined(__KEIL__) || defined(__C51__)
    #include "hal/hal_keil_8051.h"
#elif defined(__IAR__)
    #include "hal/hal_iar_8051.h"
#else
    #warning "Unknown compiler, using SDCC 8051 defaults"
    #include "hal/hal_sdcc_8051.h"
#endif

// ============================================================
// HAL API - Timer
// ============================================================

// Initialize system tick timer
void hal_timer_init(void);

// Timer interrupt handler (called by ISR)
void hal_timer_isr(void);

// Get current tick count
unsigned long hal_get_tick_count(void);

// ============================================================
// HAL API - Critical Sections
// ============================================================

// Enter critical section (disable interrupts)
#define hal_enter_critical() HAL_ENTER_CRITICAL()

// Exit critical section (enable interrupts)
#define hal_exit_critical()  HAL_EXIT_CRITICAL()

// ============================================================
// HAL API - GPIO (Optional)
// ============================================================

// Set port output
#define hal_port_set(port, value)   HAL_PORT_SET(port, value)

// Read port input
#define hal_port_read(port)         HAL_PORT_READ(port)

// ============================================================
// HAL API - Watchdog (Optional)
// ============================================================

// Feed watchdog
#define hal_wdt_feed() HAL_WDT_FEED()

// ============================================================
// HAL API - Power Management
// ============================================================

// Enter idle/sleep mode
#define hal_enter_idle() HAL_ENTER_IDLE()

#endif
