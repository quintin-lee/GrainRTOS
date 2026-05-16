#include "kernel.h"
#include "rtos/event.h"

// Initialize event group
void event_group_init(event_group_t HAL_XDATA * eg) {
    eg->flags = 0;
}

// Set event flags
void event_group_set(event_group_t HAL_XDATA * eg, unsigned char flags) {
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
                task_table[i].wait_eg = (event_group_t HAL_XDATA *)0;
            }
        }
    }
    EXIT_CRITICAL();
}

// Clear event flags
void event_group_clear(event_group_t HAL_XDATA * eg, unsigned char flags) {
    ENTER_CRITICAL();
    eg->flags &= ~flags;
    EXIT_CRITICAL();
}

// Wait for event flags
unsigned char event_group_wait(event_group_t HAL_XDATA * eg, unsigned char flags, unsigned char wait_all) {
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

    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    EXIT_CRITICAL();

    scheduler();

    return eg->flags & flags;
}

// Wait for event flags with timeout
unsigned char event_group_wait_timeout(event_group_t HAL_XDATA * eg, unsigned char flags, unsigned char wait_all, unsigned char timeout_ticks) {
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

    task_table[current_task].wait_eg = eg;
    task_table[current_task].wait_eg_flags = flags;
    task_table[current_task].wait_eg_mode = wait_all;
    task_table[current_task].state = TASK_WAITING;
    task_table[current_task].delay_ticks = timeout_ticks;
    EXIT_CRITICAL();

    scheduler();

    if (task_table[current_task].delay_ticks == 0 && task_table[current_task].wait_eg == eg) {
        timeout = 1;
        task_table[current_task].wait_eg = (event_group_t HAL_XDATA *)0;
    }

    return timeout ? WAIT_TIMEOUT : WAIT_OK;
}
