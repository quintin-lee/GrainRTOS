#ifndef TEST_RUNNER_H
#define TEST_RUNNER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ============================================================
// Host-based Unit Test Framework
// ============================================================
// Runs on x86/Linux for testing RTOS logic without Flash constraints.

// Test result tracking
typedef struct {
    int total;
    int passed;
    int failed;
} test_stats_t;

extern test_stats_t test_stats;

// Test macros with printf-style format support
#define TEST_ASSERT(cond, msg, ...) do { \
    test_stats.total++; \
    if (cond) { \
        test_stats.passed++; \
        printf("  PASS: " msg "\n", ##__VA_ARGS__); \
    } else { \
        test_stats.failed++; \
        printf("  FAIL: " msg "\n", ##__VA_ARGS__); \
    } \
} while(0)

#define TEST_SUITE(name) printf("\n=== Test Suite: %s ===\n", name)

#define TEST_CASE(name) printf("\n--- Test: %s ---\n", name)

// Initialize test runner
void test_init(void);

// Print final results
void test_report(void);

// Exit with appropriate code
int test_finish(void);

#endif
