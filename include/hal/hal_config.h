#ifndef HAL_CONFIG_H
#define HAL_CONFIG_H

// ============================================================
// HAL Configuration - Chip-specific settings
// ============================================================
// Modify these values for your specific hardware

// System clock frequency (Hz)
#ifndef HAL_FOSC
#define HAL_FOSC 11059200UL
#endif

// System tick frequency (Hz)
#ifndef HAL_TICK_HZ
#define HAL_TICK_HZ 100
#endif

// Maximum tasks
#ifndef HAL_MAX_TASKS
#define HAL_MAX_TASKS 4
#endif

// Memory pool size (bytes)
#ifndef HAL_MEM_POOL_SIZE
#define HAL_MEM_POOL_SIZE 64
#endif

// Stack size per task (bytes)
#ifndef HAL_STACK_SIZE
#define HAL_STACK_SIZE 32
#endif

// Enable/disable features
#define HAL_USE_QUEUE      1
#define HAL_USE_EVENT      1
#define HAL_USE_SEMAPHORE  1

// Idle task power saving
#define HAL_USE_IDLE_SLEEP 0  // Set to 1 to enable PCON idle mode

// Watchdog support
#define HAL_USE_WDT        0  // Set to 1 to enable watchdog feed hook

#endif
