; ============================================================
; GrainRTOS Port for 8051 (Keil C51 / A51 Assembler)
; STATUS: EXPERIMENTAL — untested on commercial Keil C51/A51 toolchain.
; ============================================================
; Real XDATA-backed stack-swapping context switch & Timer0 ISR.
;
; Stack frame layout (15 bytes, ascending on IDATA stack):
;   [0]  PCL (task return/entry address low byte)
;   [1]  PCH (task return/entry address high byte)
;   [2]  ACC
;   [3]  B
;   [4]  PSW (forced bank 0)
;   [5]  DPL
;   [6]  DPH
;   [7..14] AR0..AR7 (absolute DATA 00H..07H, register bank 0)
;
; IMPORTANT Keil C51 requirements:
;   1. All tasks and ISRs MUST use register bank 0 (do NOT use `using 1..3`).
;   2. Keil C51 defaults to static overlay RAM for locals; declare task
;      helpers `reentrant` or configure BL51/LX51 `OVERLAY (* ~ (task1, ...))`
;      so concurrent tasks do not share overlaid local variables.
;   3. Keil C51 names parameterless C functions/globals in UPPERCASE with no
;      leading underscore. Verify linker map matches the EXTRN names below.
;   4. NOTE: Written without commercial Keil C51/A51 installed in this Linux
;      environment; verify assemble/link/simulation on a real Keil toolchain.
; ============================================================

NAME    PORT_KEIL_8051

; --- Standard 8051 SFR / Bank 0 register addresses ---
SP_REG  EQU     081H
DPL_REG EQU     082H
DPH_REG EQU     083H
IE_REG  EQU     0A8H
EA_BIT  EQU     0AFH
PSW_REG EQU     0D0H
ACC_REG EQU     0E0H
B_REG   EQU     0F0H

AR0     EQU     000H
AR1     EQU     001H
AR2     EQU     002H
AR3     EQU     003H
AR4     EQU     004H
AR5     EQU     005H
AR6     EQU     006H
AR7     EQU     007H

; --- External C functions (Keil C51 parameterless linkage) ---
EXTRN   CODE    (HAL_KEIL_SAVE_AND_SCHEDULE)
EXTRN   CODE    (HAL_KEIL_PREPARE_FIRST_TASK)
EXTRN   CODE    (TIMER0_TICK_HANDLER)

; --- External C globals (DATA space) ---
EXTRN   DATA    (HAL_IDATA_STACK_BASE)
EXTRN   DATA    (HAL_SWAP_SP)
EXTRN   DATA    (HAL_NEXT_LEN)
EXTRN   DATA    (HAL_NEXT_XPTR_LO)
EXTRN   DATA    (HAL_NEXT_XPTR_HI)
EXTRN   DATA    (HAL_YIELD_EA)
EXTRN   DATA    (HAL_IN_IDLE_WAIT)
EXTRN   DATA    (HAL_IN_ISR)
EXTRN   DATA    (RTOS_RUNNING)
EXTRN   DATA    (NUM_TASKS)

; --- Public entry points ---
PUBLIC  HAL_CONTEXT_SWITCH
PUBLIC  HAL_START_FIRST_TASK
PUBLIC  TIMER0_ISR

; --- Timer0 interrupt vector (000BH) ---
; Remove or adjust if your startup/vector table already dispatches vector 1.
        CSEG    AT 000BH
        LJMP    TIMER0_ISR

?PR?PORT_KEIL_8051 SEGMENT CODE
        RSEG    ?PR?PORT_KEIL_8051

; ============================================================
; void hal_context_switch(void)
; Cooperative task switch (call with EA=1 outside critical sections).
; ============================================================
HAL_CONTEXT_SWITCH:
        PUSH    ACC_REG
        PUSH    B_REG
        PUSH    PSW_REG
        PUSH    DPL_REG
        PUSH    DPH_REG
        PUSH    AR0
        PUSH    AR1
        PUSH    AR2
        PUSH    AR3
        PUSH    AR4
        PUSH    AR5
        PUSH    AR6
        PUSH    AR7
        MOV     PSW_REG, #00H

        MOV     A, IE_REG
        ANL     A, #080H
        MOV     HAL_YIELD_EA, A
        CLR     EA_BIT

        MOV     HAL_SWAP_SP, SP_REG
        LCALL   HAL_KEIL_SAVE_AND_SCHEDULE

        MOV     A, HAL_NEXT_LEN
        JZ      CSW_NO_COPY
        MOV     R7, A
        MOV     R0, HAL_IDATA_STACK_BASE
        MOV     DPL_REG, HAL_NEXT_XPTR_LO
        MOV     DPH_REG, HAL_NEXT_XPTR_HI
CSW_COPY_LOOP:
        MOVX    A, @DPTR
        MOV     @R0, A
        INC     DPTR
        INC     R0
        DJNZ    R7, CSW_COPY_LOOP
        DEC     R0
        MOV     SP_REG, R0
CSW_NO_COPY:
        MOV     A, HAL_YIELD_EA
        JZ      CSW_SKIP_EA
        SETB    EA_BIT
CSW_SKIP_EA:
        POP     AR7
        POP     AR6
        POP     AR5
        POP     AR4
        POP     AR3
        POP     AR2
        POP     AR1
        POP     AR0
        POP     DPH_REG
        POP     DPL_REG
        POP     PSW_REG
        POP     B_REG
        POP     ACC_REG
        RET

; ============================================================
; void hal_start_first_task(void)
; Loads first ready task frame from XDATA into IDATA and jumps via RET.
; ============================================================
HAL_START_FIRST_TASK:
        CLR     EA_BIT
        LCALL   HAL_KEIL_PREPARE_FIRST_TASK

        MOV     A, HAL_NEXT_LEN
        JZ      SFT_NO_COPY
        MOV     R7, A
        MOV     R0, HAL_IDATA_STACK_BASE
        MOV     DPL_REG, HAL_NEXT_XPTR_LO
        MOV     DPH_REG, HAL_NEXT_XPTR_HI
SFT_COPY_LOOP:
        MOVX    A, @DPTR
        MOV     @R0, A
        INC     DPTR
        INC     R0
        DJNZ    R7, SFT_COPY_LOOP
        DEC     R0
        MOV     SP_REG, R0
SFT_NO_COPY:
        SETB    EA_BIT
        POP     AR7
        POP     AR6
        POP     AR5
        POP     AR4
        POP     AR3
        POP     AR2
        POP     AR1
        POP     AR0
        POP     DPH_REG
        POP     DPL_REG
        POP     PSW_REG
        POP     B_REG
        POP     ACC_REG
        RET

; ============================================================
; Timer0 ISR (preemptive tick & context switch)
; ============================================================
TIMER0_ISR:
        PUSH    ACC_REG
        PUSH    B_REG
        PUSH    PSW_REG
        PUSH    DPL_REG
        PUSH    DPH_REG
        PUSH    AR0
        PUSH    AR1
        PUSH    AR2
        PUSH    AR3
        PUSH    AR4
        PUSH    AR5
        PUSH    AR6
        PUSH    AR7
        MOV     PSW_REG, #00H

        LCALL   TIMER0_TICK_HANDLER

        MOV     A, RTOS_RUNNING
        JZ      T0_EXIT
        MOV     A, HAL_IN_IDLE_WAIT
        JNZ     T0_EXIT
        MOV     A, NUM_TASKS
        CLR     C
        SUBB    A, #02H
        JC      T0_EXIT

        MOV     HAL_SWAP_SP, SP_REG
        MOV     HAL_IN_ISR, #01H
        LCALL   HAL_KEIL_SAVE_AND_SCHEDULE
        MOV     HAL_IN_ISR, #00H

        MOV     A, HAL_NEXT_LEN
        JZ      T0_EXIT
        MOV     R7, A
        MOV     R0, HAL_IDATA_STACK_BASE
        MOV     DPL_REG, HAL_NEXT_XPTR_LO
        MOV     DPH_REG, HAL_NEXT_XPTR_HI
T0_COPY_LOOP:
        MOVX    A, @DPTR
        MOV     @R0, A
        INC     DPTR
        INC     R0
        DJNZ    R7, T0_COPY_LOOP
        DEC     R0
        MOV     SP_REG, R0
T0_EXIT:
        POP     AR7
        POP     AR6
        POP     AR5
        POP     AR4
        POP     AR3
        POP     AR2
        POP     AR1
        POP     AR0
        POP     DPH_REG
        POP     DPL_REG
        POP     PSW_REG
        POP     B_REG
        POP     ACC_REG
        RETI

        END
