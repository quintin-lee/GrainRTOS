#include <8052.h>
#include "rtos.h"

// Application configuration
#define APP_STACK_SIZE HAL_STACK_SIZE

// Global resources
hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
hal_u8 HAL_XDATA queue_buffer[4];
queue_t HAL_XDATA msg_queue;

event_group_t HAL_XDATA button_event;
semaphore_t HAL_XDATA data_sem;

// Task 1: LED blink using GPIO helpers (high priority)
void task1_led_blink(void) {
    while (1) {
        LED_TOGGLE(P1, 0);
        task_delay(50);
    }
}

// Task 2: Producer - generates data periodically
void task2_producer(void) {
    static hal_u8 HAL_XDATA count = 0;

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
    hal_u8 data;

    if (sem_take(&data_sem)) {
        if (queue_receive(&msg_queue, &data)) {
            // Output data to port using GPIO helper
            GPIO_PORT_SET(P2, data);
        }
    }

    event_group_wait(&button_event, 0x01, EVENT_WAIT_ANY);

    task_delay(10);
}

// Task 4: Monitor - reports system status
void task4_monitor(void) {
    static hal_tick_count_t HAL_XDATA last_tick = 0;
    hal_tick_count_t now;

    now = get_tick_count();
    if (now - last_tick >= 500) {
        last_tick = now;
        // Toggle status LED on P3.0
        LED_TOGGLE(P3, 0);
    }
}

void main() {
    // Initialize kernel
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));

    // Initialize GPIO (set initial LED states)
    GPIO_PORT_SET(P1, 0x00);
    GPIO_PORT_SET(P2, 0x00);
    GPIO_PORT_SET(P3, 0x00);

    // Initialize IPC primitives
    queue_init(&msg_queue, queue_buffer, sizeof(queue_buffer));
    event_group_init(&button_event);
    sem_init(&data_sem, 0, 10);

    // Create tasks
    task_create(task1_led_blink, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task2_producer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task3_consumer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task4_monitor, HAL_PRIORITY_LOW, APP_STACK_SIZE);

    // Start scheduler
    start_rtos();

    while (1);
}
