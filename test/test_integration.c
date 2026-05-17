/**
 * @file test_integration.c
 * @brief Integration tests that verify OS functionality with multiple tasks
 * 
 * These tests verify that the OS functions correctly when multiple tasks
 * interact with each other through the scheduler and IPC mechanisms.
 * 
 * Unlike unit tests that test individual functions, these tests verify
 * the integration of multiple modules working together.
 */

#include "test_runner.h"
#include "rtos/kernel.h"
#include "rtos/timer.h"
#include "rtos/memory.h"
#include "rtos/queue.h"
#include "rtos/semaphore.h"
#include "rtos/software_timer.h"

/* ============================================================
 * Note: test_memory_pool is defined in test_rtos.c
 * ============================================================ */

/* Note: dummy_task_a/b/c are defined in test_rtos.c */

/* ============================================================
 * Shared test resources from test_rtos.c
 * ============================================================ */
extern hal_u8 test_memory_pool[1024];
extern void dummy_task_a(void);
extern void dummy_task_b(void);
extern void dummy_task_c(void);

/* ============================================================
 * Shared test variables
 * ============================================================ */
static volatile int task_a_runs;
static volatile int task_b_runs;
static volatile int task_c_runs;
static volatile int test_done;

/* ============================================================
 * Timer test callback (file-scope to avoid nested function issues)
 * ============================================================ */
static volatile int timer_callback_count;
static void timer_cb(void) { timer_callback_count++; }

/* ============================================================
 * Helper: Reset shared state
 * ============================================================ */
static void reset_shared_state(void) {
    task_a_runs = 0;
    task_b_runs = 0;
    task_c_runs = 0;
    test_done = 0;
}

/* ============================================================
 * Helper: Simulate N ticks
 * ============================================================ */
static void sim_ticks(uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        host_test_tick();
        scheduler();
    }
}

/* ============================================================
 * Test: Integration - Task creation and state management
 * ============================================================ */
void test_integration_task_lifecycle(void) {
    TEST_CASE("Integration Task Lifecycle");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    /* Create tasks */
    hal_task_id_t id_a = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);
    TEST_ASSERT(id_a != HAL_TASK_ID_INVALID, "Task A created");
    
    hal_task_id_t id_b = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_b != HAL_TASK_ID_INVALID, "Task B created");

    /* Verify task count */
    TEST_ASSERT(num_tasks == 2, "2 tasks created");
}

/* ============================================================
 * Test: Integration - Priority scheduling with multiple tasks
 * ============================================================ */
void test_integration_priority_scheduling(void) {
    TEST_CASE("Integration Priority Scheduling");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    hal_task_id_t id_low = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id_norm = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id_high = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);

    /* Set all to READY */
    task_table[id_low].state = TASK_READY;
    task_table[id_norm].state = TASK_READY;
    task_table[id_high].state = TASK_READY;
    current_task = id_low;
    task_table[id_low].state = TASK_RUNNING;
    task_table[id_low].time_slice = 0;

    /* Scheduler should pick a higher priority task (norm or high) */
    scheduler();
    TEST_ASSERT(current_task != id_low, "Scheduler picks higher priority task");
    TEST_ASSERT(task_table[current_task].priority < HAL_PRIORITY_LOW, "Picked task has higher priority");
}

/* ============================================================
 * Test: Integration - Queue IPC between tasks
 * ============================================================ */
void test_integration_queue_ipc(void) {
    TEST_CASE("Integration Queue IPC");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    queue_t HAL_XDATA q;
    hal_u8 buffer[16];
    queue_init(&q, buffer, 8);

    /* Simulate producer sending data */
    hal_u8 i;
    for (i = 0; i < 5; i++) {
        TEST_ASSERT(queue_send(&q, i) == 1, "Send %d succeeds", i);
    }
    TEST_ASSERT(queue_count(&q) == 5, "5 items in queue");
    TEST_ASSERT(queue_full(&q) == 0, "Queue not full");

    /* Simulate consumer receiving data */
    hal_u8 data;
    for (i = 0; i < 5; i++) {
        TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive %d succeeds", i);
        TEST_ASSERT(data == i, "Data matches sent value %d", i);
    }
    TEST_ASSERT(queue_empty(&q), "Queue empty after receive");
}

/* ============================================================
 * Test: Integration - Semaphore IPC between tasks
 * ============================================================ */
void test_integration_semaphore_ipc(void) {
    TEST_CASE("Integration Semaphore IPC");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 0, 1);

    /* Simulate task A waiting for semaphore */
    TEST_ASSERT(sem_take(&sem) == 0, "Take fails when count is 0");

    /* Simulate task B giving semaphore */
    TEST_ASSERT(sem_give(&sem) == 1, "Give succeeds");
    TEST_ASSERT(sem_count(&sem) == 1, "Count is 1");

    /* Task A can now take */
    TEST_ASSERT(sem_take(&sem) == 1, "Take succeeds after give");
    TEST_ASSERT(sem_count(&sem) == 0, "Count is 0");
}

/* ============================================================
 * Test: Integration - Software timer with task delays
 * ============================================================ */
#if HAL_USE_SOFTWARE_TIMER
void test_integration_timer_with_tasks(void) {
    TEST_CASE("Integration Timer With Tasks");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    sw_timer_init();
    timer_callback_count = 0;

    hal_u8 timer_id = sw_timer_create(2, TIMER_MODE_PERIODIC, timer_cb);
    TEST_ASSERT(timer_id != HAL_TASK_ID_INVALID, "Timer created");

    /* Simulate task delay and timer processing */
    sim_ticks(10);

    /* Timer with interval 2 should fire ~5 times */
    TEST_ASSERT(timer_callback_count >= 3, "Timer callback fired multiple times");
}
#endif

/* ============================================================
 * Test: Integration - Task delay and wakeup
 * ============================================================ */
void test_integration_task_delay_wakeup(void) {
    TEST_CASE("Integration Task Delay Wakeup");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    task_table[id].state = TASK_RUNNING;
    current_task = id;

    /* Task delays for 5 ticks */
    task_table[id].delay_ticks = 5;
    task_table[id].state = TASK_WAITING;

    /* Simulate 4 ticks - task should still be waiting */
    sim_ticks(4);
    TEST_ASSERT(task_table[id].delay_ticks == 1, "1 tick remaining");
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task still waiting");

    /* One more tick - task should wake up */
    sim_ticks(1);
    TEST_ASSERT(task_table[id].delay_ticks == 0, "0 ticks remaining");
    TEST_ASSERT(task_table[id].state == TASK_READY, "Task woken up");
}

/* ============================================================
 * Test: Integration - Multiple tasks with different delays
 * ============================================================ */
void test_integration_multiple_task_delays(void) {
    TEST_CASE("Integration Multiple Task Delays");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    /* Set different delays */
    task_table[id1].delay_ticks = 2;
    task_table[id1].state = TASK_WAITING;
    task_table[id2].delay_ticks = 5;
    task_table[id2].state = TASK_WAITING;
    task_table[id3].delay_ticks = 8;
    task_table[id3].state = TASK_WAITING;

    /* After 3 ticks, task 1 should be ready */
    sim_ticks(3);
    TEST_ASSERT(task_table[id1].state == TASK_READY, "Task 1 woken up");
    TEST_ASSERT(task_table[id2].state == TASK_WAITING, "Task 2 still waiting");
    TEST_ASSERT(task_table[id3].state == TASK_WAITING, "Task 3 still waiting");

    /* After 5 more ticks (total 8), all should be ready */
    sim_ticks(5);
    TEST_ASSERT(task_table[id2].state == TASK_READY, "Task 2 woken up");
    TEST_ASSERT(task_table[id3].state == TASK_READY, "Task 3 woken up");
}

/* ============================================================
 * Test: Integration - Round-robin scheduling
 * ============================================================ */
void test_integration_round_robin(void) {
    TEST_CASE("Integration Round Robin");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    /* Set all to READY with same priority */
    task_table[id1].state = TASK_READY;
    task_table[id2].state = TASK_READY;
    task_table[id3].state = TASK_READY;
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;  /* Expired */

    /* First rotation: id1 -> id2 */
    scheduler();
    TEST_ASSERT(current_task == id2, "First rotation: id1 -> id2");

    /* Second rotation: id2 -> id3 */
    task_table[id2].time_slice = 0;
    scheduler();
    TEST_ASSERT(current_task == id3, "Second rotation: id2 -> id3");

    /* Third rotation: id3 -> id1 */
    task_table[id3].time_slice = 0;
    task_table[id1].state = TASK_READY;
    scheduler();
    TEST_ASSERT(current_task == id1, "Third rotation: id3 -> id1");
}

/* ============================================================
 * Test: Integration - Task delete and recreate
 * ============================================================ */
void test_integration_task_delete_recreate(void) {
    TEST_CASE("Integration Task Delete Recreate");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);
    TEST_ASSERT(id1 != HAL_TASK_ID_INVALID, "Task created");
    TEST_ASSERT(get_task_state(id1) == TASK_READY, "Task is READY");

    /* Delete task */
    task_delete(id1);
    TEST_ASSERT(get_task_state(id1) == TASK_DELETED, "Task is DELETED");

    /* Recreate task in same slot */
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id2 == id1, "Task recreated in same slot");
    TEST_ASSERT(get_task_state(id2) == TASK_READY, "Task is READY after recreate");
}

/* ============================================================
 * Test: Integration - Memory allocation with tasks
 * ============================================================ */
void test_integration_memory_with_tasks(void) {
    TEST_CASE("Integration Memory With Tasks");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    reset_shared_state();

    /* Create tasks (each allocates stack memory) */
    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    TEST_ASSERT(id1 != HAL_TASK_ID_INVALID, "Task 1 created");
    TEST_ASSERT(id2 != HAL_TASK_ID_INVALID, "Task 2 created");

    /* Memory should be allocated */
    hal_size_t avail = mem_available();
    TEST_ASSERT(avail < sizeof(test_memory_pool), "Memory allocated for tasks");

    /* Delete tasks - memory should be freed */
    task_delete(id1);
    task_delete(id2);

    hal_size_t avail_after = mem_available();
    TEST_ASSERT(avail_after > avail, "Memory freed after task delete");
}
