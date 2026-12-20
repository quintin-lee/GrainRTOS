# GrainRTOS Examples

Each directory contains a standalone example demonstrating a specific GrainRTOS feature.

## How to Use

1. Copy the example's `main.c` to `src/main.c` in the project root.
2. Enable required modules in `include/hal/hal_config.h`.
3. Update `platformio.ini` `build_src_filter` to include required source files.
4. Build and flash: `pio run -e <your_board> --target upload`

## Examples

| Example | Description | Required Modules |
|---------|-------------|------------------|
| `01_basic_task` | Basic task creation and scheduling | Core (kernel, timer, memory) |
| `02_mutex` | Mutex with priority inheritance | Core + Mutex |
| `03_software_timer` | One-shot and periodic timers | Core + Software Timer |
| `04_queue` | Message queue (producer/consumer) | Core + Queue |
| `05_event_group` | Event flag synchronization | Core + Event |
| `06_semaphore` | Counting semaphore | Core + Semaphore |

## Multi-Platform Support

All examples support both 8051 (STC89C52RC) and STM32 (Cortex-M) platforms.
The code uses conditional compilation to adapt to each platform:

```c
#if defined(__SDCC) || defined(SDCC)
    // 8051 specific code
#elif defined(__GNUC__) || defined(__ARMCC_VERSION)
    // STM32 specific code
#endif
```
