# GrainRTOS 文档

## 文档索引

| 文档 | 说明 |
|------|------|
| [快速开始](quick-start.md) | 环境搭建、构建、运行示例 |
| [配置系统](kconfig.md) | TUI 菜单、预设配置、自定义配置 |
| [架构设计](architecture.md) | 系统架构、模块设计、内存布局 |
| [API 参考](api-reference.md) | 完整的 API 函数参考 |
| [移植指南](porting.md) | 移植到新芯片/编译器的指南 |

## 项目结构

```
├── include/
│   ├── rtos.h              # 伞形头文件（应用层入口）
│   ├── rtos/               # RTOS 模块头文件
│   │   ├── kernel.h        # 核心内核
│   │   ├── timer.h         # 系统节拍
│   │   ├── memory.h        # 内存管理
│   │   ├── queue.h         # 消息队列
│   │   ├── event.h         # 事件标志组
│   │   ├── semaphore.h     # 信号量
│   │   ├── mutex.h         # 互斥量 (带优先级继承)
│   │   └── software_timer.h # 软件定时器
│   └── hal/                # 硬件抽象层
│       ├── hal.h           # HAL 主接口
│       ├── hal_config.h    # 集中配置
│       ├── hal_types.h     # 统一类型定义
│       ├── hal_gpio.h      # GPIO 操作宏
│       ├── hal_sdcc_8051.h # SDCC 实现
│       ├── hal_keil_8051.h # Keil 实现
│       ├── hal_stm32.h     # STM32 实现
│       └── hal_host.h      # Host/x86 测试实现
├── src/
│   ├── main.c              # 应用入口
│   ├── hal/                # HAL 实现 (芯片相关)
│   │   ├── context_sdcc_8051.c  # 8051 上下文切换
│   │   └── context_stm32.c      # STM32 上下文切换
│   └── rtos/               # RTOS 模块实现 (芯片无关)
│       ├── kernel.c
│       ├── timer.c
│       ├── memory.c
│       ├── mutex.c
│       ├── software_timer.c
│       ├── queue.c
│       ├── event.c
│       └── semaphore.c
├── configs/                # 预设配置文件
│   ├── 8051_*.conf         # 8051 平台预设
│   └── stm32_*.conf        # STM32 平台预设
├── scripts/
│   ├── kconfig.sh          # TUI/CLI 配置工具
│   ├── build_and_simulate.sh   # 构建+模拟
│   ├── verify_simulation.sh    # 模拟验证
│   ├── verify_task_switch.sh   # 任务切换验证
│   └── run_host_tests.sh       # Host-based 单元测试
├── docs/                   # 文档
├── examples/               # 示例代码
├── lib/                    # 外部库
├── test/                   # 测试代码
│   ├── test_rtos.c         # 单元测试用例 (40 cases)
│   ├── test_integration.c  # 集成测试用例 (14 cases)
│   ├── test_runner.h/c     # 测试框架
│   ├── task_runner.h/c     # 真实任务执行引擎 (setjmp/longjmp)
│   └── host_stubs.c        # Host 模拟实现
└── platformio.ini          # 构建配置
```

## 快速导航

- **新用户**: 从 [快速开始](quick-start.md) 开始
- **配置系统**: 阅读 [配置系统](kconfig.md) 了解 TUI 菜单和预设
- **开发者**: 阅读 [架构设计](architecture.md) 了解系统
- **API 查询**: 查阅 [API 参考](api-reference.md)
- **移植工作**: 参考 [移植指南](porting.md)
