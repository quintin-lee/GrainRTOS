/**
 * @file task_runner.h
 * @brief Host-based task execution engine using setjmp/longjmp
 * 
 * Provides real task execution simulation for host tests.
 * Tasks can call task_delay(), task_yield(), and IPC functions
 * just like on real hardware.
 */

#ifndef TASK_RUNNER_H
#define TASK_RUNNER_H

#include <setjmp.h>
#include <stdint.h>

/** @brief Maximum number of ticks to simulate in one run */
#define TASK_RUNNER_MAX_TICKS 1000

/** @brief Task execution context */
typedef struct {
    jmp_buf env;              /**< Saved execution point */
    int initialized;          /**< Whether task has been started */
    int running;              /**< Whether task is currently running */
} task_exec_ctx_t;

/**
 * @brief Initialize the task runner
 * 
 * Must be called before running any tasks.
 */
void task_runner_init(void);

/**
 * @brief Run the RTOS simulation for a specified number of ticks
 * 
 * This function simulates the RTOS scheduler and tick interrupt.
 * Tasks are executed and can call task_delay(), task_yield(), etc.
 * 
 * @param max_ticks Maximum number of ticks to simulate
 * 
 * @note The simulation stops when:
 *       - max_ticks is reached
 *       - All tasks are deleted or suspended
 *       - A task calls task_runner_stop()
 */
void task_runner_run(uint32_t max_ticks);

/**
 * @brief Stop the running simulation
 * 
 * Called from within a task to stop the simulation early.
 */
void task_runner_stop(void);

/**
 * @brief Get the current simulated tick count
 * 
 * @return Current tick count
 */
uint32_t task_runner_get_tick(void);

/**
 * @brief Check if the simulation is running
 * 
 * @return 1 if running, 0 if stopped
 */
int task_runner_is_running(void);

/**
 * @brief Task yield implementation for host testing
 * 
 * Saves current execution point and returns to scheduler.
 * This is called internally when task_yield() is invoked.
 */
void task_runner_yield(void);

/**
 * @brief Task delay implementation for host testing
 * 
 * Sets delay ticks and yields to scheduler.
 * This is called internally when task_delay() is invoked.
 * 
 * @param ticks Number of ticks to delay
 */
void task_runner_delay(uint32_t ticks);

/**
 * @brief Get the task runner's execution context array
 * 
 * Used by the scheduler to access task contexts.
 */
task_exec_ctx_t *task_runner_get_contexts(void);

/**
 * @brief Get the scheduler jump buffer
 * 
 * Used by yield/delay to return to the scheduler.
 */
jmp_buf *task_runner_get_scheduler_env(void);

#endif /* TASK_RUNNER_H */
