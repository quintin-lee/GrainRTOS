#!/bin/bash
# Build and simulate 8051 RTOS using SDCC and ucSim (s51)

set -eo pipefail

# Configuration
BOARD="STC89C52RC"
OUTPUT_DIR=".pio/build/STC89C52RC"
FIRMWARE_HEX="${OUTPUT_DIR}/firmware.hex"
FIRMWARE_IHX="${OUTPUT_DIR}/firmware.ihx"
LOG_FILE="simulation.log"

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

# Parse arguments
RUN_TESTS=false
for arg in "$@"; do
    case $arg in
        --test)
            RUN_TESTS=true
            shift
            ;;
    esac
done

echo -e "${GREEN}========================================${NC}"
echo -e "${GREEN}  8051 RTOS Build & Simulation Script${NC}"
echo -e "${GREEN}========================================${NC}"
echo ""

# Step 1: Build with PlatformIO
echo -e "${YELLOW}[1/5] Building firmware with PlatformIO...${NC}"
pio run --environment ${BOARD} 2>&1 | tee build.log

if [ ! -f "${FIRMWARE_HEX}" ]; then
    echo -e "${RED}Build failed! Check build.log for details.${NC}"
    exit 1
fi

echo -e "${GREEN}Build successful!${NC}"
echo ""

# Step 2: Generate compile_commands.json
echo -e "${YELLOW}[2/5] Generating compile_commands.json...${NC}"
pio run --target compiledb --environment ${BOARD} 2>&1 | grep -v "^Processing\|^---\|^Verbose\|^CONFIGURATION\|^PLATFORM\|^HARDWARE\|^PACKAGES\|^LDF\|^Found\|^Scanning\|^Building\|^Compiling\|^Linking\|^Checking\|^Advanced\|^Flash:\|^====" || true

if [ -f "compile_commands.json" ]; then
    echo -e "${GREEN}Generated compile_commands.json${NC}"
else
    echo -e "${YELLOW}Warning: compile_commands.json not generated${NC}"
fi
echo ""

# Step 3: Memory usage
echo -e "${YELLOW}[3/5] Memory Usage:${NC}"
grep "Flash:" build.log || echo "  (No data)"
echo ""

# Convert to ihx (regenerate if .hex is newer)
if [ ! -f "${FIRMWARE_IHX}" ] || [ "${FIRMWARE_HEX}" -nt "${FIRMWARE_IHX}" ]; then
    packihx "${FIRMWARE_HEX}" > "${FIRMWARE_IHX}" 2>/dev/null || cp "${FIRMWARE_HEX}" "${FIRMWARE_IHX}"
fi

# Step 4: Run simulation or tests
if [ "${RUN_TESTS}" = true ]; then
    echo -e "${YELLOW}[4/5] Running test suite...${NC}"
    echo ""
    bash scripts/run_tests.sh
    TEST_EXIT=$?
    echo ""
    if [ ${TEST_EXIT} -ne 0 ]; then
        echo -e "${RED}Tests failed!${NC}"
        exit 1
    fi
else
    echo -e "${YELLOW}[4/5] Running ucSim (s51) simulation...${NC}"

    # Run simulation and capture output (pass .ihx positionally; -p is prompt)
    printf "step 200\nregs\nstat\nmem d 0x00 0x20\nquit\n" | \
        timeout 10 s51 -X 11059200 -t 8052 "${FIRMWARE_IHX}" 2>&1 | tee "${LOG_FILE}" | sed 's/\x1b\[[0-9;]*m//g'
fi

echo ""

# Step 5: Summary
echo -e "${YELLOW}[5/5] Summary:${NC}"
echo "----------------------------------------"

if [ -f "${LOG_FILE}" ]; then
    echo "PC position:"
    grep "Stop at" ${LOG_FILE} | tail -1 || echo "  (Not found)"
    echo ""
    echo "Execution time:"
    grep "Simulated" ${LOG_FILE} | tail -1 || echo "  (Not found)"
else
    echo "  No simulation log found."
fi

echo ""
echo -e "${GREEN}========================================${NC}"
echo -e "${GREEN}  Complete${NC}"
echo -e "${GREEN}========================================${NC}"
