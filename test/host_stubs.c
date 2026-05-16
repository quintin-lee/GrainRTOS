// ============================================================
// Host Test Simulation Stubs
// ============================================================
// Provides simulated context switching and tick processing
// for running RTOS tests on x86/Linux.

#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"

#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

void host_test_tick(void) {
    system_ticks++;
    tick_flag = 1;
    timer_process_ticks();
}

void host_test_tick_n(uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        host_test_tick();
    }
}

void host_test_yield(void) {
    scheduler();
}

void host_test_delay(uint32_t ticks) {
    uint32_t i;
    for (i = 0; i < ticks; i++) {
        host_test_tick();
        scheduler();
    }
}

void host_test_reset(void) {
    system_ticks = 0;
    tick_flag = 0;
}

void hal_context_switch(void) {
    scheduler();
}

void hal_context_save(void) {
    // No-op: context save is handled by hardware on real targets
}

void hal_context_restore(void) {
    // No-op: context restore is handled by hardware on real targets
}

void hal_context_init_stack(hal_u8 HAL_XDATA * stack, hal_size_t stack_size, hal_func_ptr_t task_func) {
    // No-op: stack initialization is not needed for host testing
    (void)stack; (void)stack_size; (void)task_func;
}

void hal_timer_init(void) {
    // No-op: timer is simulated via host_test_tick()
}

hal_tick_count_t hal_get_tick_count(void) {
    return system_ticks;
}
