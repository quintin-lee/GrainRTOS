#ifndef TEST_CONFIG_H
#define TEST_CONFIG_H

// Enable/disable test modules
#define TEST_GPIO           1

// Test result tracking
typedef struct {
    volatile hal_u8 total;
    volatile hal_u8 passed;
    volatile hal_u8 failed;
    volatile hal_u8 skipped;
} test_result_t;

extern test_result_t g_test_result;

// Test macros with volatile to prevent optimization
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

// Test logging functions
void test_log_fail(const char * file, hal_u16 line, const char * msg);
void test_log_skip(const char * file, hal_u16 line, const char * msg);
void test_print_summary(void);

#endif
