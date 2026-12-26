/***************************************************************
 * Name:      virtio_fs.c
 * Purpose:   实现virtio-fs设备包装与ops接入
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_fs_internal.h"
#include <string.h>

static uint32_t virtio_fs_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    return virtio_fs_queue_role_for_index(dev, index) != 0 ?
            HS_COMMON_VIRTIO_FS_QUEUE_SIZE_MAX : 0u;
}

static uint32_t virtio_fs_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    return virtio_fs_queue_role_for_index((hs_common_virtio_fs_t *)usr, index);
}

void virtio_fs_cancel_queue_slots_locked(hs_common_virtio_fs_t *dev, uint32_t queue_index)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
    {
        hs_common_virtio_fs_slot_t *s = &dev->hiprio_slots[i];
        if(s->state == VIRTIO_FS_SLOT_ACTIVE && s->queue_index == queue_index)
        {
            if(s->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev->backend_copy.usr, dev, s->token, s);
            }
            virtio_fs_slot_reset(s);
        }
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
        {
            hs_common_virtio_fs_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_FS_SLOT_ACTIVE && s->queue_index == queue_index)
            {
                if(s->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev->backend_copy.usr, dev, s->token, s);
                }
                virtio_fs_slot_reset(s);
            }
        }
    }
}

void virtio_fs_cancel_all_slots_locked(hs_common_virtio_fs_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
    {
        hs_common_virtio_fs_slot_t *s = &dev->hiprio_slots[i];
        if(s->state == VIRTIO_FS_SLOT_ACTIVE)
        {
            if(s->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev->backend_copy.usr, dev, s->token, s);
            }
            virtio_fs_slot_reset(s);
        }
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
        {
            hs_common_virtio_fs_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_FS_SLOT_ACTIVE)
            {
                if(s->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev->backend_copy.usr, dev, s->token, s);
                }
                virtio_fs_slot_reset(s);
            }
        }
    }
}

static hs_common_virtio_error_t virtio_fs_consume_hiprio_locked(
        hs_common_virtio_fs_t *dev)
{
    for(;;)
    {
        bool processed = false;
        hs_common_virtio_error_t err = virtio_fs_consume_queue_step_locked(dev, 0,
                &processed);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(!processed || dev->base.flags.resetting)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_fs_drain_queues_locked(
        hs_common_virtio_fs_t *dev, bool all_queues, uint32_t only_qidx)
{
    for(;;)
    {
        hs_common_virtio_error_t err = virtio_fs_consume_hiprio_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->base.flags.resetting)
        {
            break;
        }
        bool progressed = false;
        for(uint32_t qidx = 1; qidx < dev->base.queue_count_max && qidx < 64u; qidx++)
        {
            if(!all_queues && qidx != only_qidx)
            {
                continue;
            }
            if(virtio_fs_queue_role_for_index(dev, qidx) !=
               HS_COMMON_VIRTIO_FS_ROLE_REQUEST)
            {
                continue;
            }
            bool processed = false;
            err = virtio_fs_consume_queue_step_locked(dev, qidx, &processed);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            if(processed)
            {
                progressed = true;
                break; /* 每条请求后立即重新检查 hiprio 优先级 */
            }
        }
        if(!progressed || dev->base.flags.resetting)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_fs_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t role = virtio_fs_queue_role_for_index(dev, queue_index);
    if(role == 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(role == HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION)
    {
        return virtio_fs_deliver_notifications_locked(dev, true);
    }
    if(role == HS_COMMON_VIRTIO_FS_ROLE_HIPRIO)
    {
        return virtio_fs_consume_hiprio_locked(dev);
    }
    return virtio_fs_drain_queues_locked(dev, false, queue_index);
}

hs_common_virtio_error_t virtio_fs_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t role = virtio_fs_queue_role_for_index(dev, queue_index);
    if(role == 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    virtio_fs_cancel_queue_slots_locked(dev, queue_index);
    if(role == HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION)
    {
        dev->flags.notify_pending = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_fs_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_fs_cancel_all_slots_locked(dev);
    dev->flags.session_valid = 0;
    dev->flags.session_big_endian = 0;
    dev->flags.notify_pending = 0;
    if(dev->backend_copy.session_reset != NULL)
    {
        dev->backend_copy.session_reset(dev->backend_copy.usr, dev, false, false);
    }
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev->backend_copy.usr, dev);
    }
}

hs_common_virtio_error_t virtio_fs_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(!active && !drain)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->backend_copy.poll != NULL)
    {
        dev->backend_copy.poll(dev->backend_copy.usr, dev);
    }
    hs_common_virtio_error_t err = virtio_fs_process_done_slots_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    err = virtio_fs_drain_queues_locked(dev, true, 0);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_fs_deliver_notifications_locked(dev, false);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_fs_ops_init_cb(void *usr)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL || dev->backend == NULL || dev->backend->config == NULL ||
       dev->backend->submit == NULL || dev->backend->session_reset == NULL ||
       dev->backend->cancel == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_fs_backend_config_t *cfg = dev->backend->config;
    if(cfg->num_request_queues < 1 ||
       cfg->num_request_queues > HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(cfg->supports_notification != 0)
    {
        if(dev->backend->notify_poll == NULL || dev->backend->notify_ack == NULL ||
           cfg->notify_buf_size < 32)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    memcpy(dev->config.tag, cfg->tag, 36);
    dev->config.num_request_queues = cfg->num_request_queues;
    dev->config.supports_notification = cfg->supports_notification;
    dev->config.notify_buf_size = cfg->notify_buf_size;
    dev->flags.notify_supported = cfg->supports_notification != 0 ? 1u : 0u;
    dev->flags.session_valid = 0;
    dev->flags.session_big_endian = 0;
    dev->flags.notify_pending = 0;
    dev->next_token = 0;
    dev->next_order = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
    {
        virtio_fs_slot_reset(&dev->hiprio_slots[i]);
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
        {
            virtio_fs_slot_reset(&dev->req_slots[q][i]);
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_fs_ops_deinit_cb(void *usr)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_fs_cancel_all_slots_locked(dev);
    dev->flags.session_valid = 0;
    dev->flags.notify_pending = 0;
    if(dev->backend_copy.deinit != NULL)
    {
        dev->backend_copy.deinit(dev->backend_copy.usr);
    }
}

size_t hs_common_virtio_fs_get_size(void)
{
    return sizeof(hs_common_virtio_fs_t);
}

hs_common_virtio_error_t hs_common_virtio_fs_init(hs_common_virtio_fs_t *dev,
        const hs_common_virtio_fs_backend_t *backend,
        const hs_common_virtio_fs_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_FS;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 44;
    uint32_t nqueues = 1;
    bool notify_supported = false;
    if(backend->config != NULL && backend->config->num_request_queues >= 1 &&
       backend->config->num_request_queues <= HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES)
    {
        nqueues = backend->config->num_request_queues;
        notify_supported = backend->config->supports_notification != 0;
    }
    ops->queue_count_max = nqueues + (notify_supported ? 2u : 1u);
    ops->get_features = virtio_fs_get_features_cb;
    ops->validate_features = virtio_fs_validate_features_cb;
    ops->config_size_get = virtio_fs_config_size_cb;
    ops->config_read = virtio_fs_config_read_cb;
    ops->config_write = virtio_fs_config_write_cb;
    ops->queue_size_max_get = virtio_fs_queue_size_max_get_cb;
    ops->queue_role_get = virtio_fs_queue_role_get_cb;
    ops->queue_notify = virtio_fs_queue_notify_cb;
    ops->queue_reset = virtio_fs_queue_reset_cb;
    ops->reset = virtio_fs_reset_cb;
    ops->loop = virtio_fs_loop_cb;
    ops->init = virtio_fs_ops_init_cb;
    ops->deinit = virtio_fs_ops_deinit_cb;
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

void hs_common_virtio_fs_deinit(hs_common_virtio_fs_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_fs_loop(hs_common_virtio_fs_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
