#!/bin/bash
# ============================================================
# SDCC STC89C52RC Build & Memory Budget Check
# ============================================================
# Compiles and links GrainRTOS for STC89C52RC using the exact
# flags from platformio.ini, then verifies Flash and XRAM stay
# within hardware limits.

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$(mktemp -d "${TMPDIR:-/tmp}/grain_sdcc.XXXXXX")"
trap 'rm -rf "$BUILD_DIR"' EXIT

MAX_FLASH="${SDCC_MAX_FLASH:-8192}"
MAX_XRAM="${SDCC_MAX_XRAM:-256}"

if ! command -v sdcc >/dev/null 2>&1; then
    echo "ERROR: sdcc not found in PATH" >&2
    exit 1
fi

CFLAGS=(
    --model-small
    --stack-auto
    --opt-code-size
    --idata-loc 0x80
    --xram-size 0x0100
    --xram-loc 0x0001
    -I"$PROJECT_DIR/include"
    -I"$PROJECT_DIR/include/rtos"
    -I"$PROJECT_DIR/include/hal"
)

SRCS=(
    "$PROJECT_DIR/src/main.c"
    "$PROJECT_DIR/src/rtos/kernel.c"
    "$PROJECT_DIR/src/rtos/memory.c"
    "$PROJECT_DIR/src/rtos/timer.c"
    "$PROJECT_DIR/src/rtos/mutex.c"
    "$PROJECT_DIR/src/rtos/semaphore.c"
    "$PROJECT_DIR/src/rtos/event.c"
    "$PROJECT_DIR/src/rtos/queue.c"
    "$PROJECT_DIR/src/rtos/software_timer.c"
    "$PROJECT_DIR/src/hal/context_sdcc_8051.c"
)

RELS=()
echo "Building GrainRTOS for STC89C52RC with $(sdcc --version | head -n 1)..."
for src in "${SRCS[@]}"; do
    base="$(basename "$src" .c)"
    rel="$BUILD_DIR/${base}.rel"
    sdcc -c "${CFLAGS[@]}" -o "$rel" "$src"
    RELS+=("$rel")
done

sdcc "${CFLAGS[@]}" -o "$BUILD_DIR/firmware.ihx" "${RELS[@]}"

MEM_FILE="$BUILD_DIR/firmware.mem"
if [ ! -f "$MEM_FILE" ]; then
    echo "ERROR: memory report not generated: $MEM_FILE" >&2
    exit 1
fi

cat "$MEM_FILE"

read -r FLASH_USED XRAM_USED < <(python3 - "$MEM_FILE" <<'PY'
import re, sys
text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
flash_m = re.search(r"ROM/EPROM/FLASH\s+0x[0-9a-fA-F]+\s+0x[0-9a-fA-F]+\s+(\d+)", text)
xram_m = re.search(r"EXTERNAL RAM\s+0x[0-9a-fA-F]+\s+0x[0-9a-fA-F]+\s+(\d+)", text)
if not flash_m or not xram_m:
    sys.stderr.write("ERROR: failed to parse ROM/XRAM from .mem report\n")
    sys.exit(1)
print(flash_m.group(1), xram_m.group(1))
PY
)

echo "Memory summary: Flash=${FLASH_USED}/${MAX_FLASH} B, XRAM=${XRAM_USED}/${MAX_XRAM} B"

if [ "$FLASH_USED" -gt "$MAX_FLASH" ]; then
    echo "ERROR: Flash usage ${FLASH_USED} B exceeds budget ${MAX_FLASH} B" >&2
    exit 1
fi
if [ "$XRAM_USED" -gt "$MAX_XRAM" ]; then
    echo "ERROR: XRAM usage ${XRAM_USED} B exceeds budget ${MAX_XRAM} B" >&2
    exit 1
fi

echo "PASS: SDCC build within budget (Flash free: $((MAX_FLASH - FLASH_USED)) B, XRAM free: $((MAX_XRAM - XRAM_USED)) B)"
