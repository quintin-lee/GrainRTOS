#ifndef QUEUE_H
#define QUEUE_H

#include <8052.h>

// Message queue - optimized for power-of-2 sizes
typedef struct {
    unsigned char __xdata * buffer;
    unsigned char size_mask;
    unsigned char front;
    unsigned char rear;
    unsigned char count;
    unsigned char max_count;
} queue_t;

// Queue functions
void queue_init(queue_t __xdata * queue, unsigned char __xdata * buffer, unsigned char size);
unsigned char queue_send(queue_t __xdata * queue, unsigned char data);
unsigned char queue_receive(queue_t __xdata * queue, unsigned char * data);
unsigned char queue_send_timeout(queue_t __xdata * queue, unsigned char data, unsigned char timeout_ticks);
unsigned char queue_receive_timeout(queue_t __xdata * queue, unsigned char * data, unsigned char timeout_ticks);
unsigned char queue_empty(queue_t __xdata * queue);
unsigned char queue_full(queue_t __xdata * queue);
unsigned char queue_count(queue_t __xdata * queue);

#endif
