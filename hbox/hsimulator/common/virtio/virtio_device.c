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
        dev->lock.lock(&dev->lock);
    }
}

void hs_common_virtio_device_unlock(hs_common_virtio_device_t *dev)
{
    if(dev != NULL && dev->lock.unlock != NULL)
    {
        dev->lock.unlock(&dev->lock);
    }
}

static bool hs_common_virtio_device_shm_table_valid(const hs_common_virtio_device_ops_t *ops)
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
    if(!hs_common_virtio_device_shm_table_valid(ops))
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
        hs_common_virtio_error_t err = ops->init(dev);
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
            ops->deinit(dev);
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
    bool call_deinit = (dev->flags.ops_init_called != 0);
    dev->flags.ops_init_called = 0;
    if(call_deinit && ops != NULL && ops->deinit != NULL)
    {
        ops->deinit(dev);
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
            size = dev->ops->queue_size_max_get(dev, index);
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
            role = dev->ops->queue_role_get(dev, index);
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

void hs_common_virtio_lock_init(hs_common_virtio_lock_t *lock)
{
    if(lock == NULL)
    {
        return;
    }
    memset(lock, 0, sizeof(*lock));
}

void hs_common_virtio_lock_set_callbacks(hs_common_virtio_lock_t *lock,
        void (*lock_cb)(hs_common_virtio_lock_t *lock),
        void (*unlock_cb)(hs_common_virtio_lock_t *lock), void *usr)
{
    if(lock == NULL)
    {
        return;
    }
    lock->lock = lock_cb;
    lock->unlock = unlock_cb;
    lock->usr = usr;
}

void hs_common_virtio_lock_get_callbacks(const hs_common_virtio_lock_t *lock,
        void (**lock_cb)(hs_common_virtio_lock_t *lock),
        void (**unlock_cb)(hs_common_virtio_lock_t *lock))
{
    if(lock_cb != NULL)
    {
        *lock_cb = lock != NULL ? lock->lock : NULL;
    }
    if(unlock_cb != NULL)
    {
        *unlock_cb = lock != NULL ? lock->unlock : NULL;
    }
}

void *hs_common_virtio_lock_get_usr(const hs_common_virtio_lock_t *lock)
{
    return lock != NULL ? lock->usr : NULL;
}

void hs_common_virtio_shm_region_init(hs_common_virtio_shm_region_t *region)
{
    if(region == NULL)
    {
        return;
    }
    memset(region, 0, sizeof(*region));
}

void hs_common_virtio_shm_region_set(hs_common_virtio_shm_region_t *region,
        uint32_t id, uint64_t base, uint64_t length)
{
    if(region == NULL)
    {
        return;
    }
    region->id = id;
    region->base = base;
    region->length = length;
}

void hs_common_virtio_shm_region_get(const hs_common_virtio_shm_region_t *region,
        uint32_t *id, uint64_t *base, uint64_t *length)
{
    if(id != NULL)
    {
        *id = region != NULL ? region->id : 0;
    }
    if(base != NULL)
    {
        *base = region != NULL ? region->base : 0;
    }
    if(length != NULL)
    {
        *length = region != NULL ? region->length : 0;
    }
}

void hs_common_virtio_device_ops_init(hs_common_virtio_device_ops_t *ops)
{
    if(ops == NULL)
    {
        return;
    }
    memset(ops, 0, sizeof(*ops));
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
}

void hs_common_virtio_device_ops_set_identity(hs_common_virtio_device_ops_t *ops,
        uint8_t device_id, uint32_t vendor_id, uint32_t supported_versions)
{
    if(ops == NULL)
    {
        return;
    }
    ops->device_id = device_id;
    ops->vendor_id = vendor_id;
    ops->supported_versions = supported_versions;
}

void hs_common_virtio_device_ops_get_identity(const hs_common_virtio_device_ops_t *ops,
        uint8_t *device_id, uint32_t *vendor_id, uint32_t *supported_versions)
{
    if(device_id != NULL)
    {
        *device_id = ops != NULL ? ops->device_id : 0;
    }
    if(vendor_id != NULL)
    {
        *vendor_id = ops != NULL ? ops->vendor_id : 0;
    }
    if(supported_versions != NULL)
    {
        *supported_versions = ops != NULL ? ops->supported_versions : 0;
    }
}

uint8_t hs_common_virtio_device_ops_get_device_id(const hs_common_virtio_device_ops_t *ops)
{
    return ops != NULL ? ops->device_id : 0;
}

uint32_t hs_common_virtio_device_ops_get_vendor_id(const hs_common_virtio_device_ops_t *ops)
{
    return ops != NULL ? ops->vendor_id : 0;
}

uint32_t hs_common_virtio_device_ops_get_supported_versions(
        const hs_common_virtio_device_ops_t *ops)
{
    return ops != NULL ? ops->supported_versions : 0;
}

void hs_common_virtio_device_ops_set_capacity(hs_common_virtio_device_ops_t *ops,
        uint32_t config_size_max, uint32_t queue_count_max,
        const uint32_t *queue_max_sizes)
{
    if(ops == NULL)
    {
        return;
    }
    ops->config_size_max = config_size_max;
    ops->queue_count_max = queue_count_max;
    ops->queue_max_sizes = queue_max_sizes;
}

void hs_common_virtio_device_ops_get_capacity(const hs_common_virtio_device_ops_t *ops,
        uint32_t *config_size_max, uint32_t *queue_count_max,
        const uint32_t **queue_max_sizes)
{
    if(config_size_max != NULL)
    {
        *config_size_max = ops != NULL ? ops->config_size_max : 0;
    }
    if(queue_count_max != NULL)
    {
        *queue_count_max = ops != NULL ? ops->queue_count_max : 0;
    }
    if(queue_max_sizes != NULL)
    {
        *queue_max_sizes = ops != NULL ? ops->queue_max_sizes : NULL;
    }
}

void hs_common_virtio_device_ops_set_features(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_features_t *device_features)
{
    if(ops == NULL)
    {
        return;
    }
    if(device_features != NULL)
    {
        ops->device_features = *device_features;
    }
    else
    {
        hs_common_virtio_features_zero(&ops->device_features);
    }
}

void hs_common_virtio_device_ops_get_features(const hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_features_t *device_features)
{
    if(device_features == NULL)
    {
        return;
    }
    if(ops != NULL)
    {
        *device_features = ops->device_features;
    }
    else
    {
        hs_common_virtio_features_zero(device_features);
    }
}

void hs_common_virtio_device_ops_set_shm(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t *regions, uint32_t count,
        bool (*get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length))
{
    if(ops == NULL)
    {
        return;
    }
    ops->shm_regions = regions;
    ops->shm_count = count;
    ops->get_shm_region = get_shm_region;
}

void hs_common_virtio_device_ops_get_shm(const hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t **regions, uint32_t *count,
        bool (**get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length))
{
    if(regions != NULL)
    {
        *regions = ops != NULL ? ops->shm_regions : NULL;
    }
    if(count != NULL)
    {
        *count = ops != NULL ? ops->shm_count : 0;
    }
    if(get_shm_region != NULL)
    {
        *get_shm_region = ops != NULL ? ops->get_shm_region : NULL;
    }
}

void hs_common_virtio_device_ops_set_lifecycle_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*init)(hs_common_virtio_device_t *dev),
        void (*deinit)(hs_common_virtio_device_t *dev),
        void (*reset)(hs_common_virtio_device_t *dev, bool legacy),
        hs_common_virtio_error_t (*loop)(hs_common_virtio_device_t *dev),
        hs_common_virtio_suspend_result_t (*suspend_ready)(hs_common_virtio_device_t *dev,
                bool suspend))
{
    if(ops == NULL)
    {
        return;
    }
    ops->init = init;
    ops->deinit = deinit;
    ops->reset = reset;
    ops->loop = loop;
    ops->suspend_ready = suspend_ready;
}

void hs_common_virtio_device_ops_set_feature_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*get_features)(hs_common_virtio_device_t *dev,
                hs_common_virtio_features_t *out),
        hs_common_virtio_error_t (*validate_features)(hs_common_virtio_device_t *dev,
                const hs_common_virtio_features_t *guest),
        void (*features_commit)(hs_common_virtio_device_t *dev, bool legacy))
{
    if(ops == NULL)
    {
        return;
    }
    ops->get_features = get_features;
    ops->validate_features = validate_features;
    ops->features_commit = features_commit;
}

void hs_common_virtio_device_ops_set_config_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*config_size_get)(hs_common_virtio_device_t *dev),
        bool (*config_read)(hs_common_virtio_device_t *dev, uint32_t offset,
                uint8_t *buf, size_t len, bool legacy_native),
        bool (*config_write)(hs_common_virtio_device_t *dev, uint32_t offset,
                const uint8_t *buf, size_t len, bool legacy_native))
{
    if(ops == NULL)
    {
        return;
    }
    ops->config_size_get = config_size_get;
    ops->config_read = config_read;
    ops->config_write = config_write;
}

void hs_common_virtio_device_ops_set_queue_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*queue_size_max_get)(hs_common_virtio_device_t *dev, uint32_t index),
        uint32_t (*queue_role_get)(hs_common_virtio_device_t *dev, uint32_t index),
        hs_common_virtio_error_t (*queue_notify)(hs_common_virtio_device_t *dev,
                uint32_t queue_index, const hs_common_virtio_notify_data_t *notify),
        hs_common_virtio_error_t (*queue_reset)(hs_common_virtio_device_t *dev,
                uint32_t queue_index))
{
    if(ops == NULL)
    {
        return;
    }
    ops->queue_size_max_get = queue_size_max_get;
    ops->queue_role_get = queue_role_get;
    ops->queue_notify = queue_notify;
    ops->queue_reset = queue_reset;
}
