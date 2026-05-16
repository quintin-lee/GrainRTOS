// ============================================================
// MiniRTOS Host-based Unit Tests (Simplified)
// ============================================================
// Tests memory allocator and standalone modules.
// Compile: gcc -o test_rtos test/test_rtos.c test/test_runner.c src/rtos/memory.c -Iinclude -Iinclude/rtos -Iinclude/hal -DHOST_TEST

#include "test_runner.h"
#include "rtos/memory.h"

#ifdef HOST_TEST

static hal_u8 test_memory_pool[256];

// ============================================================
// Test: Memory Allocator
// ============================================================
void test_memory_alloc(void) {
    TEST_CASE("Memory Allocation");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t ptr1 = mem_alloc(32);
    TEST_ASSERT(ptr1 != HAL_NULL, "Alloc 32 bytes");

    hal_ptr_t ptr2 = mem_alloc(64);
    TEST_ASSERT(ptr2 != HAL_NULL, "Alloc 64 bytes");

    TEST_ASSERT(ptr1 != ptr2, "Different allocations");

    mem_free(ptr2);
    mem_free(ptr1);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail == sizeof(test_memory_pool) - sizeof(mem_block_t), "All memory freed");
}

void test_memory_free_arbitrary_order(void) {
    TEST_CASE("Arbitrary Order Free");

    mem_init(test_memory_pool, sizeof(test_memory_pool));

    hal_ptr_t ptr1 = mem_alloc(16);
    hal_ptr_t ptr2 = mem_alloc(16);
    hal_ptr_t ptr3 = mem_alloc(16);

    TEST_ASSERT(ptr1 && ptr2 && ptr3, "Three allocations");

    mem_free(ptr1);
    mem_free(ptr3);
    mem_free(ptr2);

    hal_size_t avail = mem_available();
    TEST_ASSERT(avail > 0, "Memory reclaimed after arbitrary free");
}

void test_memory_exhaustion(void) {
    TEST_CASE("Memory Exhaustion");

    mem_init(test_memory_pool, 32);

    hal_ptr_t ptr1 = mem_alloc(16);
    TEST_ASSERT(ptr1 != HAL_NULL, "First alloc fits");

    hal_ptr_t ptr2 = mem_alloc(16);
    mem_free(ptr1);
    if (ptr2) mem_free(ptr2);
}

void test_memory_fragmentation(void) {
    TEST_CASE("Memory Fragmentation Handling");

    mem_init(test_memory_pool, 256);

    hal_ptr_t p1 = mem_alloc(20);
    hal_ptr_t p2 = mem_alloc(20);
    hal_ptr_t p3 = mem_alloc(20);
    hal_ptr_t p4 = mem_alloc(20);

    TEST_ASSERT(p1 && p2 && p3 && p4, "Four allocations");

    // Free alternating blocks (creates fragmentation)
    mem_free(p1);
    mem_free(p3);

    // Allocate smaller block (should fit in freed space)
    hal_ptr_t p5 = mem_alloc(10);
    TEST_ASSERT(p5 != HAL_NULL, "Alloc fits in fragmented space");

    mem_free(p2);
    mem_free(p4);
    mem_free(p5);
}

// ============================================================
// Main
// ============================================================
int main(void) {
    test_init();

    test_memory_alloc();
    test_memory_free_arbitrary_order();
    test_memory_exhaustion();
    test_memory_fragmentation();

    return test_finish();
}

#else
#error "This file is for host-based testing only"
#endif
