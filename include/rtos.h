#ifndef RTOS_H
#define RTOS_H

// RTOS Main Header
// Includes all RTOS modules

#include "rtos/kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

#if HAL_USE_QUEUE
#include "rtos/queue.h"
#endif

#if HAL_USE_EVENT
#include "rtos/event.h"
#endif

#if HAL_USE_SEMAPHORE
#include "rtos/semaphore.h"
#endif

#if HAL_USE_MUTEX
#include "rtos/mutex.h"
#endif

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

#endif
