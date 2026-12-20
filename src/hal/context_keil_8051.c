#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"

/* ============================================================
 * Context Switch Runtime for 8051 (Keil C51) — XDATA-Backed Stack Swapping
 * STATUS: EXPERIMENTAL — untested on commercial Keil C51/A51 toolchain.
 * ============================================================
 * Paired with assembly entry points in src/hal/port_keil_8051.a51:
 *   - hal_context_switch()
 *   - hal_start_first_task()
 *   - timer0_isr() (vector 1, 000BH)
 *
 * Ascending 8051 initial task frame stored in XDATA[0..14] (15 bytes):
 *   [0] PCL, [1] PCH, [2] ACC, [3] B, [4] PSW, [5] DPL, [6] DPH, [7..14] R0..R7
 *
 * NOTE: Keil C51 is big-endian for 16-bit integers, so the XDATA pointer passed
 * to A51 assembly is split into explicit hal_next_xptr_lo / hal_next_xptr_hi.
 * Tasks and interrupts MUST use register bank 0 (no `using 1..3`).
 */

#define CONTEXT_FRAME_SIZE 15  /* 2-byte PC + 13 regs (no SDCC _bp) */

extern tcb_t HAL_XDATA task_table[MAX_TASKS];
extern hal_task_id_t current_task;
extern hal_u8 num_tasks;
extern hal_u8 rtos_running;

/* Saved length of each task's XDATA stack snapshot (bytes) */
static hal_u8 HAL_XDATA task_sp_len[MAX_TASKS];

/* Shared scratch vars in DATA space accessed by port_keil_8051.a51 */
volatile hal_u8 HAL_DATA hal_idata_stack_base = 0x21;
volatile hal_u8 HAL_DATA hal_swap_sp = 0;
volatile hal_u8 HAL_DATA hal_next_len = 0;
volatile hal_u8 HAL_DATA hal_next_xptr_lo = 0;
volatile hal_u8 HAL_DATA hal_next_xptr_hi = 0;
volatile hal_u8 HAL_DATA hal_yield_ea = 0;
volatile hal_u8 HAL_DATA hal_in_idle_wait = 0;
volatile hal_u8 HAL_DATA hal_in_isr = 0;

static void hal_keil_publish_xptr(hal_u8 HAL_XDATA * ptr, hal_u8 len) {
    hal_u16 addr = (hal_u16)ptr;
    hal_next_xptr_lo = (hal_u8)(addr & 0xFF);
    hal_next_xptr_hi = (hal_u8)(addr >> 8);
    hal_next_len = len;
}

/* Capture hardware IDATA stack base right before launching the first task */
void hal_keil_capture_stack_base(void) {
    hal_idata_stack_base = (hal_u8)(SP + 1);
}

/* Save outgoing task's IDATA stack slice to XDATA, run scheduler, and
 * publish incoming task's XDATA pointer & length for port_keil_8051.a51. */
void hal_keil_save_and_schedule(void) {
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

    /* If no task is runnable, wait outside Timer0 ISR with interrupts enabled */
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
        hal_keil_publish_xptr(task_table[current_task].stack_base, task_sp_len[current_task]);
    } else {
        hal_next_len = 0;
    }
}

/* Publish first task's XDATA frame for hal_start_first_task() in A51. */
void hal_keil_prepare_first_task(void) {
    if (current_task < num_tasks &&
        task_table[current_task].stack_base != (hal_u8 HAL_XDATA *)HAL_NULL &&
        task_sp_len[current_task] > 0) {
        hal_keil_publish_xptr(task_table[current_task].stack_base, task_sp_len[current_task]);
    } else {
        hal_next_len = 0;
    }
}

/* Kept for HAL API compatibility; real save/restore executes in port_keil_8051.a51. */
void hal_context_save(void) {
}

void hal_context_restore(void) {
}

hal_status_t hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u16 func_addr;
    hal_u8 i;

    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size < CONTEXT_FRAME_SIZE ||
        slot >= MAX_TASKS || task_func == (hal_func_ptr_t)HAL_NULL) {
        return HAL_INVALID_PARAM;
    }

    func_addr = (hal_u16)task_func;

    /* 8051 RET pops PCH first, then PCL (ascending stack) */
    stack[0] = (hal_u8)(func_addr & 0xFF);  /* PCL */
    stack[1] = (hal_u8)(func_addr >> 8);    /* PCH */

    /* ACC, B, PSW, DPL, DPH, R0..R7 zeroed (register bank 0) */
    for (i = 2; i < CONTEXT_FRAME_SIZE; i++) {
        stack[i] = 0x00;
    }

    task_sp_len[slot] = CONTEXT_FRAME_SIZE;
    return HAL_OK;
}

void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 i;
    for (i = 0; i < MAX_TASKS; i++) {
        if (task_table[i].state == TASK_DELETED || task_table[i].task_func == (task_func_t)HAL_NULL) {
            hal_context_init_stack_slot((hal_task_id_t)i, stack, stack_size, task_func);
            break;
        }
    }
}

void hal_timer_init(void) {
    timer0_init();
}

hal_tick_count_t hal_get_tick_count(void) {
    return get_tick_count();
}
