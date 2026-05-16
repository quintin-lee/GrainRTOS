#include "hal/hal.h"
#include "rtos/kernel.h"

// ============================================================
// Context Switch for 8051 (SDCC)
// ============================================================
// Saves/restores task context during preemptive scheduling.
// Context frame on stack (pushed by ISR):
//   [SP+0]  ACC
//   [SP+1]  B
//   [SP+2]  PSW
//   [SP+3]  DPL
//   [SP+4]  DPH
//   [SP+5]  R0
//   [SP+6]  R1
//   [SP+7]  R2
//   [SP+8]  R3
//   [SP+9]  R4
//   [SP+10] R5
//   [SP+11] R6
//   [SP+12] R7

#define CONTEXT_SIZE 13  // 13 bytes saved by ISR

// Save current task context (called from ISR)
// Pushes ACC, B, PSW, DPL, DPH, R0-R7 onto current task's stack
void hal_context_save(void) __naked {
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
        ret
    __endasm;
}

// Restore next task context (called from ISR)
// Pops R7-R0, DPH, DPL, PSW, B, ACC from next task's stack
void hal_context_restore(void) __naked {
    __asm
        pop ar7
        pop ar6
        pop ar5
        pop ar4
        pop ar3
        pop ar2
        pop ar1
        pop ar0
        pop dph
        pop dpl
        pop psw
        pop b
        pop acc
        ret
    __endasm;
}

// Perform context switch (called from ISR after context_save)
// 1. Save current SP to current task's TCB
// 2. Run scheduler to pick next task
// 3. Load next task's SP
// 4. Restore next task's context
void hal_context_switch(void) {
    // Declare external symbols from kernel.c
    extern tcb_t task_table[];
    extern hal_task_id_t current_task;
    extern void scheduler(void);
    
    // Save current SP (points to saved context)
    task_table[current_task].stack_ptr = (hal_u8 HAL_XDATA *)SP;

    // Run scheduler to pick next task
    scheduler();

    // Load next task's SP (points to its saved context)
    SP = (hal_u8)(task_table[current_task].stack_ptr);

    // Restore next task's context
    hal_context_restore();
}

// Initialize task stack for first execution
// Sets up a fake context frame that will "return" to task_func
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 HAL_XDATA * sp;
    hal_u16 func_addr;

    // Start from top of stack
    sp = stack + stack_size - 1;

    // Push fake context frame (all zeros except return address)
    *sp-- = 0x00;  // R7
    *sp-- = 0x00;  // R6
    *sp-- = 0x00;  // R5
    *sp-- = 0x00;  // R4
    *sp-- = 0x00;  // R3
    *sp-- = 0x00;  // R2
    *sp-- = 0x00;  // R1
    *sp-- = 0x00;  // R0
    *sp-- = 0x00;  // PSW (register bank 0)

    // Push return address (task_func) as if ISR is returning to it
    // On 8051, RETI pops PC low byte first, then high byte
    func_addr = (hal_u16)task_func;
    *sp-- = (hal_u8)(func_addr & 0xFF);      // PCL (low byte)
    *sp-- = (hal_u8)(func_addr >> 8);         // PCH (high byte)

    // Store final SP in TCB
    // The task's stack_ptr should point to the last pushed item
    // We'll set it when task_create calls this
}
