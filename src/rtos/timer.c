#include "kernel.h"
#include "rtos/timer.h"

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

// System tick counter
volatile hal_tick_count_t system_ticks = 0;
volatile hal_u8 tick_flag = 0;

// Tick processing (called from timer ISR)
void timer_process_ticks(void) {
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t HAL_XDATA *)HAL_NULL) {
                task_table[i].state = TASK_READY;
            }
        }
    }

#if HAL_USE_SOFTWARE_TIMER
    sw_timer_process();
#endif
}

#if defined(__SDCC) || defined(SDCC)
// ============================================================
// 8051 Timer0 ISR - generates system tick at TICK_HZ
// ============================================================

void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0 {
    TH0 = HAL_TIMER0_HIGH();
    TL0 = HAL_TIMER0_LOW();

    system_ticks++;
    tick_flag = 1;

    // Process task delays (may wake up waiting tasks)
    timer_process_ticks();

    // Preemptive context switch
    if (rtos_running && num_tasks > 1) {
        // Save current task context
        hal_context_save();

        // Perform context switch (saves SP, runs scheduler, restores next task)
        hal_context_switch();
    }
}

// Initialize Timer0 for system tick
void timer0_init(void) {
    TMOD = (TMOD & 0xF0) | 0x01;
    TH0 = HAL_TIMER0_HIGH();
    TL0 = HAL_TIMER0_LOW();
    ET0 = 1;
    TR0 = 1;
}
#else
// ============================================================
// STM32 - Timer functions handled by context_stm32.c
// ============================================================
// SysTick_Handler and hal_timer_init are defined in context_stm32.c
#endif

// Get tick count
hal_tick_count_t get_tick_count(void) {
    hal_tick_count_t ticks;
    ENTER_CRITICAL();
    ticks = system_ticks;
    EXIT_CRITICAL();
    return ticks;
}
