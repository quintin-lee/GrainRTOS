#ifndef TIMER_H
#define TIMER_H

#include <8052.h>

// System tick frequency (Hz)
#ifndef TICK_HZ
#define TICK_HZ 100
#endif

// System tick counter
extern volatile unsigned long system_ticks;
extern volatile unsigned char tick_flag;

// Timer0 functions
void timer0_init(void);
void timer0_isr(void) __interrupt 1;
unsigned long get_tick_count(void);

// Internal tick processing
void timer_process_ticks(void);

#endif
