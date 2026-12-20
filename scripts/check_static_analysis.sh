#!/usr/bin/env bash
# ============================================================
# Static Analysis & Strict Host Compiler Warning Gate
# ============================================================
# Runs cppcheck on the host/RTOS sources and compiles all host
# production sources plus hal_gpio macros/functions with strict
# GCC warnings promoted to errors. Requires cppcheck and gcc.

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/grain_static.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

if ! command -v cppcheck >/dev/null 2>&1; then
    echo "ERROR: cppcheck not found in PATH" >&2
    exit 1
fi

INCLUDES=(
    -I"$PROJECT_DIR/include"
    -I"$PROJECT_DIR/include/rtos"
    -I"$PROJECT_DIR/include/hal"
    -I"$PROJECT_DIR/test"
)

FEATURES=(
    -DHOST_TEST
    -DHAL_USE_MUTEX=1
    -DHAL_USE_SEMAPHORE=1
    -DHAL_USE_EVENT=1
    -DHAL_USE_QUEUE=1
    -DHAL_USE_SOFTWARE_TIMER=1
    -DHAL_USE_STACK_CANARY=1
    -DHAL_TIME_SLICE=3
)

echo "Running cppcheck..."
cppcheck --quiet --error-exitcode=1 \
    --enable=warning,performance,portability \
    --std=c11 --suppress=missingIncludeSystem \
    "${FEATURES[@]}" "${INCLUDES[@]}" \
    "$PROJECT_DIR/src/rtos" \
    "$PROJECT_DIR/src/hal/context_stm32.c" \
    "$PROJECT_DIR/test/context_host.c"

echo "Running strict GCC warning gate..."
STRICT_FLAGS=(
    -std=c11
    "${FEATURES[@]}"
    "${INCLUDES[@]}"
    -Wall -Wextra -Wpedantic -Wshadow
    -Wconversion -Wsign-conversion -Wcast-qual
    -Wstrict-prototypes -Wmissing-prototypes
    -Werror -fsyntax-only
)

for src in "$PROJECT_DIR"/src/rtos/*.c "$PROJECT_DIR/test/context_host.c"; do
    gcc "${STRICT_FLAGS[@]}" "$src"
done

cat > "$TMP_DIR/gpio_strict.c" <<'EOF'
#include "hal/hal_gpio.h"

void gpio_strict_check(volatile hal_u8 * port);
void gpio_strict_check(volatile hal_u8 * port) {
    hal_u8 x = gpio_pin_get(*port, 3);
    gpio_pin_set(port, 3, x);
    gpio_pin_toggle(port, 2);
    gpio_port_set(port, 0x55);
    x = gpio_port_get(*port);
    GPIO_PIN_SET(*port, 1, x);
    GPIO_PIN_SET(*port, 1, 0);
    x = GPIO_PIN_GET(*port, 1);
    GPIO_PIN_TOGGLE(*port, 1);
    GPIO_PORT_SET(*port, 0x12);
    x = GPIO_PORT_GET(*port);
    GPIO_PINS_SET(*port, GPIO_PIN_MASK(0) | GPIO_PIN_MASK(2), 0x05);
    (void)x;
}
EOF
gcc "${STRICT_FLAGS[@]}" "$TMP_DIR/gpio_strict.c"

echo "PASS: cppcheck and strict GCC host warnings clean"
