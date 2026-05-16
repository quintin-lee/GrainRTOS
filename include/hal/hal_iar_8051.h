#ifndef HAL_IAR_8051_H
#define HAL_IAR_8051_H

// ============================================================
// HAL for IAR 8051 Compiler
// ============================================================

// ============================================================
// Compiler Keywords
// ============================================================

#define HAL_CODE        __code          // Code space modifier
#define HAL_XDATA       __xdata         // External RAM modifier
#define HAL_IDATA       __idata         // Internal RAM modifier
#define HAL_DATA        __data          // Direct RAM modifier
#define HAL_BIT_TYPE    __bit           // Bit variable type
#define HAL_INTERRUPT   __interrupt     // Interrupt function modifier
#define HAL_NAKED       // IAR doesn't have naked attribute, use pragma

// ============================================================
// Memory Sizes (example: STC89C52RC)
// ============================================================

#define HAL_RAM_SIZE    256             // Internal RAM
#define HAL_XRAM_SIZE   512             // External RAM
#define HAL_FLASH_SIZE  8192            // Flash size

// ============================================================
// Critical Sections
// ============================================================

// IAR 8051 intrinsic for interrupt control
#pragma language=extended
#include <intrinsics.h>

#define HAL_ENTER_CRITICAL()  do { __disable_interrupt(); } while(0)
#define HAL_EXIT_CRITICAL()   do { __enable_interrupt(); } while(0)

// ============================================================
// Timer Configuration
// ============================================================

#define HAL_TIMER0_RELOAD()  (65536UL - (HAL_FOSC / 12UL / HAL_TICK_HZ))
#define HAL_TIMER0_HIGH()    ((hal_u8)(HAL_TIMER0_RELOAD() >> 8))
#define HAL_TIMER0_LOW()     ((hal_u8)(HAL_TIMER0_RELOAD() & 0xFF))

// ============================================================
// GPIO
// ============================================================

#define HAL_PORT_SET(port, val)  (port = (val))
#define HAL_PORT_READ(port)      (port)

// ============================================================
// Watchdog
// ============================================================

#define HAL_WDT_FEED()  ((void)0)

// ============================================================
// Power Management
// ============================================================

#define HAL_ENTER_IDLE()  (PCON |= 0x01)

// ============================================================
// ISR Vector
// ============================================================

#define HAL_ISR_TIMER0  1

#endif
