#include "rtos.h"

// Global variables
static tcb_t __xdata task_table[MAX_TASKS];
static unsigned char current_task = 0;
static unsigned char num_tasks = 0;
static unsigned char rtos_running = 0;

// System tick counter
volatile unsigned long system_ticks = 0;
volatile unsigned char tick_flag = 0;

// Memory management
static unsigned char __xdata * mem_pool_start;
static unsigned int mem_pool_size;
static unsigned char __xdata * mem_alloc_ptr;

// Tick processing (called from Timer0 ISR and main loop)
static void process_ticks(void) {
    unsigned char i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t __xdata *)0) {
                task_table[i].state = TASK_READY;
            }
        }
    }
}

// Timer0 ISR - generates system tick at TICK_HZ
void timer0_isr(void) __interrupt 1 {
    // Reload Timer0 for 100Hz tick
    TH0 = 0xDC;
    TL0 = 0x00;

    // Increment system tick counter
    system_ticks++;

    // Set tick flag for deferred processing
    tick_flag = 1;

    // Process task delays
    process_ticks();
}

// Initialize Timer0 for system tick
void timer0_init(void) {
    // Timer0 mode 1: 16-bit timer
    TMOD = (TMOD & 0xF0) | 0x01;

    // Initial reload value for 100Hz
    TH0 = 0xDC;
    TL0 = 0x00;

    // Enable Timer0 interrupt
    ET0 = 1;

    // Start Timer0
    TR0 = 1;
}

// Initialize RTOS
void rtos_init(void) {
    unsigned char i;

    for (i = 0; i < MAX_TASKS; i++) {
        task_table[i].id = i;
        task_table[i].state = TASK_DELETED;
        task_table[i].priority = PRIORITY_IDLE;
        task_table[i].delay_ticks = 0;
        task_table[i].wait_eg = (event_group_t __xdata *)0;
        task_table[i].wait_eg_flags = 0;
        task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
        task_table[i].stack_ptr = (unsigned char __xdata *)0;
        task_table[i].stack_size = 0;
        task_table[i].task_func = (task_func_t)0;
    }

    current_task = 0;
    num_tasks = 0;
    rtos_running = 0;
    system_ticks = 0;
}

// Create task
unsigned char task_create(task_func_t task_func, unsigned char priority, unsigned int stack_size) {
    unsigned char i;
    unsigned char __xdata * stack;

    ENTER_CRITICAL();

    // Find a free slot (deleted or unused)
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)0) {
            break;
        }
    }

    if (i >= MAX_TASKS) {
        EXIT_CRITICAL();
        return 0xFF; // No free slot
    }

    // Allocate stack
    stack = (unsigned char __xdata *)mem_alloc(stack_size);
    if (stack == (unsigned char __xdata *)0) {
        EXIT_CRITICAL();
        return 0xFE; // Memory allocation failed
    }

    // Initialize stack with known pattern for debugging
    for (i = 0; i < stack_size; i++) {
        stack[i] = 0x00;
    }

    // Set initial stack pointer to top of stack
    task_table[i].stack_ptr = stack + stack_size - 1;
    task_table[i].stack_size = stack_size;

    // Initialize TCB
    task_table[i].id = i;
    task_table[i].state = TASK_READY;
    task_table[i].priority = priority;
    task_table[i].delay_ticks = 0;
    task_table[i].wait_eg = (event_group_t __xdata *)0;
    task_table[i].wait_eg_flags = 0;
    task_table[i].wait_eg_mode = EVENT_WAIT_ANY;
    task_table[i].task_func = task_func;

    // Update task count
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
            // Cannot suspend self, yield instead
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
            task_table[task_id].wait_eg = (event_group_t __xdata *)0;
        }
    }
    EXIT_CRITICAL();
}

// Delete task
void task_delete(unsigned char task_id) {
    ENTER_CRITICAL();
    if (task_id < num_tasks && task_table[task_id].task_func != (task_func_t)0) {
        // Free stack memory
        if (task_table[task_id].stack_ptr != (unsigned char __xdata *)0) {
            mem_free(task_table[task_id].stack_ptr);
        }

        // Clear TCB
        task_table[task_id].state = TASK_DELETED;
        task_table[task_id].task_func = (task_func_t)0;
        task_table[task_id].stack_ptr = (unsigned char __xdata *)0;
        task_table[task_id].stack_size = 0;
        task_table[task_id].delay_ticks = 0;
        task_table[task_id].wait_eg = (event_group_t __xdata *)0;

        // If deleting current task, switch to another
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

    // Yield to let scheduler pick another task
    scheduler();
}

// Yield CPU
void task_yield(void) {
    scheduler();
}

// Priority-based scheduler
void scheduler(void) {
    unsigned char next_task = current_task;
    unsigned char i;
    unsigned char best_priority = task_table[current_task].priority;
    unsigned char found = 0;

    ENTER_CRITICAL();

    // Find highest priority ready task (round-robin among equal priority)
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

    // Context switch if different task selected
    if (found && next_task != current_task) {
        task_table[current_task].state = TASK_READY;
        task_table[next_task].state = TASK_RUNNING;

        // Save current SP
        task_table[current_task].stack_ptr = (unsigned char __xdata *)SP;

        // Restore next task's SP
        SP = (unsigned char)(task_table[next_task].stack_ptr);

        current_task = next_task;
    }

    EXIT_CRITICAL();
}

// Start RTOS - main scheduler loop
void start_rtos(void) {
    unsigned char i;

    if (num_tasks == 0) return;

    // Initialize Timer0 for system tick
    timer0_init();

    // Enable global interrupts
    EA = 1;

    rtos_running = 1;

    // Set first ready task as running
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_READY) {
            current_task = i;
            task_table[i].state = TASK_RUNNING;
            break;
        }
    }

    // Main loop - cooperative scheduling with preemptive timer
    while (rtos_running) {
        // Process any tasks that became ready
        for (i = 0; i < num_tasks; i++) {
            if (task_table[i].state == TASK_READY && task_table[i].task_func != (task_func_t)0) {
                current_task = i;
                task_table[i].state = TASK_RUNNING;

                // Save current SP before calling task
                task_table[i].stack_ptr = (unsigned char __xdata *)SP;

                // Execute task (it will return when done or yield)
                task_table[i].task_func();

                // Task returned - mark as ready again
                task_table[i].state = TASK_READY;

                // Restore SP
                SP = (unsigned char)(task_table[i].stack_ptr);

                // Run scheduler to pick next task
                scheduler();
            }
        }

        // If no ready tasks, enter idle
        __asm
            nop
        __endasm;
    }
}

// Memory management - bump allocator
void mem_init(unsigned char __xdata * mem_pool, unsigned int pool_size) {
    mem_pool_start = mem_pool;
    mem_pool_size = pool_size;
    mem_alloc_ptr = mem_pool;
}

void * mem_alloc(unsigned int size) {
    unsigned char __xdata * allocated;

    if (mem_alloc_ptr == (unsigned char __xdata *)0) {
        return (void *)0;
    }

    allocated = mem_alloc_ptr;
    if ((unsigned int)(mem_alloc_ptr - mem_pool_start) + size <= mem_pool_size) {
        mem_alloc_ptr += size;
        return (void __xdata *)allocated;
    }

    return (void *)0;
}

void mem_free(void * ptr) {
    if (ptr == (void *)0) return;
    unsigned char __xdata * p = (unsigned char __xdata *)ptr;

    // Only free if this is the last allocation (bump allocator limitation)
    if (p <= mem_alloc_ptr) {
        mem_alloc_ptr = p;
    }
}

// Queue operations
void queue_init(queue_t __xdata * queue, unsigned char __xdata * buffer, unsigned char size) {
    queue->buffer = buffer;
    queue->size_mask = size - 1;               // For power-of-2 optimization
    queue->front = 0;
    queue->rear = 0;
    queue->count = 0;
    queue->max_count = size;
}

unsigned char queue_send(queue_t __xdata * queue, unsigned char data) {
    unsigned char result;

    ENTER_CRITICAL();
    if (queue->count >= queue->max_count) {
        result = 0; // Queue full
    } else {
        queue->buffer[queue->rear & queue->size_mask] = data;
        queue->rear = (queue->rear + 1) & queue->size_mask;
        queue->count++;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

unsigned char queue_receive(queue_t __xdata * queue, unsigned char * data) {
    unsigned char result;

    ENTER_CRITICAL();
    if (queue->count == 0) {
        result = 0; // Queue empty
    } else {
        *data = queue->buffer[queue->front & queue->size_mask];
        queue->front = (queue->front + 1) & queue->size_mask;
        queue->count--;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

unsigned char queue_empty(queue_t __xdata * queue) {
    return queue->count == 0;
}

unsigned char queue_full(queue_t __xdata * queue) {
    return queue->count >= queue->max_count;
}

unsigned char queue_count(queue_t __xdata * queue) {
    return queue->count;
}

// Event flag group
void event_group_init(event_group_t __xdata * eg) {
    eg->flags = 0;
}

void event_group_set(event_group_t __xdata * eg, unsigned char flags) {
    unsigned char i;

    ENTER_CRITICAL();
    eg->flags |= flags;

    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].wait_eg == eg) {
            unsigned char set = eg->flags & task_table[i].wait_eg_flags;
            unsigned char ok = task_table[i].wait_eg_mode == EVENT_WAIT_ALL ?
                (set == task_table[i].wait_eg_flags) : (set != 0);

            if (ok) {
                eg->flags &= ~set;
                task_table[i].state = TASK_READY;
                task_table[i].wait_eg = (event_group_t __xdata *)0;
            }
        }
    }
    EXIT_CRITICAL();
}

void event_group_clear(event_group_t __xdata * eg, unsigned char flags) {
    ENTER_CRITICAL();
    eg->flags &= ~flags;
    EXIT_CRITICAL();
}

unsigned char event_group_wait(event_group_t __xdata * eg, unsigned char flags, unsigned char wait_all) {
    unsigned char set_flags;
    unsigned char satisfied;

    ENTER_CRITICAL();
    set_flags = eg->flags & flags;
    satisfied = (wait_all == EVENT_WAIT_ALL) ?
        (set_flags == flags) : (set_flags != 0);

    if (satisfied) {
        eg->flags &= ~set_flags;
        EXIT_CRITICAL();
        return set_flags;
    }

    // Block task
    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    EXIT_CRITICAL();

    // Yield to scheduler
    scheduler();

    // After unblocking, return the flags that triggered wakeup
    return eg->flags & flags;
}

// Semaphore
void sem_init(semaphore_t __xdata * sem, unsigned char initial, unsigned char max) {
    sem->count = initial;
    sem->max_count = max;
}

unsigned char sem_take(semaphore_t __xdata * sem) {
    unsigned char result;

    ENTER_CRITICAL();
    if (sem->count > 0) {
        sem->count--;
        result = 1;
    } else {
        result = 0;
    }
    EXIT_CRITICAL();

    return result;
}

unsigned char sem_give(semaphore_t __xdata * sem) {
    unsigned char result;

    ENTER_CRITICAL();
    if (sem->count < sem->max_count) {
        sem->count++;
        result = 1;
    } else {
        result = 0; // Semaphore full
    }
    EXIT_CRITICAL();

    return result;
}

unsigned char sem_count(semaphore_t __xdata * sem) {
    return sem->count;
}

// Utility functions
unsigned long get_tick_count(void) {
    unsigned long ticks;
    ENTER_CRITICAL();
    ticks = system_ticks;
    EXIT_CRITICAL();
    return ticks;
}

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

// Set task priority at runtime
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

// Check stack usage (returns percentage used)
unsigned char check_stack_usage(unsigned char task_id) {
    unsigned int used = 0;
    unsigned int i;
    unsigned char __xdata * stack_base;

    if (task_id >= num_tasks || task_table[task_id].stack_ptr == (unsigned char __xdata *)0) {
        return 0;
    }

    stack_base = task_table[task_id].stack_ptr - task_table[task_id].stack_size + 1;

    // Count bytes that have been modified from canary value
    for (i = 0; i < task_table[task_id].stack_size; i++) {
        if (stack_base[i] != STACK_CANARY) {
            used++;
        }
    }

    return (unsigned char)((used * 100) / task_table[task_id].stack_size);
}

// Queue send with timeout
unsigned char queue_send_timeout(queue_t __xdata * queue, unsigned char data, unsigned char timeout_ticks) {
    while (!queue_send(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

// Queue receive with timeout
unsigned char queue_receive_timeout(queue_t __xdata * queue, unsigned char * data, unsigned char timeout_ticks) {
    while (!queue_receive(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

// Event group wait with timeout
unsigned char event_group_wait_timeout(event_group_t __xdata * eg, unsigned char flags, unsigned char wait_all, unsigned char timeout_ticks) {
    unsigned char set_flags;
    unsigned char satisfied;
    unsigned char timeout = 0;

    ENTER_CRITICAL();
    set_flags = eg->flags & flags;
    satisfied = (wait_all == EVENT_WAIT_ALL) ?
        (set_flags == flags) : (set_flags != 0);

    if (satisfied) {
        eg->flags &= ~set_flags;
        EXIT_CRITICAL();
        return WAIT_OK;
    }

    // Block task
    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    task_table[current_task].delay_ticks = timeout_ticks;
    EXIT_CRITICAL();

    // Yield to scheduler
    scheduler();

    // Check if we timed out
    if (task_table[current_task].delay_ticks == 0 && task_table[current_task].wait_eg == eg) {
        timeout = 1;
        task_table[current_task].wait_eg = (event_group_t __xdata *)0;
    }

    return timeout ? WAIT_TIMEOUT : WAIT_OK;
}

// Semaphore take with timeout
unsigned char sem_take_timeout(semaphore_t __xdata * sem, unsigned char timeout_ticks) {
    while (!sem_take(sem)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}
