/***************************************************************
 * Name:      virtio_scsi.c
 * Purpose:   实现virtio-scsi设备包装与ops接入
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scsi_internal.h"
#include <string.h>

static uint32_t virtio_scsi_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return 0;
    }
    if(index < 2u || index < 2u + dev->config.num_queues)
    {
        return HS_COMMON_VIRTIO_SCSI_QUEUE_SIZE_MAX;
    }
    return 0;
}

static uint32_t virtio_scsi_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return 0;
    }
    if(index == 0)
    {
        return HS_COMMON_VIRTIO_SCSI_ROLE_CONTROL;
    }
    if(index == 1)
    {
        return HS_COMMON_VIRTIO_SCSI_ROLE_EVENT;
    }
    if(index >= 2 && index < 2u + dev->config.num_queues)
    {
        return HS_COMMON_VIRTIO_SCSI_ROLE_REQUEST;
    }
    return 0;
}

hs_common_virtio_error_t virtio_scsi_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        return virtio_scsi_process_ctrl_locked(dev);
    }
    if(queue_index == 1)
    {
        hs_common_virtio_error_t err = virtio_scsi_event_deliver_pending_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return virtio_scsi_event_deliver_missed_locked(dev);
    }
    if(queue_index >= 2 && queue_index < 2u + dev->config.num_queues)
    {
        return virtio_scsi_process_req_locked(dev, queue_index, queue_index - 2u);
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

hs_common_virtio_error_t virtio_scsi_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        virtio_scsi_cancel_ctrl_slots_locked(dev);
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1)
    {
        if(dev->pending_event_count > 0)
        {
            dev->flags.events_dropped = 1;
        }
        virtio_scsi_clear_pending_events_locked(dev);
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index >= 2 && queue_index < 2u + dev->config.num_queues)
    {
        virtio_scsi_cancel_req_slots_qidx_locked(dev, queue_index, queue_index - 2u);
        return HS_COMMON_VIRTIO_OK;
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

void virtio_scsi_reset_cb(void *usr, const hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_scsi_cancel_ctrl_slots_locked(dev);
    virtio_scsi_cancel_all_req_slots_locked(dev);
    virtio_scsi_clear_pending_events_locked(dev);
    dev->flags.events_dropped = 0;
    dev->sense_size = 96;
    dev->cdb_size = 32;
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev->backend_copy.usr, dev);
    }
}

hs_common_virtio_error_t virtio_scsi_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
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
    hs_common_virtio_error_t err = virtio_scsi_process_done_slots_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    err = virtio_scsi_event_deliver_pending_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_scsi_event_deliver_missed_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_scsi_process_ctrl_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    for(uint32_t p = 0; p < dev->config.num_queues; p++)
    {
        err = virtio_scsi_process_req_locked(dev, 2u + p, p);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_scsi_ops_init_cb(void *usr)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL || dev->backend == NULL || dev->backend->config == NULL ||
       dev->backend->submit == NULL || dev->backend->cancel == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_scsi_backend_config_t *cfg = dev->backend->config;
    if(cfg->num_queues < 1 || cfg->num_queues > HS_COMMON_VIRTIO_SCSI_MAX_QUEUES ||
       cfg->seg_max == 0 || cfg->max_sectors == 0 || cfg->cmd_per_lun == 0 ||
       cfg->max_channel != 0 || cfg->max_target > 255 || cfg->max_lun > 16383 ||
       (cfg->supports_change && dev->backend->lun_info == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    if(cfg->max_target > 255 || cfg->max_lun > 16383)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->config = *cfg;
    if(dev->config.max_target == 0)
    {
        dev->config.max_target = 255;
    }
    if(dev->config.max_lun == 0)
    {
        dev->config.max_lun = 16383;
    }
    dev->sense_size = 96;
    dev->cdb_size = 32;
    dev->next_token = 0;
    dev->next_order = 0;
    dev->pending_event_count = 0;
    dev->flags.events_dropped = 0;
    memset(dev->pending_events, 0, sizeof(dev->pending_events));
    memset(dev->subscriptions, 0, sizeof(dev->subscriptions));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS; i++)
    {
        virtio_scsi_slot_reset(&dev->ctrl_slots[i]);
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            virtio_scsi_slot_reset(&dev->req_slots[q][i]);
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_scsi_ops_deinit_cb(void *usr)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_scsi_cancel_ctrl_slots_locked(dev);
    virtio_scsi_cancel_all_req_slots_locked(dev);
    virtio_scsi_clear_pending_events_locked(dev);
    if(dev->backend_copy.deinit != NULL)
    {
        dev->backend_copy.deinit(dev->backend_copy.usr);
    }
}

size_t hs_common_virtio_scsi_get_size(void)
{
    return sizeof(hs_common_virtio_scsi_t);
}

hs_common_virtio_error_t hs_common_virtio_scsi_init(hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_backend_t *backend,
        const hs_common_virtio_scsi_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_SCSI;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 36;
    uint32_t nqueues = 1;
    if(backend->config != NULL && backend->config->num_queues >= 1 &&
       backend->config->num_queues <= HS_COMMON_VIRTIO_SCSI_MAX_QUEUES)
    {
        nqueues = backend->config->num_queues;
    }
    ops->queue_count_max = 2u + nqueues;
    ops->get_features = virtio_scsi_get_features_cb;
    ops->validate_features = virtio_scsi_validate_features_cb;
    ops->config_size_get = virtio_scsi_config_size_cb;
    ops->config_read = virtio_scsi_config_read_cb;
    ops->config_write = virtio_scsi_config_write_cb;
    ops->queue_size_max_get = virtio_scsi_queue_size_max_get_cb;
    ops->queue_role_get = virtio_scsi_queue_role_get_cb;
    ops->queue_notify = virtio_scsi_queue_notify_cb;
    ops->queue_reset = virtio_scsi_queue_reset_cb;
    ops->reset = virtio_scsi_reset_cb;
    ops->loop = virtio_scsi_loop_cb;
    ops->init = virtio_scsi_ops_init_cb;
    ops->deinit = virtio_scsi_ops_deinit_cb;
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

void hs_common_virtio_scsi_deinit(hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_scsi_loop(hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
