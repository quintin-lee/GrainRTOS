#include "kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

// Global variables
tcb_t HAL_XDATA task_table[MAX_TASKS];
hal_task_id_t current_task = 0;
hal_u8 num_tasks = 0;
hal_u8 rtos_running = 0;

// Tick processing (called from Timer0 ISR)
static void process_ticks(void) {
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t HAL_XDATA *)HAL_NULL) {
                task_table[i].state = TASK_READY;
            }
        }
    }
}

// Initialize kernel
void kernel_init(void) {
    hal_u8 i;

    for (i = 0; i < MAX_TASKS; i++) {
        task_table[i].id = i;
        task_table[i].state = TASK_DELETED;
        task_table[i].priority = HAL_PRIORITY_IDLE;
        task_table[i].delay_ticks = 0;
        task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        task_table[i].wait_eg_flags = 0;
        task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
        task_table[i].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].stack_size = 0;
        task_table[i].task_func = (task_func_t)HAL_NULL;
    }

    current_task = 0;
    num_tasks = 0;
    rtos_running = 0;
}

// Create task
hal_task_id_t task_create(task_func_t task_func, hal_priority_t priority, hal_size_t stack_size) {
    hal_u8 i;
    hal_u8 HAL_XDATA * stack;

    ENTER_CRITICAL();

    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            break;
        }
    }

    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }

    stack = (hal_u8 HAL_XDATA *)mem_alloc(stack_size);
    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL) {
        EXIT_CRITICAL();
        return HAL_TASK_ID_INVALID;
    }

    for (i = 0; i < stack_size; i++) {
        stack[i] = 0x00;
    }

    task_table[i].stack_ptr = stack + stack_size - 1;
    task_table[i].stack_size = stack_size;
    task_table[i].id = i;
    task_table[i].state = TASK_READY;
    task_table[i].priority = priority;
    task_table[i].delay_ticks = 0;
    task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
    task_table[i].wait_eg_flags = 0;
    task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
    task_table[i].task_func = task_func;

    if (i >= num_tasks) {
        num_tasks = i + 1;
    }

    EXIT_CRITICAL();
    return i;
}

// Suspend task
void task_suspend(hal_task_id_t task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        if (task_table[task_id].state == TASK_RUNNING && task_id == current_task) {
            task_table[task_id].state = TASK_SUSPENDED;
            scheduler();
        } else {
            task_table[task_id].state = TASK_SUSPENDED;
        }
    }
    EXIT_CRITICAL();
}

// Resume task
void task_resume(hal_task_id_t task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        if (task_table[task_id].state == TASK_SUSPENDED) {
            task_table[task_id].state = TASK_READY;
            task_table[task_id].delay_ticks = 0;
            task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        }
    }
    EXIT_CRITICAL();
}

// Delete task
void task_delete(hal_task_id_t task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        if (task_table[task_id].stack_ptr != (hal_u8 HAL_XDATA *)HAL_NULL) {
            mem_free(task_table[task_id].stack_ptr);
        }

        task_table[task_id].state = TASK_DELETED;
        task_table[task_id].task_func = (task_func_t)HAL_NULL;
        task_table[task_id].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[task_id].stack_size = 0;
        task_table[task_id].delay_ticks = 0;
        task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;

        if (task_id == current_task && rtos_running) {
            scheduler();
        }
    }
    EXIT_CRITICAL();
}

// Delay task
void task_delay(hal_tick_t ticks) {
    if (ticks == 0) return;

    ENTER_CRITICAL();
    task_table[current_task].delay_ticks = ticks;
    task_table[current_task].state = TASK_WAITING;
    EXIT_CRITICAL();

    scheduler();
}

// Yield CPU
void task_yield(void) {
    scheduler();
}

// Set task priority
hal_priority_t task_set_priority(hal_task_id_t task_id, hal_priority_t priority) {
    hal_priority_t old_priority;
    if (task_id >= num_tasks || task_table[task_id].task_func == (task_func_t)HAL_NULL) {
        return HAL_PRIORITY_IDLE;
    }
    ENTER_CRITICAL();
    old_priority = task_table[task_id].priority;
    task_table[task_id].priority = priority;
    EXIT_CRITICAL();
    return old_priority;
}

// Priority-based scheduler
void scheduler(void) {
    hal_task_id_t next_task = current_task;
    hal_u8 i;
    hal_priority_t best_priority = task_table[current_task].priority;
    hal_u8 found = 0;

    ENTER_CRITICAL();

    for (i = 0; i < num_tasks; i++) {
        hal_task_id_t candidate = (current_task + 1 + i) % num_tasks;
        if (task_table[candidate].state == TASK_READY) {
            if (task_table[candidate].priority < best_priority) {
                best_priority = task_table[candidate].priority;
                next_task = candidate;
                found = 1;
            }
        }
    }

    if (found && next_task != current_task) {
        task_table[current_task].state = TASK_READY;
        task_table[next_task].state = TASK_RUNNING;

        task_table[current_task].stack_ptr = (hal_u8 HAL_XDATA *)SP;
        SP = (hal_u8)(task_table[next_task].stack_ptr);

        current_task = next_task;
    }

    EXIT_CRITICAL();
}

// Start RTOS
void start_rtos(void) {
    hal_u8 i;

    if (num_tasks == 0) return;

    timer0_init();
    EA = 1;
    rtos_running = 1;

    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY) {
            current_task = i;
            task_table[i].state = TASK_RUNNING;
            break;
        }
    }

    while (rtos_running) {
        for (i = 0; i < num_tasks; i++) {
            if (task_table[i].state == TASK_READY && task_table[i].task_func != (task_func_t)HAL_NULL) {
                current_task = i;
                task_table[i].state = TASK_RUNNING;

                task_table[i].stack_ptr = (hal_u8 HAL_XDATA *)SP;
                task_table[i].task_func();
                task_table[i].state = TASK_READY;

                SP = (hal_u8)(task_table[i].stack_ptr);
                scheduler();
            }
        }

        if (HAL_USE_IDLE_SLEEP) {
            ENTER_IDLE();
        }
    }
}

// Utility functions
hal_u8 get_task_state(hal_task_id_t task_id) {
    hal_u8 state;
    if (task_id >= num_tasks) return TASK_DELETED;
    ENTER_CRITICAL();
    state = task_table[task_id].state;
    EXIT_CRITICAL();
    return state;
}

hal_u8 get_num_tasks(void) {
    return num_tasks;
}
