#ifndef HAL_KEIL_8051_H
#define HAL_KEIL_8051_H

// ============================================================
// HAL for Keil C51 Architecture
// ============================================================

#include <reg52.h>

// ============================================================
// Compiler-specific keywords
// ============================================================

#define HAL_CODE        code
#define HAL_XDATA       xdata
#define HAL_IDATA       idata
#define HAL_DATA        data
#define HAL_BIT         bit
#define HAL_INTERRUPT   interrupt

// ============================================================
// Memory size definitions
// ============================================================

#define HAL_RAM_SIZE    256
#define HAL_XRAM_SIZE   512
#define HAL_FLASH_SIZE  8192

// ============================================================
// Critical section macros
// ============================================================

#define HAL_ENTER_CRITICAL()  do { EA = 0; } while(0)
#define HAL_EXIT_CRITICAL()   do { EA = 1; } while(0)

// ============================================================
// Timer0 configuration
// ============================================================

#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))
#define HAL_TIMER0_HIGH()    ((unsigned char)(HAL_TIMER0_RELOAD() >> 8))
#define HAL_TIMER0_LOW()     ((unsigned char)(HAL_TIMER0_RELOAD() & 0xFF))

// ============================================================
// GPIO macros
// ============================================================

#define HAL_PORT_SET(port, val)  (port = (val))
#define HAL_PORT_READ(port)      (port)

// ============================================================
// Watchdog macro
// ============================================================

#define HAL_WDT_FEED()  ((void)0)

// ============================================================
// Power management
// ============================================================

#define HAL_ENTER_IDLE()  (PCON |= 0x01)

// ============================================================
// Interrupt vector definitions
// ============================================================

#define HAL_ISR_TIMER0  1

#endif
