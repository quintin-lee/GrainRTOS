# 硬件闭环验证清单（Hardware Verification Checklist）

本文档如实区分 **已通过自动化/模拟器验证** 与 **仍需真实物理板卡执行** 的项目，供量产前签收使用。

## 1. 已完成验证（无需物理硬件）

- **Host 单元测试（ASAN/UBSAN）**：`scripts/run_host_tests.sh`（默认、`WAIT_QUEUE=0/STATIC_TASK=0/STACK_CANARY=0`、`HAL_USE_TIMER_DAEMON=1`、`HAL_USE_ASSERT=1/HAL_USE_TASK_STATS=1`）。
- **Host 耐久压测**：`scripts/run_soak_test.sh`（50,000 ticks、32-bit tick 回绕、PI 继承/恢复、IPC 读写、软件定时器 daemon 精确触发、1000 次堆分配释放零泄漏）。
- **SDCC 8051 编译与体积门禁**：`scripts/check_sdcc_size.sh`（STC89C52RC，`8051_standard`: `6238 / 8192 B` Flash、`208 / 256 B` XRAM；`8051_stc89_prod` 纯静态量产配置: `2639 / 8192 B` Flash、`184 / 256 B` XRAM，含 3×48B 静态栈、真实 `WDT_CONTR` 与 `Idle Sleep`）。
- **ARM Cortex-M3 / M4F & 6 个示例编译门禁**：`scripts/check_stm32_build.sh`（`arm-none-eabi-gcc -Os -Wall -Wextra -Werror`，启用 `BASEPRI=1`、`NEWLIB_REENT=1`、`TIMER_DAEMON=1`、`ASSERT/TASK_STATS/HARDFAULT_HOOK=1`）。
- **Pulse 模拟器验证**：
  - `stc89c52rc`（`8051_stc89_prod`）：
    - 正常运行（2M 周期）：3 个静态任务（48B 栈）+ `WDT_CONTR`（`0x25`）三任务心跳聚合喂狗 + `Idle Sleep`，无复位且 1:2:3 延时比例准确（`P1=0x6C`, `P2=0x36`, `P3=0x24`, `P0=0x24`）。
    - WDT 故障注入（100k 周期）：单任务停止心跳死循环后触发真实硬件看门狗复位，重启后 `hal_wdt_was_reset()` 命中（`WDT_CONTR=0x80`）。
    - 高优先级中断嵌套压测（1.5M 周期，`PT1=1` Timer1 抢占低优先级 Timer0 切栈）：`timer0_isr` 切栈期关中断 + `setb ea; reti` 原子退出，3 个任务栈金丝雀全完好（`P3=0xF0`）。
  - `stm32f103c8t6`（`BASEPRI=1`、`WAIT_QUEUE=1`、`STATIC_TASK=1`、`TIMER_DAEMON=1`）：验证最高优先级启动与定时器 daemon 延迟分发。

## 2. 待执行真机验证（量产前必须完成）

### A. STM32F103C8T6（Cortex-M3 + 真实 STM32CubeF1 SDK）
- [ ] 使用真实 STM32CubeF1 HAL 工程链接并烧录 `examples/01..06`。
- [ ] 验证 `HAL_USE_BASEPRI=1` 下高优先级外设中断（优先级高于 `HAL_SYSTICK_PRIORITY`）不被临界区屏蔽，且低优先级中断安全调用 `FromISR`/IPC 通知。
- [ ] 测量 `SysTick` 响应延迟、上下文切换耗时（周期数/µs）和最坏中断关断时间。
- [ ] 启用 `HAL_USE_HARDFAULT_HOOK=1` 并故意触发非法访问，确认 `hal_hardfault_hook()` 捕获正确的 `PC`/`LR`/`EXC_RETURN`。

### B. STM32F407VET6（Cortex-M4F + 真实 STM32CubeF4 SDK）
- [ ] 创建至少 2 个执行浮点运算（触发 lazy stacking）的任务 + 1 个纯整数任务，高频抢占切换并校验 `s0-s31` 与 `FPSCR` 无串扰。
- [ ] 启用 `HAL_USE_NEWLIB_REENT=1`，多任务并发调用 `snprintf`/`strtol`/`errno` 等函数，验证 `_impure_ptr` 切换正确。
- [ ] 使用 DWT CYCCNT 基准测试 FPU 与非 FPU 任务的切换周期数。

### C. STC89C52RC（8051 真机）
- [ ] 在真实晶振（11.0592 MHz）下用逻辑分析仪/示波器确认 `Timer0` 实际 Tick 周期误差。
- [ ] 验证低功耗 `HAL_USE_IDLE_SLEEP=1` 唤醒与栈溢出 hook（`hal_stack_overflow_hook()`）。
- [ ] 明确所有业务任务仅在 `EA=1` 临界区外调用 `task_yield()`（`hal_yield_ea` 为单全局）。

### D. 稳定性、异常与环境测试（全平台）
- [ ] **24 小时以上烤机（Soak Test）**：同时运行多任务、IPC、软件定时器 daemon 与高频外部中断，监控 `mem_available()`、`mem_get_stack_high_water()`、`kernel_get_total_switches()` 与复位计数。
- [ ] **看门狗（WDT）故障注入**：阻塞低/高优先级任务或模拟死锁，确认看门狗按预期复位系统。
- [ ] **掉电与欠压复位（BOR）**：连续上下电循环，确认冷启动/热启动状态干净。
- [ ] **EMC / ESD 与高低温**（视最终产品等级执行）。
