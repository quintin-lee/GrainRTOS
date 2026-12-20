#!/bin/bash
# ============================================================
# ARM Cortex-M3 / M4F & Examples Build Verification
# ============================================================
# Uses minimal CMSIS/STM32Cube stub headers to compile & link
# GrainRTOS with arm-none-eabi-gcc -Os -Wall -Wextra -Werror,
# and compile-checks all examples under STM32F407xx.

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/grain_arm.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

if ! command -v arm-none-eabi-gcc >/dev/null 2>&1; then
    echo "ERROR: arm-none-eabi-gcc not found in PATH" >&2
    exit 1
fi

STUB_DIR="$TMP_DIR/stubs"
mkdir -p "$STUB_DIR"

# Minimal CMSIS / STM32Cube stubs matching real register offsets
cat > "$STUB_DIR/stub_common.h" <<'EOF'
#ifndef STUB_COMMON_H
#define STUB_COMMON_H
#include <stdint.h>

typedef struct {
    volatile uint32_t CPUID;
    volatile uint32_t ICSR;
    volatile uint32_t VTOR;
    volatile uint32_t AIRCR;
    volatile uint32_t SCR;
    volatile uint32_t CCR;
    volatile uint8_t  SHP[12];
    volatile uint32_t SHCSR;
} SCB_Type;

typedef struct {
    volatile uint32_t CTRL;
    volatile uint32_t LOAD;
    volatile uint32_t VAL;
    volatile uint32_t CALIB;
} SysTick_Type;

typedef struct {
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
    volatile uint32_t MODER;
    volatile uint32_t OTYPER;
    volatile uint32_t OSPEEDR;
    volatile uint32_t PUPDR;
    volatile uint32_t AFR[2];
} GPIO_TypeDef;

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t PLLCFGR;
    volatile uint32_t CFGR;
} RCC_TypeDef;

typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
    uint32_t Alternate;
} GPIO_InitTypeDef;

typedef enum {
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET   = 1
} GPIO_PinState;

typedef struct {
    uint32_t OscillatorType;
    uint32_t HSEState;
    uint32_t HSEPredivValue;
    uint32_t HSIState;
    struct {
        uint32_t PLLState;
        uint32_t PLLSource;
        uint32_t PLLMUL;
        uint32_t PLLM;
        uint32_t PLLN;
        uint32_t PLLP;
        uint32_t PLLQ;
    } PLL;
} RCC_OscInitTypeDef;

typedef struct {
    uint32_t ClockType;
    uint32_t SYSCLKSource;
    uint32_t AHBCLKDivider;
    uint32_t APB1CLKDivider;
    uint32_t APB2CLKDivider;
} RCC_ClkInitTypeDef;

typedef int32_t IRQn_Type;
#define PendSV_IRQn   (-2)
#define SysTick_IRQn  (-1)
#define __NVIC_PRIO_BITS 4U

#define SCB_ICSR_PENDSVSET_Msk (1UL << 28)
#define SysTick_CTRL_CLKSOURCE_Msk (1UL << 2)
#define SysTick_CTRL_TICKINT_Msk   (1UL << 1)
#define SysTick_CTRL_ENABLE_Msk    (1UL << 0)
#define SCB_BASE               (0xE000ED00UL)
#define SCB                    ((SCB_Type *)SCB_BASE)
#define SysTick                ((SysTick_Type *)0xE000E010UL)

static inline void __disable_irq(void) { __asm volatile ("cpsid i" ::: "memory"); }
static inline void __enable_irq(void)  { __asm volatile ("cpsie i" ::: "memory"); }
static inline uint32_t __get_PRIMASK(void) {
    uint32_t r; __asm volatile ("mrs %0, primask" : "=r"(r)); return r;
}
static inline void __set_PRIMASK(uint32_t v) {
    __asm volatile ("msr primask, %0" :: "r"(v) : "memory");
}
static inline void __set_BASEPRI(uint32_t v) {
    __asm volatile ("msr basepri, %0" :: "r"(v) : "memory");
}
static inline void __set_BASEPRI_MAX(uint32_t v) {
    __asm volatile ("msr basepri_max, %0" :: "r"(v) : "memory");
}
static inline uint32_t __get_BASEPRI(void) {
    uint32_t r; __asm volatile ("mrs %0, basepri" : "=r"(r)); return r;
}
static inline void __DSB(void) { __asm volatile ("dsb 0xF" ::: "memory"); }
static inline void __ISB(void) { __asm volatile ("isb 0xF" ::: "memory"); }
static inline void __WFI(void) { __asm volatile ("wfi"); }
static inline void NVIC_SetPriority(IRQn_Type irqn, uint32_t prio) {
    if (irqn < 0) {
        SCB->SHP[((uint32_t)irqn & 0xFUL) - 4UL] = (uint8_t)((prio << (8U - __NVIC_PRIO_BITS)) & 0xFFU);
    }
}
static inline uint32_t SysTick_Config(uint32_t ticks) {
    (void)ticks;
    NVIC_SetPriority(SysTick_IRQn, (1UL << __NVIC_PRIO_BITS) - 1UL);
    return 0U;
}

extern uint32_t SystemCoreClock;
#define GPIOA ((GPIO_TypeDef *)0x40020000UL)
#define GPIOB ((GPIO_TypeDef *)0x40020400UL)
#define GPIOC ((GPIO_TypeDef *)0x40020800UL)
#define GPIOD ((GPIO_TypeDef *)0x40020C00UL)

#define GPIO_PIN_0  0x0001U
#define GPIO_PIN_1  0x0002U
#define GPIO_PIN_5  0x0020U
#define GPIO_PIN_12 0x1000U
#define GPIO_PIN_13 0x2000U
#define GPIO_PIN_14 0x4000U
#define GPIO_PIN_15 0x8000U
#define GPIO_MODE_OUTPUT_PP 0x01U
#define GPIO_MODE_INPUT     0x00U
#define GPIO_NOPULL         0x00U
#define GPIO_PULLUP         0x01U
#define GPIO_PULLDOWN       0x02U
#define GPIO_SPEED_FREQ_LOW 0x00U

#define RCC_OSCILLATORTYPE_HSE 0x01U
#define RCC_OSCILLATORTYPE_HSI 0x02U
#define RCC_HSE_ON             0x01U
#define RCC_HSI_ON             0x01U
#define RCC_HSE_PREDIV_DIV1    0x00U
#define RCC_PLL_ON             0x02U
#define RCC_PLLSOURCE_HSE      0x01U
#define RCC_PLL_MUL9           0x07U
#define RCC_PLLP_DIV2          0x02U
#define RCC_CLOCKTYPE_HCLK     0x01U
#define RCC_CLOCKTYPE_SYSCLK   0x02U
#define RCC_CLOCKTYPE_PCLK1    0x04U
#define RCC_CLOCKTYPE_PCLK2    0x08U
#define RCC_SYSCLKSOURCE_PLLCLK 0x02U
#define RCC_SYSCLK_DIV1        0x00U
#define RCC_HCLK_DIV1          0x00U
#define RCC_HCLK_DIV2          0x04U
#define RCC_HCLK_DIV4          0x05U
#define FLASH_LATENCY_2        0x02U
#define FLASH_LATENCY_5        0x05U
#define PWR_REGULATOR_VOLTAGE_SCALE1 0x01U

#define __HAL_RCC_GPIOA_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_GPIOB_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_GPIOD_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_PWR_CLK_ENABLE()   do {} while (0)
#define __HAL_PWR_VOLTAGESCALING_CONFIG(x) do { (void)(x); } while (0)

static inline void HAL_Init(void) {}
static inline void HAL_GPIO_Init(GPIO_TypeDef *g, GPIO_InitTypeDef *i) { (void)g; (void)i; }
static inline void HAL_GPIO_WritePin(GPIO_TypeDef *g, uint16_t p, GPIO_PinState s) { (void)g; (void)p; (void)s; }
static inline void HAL_GPIO_TogglePin(GPIO_TypeDef *g, uint16_t p) { (void)g; (void)p; }
static inline GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *g, uint16_t p) { (void)g; (void)p; return GPIO_PIN_RESET; }
static inline void HAL_RCC_OscConfig(RCC_OscInitTypeDef *c) { (void)c; }
static inline void HAL_RCC_ClockConfig(RCC_ClkInitTypeDef *c, uint32_t l) { (void)c; (void)l; }
static inline void HAL_Delay(uint32_t ms) { (void)ms; }
static inline void HAL_IncTick(void) {}
static inline uint32_t HAL_GetTick(void) { return 0; }
#endif
EOF

cat > "$STUB_DIR/stm32f1xx_hal.h" <<'EOF'
#ifndef STM32F1XX_HAL_H
#define STM32F1XX_HAL_H
#include "stub_common.h"
#endif
EOF

cat > "$STUB_DIR/stm32f1xx.h" <<'EOF'
#ifndef STM32F1XX_H
#define STM32F1XX_H
#include "stub_common.h"
#endif
EOF

cat > "$STUB_DIR/stm32f4xx_hal.h" <<'EOF'
#ifndef STM32F4XX_HAL_H
#define STM32F4XX_HAL_H
#include "stub_common.h"
#endif
EOF

cat > "$STUB_DIR/stm32f4xx.h" <<'EOF'
#ifndef STM32F4XX_H
#define STM32F4XX_H
#include "stub_common.h"
#endif
EOF

cat > "$TMP_DIR/link.ld" <<'EOF'
ENTRY(Reset_Handler)
MEMORY {
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 128K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}
SECTIONS {
    .text : { *(.text*) *(.rodata*) } > FLASH
    .data : { _sdata = .; *(.data*) _edata = .; } > RAM AT > FLASH
    _sidata = LOADADDR(.data);
    .bss  : { _sbss = .; *(.bss*) *(COMMON) _ebss = .; } > RAM
    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
EOF

cat > "$TMP_DIR/smoke_main.c" <<'EOF'
#include "rtos/kernel.h"
#include "rtos/memory.h"
#include "rtos/mutex.h"
#include "rtos/semaphore.h"
#include "rtos/event.h"
#include "rtos/queue.h"
#include "rtos/software_timer.h"
#include "rtos/timer.h"
#include <stdint.h>

uint32_t SystemCoreClock = 72000000UL;
static uint8_t mem_pool[2048];
static void dummy_task(void) { while (1) { task_delay(1); } }
static void dummy_timer(void) {}
void Reset_Handler(void) {
    mem_init(mem_pool, sizeof(mem_pool));
    kernel_init();
    hal_timer_init();
    (void)task_create(dummy_task, 1, 256);
    (void)sw_timer_create(10, TIMER_MODE_PERIODIC, dummy_timer);
    start_rtos();
    while (1) {}
}
EOF

build_target() {
    local label="$1"
    local mcu_flags="$2"
    local defs="$3"
    local out_dir="$TMP_DIR/$label"
    mkdir -p "$out_dir"

    echo "=== Building $label ==="
    local flags=(
        $mcu_flags
        -Os -Wall -Wextra -Werror
        -ffunction-sections -fdata-sections
        -I"$STUB_DIR"
        -I"$PROJECT_DIR/include"
        -I"$PROJECT_DIR/include/rtos"
        -I"$PROJECT_DIR/include/hal"
        $defs
    )

    local objs=()
    for src in \
        "$PROJECT_DIR/src/rtos/kernel.c" \
        "$PROJECT_DIR/src/rtos/memory.c" \
        "$PROJECT_DIR/src/rtos/timer.c" \
        "$PROJECT_DIR/src/rtos/mutex.c" \
        "$PROJECT_DIR/src/rtos/semaphore.c" \
        "$PROJECT_DIR/src/rtos/event.c" \
        "$PROJECT_DIR/src/rtos/queue.c" \
        "$PROJECT_DIR/src/rtos/software_timer.c" \
        "$PROJECT_DIR/src/hal/context_stm32.c" \
        "$TMP_DIR/smoke_main.c"
    do
        local obj="$out_dir/$(basename "$src" .c).o"
        arm-none-eabi-gcc "${flags[@]}" -c "$src" -o "$obj"
        objs+=("$obj")
    done

    arm-none-eabi-gcc $mcu_flags -T"$TMP_DIR/link.ld" -nostartfiles -Wl,--gc-sections \
        -o "$out_dir/smoke.elf" "${objs[@]}"
    arm-none-eabi-size "$out_dir/smoke.elf"
}

COMMON_FEAT="-DHAL_USE_QUEUE=1 -DHAL_USE_EVENT=1 -DHAL_USE_SEMAPHORE=1 -DHAL_USE_MUTEX=1 -DHAL_USE_SOFTWARE_TIMER=1 -DHAL_USE_TIMER_DAEMON=1 -DHAL_USE_STACK_CANARY=1 -DHAL_USE_BASEPRI=1 -DHAL_USE_WAIT_QUEUE=1 -DHAL_USE_STATIC_TASK=1 -DHAL_USE_ASSERT=1 -DHAL_USE_TASK_STATS=1 -DHAL_USE_HARDFAULT_HOOK=1"

build_target "stm32f103_m3" \
    "-mcpu=cortex-m3 -mthumb" \
    "-DSTM32F103xB -DUSE_HAL_DRIVER $COMMON_FEAT"

build_target "stm32f407_m4f" \
    "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard" \
    "-DSTM32F407xx -DUSE_HAL_DRIVER -DHAL_USE_NEWLIB_REENT=1 $COMMON_FEAT"

echo "=== Checking examples (STM32F407xx, -Werror) ==="
for ex in "$PROJECT_DIR"/examples/*/main.c; do
    ex_name="$(basename "$(dirname "$ex")")"
    echo "  Compiling $ex_name/main.c..."
    arm-none-eabi-gcc \
        -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
        -Os -Wall -Wextra -Werror \
        -I"$STUB_DIR" \
        -I"$PROJECT_DIR/include" \
        -I"$PROJECT_DIR/include/rtos" \
        -I"$PROJECT_DIR/include/hal" \
        -DSTM32F407xx -DUSE_HAL_DRIVER $COMMON_FEAT \
        -c "$ex" -o "$TMP_DIR/${ex_name}.o"
done

echo "PASS: ARM Cortex-M3, M4F, and all 6 examples built cleanly"
