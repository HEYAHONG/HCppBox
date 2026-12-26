/***************************************************************
 * Name:      virtio_mmio_v3.c
 * Purpose:   实现virtio MMIO Version 3
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio_v3.h"

void hs_common_virtio_mmio_v3_status_zero_locked(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    if(mmio->dev->status != 0)
    {
        mmio->flags.reset_pending = 1;
        hs_common_virtio_device_begin_reset_locked(mmio->dev);
    }
    else
    {
        hs_common_virtio_mmio_reset_sync_locked(mmio);
    }
}

void hs_common_virtio_mmio_v3_queue_reset_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q)
{
    if(mmio == NULL || mmio->dev == NULL || q == NULL)
    {
        return;
    }
    if(q->flags.resetting)
    {
        return;
    }
    q->flags.resetting = 1;
    q->flags.ready = 0;
}

void hs_common_virtio_mmio_v3_process_pending_locked(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    if(mmio->flags.reset_pending)
    {
        hs_common_virtio_device_reset_locked(dev);
        hs_common_virtio_mmio_reset_state_locked(mmio);
        mmio->flags.reset_pending = 0;
        return;
    }
    bool any = false;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_queue_t *q = &dev->queues[i];
        if(q->flags.resetting)
        {
            any = true;
            hs_common_virtio_queue_reset_with_hook_locked(dev, q);
        }
    }
    if(any)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}
