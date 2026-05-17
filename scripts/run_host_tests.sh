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

BUILD_DIR="$TEST_DIR/build"
mkdir -p "$BUILD_DIR"

# Common include paths
INCLUDES="-I$PROJECT_DIR/include -I$PROJECT_DIR/include/rtos -I$PROJECT_DIR/include/hal -I$PROJECT_DIR/test"

# Enable all features for comprehensive testing
FEATURES="-DHOST_TEST -DHAL_USE_MUTEX=1 -DHAL_USE_SEMAPHORE=1 -DHAL_USE_EVENT=1 -DHAL_USE_QUEUE=1 -DHAL_USE_SOFTWARE_TIMER=1"

# Compile all RTOS modules for host
echo "  Compiling memory.c..."
gcc -c -o "$BUILD_DIR/memory.o" "$SRC_DIR/memory.c" $INCLUDES $FEATURES -Wall

echo "  Compiling kernel.c..."
gcc -c -o "$BUILD_DIR/kernel.o" "$SRC_DIR/kernel.c" $INCLUDES $FEATURES -Wall

echo "  Compiling timer.c..."
gcc -c -o "$BUILD_DIR/timer.o" "$SRC_DIR/timer.c" $INCLUDES $FEATURES -Wall

echo "  Compiling mutex.c..."
gcc -c -o "$BUILD_DIR/mutex.o" "$SRC_DIR/mutex.c" $INCLUDES $FEATURES -Wall

echo "  Compiling semaphore.c..."
gcc -c -o "$BUILD_DIR/semaphore.o" "$SRC_DIR/semaphore.c" $INCLUDES $FEATURES -Wall

echo "  Compiling event.c..."
gcc -c -o "$BUILD_DIR/event.o" "$SRC_DIR/event.c" $INCLUDES $FEATURES -Wall

echo "  Compiling queue.c..."
gcc -c -o "$BUILD_DIR/queue.o" "$SRC_DIR/queue.c" $INCLUDES $FEATURES -Wall

echo "  Compiling software_timer.c..."
gcc -c -o "$BUILD_DIR/software_timer.o" "$SRC_DIR/software_timer.c" $INCLUDES $FEATURES -Wall

echo "  Compiling host_stubs.c..."
gcc -c -o "$BUILD_DIR/host_stubs.o" "$TEST_DIR/host_stubs.c" $INCLUDES $FEATURES -Wall

# echo "  Compiling task_runner.c..."
# gcc -c -o "$BUILD_DIR/task_runner.o" "$TEST_DIR/task_runner.c" $INCLUDES $FEATURES -Wall

# echo "  Compiling test_integration.c..."
# gcc -c -o "$BUILD_DIR/test_integration.o" "$TEST_DIR/test_integration.c" $INCLUDES $FEATURES -Wall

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
    "$BUILD_DIR/host_stubs.o" \
    $INCLUDES $FEATURES \
    -Wall -Wextra -g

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
