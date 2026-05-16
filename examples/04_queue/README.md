# Example 04: Message Queue

## 概述

本示例演示消息队列的使用，展示经典的生产者/消费者模式。

## 演示内容

- 队列初始化 (`queue_init`)
- 生产者/消费者模式
- 队列满/空条件处理
- 循环缓冲区 FIFO 行为

## 需要启用的模块

在 `hal_config.h` 中确认以下配置:

```c
#define HAL_USE_QUEUE  1  // 必须启用
```

同时在 `platformio.ini` 的 `build_src_filter` 中移除 `-<rtos/queue.c>` 排除项。

## 构建说明

1. 将 `examples/04_queue/main.c` 复制为项目根目录的 `src/main.c`:
   ```bash
   cp examples/04_queue/main.c src/main.c
   ```

2. 确保 `platformio.ini` 包含 queue.c:
   ```ini
   build_src_filter =
     +<*>
     -<rtos/event.c>
     -<rtos/semaphore.c>
     -<rtos/software_timer.c>
   ```

3. 编译:
   ```bash
   pio run
   ```

## 预期行为

- **生产者任务** (高优先级): 每 20ms 向队列发送递增计数值
- **消费者任务** (普通优先级): 每 10ms 从队列接收数据并输出到 P2 端口

生产者每 20ms 产生一个数据，消费者每 10ms 消费一个数据，因此消费者能够及时处理所有数据。P2 端口显示接收到的数据值。

## 代码结构

```
msg_queue (8 字节循环缓冲区)

task_producer (HAL_PRIORITY_HIGH)
  ├── 检查 !queue_full()
  ├── queue_send(count)
  ├── count++
  └── task_delay(20)

task_consumer (HAL_PRIORITY_NORMAL)
  ├── 检查 !queue_empty()
  ├── queue_receive(&data)
  ├── P2 = data
  └── task_delay(10)
```

## 注意事项

- 队列缓冲区大小必须为 2 的幂 (2, 4, 8, 16...)，以优化索引计算
- 本示例使用非阻塞方式 (`queue_full`/`queue_empty` 检查)
- 如需阻塞等待，可使用 `queue_send_timeout()` / `queue_receive_timeout()`
