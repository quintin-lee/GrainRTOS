// ============================================================
// Example 06: Semaphore
// ============================================================
// Demonstrates:
// - Counting semaphore initialization
// - Semaphore take/give
// - Resource pool management
// Note: Requires HAL_USE_SEMAPHORE = 1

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

#if !HAL_USE_SEMAPHORE
#error "Example 06 requires HAL_USE_SEMAPHORE=1 (use ./scripts/kconfig.sh apply 8051_ipc)"
#endif

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
semaphore_t HAL_XDATA resource_sem;

#define MAX_RESOURCES 3
static hal_u8 HAL_XDATA resources[MAX_RESOURCES] = {0};

void task_producer(void) {
    hal_u8 i = 0;
    
    while (1) {
        if (sem_give(&resource_sem)) {
            // Add resource to pool
            resources[i % MAX_RESOURCES] = i;
            i++;
        }
        task_delay(30);
    }
}

void task_consumer1(void) {
    while (1) {
        if (sem_take(&resource_sem)) {
            // Use resource from pool
#if defined(__SDCC) || defined(SDCC)
            P1 ^= 0x01;
#else
            HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
#endif
        }
        task_delay(20);
    }
}

void task_consumer2(void) {
    while (1) {
        if (sem_take(&resource_sem)) {
            // Use resource from pool
#if defined(__SDCC) || defined(SDCC)
            P2 ^= 0x01;
#else
            HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_0);
#endif
        }
        task_delay(25);
    }
}

#if defined(__SDCC) || defined(SDCC)
void main() {
#else
int main(void) {
    HAL_Init();
    SystemClock_Config();
    
    __HAL_RCC_GPIOC_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
    
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitStruct.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
#endif

    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
    sem_init(&resource_sem, 0, MAX_RESOURCES);  // Start with 0, max 3

    task_create(task_producer, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task_consumer1, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task_consumer2, HAL_PRIORITY_LOW, APP_STACK_SIZE);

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
