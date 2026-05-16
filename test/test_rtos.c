// ============================================================
// MiniRTOS Comprehensive Host-based Unit Tests
// ============================================================
// Tests all RTOS modules: memory, kernel, mutex, semaphore,
// event groups, message queue, software timers, and tick timer.
//
// Compile: see scripts/run_host_tests.sh

#include "test_runner.h"
#include "hal/hal.h"
#include "rtos/kernel.h"
#include "rtos/memory.h"
#include "rtos/mutex.h"
#include "rtos/timer.h"

#if HAL_USE_MUTEX
#include "rtos/mutex.h"
#endif
#if HAL_USE_SEMAPHORE
#include "rtos/semaphore.h"
#endif
#if HAL_USE_EVENT
#include "rtos/event.h"
#endif
#if HAL_USE_QUEUE
#include "rtos/queue.h"
#endif
#if HAL_USE_SOFTWARE_TIMER
#include "rtos/software_timer.h"
#endif

#ifdef HOST_TEST

// External simulation helpers
extern void host_test_tick(void);
extern void host_test_tick_n(uint32_t n);
extern void host_test_yield(void);
extern void host_test_delay(uint32_t ticks);
extern void host_test_reset(void);

// ============================================================
// Shared test resources
// ============================================================
static hal_u8 test_memory_pool[512];
static hal_u8 queue_buffer[16];

// ============================================================
// Test: Memory Allocation - Basic
// ============================================================
void test_memory_alloc_basic(void) {
    TEST_CASE("Memory Alloc Basic");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t ptr1 = mem_alloc(32);
    TEST_ASSERT(ptr1 != HAL_NULL, "Alloc 32 bytes succeeds");

    hal_ptr_t ptr2 = mem_alloc(64);
    TEST_ASSERT(ptr2 != HAL_NULL, "Alloc 64 bytes succeeds");

    TEST_ASSERT(ptr1 != ptr2, "Different allocations return different pointers");

    mem_free(ptr2);
    mem_free(ptr1);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail == sizeof(test_memory_pool) - sizeof(mem_block_t), "All memory reclaimed after free");
}

// ============================================================
// Test: Memory - Zero size allocation
// ============================================================
void test_memory_alloc_zero(void) {
    TEST_CASE("Memory Alloc Zero Size");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t ptr = mem_alloc(0);
    // Zero-size alloc may succeed with minimal block or fail
    if (ptr != HAL_NULL) {
        mem_free(ptr);
    }
    TEST_ASSERT(mem_available() > 0, "Pool still has space after zero alloc");
}

// ============================================================
// Test: Memory - Large allocation
// ============================================================
void test_memory_alloc_large(void) {
    TEST_CASE("Memory Alloc Too Large");

    mem_init(test_memory_pool, 64);

    hal_ptr_t ptr = mem_alloc(1024);
    TEST_ASSERT(ptr == HAL_NULL, "Large alloc fails when pool too small");
}

// ============================================================
// Test: Memory - Arbitrary order free
// ============================================================
void test_memory_free_order(void) {
    TEST_CASE("Memory Free Arbitrary Order");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t p1 = mem_alloc(16);
    hal_ptr_t p2 = mem_alloc(16);
    hal_ptr_t p3 = mem_alloc(16);
    hal_ptr_t p4 = mem_alloc(16);

    TEST_ASSERT(p1 && p2 && p3 && p4, "Four allocations succeed");

    // Free in reverse order
    mem_free(p4);
    mem_free(p2);
    mem_free(p1);
    mem_free(p3);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail > 0, "Memory reclaimed after out-of-order free");
}

// ============================================================
// Test: Memory - Fragmentation and coalescing
// ============================================================
void test_memory_fragmentation(void) {
    TEST_CASE("Memory Fragmentation and Coalescing");

    mem_init(test_memory_pool, 256);

    hal_ptr_t p1 = mem_alloc(20);
    hal_ptr_t p2 = mem_alloc(20);
    hal_ptr_t p3 = mem_alloc(20);
    hal_ptr_t p4 = mem_alloc(20);

    TEST_ASSERT(p1 && p2 && p3 && p4, "Four allocations succeed");

    // Free alternating blocks
    mem_free(p1);
    mem_free(p3);

    // Allocate smaller block (should fit in freed space)
    hal_ptr_t p5 = mem_alloc(10);
    TEST_ASSERT(p5 != HAL_NULL, "Alloc fits in fragmented space");

    mem_free(p2);
    mem_free(p4);
    mem_free(p5);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail > 100, "Most memory reclaimed after complex free pattern");
}

// ============================================================
// Test: Memory - Exhaustion
// ============================================================
void test_memory_exhaustion(void) {
    TEST_CASE("Memory Exhaustion");

    mem_init(test_memory_pool, 48);

    hal_ptr_t p1 = mem_alloc(16);
    hal_ptr_t p2 = mem_alloc(16);

    TEST_ASSERT(p1 != HAL_NULL, "First alloc succeeds");
    // p2 may or may not succeed depending on block header overhead

    if (p1) mem_free(p1);
    if (p2) mem_free(p2);
}

// ============================================================
// Test: Memory - Allocate all then free all
// ============================================================
void test_memory_alloc_all_free_all(void) {
    TEST_CASE("Memory Alloc All Free All");

    mem_init(test_memory_pool, 256);

    hal_size_t avail_before = mem_available();
    TEST_ASSERT(avail_before > 0, "Initial available memory > 0");

    // Allocate until failure
    hal_ptr_t ptrs[16];
    int count = 0;
    int i;
    for (i = 0; i < 16; i++) {
        ptrs[i] = mem_alloc(8);
        if (ptrs[i] != HAL_NULL) {
            count++;
        } else {
            break;
        }
    }

    TEST_ASSERT(count > 0, "At least one allocation succeeds");

    hal_size_t avail_after = mem_available();
    TEST_ASSERT(avail_after < avail_before, "Available memory decreased after allocations");

    // Free all
    for (i = 0; i < count; i++) {
        mem_free(ptrs[i]);
    }

    // Should be back to initial (minus one header for the merged free block)
    hal_size_t avail_final = mem_available();
    TEST_ASSERT(avail_final >= avail_before - sizeof(mem_block_t), "Memory reclaimed after freeing all");
}

// ============================================================
// Test: Kernel - Initialization
// ============================================================
void test_kernel_init(void) {
    TEST_CASE("Kernel Init");

    kernel_init();

    TEST_ASSERT(num_tasks == 0, "No tasks after init");
    TEST_ASSERT(current_task == 0, "Current task is 0 after init");
    TEST_ASSERT(rtos_running == 0, "RTOS not running after init");

    int i;
    for (i = 0; i < MAX_TASKS; i++) {
        TEST_ASSERT(task_table[i].state == TASK_DELETED, "Task table entry is DELETED");
    }
}

// ============================================================
// Test: Kernel - Task creation
// ============================================================
void dummy_task_a(void) { while(1); }
void dummy_task_b(void) { while(1); }
void dummy_task_c(void) { while(1); }

void test_kernel_task_create(void) {
    TEST_CASE("Kernel Task Create");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);
    TEST_ASSERT(id1 != HAL_TASK_ID_INVALID, "First task created");
    TEST_ASSERT(get_num_tasks() == 1, "One task exists");
    TEST_ASSERT(get_task_state(id1) == TASK_READY, "Task is READY");

    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id2 != HAL_TASK_ID_INVALID, "Second task created");
    TEST_ASSERT(get_num_tasks() == 2, "Two tasks exist");

    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_LOW, 32);
    TEST_ASSERT(id3 != HAL_TASK_ID_INVALID, "Third task created");
    TEST_ASSERT(get_num_tasks() == 3, "Three tasks exist");
}

// ============================================================
// Test: Kernel - Task creation limit
// ============================================================
void test_kernel_task_limit(void) {
    TEST_CASE("Kernel Task Creation Limit");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    int i;
    for (i = 0; i < MAX_TASKS; i++) {
        hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
        TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Task %d created", i);
        (void)id;
    }

    // One more should fail
    hal_task_id_t id_extra = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(id_extra == HAL_TASK_ID_INVALID, "Extra task creation fails at limit");
}

// ============================================================
// Test: Kernel - Task creation with no memory
// ============================================================
void test_kernel_task_create_no_memory(void) {
    TEST_CASE("Kernel Task Create No Memory");

    kernel_init();
    // Use a pool that's too small for any meaningful stack
    mem_init(test_memory_pool, sizeof(mem_block_t) + 4);

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 256);
    TEST_ASSERT(id == HAL_TASK_ID_INVALID || task_table[id].stack_ptr == HAL_NULL,
        "Task creation fails or has no stack when memory insufficient");
}

// ============================================================
// Test: Kernel - Suspend and Resume
// ============================================================
void test_kernel_suspend_resume(void) {
    TEST_CASE("Kernel Suspend Resume");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(get_task_state(id) == TASK_READY, "Task starts READY");

    task_suspend(id);
    TEST_ASSERT(get_task_state(id) == TASK_SUSPENDED, "Task is SUSPENDED after suspend");

    task_resume(id);
    TEST_ASSERT(get_task_state(id) == TASK_READY, "Task is READY after resume");
}

// ============================================================
// Test: Kernel - Task delete
// ============================================================
void test_kernel_task_delete(void) {
    TEST_CASE("Kernel Task Delete");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(get_task_state(id) == TASK_READY, "Task starts READY");

    hal_size_t avail_before = mem_available();
    task_delete(id);

    TEST_ASSERT(get_task_state(id) == TASK_DELETED, "Task is DELETED after delete");
    TEST_ASSERT(mem_available() > avail_before, "Memory freed after task delete");
}

// ============================================================
// Test: Kernel - Scheduler picks highest priority
// ============================================================
void test_kernel_scheduler_priority(void) {
    TEST_CASE("Kernel Scheduler Priority");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t low_id  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t high_id = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);
    hal_task_id_t norm_id = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    // Manually set all to READY (simulating start_rtos hasn't run)
    task_table[low_id].state = TASK_READY;
    task_table[high_id].state = TASK_READY;
    task_table[norm_id].state = TASK_READY;
    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;

    scheduler();

    TEST_ASSERT(current_task == high_id, "Scheduler picks highest priority task");
}

// ============================================================
// Test: Kernel - Scheduler round-robin same priority
// ============================================================
void test_kernel_scheduler_round_robin(void) {
    TEST_CASE("Kernel Scheduler Round Robin");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;  // Simulate time slice expired
    task_table[id2].state = TASK_READY;
    current_task = id1;

    scheduler();

    TEST_ASSERT(current_task == id2, "Scheduler switches to next same-priority task");
}

// ============================================================
// Test: Kernel - Priority change
// ============================================================
void test_kernel_set_priority(void) {
    TEST_CASE("Kernel Set Priority");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    hal_priority_t old = task_set_priority(id, HAL_PRIORITY_HIGH);
    TEST_ASSERT(old == HAL_PRIORITY_NORMAL, "Returns old priority");
    TEST_ASSERT(task_table[id].priority == HAL_PRIORITY_HIGH, "New priority set");

    hal_priority_t bad = task_set_priority(99, HAL_PRIORITY_HIGH);
    TEST_ASSERT(bad == HAL_PRIORITY_IDLE, "Invalid task returns IDLE priority");
}

// ============================================================
// Test: Kernel - Invalid task operations
// ============================================================
void test_kernel_invalid_task_ops(void) {
    TEST_CASE("Kernel Invalid Task Operations");

    kernel_init();

    // Operate on non-existent task (should not crash)
    task_suspend(99);
    task_resume(99);
    task_delete(99);
    task_set_priority(99, HAL_PRIORITY_HIGH);

    TEST_ASSERT(get_task_state(99) == TASK_DELETED, "Invalid task returns DELETED state");
    TEST_ASSERT(get_num_tasks() == 0, "No tasks exist");
}

// ============================================================
// Test: Timer - Tick counter
// ============================================================
void test_timer_tick_counter(void) {
    TEST_CASE("Timer Tick Counter");

    system_ticks = 0;
    tick_flag = 0;

    TEST_ASSERT(get_tick_count() == 0, "Tick count starts at 0");

    host_test_tick_n(5);

    TEST_ASSERT(get_tick_count() == 5, "Tick count increments correctly");
    TEST_ASSERT(tick_flag == 1, "Tick flag set after ticks");
}

// ============================================================
// Test: Timer - Task delay wakeup
// ============================================================
void test_timer_task_delay_wakeup(void) {
    TEST_CASE("Timer Task Delay Wakeup");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    // Manually set task as WAITING with delay
    task_table[id].state = TASK_WAITING;
    task_table[id].delay_ticks = 3;

    host_test_tick();  // delay_ticks -> 2
    TEST_ASSERT(task_table[id].delay_ticks == 2, "Delay decremented after 1 tick");
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task still WAITING");

    host_test_tick();  // delay_ticks -> 1
    TEST_ASSERT(task_table[id].delay_ticks == 1, "Delay decremented after 2 ticks");

    host_test_tick();  // delay_ticks -> 0, should wake up
    TEST_ASSERT(task_table[id].delay_ticks == 0, "Delay reached 0");
    TEST_ASSERT(task_table[id].state == TASK_READY, "Task woken up after delay");
}

// ============================================================
// Test: Timer - Multiple task delays
// ============================================================
void test_timer_multiple_delays(void) {
    TEST_CASE("Timer Multiple Task Delays");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_WAITING;
    task_table[id1].delay_ticks = 2;
    task_table[id2].state = TASK_WAITING;
    task_table[id2].delay_ticks = 5;

    host_test_tick_n(2);

    TEST_ASSERT(task_table[id1].state == TASK_READY, "Shorter delay task woken");
    TEST_ASSERT(task_table[id2].state == TASK_WAITING, "Longer delay task still waiting");
    TEST_ASSERT(task_table[id2].delay_ticks == 3, "Longer delay decremented correctly");
}

// ============================================================
// Test: Mutex - Basic lock/unlock
// ============================================================
void test_mutex_basic(void) {
    TEST_CASE("Mutex Basic Lock/Unlock");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    TEST_ASSERT(!mutex_is_locked(&mtx), "Mutex starts unlocked");
    TEST_ASSERT(mutex_get_owner(&mtx) == HAL_TASK_ID_INVALID, "No owner initially");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    hal_u8 result = mutex_take(&mtx);
    TEST_ASSERT(result == 1, "Take succeeds on unlocked mutex");
    TEST_ASSERT(mutex_is_locked(&mtx), "Mutex is locked after take");
    TEST_ASSERT(mutex_get_owner(&mtx) == id, "Owner is current task");

    result = mutex_give(&mtx);
    TEST_ASSERT(result == 1, "Give succeeds by owner");
    TEST_ASSERT(!mutex_is_locked(&mtx), "Mutex unlocked after give");
    TEST_ASSERT(mutex_get_owner(&mtx) == HAL_TASK_ID_INVALID, "No owner after give");
}

// ============================================================
// Test: Mutex - Double take fails
// ============================================================
void test_mutex_double_take(void) {
    TEST_CASE("Mutex Double Take Fails");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    TEST_ASSERT(mutex_take(&mtx) == 1, "First take succeeds");
    TEST_ASSERT(mutex_take(&mtx) == 0, "Second take fails (already locked)");
}

// ============================================================
// Test: Mutex - Give by non-owner fails
// ============================================================
void test_mutex_give_non_owner(void) {
    TEST_CASE("Mutex Give By Non-Owner Fails");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;

    mutex_take(&mtx);

    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    task_table[id1].state = TASK_WAITING;

    hal_u8 result = mutex_give(&mtx);
    TEST_ASSERT(result == 0, "Give by non-owner fails");
    TEST_ASSERT(mutex_is_locked(&mtx), "Mutex still locked");
}

// ============================================================
// Test: Mutex - Priority inheritance
// ============================================================
void test_mutex_priority_inheritance(void) {
    TEST_CASE("Mutex Priority Inheritance");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t low_id  = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t high_id = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);

    // Low priority task takes mutex
    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[high_id].state = TASK_READY;

    mutex_take(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_LOW, "Low task has original priority");

    // High priority task tries to take
    current_task = high_id;
    task_table[high_id].state = TASK_RUNNING;
    task_table[low_id].state = TASK_WAITING;

    mutex_take(&mtx);

    // Low task should be boosted to high priority
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_HIGH, "Low task boosted to high priority (inheritance)");

    // Give back (switch back to low task context)
    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[high_id].state = TASK_READY;

    mutex_give(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_LOW, "Low task restored to original priority");
}

// ============================================================
// Test: Semaphore - Basic operations
// ============================================================
void test_semaphore_basic(void) {
    TEST_CASE("Semaphore Basic Operations");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 3, 5);

    TEST_ASSERT(sem_count(&sem) == 3, "Initial count is 3");

    TEST_ASSERT(sem_take(&sem) == 1, "Take succeeds");
    TEST_ASSERT(sem_count(&sem) == 2, "Count decremented");

    TEST_ASSERT(sem_take(&sem) == 1, "Take succeeds again");
    TEST_ASSERT(sem_count(&sem) == 1, "Count decremented again");

    TEST_ASSERT(sem_give(&sem) == 1, "Give succeeds");
    TEST_ASSERT(sem_count(&sem) == 2, "Count incremented");
}

// ============================================================
// Test: Semaphore - Exhaustion
// ============================================================
void test_semaphore_exhaustion(void) {
    TEST_CASE("Semaphore Exhaustion");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 1, 1);

    TEST_ASSERT(sem_take(&sem) == 1, "First take succeeds");
    TEST_ASSERT(sem_take(&sem) == 0, "Second take fails (count is 0)");
}

// ============================================================
// Test: Semaphore - Max count limit
// ============================================================
void test_semaphore_max_count(void) {
    TEST_CASE("Semaphore Max Count Limit");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 0, 2);

    TEST_ASSERT(sem_give(&sem) == 1, "First give succeeds");
    TEST_ASSERT(sem_give(&sem) == 1, "Second give succeeds");
    TEST_ASSERT(sem_give(&sem) == 0, "Third give fails (at max)");
    TEST_ASSERT(sem_count(&sem) == 2, "Count at max");
}

// ============================================================
// Test: Event Group - Init and set/clear
// ============================================================
void test_event_group_basic(void) {
    TEST_CASE("Event Group Basic Set/Clear");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    TEST_ASSERT(eg.flags == 0, "Event group starts at 0");

    event_group_set(&eg, 0x05);  // bits 0 and 2
    TEST_ASSERT(eg.flags == 0x05, "Flags set correctly");

    event_group_clear(&eg, 0x01);
    TEST_ASSERT(eg.flags == 0x04, "Flag cleared correctly");

    event_group_clear(&eg, 0x04);
    TEST_ASSERT(eg.flags == 0x00, "All flags cleared");
}

// ============================================================
// Test: Event Group - Wait ANY (immediate satisfaction)
// ============================================================
void test_event_wait_any_immediate(void) {
    TEST_CASE("Event Wait ANY Immediate");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    // Set flags first
    event_group_set(&eg, 0x03);

    // Wait should return immediately
    hal_u8 result = event_group_wait(&eg, 0x01, EVENT_WAIT_ANY);
    TEST_ASSERT(result == 0x01, "Wait ANY returns matched flag");
}

// ============================================================
// Test: Event Group - Wait ALL (immediate satisfaction)
// ============================================================
void test_event_wait_all_immediate(void) {
    TEST_CASE("Event Wait ALL Immediate");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    event_group_set(&eg, 0x07);

    hal_u8 result = event_group_wait(&eg, 0x07, EVENT_WAIT_ALL);
    TEST_ASSERT(result == 0x07, "Wait ALL returns all matched flags");
}

// ============================================================
// Test: Event Group - Wait ANY (blocks then satisfied)
// ============================================================
void test_event_wait_any_blocked(void) {
    TEST_CASE("Event Wait ANY Blocked Then Satisfied");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    // Task 1 waits for event
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;

    event_group_wait(&eg, 0x04, EVENT_WAIT_ANY);
    TEST_ASSERT(task_table[id1].state == TASK_WAITING, "Task blocked waiting for event");

    // Task 2 sets the event
    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    task_table[id1].state = TASK_WAITING;

    event_group_set(&eg, 0x04);
    TEST_ASSERT(task_table[id1].state == TASK_READY, "Task woken by event set");
}

// ============================================================
// Test: Queue - Basic send/receive
// ============================================================
void test_queue_basic(void) {
    TEST_CASE("Queue Basic Send/Receive");

    queue_t HAL_XDATA q;
    queue_init(&q, queue_buffer, 8);  // Must be power of 2

    TEST_ASSERT(queue_empty(&q), "Queue starts empty");
    TEST_ASSERT(!queue_full(&q), "Queue not full");
    TEST_ASSERT(queue_count(&q) == 0, "Count is 0");

    hal_u8 data;
    TEST_ASSERT(queue_send(&q, 42) == 1, "Send succeeds");
    TEST_ASSERT(queue_count(&q) == 1, "Count is 1");
    TEST_ASSERT(!queue_empty(&q), "Queue not empty");

    TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive succeeds");
    TEST_ASSERT(data == 42, "Received data matches sent");
    TEST_ASSERT(queue_empty(&q), "Queue empty after receive");
}

// ============================================================
// Test: Queue - FIFO order
// ============================================================
void test_queue_fifo_order(void) {
    TEST_CASE("Queue FIFO Order");

    queue_t HAL_XDATA q;
    queue_init(&q, queue_buffer, 8);

    queue_send(&q, 10);
    queue_send(&q, 20);
    queue_send(&q, 30);

    hal_u8 data;
    queue_receive(&q, &data);
    TEST_ASSERT(data == 10, "First in first out (10)");

    queue_receive(&q, &data);
    TEST_ASSERT(data == 20, "First in first out (20)");

    queue_receive(&q, &data);
    TEST_ASSERT(data == 30, "First in first out (30)");
}

// ============================================================
// Test: Queue - Full condition
// ============================================================
void test_queue_full(void) {
    TEST_CASE("Queue Full Condition");

    queue_t HAL_XDATA q;
    queue_init(&q, queue_buffer, 4);

    queue_send(&q, 1);
    queue_send(&q, 2);
    queue_send(&q, 3);
    queue_send(&q, 4);

    TEST_ASSERT(queue_full(&q), "Queue is full");
    TEST_ASSERT(queue_send(&q, 5) == 0, "Send to full queue fails");
    TEST_ASSERT(queue_count(&q) == 4, "Count unchanged after failed send");
}

// ============================================================
// Test: Queue - Wraparound
// ============================================================
void test_queue_wraparound(void) {
    TEST_CASE("Queue Wraparound");

    queue_t HAL_XDATA q;
    queue_init(&q, queue_buffer, 4);

    hal_u8 data;

    // Fill and drain twice to exercise wraparound
    int round;
    for (round = 0; round < 3; round++) {
        queue_send(&q, round * 10 + 1);
        queue_send(&q, round * 10 + 2);
        queue_send(&q, round * 10 + 3);
        queue_send(&q, round * 10 + 4);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(round * 10 + 1), "Wraparound round %d data 1", round);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(round * 10 + 2), "Wraparound round %d data 2", round);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(round * 10 + 3), "Wraparound round %d data 3", round);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(round * 10 + 4), "Wraparound round %d data 4", round);
    }
}

// ============================================================
// Test: Queue - Receive from empty
// ============================================================
void test_queue_receive_empty(void) {
    TEST_CASE("Queue Receive Empty");

    queue_t HAL_XDATA q;
    queue_init(&q, queue_buffer, 8);

    hal_u8 data = 0xFF;
    hal_u8 result = queue_receive(&q, &data);
    TEST_ASSERT(result == 0, "Receive from empty fails");
    TEST_ASSERT(data == 0xFF, "Data unchanged on failed receive");
}

// ============================================================
// Test: Software Timer - Create and state
// ============================================================
void test_sw_timer_create(void) {
    TEST_CASE("Software Timer Create");

    sw_timer_init();

    static int callback_called = 0;
    void test_cb(void) { callback_called++; }

    hal_u8 id = sw_timer_create(10, TIMER_MODE_ONE_SHOT, test_cb);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer created successfully");
    (void)callback_called;

    hal_u8 state = sw_timer_get_state(id);
    TEST_ASSERT(state == TIMER_STATE_RUNNING, "Timer starts in RUNNING state");

    hal_tick_t remaining = sw_timer_get_remaining(id);
    TEST_ASSERT(remaining == 10, "Initial remaining ticks correct");
}

// ============================================================
// Test: Software Timer - Invalid create
// ============================================================
void test_sw_timer_create_invalid(void) {
    TEST_CASE("Software Timer Create Invalid");

    sw_timer_init();

    hal_u8 id1 = sw_timer_create(0, TIMER_MODE_ONE_SHOT, (timer_callback_t)0x1000);
    TEST_ASSERT(id1 == HAL_TASK_ID_INVALID, "Zero interval fails");

    hal_u8 id2 = sw_timer_create(10, TIMER_MODE_ONE_SHOT, (timer_callback_t)HAL_NULL);
    TEST_ASSERT(id2 == HAL_TASK_ID_INVALID, "NULL callback fails");
}

// ============================================================
// Test: Software Timer - One-shot expiry
// ============================================================
void test_sw_timer_oneshot(void) {
    TEST_CASE("Software Timer One-Shot");

    sw_timer_init();

    static int cb_count = 0;
    void cb_oneshot(void) { cb_count++; }

    hal_u8 id = sw_timer_create(3, TIMER_MODE_ONE_SHOT, cb_oneshot);

    sw_timer_process();  // remaining: 3 -> 2
    TEST_ASSERT(sw_timer_get_remaining(id) == 2, "Remaining after 1 process");

    sw_timer_process();  // remaining: 2 -> 1
    sw_timer_process();  // remaining: 1 -> 0, callback fires

    TEST_ASSERT(cb_count == 1, "Callback fired once");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "One-shot timer expired");

    // Further processing should not fire callback again
    sw_timer_process();
    TEST_ASSERT(cb_count == 1, "Callback not fired again after expiry");
}

// ============================================================
// Test: Software Timer - Periodic
// ============================================================
void test_sw_timer_periodic(void) {
    TEST_CASE("Software Timer Periodic");

    sw_timer_init();

    static int cb_count = 0;
    void cb_periodic(void) { cb_count++; }

    hal_u8 id = sw_timer_create(2, TIMER_MODE_PERIODIC, cb_periodic);

    sw_timer_process();  // 2 -> 1
    sw_timer_process();  // 1 -> 0, callback fires, restarts to 2

    TEST_ASSERT(cb_count == 1, "First callback fired");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Periodic timer still running");
    TEST_ASSERT(sw_timer_get_remaining(id) == 2, "Periodic timer restarted");

    sw_timer_process();  // 2 -> 1
    sw_timer_process();  // 1 -> 0, callback fires again

    TEST_ASSERT(cb_count == 2, "Second callback fired");
}

// ============================================================
// Test: Software Timer - Stop and start
// ============================================================
void test_sw_timer_stop_start(void) {
    TEST_CASE("Software Timer Stop/Start");

    sw_timer_init();

    static int cb_count = 0;
    void cb_stop(void) { cb_count++; }

    hal_u8 id = sw_timer_create(5, TIMER_MODE_ONE_SHOT, cb_stop);

    sw_timer_process();  // 5 -> 4

    sw_timer_stop(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Timer stopped");

    sw_timer_start(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Timer restarted");
    TEST_ASSERT(sw_timer_get_remaining(id) == 5, "Remaining reset on restart");
    (void)cb_count;
}

// ============================================================
// Test: Software Timer - Delete
// ============================================================
void test_sw_timer_delete(void) {
    TEST_CASE("Software Timer Delete");

    sw_timer_init();

    static int cb_count = 0;
    void cb_del(void) { cb_count++; }

    hal_u8 id = sw_timer_create(5, TIMER_MODE_ONE_SHOT, cb_del);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Timer running");

    sw_timer_delete(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_UNUSED, "Timer deleted (UNUSED)");

    sw_timer_process();
    sw_timer_process();
    sw_timer_process();
    TEST_ASSERT(cb_count == 0, "Deleted timer callback never fires");
}

// ============================================================
// Test: Software Timer - Multiple timers
// ============================================================
void test_sw_timer_multiple(void) {
    TEST_CASE("Software Timer Multiple Timers");

    sw_timer_init();

    static int cb_a = 0, cb_b = 0;
    void cb_a_fn(void) { cb_a++; }
    void cb_b_fn(void) { cb_b++; }

    hal_u8 id_a = sw_timer_create(2, TIMER_MODE_PERIODIC, cb_a_fn);
    hal_u8 id_b = sw_timer_create(3, TIMER_MODE_PERIODIC, cb_b_fn);
    (void)id_a; (void)id_b;

    // Process 6 ticks
    int i;
    for (i = 0; i < 6; i++) {
        sw_timer_process();
    }

    // Timer A (period 2): fires at ticks 2, 4, 6 -> 3 times
    TEST_ASSERT(cb_a == 3, "Timer A fired 3 times in 6 ticks");
    // Timer B (period 3): fires at ticks 3, 6 -> 2 times
    TEST_ASSERT(cb_b == 2, "Timer B fired 2 times in 6 ticks");
}

// ============================================================
// Test: Software Timer - Timer pool limit
// ============================================================
void test_sw_timer_pool_limit(void) {
    TEST_CASE("Software Timer Pool Limit");

    sw_timer_init();

    void dummy_cb(void) {}

    int i;
    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        hal_u8 id = sw_timer_create(10, TIMER_MODE_ONE_SHOT, dummy_cb);
        TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer slot %d allocated", i);
    }

    // One more should fail
    hal_u8 id_extra = sw_timer_create(10, TIMER_MODE_ONE_SHOT, dummy_cb);
    TEST_ASSERT(id_extra == HAL_TASK_ID_INVALID, "Extra timer creation fails");
}

// ============================================================
// Main
// ============================================================
int main(void) {
    test_init();

    // Memory tests
    test_memory_alloc_basic();
    test_memory_alloc_zero();
    test_memory_alloc_large();
    test_memory_free_order();
    test_memory_fragmentation();
    test_memory_exhaustion();
    test_memory_alloc_all_free_all();

    // Kernel tests
    test_kernel_init();
    test_kernel_task_create();
    test_kernel_task_limit();
    test_kernel_task_create_no_memory();
    test_kernel_suspend_resume();
    test_kernel_task_delete();
    test_kernel_scheduler_priority();
    test_kernel_scheduler_round_robin();
    test_kernel_set_priority();
    test_kernel_invalid_task_ops();

    // Timer tests
    test_timer_tick_counter();
    test_timer_task_delay_wakeup();
    test_timer_multiple_delays();

    // Mutex tests
    test_mutex_basic();
    test_mutex_double_take();
    test_mutex_give_non_owner();
    test_mutex_priority_inheritance();

    // Semaphore tests
    test_semaphore_basic();
    test_semaphore_exhaustion();
    test_semaphore_max_count();

    // Event group tests
    test_event_group_basic();
    test_event_wait_any_immediate();
    test_event_wait_all_immediate();
    test_event_wait_any_blocked();

    // Queue tests
    test_queue_basic();
    test_queue_fifo_order();
    test_queue_full();
    test_queue_wraparound();
    test_queue_receive_empty();

    // Software timer tests
    test_sw_timer_create();
    test_sw_timer_create_invalid();
    test_sw_timer_oneshot();
    test_sw_timer_periodic();
    test_sw_timer_stop_start();
    test_sw_timer_delete();
    test_sw_timer_multiple();
    test_sw_timer_pool_limit();

    return test_finish();
}

#else
#error "This file is for host-based testing only"
#endif
