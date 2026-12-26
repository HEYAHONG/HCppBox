/***************************************************************
 * Name:      virtio_device_status.c
 * Purpose:   实现virtio设备状态机与复位
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"
#include <string.h>

uint8_t hs_common_virtio_device_status_get_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? dev->status : 0;
}

uint8_t hs_common_virtio_device_status_get(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_lock(dev);
    uint8_t v = hs_common_virtio_device_status_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return v;
}

static bool virtio_device_status_features_valid_locked(hs_common_virtio_device_t *dev)
{
    if(!hs_common_virtio_features_subset(&dev->guest_features, &dev->host_features))
    {
        return false;
    }
    if(!hs_common_virtio_feature_test(&dev->guest_features, HS_COMMON_VIRTIO_F_VERSION_1))
    {
        return false;
    }
    if(dev->ops != NULL && dev->ops->validate_features != NULL)
    {
        hs_common_virtio_error_t err = dev->ops->validate_features(dev->usr, dev,
                &dev->guest_features);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return false;
        }
    }
    return true;
}

hs_common_virtio_error_t hs_common_virtio_device_status_write_locked(
        hs_common_virtio_device_t *dev, uint8_t value)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(value == 0)
    {
        return hs_common_virtio_device_reset_locked(dev);
    }
    if(dev->flags.legacy)
    {
        uint8_t allowed = (uint8_t)(HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE |
                HS_COMMON_VIRTIO_STATUS_DRIVER |
                HS_COMMON_VIRTIO_STATUS_DRIVER_OK |
                HS_COMMON_VIRTIO_STATUS_FAILED);
        dev->status = (uint8_t)(dev->status | (value & allowed));
        dev->flags.features_ok = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    uint8_t old = dev->status;
    uint8_t req = (uint8_t)(value & HS_COMMON_VIRTIO_STATUS_VALID_MASK);
    bool new_features = ((req & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) != 0) &&
                        ((old & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    if(new_features)
    {
        if(!virtio_device_status_features_valid_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
        }
    }
    uint8_t add = (uint8_t)(req & (HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE |
                                   HS_COMMON_VIRTIO_STATUS_DRIVER |
                                   HS_COMMON_VIRTIO_STATUS_FEATURES_OK |
                                   HS_COMMON_VIRTIO_STATUS_FAILED));
    bool resume_requested = false;
    if(dev->flags.suspended && (req & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0)
    {
        resume_requested = true;
    }
    else if((req & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0)
    {
        add = (uint8_t)(add | HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    }
    dev->status = (uint8_t)(old | add);
    if(new_features)
    {
        dev->flags.features_ok = 1;
        if(dev->ops != NULL && dev->ops->features_commit != NULL)
        {
            dev->ops->features_commit(dev->usr, dev, false);
        }
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
    if(resume_requested)
    {
        dev->flags.resume_pending = 1;
    }
    bool suspend_negotiated = hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_SUSPEND);
    if(suspend_negotiated &&
       (old & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) != 0 &&
       (old & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0 &&
       (req & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0 &&
       !dev->flags.suspended && !dev->flags.suspend_pending &&
       !dev->flags.resume_pending)
    {
        dev->flags.suspend_pending = 1;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_status_write(
        hs_common_virtio_device_t *dev, uint8_t value)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_status_write_locked(dev, value);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_begin_reset_locked(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    dev->flags.resetting = 1;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_queue_t *q = &dev->queues[i];
        q->flags.ready = 0;
        q->flags.resetting = 0;
    }
    dev->isr = 0;
    dev->flags.irq_dirty = 1;
    dev->flags.suspended = 0;
    dev->flags.suspend_pending = 0;
    dev->flags.resume_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_begin_reset(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_begin_reset_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_reset_locked(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->ops != NULL && dev->ops->reset != NULL)
    {
        dev->ops->reset(dev->usr, dev, dev->flags.legacy != 0);
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_queue_t *q = &dev->queues[i];
        hs_common_virtio_queue_reset_full_locked(q);
        q->dev = dev;
        q->index = i;
        q->flags.legacy = (dev->transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1) ? 1u : 0u;
        q->flags.packed = 0;
    }
    hs_common_virtio_features_zero(&dev->guest_features);
    dev->flags.features_ok = 0;
    dev->isr = 0;
    dev->flags.resetting = 0;
    dev->flags.suspended = 0;
    dev->flags.suspend_pending = 0;
    dev->flags.resume_pending = 0;
    dev->flags.legacy = (dev->transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1) ? 1u : 0u;
    dev->flags.irq_dirty = 0;
    dev->config_generation++;
    hs_common_virtio_device_queues_refresh_locked(dev);
    dev->status = 0;
    dev->flags.irq_dirty = 1;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_reset(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_reset_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}
