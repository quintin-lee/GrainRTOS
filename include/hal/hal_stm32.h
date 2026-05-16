#ifndef HAL_STM32_H
#define HAL_STM32_H

// ============================================================
// HAL for STM32 (Cortex-M) using STM32Cube Framework
// ============================================================

#include <stdint.h>
#include <stddef.h>

// Include STM32 device header
#if defined(STM32F103xB)
    #include "stm32f1xx.h"
#elif defined(STM32F407xx)
    #include "stm32f4xx.h"
#else
    #warning "Unknown STM32 device, using STM32F103xB defaults"
    #include "stm32f1xx.h"
    #define STM32F103xB
#endif

// ============================================================
// Compiler Keywords (Cortex-M has unified address space)
// ============================================================

#define HAL_CODE        const
#define HAL_XDATA
#define HAL_IDATA
#define HAL_DATA
#define HAL_BIT_TYPE
#define HAL_INTERRUPT
#define HAL_NAKED       __attribute__((naked))

// ============================================================
// Memory Sizes (example: STM32F103C8T6)
// ============================================================

#define HAL_RAM_SIZE    20480           // 20KB SRAM
#define HAL_XRAM_SIZE   0               // No external RAM
#define HAL_FLASH_SIZE  65536           // 64KB Flash

// ============================================================
// Critical Sections (using PRIMASK)
// ============================================================

static inline void hal_enter_critical_stm32(void) {
    __asm volatile("cpsid i" : : : "memory");
}

static inline void hal_exit_critical_stm32(void) {
    __asm volatile("cpsie i" : : : "memory");
}

#define HAL_ENTER_CRITICAL()  hal_enter_critical_stm32()
#define HAL_EXIT_CRITICAL()   hal_exit_critical_stm32()

// ============================================================
// Timer Configuration (using SysTick)
// ============================================================

#define HAL_TIMER_RELOAD()  (SystemCoreClock / HAL_TICK_HZ)

// ============================================================
// GPIO (STM32 HAL-style)
// ============================================================

// Note: Actual GPIO implementation depends on STM32 HAL library
// These are placeholders for abstraction
#define HAL_PORT_SET(port, val)  (port->ODR = (val))
#define HAL_PORT_READ(port)      (port->IDR)

// ============================================================
// Watchdog (IWDG)
// ============================================================

#define HAL_WDT_FEED()  // IWDG->KR = 0xAAAA

// ============================================================
// Power Management (WFI/WFE)
// ============================================================

#define HAL_ENTER_IDLE()  __asm volatile("wfi")

// ============================================================
// Types (using stdint.h)
// ============================================================

typedef uint8_t   hal_u8;
typedef int8_t    hal_s8;
typedef uint16_t  hal_u16;
typedef int16_t   hal_s16;
typedef uint32_t  hal_u32;
typedef int32_t   hal_s32;
typedef uint32_t  hal_size_t;
typedef uint32_t  hal_tick_count_t;
typedef uint32_t  hal_tick_t;
typedef void (*hal_func_ptr_t)(void);
typedef void*     hal_ptr_t;
typedef int       hal_task_id_t;
typedef hal_u8    hal_priority_t;

#define HAL_TASK_ID_INVALID  (-1)
#define HAL_NULL             ((void*)0)

// ============================================================
// Priority Levels
// ============================================================

#define HAL_PRIORITY_HIGHEST  ((hal_priority_t)0)
#define HAL_PRIORITY_HIGH     ((hal_priority_t)1)
#define HAL_PRIORITY_NORMAL   ((hal_priority_t)2)
#define HAL_PRIORITY_LOW      ((hal_priority_t)3)
#define HAL_PRIORITY_IDLE     ((hal_priority_t)4)

// ============================================================
// Status Codes
// ============================================================

#define HAL_OK              ((hal_u8)0x00)
#define HAL_ERROR           ((hal_u8)0x01)
#define HAL_BUSY            ((hal_u8)0x02)
#define HAL_TIMEOUT         ((hal_u8)0x03)
#define HAL_NO_DATA         ((hal_u8)0x04)
#define HAL_INVALID_PARAM   ((hal_u8)0x05)
#define HAL_NO_MEMORY       ((hal_u8)0x06)

// ============================================================
// ISR Vector (not needed for Cortex-M, handled by startup code)
// ============================================================

#define HAL_ISR_TIMER0

#endif
