/*
 * RTOS基本使用示例
 *
 * 此示例演示了RTOS的主要功能：
 * 1. 多任务创建与调度
 * 2. 任务间通过消息队列通信
 * 3. 内存管理使用
 */

#include <8052.h>
#include "rtos.h"

// 定义栈大小和内存池
#define TASK_STACK_SIZE 128
#define MEM_POOL_SIZE 512

// 任务栈
unsigned char task1_stack[TASK_STACK_SIZE];
unsigned char task2_stack[TASK_STACK_SIZE];
unsigned char task3_stack[TASK_STACK_SIZE];

// 内存池
unsigned char mem_pool[MEM_POOL_SIZE];

// 消息队列
unsigned char queue_buf[16];
queue_t my_queue;

// 任务函数声明
void led_task(void);
void sender_task(void);
void receiver_task(void);

// LED闪烁任务（协作式调度：每次调用执行一次操作后返回）
void led_task(void) {
    static bit led_on = 0;

    P1_0 = led_on ? 1 : 0;
    led_on = !led_on;

    task_delay(100);
}

// 消息发送任务
void sender_task(void) {
    static unsigned char counter = 0;

    queue_send(&my_queue, counter++);

    task_delay(200);
}

// 消息接收任务
void receiver_task(void) {
    unsigned char received_data;

    if (queue_receive(&my_queue, &received_data)) {
        P2 = received_data;
    }

    task_delay(50);
}

// 主函数
void main(void) {
    rtos_init();
    mem_init(mem_pool, MEM_POOL_SIZE);
    queue_init(&my_queue, queue_buf, sizeof(queue_buf));

    task_create(led_task, PRIORITY_HIGH, TASK_STACK_SIZE);
    task_create(sender_task, PRIORITY_NORMAL, TASK_STACK_SIZE);
    task_create(receiver_task, PRIORITY_NORMAL, TASK_STACK_SIZE);

    start_rtos();

    while (1);
}