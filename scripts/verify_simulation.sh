#!/bin/bash
# Verify 8051 RTOS simulation correctness in uCsim (s51)

set -e

FIRMWARE_IHX="${1:-.pio/build/STC89C52RC/firmware.ihx}"
VERIFY_LOG="${VERIFY_LOG:-verify.log}"
PASS_COUNT=0
FAIL_COUNT=0
WARN_COUNT=0

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

pass() {
    echo -e "${GREEN}✓ PASS: $1${NC}"
    PASS_COUNT=$((PASS_COUNT + 1))
}

fail() {
    echo -e "${RED}✗ FAIL: $1${NC}"
    FAIL_COUNT=$((FAIL_COUNT + 1))
}

warn() {
    echo -e "${YELLOW}⚠ WARN: $1${NC}"
    WARN_COUNT=$((WARN_COUNT + 1))
}

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  8051 RTOS Simulation Verification${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

if [ ! -f "${FIRMWARE_IHX}" ]; then
    fail "Firmware image not found: ${FIRMWARE_IHX}"
    exit 1
fi

if ! command -v s51 >/dev/null 2>&1; then
    fail "uCsim s51 not found in PATH (install sdcc-ucsim/ucsim)"
    exit 1
fi

# Run simulation (NOTE: pass .ihx positionally; -p is NOT firmware load!)
OUTPUT=$(printf "step 500000\nstat\ninfo registers\ndump sfr 0x90 0x90\ndump sfr 0xa0 0xa0\nquit\n" | \
    timeout 20 s51 -X 11059200 -t 8052 "${FIRMWARE_IHX}" 2>&1 | sed 's/\x1b\[[0-9;]*m//g')
echo "${OUTPUT}" > "${VERIFY_LOG}"

# Test 1: Firmware actually loaded (not blank 0xFF ROM)
echo -e "${YELLOW}[Test 1] Firmware Load Test${NC}"
WORDS_READ=$(echo "${OUTPUT}" | grep -o '[0-9]* words read from' | awk '{print $1}' | head -1)
if [ -n "${WORDS_READ}" ] && [ "${WORDS_READ}" -gt 0 ]; then
    pass "Loaded ${WORDS_READ} words from ${FIRMWARE_IHX}"
else
    fail "Simulator did not load firmware image"
fi
if echo "${OUTPUT}" | grep -q "Parser error:"; then
    warn "uCsim reported parser errors in command stream (see ${VERIFY_LOG})"
fi
echo ""

# Test 2: Stack pointer moved above reset default (0x07)
echo -e "${YELLOW}[Test 2] Stack Pointer Test${NC}"
SP_MAX=$(echo "${OUTPUT}" | grep "Most value of stack pointer=" | awk -F'= ' '{print $2}' | tr -d '[:space:]')
SP_MAX_DEC=$(printf "%d" "${SP_MAX}" 2>/dev/null || echo "0")
if [ "${SP_MAX_DEC}" -gt 7 ]; then
    pass "Stack used properly (max SP=${SP_MAX})"
else
    fail "Stack pointer never moved above reset value (${SP_MAX:-unknown})"
fi
echo ""

# Test 3: Real Timer0 ISR fired (preemptive tick active)
echo -e "${YELLOW}[Test 3] Timer0 ISR Test${NC}"
ISR_PCT=$(echo "${OUTPUT}" | grep "Time in isr" | grep -o '[0-9]*\.[0-9]*%' | head -1 | tr -d '%')
if [ -n "${ISR_PCT}" ] && awk "BEGIN {exit !(${ISR_PCT} > 0)}"; then
    pass "Timer0 ISR executed (CPU time in ISR: ${ISR_PCT}%)"
else
    fail "No ISR activity detected (Time in isr = ${ISR_PCT:-0}%)"
fi
echo ""

# Test 4: Executed instructions are not blank erased ROM (0xFF MOV R7,A)
echo -e "${YELLOW}[Test 4] Real Execution Test${NC}"
STOP_LINE=$(echo "${OUTPUT}" | grep -E "^0x[0-9a-f]+  \?" | head -1)
PC=$(echo "${OUTPUT}" | grep "Stop at" | head -1 | awk '{print $3}' | tr -d ':')
if [ -n "${STOP_LINE}" ] && ! echo "${STOP_LINE}" | grep -q "ff       MOV    R7,A"; then
    pass "Executing valid firmware code at PC=${PC} (${STOP_LINE})"
else
    fail "CPU appears to be executing erased ROM (PC=${PC:-unknown})"
fi
echo ""

# Test 5: Port outputs observed (P1/P2)
echo -e "${YELLOW}[Test 5] Task Side Effects Test${NC}"
P1_VAL=$(echo "${OUTPUT}" | grep "0x90 P1:" | awk '{print $4}')
P2_VAL=$(echo "${OUTPUT}" | grep "0xa0 P2:" | awk '{print $4}')
if [ -n "${P1_VAL}" ] && [ -n "${P2_VAL}" ]; then
    if [ "${P1_VAL}" != "0xff" ] || [ "${P2_VAL}" != "0xff" ]; then
        pass "Tasks modified GPIO ports (P1=${P1_VAL}, P2=${P2_VAL})"
    else
        fail "Tasks produced no observable GPIO side effects (P1=${P1_VAL}, P2=${P2_VAL})"
    fi
else
    fail "Could not read P1/P2 SFRs"
fi
echo ""

# Summary
echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  Verification Summary${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""
echo -e "  ${GREEN}Passed: ${PASS_COUNT}${NC}"
echo -e "  ${RED}Failed: ${FAIL_COUNT}${NC}"
echo -e "  ${YELLOW}Warnings: ${WARN_COUNT}${NC}"
echo ""
echo "Detailed log: ${VERIFY_LOG}"
echo ""

if [ "${FAIL_COUNT}" -eq 0 ]; then
    echo -e "${GREEN}All critical simulation checks passed!${NC}"
    exit 0
else
    echo -e "${RED}Simulation verification failed! Check ${VERIFY_LOG}.${NC}"
    exit 1
fi
