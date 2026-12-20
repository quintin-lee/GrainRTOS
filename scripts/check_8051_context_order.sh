#!/usr/bin/env bash
# Guard the 8051 context-switch assembly ordering:
# EA must only be restored immediately before RET/RETI, never while
# restored task registers are still being popped from the new stack.

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

python3 - "$PROJECT_DIR" <<'PY'
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])
errors = []


def normalize_asm_line(line):
    line = line.split(";", 1)[0]
    line = line.split("//", 1)[0]
    line = re.sub(r"/\*.*?\*/", "", line)
    return " ".join(line.strip().lower().split())


def check_ea_clear_before(path, name, lines, marker):
    instructions = []
    for raw in lines:
        line = normalize_asm_line(raw)
        if not line or line.endswith(":"):
            continue
        instructions.append(line)

    marker_index = next((i for i, ins in enumerate(instructions) if marker in ins), None)
    if marker_index is None:
        errors.append(f"{path}: {name}: missing marker {marker!r}")
        return
    if not any(ins in ("clr ea", "clr ea_bit") for ins in instructions[:marker_index]):
        errors.append(f"{path}: {name}: EA not cleared before {marker!r}")

    if instructions and instructions[0] not in ("clr ea", "clr ea_bit") and name not in ("TIMER0_ISR", "timer0_isr"):
        errors.append(f"{path}: {name}: expected EA to be cleared before prologue")


def check_sequence(path, name, lines, terminator):
    instructions = []
    for raw in lines:
        line = normalize_asm_line(raw)
        if not line or line.lower().startswith(";"):
            continue
        # Keep only assembler instructions; drop labels and pseudo-ops.
        if line.endswith(":"):
            continue
        instructions.append(line)

    setb_positions = [i for i, ins in enumerate(instructions) if ins == "setb ea" or ins == "setb ea_bit"]
    ret_positions = [i for i, ins in enumerate(instructions) if ins == terminator]
    pop_positions = [i for i, ins in enumerate(instructions) if ins.startswith("pop ")]

    if not ret_positions:
        errors.append(f"{path}: {name}: missing {terminator.upper()}")
        return
    if len(setb_positions) != 1:
        errors.append(f"{path}: {name}: expected exactly one EA restore, got {len(setb_positions)}")
        return

    setb = setb_positions[0]
    if any(p > setb for p in pop_positions):
        errors.append(f"{path}: {name}: EA restored before all register POPs complete")
    if setb + 1 >= len(instructions) or instructions[setb + 1] != terminator:
        errors.append(f"{path}: {name}: EA restore must be immediately followed by {terminator.upper()}")
    if instructions[-1] != terminator:
        errors.append(f"{path}: {name}: last instruction must be {terminator.upper()}")


def extract_c_asm(path, signature):
    text = path.read_text(encoding="utf-8")
    start = text.find(signature)
    if start < 0:
        errors.append(f"{path}: missing {signature}")
        return []
    asm_start = text.find("__asm", start)
    asm_end = text.find("__endasm;", asm_start)
    if asm_start < 0 or asm_end < 0:
        errors.append(f"{path}: missing inline asm body for {signature}")
        return []
    return text[asm_start:asm_end].splitlines()[1:]


def extract_asm_section(path, start_marker, end_marker):
    text = path.read_text(encoding="utf-8")
    start = text.find(start_marker)
    if start < 0:
        errors.append(f"{path}: missing marker {start_marker}")
        return []
    end = text.find(end_marker, start + len(start_marker)) if end_marker else -1
    body = text[start + len(start_marker):end if end >= 0 else len(text)]
    return body.splitlines()


sdcc = root / "src/hal/context_sdcc_8051.c"
for name, sig in (("hal_context_switch", "void hal_context_switch(void) __naked"),
                  ("hal_start_first_task", "void hal_start_first_task(void) __naked")):
    body = extract_c_asm(sdcc, sig)
    check_sequence(sdcc, name, body, "ret")
    check_ea_clear_before(sdcc, name, body, "lcall _hal_sdcc_save_and_schedule" if name == "hal_context_switch" else "lcall _hal_sdcc_prepare_first_task")

timer_c = root / "src/rtos/timer.c"
timer_isr = extract_c_asm(timer_c, "void timer0_isr(void) HAL_INTERRUPT HAL_ISR_TIMER0 __naked")
check_sequence(timer_c, "timer0_isr", timer_isr, "reti")
check_ea_clear_before(timer_c, "timer0_isr", timer_isr, "mov _hal_swap_sp, sp")

keil = root / "src/hal/port_keil_8051.a51"
for name, start, end, term, marker in (
    ("HAL_CONTEXT_SWITCH", "HAL_CONTEXT_SWITCH:", "HAL_START_FIRST_TASK:", "ret", "lcall hal_keil_save_and_schedule"),
    ("HAL_START_FIRST_TASK", "HAL_START_FIRST_TASK:", "TIMER0_ISR:", "ret", "lcall hal_keil_prepare_first_task"),
    ("TIMER0_ISR", "TIMER0_ISR:", "END", "reti", "mov hal_swap_sp, sp_reg"),
):
    body = extract_asm_section(keil, start, end)
    check_sequence(keil, name, body, term)
    check_ea_clear_before(keil, name, body, marker)

iar = root / "src/hal/port_iar_8051.s51"
for name, start, end, term, marker in (
    ("hal_context_switch", "hal_context_switch:", "hal_start_first_task:", "ret", "lcall hal_iar_save_and_schedule"),
    ("hal_start_first_task", "hal_start_first_task:", "timer0_isr:", "ret", "lcall hal_iar_prepare_first_task"),
    ("timer0_isr", "timer0_isr:", "END", "reti", "mov hal_swap_sp, sp_reg"),
):
    body = extract_asm_section(iar, start, end)
    check_sequence(iar, name, body, term)
    check_ea_clear_before(iar, name, body, marker)

if errors:
    for err in errors:
        print(f"FAIL: {err}")
    sys.exit(1)
print("PASS: 8051 EA clear/restore ordering is safe before RET/RETI")
PY
