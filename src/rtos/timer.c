/**
 * @file timer.c
 * @brief RTOS 系统定时器实现
 * 
 * 提供系统 tick 时钟，是 RTOS 调度的心跳来源。
 * 在 8051 平台上使用 Timer0 产生定时中断。
 * 
 * @par 中断流程:
 * 1. Timer0 溢出触发中断
 * 2. 重装定时器初值
 * 3. 递增 system_ticks
 * 4. 处理任务延时
 * 5. 执行调度器进行上下文切换
 * 
 * @par 平台差异:
 * - 8051: 使用 Timer0，中断服务例程为 timer0_isr
 * - STM32: 使用 SysTick，中断服务例程定义在 context_stm32.c
 * 
 * @author RTOS Team
 * @date 2026
 */

#include "kernel.h"
#include "rtos/timer.h"

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

/** @brief 系统 tick 计数器，自启动以来的总 tick 数 */
volatile hal_tick_count_t system_ticks = 0;

/** @brief tick 标志，主循环可轮询此标志 */
volatile hal_u8 tick_flag = 0;

/**
 * @brief 处理任务延时和软件定时器
 * 
 * 遍历任务表，递减等待态任务的 delay_ticks。
 * 当 delay_ticks 为 0 且未等待事件时，任务转为就绪态。
 * 
 * @par 处理流程:
 * 1. 遍历所有任务
 * 2. 如果任务处于等待态且 delay_ticks > 0，递减
 * 3. 如果 delay_ticks 减到 0 且未等待事件组，转为就绪态
 * 4. 如果启用软件定时器，调用 sw_timer_process()
 * 
 * @note 此函数由 timer0_isr() 调用，在中断上下文中执行
 */
void timer_process_ticks(void) {
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            /* 延时到期即唤醒（若仍在等待事件组，保留 wait_eg 供超时判定） */
            if (task_table[i].delay_ticks == 0) {
                task_table[i].state = TASK_READY;
            }
        }
    }

#if HAL_USE_SOFTWARE_TIMER
    sw_timer_process();
#endif
}

#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
/* 8051 tick processing helper (called from naked/assembly timer0_isr) */
void timer0_tick_handler(void) {
    TH0 = HAL_TIMER0_HIGH();
    TL0 = HAL_TIMER0_LOW();

    system_ticks++;
    tick_flag = 1;

    timer_process_ticks();
}
#endif

#if defined(__SDCC) || defined(SDCC)
extern volatile hal_u8 HAL_DATA hal_idata_stack_base;
extern volatile hal_u8 HAL_DATA hal_swap_sp;
extern volatile hal_u8 HAL_DATA hal_next_len;
extern volatile hal_u16 HAL_DATA hal_next_xptr;
extern volatile hal_u8 HAL_DATA hal_in_idle_wait;
extern volatile hal_u8 HAL_DATA hal_in_isr;
extern void hal_sdcc_save_and_schedule(void);

/**
 * @brief 8051 Timer0 中断服务例程（naked，避免编译器破坏栈帧）
 */
void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0 __naked {
    __asm
        push acc
        push b
        push psw
        push dpl
        push dph
        push ar0
        push ar1
        push ar2
        push ar3
        push ar4
        push ar5
        push ar6
        push ar7
        push _bp
        mov  psw, #0

        lcall _timer0_tick_handler

        mov  a, _rtos_running
        jz   0009$
        mov  a, _hal_in_idle_wait
        jnz  0009$
        mov  a, _num_tasks
        clr  c
        subb a, #2
        jc   0009$

        /* Block nested high-priority ISRs while swapping IDATA<->XDATA stacks
         * and rewriting SP. On 8051, hardware inhibits interrupts for the
         * instruction immediately after modifying IE, so `setb ea; reti`
         * exits atomically without opening a preemption window on the stack. */
        clr  ea
        mov  _hal_swap_sp, sp
        mov  _hal_in_isr, #1
        lcall _hal_sdcc_save_and_schedule
        mov  _hal_in_isr, #0

        mov  a, _hal_next_len
        jz   0009$
        mov  r7, a
        mov  r0, _hal_idata_stack_base
        mov  dpl, _hal_next_xptr
        mov  dph, (_hal_next_xptr + 1)
    0001$:
        movx a, @dptr
        mov  @r0, a
        inc  dptr
        inc  r0
        djnz r7, 0001$
        dec  r0
        mov  sp, r0
    0009$:
        pop  _bp
        pop  ar7
        pop  ar6
        pop  ar5
        pop  ar4
        pop  ar3
        pop  ar2
        pop  ar1
        pop  ar0
        pop  dph
        pop  dpl
        pop  psw
        pop  b
        pop  acc
        setb ea
        reti
    __endasm;
}
#endif

#if defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
/**
 * @brief 初始化 Timer0
 * 
 * 配置 Timer0 为模式 1（16 位定时器），使能中断并启动。
 * 
 * @par 配置步骤:
 * 1. 设置 TMOD 为模式 1（16 位定时器）
 * 2. 装载 TH0/TL0 初值
 * 3. 使能 Timer0 中断（ET0 = 1）
 * 4. 启动 Timer0（TR0 = 1）
 * 
 * @note 仅在中断向量中使用，应用代码不应直接调用
 */
void timer0_init(void) {
    TMOD = (TMOD & 0xF0) | 0x01;  /* 模式 1: 16 位定时器 */
    TH0 = HAL_TIMER0_HIGH();
    TL0 = HAL_TIMER0_LOW();
    ET0 = 1;  /* 使能 Timer0 中断 */
    TR0 = 1;  /* 启动 Timer0 */
}
#else
/**
 * @note STM32 平台的 SysTick_Handler 和 hal_timer_init
 *       定义在 context_stm32.c 中
 */
#endif

/**
 * @brief 获取当前 tick 计数
 * 
 * @return 自 RTOS 启动以来的 tick 总数
 * 
 * @note 在临界区内读取，保证原子性
 */
hal_tick_count_t get_tick_count(void) {
    hal_tick_count_t ticks;
    ENTER_CRITICAL();
    ticks = system_ticks;
    EXIT_CRITICAL();
    return ticks;
}
