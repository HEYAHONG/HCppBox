/***************************************************************
 * Name:      virtio_blk.c
 * Purpose:   实现virtio-blk设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_blk_internal.h"
#include <string.h>

static uint32_t hs_common_virtio_blk_effective_queues(const hs_common_virtio_blk_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    bool mq = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_BLK_F_MQ);
    if(mq && dev->config.num_queues > 1 &&
       dev->config.num_queues <= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        return dev->config.num_queues;
    }
    return 1;
}

static uint32_t hs_common_virtio_blk_queue_size_max_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    return index < hs_common_virtio_blk_effective_queues(dev) ?
            HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_blk_queue_role_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    return index < hs_common_virtio_blk_effective_queues(dev) ?
            HS_COMMON_VIRTIO_BLK_ROLE_REQUEST : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_blk_ops_init_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL || dev->backend == NULL || dev->backend->config == NULL ||
       dev->backend->submit == NULL || dev->backend->cancel == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_blk_backend_config_t *c = dev->backend->config;
    if(c->num_queues < 1 || c->num_queues > HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->blk_size != 0 && (c->blk_size % 512u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->supports_config_wce &&
       (!c->supports_flush || dev->backend->set_cache_mode == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->supports_req_flags_fua && !c->supports_req_flags)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    dev->config = *c;
    /* 规范化 id 的 NUL 填充 */
    bool seen_nul = false;
    for(uint32_t i = 0; i < 20; i++)
    {
        if(seen_nul)
        {
            dev->config.id[i] = 0;
        }
        else if(dev->config.id[i] == 0)
        {
            seen_nul = true;
        }
    }
    dev->capacity_sectors = c->capacity_sectors;
    dev->writeback = c->initial_writeback ? 1u : 0u;
    dev->initial_writeback = dev->writeback;
    dev->write_zeroes_may_unmap = c->write_zeroes_may_unmap ? 1u : 0u;
    dev->next_token = 0;
    dev->next_order = 0;
    dev->pending_capacity_valid = 0;
    dev->pending_wz_valid = 0;
    dev->zoned_hidden = 0;
    dev->zoned_offered = 0;
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
        {
            virtio_blk_slot_reset(&dev->req_slots[q][i]);
        }
    }
    hs_common_virtio_error_t err = virtio_blk_zone_init_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM ||
       c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_HA)
    {
        /* 无 zone_type 回调时按设计 §5.1 使用 HM→SWR / HA→SWP 默认类型。 */
        dev->zoned_offered = 1;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_blk_ops_deinit_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
        {
            hs_common_virtio_blk_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_BLK_SLOT_ACTIVE)
            {
                if(s->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev, s->token, s);
                }
                virtio_blk_slot_reset(s);
            }
        }
    }
    if(dev->backend_copy.deinit != NULL)
    {
        dev->backend_copy.deinit(dev);
    }
}

static void hs_common_virtio_blk_update_capacity_locked(hs_common_virtio_blk_t *dev,
        uint64_t capacity)
{
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        if(dev->capacity_sectors != capacity)
        {
            uint64_t old = dev->capacity_sectors;
            dev->capacity_sectors = capacity;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->capacity_sectors = old;
                dev->pending_capacity = capacity;
                dev->pending_capacity_valid = 1;
            }
        }
    }
    else
    {
        dev->pending_capacity = capacity;
        dev->pending_capacity_valid = 1;
    }
}

void hs_common_virtio_blk_set_capacity(hs_common_virtio_blk_t *dev,
        uint64_t capacity_sectors)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_blk_update_capacity_locked(dev, capacity_sectors);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_blk_set_write_zeroes_may_unmap(hs_common_virtio_blk_t *dev,
        bool may_unmap)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        uint8_t nv = may_unmap ? 1u : 0u;
        if(dev->write_zeroes_may_unmap != nv)
        {
            uint8_t old = dev->write_zeroes_may_unmap;
            dev->write_zeroes_may_unmap = nv;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->write_zeroes_may_unmap = old;
                dev->pending_wz_value = nv;
                dev->pending_wz_valid = 1;
            }
        }
    }
    else
    {
        dev->pending_wz_value = may_unmap ? 1u : 0u;
        dev->pending_wz_valid = 1;
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

size_t hs_common_virtio_blk_get_size(void)
{
    return sizeof(hs_common_virtio_blk_t);
}

hs_common_virtio_error_t hs_common_virtio_blk_init(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_BLK;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 96;
    uint32_t nq = 1;
    if(backend->config != NULL && backend->config->num_queues >= 1 &&
       backend->config->num_queues <= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        nq = backend->config->num_queues;
    }
    ops->queue_count_max = nq;
    ops->get_features = virtio_blk_get_features_cb;
    ops->validate_features = virtio_blk_validate_features_cb;
    ops->features_commit = virtio_blk_features_commit_cb;
    ops->config_size_get = virtio_blk_config_size_cb;
    ops->config_read = virtio_blk_config_read_cb;
    ops->config_write = virtio_blk_config_write_cb;
    ops->queue_size_max_get = hs_common_virtio_blk_queue_size_max_get_cb;
    ops->queue_role_get = hs_common_virtio_blk_queue_role_get_cb;
    ops->queue_notify = virtio_blk_queue_notify_cb;
    ops->queue_reset = virtio_blk_queue_reset_cb;
    ops->reset = virtio_blk_reset_cb;
    ops->loop = virtio_blk_loop_cb;
    ops->init = hs_common_virtio_blk_ops_init_cb;
    ops->deinit = hs_common_virtio_blk_ops_deinit_cb;
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = ops;
    cfg.usr = dev;
    cfg.mem = runtime->mem;
    cfg.lock = runtime->lock;
    cfg.irq = runtime->irq;
    cfg.irq_usr = runtime->irq_usr;
    cfg.transport_version = runtime->transport_version;
    hs_common_virtio_error_t err = hs_common_virtio_device_init(&dev->base, &cfg);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_mmio_init(&dev->mmio, &dev->base, runtime->transport_version);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_device_deinit(&dev->base);
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_blk_deinit(hs_common_virtio_blk_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_blk_loop(hs_common_virtio_blk_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_blk_runtime_init(hs_common_virtio_blk_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_blk_runtime_set_io(hs_common_virtio_blk_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL)
    {
        return;
    }
    if(mem != NULL)
    {
        runtime->mem = *mem;
    }
    else
    {
        hs_common_virtio_guest_mem_init(&runtime->mem);
    }
    if(lock != NULL)
    {
        runtime->lock = *lock;
    }
    else
    {
        hs_common_virtio_lock_init(&runtime->lock);
    }
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_blk_runtime_get_io(const hs_common_virtio_blk_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL)
        {
            *mem = runtime->mem;
        }
        else
        {
            hs_common_virtio_guest_mem_init(mem);
        }
    }
    if(lock != NULL)
    {
        if(runtime != NULL)
        {
            *lock = runtime->lock;
        }
        else
        {
            hs_common_virtio_lock_init(lock);
        }
    }
    if(irq != NULL)
    {
        *irq = runtime != NULL ? runtime->irq : NULL;
    }
    if(irq_usr != NULL)
    {
        *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
    }
}

void hs_common_virtio_blk_runtime_set_transport_version(
        hs_common_virtio_blk_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime != NULL)
    {
        runtime->transport_version = transport_version;
    }
}

uint32_t hs_common_virtio_blk_runtime_get_transport_version(
        const hs_common_virtio_blk_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_blk_backend_init(hs_common_virtio_blk_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_blk_backend_set_usr(hs_common_virtio_blk_backend_t *backend, void *usr)
{
    if(backend != NULL)
    {
        backend->usr = usr;
    }
}

void *hs_common_virtio_blk_backend_get_usr(const hs_common_virtio_blk_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_blk_backend_set_config(hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_backend_config_t *config)
{
    if(backend != NULL)
    {
        backend->config = config;
    }
}

const hs_common_virtio_blk_backend_config_t *hs_common_virtio_blk_backend_get_config(
        const hs_common_virtio_blk_backend_t *backend)
{
    return backend != NULL ? backend->config : NULL;
}

void hs_common_virtio_blk_backend_set_request_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t submit,
        hs_common_virtio_blk_get_lifetime_callback_t get_lifetime)
{
    if(backend == NULL)
    {
        return;
    }
    backend->submit = submit;
    backend->get_lifetime = get_lifetime;
}

void hs_common_virtio_blk_backend_get_request_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t *submit,
        hs_common_virtio_blk_get_lifetime_callback_t *get_lifetime)
{
    if(submit != NULL)
    {
        *submit = backend != NULL ? backend->submit : NULL;
    }
    if(get_lifetime != NULL)
    {
        *get_lifetime = backend != NULL ? backend->get_lifetime : NULL;
    }
}

void hs_common_virtio_blk_backend_set_cache_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t set_cache_mode)
{
    if(backend != NULL)
    {
        backend->set_cache_mode = set_cache_mode;
    }
}

void hs_common_virtio_blk_backend_get_cache_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t *set_cache_mode)
{
    if(set_cache_mode != NULL)
    {
        *set_cache_mode = backend != NULL ? backend->set_cache_mode : NULL;
    }
}

void hs_common_virtio_blk_backend_set_zoned_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t zone_type)
{
    if(backend != NULL)
    {
        backend->zone_type = zone_type;
    }
}

void hs_common_virtio_blk_backend_get_zoned_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t *zone_type)
{
    if(zone_type != NULL)
    {
        *zone_type = backend != NULL ? backend->zone_type : NULL;
    }
}

void hs_common_virtio_blk_backend_set_async_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t cancel,
        hs_common_virtio_blk_poll_callback_t poll)
{
    if(backend == NULL)
    {
        return;
    }
    backend->cancel = cancel;
    backend->poll = poll;
}

void hs_common_virtio_blk_backend_get_async_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t *cancel,
        hs_common_virtio_blk_poll_callback_t *poll)
{
    if(cancel != NULL)
    {
        *cancel = backend != NULL ? backend->cancel : NULL;
    }
    if(poll != NULL)
    {
        *poll = backend != NULL ? backend->poll : NULL;
    }
}

void hs_common_virtio_blk_backend_set_lifecycle_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t reset,
        hs_common_virtio_blk_deinit_callback_t deinit)
{
    if(backend == NULL)
    {
        return;
    }
    backend->reset = reset;
    backend->deinit = deinit;
}

void hs_common_virtio_blk_backend_get_lifecycle_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t *reset,
        hs_common_virtio_blk_deinit_callback_t *deinit)
{
    if(reset != NULL)
    {
        *reset = backend != NULL ? backend->reset : NULL;
    }
    if(deinit != NULL)
    {
        *deinit = backend != NULL ? backend->deinit : NULL;
    }
}
