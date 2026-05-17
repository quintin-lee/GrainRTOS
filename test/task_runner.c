/**
 * @file task_runner.c
 * @brief Host-based task execution engine implementation
 * 
 * Uses setjmp/longjmp to simulate context switching between tasks.
 */

#include "task_runner.h"
#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

#include <stdio.h>
#include <string.h>

/** @brief Execution context for each task */
static task_exec_ctx_t task_exec_ctx[MAX_TASKS];

/** @brief Scheduler jump buffer */
static jmp_buf scheduler_env;

/** @brief Current simulated tick count */
static uint32_t sim_tick = 0;

/** @brief Whether simulation is running */
static int sim_running = 0;

/** @brief Task that requested stop */
static int stop_requested = 0;

/**
 * @brief Get the task runner's execution context array
 */
task_exec_ctx_t *task_runner_get_contexts(void) {
    return task_exec_ctx;
}

/**
 * @brief Get the scheduler jump buffer
 */
jmp_buf *task_runner_get_scheduler_env(void) {
    return &scheduler_env;
}

/**
 * @brief Initialize the task runner
 */
void task_runner_init(void) {
    int i;
    for (i = 0; i < MAX_TASKS; i++) {
        memset(&task_exec_ctx[i], 0, sizeof(task_exec_ctx_t));
    }
    sim_tick = 0;
    sim_running = 0;
    stop_requested = 0;
}

/**
 * @brief Get current simulated tick
 */
uint32_t task_runner_get_tick(void) {
    return sim_tick;
}

/**
 * @brief Check if simulation is running
 */
int task_runner_is_running(void) {
    return sim_running;
}

/**
 * @brief Stop the simulation
 */
void task_runner_stop(void) {
    stop_requested = 1;
}

/**
 * @brief Task yield implementation for host testing
 * 
 * Saves execution point and returns to scheduler.
 */
void task_runner_yield(void) {
    hal_task_id_t tid = current_task;
    
    /* Mark task as ready (not running) */
    if (task_table[tid].state == TASK_RUNNING) {
        task_table[tid].state = TASK_READY;
    }
    
    /* Save current execution point and jump to scheduler */
    if (setjmp(task_exec_ctx[tid].env) == 0) {
        task_exec_ctx[tid].running = 0;
        longjmp(scheduler_env, 1);
    }
    /* Return from longjmp: continue execution */
    task_exec_ctx[tid].running = 1;
}

/**
 * @brief Task delay implementation for host testing
 * 
 * Sets delay ticks and yields to scheduler.
 */
void task_runner_delay(uint32_t ticks) {
    hal_task_id_t tid = current_task;
    
    if (ticks == 0) return;
    
    /* Set delay ticks and mark as waiting */
    task_table[tid].delay_ticks = (hal_tick_t)ticks;
    task_table[tid].state = TASK_WAITING;
    
    /* Save and yield */
    if (setjmp(task_exec_ctx[tid].env) == 0) {
        task_exec_ctx[tid].running = 0;
        longjmp(scheduler_env, 1);
    }
    /* Return from longjmp: continue execution */
    task_exec_ctx[tid].running = 1;
}

/**
 * @brief Execute a single tick (simulates timer ISR)
 */
static void sim_process_tick(void) {
    hal_u8 i;
    
    /* Increment tick counter */
    system_ticks++;
    tick_flag = 1;
    
    /* Process task delays */
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t HAL_XDATA *)HAL_NULL) {
                task_table[i].state = TASK_READY;
            }
        }
    }
    
#if HAL_USE_SOFTWARE_TIMER
    sw_timer_process();
#endif
    
    /* Decrement time slice for current running task */
    if (task_table[current_task].state == TASK_RUNNING && HAL_TIME_SLICE > 0) {
        if (task_table[current_task].time_slice > 0) {
            task_table[current_task].time_slice--;
        }
    }
}

/**
 * @brief Find next task to run
 * 
 * @return Task ID to run, or HAL_TASK_ID_INVALID if none
 */
static hal_task_id_t sim_find_next_task(void) {
    hal_u8 i;
    hal_priority_t best_priority = 0xFF;
    hal_task_id_t best_task = HAL_TASK_ID_INVALID;
    
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY) {
            if (task_table[i].priority < best_priority) {
                best_priority = task_table[i].priority;
                best_task = i;
            }
        }
    }
    
    return best_task;
}

/**
 * @brief Check if there are any runnable tasks
 */
static int has_runnable_tasks(void) {
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY || task_table[i].state == TASK_RUNNING) {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Run the simulation
 */
void task_runner_run(uint32_t max_ticks) {
    uint32_t tick_count = 0;
    
    sim_running = 1;
    stop_requested = 0;
    
    /* Find first task to run */
    hal_task_id_t first_task = sim_find_next_task();
    
    if (first_task == HAL_TASK_ID_INVALID) {
        sim_running = 0;
        return;
    }
    
    /* Set first task as running */
    current_task = first_task;
    task_table[first_task].state = TASK_RUNNING;
    task_table[first_task].time_slice = HAL_TIME_SLICE;
    
    /* Main simulation loop */
    while (tick_count < max_ticks && !stop_requested) {
        /* Save scheduler context */
        int jmp_result = setjmp(scheduler_env);
        
        if (jmp_result == 0) {
            /* First time here: execute current task */
            if (!task_exec_ctx[current_task].initialized) {
                /* First time running this task - save context before calling */
                task_exec_ctx[current_task].initialized = 1;
                task_exec_ctx[current_task].running = 1;
                
                /* Save return point for this task, then call task function */
                if (setjmp(task_exec_ctx[current_task].env) == 0) {
                    /* First entry: call task function */
                    task_table[current_task].task_func();
                    
                    /* Task returned (shouldn't happen for infinite loops) */
                    task_table[current_task].state = TASK_DELETED;
                    task_exec_ctx[current_task].running = 0;
                }
                /* If we get here, we returned from a yield/delay longjmp */
            } else {
                /* Resume from saved point */
                task_exec_ctx[current_task].running = 1;
                longjmp(task_exec_ctx[current_task].env, 1);
            }
        } else {
            /* Returned from task yield/delay */
            if (stop_requested) {
                break;
            }
        }
        
        /* Process tick FIRST (this may wake up delayed tasks) */
        sim_process_tick();
        tick_count++;
        sim_tick = tick_count;
        
        /* If current task is no longer running, find next */
        if (task_table[current_task].state != TASK_RUNNING) {
            hal_task_id_t next = sim_find_next_task();
            if (next == HAL_TASK_ID_INVALID) {
                /* No ready tasks, check if any are waiting */
                if (!has_runnable_tasks()) {
                    break;  /* No more runnable tasks */
                }
                /* Tasks are waiting, continue to next tick */
                continue;
            }
            current_task = next;
            task_table[next].state = TASK_RUNNING;
            task_table[next].time_slice = HAL_TIME_SLICE;
        }
    }
    
    sim_running = 0;
}
