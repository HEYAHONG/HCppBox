/***************************************************************
 * Name:      virtio_media_config.c
 * Purpose:   实现virtio-media特性、配置与刷新
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>

#define VIRTIO_MEDIA_CONFIG_SIZE 40u

void virtio_media_config_normalize_card(uint8_t card[32])
{
    for(uint32_t i = 0; i < 32u; i++)
    {
        if(card[i] == 0)
        {
            memset(card + i, 0, 32u - i);
            return;
        }
    }
}

hs_common_virtio_error_t virtio_media_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_media_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_media_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy)
{
    (void)legacy;
    if(dev != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}

uint32_t virtio_media_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return VIRTIO_MEDIA_CONFIG_SIZE;
}

bool virtio_media_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_media_t *d = (hs_common_virtio_media_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_MEDIA_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_MEDIA_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u32(image + 0, d->config.device_caps, legacy_native);
    hs_common_virtio_encode_u32(image + 4, d->config.device_type, legacy_native);
    memcpy(image + 8, d->config.card, 32);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_media_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_media_t *d = (hs_common_virtio_media_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_MEDIA_CONFIG_SIZE)
    {
        return false;
    }
    return true;
}

uint32_t virtio_media_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_media_t *d = (hs_common_virtio_media_t *)dev;
    if(d == NULL || index > 1u)
    {
        return 0;
    }
    return d->queue_size;
}

uint32_t virtio_media_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_MEDIA_ROLE_COMMAND;
    }
    if(index == 1u)
    {
        return HS_COMMON_VIRTIO_MEDIA_ROLE_EVENT;
    }
    return 0;
}

bool virtio_media_get_shm_region_cb(hs_common_virtio_device_t *dev, 
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_media_t *d = (hs_common_virtio_media_t *)dev;
    if(d == NULL || shmid != 0)
    {
        return false;
    }
    if(d->backend != NULL && d->backend->get_shm_region != NULL)
    {
        uint64_t b = 0, l = 0;
        int ret = d->backend->get_shm_region(d, shmid, &b, &l);
        if(ret < 0 || l == 0 || !hs_common_virtio_range_valid(b, l))
        {
            return false;
        }
        if(base_out != NULL)
        {
            *base_out = b;
        }
        if(length_out != NULL)
        {
            *length_out = l;
        }
        return true;
    }
    if(d->shm0_size == 0)
    {
        return false;
    }
    if(base_out != NULL)
    {
        *base_out = d->shm0_base;
    }
    if(length_out != NULL)
    {
        *length_out = d->shm0_size;
    }
    return true;
}

void virtio_media_config_apply_pending_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL || dev->pending_config_valid == 0)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if(dev->config.device_caps == dev->pending_config.device_caps &&
       dev->config.device_type == dev->pending_config.device_type &&
       memcmp(dev->config.card, dev->pending_config.card, 32) == 0)
    {
        dev->pending_config_valid = 0;
        return;
    }
    hs_common_virtio_media_config_t old = dev->config;
    dev->config = dev->pending_config;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) ==
       HS_COMMON_VIRTIO_OK)
    {
        dev->pending_config_valid = 0;
    }
    else
    {
        dev->config = old;
    }
}

void virtio_media_config_snapshot_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL || dev->backend == NULL || dev->backend->get_config == NULL)
    {
        return;
    }
    hs_common_virtio_media_config_t tmp = dev->config;
    int ret = dev->backend->get_config(dev, &tmp);
    if(ret < 0)
    {
        return;
    }
    virtio_media_config_normalize_card(tmp.card);
    dev->pending_config = tmp;
    dev->pending_config_valid = 1;
    virtio_media_config_apply_pending_locked(dev);
}

void hs_common_virtio_media_config_refresh_locked(hs_common_virtio_media_t *dev)
{
    virtio_media_config_snapshot_locked(dev);
}

void hs_common_virtio_media_config_refresh(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_media_config_refresh_locked(dev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}


void hs_common_virtio_media_runtime_init(hs_common_virtio_media_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_media_runtime_set_io(hs_common_virtio_media_runtime_t *runtime,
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

void hs_common_virtio_media_runtime_get_io(const hs_common_virtio_media_runtime_t *runtime,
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

void hs_common_virtio_media_runtime_set_transport_version(
        hs_common_virtio_media_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_media_runtime_get_transport_version(
        const hs_common_virtio_media_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_media_backend_init(hs_common_virtio_media_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_media_backend_set_usr(hs_common_virtio_media_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_media_backend_get_usr(
        const hs_common_virtio_media_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_media_virtio_media_cmd_header_init(struct virtio_media_cmd_header *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_resp_header_init(struct virtio_media_resp_header *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_cmd_open_init(struct virtio_media_cmd_open *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_resp_open_init(struct virtio_media_resp_open *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_cmd_close_init(struct virtio_media_cmd_close *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_cmd_ioctl_init(struct virtio_media_cmd_ioctl *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_resp_ioctl_init(struct virtio_media_resp_ioctl *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_cmd_mmap_init(struct virtio_media_cmd_mmap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_resp_mmap_init(struct virtio_media_resp_mmap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_cmd_munmap_init(struct virtio_media_cmd_munmap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_resp_munmap_init(struct virtio_media_resp_munmap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_sg_entry_init(struct virtio_media_sg_entry *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_event_header_init(struct virtio_media_event_header *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_event_error_init(struct virtio_media_event_error *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_event_dqbuf_init(struct virtio_media_event_dqbuf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_media_virtio_media_event_event_init(struct virtio_media_event_event *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}


void hs_common_virtio_media_config_init(hs_common_virtio_media_config_t *cfg)
{
    if(cfg == NULL) { return; }
    memset(cfg, 0, sizeof(*cfg));
}
void hs_common_virtio_media_config_set_caps(hs_common_virtio_media_config_t *cfg,
        uint32_t device_caps, uint32_t device_type)
{
    if(cfg == NULL) { return; }
    cfg->device_caps = device_caps;
    cfg->device_type = device_type;
}
void hs_common_virtio_media_config_get_caps(const hs_common_virtio_media_config_t *cfg,
        uint32_t *device_caps, uint32_t *device_type)
{
    if(device_caps != NULL) { *device_caps = cfg != NULL ? cfg->device_caps : 0u; }
    if(device_type != NULL) { *device_type = cfg != NULL ? cfg->device_type : 0u; }
}
void hs_common_virtio_media_config_set_card(hs_common_virtio_media_config_t *cfg,
        const uint8_t card[32])
{
    if(cfg == NULL) { return; }
    if(card != NULL) { memcpy(cfg->card, card, 32); } else { memset(cfg->card, 0, 32); }
}
void hs_common_virtio_media_config_get_card(const hs_common_virtio_media_config_t *cfg,
        uint8_t card[32])
{
    if(card == NULL) { return; }
    if(cfg != NULL) { memcpy(card, cfg->card, 32); } else { memset(card, 0, 32); }
}
void hs_common_virtio_media_backend_set_config_event(
        hs_common_virtio_media_backend_t *backend,
        uint32_t queue_size, uint64_t shm0_base, uint64_t shm0_size,
        const hs_common_virtio_media_config_t *config,
        int (*get_config)(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg),
        int (*get_shm_region)(hs_common_virtio_media_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (*poll_events)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev,
                        const hs_common_virtio_media_event_rec_t *ev),
                hs_common_virtio_media_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->queue_size = queue_size;
    backend->shm0_base = shm0_base;
    backend->shm0_size = shm0_size;
    if(config != NULL) { backend->config = *config; } else { hs_common_virtio_media_config_init(&backend->config); }
    backend->get_config = get_config;
    backend->get_shm_region = get_shm_region;
    backend->poll_events = poll_events;
}
void hs_common_virtio_media_backend_get_config_event(
        const hs_common_virtio_media_backend_t *backend,
        uint32_t *queue_size, uint64_t *shm0_base, uint64_t *shm0_size,
        hs_common_virtio_media_config_t *config,
        int (**get_config)(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg),
        int (**get_shm_region)(hs_common_virtio_media_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (**poll_events)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev,
                        const hs_common_virtio_media_event_rec_t *ev),
                hs_common_virtio_media_t *poll_ctx, uint32_t max))
{
    if(queue_size != NULL) { *queue_size = backend != NULL ? backend->queue_size : 0u; }
    if(shm0_base != NULL) { *shm0_base = backend != NULL ? backend->shm0_base : 0u; }
    if(shm0_size != NULL) { *shm0_size = backend != NULL ? backend->shm0_size : 0u; }
    if(config != NULL) {
        if(backend != NULL) { *config = backend->config; } else { hs_common_virtio_media_config_init(config); }
    }
    if(get_config != NULL) { *get_config = backend != NULL ? backend->get_config : NULL; }
    if(get_shm_region != NULL) { *get_shm_region = backend != NULL ? backend->get_shm_region : NULL; }
    if(poll_events != NULL) { *poll_events = backend != NULL ? backend->poll_events : NULL; }
}
void hs_common_virtio_media_backend_set_session_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (*session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle))
{
    if(backend == NULL) { return; }
    backend->session_open = session_open;
    backend->session_close = session_close;
}
void hs_common_virtio_media_backend_get_session_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (**session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle))
{
    if(session_open != NULL) { *session_open = backend != NULL ? backend->session_open : NULL; }
    if(session_close != NULL) { *session_close = backend != NULL ? backend->session_close : NULL; }
}
void hs_common_virtio_media_backend_set_ioctl_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len))
{
    if(backend == NULL) { return; }
    backend->ioctl = ioctl;
}
void hs_common_virtio_media_backend_get_ioctl_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len))
{
    if(ioctl != NULL) { *ioctl = backend != NULL ? backend->ioctl : NULL; }
}
void hs_common_virtio_media_backend_set_mmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len))
{
    if(backend == NULL) { return; }
    backend->mmap = mmap;
}
void hs_common_virtio_media_backend_get_mmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len))
{
    if(mmap != NULL) { *mmap = backend != NULL ? backend->mmap : NULL; }
}
void hs_common_virtio_media_backend_set_munmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr))
{
    if(backend == NULL) { return; }
    backend->munmap = munmap;
}
void hs_common_virtio_media_backend_get_munmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr))
{
    if(munmap != NULL) { *munmap = backend != NULL ? backend->munmap : NULL; }
}
void hs_common_virtio_media_backend_set_poll_completion_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->poll_completions = poll_completions;
}
void hs_common_virtio_media_backend_get_poll_completion_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max))
{
    if(poll_completions != NULL) {
        *poll_completions = backend != NULL ? backend->poll_completions : NULL;
    }
}
void hs_common_virtio_media_backend_set_lifecycle_callbacks(
        hs_common_virtio_media_backend_t *backend,
        void (*cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_media_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_media_backend_get_lifecycle_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        void (**cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_media_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
