#ifndef HAL_SDCC_8051_H
#define HAL_SDCC_8051_H

// ============================================================
// HAL for SDCC 8051 Architecture
// ============================================================

#include <8052.h>

// ============================================================
// Compiler-specific keywords
// ============================================================

#define HAL_CODE        __code
#define HAL_XDATA       __xdata
#define HAL_IDATA       __idata
#define HAL_DATA        __data
#define HAL_BIT_TYPE    __bit
#define HAL_INTERRUPT   __interrupt

// ============================================================
// Memory size definitions
// ============================================================

#define HAL_RAM_SIZE    256       // Internal RAM
#define HAL_XRAM_SIZE   512       // External RAM (configurable)
#define HAL_FLASH_SIZE  8192      // Program memory

// ============================================================
// Critical section macros
// ============================================================

#define HAL_ENTER_CRITICAL()  do { EA = 0; } while(0)
#define HAL_EXIT_CRITICAL()   do { EA = 1; } while(0)

// ============================================================
// Timer0 configuration
// ============================================================

// Timer0 reload value calculation for 16-bit mode
// Reload = 65536 - (FOSC / 12 / TICK_HZ)
#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))
#define HAL_TIMER0_HIGH()    ((unsigned char)(HAL_TIMER0_RELOAD() >> 8))
#define HAL_TIMER0_LOW()     ((unsigned char)(HAL_TIMER0_RELOAD() & 0xFF))

// ============================================================
// GPIO macros
// ============================================================

#define HAL_PORT_SET(port, val)  (port = (val))
#define HAL_PORT_READ(port)      (port)

// ============================================================
// Watchdog macro (STC89C52 doesn't have hardware WDT)
// ============================================================

#define HAL_WDT_FEED()  ((void)0)

// ============================================================
// Power management
// ============================================================

#define HAL_ENTER_IDLE()  (PCON |= 0x01)

// ============================================================
// Interrupt vector definitions
// ============================================================

#define HAL_ISR_TIMER0  1  // Timer0 interrupt number for SDCC

#endif
