# 硬件闭环验证清单（Hardware Verification Checklist）

本文档如实区分 **已通过自动化/模拟器验证** 与 **仍需真实物理板卡执行** 的项目，供量产前签收使用。

## 1. 已完成验证（无需物理硬件）

- **Host 单元/集成测试（ASAN/UBSAN）**：`scripts/run_host_tests.sh`（默认 145 用例/761 断言；`WAIT_QUEUE=0/STATIC_TASK=0/STACK_CANARY=0` 裁剪 144/734；`HAL_USE_TIMER_DAEMON=1` 146/797）。Host 类型使用固定宽度 `uint32_t` 已验证 32-bit tick 回绕；`context_host.c` 仅模拟调度并校验 11B 栈帧，不等价于真实 8051 指令与寄存器切换。
- **静态分析与严格编译告警门禁**：`scripts/check_static_analysis.sh`（cppcheck `warning/performance/portability` + GCC `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wcast-qual -Wstrict-prototypes -Wmissing-prototypes -Werror` 检查生产源、`context_host.c` 及 `hal_gpio.h` 宏/内联函数）；另由 `scripts/check_8051_context_order.sh` 校验 SDCC/Keil/IAR 的 EA 清/恢复顺序。
- **Host 耐久压测**：`scripts/run_soak_test.sh`（50,000 ticks、32-bit tick 回绕、PI 继承/恢复、IPC 读写、软件定时器 daemon 精确触发、1000 次堆分配释放零泄漏；同时启用 `HAL_USE_ASSERT=1/HAL_USE_TASK_STATS=1` 并运行 ASAN/UBSAN）。
- **SDCC 8051 编译与体积门禁**：`scripts/check_sdcc_size.sh`（STC89C52RC，`8051_standard`: `6818 / 8192 B` Flash、`207 / 256 B` XRAM；`8051_stc89_prod` 纯静态量产配置: `2709 / 3584 B` Flash、`184 / 224 B` XRAM，含 3×48B 静态栈、真实 `WDT_CONTR` 与 `Idle Sleep`）。脚本会对 `8051_standard` 固件运行 uCsim 冒烟 5 项（加载固件、SP/Timer0/有效代码/GPIO 副作用，均作为硬性检查）；CI 设置 `REQUIRE_SIM=1` 确保缺少 `s51`（`sdcc-ucsim`）时门禁失败，显式 `agent-test.sh --sim` 缺少固件或 `s51` 同样失败。
- **ARM Cortex-M3 / M4F & 6 个示例编译门禁**：`scripts/check_stm32_build.sh`（`arm-none-eabi-gcc -Os -Wall -Wextra -Werror`，启用 `BASEPRI=1`、`NEWLIB_REENT=1`、`TIMER_DAEMON=1`、`ASSERT/TASK_STATS/HARDFAULT_HOOK=1`）。

### 未纳入仓库自动化的历史声明

以下结果在仓库中没有对应的 Pulse 工程/脚本或可复现日志，**未在仓库内可复现，不计入已完成自动化验证**：

- 声称的 Pulse 模拟器 `stc89c52rc` 2M 周期任务比例观察、100k 周期 WDT 故障注入复位、`PT1=1` 高优先级中断嵌套压测结果；
- 声称的 Pulse 模拟器 `stm32f103c8t6` 最高优先级启动与定时器 daemon 延迟分发结果。

需在真实板卡执行下方清单，或补充可复现的模拟器工程与日志后再签收。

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
- [ ] 明确所有业务任务仅在 `EA=1` 且在临界区外调用 `task_yield()`。
- [ ] 使用高频 Timer0 抢占压测验证协作切换/首任务启动的 `setb ea; ret` 退出顺序（中断只在完整恢复寄存器后响应）。

### D. 稳定性、异常与环境测试（全平台）
- [ ] **24 小时以上烤机（Soak Test）**：同时运行多任务、IPC、软件定时器 daemon 与高频外部中断，监控 `mem_available()`、`mem_get_stack_high_water()`、`kernel_get_total_switches()` 与复位计数。
- [ ] **看门狗（WDT）故障注入**：阻塞低/高优先级任务或模拟死锁，确认看门狗按预期复位系统。
- [ ] **掉电与欠压复位（BOR）**：连续上下电循环，确认冷启动/热启动状态干净。
- [ ] **EMC / ESD 与高低温**（视最终产品等级执行）。
