#!/bin/bash
# ============================================================
# Host-based Unit Test Runner
# ============================================================
# Builds and runs all RTOS module tests on x86/Linux.
# Enables all optional features (mutex, semaphore, event, queue, software timer)
# for comprehensive coverage.

set -e

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TEST_DIR="$PROJECT_DIR/test"
SRC_DIR="$PROJECT_DIR/src/rtos"

echo "Building host-based tests..."

if [ -n "${HOST_BUILD_DIR:-}" ]; then
    BUILD_DIR="$HOST_BUILD_DIR"
    mkdir -p "$BUILD_DIR"
else
    BUILD_DIR="$(mktemp -d "${TMPDIR:-/tmp}/grain_host.XXXXXX")"
    trap 'rm -rf "$BUILD_DIR"' EXIT
fi

# Common include paths
INCLUDES="-I$PROJECT_DIR/include -I$PROJECT_DIR/include/rtos -I$PROJECT_DIR/include/hal -I$PROJECT_DIR/test"

# Enable all features for comprehensive testing (allow HOST_TEST_FLAGS override)
FEATURES="${HOST_TEST_FLAGS:--DHOST_TEST -DHAL_USE_MUTEX=1 -DHAL_USE_SEMAPHORE=1 -DHAL_USE_EVENT=1 -DHAL_USE_QUEUE=1 -DHAL_USE_SOFTWARE_TIMER=1 -DHAL_USE_STACK_CANARY=1 -DHAL_TIME_SLICE=3}"
WARN_FLAGS="-Wall -Wextra -Werror=trampolines"
if [ "${HOST_SANITIZE:-0}" = "1" ]; then
    WARN_FLAGS="$WARN_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -g"
fi

# Compile all RTOS modules for host
echo "  Compiling memory.c..."
gcc -c -o "$BUILD_DIR/memory.o" "$SRC_DIR/memory.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling kernel.c..."
gcc -c -o "$BUILD_DIR/kernel.o" "$SRC_DIR/kernel.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling timer.c..."
gcc -c -o "$BUILD_DIR/timer.o" "$SRC_DIR/timer.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling mutex.c..."
gcc -c -o "$BUILD_DIR/mutex.o" "$SRC_DIR/mutex.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling semaphore.c..."
gcc -c -o "$BUILD_DIR/semaphore.o" "$SRC_DIR/semaphore.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling event.c..."
gcc -c -o "$BUILD_DIR/event.o" "$SRC_DIR/event.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling queue.c..."
gcc -c -o "$BUILD_DIR/queue.o" "$SRC_DIR/queue.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling software_timer.c..."
gcc -c -o "$BUILD_DIR/software_timer.o" "$SRC_DIR/software_timer.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling context_host.c..."
gcc -c -o "$BUILD_DIR/context_host.o" "$TEST_DIR/context_host.c" $INCLUDES $FEATURES $WARN_FLAGS

echo "  Compiling test_integration.c..."
gcc -c -o "$BUILD_DIR/test_integration.o" "$TEST_DIR/test_integration.c" $INCLUDES $FEATURES $WARN_FLAGS

# Link test runner with all modules
echo "  Linking test_rtos..."
gcc -o "$BUILD_DIR/test_rtos" \
    "$TEST_DIR/test_rtos.c" \
    "$TEST_DIR/test_runner.c" \
    "$BUILD_DIR/memory.o" \
    "$BUILD_DIR/kernel.o" \
    "$BUILD_DIR/timer.o" \
    "$BUILD_DIR/mutex.o" \
    "$BUILD_DIR/semaphore.o" \
    "$BUILD_DIR/event.o" \
    "$BUILD_DIR/queue.o" \
    "$BUILD_DIR/software_timer.o" \
    "$BUILD_DIR/context_host.o" \
    "$BUILD_DIR/test_integration.o" \
    $INCLUDES $FEATURES \
    $WARN_FLAGS -g

echo ""
echo "Running tests..."
echo ""

"$BUILD_DIR/test_rtos"
exit_code=$?

echo ""
if [ $exit_code -eq 0 ]; then
    echo "All tests passed!"
else
    echo "Some tests failed!"
fi

exit $exit_code
