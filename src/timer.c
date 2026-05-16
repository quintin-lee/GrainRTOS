#include "kernel.h"
#include "timer.h"

// System tick counter
volatile unsigned long system_ticks = 0;
volatile unsigned char tick_flag = 0;

// Tick processing (called from Timer0 ISR)
void timer_process_ticks(void) {
    unsigned char i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            if (task_table[i].delay_ticks == 0 && task_table[i].wait_eg == (event_group_t __xdata *)0) {
                task_table[i].state = TASK_READY;
            }
        }
    }
}

// Timer0 ISR - generates system tick at TICK_HZ
void timer0_isr(void) __interrupt 1 {
    TH0 = 0xDC;
    TL0 = 0x00;

    system_ticks++;
    tick_flag = 1;

    timer_process_ticks();
}

// Initialize Timer0 for system tick
void timer0_init(void) {
    TMOD = (TMOD & 0xF0) | 0x01;
    TH0 = 0xDC;
    TL0 = 0x00;
    ET0 = 1;
    TR0 = 1;
}

// Get tick count
unsigned long get_tick_count(void) {
    unsigned long ticks;
    ENTER_CRITICAL();
    ticks = system_ticks;
    EXIT_CRITICAL();
    return ticks;
}
