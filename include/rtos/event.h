#ifndef EVENT_H
#define EVENT_H

#include "kernel.h"

// Wait result codes
#define WAIT_OK        HAL_OK
#define WAIT_TIMEOUT   HAL_TIMEOUT
#define WAIT_DELETED   HAL_NO_DATA

// Event flag group functions
void event_group_init(event_group_t HAL_XDATA * eg);
void event_group_set(event_group_t HAL_XDATA * eg, hal_u8 flags);
void event_group_clear(event_group_t HAL_XDATA * eg, hal_u8 flags);
hal_u8 event_group_wait(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all);
hal_u8 event_group_wait_timeout(event_group_t HAL_XDATA * eg, hal_u8 flags, hal_u8 wait_all, hal_tick_t timeout_ticks);

#endif
