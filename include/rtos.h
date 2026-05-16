#ifndef RTOS_H
#define RTOS_H

#include <8052.h>

// System clock frequency
#ifndef FOSC
#define FOSC 11059200UL
#endif

// System tick frequency (Hz)
#define TICK_HZ 100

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

// Wait result codes
#define WAIT_OK        0
#define WAIT_TIMEOUT   1
#define WAIT_DELETED   2

// Maximum tasks
#define MAX_TASKS 4

// Stack canary value for overflow detection
#define STACK_CANARY 0xA5

// Critical section macros
#define ENTER_CRITICAL()  EA = 0
#define EXIT_CRITICAL()   EA = 1

// Power saving macros
#define ENTER_IDLE()      PCON |= 0x01  // Set IDL bit
#define FEED_WDT()        // Add watchdog feed if enabled

// Event flag group
typedef struct {
    unsigned char flags;
} event_group_t;

// Function pointer type for tasks
typedef void (*task_func_t)(void);

// Task control block (TCB) - optimized for minimal xdata usage
typedef struct {
    unsigned char id;                      // 1B task ID
    unsigned char state;                   // 1B task state
    unsigned char priority;                // 1B priority
    unsigned char delay_ticks;             // 1B delay ticks (max 255)
    event_group_t __xdata * wait_eg;       // 2B event group pointer
    unsigned char wait_eg_flags;           // 1B wait flags mask
    unsigned char wait_eg_mode;            // 1B wait mode
    unsigned char __xdata * stack_ptr;     // 2B stack pointer
    unsigned int stack_size;               // 2B stack size
    task_func_t task_func;                 // 2B task function pointer
} tcb_t;                                   // Total: 15 bytes

// Message queue - optimized for power-of-2 sizes
typedef struct {
    unsigned char __xdata * buffer;
    unsigned char size_mask;               // size - 1 (for power-of-2 sizes)
    unsigned char front;
    unsigned char rear;
    unsigned char count;
    unsigned char max_count;
} queue_t;

// Semaphore
typedef struct {
    unsigned char count;
    unsigned char max_count;
} semaphore_t;

// Kernel functions
void rtos_init(void);
unsigned char task_create(task_func_t task_func, unsigned char priority, unsigned int stack_size);
void task_suspend(unsigned char task_id);
void task_resume(unsigned char task_id);
void task_delete(unsigned char task_id);
void task_delay(unsigned char ticks);
void task_yield(void);
unsigned char task_set_priority(unsigned char task_id, unsigned char priority);
void scheduler(void);
void start_rtos(void);

// Timer0 / system tick
void timer0_init(void);
extern volatile unsigned long system_ticks;
extern volatile unsigned char tick_flag;

// Memory management
void mem_init(unsigned char __xdata * mem_pool, unsigned int pool_size);
void * mem_alloc(unsigned int size);
void mem_free(void * ptr);

// Queue (message passing)
void queue_init(queue_t __xdata * queue, unsigned char __xdata * buffer, unsigned char size);
unsigned char queue_send(queue_t __xdata * queue, unsigned char data);
unsigned char queue_receive(queue_t __xdata * queue, unsigned char * data);
unsigned char queue_send_timeout(queue_t __xdata * queue, unsigned char data, unsigned char timeout_ticks);
unsigned char queue_receive_timeout(queue_t __xdata * queue, unsigned char * data, unsigned char timeout_ticks);
unsigned char queue_empty(queue_t __xdata * queue);
unsigned char queue_full(queue_t __xdata * queue);
unsigned char queue_count(queue_t __xdata * queue);

// Event flag group
void event_group_init(event_group_t __xdata * eg);
void event_group_set(event_group_t __xdata * eg, unsigned char flags);
void event_group_clear(event_group_t __xdata * eg, unsigned char flags);
unsigned char event_group_wait(event_group_t __xdata * eg, unsigned char flags, unsigned char wait_all);
unsigned char event_group_wait_timeout(event_group_t __xdata * eg, unsigned char flags, unsigned char wait_all, unsigned char timeout_ticks);

// Semaphore
void sem_init(semaphore_t __xdata * sem, unsigned char initial, unsigned char max);
unsigned char sem_take(semaphore_t __xdata * sem);
unsigned char sem_give(semaphore_t __xdata * sem);
unsigned char sem_take_timeout(semaphore_t __xdata * sem, unsigned char timeout_ticks);
unsigned char sem_count(semaphore_t __xdata * sem);

// Utility
unsigned long get_tick_count(void);
unsigned char get_task_state(unsigned char task_id);
unsigned char get_num_tasks(void);
unsigned char check_stack_usage(unsigned char task_id);

#endif
