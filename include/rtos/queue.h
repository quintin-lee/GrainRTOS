#ifndef QUEUE_H
#define QUEUE_H

#include "hal/hal.h"

// Message queue - optimized for power-of-2 sizes
typedef struct {
    hal_u8 HAL_XDATA * buffer;
    hal_u8 size_mask;
    hal_u8 front;
    hal_u8 rear;
    hal_u8 count;
    hal_u8 max_count;
} queue_t;

// Queue functions
void queue_init(queue_t HAL_XDATA * queue, hal_u8 HAL_XDATA * buffer, hal_u8 size);
hal_u8 queue_send(queue_t HAL_XDATA * queue, hal_u8 data);
hal_u8 queue_receive(queue_t HAL_XDATA * queue, hal_u8 * data);
hal_u8 queue_send_timeout(queue_t HAL_XDATA * queue, hal_u8 data, hal_tick_t timeout_ticks);
hal_u8 queue_receive_timeout(queue_t HAL_XDATA * queue, hal_u8 * data, hal_tick_t timeout_ticks);
hal_u8 queue_empty(queue_t HAL_XDATA * queue);
hal_u8 queue_full(queue_t HAL_XDATA * queue);
hal_u8 queue_count(queue_t HAL_XDATA * queue);

#endif
