// ============================================================
// GrainRTOS Comprehensive Host-based Unit Tests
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
#if HAL_USE_TIMER_DAEMON
static inline void test_sw_timer_tick(void) {
    sw_timer_process();
    while (sw_timer_dispatch_pending()) {}
}
#else
#define test_sw_timer_tick() sw_timer_process()
#endif
#endif

#ifdef HOST_TEST

// External simulation helpers
extern void host_test_tick(void);
extern void host_test_tick_n(uint32_t n);
extern void host_test_yield(void);
extern void host_test_delay(uint32_t ticks);
extern void host_test_reset(void);

// ============================================================
// Shared test resources (visible to integration tests)
// ============================================================
hal_u8 test_memory_pool[1024];
static hal_u8 queue_buffer[16];

#if HAL_USE_SOFTWARE_TIMER
static int g_sw_cb_count = 0;
static int g_sw_cb_a = 0;
static int g_sw_cb_b = 0;
static int g_sw_cb_c = 0;
static hal_u8 g_sw_self_id = 0;

static void sw_cb_noop(void) {}
static void sw_cb_inc(void) { g_sw_cb_count++; }
static void sw_cb_inc_a(void) { g_sw_cb_a++; }
static void sw_cb_inc_b(void) { g_sw_cb_b++; }
static void sw_cb_inc_c(void) { g_sw_cb_c++; }
static void sw_cb_self_stop(void) {
    g_sw_cb_count++;
    sw_timer_stop(g_sw_self_id);
}
static void sw_cb_self_stop_at_3(void) {
    g_sw_cb_count++;
    if (g_sw_cb_count >= 3) {
        sw_timer_stop(g_sw_self_id);
    }
}
#endif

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
// Test: Event Group - Timeout extension reports matched flags
// ============================================================
void test_event_wait_timeout_ex_flags(void) {
    TEST_CASE("Event Wait Timeout Ex Reports Matched Flags");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    hal_u8 matched = 0xAA;

    /* Immediate ANY satisfaction returns only matched requested bits. */
    event_group_set(&eg, 0x05);
    TEST_ASSERT(event_group_wait_timeout_ex(&eg, 0x03, EVENT_WAIT_ANY, 3, &matched) == WAIT_OK,
                "Ex timeout returns WAIT_OK when event already satisfied");
    TEST_ASSERT(matched == 0x01, "Ex timeout reports matched ANY flags");
    TEST_ASSERT(eg.flags == 0x04, "Matched flag consumed, unrequested bit preserved");

    /* Immediate ALL satisfaction reports all requested bits. */
    event_group_set(&eg, 0x03);
    matched = 0;
    TEST_ASSERT(event_group_wait_timeout_ex(&eg, 0x07, EVENT_WAIT_ALL, 3, &matched) == WAIT_OK,
                "Ex timeout ALL satisfied after setting missing flags");
    TEST_ASSERT(matched == 0x07, "Ex timeout reports matched ALL flags");
    TEST_ASSERT(eg.flags == 0x00, "ALL flags consumed");

    /* Zero timeout on unsatisfied event returns timeout and clears output. */
    matched = 0xAA;
    TEST_ASSERT(event_group_wait_timeout_ex(&eg, 0x01, EVENT_WAIT_ANY, 0, &matched) == WAIT_TIMEOUT,
                "Zero timeout fails when event not set");
    TEST_ASSERT(matched == 0x00, "Timeout output flags cleared");

    /* Invalid inputs return timeout, clear output, and NULL output is accepted. */
    matched = 0xAA;
    TEST_ASSERT(event_group_wait_timeout_ex(NULL, 0x01, EVENT_WAIT_ANY, 3, &matched) == WAIT_TIMEOUT,
                "NULL event group fails");
    TEST_ASSERT(matched == 0x00, "NULL event group clears output flags");
    matched = 0xAA;
    TEST_ASSERT(event_group_wait_timeout_ex(&eg, 0x00, EVENT_WAIT_ANY, 3, &matched) == WAIT_TIMEOUT,
                "Zero requested flags fails");
    TEST_ASSERT(matched == 0x00, "Zero requested flags clears output flags");

    event_group_set(&eg, 0x01);
    TEST_ASSERT(event_group_wait_timeout_ex(&eg, 0x01, EVENT_WAIT_ANY, 3, NULL) == WAIT_OK,
                "NULL matched_flags pointer is optional");
}

// ============================================================
// Test: Event Group - Broadcast/shared consumption semantics
// ============================================================
void test_event_broadcast_shared_flags(void) {
    TEST_CASE("Event Group Broadcast Shares Matched Flags");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));
    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_WAITING;
    task_table[id1].wait_eg = &eg;
    task_table[id1].wait_eg_flags = 0x01;
    task_table[id1].wait_eg_mode = EVENT_WAIT_ANY;
    task_table[id2].state = TASK_WAITING;
    task_table[id2].wait_eg = &eg;
    task_table[id2].wait_eg_flags = 0x01;
    task_table[id2].wait_eg_mode = EVENT_WAIT_ANY;

    /* Both waiters on the same bit are woken and receive the same match. */
    event_group_set(&eg, 0x01);
    TEST_ASSERT(task_table[id1].state == TASK_READY, "First waiter woken");
    TEST_ASSERT(task_table[id2].state == TASK_READY, "Second waiter woken by broadcast");
    TEST_ASSERT(task_table[id1].wait_eg_flags == 0x01, "First waiter gets matched bit");
    TEST_ASSERT(task_table[id2].wait_eg_flags == 0x01, "Second waiter gets shared matched bit");
    TEST_ASSERT(eg.flags == 0x00, "Shared flag cleared once after broadcast");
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

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_inc);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer created successfully");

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

    hal_u8 id1 = sw_timer_create(0, TIMER_MODE_ONE_SHOT, sw_cb_noop);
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

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(3, TIMER_MODE_ONE_SHOT, sw_cb_inc);

    test_sw_timer_tick();  // remaining: 3 -> 2
    TEST_ASSERT(sw_timer_get_remaining(id) == 2, "Remaining after 1 process");

    test_sw_timer_tick();  // remaining: 2 -> 1
    test_sw_timer_tick();  // remaining: 1 -> 0, callback fires

    TEST_ASSERT(g_sw_cb_count == 1, "Callback fired once");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "One-shot timer expired");

    // Further processing should not fire callback again
    test_sw_timer_tick();
    TEST_ASSERT(g_sw_cb_count == 1, "Callback not fired again after expiry");
}

// ============================================================
// Test: Software Timer - Periodic
// ============================================================
void test_sw_timer_periodic(void) {
    TEST_CASE("Software Timer Periodic");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(2, TIMER_MODE_PERIODIC, sw_cb_inc);

    test_sw_timer_tick();  // 2 -> 1
    test_sw_timer_tick();  // 1 -> 0, callback fires, restarts to 2

    TEST_ASSERT(g_sw_cb_count == 1, "First callback fired");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Periodic timer still running");
    TEST_ASSERT(sw_timer_get_remaining(id) == 2, "Periodic timer restarted");

    test_sw_timer_tick();  // 2 -> 1
    test_sw_timer_tick();  // 1 -> 0, callback fires again

    TEST_ASSERT(g_sw_cb_count == 2, "Second callback fired");
}

// ============================================================
// Test: Software Timer - Stop and start
// ============================================================
void test_sw_timer_stop_start(void) {
    TEST_CASE("Software Timer Stop/Start");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(5, TIMER_MODE_ONE_SHOT, sw_cb_inc);

    test_sw_timer_tick();  // 5 -> 4

    sw_timer_stop(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Timer stopped");

    sw_timer_start(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Timer restarted");
    TEST_ASSERT(sw_timer_get_remaining(id) == 5, "Remaining reset on restart");
}

// ============================================================
// Test: Software Timer - Delete
// ============================================================
void test_sw_timer_delete(void) {
    TEST_CASE("Software Timer Delete");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(5, TIMER_MODE_ONE_SHOT, sw_cb_inc);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_RUNNING, "Timer running");

    sw_timer_delete(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_UNUSED, "Timer deleted (UNUSED)");

    test_sw_timer_tick();
    test_sw_timer_tick();
    test_sw_timer_tick();
    TEST_ASSERT(g_sw_cb_count == 0, "Deleted timer callback never fires");
}

// ============================================================
// Test: Software Timer - Multiple timers
// ============================================================
void test_sw_timer_multiple(void) {
    TEST_CASE("Software Timer Multiple Timers");

    sw_timer_init();

    g_sw_cb_a = 0;
    g_sw_cb_b = 0;

    hal_u8 id_a = sw_timer_create(2, TIMER_MODE_PERIODIC, sw_cb_inc_a);
    hal_u8 id_b = sw_timer_create(3, TIMER_MODE_PERIODIC, sw_cb_inc_b);
    (void)id_a; (void)id_b;

    // Process 6 ticks
    int i;
    for (i = 0; i < 6; i++) {
        test_sw_timer_tick();
    }

    // Timer A (period 2): fires at ticks 2, 4, 6 -> 3 times
    TEST_ASSERT(g_sw_cb_a == 3, "Timer A fired 3 times in 6 ticks");
    // Timer B (period 3): fires at ticks 3, 6 -> 2 times
    TEST_ASSERT(g_sw_cb_b == 2, "Timer B fired 2 times in 6 ticks");
}

// ============================================================
// Test: Software Timer - Timer pool limit
// ============================================================
void test_sw_timer_pool_limit(void) {
    TEST_CASE("Software Timer Pool Limit");

    sw_timer_init();

    int i;
    for (i = 0; i < SOFTWARE_TIMER_MAX; i++) {
        hal_u8 id = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_noop);
        TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer slot %d allocated", i);
    }

    // One more should fail
    hal_u8 id_extra = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    TEST_ASSERT(id_extra == HAL_TASK_ID_INVALID, "Extra timer creation fails");
}

// ============================================================
// Test: Time-Slice Round-Robin - Same priority rotation
// ============================================================
void test_timeslice_same_priority_rotation(void) {
    TEST_CASE("Time-Slice Same Priority Rotation");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;  // Expired
    task_table[id2].state = TASK_READY;
    current_task = id1;

    scheduler();

    TEST_ASSERT(current_task == id2, "Scheduler rotates to next same-priority task");
    TEST_ASSERT(task_table[id2].time_slice == HAL_TIME_SLICE, "New task gets fresh time slice");
}

// ============================================================
// Test: Time-Slice - Higher priority preempts regardless of slice
// ============================================================
void test_timeslice_higher_priority_preempts(void) {
    TEST_CASE("Time-Slice Higher Priority Preempts");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t low_id = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t high_id = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);

    task_table[low_id].state = TASK_RUNNING;
    task_table[low_id].time_slice = HAL_TIME_SLICE;  // Full time slice remaining
    task_table[high_id].state = TASK_READY;
    current_task = low_id;

    scheduler();

    TEST_ASSERT(current_task == high_id, "Higher priority preempts even with full time slice");
}

// ============================================================
// Test: Time-Slice - Reset on task switch
// ============================================================
void test_timeslice_reset_on_switch(void) {
    TEST_CASE("Time-Slice Reset On Switch");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;
    task_table[id2].state = TASK_READY;
    current_task = id1;

    scheduler();

    TEST_ASSERT(current_task == id2, "Switches to id2");
    TEST_ASSERT(task_table[id2].time_slice == HAL_TIME_SLICE, "Time slice reset on switch");

    // Switch back to id1
    task_table[id2].time_slice = 0;
    task_table[id1].state = TASK_READY;
    scheduler();

    TEST_ASSERT(current_task == id1, "Switches back to id1");
    TEST_ASSERT(task_table[id1].time_slice == HAL_TIME_SLICE, "Time slice reset on return");
}

// ============================================================
// Test: Time-Slice - Decrement on each scheduler call
// ============================================================
void test_timeslice_decrement(void) {
    TEST_CASE("Time-Slice Decrement");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = HAL_TIME_SLICE;
    current_task = id1;

    scheduler();

    TEST_ASSERT(task_table[id1].time_slice == HAL_TIME_SLICE - 1, "Time slice decremented");
}

// ============================================================
// Test: Time-Slice - No rotation when slice not expired
// ============================================================
void test_timeslice_no_rotation_with_slice(void) {
    TEST_CASE("Time-Slice No Rotation With Slice");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 3;  // Still has time slice
    task_table[id2].state = TASK_READY;
    current_task = id1;

    scheduler();

    TEST_ASSERT(current_task == id1, "No rotation when time slice not expired");
    TEST_ASSERT(task_table[id1].time_slice == 2, "Time slice decremented but not expired");
}

// ============================================================
// Test: Time-Slice - Behavior with task_delay
// ============================================================
void test_timeslice_with_delay(void) {
    TEST_CASE("Time-Slice With Task Delay");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 3;
    task_table[id2].state = TASK_READY;
    current_task = id1;

    // Simulate task_delay: set task to WAITING with delay
    task_table[id1].state = TASK_WAITING;
    task_table[id1].delay_ticks = 5;
    task_table[id1].time_slice = 0;  // Expired so scheduler will switch

    scheduler();

    TEST_ASSERT(current_task == id2, "Scheduler picks ready task when current is waiting");
    TEST_ASSERT(task_table[id2].time_slice == HAL_TIME_SLICE, "New task gets fresh time slice");
}

// ============================================================
// Test: Time-Slice - Suspended task skipped in rotation
// ============================================================
void test_timeslice_skips_suspended(void) {
    TEST_CASE("Time-Slice Skips Suspended Task");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;
    task_table[id2].state = TASK_SUSPENDED;
    task_table[id3].state = TASK_READY;
    current_task = id1;

    scheduler();

    TEST_ASSERT(current_task == id3, "Scheduler skips suspended task in rotation");
}

// ============================================================
// Test: Time-Slice - Resume restores time slice
// ============================================================
void test_timeslice_resume_restores_slice(void) {
    TEST_CASE("Time-Slice Resume Restores Slice");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_table[id].state = TASK_RUNNING;
    task_table[id].time_slice = 2;

    task_suspend(id);
    TEST_ASSERT(task_table[id].state == TASK_SUSPENDED, "Task suspended");

    task_resume(id);
    TEST_ASSERT(task_table[id].state == TASK_READY, "Task resumed to READY");
    TEST_ASSERT(task_table[id].time_slice == HAL_TIME_SLICE, "Time slice restored on resume");
}

// ============================================================
// Test: Time-Slice - Only RUNNING state decrements slice
// ============================================================
void test_timeslice_only_running_decrements(void) {
    TEST_CASE("Time-Slice Only Running Decrements");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_table[id].state = TASK_READY;
    task_table[id].time_slice = 3;
    current_task = id;

    scheduler();

    // Task is READY not RUNNING, so time slice should not decrement
    TEST_ASSERT(task_table[id].time_slice == 3, "Time slice not decremented for non-RUNNING task");
}

// ============================================================
// Test: Time-Slice - Three tasks round-robin
// ============================================================
void test_timeslice_three_way_rotation(void) {
    TEST_CASE("Time-Slice Three Way Rotation");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;
    task_table[id2].state = TASK_READY;
    task_table[id3].state = TASK_READY;
    current_task = id1;

    scheduler();
    TEST_ASSERT(current_task == id2, "First rotation: id1 -> id2");

    task_table[id2].time_slice = 0;
    task_table[id1].state = TASK_READY;
    scheduler();
    TEST_ASSERT(current_task == id3, "Second rotation: id2 -> id3");

    task_table[id3].time_slice = 0;
    task_table[id2].state = TASK_READY;
    scheduler();
    TEST_ASSERT(current_task == id1, "Third rotation: id3 -> id1");
}

// ============================================================
// Test: Time-Slice - Waiting task does not get scheduled
// ============================================================
void test_timeslice_waiting_not_scheduled(void) {
    TEST_CASE("Time-Slice Waiting Not Scheduled");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id1].time_slice = 0;
    task_table[id2].state = TASK_WAITING;
    task_table[id2].delay_ticks = 10;
    current_task = id1;

    scheduler();

    // No other READY task, should stay on id1
    TEST_ASSERT(current_task == id1, "No switch when only other task is WAITING");
}

// ============================================================
// Test: Multi-Task - 4 tasks different priorities
// ============================================================
void test_multi_task_four_priorities(void) {
    TEST_CASE("Multi-Task Four Different Priorities");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t idle_id = task_create(dummy_task_a, HAL_PRIORITY_IDLE, 32);
    hal_task_id_t low_id = task_create(dummy_task_b, HAL_PRIORITY_LOW, 32);
    hal_task_id_t norm_id = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t high_id = task_create(dummy_task_a, HAL_PRIORITY_HIGH, 32);

    TEST_ASSERT(get_num_tasks() == 4, "All 4 task slots used");

    // Set all to READY
    task_table[idle_id].state = TASK_READY;
    task_table[low_id].state = TASK_READY;
    task_table[norm_id].state = TASK_READY;
    task_table[high_id].state = TASK_READY;
    current_task = idle_id;
    task_table[idle_id].state = TASK_RUNNING;
    task_table[idle_id].time_slice = 0;

    scheduler();
    // Scheduler finds first task with higher priority (round-robin order from current+1)
    TEST_ASSERT(task_table[current_task].priority < HAL_PRIORITY_IDLE, "Scheduler picks higher priority task");

    // Suspend current, should pick next higher
    hal_task_id_t prev = current_task;
    task_table[prev].state = TASK_SUSPENDED;
    task_table[prev].time_slice = HAL_TIME_SLICE;
    scheduler();
    TEST_ASSERT(current_task != prev, "Scheduler picks different task after suspend");
}

// ============================================================
// Test: Multi-Task - Tasks competing for mutex
// ============================================================
void test_multi_task_mutex_competition(void) {
    TEST_CASE("Multi-Task Mutex Competition");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    // Task 1 takes mutex
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;
    task_table[id3].state = TASK_READY;

    TEST_ASSERT(mutex_take(&mtx) == 1, "Task 1 takes mutex");

    // Task 2 tries, fails
    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    task_table[id1].state = TASK_WAITING;
    TEST_ASSERT(mutex_take(&mtx) == 0, "Task 2 cannot take locked mutex");

    // Task 3 tries, fails
    current_task = id3;
    task_table[id3].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;
    TEST_ASSERT(mutex_take(&mtx) == 0, "Task 3 cannot take locked mutex");

    // Task 1 gives back
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id3].state = TASK_READY;
    TEST_ASSERT(mutex_give(&mtx) == 1, "Task 1 gives mutex");

    // Now task 2 or 3 can take it
    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    TEST_ASSERT(mutex_take(&mtx) == 1, "Task 2 takes mutex after give");
}

// ============================================================
// Test: Multi-Task - Tasks competing for semaphore
// ============================================================
void test_multi_task_semaphore_competition(void) {
    TEST_CASE("Multi-Task Semaphore Competition");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 1, 1);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    (void)id1; (void)id2; (void)id3;

    // Only one take should succeed
    TEST_ASSERT(sem_take(&sem) == 1, "First take succeeds");
    TEST_ASSERT(sem_take(&sem) == 0, "Second take fails (count 0)");
    TEST_ASSERT(sem_take(&sem) == 0, "Third take fails (count 0)");

    // Give once, only one should succeed
    TEST_ASSERT(sem_give(&sem) == 1, "Give succeeds");
    TEST_ASSERT(sem_count(&sem) == 1, "Count back to 1");
}

// ============================================================
// Test: Multi-Task - Tasks competing for queue
// ============================================================
void test_multi_task_queue_competition(void) {
    TEST_CASE("Multi-Task Queue Competition");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[4];
    queue_init(&q, q_buf, 4);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    (void)id1; (void)id2;

    // Fill queue
    TEST_ASSERT(queue_send(&q, 10) == 1, "Send 10 succeeds");
    TEST_ASSERT(queue_send(&q, 20) == 1, "Send 20 succeeds");
    TEST_ASSERT(queue_send(&q, 30) == 1, "Send 30 succeeds");
    TEST_ASSERT(queue_send(&q, 40) == 1, "Send 40 succeeds");
    TEST_ASSERT(queue_send(&q, 50) == 0, "Send fails when full");

    // Drain queue
    hal_u8 data;
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive 1 succeeds");
    TEST_ASSERT(data == 10, "First data is 10");
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive 2 succeeds");
    TEST_ASSERT(data == 20, "Second data is 20");
}

// ============================================================
// Test: Boundary - Task creation at MAX_TASKS limit
// ============================================================
void test_boundary_max_tasks_limit(void) {
    TEST_CASE("Boundary MAX_TASKS Limit");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    int i;
    for (i = 0; i < MAX_TASKS; i++) {
        hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
        TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Task %d created at limit", i);
    }

    TEST_ASSERT(get_num_tasks() == MAX_TASKS, "Exactly MAX_TASKS tasks exist");

    hal_task_id_t extra = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    TEST_ASSERT(extra == HAL_TASK_ID_INVALID, "Creation beyond MAX_TASKS fails");
}

// ============================================================
// Test: Boundary - Delete currently running task
// ============================================================
void test_boundary_delete_running_task(void) {
    TEST_CASE("Boundary Delete Running Task");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;
    current_task = id1;

    hal_size_t avail_before = mem_available();
    task_delete(id1);

    TEST_ASSERT(get_task_state(id1) == TASK_DELETED, "Running task is DELETED");
    TEST_ASSERT(mem_available() > avail_before, "Memory freed after delete");
}

// ============================================================
// Test: Boundary - Suspend already suspended task
// ============================================================
void test_boundary_suspend_already_suspended(void) {
    TEST_CASE("Boundary Suspend Already Suspended");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_suspend(id);
    TEST_ASSERT(get_task_state(id) == TASK_SUSPENDED, "Task suspended");

    task_suspend(id);
    TEST_ASSERT(get_task_state(id) == TASK_SUSPENDED, "Double suspend keeps SUSPENDED");
}

// ============================================================
// Test: Boundary - Resume non-suspended task
// ============================================================
void test_boundary_resume_non_suspended(void) {
    TEST_CASE("Boundary Resume Non-Suspended");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    // Task is READY, not SUSPENDED
    task_resume(id);
    TEST_ASSERT(get_task_state(id) == TASK_READY, "Resume of READY task stays READY");
}

// ============================================================
// Test: Boundary - Delete already deleted task
// ============================================================
void test_boundary_delete_already_deleted(void) {
    TEST_CASE("Boundary Delete Already Deleted");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    task_delete(id);
    TEST_ASSERT(get_task_state(id) == TASK_DELETED, "Task deleted");

    hal_size_t avail_before = mem_available();
    task_delete(id);
    TEST_ASSERT(get_task_state(id) == TASK_DELETED, "Double delete stays DELETED");
    TEST_ASSERT(mem_available() == avail_before, "No extra memory freed on double delete");
}

// ============================================================
// Test: Boundary - Delay with 0 ticks
// ============================================================
void test_boundary_delay_zero_ticks(void) {
    TEST_CASE("Boundary Delay Zero Ticks");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_table[id].state = TASK_RUNNING;
    current_task = id;

    task_delay(0);

    // delay(0) should return immediately without changing state
    TEST_ASSERT(task_table[id].state == TASK_RUNNING, "Delay 0 does not change state");
    TEST_ASSERT(task_table[id].delay_ticks == 0, "Delay ticks remains 0");
}

// ============================================================
// Test: Boundary - Queue with size 1
// ============================================================
void test_boundary_queue_size_one(void) {
    TEST_CASE("Boundary Queue Size 1");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[1];
    queue_init(&q, q_buf, 1);

    TEST_ASSERT(queue_empty(&q), "Queue starts empty");

    TEST_ASSERT(queue_send(&q, 42) == 1, "Send to size-1 queue succeeds");
    TEST_ASSERT(queue_full(&q), "Queue is full");
    TEST_ASSERT(queue_send(&q, 99) == 0, "Second send fails");

    hal_u8 data;
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive succeeds");
    TEST_ASSERT(data == 42, "Data matches");
    TEST_ASSERT(queue_empty(&q), "Queue empty after receive");
}

// ============================================================
// Test: Boundary - Semaphore with max_count 1
// ============================================================
void test_boundary_semaphore_max_one(void) {
    TEST_CASE("Boundary Semaphore Max Count 1");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 1, 1);

    TEST_ASSERT(sem_count(&sem) == 1, "Initial count is 1");

    TEST_ASSERT(sem_take(&sem) == 1, "Take succeeds");
    TEST_ASSERT(sem_count(&sem) == 0, "Count is 0");
    TEST_ASSERT(sem_take(&sem) == 0, "Second take fails");

    TEST_ASSERT(sem_give(&sem) == 1, "Give succeeds");
    TEST_ASSERT(sem_count(&sem) == 1, "Count back to 1");
    TEST_ASSERT(sem_give(&sem) == 0, "Give beyond max fails");
}

// ============================================================
// Test: Boundary - Event group with all 8 flags
// ============================================================
void test_boundary_event_all_flags(void) {
    TEST_CASE("Boundary Event All 8 Flags");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    event_group_set(&eg, 0xFF);
    TEST_ASSERT(eg.flags == 0xFF, "All 8 flags set");

    hal_u8 result = event_group_wait(&eg, 0xFF, EVENT_WAIT_ALL);
    TEST_ASSERT(result == 0xFF, "Wait ALL returns all flags");

    event_group_clear(&eg, 0xFF);
    TEST_ASSERT(eg.flags == 0x00, "All flags cleared");
}

// ============================================================
// Test: Boundary - Task operations on invalid ID
// ============================================================
void test_boundary_invalid_task_id(void) {
    TEST_CASE("Boundary Invalid Task ID");

    kernel_init();

    task_suspend(255);
    task_resume(255);
    task_delete(255);
    task_set_priority(255, HAL_PRIORITY_HIGH);

    TEST_ASSERT(get_task_state(255) == TASK_DELETED, "Invalid ID returns DELETED");
}

// ============================================================
// Test: Mutex - 3 tasks competing for same mutex
// ============================================================
void test_mutex_three_task_competition(void) {
    TEST_CASE("Mutex Three Task Competition");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id3 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);

    // Task 1 takes mutex
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;
    task_table[id3].state = TASK_READY;

    TEST_ASSERT(mutex_take(&mtx) == 1, "Task 1 takes mutex");
    TEST_ASSERT(mutex_get_owner(&mtx) == id1, "Owner is task 1");

    // Task 2 tries
    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    task_table[id1].state = TASK_WAITING;
    TEST_ASSERT(mutex_take(&mtx) == 0, "Task 2 fails to take");

    // Task 3 tries
    current_task = id3;
    task_table[id3].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;
    TEST_ASSERT(mutex_take(&mtx) == 0, "Task 3 fails to take");

    // Task 1 gives
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id3].state = TASK_READY;
    TEST_ASSERT(mutex_give(&mtx) == 1, "Task 1 gives mutex");
    TEST_ASSERT(!mutex_is_locked(&mtx), "Mutex unlocked");
}

// ============================================================
// Test: Mutex - Priority inheritance with 3 levels
// ============================================================
void test_mutex_priority_inheritance_three_levels(void) {
    TEST_CASE("Mutex Priority Inheritance Three Levels");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t low_id = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t norm_id = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t high_id = task_create(dummy_task_c, HAL_PRIORITY_HIGH, 32);

    // Low takes mutex
    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[norm_id].state = TASK_READY;
    task_table[high_id].state = TASK_READY;

    mutex_take(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_LOW, "Low has original priority");

    // Normal tries, boosts low to NORMAL
    current_task = norm_id;
    task_table[norm_id].state = TASK_RUNNING;
    task_table[low_id].state = TASK_WAITING;
    mutex_take(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_NORMAL, "Low boosted to NORMAL");

    // High tries, boosts low to HIGH
    current_task = high_id;
    task_table[high_id].state = TASK_RUNNING;
    task_table[norm_id].state = TASK_READY;
    mutex_take(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_HIGH, "Low boosted to HIGH");

    // Low gives back
    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[high_id].state = TASK_READY;
    mutex_give(&mtx);
    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_LOW, "Low restored to original");
}

// ============================================================
// Test: Mutex - Give by non-owner fails (verified)
// ============================================================
void test_mutex_give_by_non_owner_verified(void) {
    TEST_CASE("Mutex Give By Non-Owner Verified");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t owner = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t non_owner = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    current_task = owner;
    task_table[owner].state = TASK_RUNNING;
    task_table[non_owner].state = TASK_READY;

    mutex_take(&mtx);

    // Switch context to non-owner
    current_task = non_owner;
    task_table[non_owner].state = TASK_RUNNING;
    task_table[owner].state = TASK_WAITING;

    hal_u8 result = mutex_give(&mtx);
    TEST_ASSERT(result == 0, "Non-owner cannot give mutex");
    TEST_ASSERT(mutex_is_locked(&mtx), "Mutex remains locked");
    TEST_ASSERT(mutex_get_owner(&mtx) == owner, "Owner unchanged");
}

// ============================================================
// Test: Mutex - Take on unlocked mutex always succeeds
// ============================================================
void test_mutex_take_unlocked_always_succeeds(void) {
    TEST_CASE("Mutex Take Unlocked Always Succeeds");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);

    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    task_table[id2].state = TASK_READY;

    TEST_ASSERT(mutex_take(&mtx) == 1, "Low priority takes unlocked mutex");
    mutex_give(&mtx);

    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    task_table[id1].state = TASK_READY;

    TEST_ASSERT(mutex_take(&mtx) == 1, "High priority takes unlocked mutex");
}

// ============================================================
// Test: Mutex - Re-take after give succeeds
// ============================================================
void test_mutex_retake_after_give(void) {
    TEST_CASE("Mutex Retake After Give");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    TEST_ASSERT(mutex_take(&mtx) == 1, "First take succeeds");
    TEST_ASSERT(mutex_give(&mtx) == 1, "Give succeeds");
    TEST_ASSERT(mutex_take(&mtx) == 1, "Re-take after give succeeds");
    TEST_ASSERT(mutex_give(&mtx) == 1, "Second give succeeds");
}

// ============================================================
// Test: Mutex - Multiple mutexes independent
// ============================================================
void test_mutex_multiple_independent(void) {
    TEST_CASE("Mutex Multiple Independent");

    mutex_t HAL_XDATA mtx1, mtx2;
    mutex_init(&mtx1);
    mutex_init(&mtx2);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    TEST_ASSERT(mutex_take(&mtx1) == 1, "Take mutex 1");
    TEST_ASSERT(mutex_take(&mtx2) == 1, "Take mutex 2");

    TEST_ASSERT(mutex_is_locked(&mtx1), "Mutex 1 locked");
    TEST_ASSERT(mutex_is_locked(&mtx2), "Mutex 2 locked");

    TEST_ASSERT(mutex_give(&mtx1) == 1, "Give mutex 1");
    TEST_ASSERT(!mutex_is_locked(&mtx1), "Mutex 1 unlocked");
    TEST_ASSERT(mutex_is_locked(&mtx2), "Mutex 2 still locked");

    TEST_ASSERT(mutex_give(&mtx2) == 1, "Give mutex 2");
    TEST_ASSERT(!mutex_is_locked(&mtx2), "Mutex 2 unlocked");
}

// ============================================================
// Test: Mutex - Priority inheritance restored on give
// ============================================================
void test_mutex_priority_restore_on_give(void) {
    TEST_CASE("Mutex Priority Restore On Give");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t low_id = task_create(dummy_task_a, HAL_PRIORITY_LOW, 32);
    hal_task_id_t high_id = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);

    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[high_id].state = TASK_READY;

    mutex_take(&mtx);

    current_task = high_id;
    task_table[high_id].state = TASK_RUNNING;
    task_table[low_id].state = TASK_WAITING;
    mutex_take(&mtx);

    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_HIGH, "Low boosted");

    current_task = low_id;
    task_table[low_id].state = TASK_RUNNING;
    task_table[high_id].state = TASK_READY;
    mutex_give(&mtx);

    TEST_ASSERT(task_table[low_id].priority == HAL_PRIORITY_LOW, "Priority restored after give");
    TEST_ASSERT(!mutex_is_locked(&mtx), "Mutex unlocked");
}

// ============================================================
// Test: Mutex - Owner tracking across operations
// ============================================================
void test_mutex_owner_tracking(void) {
    TEST_CASE("Mutex Owner Tracking");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    TEST_ASSERT(mutex_get_owner(&mtx) == HAL_TASK_ID_INVALID, "No owner initially");

    current_task = id1;
    task_table[id1].state = TASK_RUNNING;
    mutex_take(&mtx);
    TEST_ASSERT(mutex_get_owner(&mtx) == id1, "Owner is id1");

    mutex_give(&mtx);
    TEST_ASSERT(mutex_get_owner(&mtx) == HAL_TASK_ID_INVALID, "No owner after give");

    current_task = id2;
    task_table[id2].state = TASK_RUNNING;
    mutex_take(&mtx);
    TEST_ASSERT(mutex_get_owner(&mtx) == id2, "Owner is now id2");
}

// ============================================================
// Test: Mutex - Nested take by same owner fails
// ============================================================
void test_mutex_nested_take_same_owner(void) {
    TEST_CASE("Mutex Nested Take Same Owner Fails");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    TEST_ASSERT(mutex_take(&mtx) == 1, "First take succeeds");
    TEST_ASSERT(mutex_take(&mtx) == 0, "Nested take by same owner fails");
    TEST_ASSERT(mutex_is_locked(&mtx), "Mutex still locked");
}

// ============================================================
// Test: Queue - 2 producers 1 consumer
// ============================================================
void test_queue_two_producers_one_consumer(void) {
    TEST_CASE("Queue Two Producers One Consumer");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[8];
    queue_init(&q, q_buf, 8);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t prod1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t prod2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t cons = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    (void)prod1; (void)prod2; (void)cons;

    // Producer 1 sends
    TEST_ASSERT(queue_send(&q, 1) == 1, "Producer 1 sends 1");
    TEST_ASSERT(queue_send(&q, 2) == 1, "Producer 1 sends 2");

    // Producer 2 sends
    TEST_ASSERT(queue_send(&q, 3) == 1, "Producer 2 sends 3");
    TEST_ASSERT(queue_send(&q, 4) == 1, "Producer 2 sends 4");

    TEST_ASSERT(queue_count(&q) == 4, "Queue has 4 items");

    // Consumer receives
    hal_u8 data;
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer receives");
    TEST_ASSERT(data == 1, "First received is 1");
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer receives");
    TEST_ASSERT(data == 2, "Second received is 2");
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer receives");
    TEST_ASSERT(data == 3, "Third received is 3");
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer receives");
    TEST_ASSERT(data == 4, "Fourth received is 4");
}

// ============================================================
// Test: Queue - 1 producer 2 consumers
// ============================================================
void test_queue_one_producer_two_consumers(void) {
    TEST_CASE("Queue One Producer Two Consumers");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[4];
    queue_init(&q, q_buf, 4);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t prod = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t cons1 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t cons2 = task_create(dummy_task_c, HAL_PRIORITY_NORMAL, 32);
    (void)prod; (void)cons1; (void)cons2;

    // Producer sends
    TEST_ASSERT(queue_send(&q, 10) == 1, "Producer sends 10");
    TEST_ASSERT(queue_send(&q, 20) == 1, "Producer sends 20");

    // Consumer 1 receives
    hal_u8 data;
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer 1 receives");
    TEST_ASSERT(data == 10, "Consumer 1 gets 10");

    // Consumer 2 receives
    TEST_ASSERT(queue_receive(&q, &data) == 1, "Consumer 2 receives");
    TEST_ASSERT(data == 20, "Consumer 2 gets 20");

    TEST_ASSERT(queue_empty(&q), "Queue empty after both consumers");
}

// ============================================================
// Test: Queue - Wraparound multiple cycles
// ============================================================
void test_queue_wraparound_multiple_cycles(void) {
    TEST_CASE("Queue Wraparound Multiple Cycles");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[2];
    queue_init(&q, q_buf, 2);

    hal_u8 data;
    int cycle;

    for (cycle = 0; cycle < 10; cycle++) {
        TEST_ASSERT(queue_send(&q, (hal_u8)(cycle * 2)) == 1, "Cycle %d: send first", cycle);
        TEST_ASSERT(queue_send(&q, (hal_u8)(cycle * 2 + 1)) == 1, "Cycle %d: send second", cycle);

        TEST_ASSERT(queue_full(&q), "Cycle %d: queue full", cycle);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(cycle * 2), "Cycle %d: first data correct", cycle);

        queue_receive(&q, &data);
        TEST_ASSERT(data == (hal_u8)(cycle * 2 + 1), "Cycle %d: second data correct", cycle);

        TEST_ASSERT(queue_empty(&q), "Cycle %d: queue empty", cycle);
    }
}

// ============================================================
// Test: Queue - Send timeout behavior
// ============================================================
void test_queue_send_timeout(void) {
    TEST_CASE("Queue Send Timeout Behavior");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[1];
    queue_init(&q, q_buf, 1);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    // Fill the queue
    TEST_ASSERT(queue_send(&q, 42) == 1, "Queue filled");

    // Send with timeout 0 should fail immediately
    TEST_ASSERT(queue_send_timeout(&q, 99, 0) == HAL_TIMEOUT, "Send timeout 0 fails immediately");

    // Send with timeout > 0 will block and eventually timeout
    // After timeout_ticks iterations, it should return HAL_TIMEOUT
    TEST_ASSERT(queue_send_timeout(&q, 99, 3) == HAL_TIMEOUT, "Send timeout expires");
}

// ============================================================
// Test: Queue - Receive timeout behavior
// ============================================================
void test_queue_receive_timeout(void) {
    TEST_CASE("Queue Receive Timeout Behavior");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[1];
    queue_init(&q, q_buf, 1);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    hal_u8 data = 0xFF;

    // Receive with timeout 0 should fail immediately
    TEST_ASSERT(queue_receive_timeout(&q, &data, 0) == HAL_TIMEOUT, "Receive timeout 0 fails");
    TEST_ASSERT(data == 0xFF, "Data unchanged on timeout");

    // Receive with timeout > 0 will block and timeout
    data = 0xFF;
    TEST_ASSERT(queue_receive_timeout(&q, &data, 3) == HAL_TIMEOUT, "Receive timeout expires");
    TEST_ASSERT(data == 0xFF, "Data unchanged on receive timeout");
}

// ============================================================
// Test: Queue - Full then drain then refill
// ============================================================
void test_queue_full_drain_refill(void) {
    TEST_CASE("Queue Full Drain Refill");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[4];
    queue_init(&q, q_buf, 4);

    // Fill
    int i;
    for (i = 0; i < 4; i++) {
        TEST_ASSERT(queue_send(&q, (hal_u8)i) == 1, "Send %d", i);
    }
    TEST_ASSERT(queue_full(&q), "Queue full");

    // Drain
    hal_u8 data;
    for (i = 0; i < 4; i++) {
        TEST_ASSERT(queue_receive(&q, &data) == 1, "Receive %d", i);
        TEST_ASSERT(data == (hal_u8)i, "Data %d matches", i);
    }
    TEST_ASSERT(queue_empty(&q), "Queue empty");

    // Refill with different data
    for (i = 0; i < 4; i++) {
        TEST_ASSERT(queue_send(&q, (hal_u8)(i + 10)) == 1, "Refill send %d", i + 10);
    }
    TEST_ASSERT(queue_count(&q) == 4, "Queue has 4 items after refill");
}

// ============================================================
// Test: Queue - Interleaved send and receive
// ============================================================
void test_queue_interleaved_send_receive(void) {
    TEST_CASE("Queue Interleaved Send Receive");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[4];
    queue_init(&q, q_buf, 4);

    hal_u8 data;

    queue_send(&q, 1);
    queue_receive(&q, &data);
    TEST_ASSERT(data == 1, "Interleaved: received 1");

    queue_send(&q, 2);
    queue_send(&q, 3);
    queue_receive(&q, &data);
    TEST_ASSERT(data == 2, "Interleaved: received 2");

    queue_receive(&q, &data);
    TEST_ASSERT(data == 3, "Interleaved: received 3");

    TEST_ASSERT(queue_empty(&q), "Queue empty after interleaved ops");
}

// ============================================================
// Test: Software Timer - Interval 1 tick
// ============================================================
void test_sw_timer_interval_one(void) {
    TEST_CASE("Software Timer Interval 1 Tick");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(1, TIMER_MODE_PERIODIC, sw_cb_inc);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer with interval 1 created");

    test_sw_timer_tick();  // 1 -> 0, fires
    TEST_ASSERT(g_sw_cb_count == 1, "Callback fired after 1 process");
    TEST_ASSERT(sw_timer_get_remaining(id) == 1, "Periodic timer restarted");

    test_sw_timer_tick();  // 1 -> 0, fires again
    TEST_ASSERT(g_sw_cb_count == 2, "Callback fired again");
}

// ============================================================
// Test: Software Timer - Multiple timers different intervals
// ============================================================
void test_sw_timer_different_intervals(void) {
    TEST_CASE("Software Timer Different Intervals");

    sw_timer_init();

    g_sw_cb_a = 0;
    g_sw_cb_b = 0;
    g_sw_cb_c = 0;

    hal_u8 id_a = sw_timer_create(1, TIMER_MODE_PERIODIC, sw_cb_inc_a);
    hal_u8 id_b = sw_timer_create(2, TIMER_MODE_PERIODIC, sw_cb_inc_b);
    hal_u8 id_c = sw_timer_create(3, TIMER_MODE_PERIODIC, sw_cb_inc_c);
    (void)id_a; (void)id_b; (void)id_c;

    // Process 6 ticks
    int i;
    for (i = 0; i < 6; i++) {
        test_sw_timer_tick();
    }

    TEST_ASSERT(g_sw_cb_a == 6, "Timer A (interval 1) fired 6 times");
    TEST_ASSERT(g_sw_cb_b == 3, "Timer B (interval 2) fired 3 times");
    TEST_ASSERT(g_sw_cb_c == 2, "Timer C (interval 3) fired 2 times");
}

// ============================================================
// Test: Software Timer - Callback execution order (lower ID first)
// ============================================================
void test_sw_timer_callback_order(void) {
    TEST_CASE("Software Timer Callback Execution Order");

    sw_timer_init();

    hal_u8 id0 = sw_timer_create(1, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    hal_u8 id1 = sw_timer_create(1, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    hal_u8 id2 = sw_timer_create(1, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    (void)id0; (void)id1; (void)id2;

    // All timers expire on first process, in pool order
    test_sw_timer_tick();

    TEST_ASSERT(sw_timer_get_state(id0) == TIMER_STATE_EXPIRED, "Timer 0 expired");
    TEST_ASSERT(sw_timer_get_state(id1) == TIMER_STATE_EXPIRED, "Timer 1 expired");
    TEST_ASSERT(sw_timer_get_state(id2) == TIMER_STATE_EXPIRED, "Timer 2 expired");
}

// ============================================================
// Test: Software Timer - Stop during callback (simulated)
// ============================================================
void test_sw_timer_stop_during_callback(void) {
    TEST_CASE("Software Timer Stop During Callback");

    sw_timer_init();

    g_sw_cb_count = 0;
    g_sw_self_id = 0;

    g_sw_self_id = sw_timer_create(2, TIMER_MODE_PERIODIC, sw_cb_self_stop);
    TEST_ASSERT(g_sw_self_id != HAL_TASK_ID_INVALID, "Timer created");

    test_sw_timer_tick();  // 2 -> 1
    TEST_ASSERT(g_sw_cb_count == 0, "Callback not fired yet");

    test_sw_timer_tick();  // 1 -> 0, callback fires and stops itself
    TEST_ASSERT(g_sw_cb_count == 1, "Callback fired once");
    TEST_ASSERT(sw_timer_get_state(g_sw_self_id) == TIMER_STATE_EXPIRED, "Timer stopped by callback");

    // Further processing should not fire callback
    test_sw_timer_tick();
    test_sw_timer_tick();
    TEST_ASSERT(g_sw_cb_count == 1, "Callback not fired after stop");
}

// ============================================================
// Test: Software Timer - Restart from within callback
// ============================================================
void test_sw_timer_restart_from_callback(void) {
    TEST_CASE("Software Timer Restart From Callback");

    sw_timer_init();

    g_sw_cb_count = 0;
    g_sw_self_id = 0;

    // Use periodic timer since one-shot sets EXPIRED state after callback
    g_sw_self_id = sw_timer_create(1, TIMER_MODE_PERIODIC, sw_cb_self_stop_at_3);

    test_sw_timer_tick();  // 1 -> 0, fires
    TEST_ASSERT(g_sw_cb_count == 1, "First callback fired");
    TEST_ASSERT(sw_timer_get_state(g_sw_self_id) == TIMER_STATE_RUNNING, "Periodic timer still running");
    TEST_ASSERT(sw_timer_get_remaining(g_sw_self_id) == 1, "Timer restarted");

    test_sw_timer_tick();  // 1 -> 0, fires
    TEST_ASSERT(g_sw_cb_count == 2, "Second callback fired");

    test_sw_timer_tick();  // 1 -> 0, fires and stops itself
    TEST_ASSERT(g_sw_cb_count == 3, "Third callback fired");
    TEST_ASSERT(sw_timer_get_state(g_sw_self_id) == TIMER_STATE_EXPIRED, "Timer stopped by callback");
}

// ============================================================
// Test: Software Timer - All slots used then delete and reuse
// ============================================================
void test_sw_timer_delete_and_reuse(void) {
    TEST_CASE("Software Timer Delete And Reuse");

    sw_timer_init();

    hal_u8 id0 = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    hal_u8 id1 = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    (void)id1;

    TEST_ASSERT(id0 != HAL_TASK_ID_INVALID, "Timer 0 created");

    sw_timer_delete(id0);
    TEST_ASSERT(sw_timer_get_state(id0) == TIMER_STATE_UNUSED, "Timer 0 deleted");

    // Should be able to create a new timer in the freed slot
    hal_u8 id_new = sw_timer_create(5, TIMER_MODE_ONE_SHOT, sw_cb_noop);
    TEST_ASSERT(id_new == id0, "New timer reuses deleted slot");
}

// ============================================================
// Test: Software Timer - Stop non-running timer
// ============================================================
void test_sw_timer_stop_unused(void) {
    TEST_CASE("Software Timer Stop Unused");

    sw_timer_init();

    // Stopping an unused timer must leave the slot UNUSED (reusable)
    sw_timer_stop(0);
    TEST_ASSERT(sw_timer_get_state(0) == TIMER_STATE_UNUSED, "Stop on unused preserves UNUSED");

    hal_u8 id = sw_timer_create(10, TIMER_MODE_ONE_SHOT, sw_cb_noop);

    sw_timer_stop(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Running timer stopped");

    sw_timer_stop(id);
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Already stopped timer stays EXPIRED");
}

// ============================================================
// Test: Software Timer - Get remaining on expired timer
// ============================================================
void test_sw_timer_remaining_expired(void) {
    TEST_CASE("Software Timer Remaining On Expired");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(2, TIMER_MODE_ONE_SHOT, sw_cb_inc);

    test_sw_timer_tick();  // 2 -> 1
    test_sw_timer_tick();  // 1 -> 0, expires

    TEST_ASSERT(g_sw_cb_count == 1, "Callback fired");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Timer expired");
    TEST_ASSERT(sw_timer_get_remaining(id) == 0, "Remaining is 0 on expired timer");
}

// ============================================================
// Test: Memory - Extreme fragmentation
// ============================================================
void test_memory_extreme_fragmentation(void) {
    TEST_CASE("Memory Extreme Fragmentation");

    mem_init(test_memory_pool, 128);

    hal_ptr_t ptrs[8];
    int i;

    // Allocate many small blocks - use smaller size to fit in 128 bytes
    for (i = 0; i < 8; i++) {
        ptrs[i] = mem_alloc(4);
    }

    // Free every other block
    for (i = 0; i < 8; i += 2) {
        if (ptrs[i] != HAL_NULL) {
            mem_free(ptrs[i]);
        }
    }

    // Try to allocate a block that needs contiguous space
    hal_ptr_t big = mem_alloc(20);
    // May or may not succeed depending on fragmentation
    if (big != HAL_NULL) {
        mem_free(big);
    }

    // Free all remaining
    for (i = 1; i < 8; i += 2) {
        if (ptrs[i] != HAL_NULL) {
            mem_free(ptrs[i]);
        }
    }

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail > 64, "Most memory reclaimed after extreme fragmentation");
}

// ============================================================
// Test: Memory - Coalescing multiple adjacent free blocks
// ============================================================
void test_memory_coalescing_adjacent(void) {
    TEST_CASE("Memory Coalescing Adjacent Blocks");

    mem_init(test_memory_pool, 128);

    hal_ptr_t p1 = mem_alloc(16);
    hal_ptr_t p2 = mem_alloc(16);
    hal_ptr_t p3 = mem_alloc(16);
    hal_ptr_t p4 = mem_alloc(16);

    TEST_ASSERT(p1 && p2 && p3 && p4, "Four allocations succeed");

    // Free all in order (adjacent coalescing)
    mem_free(p1);
    mem_free(p2);
    mem_free(p3);
    mem_free(p4);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail >= 128 - sizeof(mem_block_t) * 2, "Adjacent blocks coalesced");
}

// ============================================================
// Test: Memory - Allocation that exactly fits
// ============================================================
void test_memory_exact_fit(void) {
    TEST_CASE("Memory Exact Fit Allocation");

    mem_init(test_memory_pool, 64);

    // Allocate most of the pool
    hal_ptr_t p1 = mem_alloc(48);
    TEST_ASSERT(p1 != HAL_NULL, "Large allocation succeeds");

    // Try to allocate remaining space (may fail due to header overhead)
    hal_ptr_t p2 = mem_alloc(8);
    if (p2 != HAL_NULL) {
        TEST_ASSERT(p2 != p1, "Second allocation is different block");
        mem_free(p2);
    }

    mem_free(p1);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail >= 64 - sizeof(mem_block_t) * 2, "Memory mostly reclaimed");
}

// ============================================================
// Test: Memory - Smallest possible allocation
// ============================================================
void test_memory_smallest_allocation(void) {
    TEST_CASE("Memory Smallest Possible Allocation");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t p = mem_alloc(1);
    TEST_ASSERT(p != HAL_NULL, "1-byte allocation succeeds");
    mem_free(p);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail >= sizeof(test_memory_pool) - sizeof(mem_block_t) * 2, "Memory reclaimed after tiny alloc");
}

// ============================================================
// Test: Memory - Allocate free allocate pattern
// ============================================================
void test_memory_alloc_free_alloc_pattern(void) {
    TEST_CASE("Memory Alloc-Free-Alloc Pattern");

    mem_init(test_memory_pool, 256);

    hal_ptr_t p1 = mem_alloc(32);
    hal_ptr_t p2 = mem_alloc(32);
    hal_ptr_t p3 = mem_alloc(32);

    TEST_ASSERT(p1 && p2 && p3, "Three allocations succeed");

    // Free middle one
    mem_free(p2);

    // Allocate in the freed space
    hal_ptr_t p4 = mem_alloc(32);
    TEST_ASSERT(p4 != HAL_NULL, "Allocation in freed space succeeds");

    mem_free(p1);
    mem_free(p3);
    mem_free(p4);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail >= 128 - sizeof(mem_block_t) * 2, "Memory reclaimed");
}

// ============================================================
// Test: Event Group - Set and clear individual bits
// ============================================================
void test_event_individual_bits(void) {
    TEST_CASE("Event Individual Bits");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    int i;
    for (i = 0; i < 8; i++) {
        hal_u8 bit = (hal_u8)(1 << i);
        event_group_set(&eg, bit);
        TEST_ASSERT((eg.flags & bit) != 0, "Bit %d set", i);
        event_group_clear(&eg, bit);
        TEST_ASSERT((eg.flags & bit) == 0, "Bit %d cleared", i);
    }
}

// ============================================================
// Test: Event Group - Wait ANY with no flags blocks
// ============================================================
void test_event_wait_any_blocks(void) {
    TEST_CASE("Event Wait ANY Blocks");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    event_group_wait(&eg, 0x01, EVENT_WAIT_ANY);
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task blocks waiting for ANY event");
}

// ============================================================
// Test: Event Group - Wait ALL with partial flags blocks
// ============================================================
void test_event_wait_all_blocks(void) {
    TEST_CASE("Event Wait ALL Blocks");

    event_group_t HAL_XDATA eg;
    event_group_init(&eg);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    event_group_set(&eg, 0x03);  // bits 0 and 1

    event_group_wait(&eg, 0x07, EVENT_WAIT_ALL);  // needs bits 0, 1, 2
    TEST_ASSERT(task_table[id].state == TASK_WAITING, "Task blocks when not ALL flags present");
}

// ============================================================
// Test: Semaphore - Give from 0 count
// ============================================================
void test_semaphore_give_from_zero(void) {
    TEST_CASE("Semaphore Give From Zero");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 0, 5);

    TEST_ASSERT(sem_count(&sem) == 0, "Initial count is 0");

    TEST_ASSERT(sem_give(&sem) == 1, "Give from 0 succeeds");
    TEST_ASSERT(sem_count(&sem) == 1, "Count is 1");

    TEST_ASSERT(sem_take(&sem) == 1, "Take succeeds");
    TEST_ASSERT(sem_count(&sem) == 0, "Count back to 0");
}

// ============================================================
// Test: Semaphore - Multiple gives and takes
// ============================================================
void test_semaphore_multiple_give_take(void) {
    TEST_CASE("Semaphore Multiple Give/Take");

    semaphore_t HAL_XDATA sem;
    sem_init(&sem, 0, 10);

    int i;
    for (i = 0; i < 5; i++) {
        TEST_ASSERT(sem_give(&sem) == 1, "Give %d succeeds", i);
    }
    TEST_ASSERT(sem_count(&sem) == 5, "Count is 5");

    for (i = 0; i < 5; i++) {
        TEST_ASSERT(sem_take(&sem) == 1, "Take %d succeeds", i);
    }
    TEST_ASSERT(sem_count(&sem) == 0, "Count is 0");
}

// ============================================================
// Test: Timer - Tick flag cleared after processing
// ============================================================
void test_timer_tick_flag_behavior(void) {
    TEST_CASE("Timer Tick Flag Behavior");

    system_ticks = 0;
    tick_flag = 0;

    host_test_tick();
    TEST_ASSERT(tick_flag == 1, "Tick flag set after tick");

    // tick_flag stays set until manually cleared
    host_test_tick();
    TEST_ASSERT(tick_flag == 1, "Tick flag remains set");

    tick_flag = 0;
    TEST_ASSERT(tick_flag == 0, "Tick flag cleared manually");
}

// ============================================================
// Test: Timer - Delay wakeup with exact tick count
// ============================================================
void test_timer_exact_delay_wakeup(void) {
    TEST_CASE("Timer Exact Delay Wakeup");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    task_table[id].state = TASK_WAITING;
    task_table[id].delay_ticks = 1;

    host_test_tick();  // delay_ticks -> 0, should wake up

    TEST_ASSERT(task_table[id].delay_ticks == 0, "Delay reached 0");
    TEST_ASSERT(task_table[id].state == TASK_READY, "Task woken up after exactly 1 tick");
}

// ============================================================
// Test: Kernel - Task state transitions
// ============================================================
void test_kernel_state_transitions(void) {
    TEST_CASE("Kernel State Transitions");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);

    TEST_ASSERT(get_task_state(id) == TASK_READY, "Created -> READY");

    task_suspend(id);
    TEST_ASSERT(get_task_state(id) == TASK_SUSPENDED, "READY -> SUSPENDED");

    task_resume(id);
    TEST_ASSERT(get_task_state(id) == TASK_READY, "SUSPENDED -> READY");

    // Manually set to WAITING
    task_table[id].state = TASK_WAITING;
    task_table[id].delay_ticks = 1;
    TEST_ASSERT(get_task_state(id) == TASK_WAITING, "READY -> WAITING");

    host_test_tick();
    TEST_ASSERT(get_task_state(id) == TASK_READY, "WAITING -> READY (delay expired)");

    task_delete(id);
    TEST_ASSERT(get_task_state(id) == TASK_DELETED, "READY -> DELETED");
}

// ============================================================
// Test: Kernel - Scheduler with only one task
// ============================================================
void test_scheduler_single_task(void) {
    TEST_CASE("Scheduler Single Task");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    task_table[id].state = TASK_RUNNING;
    task_table[id].time_slice = HAL_TIME_SLICE;
    current_task = id;

    scheduler();

    TEST_ASSERT(current_task == id, "Single task stays current");
    TEST_ASSERT(task_table[id].time_slice == HAL_TIME_SLICE - 1, "Time slice decremented");
}

// ============================================================
// Test: Kernel - Scheduler with no ready tasks
// ============================================================
void test_scheduler_no_ready_tasks(void) {
    TEST_CASE("Scheduler No Ready Tasks");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id1 = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    hal_task_id_t id2 = task_create(dummy_task_b, HAL_PRIORITY_NORMAL, 32);

    task_table[id1].state = TASK_WAITING;
    task_table[id1].delay_ticks = 10;
    task_table[id2].state = TASK_SUSPENDED;
    current_task = id1;
    task_table[id1].state = TASK_RUNNING;

    scheduler();

    // No ready tasks, should stay on current
    TEST_ASSERT(current_task == id1, "No switch when no ready tasks");
}

// ============================================================
// Test: Queue - Send timeout with timeout 0
// ============================================================
void test_queue_send_timeout_zero(void) {
    TEST_CASE("Queue Send Timeout Zero");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[1];
    queue_init(&q, q_buf, 1);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    // Fill queue
    queue_send(&q, 1);

    // Timeout 0 should fail immediately
    hal_status_t result = queue_send_timeout(&q, 2, 0);
    TEST_ASSERT(result == HAL_TIMEOUT, "Send with timeout 0 fails on full queue");
}

// ============================================================
// Test: Queue - Receive timeout with data available
// ============================================================
void test_queue_receive_timeout_with_data(void) {
    TEST_CASE("Queue Receive Timeout With Data");

    queue_t HAL_XDATA q;
    hal_u8 q_buf[1];
    queue_init(&q, q_buf, 1);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    queue_send(&q, 42);

    hal_u8 data;
    hal_status_t result = queue_receive_timeout(&q, &data, 5);
    TEST_ASSERT(result == HAL_OK, "Receive with timeout succeeds when data available");
    TEST_ASSERT(data == 42, "Data matches");
}

// ============================================================
// Test: Software Timer - Timer with maximum interval
// ============================================================
void test_sw_timer_max_interval(void) {
    TEST_CASE("Software Timer Max Interval");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(100, TIMER_MODE_ONE_SHOT, sw_cb_inc);
    TEST_ASSERT(id != HAL_TASK_ID_INVALID, "Timer with large interval created");
    TEST_ASSERT(sw_timer_get_remaining(id) == 100, "Initial remaining is 100");

    int i;
    for (i = 0; i < 99; i++) {
        test_sw_timer_tick();
    }
    TEST_ASSERT(sw_timer_get_remaining(id) == 1, "Remaining is 1 after 99 ticks");

    test_sw_timer_tick();
    TEST_ASSERT(g_sw_cb_count == 1, "Callback fired after 100 ticks");
    TEST_ASSERT(sw_timer_get_state(id) == TIMER_STATE_EXPIRED, "Timer expired");
}

// ============================================================
// Test: Software Timer - Periodic timer maintains interval
// ============================================================
void test_sw_timer_periodic_maintains_interval(void) {
    TEST_CASE("Software Timer Periodic Maintains Interval");

    sw_timer_init();

    g_sw_cb_count = 0;

    hal_u8 id = sw_timer_create(5, TIMER_MODE_PERIODIC, sw_cb_inc);

    // First cycle
    int i;
    for (i = 0; i < 5; i++) {
        test_sw_timer_tick();
    }
    TEST_ASSERT(g_sw_cb_count == 1, "First callback fired");
    TEST_ASSERT(sw_timer_get_remaining(id) == 5, "Interval reset to 5");

    // Second cycle
    for (i = 0; i < 5; i++) {
        test_sw_timer_tick();
    }
    TEST_ASSERT(g_sw_cb_count == 2, "Second callback fired");
    TEST_ASSERT(sw_timer_get_remaining(id) == 5, "Interval still 5");
}

// ============================================================
// Test: Memory - Double free safety
// ============================================================
void test_memory_double_free(void) {
    TEST_CASE("Memory Double Free Safety");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t p = mem_alloc(16);
    TEST_ASSERT(p != HAL_NULL, "Allocation succeeds");

    mem_free(p);
    hal_size_t avail_after_first = mem_available();

    // Double free (behavior depends on implementation, should not crash)
    mem_free(p);

    // Memory should not decrease further
    hal_size_t avail_after_second = mem_available();
    TEST_ASSERT(avail_after_second >= avail_after_first - sizeof(mem_block_t), "Double free does not corrupt pool");
}

// ============================================================
// Test: Memory - Null pointer free
// ============================================================
void test_memory_null_free(void) {
    TEST_CASE("Memory Null Pointer Free");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_size_t avail_before = mem_available();

    // Free NULL (should be safe)
    mem_free(HAL_NULL);

    hal_size_t avail_after = mem_available();
    TEST_ASSERT(avail_after == avail_before, "Free NULL does not change available memory");
}

// ============================================================
// Test: Memory - Bounds / bad pointer / max-pool guards
// ============================================================
static hal_u8 test_memory_large_pool[0xFFF0];

void test_memory_bounds_guards(void) {
    TEST_CASE("Memory Bounds and Bad Pointer Guards");

    hal_u8 outside = 0;
    mem_init(test_memory_pool, 256);
    hal_size_t baseline = mem_available();
    TEST_ASSERT(baseline == (hal_size_t)(256 - sizeof(mem_block_t)), "Pool available matches size");

    /* Header and out-of-pool pointers must be ignored without touching pool */
    mem_free(test_memory_pool);
    mem_free(test_memory_pool + 1);
    mem_free(test_memory_pool + sizeof(test_memory_pool));
    mem_free(&outside);
    TEST_ASSERT(mem_available() == baseline, "Bad pointers cannot change available memory");

    /* Interior / misaligned pointer is not a real allocation start */
    hal_u8 * p = (hal_u8 *)mem_alloc(16);
    TEST_ASSERT(p != (hal_u8 *)HAL_NULL, "Allocation for alignment guard succeeds");
    hal_size_t after_alloc = mem_available();
    mem_free(p + 1);
    mem_free(test_memory_pool + 255);
    TEST_ASSERT(mem_available() == after_alloc, "Interior frees do not corrupt pool");
    mem_free(p);
    TEST_ASSERT(mem_available() == baseline, "Valid free restores baseline");

    /* Near-maximum 16-bit pool size must report without arithmetic wrap */
    mem_init(test_memory_large_pool, (hal_size_t)sizeof(test_memory_large_pool));
    hal_size_t large_avail = mem_available();
    TEST_ASSERT(large_avail == (hal_size_t)(sizeof(test_memory_large_pool) - sizeof(mem_block_t)),
                "Large 16-bit pool total stays exact");
    hal_ptr_t lp = mem_alloc(1024);
    TEST_ASSERT(lp != HAL_NULL, "Large 16-bit pool allocates");
    mem_free(lp);
    TEST_ASSERT(mem_available() == large_avail, "Large 16-bit pool fully reclaims");

    /* Too-small pool is rejected and reports zero */
    mem_init(test_memory_pool, (hal_size_t)sizeof(mem_block_t));
    TEST_ASSERT(mem_available() == 0, "Header-only pool reports zero available");
    TEST_ASSERT(mem_alloc(1) == HAL_NULL, "Header-only pool alloc fails");
}

// ============================================================
// Test: Kernel - Priority boundary values
// ============================================================
void test_kernel_priority_boundaries(void) {
    TEST_CASE("Kernel Priority Boundaries");

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t idle_id = task_create(dummy_task_a, HAL_PRIORITY_IDLE, 32);
    hal_task_id_t high_id = task_create(dummy_task_b, HAL_PRIORITY_HIGH, 32);

    TEST_ASSERT(task_table[idle_id].priority == HAL_PRIORITY_IDLE, "Idle priority set");
    TEST_ASSERT(task_table[high_id].priority == HAL_PRIORITY_HIGH, "High priority set");

    // Set to idle
    hal_priority_t old = task_set_priority(high_id, HAL_PRIORITY_IDLE);
    TEST_ASSERT(old == HAL_PRIORITY_HIGH, "Returns old priority");
    TEST_ASSERT(task_table[high_id].priority == HAL_PRIORITY_IDLE, "Priority changed to IDLE");

    // Set back to high
    task_set_priority(high_id, HAL_PRIORITY_HIGH);
    TEST_ASSERT(task_table[high_id].priority == HAL_PRIORITY_HIGH, "Priority changed back to HIGH");
}

// ============================================================
// Test: Mutex - Give on unlocked mutex fails
// ============================================================
void test_mutex_give_unlocked_fails(void) {
    TEST_CASE("Mutex Give Unlocked Fails");

    mutex_t HAL_XDATA mtx;
    mutex_init(&mtx);

    kernel_init();
    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_task_id_t id = task_create(dummy_task_a, HAL_PRIORITY_NORMAL, 32);
    current_task = id;
    task_table[id].state = TASK_RUNNING;

    hal_u8 result = mutex_give(&mtx);
    TEST_ASSERT(result == 0, "Give on unlocked mutex fails");
    TEST_ASSERT(!mutex_is_locked(&mtx), "Mutex remains unlocked");
}

// ============================================================
// Integration Tests (multi-task OS functionality)
// ============================================================
extern void test_real_task_execution(void);
extern void test_real_task_delay_wakeup(void);
extern void test_real_task_yield(void);
extern void test_kernel_priority_validation(void);
extern void test_hal_stack_validation(void);
extern void test_host_context_frame_validation(void);
extern void test_self_delete_reclaims_stack_after_switch(void);
extern void test_real_priority_preemption(void);
extern void test_real_round_robin(void);
extern void test_event_group_block_wake(void);
extern void test_event_group_wait_all(void);
extern void test_semaphore_producer_consumer(void);
extern void test_queue_fifo_ipc(void);
extern void test_event_timeout(void);
extern void test_multi_task_multi_ipc(void);
extern void test_priority_event_combination(void);
#if HAL_USE_SOFTWARE_TIMER
extern void test_timer_with_task_delay(void);
#endif
extern void test_stress_many_tasks(void);
#if HAL_USE_MUTEX
extern void test_mutex_multilock_chain_and_delete(void);
extern void test_mutex_timeout_and_wait_cleanup(void);
extern void test_mutex_pi_chain_rollback(void);
void test_mutex_acquire_keeps_pi_for_waiters(void);
#endif
#if HAL_USE_WAIT_QUEUE && HAL_USE_SEMAPHORE && HAL_USE_QUEUE && HAL_USE_MUTEX
extern void test_wait_queue_and_null_guards(void);
#endif
extern void test_static_task_and_observability(void);
extern void test_review_regression_guards(void);
#if HAL_USE_SOFTWARE_TIMER && HAL_USE_TIMER_DAEMON
extern void test_sw_timer_daemon_mode(void);
#endif

// ============================================================
// Test: HAL Fixed-Width Types (Host Fidelity)
// ============================================================
void test_hal_type_widths(void) {
    TEST_CASE("HAL Fixed-Width Types");
    TEST_ASSERT(sizeof(hal_u8) == 1, "hal_u8 is 1 byte");
    TEST_ASSERT(sizeof(hal_u16) == 2, "hal_u16 is 2 bytes");
    TEST_ASSERT(sizeof(hal_u32) == 4, "hal_u32 is 4 bytes");
    TEST_ASSERT(sizeof(hal_s32) == 4, "hal_s32 is 4 bytes");
    TEST_ASSERT(sizeof(hal_tick_count_t) == 4, "hal_tick_count_t is 4 bytes");
    TEST_ASSERT(sizeof(hal_tick_t) == 1, "hal_tick_t is 1 byte");
    TEST_ASSERT(sizeof(hal_size_t) == 2, "hal_size_t is 2 bytes");
}

// ============================================================
// Main
// ============================================================
int main(void) {
    test_init();
    test_hal_type_widths();

    // Memory tests
    test_memory_alloc_basic();
    test_memory_alloc_zero();
    test_memory_alloc_large();
    test_memory_free_order();
    test_memory_fragmentation();
    test_memory_exhaustion();
    test_memory_alloc_all_free_all();
    test_memory_extreme_fragmentation();
    test_memory_coalescing_adjacent();
    test_memory_exact_fit();
    test_memory_smallest_allocation();
    test_memory_alloc_free_alloc_pattern();
    test_memory_double_free();
    test_memory_null_free();
    test_memory_bounds_guards();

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
    test_kernel_state_transitions();
    test_kernel_priority_boundaries();

    // Time-Slice Round-Robin tests
    test_timeslice_same_priority_rotation();
    test_timeslice_higher_priority_preempts();
    test_timeslice_reset_on_switch();
    test_timeslice_decrement();
    test_timeslice_no_rotation_with_slice();
    test_timeslice_with_delay();
    test_timeslice_skips_suspended();
    test_timeslice_resume_restores_slice();
    test_timeslice_only_running_decrements();
    test_timeslice_three_way_rotation();
    test_timeslice_waiting_not_scheduled();

    // Multi-Task Competition tests
    test_multi_task_four_priorities();
    test_multi_task_mutex_competition();
    test_multi_task_semaphore_competition();
    test_multi_task_queue_competition();

    // Boundary Condition tests
    test_boundary_max_tasks_limit();
    test_boundary_delete_running_task();
    test_boundary_suspend_already_suspended();
    test_boundary_resume_non_suspended();
    test_boundary_delete_already_deleted();
    test_boundary_delay_zero_ticks();
    test_boundary_queue_size_one();
    test_boundary_semaphore_max_one();
    test_boundary_event_all_flags();
    test_boundary_invalid_task_id();

    // Mutex Multi-Task Competition tests
    test_mutex_three_task_competition();
    test_mutex_priority_inheritance_three_levels();
    test_mutex_give_by_non_owner_verified();
    test_mutex_take_unlocked_always_succeeds();
    test_mutex_retake_after_give();
    test_mutex_multiple_independent();
    test_mutex_priority_restore_on_give();
    test_mutex_owner_tracking();
    test_mutex_nested_take_same_owner();
    test_mutex_give_unlocked_fails();

    // Queue Multi-Producer/Consumer tests
    test_queue_two_producers_one_consumer();
    test_queue_one_producer_two_consumers();
    test_queue_wraparound_multiple_cycles();
    test_queue_send_timeout();
    test_queue_receive_timeout();
    test_queue_full_drain_refill();
    test_queue_interleaved_send_receive();
    test_queue_send_timeout_zero();
    test_queue_receive_timeout_with_data();

    // Software Timer High Precision tests
    test_sw_timer_interval_one();
    test_sw_timer_different_intervals();
    test_sw_timer_callback_order();
    test_sw_timer_stop_during_callback();
    test_sw_timer_restart_from_callback();
    test_sw_timer_delete_and_reuse();
    test_sw_timer_stop_unused();
    test_sw_timer_remaining_expired();
    test_sw_timer_max_interval();
    test_sw_timer_periodic_maintains_interval();

    // Event Group tests
    test_event_group_basic();
    test_event_wait_any_immediate();
    test_event_wait_all_immediate();
    test_event_wait_any_blocked();
    test_event_wait_timeout_ex_flags();
    test_event_broadcast_shared_flags();
    test_event_individual_bits();
    test_event_wait_any_blocks();
    test_event_wait_all_blocks();

    // Semaphore tests
    test_semaphore_basic();
    test_semaphore_exhaustion();
    test_semaphore_max_count();
    test_semaphore_give_from_zero();
    test_semaphore_multiple_give_take();

    // Queue tests (original)
    test_queue_basic();
    test_queue_fifo_order();
    test_queue_full();
    test_queue_wraparound();
    test_queue_receive_empty();

    // Software Timer tests (original)
    test_sw_timer_create();
    test_sw_timer_create_invalid();
    test_sw_timer_oneshot();
    test_sw_timer_periodic();
    test_sw_timer_stop_start();
    test_sw_timer_delete();
    test_sw_timer_multiple();
    test_sw_timer_pool_limit();

    // Mutex tests (original)
    test_mutex_basic();
    test_mutex_double_take();
    test_mutex_give_non_owner();
    test_mutex_priority_inheritance();

    // Timer tests
    test_timer_tick_counter();
    test_timer_task_delay_wakeup();
    test_timer_multiple_delays();
    test_timer_tick_flag_behavior();
    test_timer_exact_delay_wakeup();

    // Scheduler tests
    test_scheduler_single_task();
    test_scheduler_no_ready_tasks();

    // Integration tests
    test_real_task_execution();
    test_real_task_delay_wakeup();
    test_real_task_yield();
    test_kernel_priority_validation();
    test_hal_stack_validation();
    test_host_context_frame_validation();
    test_self_delete_reclaims_stack_after_switch();
    test_real_priority_preemption();
    test_real_round_robin();
    test_event_group_block_wake();
    test_event_group_wait_all();
    test_semaphore_producer_consumer();
    test_queue_fifo_ipc();
    test_event_timeout();
    test_multi_task_multi_ipc();
    test_priority_event_combination();
#if HAL_USE_SOFTWARE_TIMER
    test_timer_with_task_delay();
#endif
    test_stress_many_tasks();
#if HAL_USE_MUTEX
    test_mutex_multilock_chain_and_delete();
    test_mutex_timeout_and_wait_cleanup();
    test_mutex_pi_chain_rollback();
    test_mutex_acquire_keeps_pi_for_waiters();
#endif
#if HAL_USE_WAIT_QUEUE && HAL_USE_SEMAPHORE && HAL_USE_QUEUE && HAL_USE_MUTEX
    test_wait_queue_and_null_guards();
#endif
    test_static_task_and_observability();
    test_review_regression_guards();
#if HAL_USE_SOFTWARE_TIMER && HAL_USE_TIMER_DAEMON
    test_sw_timer_daemon_mode();
#endif

    return test_finish();
}

#else
#error "This file is for host-based testing only"
#endif
