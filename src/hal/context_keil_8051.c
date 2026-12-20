#include "hal/hal.h"
#include "rtos/kernel.h"

/* ============================================================
 * Context Switch for 8051 (Keil C51) — XDATA-Backed Template
 * ============================================================
 * On 8051, hardware SP is 8-bit and addresses IDATA only (never XDATA).
 * Each task runs on the shared IDATA stack and swaps its active slice
 * IDATA[base..SP] into/out of its XDATA stack_base buffer on switch.
 *
 * Ascending initial frame layout in XDATA[0..15] (aligned with SDCC port):
 *   [0] PCL, [1] PCH, [2] ACC, [3] B, [4] PSW, [5] DPL, [6] DPH, [7..14] R0..R7, [15] BP
 */

#define CONTEXT_FRAME_SIZE 16

extern tcb_t HAL_XDATA task_table[MAX_TASKS];
extern hal_task_id_t current_task;
extern void scheduler(void);

static hal_u8 HAL_XDATA task_sp_len[MAX_TASKS];

void hal_context_save(void) {
    /* Inline save must execute inside the ISR/yield entry, not via CALL+RET. */
}

void hal_context_restore(void) {
    /* Inline restore must execute inside the ISR/yield exit, not via CALL+RET. */
}

void hal_context_switch(void) {
    /* Keil C51 port template: copy IDATA[base..SP] to XDATA stack_base,
     * invoke scheduler(), copy incoming XDATA slice back to IDATA, update SP,
     * then pop R7..R0, DPH, DPL, PSW, B, ACC and return. */
    scheduler();
}

void hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u16 func_addr;
    hal_u8 i;

    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size < CONTEXT_FRAME_SIZE || slot >= MAX_TASKS) {
        return;
    }

    func_addr = (hal_u16)task_func;
    stack[0] = (hal_u8)(func_addr & 0xFF);  /* PCL */
    stack[1] = (hal_u8)(func_addr >> 8);    /* PCH */
    for (i = 2; i < CONTEXT_FRAME_SIZE; i++) {
        stack[i] = 0x00;
    }
    task_sp_len[slot] = CONTEXT_FRAME_SIZE;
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
