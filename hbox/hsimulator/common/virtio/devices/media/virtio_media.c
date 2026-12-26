/***************************************************************
 * Name:      virtio_media.c
 * Purpose:   实现virtio-media设备包装、初始化与调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>

uint64_t virtio_media_next_token_locked(hs_common_virtio_media_t *dev)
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

hs_common_virtio_media_session_t *virtio_media_session_find_locked(
        hs_common_virtio_media_t *dev, uint32_t session_id)
{
    if(dev == NULL || session_id == 0)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS; i++)
    {
        hs_common_virtio_media_session_t *s = &dev->sessions[i];
        if(s->state != VIRTIO_MEDIA_SESSION_FREE && s->session_id == session_id)
        {
            return s;
        }
    }
    return NULL;
}

int virtio_media_session_alloc_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return -1;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS; i++)
    {
        if(dev->sessions[i].state == VIRTIO_MEDIA_SESSION_FREE)
        {
            return (int)i;
        }
    }
    return -1;
}

uint32_t virtio_media_session_alloc_id_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    uint32_t candidate = 1;
    for(uint32_t guard = 0; guard < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS + 2u; guard++)
    {
        bool used = false;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS; i++)
        {
            if(dev->sessions[i].state != VIRTIO_MEDIA_SESSION_FREE &&
               dev->sessions[i].session_id == candidate)
            {
                used = true;
                break;
            }
        }
        if(!used)
        {
            return candidate;
        }
        candidate++;
        if(candidate == 0)
        {
            candidate = 1;
        }
    }
    return candidate;
}

void virtio_media_session_clear_locked(hs_common_virtio_media_session_t *s)
{
    if(s == NULL)
    {
        return;
    }
    memset(s, 0, sizeof(*s));
}

hs_common_virtio_error_t virtio_media_ops_init_cb(void *usr)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_media_backend_t *b = dev->backend;
    if(b->queue_size < 1u ||
       b->queue_size > HS_COMMON_VIRTIO_MEDIA_MAX_QUEUE_SIZE ||
       b->queue_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->shm0_size > 0 &&
       !hs_common_virtio_range_valid(b->shm0_base, b->shm0_size))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->queue_size = b->queue_size;
    dev->shm0_base = b->shm0_base;
    dev->shm0_size = b->shm0_size;
    dev->config = b->config;
    virtio_media_config_normalize_card(dev->config.card);
    memset(&dev->pending_config, 0, sizeof(dev->pending_config));
    dev->pending_config_valid = 0;
    memset(dev->sessions, 0, sizeof(dev->sessions));
    memset(dev->mappings, 0, sizeof(dev->mappings));
    dev->cmd.dev = dev;
    virtio_media_cmd_clear_locked(dev);
    virtio_media_event_clear_locked(dev);
    dev->next_token = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_media_ops_deinit_cb(void *usr)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_media_cmd_cancel_locked(dev);
    virtio_media_cmd_clear_locked(dev);
    virtio_media_event_clear_locked(dev);
    if(dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
}

size_t hs_common_virtio_media_get_size(void)
{
    return sizeof(hs_common_virtio_media_t);
}

hs_common_virtio_error_t hs_common_virtio_media_init(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_backend_t *backend,
        const hs_common_virtio_media_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    dev->cmd.dev = dev;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_MEDIA;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 40u;
    ops->queue_count_max = 2u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_media_get_features_cb;
    ops->validate_features = virtio_media_validate_features_cb;
    ops->features_commit = virtio_media_features_commit_cb;
    ops->config_size_get = virtio_media_config_size_cb;
    ops->config_read = virtio_media_config_read_cb;
    ops->config_write = virtio_media_config_write_cb;
    ops->queue_size_max_get = virtio_media_queue_size_max_get_cb;
    ops->queue_role_get = virtio_media_queue_role_get_cb;
    ops->get_shm_region = virtio_media_get_shm_region_cb;
    ops->queue_notify = virtio_media_queue_notify_cb;
    ops->queue_reset = virtio_media_queue_reset_cb;
    ops->reset = virtio_media_reset_cb;
    ops->loop = virtio_media_loop_cb;
    ops->init = virtio_media_ops_init_cb;
    ops->deinit = virtio_media_ops_deinit_cb;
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

void hs_common_virtio_media_deinit(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_media_loop(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_media_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_media_cmd_cancel_locked(dev);
    virtio_media_cmd_clear_locked(dev);
    virtio_media_event_clear_locked(dev);
    memset(dev->sessions, 0, sizeof(dev->sessions));
    memset(dev->mappings, 0, sizeof(dev->mappings));
    dev->pending_config_valid = 0;
    if(dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
}

hs_common_virtio_error_t virtio_media_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        virtio_media_cmd_cancel_locked(dev);
    }
    else
    {
        virtio_media_event_clear_locked(dev);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_media_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        return virtio_media_cmd_process_locked(dev);
    }
    return virtio_media_events_send_locked(dev);
}

static void virtio_media_completion_cb(void *poll_ctx, uint64_t token,
        void *req_ctx, int status)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)poll_ctx;
    if(dev == NULL || token == 0)
    {
        return;
    }
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(slot->active && slot->pending && slot->token == token &&
       req_ctx == (void *)slot && !slot->completion_ready)
    {
        slot->completion_status = status;
        slot->completion_ready = 1;
    }
}

hs_common_virtio_error_t virtio_media_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(&dev->base) &&
                  hs_common_virtio_device_config_update_allowed_locked(&dev->base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(&dev->base);
    if(active)
    {
        virtio_media_config_apply_pending_locked(dev);
    }
    if(dev->cmd.active && dev->cmd.pending && (active || drain) &&
       dev->backend != NULL && dev->backend->poll_completions != NULL)
    {
        hs_common_virtio_queue_t *q0 =
                hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
        if(q0 != NULL && hs_common_virtio_queue_is_ready_locked(q0) &&
           !hs_common_virtio_queue_is_resetting_locked(q0))
        {
            (void)dev->backend->poll_completions(dev->backend->usr,
                    virtio_media_completion_cb, dev, 8u);
        }
    }
    if(dev->cmd.active && dev->cmd.pending && dev->cmd.completion_ready)
    {
        int status = dev->cmd.completion_status;
        dev->cmd.completion_ready = 0;
        hs_common_virtio_error_t err =
                virtio_media_cmd_handle_completion_locked(dev, status);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    virtio_media_config_apply_pending_locked(dev);
    virtio_media_events_poll_locked(dev);
    hs_common_virtio_error_t err = virtio_media_events_send_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_media_cmd_process_locked(dev);
}

hs_common_virtio_error_t hs_common_virtio_media_guest_read_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len)
{
    if(dev == NULL || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->cmd.active || dev->cmd.token != token || token == 0 ||
       ctx != (void *)&dev->cmd)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_read(&dev->base.mem, addr, buf, len);
}

hs_common_virtio_error_t hs_common_virtio_media_guest_write_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    if(dev == NULL || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->cmd.active || dev->cmd.token != token || token == 0 ||
       ctx != (void *)&dev->cmd)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_write(&dev->base.mem, addr, buf, len);
}
