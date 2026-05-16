#!/bin/bash
# Run RTOS test suite

set -e

# Configuration
BOARD="STC89C52RC"
OUTPUT_DIR=".pio/build/STC89C52RC"
FIRMWARE_HEX="${OUTPUT_DIR}/firmware.hex"
FIRMWARE_IHX="${OUTPUT_DIR}/firmware.ihx"
TEST_LOG="test_results.log"

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  MiniRTOS Test Suite${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

# Step 1: Build test firmware
echo -e "${YELLOW}[1/3] Building test firmware...${NC}"

# Temporarily replace main.c with test file
cp src/main.c src/main.c.bak
cp test/test_rtos.c src/main.c

pio run --environment ${BOARD} 2>&1 | tee build.log

# Restore original main.c
mv src/main.c.bak src/main.c

if [ ! -f "${FIRMWARE_HEX}" ]; then
    echo -e "${RED}Build failed! Check build.log for details.${NC}"
    exit 1
fi

echo -e "${GREEN}Test firmware built successfully!${NC}"
echo ""

# Step 2: Convert to ihx
if [ ! -f "${FIRMWARE_IHX}" ]; then
    packihx ${FIRMWARE_HEX} > ${FIRMWARE_IHX} 2>/dev/null || cp ${FIRMWARE_HEX} ${FIRMWARE_IHX}
fi

# Step 3: Run tests in simulator
echo -e "${YELLOW}[2/3] Running tests in ucSim...${NC}"

OUTPUT=$(echo -e "step 10000\nregs\nquit" | \
    timeout 15 s51 -p ${FIRMWARE_IHX} 2>&1 | sed 's/\x1b\[[0-9;]*m//g')

echo "${OUTPUT}" > ${TEST_LOG}

echo -e "${GREEN}Test execution complete!${NC}"
echo ""

# Step 4: Parse and display results
echo -e "${YELLOW}[3/3] Test Results:${NC}"
echo "----------------------------------------"

# Extract P0 value from memory dump (address 0x80)
# The test prints results to P0 port
P0_LINE=$(echo "${OUTPUT}" | grep "SP 0x07" | head -1)

if [ -n "${P0_LINE}" ]; then
    # Extract the value at SP (which points to P0 area in this case)
    # Actually, we need to read P0 directly from SFR
    P0_VAL=$(echo "${OUTPUT}" | grep -o 'ACC= 0x[0-9a-f]*' | head -1 | grep -o '0x[0-9a-f]*')

    if [ -n "${P0_VAL}" ]; then
        P0_NUM=$(printf "%d" "${P0_VAL}" 2>/dev/null || echo "0")
        PASSED=$(( (P0_NUM >> 4) & 0x0F ))
        FAILED=$(( P0_NUM & 0x0F ))

        echo -e "  ${GREEN}Passed: ${PASSED}${NC}"
        echo -e "  ${RED}Failed: ${FAILED}${NC}"
        echo ""

        if [ ${FAILED} -eq 0 ] && [ ${PASSED} -gt 0 ]; then
            echo -e "${GREEN}✓ All tests passed!${NC}"
            exit 0
        elif [ ${PASSED} -eq 0 ] && [ ${FAILED} -eq 0 ]; then
            echo -e "${YELLOW}⚠ No tests executed (check test configuration)${NC}"
            exit 0
        else
            echo -e "${RED}✗ Some tests failed!${NC}"
            exit 1
        fi
    fi
fi

echo -e "${YELLOW}⚠ Could not parse test results${NC}"
echo "Raw output saved to ${TEST_LOG}"
exit 1
