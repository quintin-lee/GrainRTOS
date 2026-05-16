#include "kernel.h"
#include "rtos/queue.h"

// Initialize queue
void queue_init(queue_t HAL_XDATA * queue, unsigned char HAL_XDATA * buffer, unsigned char size) {
    queue->buffer = buffer;
    queue->size_mask = size - 1;
    queue->front = 0;
    queue->rear = 0;
    queue->count = 0;
    queue->max_count = size;
}

// Send data to queue
unsigned char queue_send(queue_t HAL_XDATA * queue, unsigned char data) {
    unsigned char result;

    ENTER_CRITICAL();
    if (queue->count >= queue->max_count) {
        result = 0;
    } else {
        queue->buffer[queue->rear & queue->size_mask] = data;
        queue->rear = (queue->rear + 1) & queue->size_mask;
        queue->count++;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

// Receive data from queue
unsigned char queue_receive(queue_t HAL_XDATA * queue, unsigned char * data) {
    unsigned char result;

    ENTER_CRITICAL();
    if (queue->count == 0) {
        result = 0;
    } else {
        *data = queue->buffer[queue->front & queue->size_mask];
        queue->front = (queue->front + 1) & queue->size_mask;
        queue->count--;
        result = 1;
    }
    EXIT_CRITICAL();

    return result;
}

// Send with timeout
unsigned char queue_send_timeout(queue_t HAL_XDATA * queue, unsigned char data, unsigned char timeout_ticks) {
    while (!queue_send(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

// Receive with timeout
unsigned char queue_receive_timeout(queue_t HAL_XDATA * queue, unsigned char * data, unsigned char timeout_ticks) {
    while (!queue_receive(queue, data)) {
        if (timeout_ticks == 0) return 0;
        task_delay(1);
        timeout_ticks--;
    }
    return 1;
}

// Check if queue is empty
unsigned char queue_empty(queue_t HAL_XDATA * queue) {
    return queue->count == 0;
}

// Check if queue is full
unsigned char queue_full(queue_t HAL_XDATA * queue) {
    return queue->count >= queue->max_count;
}

// Get queue count
unsigned char queue_count(queue_t HAL_XDATA * queue) {
    return queue->count;
}
