/**
 * @file rtos.h
 * @brief RTOS 主入口头文件
 * 
 * 实时操作系统 (RTOS) 的统一入口头文件，包含所有核心模块的定义。
 * 通过条件编译宏按需包含各模块，支持灵活的功能裁剪。
 * 
 * @module kernel        内核调度器（始终包含）
 * @module timer         硬件定时器驱动（始终包含）
 * @module memory        内存管理器（始终包含）
 * @module queue         消息队列（需 HAL_USE_QUEUE）
 * @module event         事件标志组（需 HAL_USE_EVENT）
 * @module semaphore     信号量（需 HAL_USE_SEMAPHORE）
 * @module mutex         互斥锁（需 HAL_USE_MUTEX）
 * @module software_timer 软件定时器（需 HAL_USE_SOFTWARE_TIMER）
 * 
 * @note 各模块的使能宏需在 hal_config.h 中配置
 * @author RTOS Team
 * @date 2026
 */

#ifndef RTOS_H
#define RTOS_H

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

#endif /* RTOS_H */
