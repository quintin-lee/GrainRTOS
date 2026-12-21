#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"

/* ============================================================
 * Context Switch for 8051 (SDCC) — XDATA-Backed Stack Swapping
 * ============================================================
 * On 8051, hardware SP is 8-bit and strictly indexes internal RAM (IDATA),
 * never XDATA. Each task therefore executes on the shared IDATA stack
 * starting at hal_idata_stack_base, and on context switch its active slice
 * IDATA[base .. SP] is saved to / restored from its XDATA stack_base buffer.
 *
 * Ascending 8051 initial task frame stored in XDATA[0..15] (16 bytes,
 * 2-byte return address + 14 pushed registers including BP):
 *   [0]  PCL (task_func low byte)
 *   [1]  PCH (task_func high byte)
 *   [2]  ACC = 0
 *   [3]  B   = 0
 *   [4]  PSW = 0 (register bank 0)
 *   [5]  DPL = 0
 *   [6]  DPH = 0
 *   [7..14] R0..R7 = 0
 *   [15] BP = 0
 *
 * Cooperative switches snapshot the shared IDATA working slice to the
 * outgoing task's XDATA stack_base and copy the incoming slice back before
 * restoring registers. Initial frames are therefore built in XDATA.
 *
 * NOTE: Tasks and interrupts MUST use register bank 0 (no __using(1..3)).
 */

#define CONTEXT_FRAME_SIZE 16  /* 2-byte PC + 13 regs + BP */

extern tcb_t HAL_XDATA task_table[MAX_TASKS];
extern hal_task_id_t current_task;
extern hal_u8 num_tasks;
extern hal_u8 rtos_running;

/* Saved length of each task's XDATA stack snapshot (bytes) */
static hal_u8 HAL_XDATA task_sp_len[MAX_TASKS];

/* Shared scratch vars in DATA space for safe naked ASM stack swapping.
 * Context switches preserve the documented EA=1 task-entry contract and
 * restore EA only immediately before RET. */
volatile hal_u8 HAL_DATA hal_idata_stack_base = 0x21;
volatile hal_u8 HAL_DATA hal_swap_sp = 0;
volatile hal_u8 HAL_DATA hal_next_len = 0;
volatile hal_u16 HAL_DATA hal_next_xptr = 0;
volatile hal_u8 HAL_DATA hal_in_idle_wait = 0;
volatile hal_u8 HAL_DATA hal_in_isr = 0;

extern volatile unsigned char hal_critical_depth;
extern volatile unsigned char hal_saved_irq;

void hal_enter_critical_8051(void) {
    unsigned char prev_ea = EA;
    EA = 0;
    if (hal_critical_depth == 0) {
        hal_saved_irq = prev_ea;
    }
    if (hal_critical_depth < 255) {
        hal_critical_depth++;
    }
}

void hal_exit_critical_8051(void) {
    if (hal_critical_depth > 0) {
        hal_critical_depth--;
        if (hal_critical_depth == 0) {
            EA = hal_saved_irq;
        }
    }
}

/* Initialize hardware stack base once right before launching first task */
void hal_sdcc_capture_stack_base(void) {
    hal_idata_stack_base = (hal_u8)(SP + 1);
}

/* Save outgoing task's IDATA stack slice to XDATA, run scheduler, and
 * publish incoming task's XDATA pointer & length for the ASM copy loop. */
void hal_sdcc_save_and_schedule(void) {
    hal_task_id_t prev = current_task;
    hal_u8 i;
    hal_u8 len;
    hal_u8 HAL_XDATA * dst;
    hal_u8 HAL_IDATA * src;

    if (prev < num_tasks &&
        task_table[prev].state != TASK_DELETED &&
        task_table[prev].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL &&
        hal_swap_sp >= hal_idata_stack_base) {
        len = (hal_u8)(hal_swap_sp - hal_idata_stack_base + 1);
        if (len > task_table[prev].stack_size) {
            /* Trap immediately instead of silently truncating or copying past buffer */
#if defined(HAL_USE_CUSTOM_STACK_HOOK) && HAL_USE_CUSTOM_STACK_HOOK
            extern void hal_stack_overflow_hook(hal_task_id_t task_id);
            hal_stack_overflow_hook(prev);
#endif
            EA = 0;
            while (1) {
            }
        }
        dst = task_table[prev].stack_base;
        src = (hal_u8 HAL_IDATA *)hal_idata_stack_base;
        for (i = 0; i < len; i++) {
            dst[i] = src[i];
        }
        task_sp_len[prev] = len;
    }

    scheduler();

    /* If no task is runnable (all waiting/suspended), wait with interrupts
     * enabled until Timer0 wakes a task — NEVER inside Timer0 ISR, where
     * RETI is required before the next tick interrupt can fire. */
    if (current_task < num_tasks && task_table[current_task].state != TASK_RUNNING) {
        if (hal_in_isr) {
            hal_next_len = 0;
            return;
        }
        hal_in_idle_wait = 1;
        while (1) {
            EA = 0;
            scheduler();
            if (task_table[current_task].state == TASK_RUNNING) {
                break;
            }
            EA = 1;
            if (HAL_USE_IDLE_SLEEP) {
                ENTER_IDLE();
            }
        }
        hal_in_idle_wait = 0;
    }

    if (current_task < num_tasks &&
        task_table[current_task].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL &&
        task_sp_len[current_task] > 0) {
        if (task_sp_len[current_task] > (hal_u8)(0xFF - hal_idata_stack_base) + 1) {
            EA = 0;
            while (1) {
            }
        }
        hal_next_xptr = (hal_u16)task_table[current_task].stack_base;
        hal_next_len = task_sp_len[current_task];
    } else {
        hal_next_len = 0;
    }
}

/* Publish first task's XDATA frame for start_rtos() without saving anything. */
void hal_sdcc_prepare_first_task(void) {
    if (current_task < num_tasks &&
        task_table[current_task].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL &&
        task_sp_len[current_task] > 0) {
        hal_next_xptr = (hal_u16)task_table[current_task].stack_base;
        hal_next_len = task_sp_len[current_task];
    } else {
        hal_next_len = 0;
    }
}

/* Kept for HAL API link compatibility; real save/restore happens inline inside
 * hal_context_switch(), hal_start_first_task(), and timer0_isr(). */
void hal_context_save(void) {
}

void hal_context_restore(void) {
}

/* Cooperative task switch (MUST be called with EA=1 outside critical sections).
 * Saves the caller's 14 registers onto IDATA, swaps IDATA<->XDATA via the
 * scheduler, restores the next task's 14 registers, and returns to it.
 *
 * EA is cleared before touching shared stack state and restored only after all
 * POPs, immediately before RET. On 8051, an interrupt is not acknowledged
 * until after the instruction following the write to IE, so `setb ea; ret`
 * cannot be preempted on a half-restored frame. */
void hal_context_switch(void) __naked {
    __asm
        clr  ea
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

        mov  _hal_swap_sp, sp
        lcall _hal_sdcc_save_and_schedule

        mov  a, _hal_next_len
        jz   0002$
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
    0002$:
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
        ret
    __endasm;
}

/* Launch the first task from start_rtos() after Timer0 init. EA stays cleared
 * while loading the frame and is restored only immediately before RET. */
void hal_start_first_task(void) __naked {
    __asm
        clr  ea
        lcall _hal_sdcc_prepare_first_task
        mov  a, _hal_next_len
        jz   0002$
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
    0002$:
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
        ret
    __endasm;
}

/* Initialize ascending 8051 context frame for an explicit TCB slot. */
hal_status_t hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u16 func_addr;
    hal_u8 i;

    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size < CONTEXT_FRAME_SIZE ||
        slot >= MAX_TASKS || task_func == (hal_func_ptr_t)HAL_NULL) {
        return HAL_INVALID_PARAM;
    }

    func_addr = (hal_u16)task_func;

    /* 8051 RET/RETI pops PCH first, then PCL (ascending stack) */
    stack[0] = (hal_u8)(func_addr & 0xFF);  /* PCL */
    stack[1] = (hal_u8)(func_addr >> 8);    /* PCH */

    /* ACC, B, PSW, DPL, DPH, R0..R7, BP all zeroed (bank 0) */
    for (i = 2; i < CONTEXT_FRAME_SIZE; i++) {
        stack[i] = 0x00;
    }

    task_sp_len[slot] = CONTEXT_FRAME_SIZE;
    task_table[slot].stack_ptr = stack;
    return HAL_OK;
}

/* Compatibility wrapper (omitted on SDCC to save ~60B of 8KB Flash). */
#if !defined(__SDCC) && !defined(SDCC)
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 i;
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            hal_context_init_stack_slot((hal_task_id_t)i, stack, stack_size, task_func);
            break;
        }
    }
}
#endif

void hal_timer_init(void) {
    timer0_init();
}

hal_tick_count_t hal_get_tick_count(void) {
    return get_tick_count();
}
