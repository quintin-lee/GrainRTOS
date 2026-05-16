#ifndef HAL_HOST_H
#define HAL_HOST_H

// ============================================================
// HAL for Host-based Testing (x86/Linux)
// ============================================================
// This file should be included INSTEAD of hal_types.h and hal_config.h
// when building for host testing.

#include <stdint.h>
#include <stddef.h>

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

#endif
