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
REQUIRE_SIM="${REQUIRE_SIM:-0}"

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

build_profile() {
    local label="$1"
    local max_flash="$2"
    local max_xram="$3"
    shift 3
    local extra_flags=("$@")
    local out_dir="$BUILD_DIR/$label"
    mkdir -p "$out_dir"

    local rels=()
    echo "=== Building [$label] with $(sdcc --version | head -n 1) ==="
    for src in "${SRCS[@]}"; do
        local base rel
        base="$(basename "$src" .c)"
        rel="$out_dir/${base}.rel"
        sdcc -c "${CFLAGS[@]}" "${extra_flags[@]}" -o "$rel" "$src"
        rels+=("$rel")
    done

    sdcc "${CFLAGS[@]}" "${extra_flags[@]}" -o "$out_dir/firmware.ihx" "${rels[@]}"

    local mem_file="$out_dir/firmware.mem"
    if [ ! -f "$mem_file" ]; then
        echo "ERROR: memory report not generated: $mem_file" >&2
        exit 1
    fi

    cat "$mem_file"

    local flash_used xram_used
    read -r flash_used xram_used < <(python3 - "$mem_file" <<'PY'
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

    echo "Memory summary [$label]: Flash=${flash_used}/${max_flash} B, XRAM=${xram_used}/${max_xram} B"

    if [ "$flash_used" -gt "$max_flash" ]; then
        echo "ERROR: [$label] Flash usage ${flash_used} B exceeds budget ${max_flash} B" >&2
        exit 1
    fi
    if [ "$xram_used" -gt "$max_xram" ]; then
        echo "ERROR: [$label] XRAM usage ${xram_used} B exceeds budget ${max_xram} B" >&2
        exit 1
    fi

    if [ "$label" = "8051_standard" ]; then
        if command -v s51 >/dev/null 2>&1; then
            echo "=== Running uCsim smoke check [$label] ==="
            (cd "$out_dir" && bash "$PROJECT_DIR/scripts/verify_simulation.sh" "$out_dir/firmware.ihx")
        elif [ "$REQUIRE_SIM" = "1" ]; then
            echo "ERROR: [$label] s51 is required but not found in PATH (REQUIRE_SIM=1)" >&2
            exit 1
        else
            echo "SIM SKIP [$label]: s51 not found in PATH (install sdcc-ucsim/ucsim)"
        fi
    fi

    echo "PASS [$label]: within budget (Flash free: $((max_flash - flash_used)) B, XRAM free: $((max_xram - xram_used)) B)"
}

# 1. Default profile (8051_standard)
build_profile "8051_standard" "$MAX_FLASH" "$MAX_XRAM"

# 2. STC89C52RC standalone production profile (configs/8051_stc89_prod.conf)
PROD_CONF="$PROJECT_DIR/configs/8051_stc89_prod.conf"
PROD_MAX_FLASH="${SDCC_PROD_MAX_FLASH:-3584}"
PROD_MAX_XRAM="${SDCC_PROD_MAX_XRAM:-224}"
PROD_FLAGS=()
while IFS='=' read -r key val; do
    [[ "$key" =~ ^[[:space:]]*# ]] && continue
    [[ -z "$key" ]] && continue
    key="$(echo "$key" | tr -d '[:space:]')"
    val="$(echo "$val" | tr -d '[:space:]')"
    if [ "$key" = "HAL_FOSC" ]; then
        PROD_FLAGS+=("-D${key}=${val}UL")
    else
        PROD_FLAGS+=("-D${key}=${val}")
    fi
done < "$PROD_CONF"

build_profile "8051_stc89_prod" "$PROD_MAX_FLASH" "$PROD_MAX_XRAM" "${PROD_FLAGS[@]}"
