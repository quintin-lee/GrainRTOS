#!/usr/bin/env bash
# Agent-friendly PlatformIO build: full log to file, compact summary to stdout.
set -uo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR" || exit 1

ENV_NAME="${PIO_ENV:-STC89C52RC}"
VERBOSE=0
LOG_DIR="$PROJECT_DIR/.agent-logs"
LOG_FILE="$LOG_DIR/build.log"

usage() {
    echo "usage: $0 [--env <platformio-env>] [--verbose]"
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --env)
            [ "$#" -ge 2 ] || { echo "--env requires a value" >&2; exit 2; }
            ENV_NAME="$2"
            shift 2
            ;;
        --env=*)
            ENV_NAME="${1#*=}"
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

PIO="$(command -v pio 2>/dev/null || true)"
if [ -z "$PIO" ] && [ -x "$HOME/.platformio/penv/bin/pio" ]; then
    PIO="$HOME/.platformio/penv/bin/pio"
fi
if [ -z "$PIO" ]; then
    echo "BUILD FAILED env=$ENV_NAME: pio not found (install PlatformIO or set PATH)"
    exit 127
fi

mkdir -p "$LOG_DIR"
start=$(date +%s)

if [ "$VERBOSE" -eq 1 ]; then
    "$PIO" run -e "$ENV_NAME" 2>&1 | tee "$LOG_FILE"
    rc=${PIPESTATUS[0]}
else
    "$PIO" run -e "$ENV_NAME" >"$LOG_FILE" 2>&1
    rc=$?
fi

elapsed=$(( $(date +%s) - start ))

if [ "$rc" -eq 0 ]; then
    flash=$(strip_ansi <"$LOG_FILE" | grep -aE '^[[:space:]]*Flash:' | tail -1 \
        | grep -oE 'used [0-9]+ bytes from [0-9]+ bytes' \
        | sed -E 's/used ([0-9]+) bytes from ([0-9]+) bytes/\1\/\2B/')
    ram=$(strip_ansi <"$LOG_FILE" | grep -aE '^[[:space:]]*RAM:' | tail -1 \
        | grep -oE 'used [0-9]+ bytes from [0-9]+ bytes' \
        | sed -E 's/used ([0-9]+) bytes from ([0-9]+) bytes/\1\/\2B/')
    [ -n "$flash" ] || flash="?"

    # uCsim (s51) loads .ihx; PlatformIO mcs51 only emits .hex.
    firmware_dir=".pio/build/$ENV_NAME"
    hex="$firmware_dir/firmware.hex"
    ihx="$firmware_dir/firmware.ihx"
    if [ -f "$hex" ] && { [ ! -f "$ihx" ] || [ "$hex" -nt "$ihx" ]; }; then
        packihx_bin="$(command -v packihx 2>/dev/null || true)"
        if [ -z "$packihx_bin" ] && [ -x "$HOME/.platformio/packages/toolchain-sdcc/bin/packihx" ]; then
            packihx_bin="$HOME/.platformio/packages/toolchain-sdcc/bin/packihx"
        fi
        if [ -n "$packihx_bin" ]; then
            "$packihx_bin" "$hex" >"$ihx" 2>/dev/null || cp "$hex" "$ihx"
        else
            cp "$hex" "$ihx"
        fi
    fi

    summary="BUILD OK env=$ENV_NAME flash=$flash"
    if [ -n "$ram" ]; then
        summary="$summary ram=$ram"
    fi
    echo "$summary time=${elapsed}s"
    exit 0
fi

echo "BUILD FAILED env=$ENV_NAME time=${elapsed}s"
echo "--- errors (max 30) ---"
errors=$(strip_ansi <"$LOG_FILE" | grep -aEn 'error:|fatal error|undefined reference|multiple definition|No such file' | head -30)
if [ -n "$errors" ]; then
    echo "$errors"
else
    tail -n 20 "$LOG_FILE" | strip_ansi
fi
echo "--- full log: $LOG_FILE ---"
exit "$rc"
