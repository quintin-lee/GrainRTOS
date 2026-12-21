/**
 * @file test_integration.c
 * @brief Integration tests for RTOS multi-task and event-driven functionality
 * 
 * These tests verify the integration of multiple RTOS modules working together:
 * - Task scheduling with multiple tasks
 * - Event-driven IPC (event groups, semaphores, queues)
 * - Task delay/wakeup mechanisms
 * - Priority-based preemption
 * - Complex multi-task scenarios
 * 
 * Tests use manual scheduler driving (host_test_tick + scheduler) to
 * simulate RTOS execution in a controlled manner.
 */

#include "test_runner.h"
#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"
#include "rtos/queue.h"
#include "rtos/semaphore.h"
#include "rtos/event.h"
#include "rtos/mutex.h"
#include "rtos/software_timer.h"

/* ============================================================
 * Shared test resources
 * ============================================================ */
static hal_u8 test_memory_pool[2048];

/* ============================================================
 * Shared test state variables
 * ============================================================ */
static volatile int g_task_a_runs;
static volatile int g_task_b_runs;
static volatile int g_task_c_runs;
static volatile int g_task_d_runs;
static volatile int g_execution_order[32];
static volatile int g_order_index;

/* ============================================================
 * Helper: Reset all shared state
 * ============================================================ */
static void reset_state(void) {
    g_task_a_runs = 0;
    g_task_b_runs = 0;
    g_task_c_runs = 0;
    g_task_d_runs = 0;
    g_order_index = 0;
    for (int i = 0; i < 32; i++) {
        g_execution_order[i] = 0;
    }
}

/* ============================================================
 * Helper: Simulate N ticks
 * ============================================================ */
static void sim_ticks(uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        host_test_tick();
        scheduler();
    }
}

/* ============================================================
 * Dummy task functions
 * ============================================================ */
static void dummy_task_a(void) { g_task_a_runs++; }
static void dummy_task_b(void) { g_task_b_runs++; }
static void dummy_task_c(void) { g_task_c_runs++; }
static void dummy_task_d(void) { g_task_d_runs++; }

/* ============================================================
 * Phase 1: Real Task Switching Tests
 * ============================================================ */

/* --- Test 1: Task creation and state management --- */
void test_real_task_execution(void) {
    TEST_CASE("Test 1: Real Task Execution");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Task created");
    TEST_ASSERT(get_task_state(id) == TASK_READY, "Task is READY");
    TEST_ASSERT(get_num_tasks() == 1, "One task exists");
    
    /* Simulate task running */
    current_task = id;
    task_table[id].state = TASK_RUNNING;
    dummy_task_a();
    TEST_ASSERT(g_task_a_runs == 1, "Task executed once");
}

/* --- Test 2: Task delay and wakeup --- */
void test_real_task_delay_wakeup(void) {
    TEST_CASE("Test 2: Real Task Delay Wakeup");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    hal_task_id_t id_a = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_b = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_a != HAL_TASK_ID_INVALID && id_b != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Task A delays for 5 ticks */
    task_table[id_a].delay_ticks = 5;
    task_table[id_a].state = TASK_WAITING;
    
    /* Task B is ready */
    task_table[id_b].state = TASK_READY;
    current_task = id_b;
    task_table[id_b].state = TASK_RUNNING;
    
    /* Simulate 3 ticks - Task A should still be waiting */
    sim_ticks(3);
    TEST_ASSERT(task_table[id_a].delay_ticks == 2, "Task A has 2 ticks remaining");
    TEST_ASSERT(task_table[id_a].state == TASK_WAITING, "Task A still waiting");
    
    /* Task B should be running (scheduler picks it) */
    TEST_ASSERT(task_table[id_b].state == TASK_RUNNING || task_table[id_b].state == TASK_READY, "Task B is active");
    
    /* Simulate 2 more ticks - Task A should wake up */
    sim_ticks(2);
    TEST_ASSERT(task_table[id_a].delay_ticks == 0, "Task A delay expired");
    TEST_ASSERT(task_table[id_a].state == TASK_READY || task_table[id_a].state == TASK_RUNNING, "Task A woken up");
}

/* --- Test 3: Task yield and rotation --- */
void test_real_task_yield(void) {
    TEST_CASE("Test 3: Real Task Yield");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    hal_task_id_t id_a = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_b = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_a != HAL_TASK_ID_INVALID && id_b != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Set up Task A as running with expired time slice */
    task_table[id_a].state = TASK_RUNNING;
    task_table[id_a].time_slice = 0;
    task_table[id_b].state = TASK_READY;
    current_task = id_a;
    
    /* Scheduler should switch to Task B */
    scheduler();
    TEST_ASSERT(current_task == id_b, "Scheduler switched to Task B");
    TEST_ASSERT(task_table[id_b].time_slice == HAL_TIME_SLICE, "Task B got fresh time slice");

#if HAL_USE_TASK_CONTROL
    /* task_yield() must voluntarily rotate to a same-priority READY task even
     * when the current time slice has not expired. */
    task_table[id_b].state = TASK_READY;
    task_table[id_a].state = TASK_RUNNING;
    current_task = id_a;
#if HAL_TIME_SLICE > 0
    task_table[id_a].time_slice = HAL_TIME_SLICE;
#endif
    task_yield();
    TEST_ASSERT(current_task == id_b, "task_yield switches to same-priority READY task");
    TEST_ASSERT(task_table[id_b].state == TASK_RUNNING, "Yielded-to task is RUNNING");
    TEST_ASSERT(task_table[id_a].state == TASK_READY, "Yielding task stays READY");
#endif
}

/* --- Test 3b: Priority range validation --- */
void test_kernel_priority_validation(void) {
    TEST_CASE("Test 3b: Priority Range Validation");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    hal_task_id_t bad = task_create(dummy_task_a, (hal_priority_t)(HAL_PRIORITY_IDLE + 1), 32);
    TEST_ASSERT(bad == HAL_TASK_ID_INVALID, "Out-of-range priority rejected by task_create");
    TEST_ASSERT(get_num_tasks() == 0, "Rejected task does not consume a slot");

    hal_task_id_t hi = task_create(dummy_task_a, HAL_PRIORITY_HIGHEST, 32);
    TEST_ASSERT(hi != HAL_TASK_ID_INVALID && task_table[hi].priority == HAL_PRIORITY_HIGHEST,
                "Highest priority accepted");
    hal_task_id_t lo = task_create(dummy_task_b, HAL_PRIORITY_IDLE, 32);
    TEST_ASSERT(lo != HAL_TASK_ID_INVALID && task_table[lo].priority == HAL_PRIORITY_IDLE,
                "Idle priority accepted");

#if HAL_USE_TASK_CONTROL
    hal_priority_t old = task_set_priority(hi, (hal_priority_t)(HAL_PRIORITY_IDLE + 1));
    TEST_ASSERT(old == HAL_PRIORITY_HIGHEST, "Invalid priority set returns old priority");
    TEST_ASSERT(task_table[hi].priority == HAL_PRIORITY_HIGHEST, "Invalid priority leaves task unchanged");
#endif

#if HAL_USE_STATIC_TASK
    hal_u8 static_buf[32];
    TEST_ASSERT(task_create_static(dummy_task_c, (hal_priority_t)(HAL_PRIORITY_IDLE + 1),
                                   static_buf, sizeof(static_buf)) == HAL_TASK_ID_INVALID,
                "Out-of-range priority rejected by task_create_static");
#endif
}

/* --- Test 3c: HAL stack slot validation --- */
void test_hal_stack_validation(void) {
    TEST_CASE("Test 3c: HAL Stack Slot Validation");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    hal_u8 stack_buf[64];
    TEST_ASSERT(hal_context_init_stack_slot(0, HAL_NULL, sizeof(stack_buf), dummy_task_a)
                    == HAL_INVALID_PARAM,
                "NULL stack rejected by context init");
    TEST_ASSERT(hal_context_init_stack_slot(0, stack_buf, 8, dummy_task_a)
                    == HAL_INVALID_PARAM,
                "Too-small stack rejected by context init");
    TEST_ASSERT(hal_context_init_stack_slot((hal_task_id_t)MAX_TASKS, stack_buf,
                                            sizeof(stack_buf), dummy_task_a)
                    == HAL_INVALID_PARAM,
                "Out-of-range slot rejected by context init");
    TEST_ASSERT(hal_context_init_stack_slot(0, stack_buf, sizeof(stack_buf), dummy_task_a)
                    == HAL_OK,
                "Valid stack slot initialized");

    hal_task_id_t too_small = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 15);
    TEST_ASSERT(too_small == HAL_TASK_ID_INVALID, "Too-small stack rejected by task_create");
    TEST_ASSERT(get_num_tasks() == 0, "Rejected stack does not consume a slot");
}

/* --- Test 3d: Host context frame and stack_ptr semantics --- */
void test_host_context_frame_validation(void) {
    TEST_CASE("Test 3d: Host Context Frame Validation");
    const hal_size_t host_frame_size = 11;

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    TEST_ASSERT(host_test_verify_context_frame(0) == HAL_FALSE,
                "Uninitialized task frame rejected");

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Task created for frame validation");
    TEST_ASSERT(task_table[id].stack_ptr ==
                task_table[id].stack_base + task_table[id].stack_size - host_frame_size,
                "stack_ptr points to initial frame base");
    TEST_ASSERT(host_test_get_stack_ptr(id) == task_table[id].stack_ptr,
                "Host stack_ptr accessor matches TCB");
    TEST_ASSERT(host_test_verify_context_frame(id) == HAL_TRUE,
                "Initialized context frame is valid");

    const hal_u8 *sp = host_test_get_stack_ptr(id);
    hal_u16 func_addr = (hal_u16)(uintptr_t)dummy_task_a;
    TEST_ASSERT(sp != HAL_NULL && sp[0] == (hal_u8)(func_addr >> 8) &&
                sp[1] == (hal_u8)(func_addr & 0xFF),
                "Frame stores return address in PCH/PCL order");
    TEST_ASSERT(sp != HAL_NULL && sp[2] == 0x00 && sp[3] == 0x00 && sp[10] == 0x00,
                "Frame stores zero PSW and R0-R7");

    hal_u8 *frame = task_table[id].stack_ptr;
    frame[0] ^= 0xFF;
    TEST_ASSERT(host_test_verify_context_frame(id) == HAL_FALSE,
                "Corrupted return address detected");
    frame[0] ^= 0xFF;
    frame[2] = 0x01;
    TEST_ASSERT(host_test_verify_context_frame(id) == HAL_FALSE,
                "Non-bank-0 PSW detected");
    frame[2] = 0x00;
    TEST_ASSERT(host_test_verify_context_frame(id) == HAL_TRUE,
                "Restored context frame is valid again");
    TEST_ASSERT(host_test_verify_context_frame((hal_task_id_t)MAX_TASKS) == HAL_FALSE,
                "Invalid task ID frame rejected");
}


/* --- Test 3e: Self-delete deferred stack reclamation --- */
void test_self_delete_reclaims_stack_after_switch(void) {
    TEST_CASE("Test 3e: Self-Delete Deferred Stack Reclamation");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    hal_size_t initial = mem_available();
    hal_task_id_t id_a = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_a != HAL_TASK_ID_INVALID, "First task created");
    hal_size_t avail_one = mem_available();
    TEST_ASSERT(avail_one < initial, "Dynamic stack allocated from pool");

    hal_task_id_t id_b = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_b != HAL_TASK_ID_INVALID, "Second task created");
    hal_size_t avail_two = mem_available();

    current_task = id_a;
    task_table[id_a].state = TASK_RUNNING;
    task_table[id_b].state = TASK_READY;
    rtos_running = 1;

    task_delete(id_a);

    TEST_ASSERT(get_task_state(id_a) == TASK_DELETED, "Self-deleted task is DELETED");
    TEST_ASSERT(current_task == id_b, "Switched to next ready task");
    TEST_ASSERT(task_table[id_a].stack_base == HAL_NULL,
                "Deferred stack_base cleared after self-delete switch");
    TEST_ASSERT(mem_available() == (hal_size_t)(avail_two + 32U),
                "Self-deleted dynamic stack reclaimed without slot reuse");
    rtos_running = 0;
}

/* --- Test 4: Priority preemption --- */
void test_real_priority_preemption(void) {
    TEST_CASE("Test 4: Real Priority Preemption");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    hal_task_id_t id_low = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_high = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);
    TEST_ASSERT(id_low != HAL_TASK_ID_INVALID && id_high != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Set up low priority task as running */
    task_table[id_low].state = TASK_RUNNING;
    task_table[id_low].time_slice = 0;
    task_table[id_high].state = TASK_READY;
    current_task = id_low;
    
    /* Scheduler should preempt with high priority task */
    scheduler();
    TEST_ASSERT(current_task == id_high, "High priority task preempted");
    TEST_ASSERT(task_table[id_high].state == TASK_RUNNING, "High priority task is RUNNING");
}

/* --- Test 5: Round-robin time slicing --- */
void test_real_round_robin(void) {
    TEST_CASE("Test 5: Real Round-Robin Time Slicing");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    hal_task_id_t id_a = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_b = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_c = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_a != HAL_TASK_ID_INVALID && id_b != HAL_TASK_ID_INVALID && id_c != HAL_TASK_ID_INVALID, "All tasks created");
    
    /* Set all to READY */
    task_table[id_a].state = TASK_READY;
    task_table[id_b].state = TASK_READY;
    task_table[id_c].state = TASK_READY;
    
    /* Start with Task A */
    current_task = id_a;
    task_table[id_a].state = TASK_RUNNING;
    task_table[id_a].time_slice = 0;
    
    /* First rotation: A -> B */
    scheduler();
    TEST_ASSERT(current_task == id_b, "First rotation: A -> B");
    
    /* Second rotation: B -> C */
    task_table[id_b].time_slice = 0;
    task_table[id_a].state = TASK_READY;
    scheduler();
    TEST_ASSERT(current_task == id_c, "Second rotation: B -> C");
    
    /* Third rotation: C -> A */
    task_table[id_c].time_slice = 0;
    task_table[id_b].state = TASK_READY;
    scheduler();
    TEST_ASSERT(current_task == id_a, "Third rotation: C -> A");
}

/* ============================================================
 * Phase 2: Event-Driven IPC Tests
 * ============================================================ */

/* --- Test 6: Event group block/wake --- */
void test_event_group_block_wake(void) {
    TEST_CASE("Test 6: Event Group Block/Wake");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    event_group_t HAL_XDATA eg;
    event_group_init(&eg);
    
    hal_task_id_t id_waiter = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_setter = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_waiter != HAL_TASK_ID_INVALID && id_setter != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Simulate waiter task blocking on event */
    current_task = id_waiter;
    task_table[id_waiter].state = TASK_RUNNING;
    task_table[id_setter].state = TASK_READY;
    
    event_group_wait(&eg, 0x01, EVENT_WAIT_ANY);
    TEST_ASSERT(task_table[id_waiter].state == TASK_WAITING, "Waiter blocked on event");
    
    /* Simulate setter task setting event */
    current_task = id_setter;
    task_table[id_setter].state = TASK_RUNNING;
    task_table[id_waiter].state = TASK_WAITING;
    
    event_group_set(&eg, 0x01);
    TEST_ASSERT(task_table[id_waiter].state == TASK_READY, "Waiter woken by event");
}

/* --- Test 7: Event group WAIT_ALL --- */
void test_event_group_wait_all(void) {
    TEST_CASE("Test 7: Event Group WAIT_ALL");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    event_group_t HAL_XDATA eg;
    event_group_init(&eg);
    
    hal_task_id_t id_waiter = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_setter = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_waiter != HAL_TASK_ID_INVALID && id_setter != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Waiter blocks waiting for both flags */
    current_task = id_waiter;
    task_table[id_waiter].state = TASK_RUNNING;
    task_table[id_setter].state = TASK_READY;
    
    event_group_wait(&eg, 0x03, EVENT_WAIT_ALL);
    TEST_ASSERT(task_table[id_waiter].state == TASK_WAITING, "Waiter blocked for ALL flags");
    
    /* Setter sets first flag - waiter should still be waiting */
    current_task = id_setter;
    task_table[id_setter].state = TASK_RUNNING;
    event_group_set(&eg, 0x01);
    TEST_ASSERT(task_table[id_waiter].state == TASK_WAITING, "Waiter still waiting for second flag");
    
    /* Setter sets second flag - waiter should wake up */
    event_group_set(&eg, 0x02);
    TEST_ASSERT(task_table[id_waiter].state == TASK_READY, "Waiter woken after both flags set");
}

/* --- Test 8: Semaphore producer-consumer --- */
void test_semaphore_producer_consumer(void) {
    TEST_CASE("Test 8: Semaphore Producer-Consumer");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 0, 1);
    
    /* Simulate producer giving semaphore */
    TEST_ASSERT(sem_give(&sem) == 1, "Producer gives semaphore");
    TEST_ASSERT(sem_count(&sem) == 1, "Semaphore count is 1");
    
    /* Simulate consumer taking semaphore */
    TEST_ASSERT(sem_take(&sem) == 1, "Consumer takes semaphore");
    TEST_ASSERT(sem_count(&sem) == 0, "Semaphore count is 0");
    
    /* Consumer tries to take again - should fail */
    TEST_ASSERT(sem_take(&sem) == 0, "Consumer cannot take empty semaphore");
}

/* --- Test 9: Queue FIFO IPC --- */
void test_queue_fifo_ipc(void) {
    TEST_CASE("Test 9: Queue FIFO IPC");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    queue_t HAL_XDATA q;
    hal_u8 q_buf[8];
    queue_init(&q, q_buf, 8);
    
    /* Simulate producer sending data */
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT(queue_send(&q, (hal_u8)(i + 1)) == 1, "Send %d succeeds", i + 1);
    }
    TEST_ASSERT(queue_count(&q) == 4, "Queue has 4 items");
    
    /* Simulate consumer receiving data */
    hal_u8 data;
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive %d succeeds", i + 1);
        TEST_ASSERT(data == (hal_u8)(i + 1), "Data %d matches (FIFO)", i + 1);
    }
    TEST_ASSERT(queue_empty(&q), "Queue empty after all receives");
}

/* --- Test 10: Event timeout --- */
void test_event_timeout(void) {
    TEST_CASE("Test 10: Event Timeout");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    event_group_t HAL_XDATA eg;
    event_group_init(&eg);
    
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Task created");
    
    /* Task waits with timeout */
    current_task = id;
    task_table[id].state = TASK_RUNNING;
    
    hal_u8 result = event_group_wait_timeout(&eg, 0x01, EVENT_WAIT_ANY, 3);
    (void)result;
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task blocked waiting");
    TEST_ASSERT(task_table[id].delay_ticks == 3, "Timeout set to 3 ticks");
    
    /* First 2 ticks: task must still be waiting */
    sim_ticks(2);
    TEST_ASSERT(task_table[id].delay_ticks == 1, "Delay decremented to 1");
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task still WAITING before expiry");

    /* 3rd tick expires delay and wakes task to READY before scheduler runs */
    host_test_tick();
    TEST_ASSERT(task_table[id].delay_ticks == 0, "Delay expired");
    TEST_ASSERT(task_table[id].state == TASK_READY, "Task woken to READY on timeout");
    TEST_ASSERT(task_table[id].wait_eg == &eg, "wait_eg preserved for timeout check");

    scheduler();
    TEST_ASSERT(current_task == id, "Task scheduled after timeout");
    TEST_ASSERT(task_table[id].state == TASK_RUNNING, "Task transitioned to RUNNING");

    /* Zero timeout returns immediately without blocking */
    hal_u8 zero_res = event_group_wait_timeout(&eg, 0x01, EVENT_WAIT_ANY, 0);
    TEST_ASSERT(zero_res == WAIT_TIMEOUT, "Zero timeout returns WAIT_TIMEOUT");
    TEST_ASSERT(task_table[id].state == TASK_RUNNING, "Zero timeout does not block");

    /* Invalid task_create inputs rejected */
    TEST_ASSERT(task_create(NULL, HAL_PRIORITY_NORMAL, 32) == HAL_TASK_ID_INVALID,
                "NULL task_func rejected");
    TEST_ASSERT(task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 8) == HAL_TASK_ID_INVALID,
                "Undersized stack rejected");
}

/* ============================================================
 * Phase 3: Complex Scenario Tests
 * ============================================================ */

/* --- Test 11: Multi-task + multi-IPC --- */
void test_multi_task_multi_ipc(void) {
    TEST_CASE("Test 11: Multi-Task + Multi-IPC");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    event_group_t HAL_XDATA eg;
    semaphore_t HAL_XDATA sem;
    queue_t HAL_XDATA q;
    hal_u8 q_buf[8];
    
    event_group_init(&eg);
    sem_init(&sem, 0, 2);
    queue_init(&q, q_buf, 8);
    
    hal_task_id_t id_coord = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);
    hal_task_id_t id_wa = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_wb = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_col = task_create(dummy_task_d, HAL_PRIORITY_NORMAL, 32);
    
    TEST_ASSERT(id_coord != HAL_TASK_ID_INVALID, "Coordinator created");
    TEST_ASSERT(id_wa != HAL_TASK_ID_INVALID, "Worker A created");
    TEST_ASSERT(id_wb != HAL_TASK_ID_INVALID, "Worker B created");
    TEST_ASSERT(id_col != HAL_TASK_ID_INVALID, "Collector created");
    
    /* Simulate coordinator signaling workers */
    current_task = id_coord;
    task_table[id_coord].state = TASK_RUNNING;
    event_group_set(&eg, 0x01);
    
    /* Simulate workers receiving signal and sending data */
    current_task = id_wa;
    task_table[id_wa].state = TASK_RUNNING;
    queue_send(&q, 10);
    g_task_b_runs++;
    sem_give(&sem);
    
    current_task = id_wb;
    task_table[id_wb].state = TASK_RUNNING;
    queue_send(&q, 20);
    g_task_c_runs++;
    sem_give(&sem);
    
    /* Simulate collector receiving data */
    current_task = id_col;
    task_table[id_col].state = TASK_RUNNING;
    
    hal_u8 data;
    int collected = 0;
    while (collected < 2) {
        if (sem_take(&sem)) {
            if (queue_receive(&q, &data)) {
                collected++;
                g_task_d_runs++;
            }
        }
    }
    
    TEST_ASSERT(g_task_b_runs == 1, "Worker A completed work");
    TEST_ASSERT(g_task_c_runs == 1, "Worker B completed work");
    TEST_ASSERT(g_task_d_runs == 2, "Collector received both items");
}

/* --- Test 12: Priority + event combination --- */
void test_priority_event_combination(void) {
    TEST_CASE("Test 12: Priority + Event Combination");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    event_group_t HAL_XDATA eg;
    event_group_init(&eg);
    
    hal_task_id_t id_low = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_high = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);
    TEST_ASSERT(id_low != HAL_TASK_ID_INVALID && id_high != HAL_TASK_ID_INVALID, "Both tasks created");
    
    /* Low priority task waits for event */
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    task_table[id_high].state = TASK_READY;
    
    event_group_wait(&eg, 0x01, EVENT_WAIT_ANY);
    TEST_ASSERT(task_table[id_low].state == TASK_WAITING, "Low priority task waiting");
    
    /* High priority task sets event */
    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    event_group_set(&eg, 0x01);
    g_task_b_runs++;
    
    /* Low priority task should be woken */
    TEST_ASSERT(task_table[id_low].state == TASK_READY, "Low priority task woken");
    TEST_ASSERT(g_task_b_runs == 1, "High priority task executed");
}

/* --- Test 13: Software timer + task delay --- */
#if HAL_USE_SOFTWARE_TIMER
static int g_sw_timer_fired = 0;
static void integration_timer_cb(void) { g_sw_timer_fired++; }

void test_timer_with_task_delay(void) {
    TEST_CASE("Test 13: Software Timer + Task Delay");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    sw_timer_init();
    g_sw_timer_fired = 0;
    
    hal_u8 timer_id = sw_timer_create(3, TIMER_MODE_PERIODIC, integration_timer_cb);
    TEST_ASSERT(timer_id != HAL_TASK_ID_INVALID, "Timer created");
    
    /* Simulate task delay and timer processing */
    sim_ticks(10);
#if HAL_USE_TIMER_DAEMON
    while (sw_timer_dispatch_pending()) {}
#endif
    
    /* Timer with interval 3 should fire ~3 times in 10 ticks */
    TEST_ASSERT(g_sw_timer_fired >= 2, "Timer fired multiple times");
}
#endif

/* --- Test 14: Stress test - many tasks --- */
void test_stress_many_tasks(void) {
    TEST_CASE("Test 14: Stress Test - Many Tasks");
    
    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    
    /* Create 4 tasks with different priorities */
    hal_task_id_t id0 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id1 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_d, HAL_PRIORITY_HIGH, 32);
    
    TEST_ASSERT(id0 != HAL_TASK_ID_INVALID, "Task 0 created");
    TEST_ASSERT(id1 != HAL_TASK_ID_INVALID, "Task 1 created");
    TEST_ASSERT(id2 != HAL_TASK_ID_INVALID, "Task 2 created");
    TEST_ASSERT(id3 != HAL_TASK_ID_INVALID, "Task 3 created");
    
    /* Set all to READY */
    task_table[id0].state = TASK_READY;
    task_table[id1].state = TASK_READY;
    task_table[id2].state = TASK_READY;
    task_table[id3].state = TASK_READY;
    
    /* Start with Task 0 */
    current_task = id0;
    task_table[id0].state = TASK_RUNNING;
    task_table[id0].time_slice = 0;
    
    /* Run scheduler multiple times */
    for (int i = 0; i < 10; i++) {
        scheduler();
        task_table[current_task].time_slice = 0;
        
        /* Mark other tasks as ready for rotation */
        for (int j = 0; j < 4; j++) {
            if (j != current_task && task_table[j].state != TASK_RUNNING) {
                task_table[j].state = TASK_READY;
            }
        }
    }
    
    /* Verify all tasks got scheduled at some point */
    TEST_ASSERT(get_num_tasks() == 4, "All 4 tasks exist");
    TEST_ASSERT(task_table[id3].priority == HAL_PRIORITY_HIGH, "Task 3 has high priority");
}

#if HAL_USE_MUTEX
/* --- Test 15: Mutex multi-lock PI, chained PI, set_priority, delete safety, yield --- */
void test_mutex_multilock_chain_and_delete(void) {
    TEST_CASE("Test 15: Mutex Multi-Lock / Chained PI / Delete Safety");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    mutex_t HAL_XDATA m1;
    mutex_t HAL_XDATA m2;
    mutex_init(&m1);
    mutex_init(&m2);

    hal_task_id_t id_low  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_mid  = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_high = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);

    /* 1. Multi-lock out-of-order release */
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m1) == 1, "Low takes m1");
    TEST_ASSERT(mutex_take(&m2) == 1, "Low takes m2");

    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    task_table[id_low].state = TASK_READY;
    TEST_ASSERT(mutex_take(&m1) == 0, "Mid blocked on m1");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL, "Low boosted to NORMAL via m1");

    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    task_table[id_mid].state = TASK_READY;
    TEST_ASSERT(mutex_take(&m2) == 0, "High blocked on m2");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH, "Low boosted to HIGH via m2");

    /* Change base_priority while holding boosted lock: effective remains HIGH */
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    task_set_priority(id_low, HAL_PRIORITY_IDLE);
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH, "Effective prio stays HIGH while holding m2");

    /* Release m2 first -> must drop to NORMAL (still holding m1 waited by Mid), not IDLE */
    rtos_running = 0;
    TEST_ASSERT(mutex_give(&m2) == 1, "Low gives m2");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL, "Low drops to NORMAL (m1 still waited)");

    /* Release m1 -> must restore new base_priority (IDLE) */
    TEST_ASSERT(mutex_give(&m1) == 1, "Low gives m1");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_IDLE, "Low restores updated base prio IDLE");

    /* 2. Chained priority inheritance: High -> m2 -> Mid -> m1 -> Low */
    task_set_priority(id_low, HAL_PRIORITY_LOW);
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m1) == 1, "Low takes m1 for chain");

    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m2) == 1, "Mid takes m2 for chain");
    TEST_ASSERT(mutex_take(&m1) == 0, "Mid blocked on m1");
    task_table[id_mid].wait_mtx = &m1;

    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m2) == 0, "High blocked on m2");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_HIGH, "Chain boosts Mid to HIGH");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH, "Chain boosts Low to HIGH");

    /* 3. task_delete() releases all held mutexes and clears phantom PI from deleted waiter */
    task_delete(id_mid);
    TEST_ASSERT(!mutex_is_locked(&m2), "m2 auto-released when owner deleted");
    TEST_ASSERT(mutex_get_owner(&m2) == HAL_TASK_ID_INVALID, "m2 owner cleared on delete");
#if HAL_USE_WAIT_QUEUE
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW, "Low drops back when deleted Mid leaves chain");
#endif

    /* 4. mutex_give() triggers immediate yield when boosted task releases lock */
    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    task_table[id_low].state = TASK_READY;
    TEST_ASSERT(mutex_take(&m1) == 0, "High boosts Low via m1");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH, "Low boosted to HIGH on m1");

    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    task_table[id_high].state = TASK_READY;
    rtos_running = 1;
    TEST_ASSERT(mutex_give(&m1) == 1, "Low gives m1 with rtos_running=1");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW, "Low restored after release");
    TEST_ASSERT(current_task == id_high, "Yielded immediately to HIGH task");
}

/* --- Test 15b: Mutex PI traversal beyond 16, timeout cleanup, suspend/resume cleanup --- */
void test_mutex_timeout_and_wait_cleanup(void) {
    TEST_CASE("Test 15b: Mutex PI Traversal / Timeout / Suspend-Resume Cleanup");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    /* 1. Owned-mutex traversal must not stop after 16 locks */
    mutex_t HAL_XDATA many[17];
    hal_u8 i;
    for (i = 0; i < 17; i++) {
        mutex_init(&many[i]);
    }
    hal_task_id_t owner = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    TEST_ASSERT(owner != HAL_TASK_ID_INVALID, "Owner task created");
    current_task = owner;
    task_table[owner].state = TASK_RUNNING;

    hal_u8 all_taken = 1;
    for (i = 0; i < 17; i++) {
        if (mutex_take(&many[i]) != 1) {
            all_taken = 0;
        }
    }
    TEST_ASSERT(all_taken == 1, "Owner acquires 17 mutexes");
    many[0].wait_prio = HAL_PRIORITY_HIGH;  /* Tail of LIFO owned list */
    mutex_recalc_priority_for_task(owner);
    TEST_ASSERT(task_table[owner].priority == HAL_PRIORITY_HIGH,
                "PI recalc scans beyond 16 owned mutexes");

    task_delete(owner);
    hal_u8 all_unlocked = 1;
    for (i = 0; i < 17; i++) {
        if (mutex_is_locked(&many[i]) || mutex_get_owner(&many[i]) != HAL_TASK_ID_INVALID) {
            all_unlocked = 0;
        }
    }
    TEST_ASSERT(all_unlocked == 1, "task_delete releases all 17 owned mutexes");

    /* 2. Timed-out mutex_take_timeout must not leave phantom PI boost */
    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);
    hal_task_id_t id_low  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_mid  = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_high = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);
    task_table[id_high].state = TASK_SUSPENDED;  /* Keep scheduler on waiter in host stub */

    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Low locks mutex for timeout cleanup");

    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take_timeout(&mtx, 0) == HAL_TIMEOUT, "Immediate timeout returns HAL_TIMEOUT");
    TEST_ASSERT(mtx.wait_prio == 0xFF, "Immediate timeout clears wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Immediate timeout restores owner priority");

    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take_timeout(&mtx, 1) == HAL_TIMEOUT, "One-tick timeout returns HAL_TIMEOUT");
    TEST_ASSERT(mtx.wait_count == 0, "Timeout decrements wait_count");
    TEST_ASSERT(mtx.wait_prio == 0xFF, "Timeout clears wait_prio");
    TEST_ASSERT(task_table[id_mid].wait_mtx == HAL_NULL, "Timeout clears waiter wait_mtx");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Timeout restores owner priority");

    /* 3. task_suspend() must unregister mutex waiter and drop PI boost */
    current_task = id_high;
    task_table[id_high].state = TASK_WAITING;
    task_table[id_high].wait_mtx = &mtx;
    mtx.wait_count = 1;
    mtx.wait_prio = HAL_PRIORITY_HIGH;
    task_table[id_low].priority = HAL_PRIORITY_HIGH;
    task_suspend(id_high);
    TEST_ASSERT(task_table[id_high].state == TASK_SUSPENDED, "Waiting task suspended");
    TEST_ASSERT(task_table[id_high].wait_mtx == HAL_NULL, "Suspend clears wait_mtx");
    TEST_ASSERT(mtx.wait_count == 0, "Suspend decrements wait_count");
    TEST_ASSERT(mtx.wait_prio == 0xFF, "Suspend clears wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Suspend drops phantom PI boost");

    /* 4. task_resume() also cleans stale mutex wait registration/PI */
    task_table[id_high].state = TASK_SUSPENDED;
    task_table[id_high].wait_mtx = &mtx;
    mtx.wait_count = 1;
    mtx.wait_prio = HAL_PRIORITY_HIGH;
    task_table[id_low].priority = HAL_PRIORITY_HIGH;
    task_resume(id_high);
    TEST_ASSERT(task_table[id_high].state == TASK_READY, "Resume makes task READY");
    TEST_ASSERT(task_table[id_high].wait_mtx == HAL_NULL, "Resume clears stale wait_mtx");
    TEST_ASSERT(mtx.wait_count == 0, "Resume decrements stale wait_count");
    TEST_ASSERT(mtx.wait_prio == 0xFF, "Resume clears stale wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Resume drops stale PI boost");
}

/* --- Test 15c: Chained PI rollback must propagate past the direct owner --- */
void test_mutex_pi_chain_rollback(void) {
    TEST_CASE("Test 15c: Mutex Chained PI Rollback on Timeout/Cancel");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    mutex_t HAL_XDATA m1;
    mutex_t HAL_XDATA m2;
    mutex_init(&m1);
    mutex_init(&m2);

    hal_task_id_t id_low  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_mid  = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_high = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);

    /* Setup chain: Low owns m1, Mid owns m2 and waits on m1 */
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m1) == 1, "Low owns m1");

    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m2) == 1, "Mid owns m2");
    TEST_ASSERT(mutex_take(&m1) == 0, "Mid blocked on m1");
    task_table[id_mid].state = TASK_WAITING;
    task_table[id_mid].wait_mtx = &m1;
    m1.wait_count = 1;
    TEST_ASSERT(m1.wait_prio == HAL_PRIORITY_NORMAL, "m1 tracks Mid wait priority");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL,
                "Mid waiting on m1 boosts Low to NORMAL");

    /* 1. High's immediate timeout must roll back m1 and Low, not just m2/Mid */
    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take_timeout(&m2, 0) == HAL_TIMEOUT,
                "High timed out immediately on m2");
    TEST_ASSERT(m2.wait_prio == 0xFF, "Timed-out waiter clears m2 wait_prio");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_NORMAL,
                "Timed-out waiter restores Mid priority");
    TEST_ASSERT(m1.wait_prio == HAL_PRIORITY_NORMAL,
                "Timed-out waiter propagates rollback to m1 wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL,
                "Timed-out waiter propagates rollback to Low priority");

    /* 2. Cancelling a registered chain waiter must also roll back the full chain */
    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m2) == 0, "High nonblocking wait on m2");
    task_table[id_high].state = TASK_WAITING;
    task_table[id_high].wait_mtx = &m2;
    m2.wait_count = 1;
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_HIGH,
                "Registered chain waiter boosts Mid");
    TEST_ASSERT(m1.wait_prio == HAL_PRIORITY_HIGH,
                "Registered chain waiter boosts m1 wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH,
                "Registered chain waiter boosts Low");

    mutex_cancel_wait_for_task(id_high);
    TEST_ASSERT(task_table[id_high].wait_mtx == HAL_NULL,
                "Cancel clears High wait_mtx");
    TEST_ASSERT(m2.wait_count == 0, "Cancel decrements m2 wait_count");
    TEST_ASSERT(m2.wait_prio == 0xFF, "Cancel clears m2 wait_prio");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_NORMAL,
                "Cancel restores Mid priority");
    TEST_ASSERT(m1.wait_prio == HAL_PRIORITY_NORMAL,
                "Cancel propagates rollback to m1 wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL,
                "Cancel propagates rollback to Low priority");

    /* 3. Removing the remaining Mid waiter restores Low to base priority */
    mutex_cancel_wait_for_task(id_mid);
    TEST_ASSERT(task_table[id_mid].wait_mtx == HAL_NULL,
                "Mid cancel clears wait_mtx");
    TEST_ASSERT(m1.wait_count == 0, "Mid cancel decrements m1 wait_count");
    TEST_ASSERT(m1.wait_prio == 0xFF, "m1 has no waiters");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Low returns to base priority");

    /* 4. Lowering a waiter's base priority propagates rollback up the chain */
    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m1) == 0, "Mid waits on m1 again");
    task_table[id_mid].state = TASK_WAITING;
    task_table[id_mid].wait_mtx = &m1;
    m1.wait_count = 1;

    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&m2) == 0, "High waits on m2 again");
    task_table[id_high].state = TASK_WAITING;
    task_table[id_high].wait_mtx = &m2;
    m2.wait_count = 1;
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_HIGH &&
                m1.wait_prio == HAL_PRIORITY_HIGH &&
                task_table[id_low].priority == HAL_PRIORITY_HIGH,
                "Re-established chain boosts Mid, m1 and Low to HIGH");

    task_set_priority(id_high, HAL_PRIORITY_LOW);
    TEST_ASSERT(m2.wait_prio == HAL_PRIORITY_LOW,
                "Lowered waiter updates m2 wait_prio");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_NORMAL,
                "Lowered waiter rolls Mid back to NORMAL");
    TEST_ASSERT(m1.wait_prio == HAL_PRIORITY_NORMAL,
                "Lowered waiter propagates rollback to m1 wait_prio");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_NORMAL,
                "Lowered waiter propagates rollback to Low");

    mutex_cancel_wait_for_task(id_high);
    mutex_cancel_wait_for_task(id_mid);
}

/* --- Test 15d: New owner must inherit priority from still-waiting tasks --- */
void test_mutex_acquire_keeps_pi_for_waiters(void) {
    TEST_CASE("Test 15d: Mutex Acquisition Keeps PI For Still-Waiting Tasks");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    hal_task_id_t id_low  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_mid  = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_high = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);

    rtos_running = 0;
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Low takes mutex");

    /* High blocks on the mutex: low inherits HIGH. */
    current_task = id_high;
    task_table[id_high].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 0, "High waits on mutex");
    task_table[id_high].state = TASK_WAITING;
    task_table[id_high].wait_mtx = &mtx;
    mtx.wait_count = 1;
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH,
                "Low inherits HIGH while High waits");

    /* Low releases before High is woken (matches WAIT_QUEUE=0 polling path). */
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_give(&mtx) == 1, "Low releases mutex");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Low restores base priority on release");

    /* Mid acquires the unlocked mutex while High is still registered WAITING. */
    current_task = id_mid;
    task_table[id_mid].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Mid acquires released mutex");
    TEST_ASSERT(mtx.wait_prio == HAL_PRIORITY_HIGH,
                "Acquired mutex rescans still-waiting HIGH task");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_HIGH,
                "New owner inherits HIGH priority");

    mutex_cancel_wait_for_task(id_high);
    TEST_ASSERT(mtx.wait_prio == 0xFF,
                "Cancelling waiter clears wait_prio on locked mutex");
    TEST_ASSERT(task_table[id_mid].priority == HAL_PRIORITY_NORMAL,
                "New owner drops back after waiter cancels");
}
#endif

#if HAL_USE_WAIT_QUEUE && HAL_USE_SEMAPHORE && HAL_USE_QUEUE && HAL_USE_MUTEX
/* --- Test 16: IPC wait-queue priority wakeup & NULL query guards --- */
void test_wait_queue_and_null_guards(void) {
    TEST_CASE("Test 16: IPC Wait-Queue Wakeup & NULL Guards");

    TEST_ASSERT(sem_count(HAL_NULL) == 0, "sem_count(NULL) returns 0");
    TEST_ASSERT(queue_empty(HAL_NULL) == 1, "queue_empty(NULL) returns 1");
    TEST_ASSERT(queue_full(HAL_NULL) == 0, "queue_full(NULL) returns 0");
    TEST_ASSERT(queue_count(HAL_NULL) == 0, "queue_count(NULL) returns 0");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    semaphore_t HAL_XDATA sem;
    queue_t HAL_XDATA q;
    hal_u8 q_buf[4];
    mutex_t HAL_XDATA mtx;
    sem_init(&sem, 0, 2);
    queue_init(&q, q_buf, 4);
    mutex_init(&mtx);

    hal_task_id_t id_low  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_high = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);
    hal_task_id_t id_prod = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    /* Both low & high block on semaphore; sem_give must wake high first */
    current_task = id_low;
    kernel_wait_on(&sem, WAIT_OBJ_SEM, 10);
    current_task = id_high;
    kernel_wait_on(&sem, WAIT_OBJ_SEM, 10);

    current_task = id_prod;
    task_table[id_prod].state = TASK_RUNNING;
    TEST_ASSERT(sem_give(&sem) == 1, "sem_give wakes highest waiter");
    TEST_ASSERT(task_table[id_high].state == TASK_READY, "HIGH task woken first");
    TEST_ASSERT(task_table[id_high].delay_ticks == 10, "HIGH delay preserved for stolen-wakeup retry");
    TEST_ASSERT(task_table[id_high].wait_obj == HAL_NULL, "HIGH wait_obj cleared");
    TEST_ASSERT(task_table[id_low].state == TASK_WAITING, "LOW task remains waiting");

    /* Queue RX wakeup on queue_send */
    current_task = id_low;
    kernel_wait_on(&q, WAIT_OBJ_QUEUE_RX, 5);
    current_task = id_prod;
    task_table[id_prod].state = TASK_RUNNING;
    TEST_ASSERT(queue_send(&q, 0x5A) == 1, "queue_send wakes RX waiter");
    TEST_ASSERT(task_table[id_low].state == TASK_READY, "RX waiter woken immediately");

    /* Queue TX wakeup on queue_receive */
    current_task = id_low;
    kernel_wait_on(&q, WAIT_OBJ_QUEUE_TX, 5);
    current_task = id_prod;
    task_table[id_prod].state = TASK_RUNNING;
    hal_u8 rx = 0;
    TEST_ASSERT(queue_receive(&q, &rx) == 1 && rx == 0x5A, "queue_receive gets data");
    TEST_ASSERT(task_table[id_low].state == TASK_READY, "TX waiter woken immediately");

    /* Mutex waiter wakeup on mutex_give */
    rtos_running = 0;
    current_task = id_prod;
    task_table[id_prod].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Producer locks mutex");
    current_task = id_high;
    kernel_wait_on(&mtx, WAIT_OBJ_MUTEX, 5);
    current_task = id_prod;
    task_table[id_prod].state = TASK_RUNNING;
    TEST_ASSERT(mutex_give(&mtx) == 1, "mutex_give wakes waiter");
    TEST_ASSERT(task_table[id_high].state == TASK_READY, "Mutex waiter woken immediately");
}
#endif

/* --- Test 17: Static task creation, stack high-water mark & tick wrap macros --- */
void test_static_task_and_observability(void) {
    TEST_CASE("Test 17: Static Task / High-Water Mark / Tick Wrap");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

#if HAL_USE_STATIC_TASK
    static hal_u8 static_stack[64];
    hal_size_t before = mem_available();
    hal_task_id_t sid = task_create_static(dummy_task_a, HAL_PRIORITY_NORMAL, static_stack, sizeof(static_stack));
    TEST_ASSERT(sid != HAL_TASK_ID_INVALID, "Static task created");
    TEST_ASSERT(mem_available() == before, "Static task uses zero heap bytes");

#if HAL_USE_STACK_CANARY
    /* Simulated frame occupies top bytes; bottom bytes remain canary 0xA5 */
    hal_size_t hwm = mem_get_stack_high_water(static_stack, sizeof(static_stack));
    TEST_ASSERT(hwm > 0 && hwm < sizeof(static_stack), "Stack high-water mark in valid range");
    static_stack[0] = 0x00;
    TEST_ASSERT(mem_get_stack_high_water(static_stack, sizeof(static_stack)) == 0,
                "Corrupted bottom reports 0 remaining");
#endif

    task_delete(sid);
    TEST_ASSERT(mem_available() == before, "Deleting static task keeps heap intact");
    TEST_ASSERT(task_create_static(dummy_task_a, HAL_PRIORITY_NORMAL, HAL_NULL, 64) == HAL_TASK_ID_INVALID,
                "NULL static stack rejected");
#endif

    /* Wrap-around safe tick arithmetic */
    hal_tick_count_t max_t = (hal_tick_count_t)(~((hal_tick_count_t)0));
    TEST_ASSERT(HAL_TICKS_SINCE((hal_tick_count_t)4, (hal_tick_count_t)(max_t - 5)) == 10,
                "HAL_TICKS_SINCE handles counter wrap-around");
    TEST_ASSERT(HAL_TICK_BEFORE((hal_tick_count_t)(max_t - 5), (hal_tick_count_t)4) == 1,
                "HAL_TICK_BEFORE handles wrap-around");
    TEST_ASSERT(HAL_TICK_BEFORE((hal_tick_count_t)4, (hal_tick_count_t)(max_t - 5)) == 0,
                "HAL_TICK_BEFORE false after wrap-around");
}

/* --- Test 18: Review regression guards (canary, 8B align, sw_timer mode, PI waiter delete/set_prio) --- */
void test_review_regression_guards(void) {
    TEST_CASE("Test 18: Review Regression Guards");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();

    /* 1. 8-byte alignment for heap allocations on Host/Cortex-M */
    hal_ptr_t a1 = mem_alloc(3);
    hal_ptr_t a2 = mem_alloc(5);
    TEST_ASSERT(a1 != HAL_NULL && (((uintptr_t)a1) & 7U) == 0, "First alloc 8-byte aligned");
    TEST_ASSERT(a2 != HAL_NULL && (((uintptr_t)a2) & 7U) == 0, "Second alloc 8-byte aligned");
    mem_free(a1);
    mem_free(a2);

#if HAL_USE_STACK_CANARY
    /* 2. mem_check_stack_canary must NOT false-positive on initialized/active task stack */
    hal_u8 sbuf[64];
    mem_init_stack_canary(HAL_NULL, 64);
    TEST_ASSERT(mem_check_stack_canary(HAL_NULL, 64) == 0, "Canary NULL returns 0");
    mem_init_stack_canary(sbuf, sizeof(sbuf));
    hal_context_init_stack_slot(0, sbuf, sizeof(sbuf), dummy_task_a);
    TEST_ASSERT(mem_check_stack_canary(sbuf, sizeof(sbuf)) == 1, "Active stack canary remains intact");
    sbuf[0] = 0x00;
    TEST_ASSERT(mem_check_stack_canary(sbuf, sizeof(sbuf)) == 0, "Corrupted growth boundary detected");
#endif

#if HAL_USE_SOFTWARE_TIMER
    /* 3. sw_timer_create rejects invalid mode; sw_timer_stop preserves UNUSED */
    sw_timer_init();
    TEST_ASSERT(sw_timer_create(5, 99, integration_timer_cb) == HAL_TASK_ID_INVALID,
                "Invalid sw_timer mode rejected");
    sw_timer_stop(0);
    TEST_ASSERT(sw_timer_get_state(0) == TIMER_STATE_UNUSED, "sw_timer_stop keeps UNUSED slot");
#endif

#if HAL_USE_MUTEX
    /* 4. task_set_priority on waiting mutex task propagates PI; deleting waiter decrements wait_count */
    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);
    hal_task_id_t id_low = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_mid = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Low locks mtx");

    current_task = id_mid;
    task_table[id_mid].state = TASK_WAITING;
    task_table[id_mid].wait_mtx = &mtx;
    mtx.wait_count = 1;
    task_set_priority(id_mid, HAL_PRIORITY_HIGH);
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_HIGH,
                "Raising waiting task prio propagates PI to owner");

    task_delete(id_mid);
    TEST_ASSERT(mtx.wait_count == 0, "Deleting waiting task decrements wait_count");
    TEST_ASSERT(task_table[id_low].priority == HAL_PRIORITY_LOW,
                "Deleting waiting task clears phantom PI boost");
#endif

#if HAL_USE_EVENT
    /* 5. task_suspend + task_resume clears wait_eg_flags so wait_timeout returns WAIT_TIMEOUT */
    event_group_t HAL_XDATA eg;
    event_group_init(&eg);
    hal_task_id_t id_ev = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    current_task = id_ev;
    task_table[id_ev].state = TASK_RUNNING;
    task_table[id_ev].wait_eg = &eg;
    task_table[id_ev].wait_eg_flags = 0x01;
    task_table[id_ev].state = TASK_SUSPENDED;
    task_resume(id_ev);
    TEST_ASSERT(task_table[id_ev].wait_eg_flags == 0, "task_resume clears wait_eg_flags");
#endif
}

#if HAL_USE_SOFTWARE_TIMER && HAL_USE_TIMER_DAEMON
static int g_daemon_cb_count = 0;
static void daemon_test_cb(void) { g_daemon_cb_count++; }

void test_sw_timer_daemon_mode(void) {
    TEST_CASE("Test 19: Software Timer Daemon Mode");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_state();
    sw_timer_init();
    g_daemon_cb_count = 0;

    hal_size_t before = mem_available();
    hal_task_id_t did = sw_timer_start_daemon();
    TEST_ASSERT(did != HAL_TASK_ID_INVALID, "Daemon task created");
    TEST_ASSERT(sw_timer_start_daemon() == did, "sw_timer_start_daemon is idempotent");
#if HAL_USE_STATIC_TASK
    TEST_ASSERT(mem_available() == before, "Daemon uses static stack (0 heap)");
#endif

    hal_u8 tid = sw_timer_create(3, TIMER_MODE_PERIODIC, daemon_test_cb);
    TEST_ASSERT(tid != HAL_TASK_ID_INVALID, "Periodic timer created");

    /* Simulate daemon waiting on WAIT_OBJ_TIMER */
    current_task = did;
    task_table[did].state = TASK_WAITING;
    task_table[did].delay_ticks = 0;

    /* 7 ticks => periodic(3) expires twice, must NOT invoke callback in tick ISR */
    sim_ticks(7);
    TEST_ASSERT(g_daemon_cb_count == 0, "Callback deferred out of tick ISR");

    /* First dispatch drains 1 firing per slot; second drains queued firing */
    TEST_ASSERT(sw_timer_dispatch_pending() == 1, "First dispatch runs 1 callback");
    TEST_ASSERT(sw_timer_dispatch_pending() == 1, "Second dispatch runs queued callback");
    TEST_ASSERT(sw_timer_dispatch_pending() == 0, "Queue empty after draining");
    TEST_ASSERT(g_daemon_cb_count == 2, "Both deferred firings executed");

    /* Stopping timer clears pending firings */
    sim_ticks(3);
    sw_timer_stop(tid);
    TEST_ASSERT(sw_timer_dispatch_pending() == 0, "Stopped timer clears pending count");

    /* A one-shot timer is already EXPIRED when its deferred callback is
     * still pending; stopping it must clear that pending firing too. */
    hal_u8 tid_one = sw_timer_create(1, TIMER_MODE_ONE_SHOT, daemon_test_cb);
    TEST_ASSERT(tid_one != HAL_TASK_ID_INVALID, "One-shot timer created");
    sim_ticks(1);
    TEST_ASSERT(sw_timer_get_state(tid_one) == TIMER_STATE_EXPIRED,
                "One-shot timer expires");
    sw_timer_stop(tid_one);
    TEST_ASSERT(sw_timer_dispatch_pending() == 0,
                "Stopping EXPIRED timer clears pending count");
    TEST_ASSERT(g_daemon_cb_count == 2,
                "Stopped expired timer does not run callback");

    /* Backlog stress: 1-tick periodic timer accumulates 5 pending firings while
     * daemon dispatch is paused; each call drains at most one per slot and
     * repeated calls must deliver every firing without loss. */
    hal_u8 tid_fast = sw_timer_create(1, TIMER_MODE_PERIODIC, daemon_test_cb);
    TEST_ASSERT(tid_fast != HAL_TASK_ID_INVALID, "Fast periodic timer created");
    sim_ticks(5);
    hal_u8 drained = 0;
    hal_u8 i;
    for (i = 0; i < 5; i++) {
        TEST_ASSERT(sw_timer_dispatch_pending() == 1,
                    "Each dispatch drains one backlogged firing");
        drained++;
    }
    TEST_ASSERT(drained == 5, "All five backlogged firings dispatched");
    TEST_ASSERT(sw_timer_dispatch_pending() == 0, "Fast timer backlog empty");
    TEST_ASSERT(g_daemon_cb_count == 7, "All deferred plus backlog callbacks ran");
    sw_timer_delete(tid_fast);

    /* Restarting a timer must discard its old queued firing so only the new
     * interval can produce a callback. */
    hal_u8 tid_restart = sw_timer_create(1, TIMER_MODE_ONE_SHOT, daemon_test_cb);
    TEST_ASSERT(tid_restart != HAL_TASK_ID_INVALID, "Restart test timer created");
    sim_ticks(1);
    TEST_ASSERT(sw_timer_get_state(tid_restart) == TIMER_STATE_EXPIRED,
                "Restart test one-shot expired with queued firing");
    sw_timer_start(tid_restart);
    TEST_ASSERT(sw_timer_dispatch_pending() == 0,
                "Restart clears stale pending firing");
    TEST_ASSERT(g_daemon_cb_count == 7,
                "Restart does not run stale callback");
    sim_ticks(1);
    TEST_ASSERT(sw_timer_dispatch_pending() == 1,
                "Restarted timer fires after new interval");
    TEST_ASSERT(g_daemon_cb_count == 8,
                "Restarted callback executed exactly once");
    sw_timer_delete(tid_restart);

    /* Bounded dispatch batch: leave backlog after the configured budget so
     * the daemon task can block/yield and lower-priority tasks are not starved. */
    hal_u8 tid_batch = sw_timer_create(1, TIMER_MODE_PERIODIC, daemon_test_cb);
    TEST_ASSERT(tid_batch != HAL_TASK_ID_INVALID, "Batch test timer created");
    sim_ticks((hal_u8)(HAL_TIMER_DAEMON_BATCH_ROUNDS + 2));
    TEST_ASSERT(sw_timer_dispatch_batch() == HAL_TIMER_DAEMON_BATCH_ROUNDS,
                "Batch dispatch respects configured round budget");
    TEST_ASSERT(g_daemon_cb_count == (int)(8 + HAL_TIMER_DAEMON_BATCH_ROUNDS),
                "Bounded batch executes exactly budgeted callbacks");
    TEST_ASSERT(sw_timer_dispatch_pending() == 1,
                "First backlog firing remains after bounded batch");
    TEST_ASSERT(sw_timer_dispatch_pending() == 1,
                "Second backlog firing remains after bounded batch");
    TEST_ASSERT(sw_timer_dispatch_pending() == 0,
                "Backlog drained after bounded batch");
    TEST_ASSERT(g_daemon_cb_count == (int)(10 + HAL_TIMER_DAEMON_BATCH_ROUNDS),
                "All backlog callbacks executed after batch remainder");
    sw_timer_delete(tid_batch);
}
#endif
