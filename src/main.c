// ============================================================
// GrainRTOS Application Entry Point
// ============================================================
// This file demonstrates Multi-Platform support:
// - 8051 (STC89C52RC)
// - STM32 (Cortex-M)

#if defined(__SDCC) || defined(SDCC)
// ============================================================
// 8051 Application
// ============================================================
#include <8052.h>
#include "rtos.h"

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];
#if HAL_USE_MUTEX
mutex_t HAL_XDATA shared_data_mutex;
#endif
static volatile hal_u8 HAL_XDATA shared_counter = 0;

void task1_led_blink(void) {
    while (1) {
        P1 ^= 0x01;
        task_delay(50);
    }
}

void task2_producer(void) {
    while (1) {
#if HAL_USE_MUTEX
        if (mutex_take(&shared_data_mutex)) {
            shared_counter++;
            mutex_give(&shared_data_mutex);
        }
#else
        shared_counter++;
#endif
        task_delay(100);
    }
}

void task3_consumer(void) {
    hal_u8 local_count;
    while (1) {
#if HAL_USE_MUTEX
        if (mutex_take(&shared_data_mutex)) {
            local_count = shared_counter;
            mutex_give(&shared_data_mutex);
            P2 = local_count;
        }
#else
        local_count = shared_counter;
        P2 = local_count;
#endif
        task_delay(10);
    }
}

void main(void) {
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
#if HAL_USE_MUTEX
    mutex_init(&shared_data_mutex);
#endif

    task_create(task1_led_blink, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task2_producer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task3_consumer, HAL_PRIORITY_LOW, APP_STACK_SIZE);

    start_rtos();
    while (1);
}

#elif defined(__GNUC__) || defined(__ARMCC_VERSION)
// ============================================================
// STM32 Application
// ============================================================
#if defined(STM32F103xB)
#include "stm32f1xx_hal.h"
#elif defined(STM32F407xx)
#include "stm32f4xx_hal.h"
#else
#error "Unsupported STM32 family"
#endif
#include "rtos.h"

// GPIO handles (configure based on your board)
#if defined(STM32F103xB)
static GPIO_TypeDef* LED_PORT = GPIOC;
static const uint16_t LED_PIN = GPIO_PIN_13;  // Blue Pill onboard LED
#elif defined(STM32F407xx)
static GPIO_TypeDef* LED_PORT = GPIOD;
static const uint16_t LED_PIN = GPIO_PIN_12;  // F407VE Discovery onboard LED
#endif

#define APP_STACK_SIZE 256  // STM32 has more RAM

hal_u8 memory_pool[512];
#if HAL_USE_MUTEX
mutex_t shared_data_mutex;
#endif
static volatile hal_u8 shared_counter = 0;

void task1_led_blink(void) {
    while (1) {
        HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
        task_delay(50);
    }
}

void task2_producer(void) {
    while (1) {
#if HAL_USE_MUTEX
        if (mutex_take(&shared_data_mutex)) {
            shared_counter++;
            mutex_give(&shared_data_mutex);
        }
#else
        shared_counter++;
#endif
        task_delay(100);
    }
}

void task3_consumer(void) {
    hal_u8 local_count;
    while (1) {
#if HAL_USE_MUTEX
        if (mutex_take(&shared_data_mutex)) {
            local_count = shared_counter;
            mutex_give(&shared_data_mutex);
            (void)local_count;
            // Output to GPIO port or UART
        }
#else
        local_count = shared_counter;
        (void)local_count;
        // Output to GPIO port or UART
#endif
        task_delay(10);
    }
}

// STM32 System Clock Configuration
void SystemClock_Config(void);

int main(void) {
    // HAL initialization
    HAL_Init();
    
    // Configure system clock (72MHz for F103, 168MHz for F407)
    SystemClock_Config();
    
    // Configure LED pin
#if defined(STM32F103xB)
    __HAL_RCC_GPIOC_CLK_ENABLE();
#elif defined(STM32F407xx)
    __HAL_RCC_GPIOD_CLK_ENABLE();
#endif
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &GPIO_InitStruct);
    
    // Initialize RTOS
    kernel_init();
    mem_init(memory_pool, sizeof(memory_pool));
#if HAL_USE_MUTEX
    mutex_init(&shared_data_mutex);
#endif

    task_create(task1_led_blink, HAL_PRIORITY_HIGH, APP_STACK_SIZE);
    task_create(task2_producer, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);
    task_create(task3_consumer, HAL_PRIORITY_LOW, APP_STACK_SIZE);

    start_rtos();
    
    while (1);
}

// STM32 System Clock Configuration
void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef ClockInitStruct = {0};
    
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    
#if defined(STM32F103xB)
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;  // 8MHz * 9 = 72MHz
    HAL_RCC_OscConfig(&RCC_OscInitStruct);
    
    ClockInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    ClockInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    ClockInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    ClockInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    ClockInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&ClockInitStruct, FLASH_LATENCY_2);
#elif defined(STM32F407xx)
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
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
#endif
}

#else
#error "Unsupported platform"
#endif
