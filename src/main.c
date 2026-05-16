#include <8052.h>
#include "rtos.h"

#define STACK_SIZE 32

unsigned char __xdata memory_pool[64];
unsigned char __xdata queue_buffer[4];
queue_t __xdata msg_queue;

event_group_t __xdata button_event;
semaphore_t __xdata data_sem;

// Task 1: LED blink (high priority)
void task1_led_blink(void) {
    static unsigned char __xdata led_on = 0;

    P1 = led_on ? 0xFF : 0x00;
    led_on = !led_on;

    task_delay(50);
}

// Task 2: Producer - generates data periodically
void task2_producer(void) {
    static unsigned char __xdata count = 0;

    if (!queue_full(&msg_queue)) {
        queue_send(&msg_queue, count);
        sem_give(&data_sem);

        if (count % 5 == 0) {
            event_group_set(&button_event, 0x01);
        }
        count++;
    }

    task_delay(100);
}

// Task 3: Consumer - processes data when available
void task3_consumer(void) {
    unsigned char data;

    if (sem_take(&data_sem)) {
        if (queue_receive(&msg_queue, &data)) {
            P2 = data;
        }
    }

    event_group_wait(&button_event, 0x01, EVENT_WAIT_ANY);

    task_delay(10);
}

// Task 4: Monitor - reports system status
void task4_monitor(void) {
    static unsigned long __xdata last_tick = 0;
    unsigned long now;

    now = get_tick_count();
    if (now - last_tick >= 500) {
        last_tick = now;
        // Could toggle another LED or send status here
        P3 = (P3 & 0xFE) | ((P3 & 0x01) ^ 0x01);
    }
}

void main() {
    // Initialize RTOS
    rtos_init();
    mem_init(memory_pool, sizeof(memory_pool));

    // Initialize IPC primitives
    queue_init(&msg_queue, queue_buffer, sizeof(queue_buffer));
    event_group_init(&button_event);
    sem_init(&data_sem, 0, 10);

    // Create tasks with different priorities
    task_create(task1_led_blink, PRIORITY_HIGH, STACK_SIZE);
    task_create(task2_producer, PRIORITY_NORMAL, STACK_SIZE);
    task_create(task3_consumer, PRIORITY_NORMAL, STACK_SIZE);
    task_create(task4_monitor, PRIORITY_LOW, STACK_SIZE);

    // Start scheduler (enables Timer0 and global interrupts)
    start_rtos();

    // Should never reach here
    while (1);
}
