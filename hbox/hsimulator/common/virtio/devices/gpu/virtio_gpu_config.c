/***************************************************************
 * Name:      virtio_gpu_config.c
 * Purpose:   实现virtio-gpu配置空间、特性与事件
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_gpu_internal.h"
#include <string.h>

#define VIRTIO_GPU_CONFIG_SIZE 20u

bool virtio_gpu_neg_locked(const hs_common_virtio_gpu_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

static bool virtio_gpu_caps_virgl(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.virgl != 0 &&
           b->ctx_create != NULL && b->ctx_destroy != NULL &&
           b->ctx_attach_resource != NULL && b->ctx_detach_resource != NULL &&
           b->resource_create_3d != NULL && b->transfer_3d != NULL &&
           b->submit_3d != NULL;
}

static bool virtio_gpu_caps_edid(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.edid != 0 && b->get_edid != NULL;
}

static bool virtio_gpu_caps_uuid(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.resource_uuid != 0 && b->resource_uuid != NULL;
}

static bool virtio_gpu_caps_blob(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.resource_blob != 0 &&
           b->resource_create_blob != NULL && b->map_blob != NULL &&
           b->unmap_blob != NULL;
}

static bool virtio_gpu_caps_context(const hs_common_virtio_gpu_t *dev)
{
    return dev->caps.context_init != 0 && virtio_gpu_caps_virgl(dev);
}

static bool virtio_gpu_caps_blob_alignment(const hs_common_virtio_gpu_t *dev)
{
    return dev->caps.blob_alignment_valid != 0 && virtio_gpu_caps_blob(dev) &&
           dev->blob_alignment != 0;
}

bool virtio_gpu_offered_locked(const hs_common_virtio_gpu_t *dev, uint32_t bit)
{
    switch(bit)
    {
    case HS_COMMON_VIRTIO_GPU_F_VIRGL:
        return virtio_gpu_caps_virgl(dev);
    case HS_COMMON_VIRTIO_GPU_F_EDID:
        return virtio_gpu_caps_edid(dev);
    case HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID:
        return virtio_gpu_caps_uuid(dev);
    case HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB:
        return virtio_gpu_caps_blob(dev);
    case HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT:
        return virtio_gpu_caps_context(dev);
    case HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT:
        return virtio_gpu_caps_blob_alignment(dev);
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_gpu_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 6u; bit++)
    {
        if(virtio_gpu_offered_locked(dev, bit))
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_gpu_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    (void)base;
    if(dev == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT) &&
       !hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_GPU_F_VIRGL))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT) &&
       !hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_gpu_features_commit_cb(void *usr, hs_common_virtio_device_t *base, bool legacy)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    (void)legacy;
    if(dev == NULL || base == NULL)
    {
        return;
    }
    hs_common_virtio_device_queues_refresh_locked(base);
}

uint32_t virtio_gpu_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return VIRTIO_GPU_CONFIG_SIZE;
}

bool virtio_gpu_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_GPU_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_GPU_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u32(image + 0, dev->pending_events & VIRTIO_GPU_EVENT_DISPLAY,
            legacy_native);
    hs_common_virtio_encode_u32(image + 4, 0, legacy_native);
    hs_common_virtio_encode_u32(image + 8, dev->num_scanouts, legacy_native);
    hs_common_virtio_encode_u32(image + 12, dev->num_capsets, legacy_native);
    uint32_t align = virtio_gpu_caps_blob_alignment(dev) ? dev->blob_alignment : 0;
    hs_common_virtio_encode_u32(image + 16, align, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_gpu_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_GPU_CONFIG_SIZE)
    {
        return false;
    }
    if(offset < 8u && offset + len > 4u)
    {
        uint8_t value[4] = { 0, 0, 0, 0 };
        for(uint32_t i = 0; i < (uint32_t)len; i++)
        {
            uint32_t pos = offset + i;
            if(pos >= 4u && pos < 8u)
            {
                value[pos - 4u] = buf[i];
            }
        }
        uint32_t bits = hs_common_virtio_decode_u32(value, legacy_native);
        if((bits & VIRTIO_GPU_EVENT_DISPLAY) != 0 &&
           (dev->pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0)
        {
            dev->pending_events &= ~VIRTIO_GPU_EVENT_DISPLAY;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->pending_events |= VIRTIO_GPU_EVENT_DISPLAY;
                return false;
            }
        }
    }
    return true;
}

uint32_t virtio_gpu_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    (void)base;
    if(dev == NULL || index > 1u)
    {
        return 0;
    }
    return dev->queue_size;
}

uint32_t virtio_gpu_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)usr;
    (void)base;
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_GPU_ROLE_CONTROL;
    }
    if(index == 1u)
    {
        return HS_COMMON_VIRTIO_GPU_ROLE_CURSOR;
    }
    return 0;
}

bool virtio_gpu_shm_exists(const hs_common_virtio_gpu_t *dev)
{
    uint64_t base = 0, length = 0;
    return virtio_gpu_shm_get(dev, &base, &length);
}

bool virtio_gpu_shm_get(const hs_common_virtio_gpu_t *dev, uint64_t *base,
        uint64_t *length)
{
    if(dev == NULL || dev->backend == NULL)
    {
        return false;
    }
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    uint64_t bbase = 0, blen = 0;
    if(b->get_shm_region != NULL)
    {
        int ret = b->get_shm_region(b->usr, VIRTIO_GPU_SHM_ID_HOST_VISIBLE, &bbase, &blen);
        if(ret < 0 || blen == 0)
        {
            return false;
        }
    }
    else if(dev->caps.has_host_visible_shm != 0 && dev->caps.host_visible_shm_size > 0)
    {
        bbase = 0;
        blen = dev->caps.host_visible_shm_size;
    }
    else
    {
        return false;
    }
    if(blen == 0 || !hs_common_virtio_range_valid(bbase, blen))
    {
        return false;
    }
    if(base != NULL)
    {
        *base = bbase;
    }
    if(length != NULL)
    {
        *length = blen;
    }
    return true;
}

bool virtio_gpu_get_shm_region_cb(void *usr, const hs_common_virtio_device_t *base,
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    (void)base;
    if(dev == NULL || shmid != VIRTIO_GPU_SHM_ID_HOST_VISIBLE)
    {
        return false;
    }
    return virtio_gpu_shm_get(dev, base_out, length_out);
}

void hs_common_virtio_gpu_event_display_set_locked(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->deferred_display_event = 1;
        return;
    }
    if((dev->pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0)
    {
        dev->deferred_display_event = 0;
        return;
    }
    dev->pending_events |= VIRTIO_GPU_EVENT_DISPLAY;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
       HS_COMMON_VIRTIO_OK)
    {
        dev->pending_events &= ~VIRTIO_GPU_EVENT_DISPLAY;
        dev->deferred_display_event = 1;
    }
    else
    {
        dev->deferred_display_event = 0;
    }
}

void hs_common_virtio_gpu_event_display_set(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_gpu_event_display_set_locked(dev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void virtio_gpu_apply_deferred_event_locked(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL || dev->deferred_display_event == 0)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if((dev->pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0)
    {
        dev->deferred_display_event = 0;
        return;
    }
    dev->pending_events |= VIRTIO_GPU_EVENT_DISPLAY;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) ==
       HS_COMMON_VIRTIO_OK)
    {
        dev->deferred_display_event = 0;
    }
    else
    {
        dev->pending_events &= ~VIRTIO_GPU_EVENT_DISPLAY;
    }
}

static void virtio_gpu_event_cb(void *poll_ctx, uint32_t event_mask)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)poll_ctx;
    if(dev == NULL || event_mask == 0)
    {
        return;
    }
    if((event_mask & VIRTIO_GPU_EVENT_DISPLAY) != 0)
    {
        hs_common_virtio_gpu_event_display_set_locked(dev);
    }
}

void virtio_gpu_poll_events_locked(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL || dev->backend == NULL || dev->backend->poll_events == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base) ||
       !hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if((dev->pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0 ||
       dev->deferred_display_event != 0)
    {
        return;
    }
    (void)dev->backend->poll_events(dev->backend->usr, virtio_gpu_event_cb, dev);
}
