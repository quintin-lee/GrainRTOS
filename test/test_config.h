#ifndef TEST_CONFIG_H
#define TEST_CONFIG_H

// ============================================================
// Test Configuration
// ============================================================

// Enable/disable test modules (disable some to fit in 8KB flash)
#define TEST_KERNEL         1
#define TEST_QUEUE          1
#define TEST_EVENT          0
#define TEST_SEMAPHORE      0
#define TEST_MEMORY         1
#define TEST_GPIO           1

// Test result codes
#define TEST_PASS   0
#define TEST_FAIL   1
#define TEST_SKIP   2

// Test result tracking
typedef struct {
    hal_u8 total;
    hal_u8 passed;
    hal_u8 failed;
    hal_u8 skipped;
} test_result_t;

extern test_result_t g_test_result;

// Test macros
#define TEST_ASSERT(cond, msg) \
    do { \
        g_test_result.total++; \
        if (cond) { \
            g_test_result.passed++; \
        } else { \
            g_test_result.failed++; \
            test_log_fail(__FILE__, __LINE__, msg); \
        } \
    } while(0)

#define TEST_SKIP_TEST(msg) \
    do { \
        g_test_result.total++; \
        g_test_result.skipped++; \
        test_log_skip(__FILE__, __LINE__, msg); \
    } while(0)

// Test function prototypes
void test_kernel_init(void);
void test_task_create(void);
void test_task_suspend_resume(void);
void test_task_delete(void);
void test_scheduler_priority(void);
void test_task_delay(void);
void test_task_yield(void);
void test_queue_basic(void);
void test_queue_full_empty(void);
void test_event_basic(void);
void test_event_wait_any(void);
void test_event_wait_all(void);
void test_semaphore_basic(void);
void test_semaphore_max(void);
void test_memory_alloc(void);
void test_memory_free(void);
void test_gpio_macros(void);

// Test logging functions
void test_log_pass(const char * file, hal_u16 line, const char * msg);
void test_log_fail(const char * file, hal_u16 line, const char * msg);
void test_log_skip(const char * file, hal_u16 line, const char * msg);
void test_print_summary(void);

#endif
