/***************************************************************
 * Name:      virtio_mmio_v2.c
 * Purpose:   实现virtio MMIO Version 2
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio_v2.h"

void hs_common_virtio_mmio_v2_status_zero_locked(hs_common_virtio_mmio_t *mmio)
{
    hs_common_virtio_mmio_reset_sync_locked(mmio);
}

void hs_common_virtio_mmio_v2_queue_reset_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q)
{
    if(mmio == NULL || mmio->dev == NULL || q == NULL)
    {
        return;
    }
    hs_common_virtio_queue_reset_with_hook_locked(mmio->dev, q);
    hs_common_virtio_device_queues_refresh_locked(mmio->dev);
}
