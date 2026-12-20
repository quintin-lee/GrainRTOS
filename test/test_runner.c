#include "test_runner.h"

test_stats_t test_stats = {0, 0, 0};

void test_init(void) {
    printf("=================================\n");
    printf("  GrainRTOS Host-based Test Suite\n");
    printf("=================================\n");
}

void test_report(void) {
    printf("\n=================================\n");
    printf("  Test Results\n");
    printf("=================================\n");
    printf("  Total:  %d\n", test_stats.total);
    printf("  Passed: %d\n", test_stats.passed);
    printf("  Failed: %d\n", test_stats.failed);
    printf("=================================\n");
}

int test_finish(void) {
    test_report();
    return test_stats.failed > 0 ? 1 : 0;
}
