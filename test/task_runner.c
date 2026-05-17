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
    
    /* Save current execution point */
    if (setjmp(task_exec_ctx[tid].env) == 0) {
        /* First call: we just saved, now jump to scheduler */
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
 * @brief Find next task to run using scheduler logic
 * 
 * @return Task ID to run, or HAL_TASK_ID_INVALID if none
 */
static hal_task_id_t sim_find_next_task(void) {
    hal_task_id_t next_task = current_task;
    hal_u8 i;
    hal_priority_t best_priority = task_table[current_task].priority;
    hal_u8 found = 0;
    
    /* Search for higher priority or same priority with expired time slice */
    for (i = 0; i < num_tasks; i++) {
        hal_task_id_t candidate = (current_task + 1 + i) % num_tasks;
        if (task_table[candidate].state == TASK_READY) {
            hal_u8 should_switch = 0;
            
            if (task_table[candidate].priority < best_priority) {
                should_switch = 1;
            } else if (task_table[candidate].priority == best_priority && 
                       task_table[current_task].time_slice == 0) {
                should_switch = 1;
            }
            
            if (should_switch) {
                best_priority = task_table[candidate].priority;
                next_task = candidate;
                found = 1;
                break;
            }
        }
    }
    
    if (found && next_task != current_task) {
        if (task_table[current_task].state == TASK_RUNNING) {
            task_table[current_task].state = TASK_READY;
        }
        task_table[next_task].state = TASK_RUNNING;
        task_table[next_task].time_slice = HAL_TIME_SLICE;
        return next_task;
    }
    
    return HAL_TASK_ID_INVALID;
}

/**
 * @brief Run the simulation
 */
void task_runner_run(uint32_t max_ticks) {
    uint32_t tick_count = 0;
    
    sim_running = 1;
    stop_requested = 0;
    
    /* Find first task to run */
    hal_task_id_t first_task = HAL_TASK_ID_INVALID;
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY) {
            first_task = i;
            break;
        }
    }
    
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
        /* Check if current task is still runnable */
        if (task_table[current_task].state != TASK_RUNNING) {
            /* Find next task */
            hal_task_id_t next = sim_find_next_task();
            if (next == HAL_TASK_ID_INVALID) {
                break;  /* No more runnable tasks */
            }
            current_task = next;
        }
        
        /* Save scheduler context - THIS MUST BE INSIDE THE LOOP */
        int jmp_result = setjmp(scheduler_env);
        
        if (jmp_result == 0) {
            /* First time here: execute current task */
            if (!task_exec_ctx[current_task].initialized) {
                /* First time running this task */
                task_exec_ctx[current_task].initialized = 1;
                task_exec_ctx[current_task].running = 1;
                
                /* Call task function directly */
                task_table[current_task].task_func();
                
                /* Task returned (shouldn't happen for infinite loops) */
                task_table[current_task].state = TASK_DELETED;
                task_exec_ctx[current_task].running = 0;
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
        
        /* Process tick */
        sim_process_tick();
        tick_count++;
        sim_tick = tick_count;
    }
    
    sim_running = 0;
}
