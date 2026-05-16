#ifndef KERNEL_H
#define KERNEL_H

#include <8052.h>

// Task states
#define TASK_READY     0
#define TASK_RUNNING   1
#define TASK_WAITING   2
#define TASK_SUSPENDED 3
#define TASK_DELETED   4

// Task priorities (lower number = higher priority)
#define PRIORITY_HIGH   0
#define PRIORITY_NORMAL 1
#define PRIORITY_LOW    2
#define PRIORITY_IDLE   3

// Event wait modes
#define EVENT_WAIT_ANY 0
#define EVENT_WAIT_ALL 1

// Maximum tasks
#define MAX_TASKS 4

// Critical section macros
#define ENTER_CRITICAL()  EA = 0
#define EXIT_CRITICAL()   EA = 1

// Power saving macros
#define ENTER_IDLE()      PCON |= 0x01
#define FEED_WDT()

// Event flag group (forward compatible with event.h)
typedef struct {
    unsigned char flags;
} event_group_t;

// Semaphore (forward compatible with semaphore.h)
typedef struct {
    unsigned char count;
    unsigned char max_count;
} semaphore_t;

// Function pointer type for tasks
typedef void (*task_func_t)(void);

// Task control block (TCB)
typedef struct {
    unsigned char id;
    unsigned char state;
    unsigned char priority;
    unsigned char delay_ticks;
    event_group_t __xdata * wait_eg;
    unsigned char wait_eg_flags;
    unsigned char wait_eg_mode;
    unsigned char __xdata * stack_ptr;
    unsigned int stack_size;
    task_func_t task_func;
} tcb_t;

// Kernel functions
void kernel_init(void);
unsigned char task_create(task_func_t task_func, unsigned char priority, unsigned int stack_size);
void task_suspend(unsigned char task_id);
void task_resume(unsigned char task_id);
void task_delete(unsigned char task_id);
void task_delay(unsigned char ticks);
void task_yield(void);
unsigned char task_set_priority(unsigned char task_id, unsigned char priority);
void scheduler(void);
void start_rtos(void);

// Utility functions
unsigned char get_task_state(unsigned char task_id);
unsigned char get_num_tasks(void);

// Internal access (for other modules)
extern tcb_t __xdata task_table[MAX_TASKS];
extern unsigned char current_task;
extern unsigned char num_tasks;
extern unsigned char rtos_running;

#endif
