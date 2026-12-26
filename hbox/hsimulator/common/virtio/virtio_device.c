/***************************************************************
 * Name:      virtio_device.c
 * Purpose:   实现virtio设备基类生命周期与队列管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"
#include <string.h>

size_t hs_common_virtio_device_get_size(void)
{
    return sizeof(hs_common_virtio_device_t);
}

void hs_common_virtio_device_lock(hs_common_virtio_device_t *dev)
{
    if(dev != NULL && dev->lock.lock != NULL)
    {
        dev->lock.lock(dev->lock.usr);
    }
}

void hs_common_virtio_device_unlock(hs_common_virtio_device_t *dev)
{
    if(dev != NULL && dev->lock.unlock != NULL)
    {
        dev->lock.unlock(dev->lock.usr);
    }
}

static bool virtio_device_shm_table_valid(const hs_common_virtio_device_ops_t *ops)
{
    if(ops == NULL)
    {
        return false;
    }
    if(ops->get_shm_region != NULL || ops->shm_count == 0)
    {
        return true;
    }
    if(ops->shm_regions == NULL)
    {
        return false;
    }
    for(uint32_t i = 0; i < ops->shm_count; i++)
    {
        const hs_common_virtio_shm_region_t *r = &ops->shm_regions[i];
        if(r->id == 0xffffffffu || r->length == 0 ||
           !hs_common_virtio_range_valid(r->base, r->length))
        {
            return false;
        }
        for(uint32_t j = 0; j < i; j++)
        {
            if(ops->shm_regions[j].id == r->id)
            {
                return false;
            }
        }
    }
    return true;
}

hs_common_virtio_error_t hs_common_virtio_device_init(hs_common_virtio_device_t *dev,
        const hs_common_virtio_device_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->ops == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_device_ops_t *ops = cfg->ops;
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t version = cfg->transport_version;
    if(version != HS_COMMON_VIRTIO_MMIO_VERSION_1 &&
       version != HS_COMMON_VIRTIO_MMIO_VERSION_2 &&
       version != HS_COMMON_VIRTIO_MMIO_VERSION_3)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(ops->supported_versions == 0 ||
       (ops->supported_versions & HS_COMMON_VIRTIO_MMIO_VERSION_MASK(version)) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED;
    }
    if(ops->queue_count_max > HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(ops->queue_size_max_get == NULL && ops->queue_count_max > 0)
    {
        if(ops->queue_max_sizes == NULL)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        for(uint32_t i = 0; i < ops->queue_count_max; i++)
        {
            if(ops->queue_max_sizes[i] > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
    }
    if(!virtio_device_shm_table_valid(ops))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->ops = ops;
    dev->usr = cfg->usr;
    dev->mem = cfg->mem;
    dev->lock = cfg->lock;
    dev->irq = cfg->irq;
    dev->irq_usr = cfg->irq_usr;
    dev->transport_version = version;
    dev->device_id = ops->device_id;
    dev->vendor_id = ops->vendor_id;
    dev->config_size_max = ops->config_size_max;
    dev->queue_count_max = ops->queue_count_max;
    dev->flags.legacy = (version == HS_COMMON_VIRTIO_MMIO_VERSION_1) ? 1u : 0u;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_queue_t *q = &dev->queues[i];
        q->dev = dev;
        q->index = i;
        q->flags.legacy = dev->flags.legacy;
        q->avail_wrap = 1;
        q->used_wrap = 1;
    }
    if(ops->init != NULL)
    {
        hs_common_virtio_error_t err = ops->init(cfg->usr);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            memset(dev, 0, sizeof(*dev));
            return err;
        }
        dev->flags.ops_init_called = 1;
    }
    hs_common_virtio_error_t err = hs_common_virtio_device_features_calc_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        if(dev->flags.ops_init_called && ops->deinit != NULL)
        {
            ops->deinit(cfg->usr);
        }
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.initialized = 1;
    hs_common_virtio_device_queues_refresh_locked(dev);
    dev->config_generation = 0;
    dev->status = 0;
    dev->isr = 0;
    dev->flags.features_ok = 0;
    dev->flags.resetting = 0;
    dev->flags.suspended = 0;
    dev->flags.suspend_pending = 0;
    dev->flags.resume_pending = 0;
    dev->flags.irq_line = 0;
    dev->flags.irq_dirty = 0;
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_device_deinit(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(!dev->flags.initialized)
    {
        memset(dev, 0, sizeof(*dev));
        return;
    }
    dev->flags.initialized = 0;
    const hs_common_virtio_device_ops_t *ops = dev->ops;
    void *usr = dev->usr;
    bool call_deinit = (dev->flags.ops_init_called != 0);
    dev->flags.ops_init_called = 0;
    if(call_deinit && ops != NULL && ops->deinit != NULL)
    {
        ops->deinit(usr);
    }
    memset(dev, 0, sizeof(*dev));
}

void hs_common_virtio_device_queues_refresh_locked(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_device_queue_refresh_locked(dev, i);
    }
}

void hs_common_virtio_device_queue_refresh_locked(
        hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL || index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return;
    }
    hs_common_virtio_queue_t *q = &dev->queues[index];
    q->dev = dev;
    q->index = index;
    uint32_t size = 0;
    uint32_t role = 0;
    if(index < dev->queue_count_max && dev->ops != NULL)
    {
        if(dev->ops->queue_size_max_get != NULL)
        {
            size = dev->ops->queue_size_max_get(dev->usr, dev, index);
        }
        else if(dev->ops->queue_max_sizes != NULL)
        {
            size = dev->ops->queue_max_sizes[index];
        }
        if(size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
        {
            size = HS_COMMON_VIRTIO_QUEUE_SIZE_MAX;
        }
        if(dev->ops->queue_role_get != NULL)
        {
            role = dev->ops->queue_role_get(dev->usr, dev, index);
        }
        else
        {
            role = (size > 0) ? HS_COMMON_VIRTIO_QUEUE_ROLE_DEFAULT : HS_COMMON_VIRTIO_QUEUE_ROLE_NONE;
        }
        if(size == 0 || role == 0)
        {
            size = 0;
            role = 0;
        }
    }
    if((size == 0 || role == 0) && q->flags.ready)
    {
        hs_common_virtio_queue_reset_state_locked(q);
    }
    q->size_max = size;
    q->role = role;
    q->flags.legacy = dev->flags.legacy ? 1u : 0u;
    bool packed = (!dev->flags.legacy) &&
                  hs_common_virtio_device_feature_negotiated_locked(dev,
                          HS_COMMON_VIRTIO_F_RING_PACKED);
    q->flags.packed = packed ? 1u : 0u;
}

void hs_common_virtio_device_queues_refresh(hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queues_refresh_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
}

void hs_common_virtio_device_queue_refresh(hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    hs_common_virtio_device_unlock_and_flush(dev);
}

hs_common_virtio_queue_t *hs_common_virtio_device_queue_get_locked(
        hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL || index >= dev->queue_count_max || index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return NULL;
    }
    return &dev->queues[index];
}

hs_common_virtio_queue_t *hs_common_virtio_device_queue_get(
        hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL)
    {
        return NULL;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(dev, index);
    hs_common_virtio_device_unlock_and_flush(dev);
    return q;
}

uint32_t hs_common_virtio_device_queue_size_max_locked(
        hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL || index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return 0;
    }
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    return dev->queues[index].size_max;
}

uint32_t hs_common_virtio_device_queue_role_locked(
        const hs_common_virtio_device_t *dev, uint32_t index)
{
    if(dev == NULL || index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return 0;
    }
    hs_common_virtio_device_queue_refresh_locked((hs_common_virtio_device_t *)dev, index);
    return dev->queues[index].role;
}

bool hs_common_virtio_device_can_process_locked(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL || !dev->flags.initialized)
    {
        return false;
    }
    if(dev->flags.resetting || dev->flags.suspended ||
       dev->flags.suspend_pending || dev->flags.resume_pending)
    {
        return false;
    }
    if((dev->status & (HS_COMMON_VIRTIO_STATUS_FAILED |
                       HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET)) != 0)
    {
        return false;
    }
    if(dev->flags.legacy)
    {
        return true;
    }
    if(!dev->flags.features_ok)
    {
        return false;
    }
    return (dev->status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0;
}
