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
#ifndef HAL_USE_QUEUE
#define HAL_USE_QUEUE      0
#endif

#ifndef HAL_USE_EVENT
#define HAL_USE_EVENT      0
#endif

#ifndef HAL_USE_SEMAPHORE
#define HAL_USE_SEMAPHORE  0
#endif

#ifndef HAL_USE_MUTEX
#define HAL_USE_MUTEX      1
#endif

#ifndef HAL_USE_SOFTWARE_TIMER
#define HAL_USE_SOFTWARE_TIMER  0
#endif

// Idle task power saving
#ifndef HAL_USE_IDLE_SLEEP
#define HAL_USE_IDLE_SLEEP 0
#endif

// Watchdog support
#ifndef HAL_USE_WDT
#define HAL_USE_WDT        0
#endif

// Stack canary (overflow detection)
#ifndef HAL_USE_STACK_CANARY
#define HAL_USE_STACK_CANARY  0
#endif

// Time slice for round-robin scheduling (in ticks)
// Set to 0 to disable time-slice preemption (pure priority scheduling)
#ifndef HAL_TIME_SLICE
#define HAL_TIME_SLICE  5  // 5 ticks = 50ms @ 100Hz
#endif

#endif
