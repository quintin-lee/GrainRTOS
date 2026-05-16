#ifndef HAL_STM32_H
#define HAL_STM32_H

// ============================================================
// HAL for STM32 (Cortex-M) using ARM GCC
// ============================================================

#include <stdint.h>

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
// Status Codes
// ============================================================

#define HAL_OK           0x00
#define HAL_ERROR        0x01
#define HAL_BUSY         0x02
#define HAL_TIMEOUT      0x03
#define HAL_NO_DATA      0x04
#define HAL_INVALID_PARAM 0x05
#define HAL_NO_MEMORY    0x06

#endif
