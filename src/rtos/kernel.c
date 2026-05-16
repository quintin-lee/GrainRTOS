#include "kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

// Global variables
tcb_t HAL_XDATA task_table[MAX_TASKS];
unsigned char current_task = 0;
unsigned char num_tasks = 0;
unsigned char rtos_running = 0;

// Tick processing (called from Timer0 ISR)
static void process_ticks(void) {
    unsigned char i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t HAL_XDATA *)0) {
                task_table[i].state = TASK_READY;
            }
        }
    }
}

// Initialize kernel
void kernel_init(void) {
    unsigned char i;

    for (i = 0; i < MAX_TASKS; i++) {
        task_table[i].id = i;
        task_table[i].state = TASK_DELETED;
        task_table[i].priority = PRIORITY_IDLE;
        task_table[i].delay_ticks = 0;
        task_table[i].wait_eg = (event_group_t HAL_XDATA *)0;
        task_table[i].wait_eg_flags = 0;
        task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
        task_table[i].stack_ptr = (unsigned char HAL_XDATA *)0;
        task_table[i].stack_size = 0;
        task_table[i].task_func = (task_func_t)0;
    }

    current_task = 0;
    num_tasks = 0;
    rtos_running = 0;
}

// Create task
unsigned char task_create(task_func_t task_func, unsigned char priority, unsigned int stack_size) {
    unsigned char i;
    unsigned char HAL_XDATA * stack;

    ENTER_CRITICAL();

    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)0) {
            break;
        }
    }

    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return 0xFF;
    }

    stack = (unsigned char HAL_XDATA *)mem_alloc(stack_size);
    if (stack == (unsigned char HAL_XDATA *)0) {
        EXIT_CRITICAL();
        return 0xFE;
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
    task_table[i].wait_eg = (event_group_t HAL_XDATA *)0;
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
void task_suspend(unsigned char task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)0) {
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
void task_resume(unsigned char task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)0) {
        if (task_table[task_id].state == TASK_SUSPENDED) {
            task_table[task_id].state = TASK_READY;
            task_table[task_id].delay_ticks = 0;
            task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)0;
        }
    }
    EXIT_CRITICAL();
}

// Delete task
void task_delete(unsigned char task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)0) {
        if (task_table[task_id].stack_ptr != (unsigned char HAL_XDATA *)0) {
            mem_free(task_table[task_id].stack_ptr);
        }

        task_table[task_id].state = TASK_DELETED;
        task_table[task_id].task_func = (task_func_t)0;
        task_table[task_id].stack_ptr = (unsigned char HAL_XDATA *)0;
        task_table[task_id].stack_size = 0;
        task_table[task_id].delay_ticks = 0;
        task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)0;

        if (task_id == current_task && rtos_running) {
            scheduler();
        }
    }
    EXIT_CRITICAL();
}

// Delay task
void task_delay(unsigned char ticks) {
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
unsigned char task_set_priority(unsigned char task_id, unsigned char priority) {
    unsigned char old_priority;
    if (task_id >= num_tasks || task_table[task_id].task_func == (task_func_t)0) {
        return 0xFF;
    }
    ENTER_CRITICAL();
    old_priority = task_table[task_id].priority;
    task_table[task_id].priority = priority;
    EXIT_CRITICAL();
    return old_priority;
}

// Priority-based scheduler
void scheduler(void) {
    unsigned char next_task = current_task;
    unsigned char i;
    unsigned char best_priority = task_table[current_task].priority;
    unsigned char found = 0;

    ENTER_CRITICAL();

    for (i = 0; i < num_tasks; i++) {
        unsigned char candidate = (current_task + 1 + i) % num_tasks;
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

        task_table[current_task].stack_ptr = (unsigned char HAL_XDATA *)SP;
        SP = (unsigned char)(task_table[next_task].stack_ptr);

        current_task = next_task;
    }

    EXIT_CRITICAL();
}

// Start RTOS
void start_rtos(void) {
    unsigned char i;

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
            if (task_table[i].state == TASK_READY && task_table[i].task_func != (task_func_t)0) {
                current_task = i;
                task_table[i].state = TASK_RUNNING;

                task_table[i].stack_ptr = (unsigned char HAL_XDATA *)SP;
                task_table[i].task_func();
                task_table[i].state = TASK_READY;

                SP = (unsigned char)(task_table[i].stack_ptr);
                scheduler();
            }
        }

        if (HAL_USE_IDLE_SLEEP) {
            ENTER_IDLE();
        }
    }
}

// Utility functions
unsigned char get_task_state(unsigned char task_id) {
    unsigned char state;
    if (task_id >= num_tasks) return TASK_DELETED;
    ENTER_CRITICAL();
    state = task_table[task_id].state;
    EXIT_CRITICAL();
    return state;
}

unsigned char get_num_tasks(void) {
    return num_tasks;
}
