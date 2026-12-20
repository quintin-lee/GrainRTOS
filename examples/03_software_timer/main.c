// ============================================================
// Example 03: Software Timer
// ============================================================
// Demonstrates:
// - One-shot timer
// - Periodic timer
// - Timer callback functions
// Note: Requires HAL_USE_SOFTWARE_TIMER = 1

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

#if !HAL_USE_SOFTWARE_TIMER
#error "Example 03 requires HAL_USE_SOFTWARE_TIMER=1 (use ./scripts/kconfig.sh apply 8051_full)"
#endif

#define APP_STACK_SIZE HAL_STACK_SIZE

hal_u8 HAL_XDATA memory_pool[HAL_MEM_POOL_SIZE];

// Timer callback: toggles LED every 100 ticks (1 second)
void periodic_timer_callback(void) {
#if defined(__SDCC) || defined(SDCC)
    P1 ^= 0x01;
#else
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
#endif
}

// Timer callback: one-shot, runs once after 50 ticks
void one_shot_callback(void) {
#if defined(__SDCC) || defined(SDCC)
    P2 ^= 0x01;
#else
    HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_0);
#endif
}

void task_monitor(void) {
    hal_u8 periodic_id;
    hal_u8 one_shot_id;

    // Create periodic timer (100 ticks interval)
    periodic_id = sw_timer_create(100, TIMER_MODE_PERIODIC, periodic_timer_callback);
    (void)periodic_id;
    
    // Create one-shot timer (50 ticks delay)
    one_shot_id = sw_timer_create(50, TIMER_MODE_ONE_SHOT, one_shot_callback);

    while (1) {
        // Monitor timer states
        hal_u8 o_state = sw_timer_get_state(one_shot_id);
        
        // Restart one-shot timer if expired
        if (o_state == TIMER_STATE_EXPIRED) {
            sw_timer_start(one_shot_id);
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
    sw_timer_init();  // Initialize software timer module

    task_create(task_monitor, HAL_PRIORITY_NORMAL, APP_STACK_SIZE);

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
