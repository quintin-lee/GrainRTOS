#include <8052.h>
#include "hal/hal.h"
#include "test_config.h"

// Minimal test resources
hal_u8 HAL_XDATA memory_pool[32];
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
}

// ============================================================
// Test: GPIO Macros
// ============================================================
void test_gpio(void) {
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

    GPIO_PINS_SET(P1, 0x03, 0x03);
    TEST_ASSERT((GPIO_PORT_GET(P1) & 0x03) == 0x03, "Multi-pin");
}

// ============================================================
// Test: HAL Types
// ============================================================
void test_types(void) {
    hal_u8 u8 = 0xFF;
    hal_u16 u16 = 0xFFFF;
    hal_u32 u32 = 0xFFFFFFFF;

    TEST_ASSERT(u8 == 0xFF, "u8 size ok");
    TEST_ASSERT(u16 == 0xFFFF, "u16 size ok");
    TEST_ASSERT(u32 == 0xFFFFFFFF, "u32 size ok");

    TEST_ASSERT(HAL_TRUE == 1, "HAL_TRUE");
    TEST_ASSERT(HAL_FALSE == 0, "HAL_FALSE");
    TEST_ASSERT(HAL_OK == 0, "HAL_OK");
    TEST_ASSERT(HAL_NULL == 0, "HAL_NULL");
}

// ============================================================
// Test: HAL Utilities
// ============================================================
void test_utils(void) {
    TEST_ASSERT(HAL_MIN(5, 10) == 5, "MIN");
    TEST_ASSERT(HAL_MAX(5, 10) == 10, "MAX");
    TEST_ASSERT(HAL_ABS(-5) == 5, "ABS");
    TEST_ASSERT(HAL_BIT(3) == 0x08, "BIT");
    TEST_ASSERT(HAL_CHECK_BIT(0x0A, 1), "CHECK_BIT");
    TEST_ASSERT(!HAL_CHECK_BIT(0x0A, 2), "CHECK_BIT no");
}

// ============================================================
// Main
// ============================================================
void main() {
    GPIO_PORT_SET(P0, 0x00);
    GPIO_PORT_SET(P1, 0x00);

#if TEST_GPIO
    test_gpio();
#endif

#if TEST_KERNEL
    test_types();
    test_utils();
#endif

    test_print_summary();
    while (1);
}
