#!/usr/bin/env bash
# Agent-friendly test wrapper: full log to file, compact summary to stdout.
set -uo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR" || exit 1

VERBOSE=0
RUN_SIM=0
LOG_DIR="$PROJECT_DIR/.agent-logs"
TEST_LOG="$LOG_DIR/test.log"
SIM_LOG="$LOG_DIR/sim.log"
FIRMWARE="${FIRMWARE_IHX:-.pio/build/STC89C52RC/firmware.ihx}"

usage() {
    echo "usage: $0 [--sim] [--verbose]"
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --sim)
            RUN_SIM=1
            shift
            ;;
        --verbose|-v)
            VERBOSE=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "unknown argument: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

strip_ansi() {
    sed -E 's/\x1b\[[0-9;]*[A-Za-z]//g'
}

mkdir -p "$LOG_DIR"
start=$(date +%s)

if [ "$VERBOSE" -eq 1 ]; then
    bash scripts/run_host_tests.sh 2>&1 | tee "$TEST_LOG"
    rc=${PIPESTATUS[0]}
else
    bash scripts/run_host_tests.sh >"$TEST_LOG" 2>&1
    rc=$?
fi

elapsed=$(( $(date +%s) - start ))

if [ "$rc" -ne 0 ]; then
    echo "TEST FAILED time=${elapsed}s"
    echo "--- failures (max 30) ---"
    failures=$(strip_ansi <"$TEST_LOG" | grep -aEn '^[[:space:]]*FAIL:|error:|fatal error|undefined reference' | head -30)
    if [ -n "$failures" ]; then
        echo "$failures"
    else
        tail -n 20 "$TEST_LOG" | strip_ansi
    fi
    echo "--- full log: $TEST_LOG ---"
    exit "$rc"
fi

total=$(strip_ansi <"$TEST_LOG" | grep -aE '^[[:space:]]*Total:' | tail -1 | awk '{print $2}')
passed=$(strip_ansi <"$TEST_LOG" | grep -aE '^[[:space:]]*Passed:' | tail -1 | awk '{print $2}')
failed=$(strip_ansi <"$TEST_LOG" | grep -aE '^[[:space:]]*Failed:' | tail -1 | awk '{print $2}')
[ -n "$total" ] || total="?"
[ -n "$passed" ] || passed="?"
[ -n "$failed" ] || failed="?"
echo "TEST OK total=$total passed=$passed failed=$failed time=${elapsed}s"

if [ "$RUN_SIM" -eq 0 ]; then
    exit 0
fi

if [ ! -f "$FIRMWARE" ]; then
    echo "SIM FAILED: firmware not found ($FIRMWARE); run scripts/agent-build.sh first"
    exit 1
fi
if ! command -v s51 >/dev/null 2>&1; then
    echo "SIM FAILED: s51 not found (install sdcc-ucsim/ucsim)"
    exit 1
fi

start=$(date +%s)
if [ "$VERBOSE" -eq 1 ]; then
    VERIFY_LOG="$LOG_DIR/verify.log" bash scripts/verify_simulation.sh "$FIRMWARE" 2>&1 | tee "$SIM_LOG"
    src=${PIPESTATUS[0]}
else
    VERIFY_LOG="$LOG_DIR/verify.log" bash scripts/verify_simulation.sh "$FIRMWARE" >"$SIM_LOG" 2>&1
    src=$?
fi
elapsed=$(( $(date +%s) - start ))

sp=$(strip_ansi <"$SIM_LOG" | grep -aE '^[[:space:]]*Passed:' | tail -1 | awk '{print $2}')
sf=$(strip_ansi <"$SIM_LOG" | grep -aE '^[[:space:]]*Failed:' | tail -1 | awk '{print $2}')
sw=$(strip_ansi <"$SIM_LOG" | grep -aE '^[[:space:]]*Warnings:' | tail -1 | awk '{print $2}')
[ -n "$sp" ] || sp="?"
[ -n "$sf" ] || sf="?"
[ -n "$sw" ] || sw="?"

if [ "$src" -eq 0 ]; then
    echo "SIM OK passed=$sp failed=$sf warnings=$sw time=${elapsed}s"
    exit 0
fi

echo "SIM FAILED passed=$sp failed=$sf warnings=$sw time=${elapsed}s"
echo "--- failures (max 30) ---"
simf=$(strip_ansi <"$SIM_LOG" | grep -aE 'FAIL:' | head -30)
if [ -n "$simf" ]; then
    echo "$simf"
else
    tail -n 20 "$SIM_LOG" | strip_ansi
fi
echo "--- full log: $SIM_LOG ---"
exit "$src"
