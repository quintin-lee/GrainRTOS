#include "hal/hal.h"
#include "rtos/kernel.h"

// ============================================================
// Context Switch for STM32 (Cortex-M)
// ============================================================
// Uses PendSV exception for context switching.
// Cortex-M hardware automatically saves: R0-R3, R12, LR, PC, xPSR
// Software saves: R4-R11 (callee-saved registers)

#define CONTEXT_FRAME_SIZE  8  // R4-R11 (8 registers × 4 bytes = 32 bytes)

// Save current task context (called from PendSV)
// Saves R4-R11 onto current task's stack
void hal_context_save(void) {
    // Handled by PendSV handler
}

// Restore next task context (called from PendSV)
// Restores R4-R11 from next task's stack
void hal_context_restore(void) {
    // Handled by PendSV handler
}

// Perform context switch via PendSV
void hal_context_switch(void) {
    // Trigger PendSV exception
    // Actual context switch happens in PendSV_Handler
    SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk;
}

// Initialize task stack for first execution
// Sets up initial stack frame and PC for task entry
void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u32 HAL_XDATA * sp;
    hal_u32 func_addr;

    // Align stack to 8 bytes (Cortex-M requirement)
    sp = (hal_u32 HAL_XDATA *)((hal_u8 HAL_XDATA *)stack + stack_size);
    sp = (hal_u32 HAL_XDATA *)((hal_u32)sp & ~0x07);

    // Reserve space for exception frame (R0-R3, R12, LR, PC, xPSR)
    sp -= 8;

    // Initialize exception frame
    sp[0]  = 0x01000000UL;  // xPSR (Thumb bit set)
    sp[1]  = (hal_u32)task_func;  // PC (task entry point)
    sp[2]  = 0xFFFFFFFDUL;  // LR (EXC_RETURN: return to thread mode, use PSP)
    sp[3]  = 0x00000000UL;  // R12
    sp[4]  = 0x00000000UL;  // R3
    sp[5]  = 0x00000000UL;  // R2
    sp[6]  = 0x00000000UL;  // R1
    sp[7]  = 0x00000000UL;  // R0

    // Store SP in TCB (will be set by caller)
    // The task's stack_ptr should point to this position
}

// ============================================================
// PendSV Handler (actual context switch)
// ============================================================
// This function is called when PendSV is triggered.
// It saves R4-R11, switches stacks, and restores R4-R11.

void PendSV_Handler(void) __attribute__((naked)) {
    __asm volatile(
        "mrs r0, psp\n"                    // Get current PSP
        "cbz r0, skip_save\n"              // If PSP is NULL, skip save (first run)

        "stmdb r0!, {r4-r11}\n"            // Save R4-R11 on current task stack

        "ldr r1, =current_task\n"          // Get current_task address
        "ldr r2, [r1]\n"                   // Get current_task ID
        "ldr r3, =task_table\n"            // Get task_table address
        "lsl r2, r2, #4\n"                 // Multiply by 16 (sizeof tcb_t simplified)
        "add r3, r3, r2\n"                 // Point to current TCB
        "str r0, [r3, #8]\n"               // Save PSP to TCB.stack_ptr (offset 8)

        "skip_save:\n"
        "bl scheduler\n"                   // Call scheduler to pick next task

        "ldr r1, =current_task\n"          // Get current_task address
        "ldr r2, [r1]\n"                   // Get current_task ID
        "ldr r3, =task_table\n"            // Get task_table address
        "lsl r2, r2, #4\n"                 // Multiply by 16
        "add r3, r3, r2\n"                 // Point to next TCB
        "ldr r0, [r3, #8]\n"               // Load PSP from TCB.stack_ptr

        "ldmia r0!, {r4-r11}\n"            // Restore R4-R11 from next task stack
        "msr psp, r0\n"                    // Update PSP

        "bx lr\n"                          // Return from exception
    );
}

// ============================================================
// SysTick Handler (system tick)
// ============================================================

void SysTick_Handler(void) {
    extern volatile hal_tick_count_t system_ticks;
    extern volatile hal_u8 tick_flag;

    system_ticks++;
    tick_flag = 1;

    // Process task delays (if needed)
    // This can be moved to a separate function
}

// ============================================================
// Initialize SysTick timer
// ============================================================

void hal_timer_init(void) {
    // Configure SysTick for 1ms tick
    SysTick->LOAD = (SystemCoreClock / HAL_TICK_HZ) - 1;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_ENABLE_Msk;
}
