/***************************************************************
 * Name:      virtio_scmi.c
 * Purpose:   实现virtio-scmi设备包装、初始化与调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scmi_internal.h"
#include <string.h>

uint64_t virtio_scmi_next_token_locked(hs_common_virtio_scmi_t *dev)
{
    do
    {
        dev->next_token++;
        if(dev->next_token == 0)
        {
            dev->next_token = 1;
        }
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool scmi_shmid_valid(uint32_t shmid)
{
    return shmid == 1u || shmid == 2u || shmid == 3u ||
           (shmid >= 0x80u && shmid <= 0xffu);
}

hs_common_virtio_error_t virtio_scmi_ops_init_cb(void *usr)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_scmi_backend_t *b = dev->backend;
    dev->caps = b->caps;
    if(b->get_caps != NULL)
    {
        hs_common_virtio_scmi_caps_t tmp = dev->caps;
        int ret = b->get_caps(b->usr, &tmp);
        if(ret < 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(ret == 0)
        {
            dev->caps = tmp;
        }
    }
    if(dev->caps.shm_count > HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool has_shm = dev->caps.shm_count > 0;
    if((dev->caps.shared_memory != 0) != has_shm)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    for(uint32_t i = 0; i < dev->caps.shm_count; i++)
    {
        const hs_common_virtio_scmi_shm_cfg_t *s = &dev->caps.shm[i];
        if(!scmi_shmid_valid(s->shmid) || s->size == 0 ||
           !hs_common_virtio_range_valid(s->base, s->size))
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        for(uint32_t j = 0; j < i; j++)
        {
            if(dev->caps.shm[j].shmid == s->shmid)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
    }
    if(b->cmdq_size < 1u ||
       b->cmdq_size > HS_COMMON_VIRTIO_SCMI_MAX_QUEUE_SIZE ||
       b->cmdq_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX ||
       b->eventq_size < 1u ||
       b->eventq_size > HS_COMMON_VIRTIO_SCMI_MAX_QUEUE_SIZE ||
       b->eventq_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->cmdq_size = b->cmdq_size;
    dev->eventq_size = b->eventq_size;
    virtio_scmi_cmd_clear_locked(dev);
    virtio_scmi_event_clear_locked(dev);
    memset(dev->ring, 0, sizeof(dev->ring));
    dev->next_token = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_scmi_ops_deinit_cb(void *usr)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_scmi_cmd_cancel_locked(dev);
    virtio_scmi_cmd_clear_locked(dev);
    virtio_scmi_event_clear_locked(dev);
    if(dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
}

size_t hs_common_virtio_scmi_get_size(void)
{
    return sizeof(hs_common_virtio_scmi_t);
}

hs_common_virtio_error_t hs_common_virtio_scmi_init(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_backend_t *backend,
        const hs_common_virtio_scmi_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    dev->cmd.dev = dev;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_SCMI;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 0u;
    ops->queue_count_max = 2u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_scmi_get_features_cb;
    ops->validate_features = virtio_scmi_validate_features_cb;
    ops->features_commit = virtio_scmi_features_commit_cb;
    ops->config_size_get = NULL;
    ops->config_read = NULL;
    ops->config_write = NULL;
    ops->queue_size_max_get = virtio_scmi_queue_size_max_get_cb;
    ops->queue_role_get = virtio_scmi_queue_role_get_cb;
    ops->get_shm_region = virtio_scmi_get_shm_region_cb;
    ops->queue_notify = virtio_scmi_queue_notify_cb;
    ops->queue_reset = virtio_scmi_queue_reset_cb;
    ops->reset = virtio_scmi_reset_cb;
    ops->loop = virtio_scmi_loop_cb;
    ops->init = virtio_scmi_ops_init_cb;
    ops->deinit = virtio_scmi_ops_deinit_cb;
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

void hs_common_virtio_scmi_deinit(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_scmi_loop(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_scmi_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_scmi_cmd_cancel_locked(dev);
    virtio_scmi_cmd_clear_locked(dev);
    virtio_scmi_event_clear_locked(dev);
    if(dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
}

hs_common_virtio_error_t virtio_scmi_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        virtio_scmi_cmd_cancel_locked(dev);
    }
    else
    {
        virtio_scmi_event_clear_locked(dev);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scmi_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        return virtio_scmi_cmd_process_locked(dev);
    }
    return virtio_scmi_events_send_locked(dev);
}

static void virtio_scmi_completion_cb(void *poll_ctx, uint64_t token,
        void *req_ctx, int status)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)poll_ctx;
    if(dev == NULL || token == 0)
    {
        return;
    }
    hs_common_virtio_scmi_cmd_slot_t *slot = &dev->cmd;
    if(slot->active && slot->pending && slot->token == token &&
       req_ctx == (void *)slot && !slot->completion_ready)
    {
        slot->completion_status = status;
        slot->completion_ready = 1;
    }
}

hs_common_virtio_error_t virtio_scmi_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(&dev->base) &&
                  hs_common_virtio_device_config_update_allowed_locked(&dev->base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(&dev->base);
    if(dev->cmd.active && dev->cmd.pending && (active || drain) &&
       dev->backend != NULL && dev->backend->poll_completions != NULL)
    {
        hs_common_virtio_queue_t *q0 =
                hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
        if(q0 != NULL && hs_common_virtio_queue_is_ready_locked(q0) &&
           !hs_common_virtio_queue_is_resetting_locked(q0))
        {
            (void)dev->backend->poll_completions(dev->backend->usr,
                    virtio_scmi_completion_cb, dev, 8u);
        }
    }
    if(dev->cmd.active && dev->cmd.pending && dev->cmd.completion_ready)
    {
        int status = dev->cmd.completion_status;
        dev->cmd.completion_ready = 0;
        hs_common_virtio_error_t err =
                virtio_scmi_cmd_handle_completion_locked(dev, status);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    virtio_scmi_events_poll_locked(dev);
    hs_common_virtio_error_t err = virtio_scmi_events_send_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_scmi_cmd_process_locked(dev);
}
