#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include "hal/hal_config.h"

// Only include hal_types.h for platforms that don't define their own types
#if defined(HOST_TEST) || defined(__SDCC) || defined(SDCC) || defined(__KEIL__) || defined(__C51__) || defined(__IAR__)
    #include "hal/hal_types.h"
#endif

// ============================================================
// GPIO Helper Macros and Functions
// ============================================================
// Provides convenient macros for GPIO operations across different MCUs.

// ============================================================
// Pin State Constants
// ============================================================

#ifndef GPIO_LOW
#define GPIO_LOW        ((hal_u8)0)
#endif

#ifndef GPIO_HIGH
#define GPIO_HIGH       ((hal_u8)1)
#endif

// ============================================================
// Pin Mode Constants
// ============================================================

#ifndef GPIO_MODE_INPUT
#define GPIO_MODE_INPUT     ((hal_u8)0)
#endif

#ifndef GPIO_MODE_OUTPUT
#define GPIO_MODE_OUTPUT    ((hal_u8)1)
#endif

// ============================================================
// Basic GPIO Macros (8051 specific, uses sfr ports)
// Guarded off on STM32 to avoid colliding with STM32Cube's GPIO_PIN_SET enum.
// ============================================================
#if !defined(USE_HAL_DRIVER) && !defined(STM32F103xB) && !defined(STM32F407xx)

// Set a single pin on a port
// Usage: GPIO_PIN_SET(P1, 3, GPIO_HIGH)
#define GPIO_PIN_SET(port, pin, state) \
    do { \
        if (state) { \
            (port) |= (hal_u8)(1U << (pin)); \
        } else { \
            (port) &= (hal_u8)~(hal_u8)(1U << (pin)); \
        } \
    } while(0)

// Read a single pin from a port
// Usage: hal_u8 val = GPIO_PIN_GET(P1, 3);
#define GPIO_PIN_GET(port, pin) \
    ((hal_u8)(((port) >> (pin)) & 1U))

// Toggle a single pin on a port
// Usage: GPIO_PIN_TOGGLE(P1, 3);
#define GPIO_PIN_TOGGLE(port, pin) \
    do { \
        (port) ^= (hal_u8)(1U << (pin)); \
    } while(0)

// Set entire port value
// Usage: GPIO_PORT_SET(P1, 0xFF);
#define GPIO_PORT_SET(port, value) \
    do { \
        (port) = (hal_u8)(value); \
    } while(0)

// Read entire port value
// Usage: hal_u8 val = GPIO_PORT_GET(P1);
#define GPIO_PORT_GET(port) \
    ((hal_u8)(port))

// ============================================================
// Bit Mask Helpers
// ============================================================

// Create a bit mask for a pin
#ifndef GPIO_PIN_MASK
#define GPIO_PIN_MASK(pin)    ((hal_u8)(1U << (pin)))
#endif

// Set multiple pins at once using a mask
// Usage: GPIO_PINS_SET(P1, GPIO_PIN_MASK(0) | GPIO_PIN_MASK(2), 0xFF);
#define GPIO_PINS_SET(port, mask, value) \
    do { \
        (port) = (hal_u8)(((hal_u8)(port) & (hal_u8)~(hal_u8)(mask)) | \
                          ((hal_u8)(value) & (hal_u8)(mask))); \
    } while(0)

// ============================================================
// LED Control Helpers
// ============================================================

// Turn LED on (active high)
#define LED_ON(port, pin)     GPIO_PIN_SET(port, pin, GPIO_HIGH)

// Turn LED off (active high)
#define LED_OFF(port, pin)    GPIO_PIN_SET(port, pin, GPIO_LOW)

// Toggle LED
#define LED_TOGGLE(port, pin) GPIO_PIN_TOGGLE(port, pin)

// Turn LED on (active low)
#define LED_ON_AL(port, pin)  GPIO_PIN_SET(port, pin, GPIO_LOW)

// Turn LED off (active low)
#define LED_OFF_AL(port, pin) GPIO_PIN_SET(port, pin, GPIO_HIGH)

// ============================================================
// Button/Switch Helpers
// ============================================================

// Read button state (active high)
#define BUTTON_PRESSED(port, pin)   (GPIO_PIN_GET(port, pin) == GPIO_HIGH)

// Read button state (active low)
#define BUTTON_PRESSED_AL(port, pin) (GPIO_PIN_GET(port, pin) == GPIO_LOW)

#endif /* !USE_HAL_DRIVER && !STM32F103xB && !STM32F407xx */

// ============================================================
// Inline Functions (for type safety; excluded on Keil C51 and SDCC because
// SDCC emits ~273 B of dead code per translation unit even when unreferenced)
// ============================================================
#if !defined(__C51__) && !defined(__KEIL__) && !defined(__SDCC) && !defined(SDCC)

// Set pin state (inline function alternative to macro)
static inline void gpio_pin_set(volatile hal_u8 * port, hal_u8 pin, hal_u8 state) {
    if (state) {
        *port |= (hal_u8)(1U << pin);
    } else {
        *port &= (hal_u8)~(hal_u8)(1U << pin);
    }
}

// Read pin state
static inline hal_u8 gpio_pin_get(hal_u8 port, hal_u8 pin) {
    return (hal_u8)((port >> pin) & 1U);
}

// Toggle pin
static inline void gpio_pin_toggle(volatile hal_u8 * port, hal_u8 pin) {
    *port ^= (hal_u8)(1U << pin);
}

// Set port
static inline void gpio_port_set(volatile hal_u8 * port, hal_u8 value) {
    *port = value;
}

// Read port
static inline hal_u8 gpio_port_get(hal_u8 port) {
    return port;
}

#endif /* !__C51__ && !__KEIL__ && !__SDCC && !SDCC */

// ============================================================
// Usage Examples
// ============================================================
/*
    // Example 1: Control LED on P1.0
    LED_ON(P1, 0);          // Turn on LED
    LED_OFF(P1, 0);         // Turn off LED
    LED_TOGGLE(P1, 0);      // Toggle LED

    // Example 2: Read button on P3.2
    if (BUTTON_PRESSED(P3, 2)) {
        // Button is pressed
    }

    // Example 3: Set multiple pins
    GPIO_PINS_SET(P1, GPIO_PIN_MASK(0) | GPIO_PIN_MASK(1), 0x03);

    // Example 4: Toggle pin
    GPIO_PIN_TOGGLE(P1, 3);

    // Example 5: Read single pin
    hal_u8 state = GPIO_PIN_GET(P3, 2);
*/

#endif
