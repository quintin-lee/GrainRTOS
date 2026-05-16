#include "kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"

// Global variables
tcb_t HAL_XDATA task_table[MAX_TASKS];
hal_task_id_t current_task = 0;
hal_u8 num_tasks = 0;
hal_u8 rtos_running = 0;

// Initialize kernel
void kernel_init(void) {
    hal_u8 i;

    for (i = 0; i < MAX_TASKS; i++) {
        task_table[i].id = i;
        task_table[i].state = TASK_DELETED;
        task_table[i].priority = HAL_PRIORITY_IDLE;
        task_table[i].delay_ticks = 0;
        task_table[i].time_slice = HAL_TIME_SLICE;
        task_table[i].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        task_table[i].wait_eg_flags = 0;
        task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
        task_table[i].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[i].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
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

#ifdef HAL_USE_STACK_CANARY
    mem_init_stack_canary(stack, stack_size);
#endif

    // Initialize stack with context frame
    hal_context_init_stack(stack, stack_size, task_func);

    // Store original allocation pointer for mem_free
    task_table[i].stack_base = stack;

    // Set stack pointer to the initialized position
    // The frame pushes 13 bytes, so SP should point to the last item
    task_table[i].stack_ptr = stack + stack_size - 1 - 12;  // 13 bytes pushed (indices 0-12)
    task_table[i].stack_size = stack_size;
    task_table[i].id = i;
    task_table[i].state = TASK_READY;
    task_table[i].priority = priority;
    task_table[i].delay_ticks = 0;
    task_table[i].time_slice = HAL_TIME_SLICE;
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
            // Trigger context switch via scheduler
            task_yield();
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
            task_table[task_id].time_slice = HAL_TIME_SLICE;
            task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;
        }
    }
    EXIT_CRITICAL();
}

// Delete task
void task_delete(hal_task_id_t task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)HAL_NULL) {
        if (task_table[task_id].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL) {
            mem_free(task_table[task_id].stack_base);
        }

        task_table[task_id].state = TASK_DELETED;
        task_table[task_id].task_func = (task_func_t)HAL_NULL;
        task_table[task_id].stack_ptr = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[task_id].stack_base = (hal_u8 HAL_XDATA *)HAL_NULL;
        task_table[task_id].stack_size = 0;
        task_table[task_id].delay_ticks = 0;
        task_table[task_id].wait_eg = (event_group_t HAL_XDATA *)HAL_NULL;

        if (task_id == current_task && rtos_running) {
            task_yield();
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

    task_yield();
}

// Yield CPU (tr preemptive context switch)
void task_yield(void) {
    // Save current context
    hal_context_save();
    // Switch to next task
    hal_context_switch();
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

// Priority-based scheduler with time-slice round-robin (called from ISR context)
void scheduler(void) {
    hal_task_id_t next_task = current_task;
    hal_u8 i;
    hal_priority_t best_priority = task_table[current_task].priority;
    hal_u8 found = 0;

    // Decrement time slice for current task
    if (task_table[current_task].state == TASK_RUNNING && HAL_TIME_SLICE > 0) {
        if (task_table[current_task].time_slice > 0) {
            task_table[current_task].time_slice--;
        }
    }

    // Find highest priority ready task
    // If time slice expired, look for next ready task (even same priority)
    // If time slice not expired, only look for higher priority tasks
    for (i = 0; i < num_tasks; i++) {
        hal_task_id_t candidate = (current_task + 1 + i) % num_tasks;
        if (task_table[candidate].state == TASK_READY) {
            hal_u8 should_switch = 0;
            
            if (task_table[candidate].priority < best_priority) {
                // Higher priority task found
                should_switch = 1;
            } else if (task_table[candidate].priority == best_priority && 
                       task_table[current_task].time_slice == 0) {
                // Same priority but time slice expired (round-robin)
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

    // Switch to next task if found
    if (found && next_task != current_task) {
        // Only mark current task as READY if it's actually RUNNING
        if (task_table[current_task].state == TASK_RUNNING) {
            task_table[current_task].state = TASK_READY;
        }
        task_table[next_task].state = TASK_RUNNING;
        task_table[next_task].time_slice = HAL_TIME_SLICE;  // Reset time slice
        current_task = next_task;
    }
}

// Start RTOS (preemptive mode)
// Not available in host testing (use host_test_tick/scheduler simulation instead)
#ifndef HOST_TEST
void start_rtos(void) {
    hal_u8 i;

    if (num_tasks == 0) return;

    // Initialize timer for system tick (enables preemptive interrupts)
#if defined(__SDCC) || defined(SDCC)
    // 8051: Use Timer0
    timer0_init();
    EA = 1;  // Enable global interrupts (8051)
#else
    // STM32: Use SysTick
    hal_timer_init();
    __asm volatile("cpsie i");  // Enable global interrupts (Cortex-M)
#endif

    rtos_running = 1;

    // Set first ready task as running
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY) {
            current_task = i;
            task_table[i].state = TASK_RUNNING;
            task_table[i].time_slice = HAL_TIME_SLICE;
            break;
        }
    }

#if defined(__SDCC) || defined(SDCC)
    // 8051: Load first task's stack and jump to it
    SP = (hal_u8)(task_table[current_task].stack_ptr);
    hal_context_restore();
#else
    // STM32: Set PSP to first task's stack and start
    __asm volatile(
        "msr psp, %0\n"
        "movs r0, #2\n"
        "msr control, r0\n"
        "isb\n"
        :
        : "r" (task_table[current_task].stack_ptr)
        : "r0"
    );
#endif

    // Should never reach here (context_restore jumps to first task)
    while (rtos_running) {
        if (HAL_USE_IDLE_SLEEP) {
            ENTER_IDLE();
        }
    }
}
#else
void start_rtos(void) {
    // Host testing: start_rtos is not used; scheduler is driven manually
    rtos_running = 1;
}
#endif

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
