/***************************************************************
 * Name:      virtio_mem.c
 * Purpose:   实现virtio-mem设备包装与主机API
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mem_internal.h"
#include <string.h>

static uint32_t hs_common_virtio_mem_queue_size_max_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    (void)base;
    return index == 0 ? HS_COMMON_VIRTIO_MEM_QUEUE_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_mem_queue_role_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    (void)base;
    return index == 0 ? HS_COMMON_VIRTIO_MEM_ROLE_REQUEST : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_mem_ops_init_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL || dev->backend == NULL || dev->backend->config == NULL ||
       dev->backend->set_blocks == NULL || dev->backend->unplug_all == NULL ||
       dev->backend->cancel == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_mem_backend_config_t *cfg = dev->backend->config;
    if(cfg->block_size == 0 || (cfg->block_size & (cfg->block_size - 1u)) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((cfg->addr % cfg->block_size) != 0 ||
       (cfg->region_size % cfg->block_size) != 0 ||
       (cfg->usable_region_size % cfg->block_size) != 0 ||
       (cfg->requested_size % cfg->block_size) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((cfg->addr % cfg->block_size) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t blocks = cfg->region_size / cfg->block_size;
    if(blocks > HS_COMMON_VIRTIO_MEM_MAX_BLOCKS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(cfg->usable_region_size > cfg->region_size ||
       cfg->requested_size > cfg->usable_region_size)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(cfg->node_id_valid != 0 && cfg->node_id == 0)
    {
        /* node_id 0 允许，不做拒绝 */
    }
    if(cfg->unplugged_inaccessible != 0 && cfg->require_unplugged_inaccessible == 0)
    {
        /* 由后端保证可读未 plug 页 */
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    dev->config = *cfg;
    dev->block_size = cfg->block_size;
    dev->node_id = cfg->node_id;
    dev->addr = cfg->addr;
    dev->region_size = cfg->region_size;
    dev->usable_region_size = cfg->usable_region_size;
    dev->requested_size = cfg->requested_size;
    dev->plugged_size = 0;
    dev->plugged_count = 0;
    dev->block_count = (uint32_t)blocks;
    memset(dev->plugged_bitmap, 0, sizeof(dev->plugged_bitmap));
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_MEM_STATE_IDLE;
    dev->next_token = 0;
    memset(&dev->flags, 0, sizeof(dev->flags));
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_mem_ops_deinit_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL)
    {
        return;
    }
    if(dev->active_ctx.state == VIRTIO_MEM_STATE_WAIT &&
       dev->active_ctx.token != 0 && dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev,
                dev->active_ctx.token, &dev->active_ctx);
    }
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_MEM_STATE_IDLE;
    if(dev->backend_copy.deinit != NULL)
    {
        dev->backend_copy.deinit(dev);
    }
}

hs_common_virtio_error_t hs_common_virtio_mem_set_requested_size(
        hs_common_virtio_mem_t *dev, uint64_t requested_size)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->block_size == 0 || (requested_size % dev->block_size) != 0 ||
       requested_size > dev->region_size)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_OK;
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        uint64_t old_requested = dev->requested_size;
        uint64_t old_usable = dev->usable_region_size;
        uint64_t new_usable = old_usable < requested_size ? requested_size : old_usable;
        if(requested_size != old_requested || new_usable != old_usable)
        {
            dev->requested_size = requested_size;
            dev->usable_region_size = new_usable;
            err = hs_common_virtio_device_config_changed_locked(&dev->base, true);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                dev->requested_size = old_requested;
                dev->usable_region_size = old_usable;
            }
        }
    }
    else
    {
        dev->pending_requested = requested_size;
        dev->flags.pending_requested_valid = 1;
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_mem_system_reset(hs_common_virtio_mem_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(&dev->base);
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        hs_common_virtio_device_unlock_and_flush(&dev->base);
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_mem_backend_result_t r =
        dev->backend_copy.unplug_all(dev, 0, NULL);
    if(r != HS_COMMON_VIRTIO_MEM_BACKEND_ACK)
    {
        hs_common_virtio_device_unlock_and_flush(&dev->base);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    /* 系统复位成功：取消/失效在途 WAIT 请求并清挂起配置缓存，防止迟到完成或恢复后重放。 */
    if(dev->active_ctx.state == VIRTIO_MEM_STATE_WAIT &&
       dev->active_ctx.token != 0 && dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev,
                dev->active_ctx.token, &dev->active_ctx);
    }
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_MEM_STATE_IDLE;
    dev->flags.req_done = 0;
    dev->flags.queue_pending = 0;
    dev->flags.pending_requested_valid = 0;
    dev->pending_requested = 0;
    memset(dev->plugged_bitmap, 0, sizeof(dev->plugged_bitmap));
    dev->plugged_count = 0;
    dev->plugged_size = 0;
    dev->requested_size = 0;
    dev->usable_region_size = 0;
    hs_common_virtio_error_t err =
        hs_common_virtio_device_config_changed_locked(&dev->base, true);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return err;
}

void hs_common_virtio_mem_suspend(hs_common_virtio_mem_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    dev->flags.suspending = 1;
    if(dev->backend_copy.suspend != NULL)
    {
        dev->backend_copy.suspend(dev);
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_mem_resume(hs_common_virtio_mem_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    dev->flags.suspending = 0;
    if(dev->backend_copy.resume != NULL)
    {
        dev->backend_copy.resume(dev);
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_mem_loop(hs_common_virtio_mem_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

size_t hs_common_virtio_mem_get_size(void)
{
    return sizeof(hs_common_virtio_mem_t);
}

hs_common_virtio_error_t hs_common_virtio_mem_init(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_MEM;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 56;
    ops->queue_count_max = 1;
    ops->get_features = virtio_mem_get_features_cb;
    ops->validate_features = virtio_mem_validate_features_cb;
    ops->features_commit = virtio_mem_features_commit_cb;
    ops->config_size_get = virtio_mem_config_size_cb;
    ops->config_read = virtio_mem_config_read_cb;
    ops->config_write = virtio_mem_config_write_cb;
    ops->queue_size_max_get = hs_common_virtio_mem_queue_size_max_get_cb;
    ops->queue_role_get = hs_common_virtio_mem_queue_role_get_cb;
    ops->queue_notify = virtio_mem_queue_notify_cb;
    ops->queue_reset = virtio_mem_queue_reset_cb;
    ops->reset = virtio_mem_reset_cb;
    ops->loop = virtio_mem_loop_cb;
    ops->init = hs_common_virtio_mem_ops_init_cb;
    ops->deinit = hs_common_virtio_mem_ops_deinit_cb;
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

void hs_common_virtio_mem_deinit(hs_common_virtio_mem_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

void hs_common_virtio_mem_runtime_init(hs_common_virtio_mem_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_mem_runtime_set_io(hs_common_virtio_mem_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL)
    {
        return;
    }
    if(mem != NULL) runtime->mem = *mem;
    else hs_common_virtio_guest_mem_init(&runtime->mem);
    if(lock != NULL) runtime->lock = *lock;
    else hs_common_virtio_lock_init(&runtime->lock);
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_mem_runtime_get_io(const hs_common_virtio_mem_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL) *mem = runtime->mem;
        else hs_common_virtio_guest_mem_init(mem);
    }
    if(lock != NULL)
    {
        if(runtime != NULL) *lock = runtime->lock;
        else hs_common_virtio_lock_init(lock);
    }
    if(irq != NULL) *irq = runtime != NULL ? runtime->irq : NULL;
    if(irq_usr != NULL) *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
}

void hs_common_virtio_mem_runtime_set_transport_version(
        hs_common_virtio_mem_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime != NULL) runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_mem_runtime_get_transport_version(
        const hs_common_virtio_mem_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_mem_backend_init(hs_common_virtio_mem_backend_t *backend)
{
    if(backend != NULL) memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_mem_backend_set_usr(hs_common_virtio_mem_backend_t *backend, void *usr)
{
    if(backend != NULL) backend->usr = usr;
}

void *hs_common_virtio_mem_backend_get_usr(const hs_common_virtio_mem_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_mem_backend_set_config(hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_backend_config_t *config)
{
    if(backend != NULL) backend->config = config;
}

const hs_common_virtio_mem_backend_config_t *hs_common_virtio_mem_backend_get_config(
        const hs_common_virtio_mem_backend_t *backend)
{
    return backend != NULL ? backend->config : NULL;
}

void hs_common_virtio_mem_backend_set_memory_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t unplug_all)
{
    if(backend == NULL) return;
    backend->set_blocks = set_blocks;
    backend->unplug_all = unplug_all;
}

void hs_common_virtio_mem_backend_get_memory_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t *set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t *unplug_all)
{
    if(set_blocks != NULL)
    {
        *set_blocks = backend != NULL ? backend->set_blocks : NULL;
    }
    if(unplug_all != NULL)
    {
        *unplug_all = backend != NULL ? backend->unplug_all : NULL;
    }
}

void hs_common_virtio_mem_backend_set_async_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t cancel,
        hs_common_virtio_mem_poll_callback_t poll)
{
    if(backend == NULL) return;
    backend->cancel = cancel;
    backend->poll = poll;
}

void hs_common_virtio_mem_backend_get_async_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t *cancel,
        hs_common_virtio_mem_poll_callback_t *poll)
{
    if(cancel != NULL) *cancel = backend != NULL ? backend->cancel : NULL;
    if(poll != NULL) *poll = backend != NULL ? backend->poll : NULL;
}

void hs_common_virtio_mem_backend_set_power_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t suspend,
        hs_common_virtio_mem_resume_callback_t resume)
{
    if(backend == NULL) return;
    backend->suspend = suspend;
    backend->resume = resume;
}

void hs_common_virtio_mem_backend_get_power_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t *suspend,
        hs_common_virtio_mem_resume_callback_t *resume)
{
    if(suspend != NULL) *suspend = backend != NULL ? backend->suspend : NULL;
    if(resume != NULL) *resume = backend != NULL ? backend->resume : NULL;
}

void hs_common_virtio_mem_backend_set_lifecycle_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t reset,
        hs_common_virtio_mem_deinit_callback_t deinit)
{
    if(backend == NULL) return;
    backend->reset = reset;
    backend->deinit = deinit;
}

void hs_common_virtio_mem_backend_get_lifecycle_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t *reset,
        hs_common_virtio_mem_deinit_callback_t *deinit)
{
    if(reset != NULL) *reset = backend != NULL ? backend->reset : NULL;
    if(deinit != NULL) *deinit = backend != NULL ? backend->deinit : NULL;
}
