#!/bin/bash
# ============================================================
# Host-based Unit Test Runner
# ============================================================

set -e

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TEST_DIR="$PROJECT_DIR/test"
SRC_DIR="$PROJECT_DIR/src/rtos"

echo "Building host-based tests..."

BUILD_DIR="$TEST_DIR/build"
mkdir -p "$BUILD_DIR"

# Compile memory module for host
gcc -c -o "$BUILD_DIR/memory.o" "$SRC_DIR/memory.c" \
    -I"$PROJECT_DIR/include" -I"$PROJECT_DIR/include/rtos" -I"$PROJECT_DIR/include/hal" -DHOST_TEST -Wall

# Link test runner with memory module
gcc -o "$BUILD_DIR/test_rtos" \
    "$TEST_DIR/test_rtos.c" \
    "$TEST_DIR/test_runner.c" \
    "$BUILD_DIR/memory.o" \
    -I"$PROJECT_DIR/include" \
    -I"$PROJECT_DIR/include/rtos" \
    -I"$PROJECT_DIR/include/hal" \
    -DHOST_TEST \
    -Wall -Wextra -g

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
