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
#define HAL_USE_QUEUE      0  // Set to 1 to enable message queue
#define HAL_USE_EVENT      0  // Set to 1 to enable event groups
#define HAL_USE_SEMAPHORE  0  // Set to 1 to enable semaphores
#define HAL_USE_MUTEX      1  // Set to 1 to enable mutex with priority inheritance
#define HAL_USE_SOFTWARE_TIMER  0  // Set to 1 to enable software timers (requires extra Flash)

// Idle task power saving
#define HAL_USE_IDLE_SLEEP 0  // Set to 1 to enable PCON idle mode

// Watchdog support
#define HAL_USE_WDT        0  // Set to 1 to enable watchdog feed hook

// Stack canary (overflow detection)
#define HAL_USE_STACK_CANARY  0  // Set to 1 to enable stack overflow detection

#endif
