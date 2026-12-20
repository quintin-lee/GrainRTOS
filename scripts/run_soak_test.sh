#!/bin/bash
# ============================================================
# GrainRTOS Host Soak / Stress Test Runner
# ============================================================
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$(mktemp -d "${TMPDIR:-/tmp}/grain_soak.XXXXXX")"
trap 'rm -rf "$BUILD_DIR"' EXIT

FLAGS=(
    -DHOST_TEST
    -DHAL_USE_MUTEX=1
    -DHAL_USE_SEMAPHORE=1
    -DHAL_USE_EVENT=1
    -DHAL_USE_QUEUE=1
    -DHAL_USE_SOFTWARE_TIMER=1
    -DHAL_USE_TIMER_DAEMON=1
    -DHAL_USE_STACK_CANARY=1
    -DHAL_USE_ASSERT=1
    -DHAL_USE_TASK_STATS=1
    -DHAL_TIME_SLICE=3
    -I"$PROJECT_DIR/include"
    -I"$PROJECT_DIR/include/rtos"
    -I"$PROJECT_DIR/include/hal"
    -I"$PROJECT_DIR/test"
    -Wall -Wextra -Werror -Werror=trampolines
    -O2
)

if [ "${HOST_SANITIZE:-1}" = "1" ]; then
    FLAGS+=(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
fi

gcc "${FLAGS[@]}" \
    "$PROJECT_DIR/test/test_soak.c" \
    "$PROJECT_DIR/test/context_host.c" \
    "$PROJECT_DIR/src/rtos/kernel.c" \
    "$PROJECT_DIR/src/rtos/memory.c" \
    "$PROJECT_DIR/src/rtos/timer.c" \
    "$PROJECT_DIR/src/rtos/mutex.c" \
    "$PROJECT_DIR/src/rtos/semaphore.c" \
    "$PROJECT_DIR/src/rtos/event.c" \
    "$PROJECT_DIR/src/rtos/queue.c" \
    "$PROJECT_DIR/src/rtos/software_timer.c" \
    -o "$BUILD_DIR/test_soak"

"$BUILD_DIR/test_soak"
