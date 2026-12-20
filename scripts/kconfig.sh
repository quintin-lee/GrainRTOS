#!/bin/bash
#
# kconfig.sh - RTOS Kernel Configuration Generator
#              RT-Thread style menuconfig interface
#
# Usage:
#   ./scripts/kconfig.sh                                # TUI menuconfig (default)
#   ./scripts/kconfig.sh list                          # List available presets
#   ./scripts/kconfig.sh apply <preset>                # Apply a preset config
#   ./scripts/kconfig.sh apply -f <config_file>        # Apply custom config file
#   ./scripts/kconfig.sh show [preset|file]            # Show current or specified config
#   ./scripts/kconfig.sh diff <preset1> <preset2>      # Compare two presets
#

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
CONFIGS_DIR="$PROJECT_DIR/configs"
HAL_CONFIG="$PROJECT_DIR/include/hal/hal_config.h"

# Color codes for CLI output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
BOLD='\033[1m'
NC='\033[0m'

BACKTITLE="GrainRTOS Configuration"

# ============================================================
# Configuration Data (RT-Thread Kconfig style)
# ============================================================

# All config keys
CONFIG_KEYS=(
    HAL_FOSC HAL_TICK_HZ HAL_MAX_TASKS HAL_MEM_POOL_SIZE HAL_STACK_SIZE
    HAL_USE_QUEUE HAL_USE_EVENT HAL_USE_SEMAPHORE HAL_USE_MUTEX
    HAL_USE_SOFTWARE_TIMER HAL_USE_IDLE_SLEEP HAL_USE_WDT
    HAL_USE_MEMORY HAL_USE_TASK_CONTROL
    HAL_USE_STACK_CANARY HAL_USE_WAIT_QUEUE HAL_USE_STATIC_TASK
    HAL_USE_TIMER_DAEMON HAL_USE_ASSERT HAL_USE_TASK_STATS
    HAL_USE_HARDFAULT_HOOK HAL_TIME_SLICE
)

# Default values
declare -A CONFIG_DEFAULTS=(
    ["HAL_FOSC"]="11059200"
    ["HAL_TICK_HZ"]="100"
    ["HAL_MAX_TASKS"]="4"
    ["HAL_MEM_POOL_SIZE"]="128"
    ["HAL_STACK_SIZE"]="32"
    ["HAL_USE_QUEUE"]="0"
    ["HAL_USE_EVENT"]="0"
    ["HAL_USE_SEMAPHORE"]="0"
    ["HAL_USE_MUTEX"]="1"
    ["HAL_USE_SOFTWARE_TIMER"]="0"
    ["HAL_USE_IDLE_SLEEP"]="0"
    ["HAL_USE_WDT"]="0"
    ["HAL_USE_MEMORY"]="1"
    ["HAL_USE_TASK_CONTROL"]="1"
    ["HAL_USE_STACK_CANARY"]="0"
    ["HAL_USE_WAIT_QUEUE"]="0"
    ["HAL_USE_STATIC_TASK"]="0"
    ["HAL_USE_TIMER_DAEMON"]="0"
    ["HAL_USE_ASSERT"]="0"
    ["HAL_USE_TASK_STATS"]="0"
    ["HAL_USE_HARDFAULT_HOOK"]="0"
    ["HAL_TIME_SLICE"]="0"
)

# Platform-specific defaults
declare -A PLATFORM_DEFAULTS_8051=(
    ["HAL_FOSC"]="11059200"
    ["HAL_TICK_HZ"]="100"
    ["HAL_MAX_TASKS"]="4"
    ["HAL_MEM_POOL_SIZE"]="128"
    ["HAL_STACK_SIZE"]="32"
    ["HAL_USE_QUEUE"]="0"
    ["HAL_USE_EVENT"]="0"
    ["HAL_USE_SEMAPHORE"]="0"
    ["HAL_USE_MUTEX"]="0"
    ["HAL_USE_SOFTWARE_TIMER"]="0"
    ["HAL_USE_IDLE_SLEEP"]="0"
    ["HAL_USE_WDT"]="0"
    ["HAL_USE_MEMORY"]="1"
    ["HAL_USE_TASK_CONTROL"]="1"
    ["HAL_USE_STACK_CANARY"]="0"
    ["HAL_USE_WAIT_QUEUE"]="0"
    ["HAL_USE_STATIC_TASK"]="0"
    ["HAL_USE_TIMER_DAEMON"]="0"
    ["HAL_USE_ASSERT"]="0"
    ["HAL_USE_TASK_STATS"]="0"
    ["HAL_USE_HARDFAULT_HOOK"]="0"
    ["HAL_TIME_SLICE"]="0"
)

declare -A PLATFORM_DEFAULTS_STM32=(
    ["HAL_FOSC"]="72000000"
    ["HAL_TICK_HZ"]="1000"
    ["HAL_MAX_TASKS"]="16"
    ["HAL_MEM_POOL_SIZE"]="512"
    ["HAL_STACK_SIZE"]="256"
    ["HAL_USE_QUEUE"]="1"
    ["HAL_USE_EVENT"]="1"
    ["HAL_USE_SEMAPHORE"]="1"
    ["HAL_USE_MUTEX"]="1"
    ["HAL_USE_SOFTWARE_TIMER"]="1"
    ["HAL_USE_IDLE_SLEEP"]="1"
    ["HAL_USE_WDT"]="0"
    ["HAL_USE_MEMORY"]="1"
    ["HAL_USE_TASK_CONTROL"]="1"
    ["HAL_USE_STACK_CANARY"]="0"
    ["HAL_USE_WAIT_QUEUE"]="1"
    ["HAL_USE_STATIC_TASK"]="1"
    ["HAL_USE_TIMER_DAEMON"]="0"
    ["HAL_USE_ASSERT"]="0"
    ["HAL_USE_TASK_STATS"]="0"
    ["HAL_USE_HARDFAULT_HOOK"]="0"
    ["HAL_TIME_SLICE"]="10"
)

# Help text for each option (RT-Thread style)
declare -A CONFIG_HELP=(
    ["HAL_FOSC"]="System clock frequency in Hz.\n\n8051:  11059200 (standard crystal)\nSTM32: 72000000 (PLL from 8MHz HSE)"
    ["HAL_TICK_HZ"]="System tick frequency (interrupts per second).\n\nHigher values give finer time resolution\nbut increase interrupt overhead.\n\n8051:  100 Hz (10ms tick)\nSTM32: 1000 Hz (1ms tick)"
    ["HAL_MAX_TASKS"]="Maximum number of tasks that can be\ncreated simultaneously.\n\nEach task consumes a TCB entry (~15 bytes)."
    ["HAL_MEM_POOL_SIZE"]="Total size of the heap memory pool in bytes.\nUsed for dynamic task stack allocation.\n\nMust fit in available RAM."
    ["HAL_STACK_SIZE"]="Default stack size allocated for each task\nin bytes.\n\n8051:  32-48 bytes typical\nSTM32: 128-512 bytes typical"
    ["HAL_USE_QUEUE"]="Enable message queue (FIFO) support.\n\nProvides inter-task message passing\nvia queue_send/queue_receive.\n\nFlash cost: ~0.8KB"
    ["HAL_USE_EVENT"]="Enable event flags group support.\n\nProvides bit-level event synchronization\nwith WAIT_ANY and WAIT_ALL modes.\n\nFlash cost: ~0.6KB"
    ["HAL_USE_SEMAPHORE"]="Enable counting semaphore support.\n\nUsed for resource counting and\ntask synchronization.\n\nFlash cost: ~0.4KB"
    ["HAL_USE_MUTEX"]="Enable mutex with priority inheritance.\n\nPrevents priority inversion by temporarily\nboosting the lock holder's priority.\n\nFlash cost: ~0.5KB"
    ["HAL_USE_SOFTWARE_TIMER"]="Enable software timer support.\n\nTimers are processed in tick ISR.\nSupports ONE_SHOT and PERIODIC modes.\n\nFlash cost: ~0.7KB"
    ["HAL_USE_IDLE_SLEEP"]="Enable idle task to enter low-power mode\nwhen no tasks are ready.\n\nReduces power consumption during idle."
    ["HAL_USE_WDT"]="Enable watchdog timer support.\n\nCall hal_wdt_feed() periodically to\nprevent system reset."
    ["HAL_USE_MEMORY"]="Enable dynamic heap memory allocator.\n\nSet to 0 with HAL_USE_STATIC_TASK=1 to\nomit memory.c heap code and use static stacks only."
    ["HAL_USE_TASK_CONTROL"]="Enable optional task control APIs.\n\nsuspend/resume/delete/set_priority/get_task_state/get_num_tasks.\nSet to 0 for fixed resident tasks on 8KB MCUs."
    ["HAL_USE_STACK_CANARY"]="Enable stack overflow detection.\n\nFills task stack with 0xA5 pattern.\nUse mem_check_stack_canary() to verify.\n\nFlash cost: ~0.2KB"
    ["HAL_USE_WAIT_QUEUE"]="Enable event-driven IPC wait queues.\n\nAvoids busy polling on STM32/Host.\nDefault 0 on 8051 to save Flash/XRAM."
    ["HAL_USE_STATIC_TASK"]="Enable task_create_static() API.\n\nSupports caller-provided static stacks.\nDefault 0 on 8051 to save Flash/XRAM."
    ["HAL_USE_TIMER_DAEMON"]="Run software timer callbacks in a daemon task.\n\n0=ISR direct, 1=deferred daemon task."
    ["HAL_USE_ASSERT"]="Enable runtime HAL_ASSERT(expr) checks.\n\nCalls weak hal_assert_failed(file, line)."
    ["HAL_USE_TASK_STATS"]="Enable per-task and total context-switch counters.\n\nExposes task_get_switch_count() and kernel_get_total_switches()."
    ["HAL_USE_HARDFAULT_HOOK"]="Enable optional weak Cortex-M HardFault_Handler hook.\n\nProvides stacked frame and EXC_RETURN to hal_hardfault_hook()."
    ["HAL_TIME_SLICE"]="Time-slice round-robin period in ticks.\n\n> 0: Enable time-slice scheduling\n= 0: Pure priority scheduling only\n\nAt 100Hz: 5 ticks = 50ms"
)

# Global config values
declare -A CONFIG_VALUES

# Initialize CONFIG_VALUES with defaults
init_config_values() {
    for key in "${!CONFIG_DEFAULTS[@]}"; do
        CONFIG_VALUES["$key"]="${CONFIG_DEFAULTS[$key]}"
    done
    # If hal_config.h exists, load current values
    if [[ -f "$HAL_CONFIG" ]]; then
        for key in "${CONFIG_KEYS[@]}"; do
            local val
            val=$(grep "#define $key " "$HAL_CONFIG" 2>/dev/null | awk '{print $NF}' | sed 's/UL$//') || true
            if [[ -n "$val" ]]; then
                CONFIG_VALUES["$key"]="$val"
            fi
        done
    fi
}

# ============================================================
# Core Functions
# ============================================================

parse_config() {
    local config_file="$1"
    for key in "${!CONFIG_DEFAULTS[@]}"; do
        CONFIG_VALUES["$key"]="${CONFIG_DEFAULTS[$key]}"
    done
    while IFS='=' read -r key value; do
        [[ "$key" =~ ^[[:space:]]*# ]] && continue
        [[ -z "$key" ]] && continue
        key=$(echo "$key" | tr -d '[:space:]')
        value=$(echo "$value" | tr -d '[:space:]')
        if [[ -n "${CONFIG_DEFAULTS[$key]+x}" ]]; then
            CONFIG_VALUES["$key"]="$value"
        fi
    done < "$config_file"
}

generate_header() {
    local config_file="${1:-custom}"
    local timestamp
    timestamp=$(date '+%Y-%m-%d %H:%M:%S')

    cat << EOF
/**
 * @file hal_config.h
 * @brief HAL Layer Configuration (Auto-generated)
 *
 * Generated by kconfig.sh from: $config_file
 * Generated at: $timestamp
 *
 * DO NOT EDIT THIS FILE DIRECTLY.
 * Use ./scripts/kconfig.sh to regenerate.
 */

#ifndef HAL_CONFIG_H
#define HAL_CONFIG_H

/**
 * @defgroup hal_system System Configuration
 * @{
 */

/** @brief System clock frequency (Hz) */
#ifndef HAL_FOSC
#define HAL_FOSC ${CONFIG_VALUES[HAL_FOSC]}UL
#endif

/** @brief System tick frequency (Hz) */
#ifndef HAL_TICK_HZ
#define HAL_TICK_HZ ${CONFIG_VALUES[HAL_TICK_HZ]}
#endif

/** @brief Maximum number of tasks */
#ifndef HAL_MAX_TASKS
#define HAL_MAX_TASKS ${CONFIG_VALUES[HAL_MAX_TASKS]}
#endif

/** @} */

/**
 * @defgroup hal_memory Memory Configuration
 * @{
 */

/** @brief Memory pool size (bytes) */
#ifndef HAL_MEM_POOL_SIZE
#define HAL_MEM_POOL_SIZE ${CONFIG_VALUES[HAL_MEM_POOL_SIZE]}
#endif

/** @brief Per-task stack size (bytes) */
#ifndef HAL_STACK_SIZE
#define HAL_STACK_SIZE ${CONFIG_VALUES[HAL_STACK_SIZE]}
#endif

/** @} */

/**
 * @defgroup hal_features Feature Switches
 * @{
 */

/** @brief Message queue (0=disabled, 1=enabled) */
#ifndef HAL_USE_QUEUE
#define HAL_USE_QUEUE      ${CONFIG_VALUES[HAL_USE_QUEUE]}
#endif

/** @brief Event flags group (0=disabled, 1=enabled) */
#ifndef HAL_USE_EVENT
#define HAL_USE_EVENT      ${CONFIG_VALUES[HAL_USE_EVENT]}
#endif

/** @brief Semaphore (0=disabled, 1=enabled) */
#ifndef HAL_USE_SEMAPHORE
#define HAL_USE_SEMAPHORE  ${CONFIG_VALUES[HAL_USE_SEMAPHORE]}
#endif

/** @brief Mutex lock (0=disabled, 1=enabled) */
#ifndef HAL_USE_MUTEX
#define HAL_USE_MUTEX      ${CONFIG_VALUES[HAL_USE_MUTEX]}
#endif

/** @brief Software timer (0=disabled, 1=enabled) */
#ifndef HAL_USE_SOFTWARE_TIMER
#define HAL_USE_SOFTWARE_TIMER  ${CONFIG_VALUES[HAL_USE_SOFTWARE_TIMER]}
#endif

/** @brief Idle task sleep mode (0=disabled, 1=enabled) */
#ifndef HAL_USE_IDLE_SLEEP
#define HAL_USE_IDLE_SLEEP ${CONFIG_VALUES[HAL_USE_IDLE_SLEEP]}
#endif

/** @brief Watchdog support (0=disabled, 1=enabled) */
#ifndef HAL_USE_WDT
#define HAL_USE_WDT        ${CONFIG_VALUES[HAL_USE_WDT]}
#endif

/** @brief Dynamic heap memory allocator (0=disabled / static stacks only, 1=enabled) */
#ifndef HAL_USE_MEMORY
#define HAL_USE_MEMORY  ${CONFIG_VALUES[HAL_USE_MEMORY]}
#endif

/** @brief Optional task control APIs: suspend/resume/delete/set_priority/get_* (0=omit, 1=enabled) */
#ifndef HAL_USE_TASK_CONTROL
#define HAL_USE_TASK_CONTROL  ${CONFIG_VALUES[HAL_USE_TASK_CONTROL]}
#endif

/** @brief Stack overflow detection (0=disabled, 1=enabled) */
#ifndef HAL_USE_STACK_CANARY
#define HAL_USE_STACK_CANARY  ${CONFIG_VALUES[HAL_USE_STACK_CANARY]}
#endif

/** @brief Event-driven IPC wait queues (default: 0 on 8051 to save Flash/XRAM, 1 elsewhere) */
#ifndef HAL_USE_WAIT_QUEUE
#define HAL_USE_WAIT_QUEUE  ${CONFIG_VALUES[HAL_USE_WAIT_QUEUE]}
#endif

/** @brief Static stack task creation API (default: 0 on 8051 to save Flash/XRAM, 1 elsewhere) */
#ifndef HAL_USE_STATIC_TASK
#define HAL_USE_STATIC_TASK  ${CONFIG_VALUES[HAL_USE_STATIC_TASK]}
#endif

/** @brief Run software timer callbacks in a dedicated daemon task (0=ISR direct, 1=daemon task) */
#ifndef HAL_USE_TIMER_DAEMON
#define HAL_USE_TIMER_DAEMON  ${CONFIG_VALUES[HAL_USE_TIMER_DAEMON]}
#endif

/** @brief Enable runtime HAL_ASSERT(expr) checks (0=disabled, 1=enabled) */
#ifndef HAL_USE_ASSERT
#define HAL_USE_ASSERT  ${CONFIG_VALUES[HAL_USE_ASSERT]}
#endif

/** @brief Enable per-task and total context-switch counters (0=disabled, 1=enabled) */
#ifndef HAL_USE_TASK_STATS
#define HAL_USE_TASK_STATS  ${CONFIG_VALUES[HAL_USE_TASK_STATS]}
#endif

/** @brief Enable optional weak Cortex-M HardFault_Handler diagnostic hook (0=disabled, 1=enabled) */
#ifndef HAL_USE_HARDFAULT_HOOK
#define HAL_USE_HARDFAULT_HOOK  ${CONFIG_VALUES[HAL_USE_HARDFAULT_HOOK]}
#endif

/** @} */

/**
 * @defgroup hal_scheduling Scheduling Configuration
 * @{
 */

/** @brief Time-slice round-robin period (ticks), 0 = disabled */
#ifndef HAL_TIME_SLICE
#define HAL_TIME_SLICE  ${CONFIG_VALUES[HAL_TIME_SLICE]}
#endif

/** @} */

#endif /* HAL_CONFIG_H */
EOF
}

apply_config() {
    local source_desc="$1"
    generate_header "$source_desc" > "$HAL_CONFIG"
}

# ============================================================
# RT-Thread Style Menuconfig
# ============================================================

# Show help text at bottom of screen
show_help() {
    local key="$1"
    local help_text="${CONFIG_HELP[$key]:-No help available.}"
    dialog --backtitle "$BACKTITLE" \
        --title "Help" \
        --msgbox "$help_text" \
        15 60 2>/dev/tty
}

# RT-Thread style main menu
menu_main() {
    local choice
    while true; do
        choice=$(dialog --backtitle "$BACKTITLE" \
            --title "GrainRTOS Configuration" \
            --menu "" 16 60 7 \
            "Hardware Settings"    "Clock, memory, and platform" \
            "Kernel Config"        "Task, tick, and scheduling" \
            "RT-Thread Components" "Queue, Event, Semaphore, Mutex" \
            "Power Management"     "Idle sleep, watchdog" \
            "" "---" \
            "Save"                 "Save configuration" \
            2>&1 >/dev/tty) || return 1

        case "$choice" in
            "Hardware Settings")    menu_hardware ;;
            "Kernel Config")        menu_kernel ;;
            "RT-Thread Components") menu_components ;;
            "Power Management")     menu_power ;;
            "Save")                 do_save ;;
            "") continue ;;
        esac
    done
}

# Hardware Settings submenu
menu_hardware() {
    local result
    result=$(dialog --backtitle "$BACKTITLE" \
        --title "Hardware Settings" \
        --form "" 16 60 6 \
        "System clock (Hz)"      1 1 "${CONFIG_VALUES[HAL_FOSC]}"         1 25 15 15 \
        "Tick frequency (Hz)"    2 1 "${CONFIG_VALUES[HAL_TICK_HZ]}"      2 25 8 8 \
        "Max tasks"              3 1 "${CONFIG_VALUES[HAL_MAX_TASKS]}"    3 25 5 5 \
        "Memory pool (bytes)"    4 1 "${CONFIG_VALUES[HAL_MEM_POOL_SIZE]}" 4 25 8 8 \
        "Stack size (bytes)"     5 1 "${CONFIG_VALUES[HAL_STACK_SIZE]}"   5 25 8 8 \
        2>&1 >/dev/tty) || return

    local -a vals
    vals=()
    while IFS= read -r line; do
        vals+=("$line")
    done <<< "$result"

    [[ ${#vals[@]} -ge 5 ]] || return

    [[ "${vals[0]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_FOSC]="${vals[0]}"
    [[ "${vals[1]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_TICK_HZ]="${vals[1]}"
    [[ "${vals[2]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_MAX_TASKS]="${vals[2]}"
    [[ "${vals[3]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_MEM_POOL_SIZE]="${vals[3]}"
    [[ "${vals[4]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_STACK_SIZE]="${vals[4]}"
}

# Kernel Config submenu
menu_kernel() {
    local result
    result=$(dialog --backtitle "$BACKTITLE" \
        --title "Kernel Config" \
        --form "" 12 60 3 \
        "Tick frequency (Hz)"    1 1 "${CONFIG_VALUES[HAL_TICK_HZ]}"   1 25 8 8 \
        "Max tasks"              2 1 "${CONFIG_VALUES[HAL_MAX_TASKS]}" 2 25 5 5 \
        "Time-slice (ticks)"     3 1 "${CONFIG_VALUES[HAL_TIME_SLICE]}" 3 25 5 5 \
        2>&1 >/dev/tty) || return

    local -a vals
    vals=()
    while IFS= read -r line; do
        vals+=("$line")
    done <<< "$result"

    [[ ${#vals[@]} -ge 3 ]] || return

    [[ "${vals[0]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_TICK_HZ]="${vals[0]}"
    [[ "${vals[1]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_MAX_TASKS]="${vals[1]}"
    [[ "${vals[2]}" =~ ^[0-9]+$ ]] && CONFIG_VALUES[HAL_TIME_SLICE]="${vals[2]}"
}

# RT-Thread Components submenu (checklist style)
menu_components() {
    local result
    while true; do
        # Build checklist items: tag item status
        local q_stat="off" e_stat="off" s_stat="off" m_stat="off" t_stat="off" c_stat="off"
        [[ "${CONFIG_VALUES[HAL_USE_QUEUE]}" == "1" ]] && q_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_EVENT]}" == "1" ]] && e_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_SEMAPHORE]}" == "1" ]] && s_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_MUTEX]}" == "1" ]] && m_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_SOFTWARE_TIMER]}" == "1" ]] && t_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_STACK_CANARY]}" == "1" ]] && c_stat="on"

        result=$(dialog --backtitle "$BACKTITLE" \
            --title "RT-Thread Components" \
            --checklist "" 16 60 8 \
            "HAL_USE_QUEUE"          "Message queue (FIFO)"          "$q_stat" \
            "HAL_USE_EVENT"          "Event flags group"             "$e_stat" \
            "HAL_USE_SEMAPHORE"      "Counting semaphore"            "$s_stat" \
            "HAL_USE_MUTEX"          "Mutex (priority inheritance)"  "$m_stat" \
            "HAL_USE_SOFTWARE_TIMER" "Software timer"                "$t_stat" \
            "HAL_USE_STACK_CANARY"   "Stack overflow detection"      "$c_stat" \
            2>&1 >/dev/tty) || return

        # Parse result: space-separated tags that are selected
        # Reset all to 0 first
        CONFIG_VALUES[HAL_USE_QUEUE]=0
        CONFIG_VALUES[HAL_USE_EVENT]=0
        CONFIG_VALUES[HAL_USE_SEMAPHORE]=0
        CONFIG_VALUES[HAL_USE_MUTEX]=0
        CONFIG_VALUES[HAL_USE_SOFTWARE_TIMER]=0
        CONFIG_VALUES[HAL_USE_STACK_CANARY]=0

        # Set selected to 1
        for tag in $result; do
            tag=$(echo "$tag" | tr -d '"')
            case "$tag" in
                HAL_USE_QUEUE)          CONFIG_VALUES[HAL_USE_QUEUE]=1 ;;
                HAL_USE_EVENT)          CONFIG_VALUES[HAL_USE_EVENT]=1 ;;
                HAL_USE_SEMAPHORE)      CONFIG_VALUES[HAL_USE_SEMAPHORE]=1 ;;
                HAL_USE_MUTEX)          CONFIG_VALUES[HAL_USE_MUTEX]=1 ;;
                HAL_USE_SOFTWARE_TIMER) CONFIG_VALUES[HAL_USE_SOFTWARE_TIMER]=1 ;;
                HAL_USE_STACK_CANARY)   CONFIG_VALUES[HAL_USE_STACK_CANARY]=1 ;;
            esac
        done

        # Check if user wants help (dialog --checklist doesn't have built-in help button easily)
        # For now, just loop back for more edits
        return
    done
}

# Power Management submenu
menu_power() {
    local result
    while true; do
        local idle_stat="off" wdt_stat="off"
        [[ "${CONFIG_VALUES[HAL_USE_IDLE_SLEEP]}" == "1" ]] && idle_stat="on"
        [[ "${CONFIG_VALUES[HAL_USE_WDT]}" == "1" ]] && wdt_stat="on"

        result=$(dialog --backtitle "$BACKTITLE" \
            --title "Power Management" \
            --checklist "" 12 60 4 \
            "HAL_USE_IDLE_SLEEP" "Idle task low-power mode" "$idle_stat" \
            "HAL_USE_WDT"        "Watchdog timer support"   "$wdt_stat" \
            2>&1 >/dev/tty) || return

        CONFIG_VALUES[HAL_USE_IDLE_SLEEP]=0
        CONFIG_VALUES[HAL_USE_WDT]=0

        for tag in $result; do
            tag=$(echo "$tag" | tr -d '"')
            case "$tag" in
                HAL_USE_IDLE_SLEEP) CONFIG_VALUES[HAL_USE_IDLE_SLEEP]=1 ;;
                HAL_USE_WDT)        CONFIG_VALUES[HAL_USE_WDT]=1 ;;
            esac
        done

        return
    done
}

# Save configuration
do_save() {
    local source
    source=$(dialog --backtitle "$BACKTITLE" \
        --title "Save Configuration" \
        --inputbox "Source description:" 8 50 "menuconfig" \
        2>&1 >/dev/tty) || return

    apply_config "$source"

    # Show summary
    local summary="Configuration saved!\n\n"
    summary+="Source: $source\n"
    summary+="Output: $HAL_CONFIG\n\n"
    summary+="HAL_FOSC       = ${CONFIG_VALUES[HAL_FOSC]}\n"
    summary+="HAL_TICK_HZ    = ${CONFIG_VALUES[HAL_TICK_HZ]}\n"
    summary+="HAL_MAX_TASKS  = ${CONFIG_VALUES[HAL_MAX_TASKS]}\n"
    summary+="HAL_MEM_POOL   = ${CONFIG_VALUES[HAL_MEM_POOL_SIZE]}\n"
    summary+="HAL_STACK_SIZE = ${CONFIG_VALUES[HAL_STACK_SIZE]}\n"
    summary+="HAL_TIME_SLICE = ${CONFIG_VALUES[HAL_TIME_SLICE]}\n\n"

    local features=""
    for key in HAL_USE_QUEUE HAL_USE_EVENT HAL_USE_SEMAPHORE HAL_USE_MUTEX \
               HAL_USE_SOFTWARE_TIMER HAL_USE_IDLE_SLEEP HAL_USE_WDT HAL_USE_STACK_CANARY; do
        local name="${key#HAL_USE_}"
        if [[ "${CONFIG_VALUES[$key]}" == "1" ]]; then
            features+="  [*] $name\n"
        else
            features+="  [ ] $name\n"
        fi
    done
    summary+="Features:\n$features"

    dialog --backtitle "$BACKTITLE" \
        --title "Save Complete" \
        --msgbox "$summary" \
        22 55 2>/dev/tty
}

# Load preset
do_load_preset() {
    local menu_items=()
    for conf in "$CONFIGS_DIR"/*.conf; do
        [[ -f "$conf" ]] || continue
        local name desc
        name=$(basename "$conf" .conf)
        desc=$(head -1 "$conf" | sed 's/^# //')
        menu_items+=("$name" "$desc")
    done

    local choice
    choice=$(dialog --backtitle "$BACKTITLE" \
        --title "Load Preset" \
        --menu "Select a configuration preset:" \
        18 60 10 \
        "${menu_items[@]}" \
        2>&1 >/dev/tty) || return

    if [[ -n "$choice" && -f "$CONFIGS_DIR/${choice}.conf" ]]; then
        parse_config "$CONFIGS_DIR/${choice}.conf"
        apply_config "preset: $choice"

        dialog --backtitle "$BACKTITLE" \
            --title "Loaded" \
            --msgbox "Preset '$choice' loaded successfully." \
            8 50 2>/dev/tty
    fi
}

# Main menuconfig loop
menuconfig_main() {
    init_config_values
    while true; do
        local choice
        choice=$(dialog --backtitle "$BACKTITLE" \
            --cancel-label "Exit" \
            --ok-label "Select" \
            --title "GrainRTOS Configuration" \
            --menu "" 18 65 10 \
            "Hardware Settings"    "--->  Clock, memory, platform" \
            "Kernel Config"        "--->  Task, tick, scheduling" \
            "RT-Thread Components" "--->  Queue, Event, Sem, Mutex" \
            "Power Management"     "--->  Idle sleep, watchdog" \
            "" "---" \
            "Load Preset"          "Load from preset config" \
            "Save"                 "Save to hal_config.h" \
            2>&1 >/dev/tty) || break

        case "$choice" in
            "Hardware Settings")    menu_hardware ;;
            "Kernel Config")        menu_kernel ;;
            "RT-Thread Components") menu_components ;;
            "Power Management")     menu_power ;;
            "Load Preset")          do_load_preset ;;
            "Save")                 do_save ;;
            "") continue ;;
        esac
    done
    dialog --backtitle "$BACKTITLE" --clear 2>/dev/tty
}

# ============================================================
# CLI Commands (backward compatible)
# ============================================================

cmd_apply() {
    local config_file=""
    local source_desc=""

    if [[ "${1:-}" == "-f" ]]; then
        config_file="${2:?Error: Config file path required after -f}"
        if [[ ! -f "$config_file" ]]; then
            echo -e "${RED}Error: Config file not found: $config_file${NC}"
            exit 1
        fi
        source_desc="$config_file"
    else
        local preset="${1:?Error: Preset name required}"
        config_file="$CONFIGS_DIR/${preset}.conf"
        if [[ ! -f "$config_file" ]]; then
            echo -e "${RED}Error: Preset '$preset' not found${NC}"
            echo -e "Available presets:"
            for conf in "$CONFIGS_DIR"/*.conf; do
                [[ -f "$conf" ]] && echo "  - $(basename "$conf" .conf)"
            done
            exit 1
        fi
        source_desc="preset: $preset"
    fi

    parse_config "$config_file"
    apply_config "$source_desc"

    echo -e "${GREEN}✓ Configuration applied from $source_desc${NC}"
    echo -e "${GREEN}✓ Generated: $HAL_CONFIG${NC}"
    echo ""
    cmd_show "$config_file"
}

cmd_show() {
    local config_file="${1:-}"

    if [[ -n "$config_file" ]]; then
        parse_config "$config_file"
        echo -e "${GREEN}Configuration from: $config_file${NC}"
        for key in "${CONFIG_KEYS[@]}"; do
            if [[ -n "${CONFIG_VALUES[$key]+x}" ]]; then
                printf "  ${CYAN}%-25s${NC} = %s\n" "$key" "${CONFIG_VALUES[$key]}"
            fi
        done
    else
        if [[ ! -f "$HAL_CONFIG" ]]; then
            echo -e "${RED}Error: $HAL_CONFIG not found${NC}"
            exit 1
        fi
        echo -e "${GREEN}Current configuration ($HAL_CONFIG):${NC}"
        for key in "${CONFIG_KEYS[@]}"; do
            value=$(grep "#define $key " "$HAL_CONFIG" | awk '{print $NF}' | sed 's/UL$//' || true)
            if [[ -n "$value" ]]; then
                printf "  ${CYAN}%-25s${NC} = %s\n" "$key" "$value"
            fi
        done
    fi
    echo ""
}

cmd_diff() {
    local preset1="${1:?Error: First preset required}"
    local preset2="${2:?Error: Second preset required}"

    local file1="$CONFIGS_DIR/${preset1}.conf"
    local file2="$CONFIGS_DIR/${preset2}.conf"

    if [[ ! -f "$file1" ]]; then
        echo -e "${RED}Error: Preset '$preset1' not found${NC}"
        exit 1
    fi
    if [[ ! -f "$file2" ]]; then
        echo -e "${RED}Error: Preset '$preset2' not found${NC}"
        exit 1
    fi

    echo -e "${GREEN}Comparing: ${CYAN}$preset1${NC} vs ${CYAN}$preset2${NC}"
    echo ""
    printf "  %-25s %-12s %-12s\n" "OPTION" "$preset1" "$preset2"
    printf "  %-25s %-12s %-12s\n" "-------------------------" "------------" "------------"

    parse_config "$file1"
    declare -A vals1
    for key in "${!CONFIG_VALUES[@]}"; do
        vals1["$key"]="${CONFIG_VALUES[$key]}"
    done

    parse_config "$file2"
    for key in "${CONFIG_KEYS[@]}"; do
        local v1="${vals1[$key]:-?}"
        local v2="${CONFIG_VALUES[$key]:-?}"
        if [[ "$v1" != "$v2" ]]; then
            printf "  ${YELLOW}%-25s${NC} ${RED}%-12s${NC} ${GREEN}%-12s${NC}\n" "$key" "$v1" "$v2"
        else
            printf "  %-25s %-12s %-12s\n" "$key" "$v1" "$v2"
        fi
    done
    echo ""
}

# ============================================================
# Main Entry Point
# ============================================================

if [[ -t 0 && -z "${1:-}" && -x "$(command -v dialog 2>/dev/null)" ]]; then
    menuconfig_main
    exit 0
fi

case "${1:-help}" in
    menu|menuconfig)
        if [[ -x "$(command -v dialog 2>/dev/null)" ]]; then
            menuconfig_main
        else
            echo -e "${RED}Error: 'dialog' is required for TUI mode.${NC}"
            echo "Install with: sudo apt install dialog"
            exit 1
        fi
        ;;
    list)
        echo -e "${GREEN}Available presets:${NC}"
        echo ""
        for conf in "$CONFIGS_DIR"/*.conf; do
            if [[ -f "$conf" ]]; then
                name=$(basename "$conf" .conf)
                desc=$(head -1 "$conf" | sed 's/^# //')
                printf "  ${CYAN}%-20s${NC} %s\n" "$name" "$desc"
            fi
        done
        echo ""
        echo -e "Config directory: ${YELLOW}$CONFIGS_DIR${NC}"
        echo -e "Target file:      ${YELLOW}$HAL_CONFIG${NC}"
        ;;
    apply)
        cmd_apply "${2:-}" "${3:-}"
        ;;
    show)
        cmd_show "${2:-}"
        ;;
    diff)
        cmd_diff "${2:-}" "${3:-}"
        ;;
    help|--help|-h)
        echo "Usage:"
        echo "  $0                               # RT-Thread style menuconfig"
        echo "  $0 list                          # List available presets"
        echo "  $0 apply <preset>                # Apply a preset config"
        echo "  $0 apply -f <config_file>        # Apply custom config file"
        echo "  $0 show                          # Show current configuration"
        echo "  $0 show <preset|file>            # Show specific config"
        echo "  $0 diff <preset1> <preset2>      # Compare two presets"
        echo ""
        echo "Examples:"
        echo "  $0                               # Open menuconfig"
        echo "  $0 apply 8051_minimal            # Apply 8051 minimal config"
        echo "  $0 apply stm32_full              # Apply STM32 full config"
        echo "  $0 apply -f my_config.conf       # Use custom config"
        echo "  $0 diff 8051_minimal 8051_full   # Compare presets"
        ;;
    *)
        echo -e "${RED}Unknown command: $1${NC}"
        echo "Run '$0 help' for usage information."
        exit 1
        ;;
esac
