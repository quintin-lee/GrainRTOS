#ifndef KERNEL_H
#define KERNEL_H

#include "hal/hal.h"

// Task states
#define TASK_READY     0
#define TASK_RUNNING   1
#define TASK_WAITING   2
#define TASK_SUSPENDED 3
#define TASK_DELETED   4

// Event wait modes
#define EVENT_WAIT_ANY 0
#define EVENT_WAIT_ALL 1

// Maximum tasks (from HAL config)
#define MAX_TASKS HAL_MAX_TASKS

// Critical section macros (use HAL)
#define ENTER_CRITICAL()  hal_enter_critical()
#define EXIT_CRITICAL()   hal_exit_critical()

// Power saving macros (use HAL)
#define ENTER_IDLE()      hal_enter_idle()
#define FEED_WDT()        hal_wdt_feed()

// Event flag group
typedef struct {
    hal_u8 flags;
} event_group_t;

// Semaphore
typedef struct {
    hal_u8 count;
    hal_u8 max_count;
} semaphore_t;

// Function pointer type for tasks
typedef hal_func_ptr_t task_func_t;

// Task control block (TCB)
typedef struct {
    hal_task_id_t id;
    hal_u8 state;
    hal_priority_t priority;
    hal_tick_t delay_ticks;
    hal_tick_t time_slice;       // Remaining time slice for round-robin
    event_group_t HAL_XDATA * wait_eg;
    hal_u8 wait_eg_flags;
    hal_u8 wait_eg_mode;
    hal_u8 HAL_XDATA * stack_ptr;
    hal_u8 HAL_XDATA * stack_base;
    hal_size_t stack_size;
    task_func_t task_func;
} tcb_t;

// Kernel functions
void kernel_init(void);
hal_task_id_t task_create(task_func_t task_func, hal_priority_t priority, hal_size_t stack_size);
void task_suspend(hal_task_id_t task_id);
void task_resume(hal_task_id_t task_id);
void task_delete(hal_task_id_t task_id);
void task_delay(hal_tick_t ticks);
void task_yield(void);
hal_priority_t task_set_priority(hal_task_id_t task_id, hal_priority_t priority);
void scheduler(void);
void start_rtos(void);

// Utility functions
hal_u8 get_task_state(hal_task_id_t task_id);
hal_u8 get_num_tasks(void);

// Internal access (for other modules)
extern tcb_t HAL_XDATA task_table[MAX_TASKS];
extern hal_task_id_t current_task;
extern hal_u8 num_tasks;
extern hal_u8 rtos_running;

// Context switch functions
void context_save(void);
void context_restore(void);
void context_switch(void);
void context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, task_func_t task_func);

#endif
