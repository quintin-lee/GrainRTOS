#include <8052.h>
#include "rtos.h"

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
mutex_t HAL_XDATA shared_data_mutex;
static hal_u8 HAL_XDATA shared_counter = 0;

void task1_led_blink(void) {
    while (1) {
        P1 ^= 0x01;
        task_delay(50);
    }
}

void task2_producer(void) {
    while (1) {
        if (mutex_take(&shared_data_mutex)) {
            shared_counter++;
            mutex_give(&shared_data_mutex);
        }
        task_delay(100);
    }
}

void task3_consumer(void) {
    hal_u8 local_count;
    while (1) {
        if (mutex_take(&shared_data_mutex)) {
            local_count = shared_counter;
            mutex_give(&shared_data_mutex);
            P2 = local_count;
        }
        task_delay(10);
    }
}

void main() {
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
    mutex_init(&shared_data_mutex);

    task_create(task1_led_blink, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task2_producer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task3_consumer, HAL_PRIORITY_LOW, APP_STACK_SIZE);

    start_rtos();
    while (1);
}
