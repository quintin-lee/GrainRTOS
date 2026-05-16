#ifndef TIMER_H
#define TIMER_H

#include "hal/hal.h"

// System tick counter
extern volatile unsigned long system_ticks;
extern volatile unsigned char tick_flag;

// Timer0 functions
void timer0_init(void);
void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0;
unsigned long get_tick_count(void);

// Internal tick processing
void timer_process_ticks(void);

#endif
