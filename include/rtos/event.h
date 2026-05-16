#ifndef EVENT_H
#define EVENT_H

#include "kernel.h"

// Wait result codes
#define WAIT_OK        0
#define WAIT_TIMEOUT   1
#define WAIT_DELETED   2

// Event flag group functions
void event_group_init(event_group_t HAL_XDATA * eg);
void event_group_set(event_group_t HAL_XDATA * eg, unsigned char flags);
void event_group_clear(event_group_t HAL_XDATA * eg, unsigned char flags);
unsigned char event_group_wait(event_group_t HAL_XDATA * eg, unsigned char flags, unsigned char wait_all);
unsigned char event_group_wait_timeout(event_group_t HAL_XDATA * eg, unsigned char flags, unsigned char wait_all, unsigned char timeout_ticks);

#endif
