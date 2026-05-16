#ifndef HAL_TYPES_H
#define HAL_TYPES_H

// ============================================================
// Unified Type Definitions for HAL
// ============================================================
// All RTOS modules use these types for cross-platform compatibility.
// Modify the underlying definitions for your specific compiler/MCU.

// ============================================================
// Standard Integer Types
// ============================================================

// 8-bit unsigned
typedef unsigned char       hal_u8;
// 8-bit signed
typedef signed char         hal_s8;

// 16-bit unsigned
typedef unsigned short      hal_u16;
// 16-bit signed
typedef signed short        hal_s16;

// 32-bit unsigned
typedef unsigned long       hal_u32;
// 32-bit signed
typedef signed long         hal_s32;

// 64-bit unsigned (optional, may not be supported on all MCUs)
// typedef unsigned long long hal_u64;
// typedef signed long long   hal_s64;

// ============================================================
// Boolean Type
// ============================================================

typedef hal_u8              hal_bool;
#define HAL_TRUE            ((hal_bool)1)
#define HAL_FALSE           ((hal_bool)0)

// ============================================================
// Status/Result Types
// ============================================================

typedef hal_u8              hal_status_t;

// Common status codes
#define HAL_OK              ((hal_status_t)0x00)
#define HAL_ERROR           ((hal_status_t)0x01)
#define HAL_BUSY            ((hal_status_t)0x02)
#define HAL_TIMEOUT         ((hal_status_t)0x03)
#define HAL_NO_DATA         ((hal_status_t)0x04)
#define HAL_INVALID_PARAM   ((hal_status_t)0x05)
#define HAL_NO_MEMORY       ((hal_status_t)0x06)

// ============================================================
// Task-related Types
// ============================================================

typedef hal_u8              hal_task_id_t;
typedef hal_u8              hal_priority_t;
typedef hal_u8              hal_tick_t;
typedef hal_u32             hal_tick_count_t;

// Invalid task ID
#define HAL_TASK_ID_INVALID ((hal_task_id_t)0xFF)

// ============================================================
// Priority Constants
// ============================================================

#define HAL_PRIORITY_HIGHEST    ((hal_priority_t)0x00)
#define HAL_PRIORITY_HIGH       ((hal_priority_t)0x01)
#define HAL_PRIORITY_NORMAL     ((hal_priority_t)0x02)
#define HAL_PRIORITY_LOW        ((hal_priority_t)0x03)
#define HAL_PRIORITY_IDLE       ((hal_priority_t)0x04)
#define HAL_PRIORITY_LOWEST     HAL_PRIORITY_IDLE

// ============================================================
// Pointer Types (with memory space qualifiers)
// ============================================================

// Generic pointer
typedef void *                hal_ptr_t;
typedef const void *          hal_cptr_t;

// Code space pointer (for function pointers on Harvard architecture)
typedef void (*hal_func_ptr_t)(void);

// ============================================================
// Size Types
// ============================================================

typedef hal_u16             hal_size_t;
typedef hal_s16             hal_ssize_t;

// ============================================================
// Bit Manipulation Macros
// ============================================================

#define HAL_BIT(n)          ((hal_u8)(1U << (n)))
#define HAL_BIT0            HAL_BIT(0)
#define HAL_BIT1            HAL_BIT(1)
#define HAL_BIT2            HAL_BIT(2)
#define HAL_BIT3            HAL_BIT(3)
#define HAL_BIT4            HAL_BIT(4)
#define HAL_BIT5            HAL_BIT(5)
#define HAL_BIT6            HAL_BIT(6)
#define HAL_BIT7            HAL_BIT(7)

#define HAL_SET_BIT(var, n)     ((var) |= HAL_BIT(n))
#define HAL_CLEAR_BIT(var, n)   ((var) &= ~HAL_BIT(n))
#define HAL_TOGGLE_BIT(var, n)  ((var) ^= HAL_BIT(n))
#define HAL_CHECK_BIT(var, n)   (((var) & HAL_BIT(n)) != 0)

// ============================================================
// Min/Max/Utility Macros
// ============================================================

#define HAL_MIN(a, b)       (((a) < (b)) ? (a) : (b))
#define HAL_MAX(a, b)       (((a) > (b)) ? (a) : (b))
#define HAL_ABS(x)          (((x) < 0) ? (-(x)) : (x))
#define HAL_CLAMP(x, lo, hi) HAL_MIN(HAL_MAX((x), (lo)), (hi))
#define HAL_ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

// ============================================================
// NULL Definition
// ============================================================

#ifndef HAL_NULL
#define HAL_NULL            ((hal_ptr_t)0)
#endif

// ============================================================
// Compiler-specific type adjustments
// ============================================================

// For compilers with stdint.h support, you can use:
// #include <stdint.h>
// typedef uint8_t   hal_u8;
// typedef int8_t    hal_s8;
// typedef uint16_t  hal_u16;
// typedef int16_t   hal_s16;
// typedef uint32_t  hal_u32;
// typedef int32_t   hal_s32;

// For Keil C51, types may need explicit size verification:
// static_assert(sizeof(hal_u8) == 1, "hal_u8 must be 8 bits");
// static_assert(sizeof(hal_u16) == 2, "hal_u16 must be 16 bits");
// static_assert(sizeof(hal_u32) == 4, "hal_u32 must be 32 bits");

#endif
