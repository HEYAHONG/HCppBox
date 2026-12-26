/***************************************************************
 * Name:      virtio_queue_notify.c
 * Purpose:   实现virtio队列通知分发
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"
#include <string.h>

void hs_common_virtio_device_queue_notify_locked(
        hs_common_virtio_device_t *dev, uint32_t raw)
{
    if(dev == NULL || !dev->flags.initialized)
    {
        return;
    }
    if(!hs_common_virtio_device_can_process_locked(dev) || dev->flags.resetting)
    {
        return;
    }
    hs_common_virtio_notify_data_t notify;
    memset(&notify, 0, sizeof(notify));
    if(dev->flags.legacy)
    {
        notify.vq_index = (uint16_t)(raw & 0xffffu);
        notify.next_off = 0;
        notify.next_wrap = 0;
    }
    else if(hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_NOTIFICATION_DATA))
    {
        hs_common_virtio_notify_data_decode(raw, &notify);
    }
    else
    {
        notify.vq_index = (uint16_t)(raw & 0xffffu);
        notify.next_off = 0;
        notify.next_wrap = 0;
    }
    uint32_t vq_index = notify.vq_index;
    if(vq_index >= dev->queue_count_max || vq_index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return;
    }
    hs_common_virtio_device_queue_refresh_locked(dev, vq_index);
    hs_common_virtio_queue_t *q = &dev->queues[vq_index];
    if(q->size_max == 0 || q->role == 0)
    {
        return;
    }
    if(!q->flags.ready || q->flags.broken || q->flags.resetting)
    {
        return;
    }
    if(!dev->flags.legacy && !dev->flags.features_ok)
    {
        return;
    }
    if(!dev->flags.legacy &&
       hs_common_virtio_device_feature_negotiated_locked(dev, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA) &&
       q->flags.packed && notify.next_off >= q->size)
    {
        return;
    }
    if(dev->ops != NULL && dev->ops->queue_notify != NULL)
    {
        hs_common_virtio_error_t err = dev->ops->queue_notify(dev->usr, vq_index, &notify);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_device_queue_error_locked(dev, q);
        }
    }
}
