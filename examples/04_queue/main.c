// ============================================================
// Example 04: Message Queue
// ============================================================
// Demonstrates:
// - Queue initialization
// - Producer/Consumer pattern
// - Queue full/empty handling
// Note: Requires HAL_USE_QUEUE = 1

#if defined(__SDCC) || defined(SDCC)
#include <8052.h>
#else
#if defined(STM32F407xx)
#include "stm32f4xx_hal.h"
#else
#include "stm32f1xx_hal.h"
#endif
void SystemClock_Config(void);
#endif
#include "rtos.h"

#if !HAL_USE_QUEUE
#error "Example 04 requires HAL_USE_QUEUE=1 (use ./scripts/kconfig.sh apply 8051_ipc)"
#endif

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
hal_u8 HAL_XDATA queue_buffer[8];  // Must be power of 2
queue_t HAL_XDATA msg_queue;

void task_producer(void) {
    hal_u8 count = 0;
    
    while (1) {
        if (!queue_full(&msg_queue)) {
            queue_send(&msg_queue, count);
            count++;
        }
        task_delay(20);
    }
}

void task_consumer(void) {
    hal_u8 data;
    
    while (1) {
        if (!queue_empty(&msg_queue)) {
            if (queue_receive(&msg_queue, &data)) {
                // Process received data
#if defined(__SDCC) || defined(SDCC)
                P2 = data;  // Output to port
#else
                (void)data;
#endif
            }
        }
        task_delay(10);
    }
}

#if defined(__SDCC) || defined(SDCC)
void main() {
#else
int main(void) {
    HAL_Init();
    SystemClock_Config();
#endif

    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
    queue_init(&msg_queue, queue_buffer, sizeof(queue_buffer));

    task_create(task_producer, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task_consumer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);

    start_rtos();
    while (1);
}

#if !defined(__SDCC) && !defined(SDCC)
void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef ClockInitStruct = {0};
    
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
#if defined(STM32F407xx)
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;  // 168MHz
    RCC_OscInitStruct.PLL.PLLQ = 7;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    ClockInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    ClockInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    ClockInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    ClockInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    ClockInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
    HAL_RCC_ClockConfig(&ClockInitStruct, FLASH_LATENCY_5);
#else
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;  // 72MHz
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    ClockInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    ClockInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    ClockInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    ClockInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    ClockInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&ClockInitStruct, FLASH_LATENCY_2);
#endif
}
#endif
