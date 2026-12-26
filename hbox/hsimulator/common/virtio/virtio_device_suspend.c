/***************************************************************
 * Name:      virtio_device_suspend.c
 * Purpose:   实现virtio设备挂起与恢复及loop轮询
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"

bool hs_common_virtio_device_suspended_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.suspended != 0;
}

bool hs_common_virtio_device_suspend_pending_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.suspend_pending != 0;
}

bool hs_common_virtio_device_resume_pending_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.resume_pending != 0;
}

bool hs_common_virtio_device_resetting_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.resetting != 0;
}

bool hs_common_virtio_device_config_update_allowed_locked(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL || !dev->flags.initialized)
    {
        return false;
    }
    return dev->flags.resetting == 0 && dev->flags.suspended == 0 &&
           dev->flags.suspend_pending == 0 && dev->flags.resume_pending == 0;
}

bool hs_common_virtio_device_suspended(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_suspended_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_suspend_pending(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_suspend_pending_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_resume_pending(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_resume_pending_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_resetting(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_resetting_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_config_update_allowed(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_config_update_allowed_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

static bool virtio_device_queues_idle_locked(const hs_common_virtio_device_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        if(dev->queues[i].inuse != 0)
        {
            return false;
        }
    }
    return true;
}

hs_common_virtio_error_t hs_common_virtio_device_loop_locked(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->flags.resetting)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    bool drain = dev->flags.suspend_pending != 0;
    if((active || drain) && dev->ops != NULL && dev->ops->loop != NULL)
    {
        hs_common_virtio_error_t err = dev->ops->loop(dev->usr, dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_device_needs_reset_locked(dev);
            first_err = err;
        }
    }
    if(dev->flags.suspend_pending)
    {
        hs_common_virtio_suspend_result_t res = HS_COMMON_VIRTIO_SUSPEND_PENDING;
        if(dev->ops != NULL && dev->ops->suspend_ready != NULL)
        {
            res = dev->ops->suspend_ready(dev->usr, dev, true);
        }
        else if(virtio_device_queues_idle_locked(dev))
        {
            res = HS_COMMON_VIRTIO_SUSPEND_READY;
        }
        if(res == HS_COMMON_VIRTIO_SUSPEND_READY)
        {
            dev->status = (uint8_t)((dev->status | HS_COMMON_VIRTIO_STATUS_SUSPEND) &
                    ~HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
            dev->flags.suspended = 1;
            dev->flags.suspend_pending = 0;
        }
        else if(res == HS_COMMON_VIRTIO_SUSPEND_FAILED)
        {
            dev->flags.suspend_pending = 0;
            hs_common_virtio_device_needs_reset_locked(dev);
            if(first_err == HS_COMMON_VIRTIO_OK)
            {
                first_err = HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
    }
    else if(dev->flags.resume_pending)
    {
        hs_common_virtio_suspend_result_t res = HS_COMMON_VIRTIO_SUSPEND_PENDING;
        if(dev->ops != NULL && dev->ops->suspend_ready != NULL)
        {
            res = dev->ops->suspend_ready(dev->usr, dev, false);
        }
        else if(virtio_device_queues_idle_locked(dev))
        {
            res = HS_COMMON_VIRTIO_SUSPEND_READY;
        }
        if(res == HS_COMMON_VIRTIO_SUSPEND_READY)
        {
            dev->status = (uint8_t)((dev->status & ~HS_COMMON_VIRTIO_STATUS_SUSPEND) |
                    HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
            dev->flags.suspended = 0;
            dev->flags.resume_pending = 0;
        }
        else if(res == HS_COMMON_VIRTIO_SUSPEND_FAILED)
        {
            dev->flags.resume_pending = 0;
            hs_common_virtio_device_needs_reset_locked(dev);
            if(first_err == HS_COMMON_VIRTIO_OK)
            {
                first_err = HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
    }
    return first_err;
}

hs_common_virtio_error_t hs_common_virtio_device_loop(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_loop_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}
