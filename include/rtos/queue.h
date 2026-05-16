#ifndef QUEUE_H
#define QUEUE_H

#include "hal/hal.h"

// Message queue - optimized for power-of-2 sizes
typedef struct {
    unsigned char HAL_XDATA * buffer;
    unsigned char size_mask;
    unsigned char front;
    unsigned char rear;
    unsigned char count;
    unsigned char max_count;
} queue_t;

// Queue functions
void queue_init(queue_t HAL_XDATA * queue, unsigned char HAL_XDATA * buffer, unsigned char size);
unsigned char queue_send(queue_t HAL_XDATA * queue, unsigned char data);
unsigned char queue_receive(queue_t HAL_XDATA * queue, unsigned char * data);
unsigned char queue_send_timeout(queue_t HAL_XDATA * queue, unsigned char data, unsigned char timeout_ticks);
unsigned char queue_receive_timeout(queue_t HAL_XDATA * queue, unsigned char * data, unsigned char timeout_ticks);
unsigned char queue_empty(queue_t HAL_XDATA * queue);
unsigned char queue_full(queue_t HAL_XDATA * queue);
unsigned char queue_count(queue_t HAL_XDATA * queue);

#endif
