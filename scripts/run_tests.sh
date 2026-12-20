#!/bin/bash
# Run GrainRTOS test suite (host unit tests + optional 8051 uCsim smoke check)

set -eo pipefail

FIRMWARE_IHX="${1:-.pio/build/STC89C52RC/firmware.ihx}"

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  GrainRTOS Test Suite${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

echo -e "${YELLOW}[1/2] Running host-based unit & integration tests...${NC}"
bash scripts/run_host_tests.sh
echo ""

if [ -f "${FIRMWARE_IHX}" ] && command -v s51 >/dev/null 2>&1; then
    echo -e "${YELLOW}[2/2] Running 8051 uCsim verification on ${FIRMWARE_IHX}...${NC}"
    bash scripts/verify_simulation.sh "${FIRMWARE_IHX}"
else
    echo -e "${YELLOW}[2/2] Skipping 8051 uCsim check (firmware '${FIRMWARE_IHX}' or s51 not found).${NC}"
    echo "  Build firmware with 'pio run' (or pass a .ihx path as \$1) to run target verification."
fi

echo ""
echo -e "${GREEN}All executed test stages passed!${NC}"
