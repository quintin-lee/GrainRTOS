# GrainRTOS（8051 RTOS）

## 构建 / 测试
- 8051 构建：`bash scripts/agent-build.sh`（完整日志 `.agent-logs/build.log`）
- Host 单测：`bash scripts/agent-test.sh`（完整日志 `.agent-logs/test.log`）
- 构建 + 单测 + 仿真：`bash scripts/agent-build.sh && bash scripts/agent-test.sh --sim`
- 需要完整输出时加 `--verbose`；不要直接跑 `pio run` / `run_host_tests.sh`。
- 任务切换验证：`bash scripts/verify_task_switch.sh`（低频，手动执行）
- 改完代码：先 `bash scripts/agent-test.sh`，再 `bash scripts/agent-build.sh`。

## 结构
- `include/rtos/*.h` + `src/rtos/*.c`：内核/调度/内存/互斥量/信号量/队列/事件/软定时器
- `include/hal/*.h` + `src/hal/*`：SDCC / Keil / IAR / STM32 / Host 移植层
- `test/`：Host 单测（`test_rtos.c` 仅 Host，8051 下会 `#error`）
- `examples/`：示例；`docs/`：文档；`scripts/`：构建/测试脚本

## 约束
- 8051 资源受限：避免大块动态内存、递归、浮点；注意 idata/xdata 与栈。
- 不要读/改 `.pio/`、`test/build/`、`*.o`、`*.hex`、`*.map`、`compile_commands.json`。
- 结构性问题先用 codebase-memory（`search_graph` / `get_code_snippet` / `trace_path`），再 grep，最后才读文件。
- 读文件用 offset/limit；构建日志用 `... 2>&1 | tail -40`，长日志先落盘再 grep。
