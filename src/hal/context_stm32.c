#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"

#if defined(STM32F103xB)
#include "stm32f1xx.h"
#elif defined(STM32F407xx)
#include "stm32f4xx.h"
#endif

/* ============================================================
 * Context Switch for STM32 (Cortex-M)
 * ============================================================
 * Uses PendSV exception (lowest priority) for context switching.
 * Hardware automatically stacks: R0, R1, R2, R3, R12, LR, PC, xPSR
 * Software stacks: R4-R11 (8 words below hardware frame)
 *
 * Descending Cortex-M initial task stack frame (17 words = 68 bytes):
 *   sp[16] xPSR       = 0x01000000 (Thumb bit)
 *   sp[15] PC         = task_func
 *   sp[14] LR         = 0xFFFFFFFD (task return EXC_RETURN)
 *   sp[13] R12        = 0
 *   sp[12] R3         = 0
 *   sp[11] R2         = 0
 *   sp[10] R1         = 0
 *   sp[9]  R0         = 0
 *   sp[8]  EXC_RETURN = 0xFFFFFFFD (software-saved per-task Thread+PSP, no FP)
 *   sp[7..0] R11..R4  = 0
 */

#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
#include <reent.h>
#endif

#define STM32_INIT_FRAME_WORDS 17
#define STM32_IDLE_STACK_SIZE  128

/* Weak stack-overflow hook: override in application code for logging/reset */
__attribute__((weak)) void hal_stack_overflow_hook(hal_task_id_t task_id) {
    (void)task_id;
    __asm volatile("cpsid i" : : : "memory");
    while (1) {
    }
}

/* Dedicated static idle task stack (does not consume MAX_TASKS or memory_pool) */
static hal_u8 __attribute__((aligned(8))) stm32_idle_stack[STM32_IDLE_STACK_SIZE];
static hal_u8 * stm32_idle_psp = (hal_u8 *)HAL_NULL;
static hal_u8 stm32_in_idle = 0;

static void hal_stm32_idle_task(void) {
    while (1) {
        HAL_ENTER_IDLE();
    }
}

static hal_u8 * hal_stm32_build_frame(hal_u8 * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u32 * sp;
    hal_u8 i;
    uintptr_t base;
    uintptr_t limit;
    uintptr_t top;
    const uintptr_t frame_bytes = (uintptr_t)(STM32_INIT_FRAME_WORDS * sizeof(hal_u32));

    if (stack == (hal_u8 *)HAL_NULL || task_func == (hal_func_ptr_t)HAL_NULL ||
        (uintptr_t)stack_size < frame_bytes) {
        return (hal_u8 *)HAL_NULL;
    }

    base = (uintptr_t)stack;
    if (frame_bytes > (uintptr_t)-1 - base) {
        return (hal_u8 *)HAL_NULL;
    }
    limit = base + (uintptr_t)stack_size;
    if (limit < base) {
        return (hal_u8 *)HAL_NULL;
    }

    /* Align stack top down to 8 bytes (AAPCS requirement) and ensure the
     * complete 17-word frame still fits above the buffer base. */
    top = limit & ~((uintptr_t)0x07);
    if (top < base || (top - base) < frame_bytes) {
        return (hal_u8 *)HAL_NULL;
    }
    sp = (hal_u32 *)top;

    /* Hardware exception frame (popped automatically on EXC_RETURN) */
    *(--sp) = 0x01000000UL;          /* xPSR (Thumb state) */
    *(--sp) = (hal_u32)task_func;    /* PC */
    *(--sp) = 0xFFFFFFFDUL;          /* LR (return to Thread mode using PSP) */
    *(--sp) = 0x00000000UL;          /* R12 */
    *(--sp) = 0x00000000UL;          /* R3 */
    *(--sp) = 0x00000000UL;          /* R2 */
    *(--sp) = 0x00000000UL;          /* R1 */
    *(--sp) = 0x00000000UL;          /* R0 */

    /* Software-saved per-task EXC_RETURN + callee registers R11..R4 */
    *(--sp) = 0xFFFFFFFDUL;          /* EXC_RETURN (Thread mode, PSP, no FPU context) */
    for (i = 0; i < 8; i++) {
        *(--sp) = 0x00000000UL;
    }

    return (hal_u8 *)sp;
}

/* No-op: hardware + PendSV handle save/restore atomically. */
void hal_context_save(void) {
}

void hal_context_restore(void) {
}

/* Trigger context switch via PendSV exception. */
void hal_context_switch(void) {
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    __asm volatile("dsb\n\tisb" : : : "memory");
}

/* Return current system tick count (HAL contract). */
hal_tick_count_t hal_get_tick_count(void) {
    return get_tick_count();
}

/* Safely launch first task using PendSV without switching to PSP=0 in thread mode. */
void hal_stm32_start_first_task(void) {
    stm32_in_idle = 0;
    stm32_idle_psp = hal_stm32_build_frame(stm32_idle_stack, sizeof(stm32_idle_stack), hal_stm32_idle_task);

    __asm volatile(
        "movs r0, #0\n"
        "msr psp, r0\n"
#if HAL_USE_BASEPRI && defined(__NVIC_PRIO_BITS)
        "msr basepri, r0\n"
#endif
        "dsb\n"
        "isb\n"
        :
        :
        : "r0", "memory"
    );
    hal_context_switch();
    __asm volatile(
        "dsb\n"
        "isb\n"
        "cpsie i\n"
        :
        :
        : "memory"
    );
}

/* Return 1 when psp lies inside [base, base + size), guarding overflow. */
static hal_u8 hal_stm32_psp_valid(const hal_u8 * base, hal_size_t size, const hal_u8 * psp) {
    uintptr_t start;
    uintptr_t limit;
    uintptr_t p;

    if (base == (const hal_u8 *)HAL_NULL || psp == (const hal_u8 *)HAL_NULL || size == 0) {
        return 0;
    }
    start = (uintptr_t)base;
    if ((uintptr_t)size > (uintptr_t)-1 - start) {
        return 0;
    }
    limit = start + (uintptr_t)size;
    p = (uintptr_t)psp;
    return (p >= start && p < limit) ? 1 : 0;
}

/* C helper called from naked PendSV_Handler to avoid hardcoded TCB offsets. */
hal_u8 * hal_stm32_switch_context(hal_u8 * saved_psp) {
    hal_u32 primask;
    hal_u8 * next_psp;

    /* Mask SysTick/IRQs around scheduler() and task_table updates using a
     * stack-local PRIMASK save (does not interfere with task critical depth). */
    __asm volatile("mrs %0, primask\n\tcpsid i" : "=r"(primask) : : "memory");

    if (saved_psp != (hal_u8 *)HAL_NULL) {
        if (stm32_in_idle) {
            if (!hal_stm32_psp_valid(stm32_idle_stack, (hal_size_t)sizeof(stm32_idle_stack), saved_psp)) {
                hal_stack_overflow_hook(HAL_TASK_ID_INVALID);
            } else {
                stm32_idle_psp = saved_psp;
            }
        } else if (current_task < num_tasks) {
            if (task_table[current_task].state != TASK_DELETED) {
                if (!hal_stm32_psp_valid(task_table[current_task].stack_base,
                                         task_table[current_task].stack_size, saved_psp)) {
                    hal_stack_overflow_hook(current_task);
                } else {
                    task_table[current_task].stack_ptr = saved_psp;
                }
            }
        }
    }

    scheduler();

    if (current_task < num_tasks &&
        task_table[current_task].state == TASK_RUNNING) {
        stm32_in_idle = 0;
#if defined(HAL_USE_NEWLIB_REENT) && HAL_USE_NEWLIB_REENT
        _impure_ptr = &task_table[current_task].reent;
#endif
        next_psp = task_table[current_task].stack_ptr;
        if (!hal_stm32_psp_valid(task_table[current_task].stack_base,
                                 task_table[current_task].stack_size, next_psp)) {
            hal_stack_overflow_hook(current_task);
            if (stm32_idle_psp != (hal_u8 *)HAL_NULL) {
                stm32_in_idle = 1;
                next_psp = stm32_idle_psp;
            } else {
                next_psp = saved_psp;
            }
        }
    } else if (stm32_idle_psp != (hal_u8 *)HAL_NULL) {
        /* No runnable user task: switch to dedicated WFI idle context */
        stm32_in_idle = 1;
        next_psp = stm32_idle_psp;
    } else {
        next_psp = saved_psp;
    }

    __asm volatile("msr primask, %0" : : "r"(primask) : "memory");
    return next_psp;
}

/* Initialize 8-byte-aligned Cortex-M stack frame for an explicit TCB slot. */
hal_status_t hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 * sp;

    if (slot >= MAX_TASKS || task_func == (hal_func_ptr_t)HAL_NULL) {
        return HAL_INVALID_PARAM;
    }
    sp = hal_stm32_build_frame((hal_u8 *)stack, stack_size, task_func);
    if (sp == (hal_u8 *)HAL_NULL) {
        return HAL_INVALID_PARAM;
    }
    task_table[slot].stack_ptr = sp;
    return HAL_OK;
}

/* Compatibility wrapper for callers that do not pass an explicit slot. */
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 i;
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            hal_context_init_stack_slot((hal_task_id_t)i, stack, stack_size, task_func);
            break;
        }
    }
}

/* ============================================================
 * PendSV Handler (actual context switch, pure naked ASM)
 * ============================================================
 * Saves each task's own EXC_RETURN (LR) on its PSP alongside R4-R11 so that
 * Cortex-M4F tasks with and without active FPU frames switch safely.
 * Uses push/pop {r3, lr} around the C call to keep MSP 8-byte AAPCS-aligned.
 */
HAL_NAKED void PendSV_Handler(void) {
    __asm volatile(
        "mrs r0, psp\n"
        "cbz r0, 1f\n"
#if defined(__FPU_PRESENT) && (__FPU_PRESENT == 1U) && defined(__FPU_USED) && (__FPU_USED == 1U)
        "tst lr, #0x10\n"
        "it eq\n"
        "vstmdbeq r0!, {s16-s31}\n"
#endif
        "stmdb r0!, {r4-r11, lr}\n"
        "1:\n"
        "push {r3, lr}\n"
        "bl hal_stm32_switch_context\n"
        "pop {r3, lr}\n"
        "cbz r0, 2f\n"
        "ldmia r0!, {r4-r11, lr}\n"
#if defined(__FPU_PRESENT) && (__FPU_PRESENT == 1U) && defined(__FPU_USED) && (__FPU_USED == 1U)
        "tst lr, #0x10\n"
        "it eq\n"
        "vldmiaeq r0!, {s16-s31}\n"
#endif
        "msr psp, r0\n"
        "orr lr, lr, #0x04\n"   /* Ensure Thread mode uses PSP after EXC_RETURN */
        "2:\n"
        "bx lr\n"
    );
}

/* ============================================================
 * SysTick Handler (system tick)
 * ============================================================ */
void SysTick_Handler(void) {
    extern volatile hal_tick_count_t system_ticks;
    extern volatile hal_u8 tick_flag;

#ifdef USE_HAL_DRIVER
    HAL_IncTick();
#endif

    system_ticks++;
    tick_flag = 1;

    timer_process_ticks();

    if (rtos_running && (stm32_in_idle || num_tasks > 1)) {
        hal_context_switch();
    }
}

/* ============================================================
 * Initialize SysTick and PendSV priorities
 * ============================================================ */
void hal_timer_init(void) {
    hal_u32 reload = (SystemCoreClock / HAL_TICK_HZ) - 1UL;
    if (reload > 0x00FFFFFFUL) {
        reload = 0x00FFFFFFUL;
    }
#if defined(__NVIC_PRIO_BITS)
    NVIC_SetPriority(PendSV_IRQn, (uint32_t)((1U << __NVIC_PRIO_BITS) - 1U)); /* Lowest priority */
#else
    NVIC_SetPriority(PendSV_IRQn, 0xFF);
#endif
    NVIC_SetPriority(SysTick_IRQn, HAL_SYSTICK_PRIORITY); /* Just above PendSV, below fast IRQs */
    SysTick->LOAD = reload;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_ENABLE_Msk;
}

#if HAL_USE_HARDFAULT_HOOK
/* ============================================================
 * Optional Cortex-M HardFault diagnostic hook
 * ============================================================
 * Disabled by default (HAL_USE_HARDFAULT_HOOK=0) so it never
 * conflicts with an application's own HardFault_Handler.
 *
 * Stacked frame layout: [0]=R0 [1]=R1 [2]=R2 [3]=R3 [4]=R12
 *                       [5]=LR [6]=PC [7]=xPSR
 */
__attribute__((weak)) void hal_hardfault_hook(const hal_u32 * stacked_frame, hal_u32 exc_return) {
    (void)stacked_frame;
    (void)exc_return;
    __disable_irq();
    while (1) {
        /* Override hal_hardfault_hook() to inspect PC/LR/CFSR or trigger reset */
    }
}

__attribute__((naked)) void HardFault_Handler(void) {
    __asm volatile (
        "tst lr, #4\n"
        "ite eq\n"
        "mrseq r0, msp\n"
        "mrsne r0, psp\n"
        "mov r1, lr\n"
        "b hal_hardfault_hook\n"
    );
}
#endif
