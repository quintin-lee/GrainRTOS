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
 */
void timer_process_ticks(void) {
    hal_u8 i;
    for (i = 0; i < num_tasks; i++) {
        if (task_table[i].state == TASK_WAITING && task_table[i].delay_ticks > 0) {
            task_table[i].delay_ticks--;
            /* 延时到期且未等待事件组，唤醒任务 */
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
/**
 * @brief 8051 Timer0 中断服务例程
 * 
 * 系统 tick 中断，产生固定频率的心跳驱动 RTOS 调度。
 * 中断频率由 HAL_TICKS_PER_SECOND 配置决定。
 */
void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0 {
    /* 重装 Timer0 初值 */
    TH0 = HAL_TIMER0_HIGH();
    TL0 = HAL_TIMER0_LOW();

    system_ticks++;
    tick_flag = 1;

    /* 处理任务延时（可能唤醒等待任务） */
    timer_process_ticks();

    /* 抢占式上下文切换 */
    if (rtos_running && num_tasks > 1) {
        hal_context_save();
        hal_context_switch();
    }
}

/**
 * @brief 初始化 Timer0
 * 
 * 配置 Timer0 为模式 1（16 位定时器），使能中断并启动。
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
 * 在临界区内读取，保证原子性。
 */
hal_tick_count_t get_tick_count(void) {
    hal_tick_count_t ticks;
    ENTER_CRITICAL();
    ticks = system_ticks;
    EXIT_CRITICAL();
    return ticks;
}
