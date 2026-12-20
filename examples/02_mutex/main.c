// ============================================================
// Example 02: Mutex with Priority Inheritance
// ============================================================
// Demonstrates:
// - Mutex lock/unlock
// - Priority inheritance (prevents priority inversion)
// - Shared resource protection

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

#if !HAL_USE_MUTEX
#error "Example 02 requires HAL_USE_MUTEX=1 (use ./scripts/kconfig.sh apply 8051_standard)"
#endif

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
mutex_t HAL_XDATA shared_mutex;
static hal_u8 HAL_XDATA shared_resource = 0;

void task_high(void) {
    while (1) {
        if (mutex_take(&shared_mutex)) {
            // Critical section: modify shared resource
            shared_resource++;
            // Simulate some work
            task_delay(5);
            mutex_give(&shared_mutex);
        }
        task_delay(20);
    }
}

void task_medium(void) {
    while (1) {
        // Medium priority task that doesn't use mutex
        // This task could cause priority inversion without inheritance
#if defined(__SDCC) || defined(SDCC)
        P1 ^= 0x02;
#else
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_1);
#endif
        task_delay(10);
    }
}

void task_low(void) {
    while (1) {
        if (mutex_take(&shared_mutex)) {
            // Critical section: read shared resource
            hal_u8 val = shared_resource;
#if defined(__SDCC) || defined(SDCC)
            P2 = val;  // Output to port
#else
            // Use val somehow
            (void)val;
#endif
            mutex_give(&shared_mutex);
        }
        task_delay(50);
    }
}

#if defined(__SDCC) || defined(SDCC)
void main() {
#else
int main(void) {
    HAL_Init();
    SystemClock_Config();
    
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
#endif

    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
    mutex_init(&shared_mutex);

    task_create(task_high, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task_medium, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task_low, HAL_PRIORITY_LOW, APP_STACK_SIZE);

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
