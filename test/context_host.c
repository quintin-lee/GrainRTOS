/**
 * @file context_host.c
 * @brief Host-simulated context switching for integration testing
 *
 * Provides a realistic simulation of 8051 context switching on x86/Linux host
 * environments. In host test mode, context switching is simulated by tracking
 * task state through the scheduler without actual CPU register manipulation.
 *
 * @par Design:
 * - This is a scheduler-level test stub, not a cycle/register-accurate 8051
 *   emulator or a real CPU context switch.
 * - hal_context_save() / hal_context_restore() are no-ops.
 * - hal_context_switch() calls scheduler() to update current_task.
 * - hal_context_init_stack_slot() validates slot/size/function and builds an
 *   11-byte Host test frame for stack-inspection/canary tests.
 *
 * @par Simulated Host Context Frame (11 bytes, not the 16-byte SDCC XDATA frame):
 *   [SP+0]  PCH (return address high)
 *   [SP+1]  PCL (return address low)
 *   [SP+2]  PSW
 *   [SP+3]  R0
 *   [SP+4]  R1
 *   [SP+5]  R2
 *   [SP+6]  R3
 *   [SP+7]  R4
 *   [SP+8]  R5
 *   [SP+9]  R6
 *   [SP+10] R7
 *
 * @par Usage:
 * Compile tests with -DHOST_TEST and link this file.
 * The simulation is transparent - RTOS code runs unchanged.
 *
 * @author RTOS Team
 * @date 2026
 */

#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

#include <string.h>

/**
 * @defgroup host_context_constants Context constants
 * @{
 */

/** @brief Size of simulated Host test context frame (not the 8051 SDCC frame) */
#define CONTEXT_FRAME_SIZE 11

/** @} */

/**
 * @defgroup host_tick_state Tick simulation state
 * @{
 */

/* system_ticks and tick_flag are declared in timer.h */

/** @} */

/**
 * @brief Save current task context
 *
 * In host test mode, this is a no-op. Real context save only matters
 * when task_yield() is called, which triggers hal_context_switch().
 *
 * @note Unit tests call scheduler() directly without going through
 *       task_yield(), so no actual context save is needed.
 */
void hal_context_save(void) {
    /* No-op in host test mode: context save is implicit in scheduler() */
}

/**
 * @brief Restore next task context
 *
 * In host test mode, this is a no-op. The scheduler has already
 * updated current_task, so execution continues with the new task.
 *
 * @note On real hardware, this would pop registers from the new task's stack.
 */
void hal_context_restore(void) {
    /* No-op in host test mode: scheduler already updated current_task */
}

/**
 * @brief Perform full context switch
 *
 * In host test mode, this simply calls scheduler() to select the next task.
 * The actual CPU context switching is simulated by the scheduler updating
 * the current_task variable and task states.
 *
 * @par Flow:
 * @code
 * hal_context_switch() -> scheduler() -> current_task updated
 * @endcode
 */
void hal_context_switch(void) {
    scheduler();
}

/**
 * @brief Initialize task stack for first execution
 *
 * Sets up an 11-byte simulated context frame at the top of the task's stack
 * (PCH, PCL, PSW, R0-R7 in descending growth order). This allows stack
 * overflow detection and stack usage analysis to work in tests without
 * claiming instruction- or register-accurate 8051 emulation.
 *
 * @param stack      Stack memory base address
 * @param stack_size Stack size in bytes
 * @param task_func  Task entry function pointer
 *
 * @par Stack layout (8051 compatible):
 * @code
 * [top]     R7 = 0x00
 *           R6 = 0x00
 *           R5 = 0x00
 *           R4 = 0x00
 *           R3 = 0x00
 *           R2 = 0x00
 *           R1 = 0x00
 *           R0 = 0x00
 *           PSW = 0x00 (register bank 0)
 *           PCL = func_addr & 0xFF
 *           PCH = func_addr >> 8
 * [bottom]
 * @endcode
 */
hal_status_t hal_context_init_stack_slot(hal_task_id_t slot, hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    if (slot >= MAX_TASKS || stack == (hal_u8 HAL_XDATA *)HAL_NULL ||
        stack_size < CONTEXT_FRAME_SIZE || task_func == (hal_func_ptr_t)HAL_NULL) {
        return HAL_INVALID_PARAM;
    }
    hal_context_init_stack(stack, stack_size, task_func);
    task_table[slot].stack_ptr = stack + stack_size - CONTEXT_FRAME_SIZE;
    return HAL_OK;
}

void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    hal_u8 HAL_XDATA * sp;
    hal_u16 func_addr;

    if (stack == (hal_u8 HAL_XDATA *)HAL_NULL || stack_size < CONTEXT_FRAME_SIZE) {
        return;
    }

    /* Start from top of stack */
    sp = stack + stack_size - 1;

    /* Push fake context frame (all zeros except return address) */
    *sp-- = 0x00;  /* R7 */
    *sp-- = 0x00;  /* R6 */
    *sp-- = 0x00;  /* R5 */
    *sp-- = 0x00;  /* R4 */
    *sp-- = 0x00;  /* R3 */
    *sp-- = 0x00;  /* R2 */
    *sp-- = 0x00;  /* R1 */
    *sp-- = 0x00;  /* R0 */
    *sp-- = 0x00;  /* PSW (register bank 0) */

    /* Push return address (task_func) as if ISR is returning to it */
    func_addr = (hal_u16)(uintptr_t)task_func;
    *sp-- = (hal_u8)(func_addr & 0xFF);      /* PCL (low byte) */
    *sp-- = (hal_u8)(func_addr >> 8);         /* PCH (high byte) */
}

/**
 * @brief Simulate one system tick
 *
 * Increments the system tick counter, sets the tick flag, and processes
 * timer events. This drives the RTOS time base in host tests.
 */
void host_test_tick(void) {
    system_ticks++;
    tick_flag = 1;
    timer_process_ticks();
}

/**
 * @brief Simulate N system ticks
 *
 * @param n Number of ticks to simulate
 */
void host_test_tick_n(uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        host_test_tick();
    }
}

/**
 * @brief Simulate task yield
 *
 * Triggers the scheduler to select the next task.
 */
void host_test_yield(void) {
    scheduler();
}

/**
 * @brief Simulate task delay
 *
 * Advances ticks and runs scheduler to simulate the passage of time.
 *
 * @param ticks Number of ticks to delay
 */
void host_test_delay(uint32_t ticks) {
    uint32_t i;
    for (i = 0; i < ticks; i++) {
        host_test_tick();
        scheduler();
    }
}

/**
 * @brief Reset simulation state
 *
 * Clears tick counters. Call this between tests to ensure clean state.
 */
void host_test_reset(void) {
    system_ticks = 0;
    tick_flag = 0;
}

/**
 * @brief Initialize hardware timer (stub)
 *
 * No-op in host mode; timer is simulated via host_test_tick().
 */
void hal_timer_init(void) {
    /* No-op: timer is simulated via host_test_tick() */
}

/**
 * @brief Get current tick count
 *
 * @return Current value of system_ticks
 */
hal_tick_count_t hal_get_tick_count(void) {
    return system_ticks;
}

/**
 * @brief Timer interrupt service routine (stub)
 *
 * In host mode, this is called indirectly via host_test_tick().
 */
void hal_timer_isr(void) {
    timer_process_ticks();
}

/**
 * @brief Get simulated stack pointer for a task
 *
 * Test utility to inspect where a task's simulated SP would be.
 *
 * @param task_id Task ID to inspect
 * @return Stack pointer value from TCB (NULL if invalid task_id)
 */
const hal_u8 * host_test_get_stack_ptr(hal_task_id_t task_id) {
    if (task_id >= MAX_TASKS) {
        return (const hal_u8 *)HAL_NULL;
    }
    return (const hal_u8 *)task_table[task_id].stack_ptr;
}

/**
 * @brief Get simulated stack base for a task
 *
 * @param task_id Task ID to inspect
 * @return Stack base address from TCB (NULL if invalid task_id)
 */
const hal_u8 * host_test_get_stack_base(hal_task_id_t task_id) {
    if (task_id >= MAX_TASKS) {
        return (const hal_u8 *)HAL_NULL;
    }
    return (const hal_u8 *)task_table[task_id].stack_base;
}

/**
 * @brief Verify context frame integrity
 *
 * Checks that a task's stack contains a valid context frame.
 * Useful for detecting stack corruption in tests.
 *
 * @param task_id Task ID to check
 * @return HAL_TRUE if frame is valid, HAL_FALSE otherwise
 */
hal_bool host_test_verify_context_frame(hal_task_id_t task_id) {
    hal_u8 HAL_XDATA * sp;
    hal_u16 func_addr;
    hal_u8 i;

    if ((hal_u32)task_id >= (hal_u32)MAX_TASKS) {
        return HAL_FALSE;
    }
    if (task_table[task_id].task_func == (task_func_t)HAL_NULL ||
        task_table[task_id].stack_base == (hal_u8 HAL_XDATA *)HAL_NULL ||
        task_table[task_id].stack_size < CONTEXT_FRAME_SIZE) {
        return HAL_FALSE;
    }

    sp = task_table[task_id].stack_ptr;
    if (sp != task_table[task_id].stack_base + task_table[task_id].stack_size - CONTEXT_FRAME_SIZE) {
        return HAL_FALSE;
    }

    func_addr = (hal_u16)(uintptr_t)task_table[task_id].task_func;
    if (sp[0] != (hal_u8)(func_addr >> 8) || sp[1] != (hal_u8)(func_addr & 0xFF) ||
        sp[2] != 0x00) {
        return HAL_FALSE;
    }
    for (i = 3; i < CONTEXT_FRAME_SIZE; i++) {
        if (sp[i] != 0x00) {
            return HAL_FALSE;
        }
    }
    return HAL_TRUE;
}

/**
 * @brief Get simulated ACC register (always 0 in host mode)
 *
 * @return Current ACC value (0 in simulation)
 */
hal_u8 host_test_get_acc(void) {
    return 0;
}

/**
 * @brief Set simulated ACC register (no-op in host mode)
 *
 * @param value ACC value to set
 */
void host_test_set_acc(hal_u8 value) {
    (void)value;
}

/**
 * @brief Get simulated SFRs for inspection (returns NULL in simple mode)
 *
 * @param task_id Task ID to inspect
 * @return NULL (SFRs not tracked in simple simulation)
 */
const void * host_test_get_sfrs(hal_task_id_t task_id) {
    (void)task_id;
    return (const void *)HAL_NULL;
}

/**
 * @brief Get current simulated SFRs (returns NULL in simple mode)
 *
 * @return NULL (SFRs not tracked in simple simulation)
 */
const void * host_test_get_current_sfrs(void) {
    return (const void *)HAL_NULL;
}
