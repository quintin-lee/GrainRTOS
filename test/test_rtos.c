#include <8052.h>
#include "hal/hal.h"
#include "test_config.h"

// Test resources - store result at known xdata address
hal_u8 HAL_XDATA memory_pool[32];
hal_u8 HAL_XDATA test_result_addr;  // At known address
test_result_t g_test_result = {0, 0, 0, 0};

void test_log_fail(const char * file, hal_u16 line, const char * msg) {
    GPIO_PORT_SET(P0, 0x55);
    (void)file; (void)line; (void)msg;
}

void test_log_skip(const char * file, hal_u16 line, const char * msg) {
    GPIO_PORT_SET(P0, 0xCC);
    (void)file; (void)line; (void)msg;
}

void test_print_summary(void) {
    hal_u8 p = ((g_test_result.passed > 15 ? 15 : g_test_result.passed) << 4) |
               (g_test_result.failed > 15 ? 15 : g_test_result.failed);
    GPIO_PORT_SET(P0, p);
    // Also store in xdata for verification
    test_result_addr = p;
}

void run_tests(void) {
    volatile hal_u8 a, b, c;

    GPIO_PORT_SET(P0, 0x00);
    GPIO_PORT_SET(P1, 0x00);

    // Test GPIO
    GPIO_PORT_SET(P1, 0x00);
    TEST_ASSERT(GPIO_PORT_GET(P1) == 0x00, "Port 0");

    GPIO_PORT_SET(P1, 0xFF);
    TEST_ASSERT(GPIO_PORT_GET(P1) == 0xFF, "Port FF");

    GPIO_PIN_SET(P1, 0, GPIO_LOW);
    TEST_ASSERT(GPIO_PIN_GET(P1, 0) == 0, "Pin low");

    GPIO_PIN_SET(P1, 0, GPIO_HIGH);
    TEST_ASSERT(GPIO_PIN_GET(P1, 0) == 1, "Pin high");

    GPIO_PIN_TOGGLE(P1, 0);
    TEST_ASSERT(GPIO_PIN_GET(P1, 0) == 0, "Toggle low");

    GPIO_PIN_TOGGLE(P1, 0);
    TEST_ASSERT(GPIO_PIN_GET(P1, 0) == 1, "Toggle high");

    // Test types
    a = 0xFF;
    TEST_ASSERT(a == 0xFF, "u8 ok");

    b = HAL_BIT(3);
    TEST_ASSERT(b == 0x08, "BIT macro");

    c = HAL_MIN(5, 10);
    TEST_ASSERT(c == 5, "MIN macro");

    c = HAL_MAX(5, 10);
    TEST_ASSERT(c == 10, "MAX macro");

    // Test HAL constants
    TEST_ASSERT(HAL_TRUE == 1, "HAL_TRUE");
    TEST_ASSERT(HAL_FALSE == 0, "HAL_FALSE");
    TEST_ASSERT(HAL_OK == 0, "HAL_OK");
    TEST_ASSERT(HAL_NULL == 0, "HAL_NULL");

    test_print_summary();
}

void main() {
    run_tests();
    while (1);
}
