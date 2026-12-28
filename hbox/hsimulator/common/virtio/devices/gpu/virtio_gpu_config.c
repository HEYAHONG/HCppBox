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

static bool hs_common_virtio_gpu_caps_virgl(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.virgl != 0 &&
           b->ctx_create != NULL && b->ctx_destroy != NULL &&
           b->ctx_attach_resource != NULL && b->ctx_detach_resource != NULL &&
           b->resource_create_3d != NULL && b->transfer_3d != NULL &&
           b->submit_3d != NULL;
}

static bool hs_common_virtio_gpu_caps_edid(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.edid != 0 && b->get_edid != NULL;
}

static bool hs_common_virtio_gpu_caps_uuid(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.resource_uuid != 0 && b->resource_uuid != NULL;
}

static bool hs_common_virtio_gpu_caps_blob(const hs_common_virtio_gpu_t *dev)
{
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    return b != NULL && dev->caps.resource_blob != 0 &&
           b->resource_create_blob != NULL && b->map_blob != NULL &&
           b->unmap_blob != NULL;
}

static bool hs_common_virtio_gpu_caps_context(const hs_common_virtio_gpu_t *dev)
{
    return dev->caps.context_init != 0 && hs_common_virtio_gpu_caps_virgl(dev);
}

static bool hs_common_virtio_gpu_caps_blob_alignment(const hs_common_virtio_gpu_t *dev)
{
    return dev->caps.blob_alignment_valid != 0 && hs_common_virtio_gpu_caps_blob(dev) &&
           dev->blob_alignment != 0;
}

bool virtio_gpu_offered_locked(const hs_common_virtio_gpu_t *dev, uint32_t bit)
{
    switch(bit)
    {
    case HS_COMMON_VIRTIO_GPU_F_VIRGL:
        return hs_common_virtio_gpu_caps_virgl(dev);
    case HS_COMMON_VIRTIO_GPU_F_EDID:
        return hs_common_virtio_gpu_caps_edid(dev);
    case HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID:
        return hs_common_virtio_gpu_caps_uuid(dev);
    case HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB:
        return hs_common_virtio_gpu_caps_blob(dev);
    case HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT:
        return hs_common_virtio_gpu_caps_context(dev);
    case HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT:
        return hs_common_virtio_gpu_caps_blob_alignment(dev);
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_gpu_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 6u; bit++)
    {
        if(virtio_gpu_offered_locked(d, bit))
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

hs_common_virtio_error_t virtio_gpu_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || guest == NULL)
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

void virtio_gpu_features_commit_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    (void)legacy;
    if(d == NULL || dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_queues_refresh_locked(dev);
}

uint32_t virtio_gpu_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return VIRTIO_GPU_CONFIG_SIZE;
}

bool virtio_gpu_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_GPU_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_GPU_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u32(image + 0, d->pending_events & VIRTIO_GPU_EVENT_DISPLAY,
            legacy_native);
    hs_common_virtio_encode_u32(image + 4, 0, legacy_native);
    hs_common_virtio_encode_u32(image + 8, d->num_scanouts, legacy_native);
    hs_common_virtio_encode_u32(image + 12, d->num_capsets, legacy_native);
    uint32_t align = hs_common_virtio_gpu_caps_blob_alignment(d) ? d->blob_alignment : 0;
    hs_common_virtio_encode_u32(image + 16, align, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_gpu_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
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
           (d->pending_events & VIRTIO_GPU_EVENT_DISPLAY) != 0)
        {
            d->pending_events &= ~VIRTIO_GPU_EVENT_DISPLAY;
            if(hs_common_virtio_device_config_changed_locked(&d->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                d->pending_events |= VIRTIO_GPU_EVENT_DISPLAY;
                return false;
            }
        }
    }
    return true;
}

uint32_t virtio_gpu_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || index > 1u)
    {
        return 0;
    }
    return d->queue_size;
}

uint32_t virtio_gpu_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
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
        int ret = b->get_shm_region((hs_common_virtio_gpu_t *)dev, VIRTIO_GPU_SHM_ID_HOST_VISIBLE, &bbase, &blen);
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

bool virtio_gpu_get_shm_region_cb(hs_common_virtio_device_t *dev, 
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || shmid != VIRTIO_GPU_SHM_ID_HOST_VISIBLE)
    {
        return false;
    }
    return virtio_gpu_shm_get(d, base_out, length_out);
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

static void hs_common_virtio_gpu_event_cb(hs_common_virtio_gpu_t *dev, uint32_t event_mask)
{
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
    (void)dev->backend->poll_events(dev, hs_common_virtio_gpu_event_cb, dev);
}


void hs_common_virtio_gpu_runtime_init(hs_common_virtio_gpu_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_gpu_runtime_set_io(hs_common_virtio_gpu_runtime_t *runtime,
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

void hs_common_virtio_gpu_runtime_get_io(const hs_common_virtio_gpu_runtime_t *runtime,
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

void hs_common_virtio_gpu_runtime_set_transport_version(
        hs_common_virtio_gpu_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_gpu_runtime_get_transport_version(
        const hs_common_virtio_gpu_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_gpu_backend_init(hs_common_virtio_gpu_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_gpu_backend_set_usr(hs_common_virtio_gpu_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_gpu_backend_get_usr(
        const hs_common_virtio_gpu_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_gpu_virtio_gpu_ctrl_hdr_init(struct virtio_gpu_ctrl_hdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_rect_init(struct virtio_gpu_rect *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_cursor_pos_init(struct virtio_gpu_cursor_pos *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_update_cursor_init(struct virtio_gpu_update_cursor *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_create_2d_init(struct virtio_gpu_resource_create_2d *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_unref_init(struct virtio_gpu_resource_unref *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_set_scanout_init(struct virtio_gpu_set_scanout *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_flush_init(struct virtio_gpu_resource_flush *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_transfer_to_host_2d_init(struct virtio_gpu_transfer_to_host_2d *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_attach_backing_init(struct virtio_gpu_resource_attach_backing *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_mem_entry_init(struct virtio_gpu_mem_entry *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_detach_backing_init(struct virtio_gpu_resource_detach_backing *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_display_one_init(struct virtio_gpu_display_one *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resp_display_info_init(struct virtio_gpu_resp_display_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_get_edid_init(struct virtio_gpu_get_edid *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resp_edid_init(struct virtio_gpu_resp_edid *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_get_capset_info_init(struct virtio_gpu_get_capset_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resp_capset_info_init(struct virtio_gpu_resp_capset_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_get_capset_init(struct virtio_gpu_get_capset *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_assign_uuid_init(struct virtio_gpu_resource_assign_uuid *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resp_resource_uuid_init(struct virtio_gpu_resp_resource_uuid *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_create_blob_init(struct virtio_gpu_resource_create_blob *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_set_scanout_blob_init(struct virtio_gpu_set_scanout_blob *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_map_blob_init(struct virtio_gpu_resource_map_blob *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resp_map_info_init(struct virtio_gpu_resp_map_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_unmap_blob_init(struct virtio_gpu_resource_unmap_blob *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_box_init(struct virtio_gpu_box *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_resource_create_3d_init(struct virtio_gpu_resource_create_3d *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_ctx_create_init(struct virtio_gpu_ctx_create *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_ctx_destroy_init(struct virtio_gpu_ctx_destroy *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_ctx_resource_init(struct virtio_gpu_ctx_resource *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_transfer_host_3d_init(struct virtio_gpu_transfer_host_3d *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_gpu_virtio_gpu_cmd_submit_init(struct virtio_gpu_cmd_submit *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}


void hs_common_virtio_gpu_cursor_pos_init(hs_common_virtio_gpu_cursor_pos_t *pos)
{
    if(pos == NULL) { return; }
    memset(pos, 0, sizeof(*pos));
}
void hs_common_virtio_gpu_cursor_pos_set(hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t scanout_id, uint32_t x, uint32_t y)
{
    if(pos == NULL) { return; }
    pos->scanout_id = scanout_id;
    pos->x = x;
    pos->y = y;
}
void hs_common_virtio_gpu_cursor_pos_get(const hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t *scanout_id, uint32_t *x, uint32_t *y)
{
    if(scanout_id != NULL) { *scanout_id = pos != NULL ? pos->scanout_id : 0u; }
    if(x != NULL) { *x = pos != NULL ? pos->x : 0u; }
    if(y != NULL) { *y = pos != NULL ? pos->y : 0u; }
}
void hs_common_virtio_gpu_rect_init(hs_common_virtio_gpu_rect_t *rect)
{
    if(rect == NULL) { return; }
    memset(rect, 0, sizeof(*rect));
}
void hs_common_virtio_gpu_rect_set(hs_common_virtio_gpu_rect_t *rect,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    if(rect == NULL) { return; }
    rect->x = x; rect->y = y; rect->width = width; rect->height = height;
}
void hs_common_virtio_gpu_rect_get(const hs_common_virtio_gpu_rect_t *rect,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height)
{
    if(x != NULL) { *x = rect != NULL ? rect->x : 0u; }
    if(y != NULL) { *y = rect != NULL ? rect->y : 0u; }
    if(width != NULL) { *width = rect != NULL ? rect->width : 0u; }
    if(height != NULL) { *height = rect != NULL ? rect->height : 0u; }
}
void hs_common_virtio_gpu_mem_entry_init(hs_common_virtio_gpu_mem_entry_t *entry)
{
    if(entry == NULL) { return; }
    memset(entry, 0, sizeof(*entry));
}
void hs_common_virtio_gpu_mem_entry_set(hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t addr, uint32_t length)
{
    if(entry == NULL) { return; }
    entry->addr = addr; entry->length = length;
}
void hs_common_virtio_gpu_mem_entry_get(const hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t *addr, uint32_t *length)
{
    if(addr != NULL) { *addr = entry != NULL ? entry->addr : 0u; }
    if(length != NULL) { *length = entry != NULL ? entry->length : 0u; }
}
void hs_common_virtio_gpu_resource_create_3d_init(
        hs_common_virtio_gpu_resource_create_3d_t *args)
{
    if(args == NULL) { return; }
    memset(args, 0, sizeof(*args));
}
void hs_common_virtio_gpu_resource_create_3d_set_identity(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t resource_id, uint32_t target, uint32_t format, uint32_t bind)
{
    if(args == NULL) { return; }
    args->resource_id = resource_id; args->target = target;
    args->format = format; args->bind = bind;
}
void hs_common_virtio_gpu_resource_create_3d_get_identity(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *resource_id, uint32_t *target, uint32_t *format, uint32_t *bind)
{
    if(resource_id != NULL) { *resource_id = args != NULL ? args->resource_id : 0u; }
    if(target != NULL) { *target = args != NULL ? args->target : 0u; }
    if(format != NULL) { *format = args != NULL ? args->format : 0u; }
    if(bind != NULL) { *bind = args != NULL ? args->bind : 0u; }
}
void hs_common_virtio_gpu_resource_create_3d_set_geometry(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t width, uint32_t height, uint32_t depth, uint32_t array_size)
{
    if(args == NULL) { return; }
    args->width = width; args->height = height; args->depth = depth;
    args->array_size = array_size;
}
void hs_common_virtio_gpu_resource_create_3d_get_geometry(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *width, uint32_t *height, uint32_t *depth, uint32_t *array_size)
{
    if(width != NULL) { *width = args != NULL ? args->width : 0u; }
    if(height != NULL) { *height = args != NULL ? args->height : 0u; }
    if(depth != NULL) { *depth = args != NULL ? args->depth : 0u; }
    if(array_size != NULL) { *array_size = args != NULL ? args->array_size : 0u; }
}
void hs_common_virtio_gpu_resource_create_3d_set_sampling(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t last_level, uint32_t nr_samples, uint32_t flags)
{
    if(args == NULL) { return; }
    args->last_level = last_level; args->nr_samples = nr_samples; args->flags = flags;
}
void hs_common_virtio_gpu_resource_create_3d_get_sampling(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *last_level, uint32_t *nr_samples, uint32_t *flags)
{
    if(last_level != NULL) { *last_level = args != NULL ? args->last_level : 0u; }
    if(nr_samples != NULL) { *nr_samples = args != NULL ? args->nr_samples : 0u; }
    if(flags != NULL) { *flags = args != NULL ? args->flags : 0u; }
}
void hs_common_virtio_gpu_transfer_host_3d_init(
        hs_common_virtio_gpu_transfer_host_3d_t *args)
{
    if(args == NULL) { return; }
    memset(args, 0, sizeof(*args));
}
void hs_common_virtio_gpu_transfer_host_3d_set_box(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t h, uint32_t d)
{
    if(args == NULL) { return; }
    args->x = x; args->y = y; args->z = z; args->w = w; args->h = h; args->d = d;
}
void hs_common_virtio_gpu_transfer_host_3d_get_box(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t *x, uint32_t *y, uint32_t *z, uint32_t *w, uint32_t *h, uint32_t *d)
{
    if(x != NULL) { *x = args != NULL ? args->x : 0u; }
    if(y != NULL) { *y = args != NULL ? args->y : 0u; }
    if(z != NULL) { *z = args != NULL ? args->z : 0u; }
    if(w != NULL) { *w = args != NULL ? args->w : 0u; }
    if(h != NULL) { *h = args != NULL ? args->h : 0u; }
    if(d != NULL) { *d = args != NULL ? args->d : 0u; }
}
void hs_common_virtio_gpu_transfer_host_3d_set_buffer(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t offset, uint32_t resource_id, uint32_t level,
        uint32_t stride, uint32_t layer_stride)
{
    if(args == NULL) { return; }
    args->offset = offset; args->resource_id = resource_id; args->level = level;
    args->stride = stride; args->layer_stride = layer_stride;
}
void hs_common_virtio_gpu_transfer_host_3d_get_buffer(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t *offset, uint32_t *resource_id, uint32_t *level,
        uint32_t *stride, uint32_t *layer_stride)
{
    if(offset != NULL) { *offset = args != NULL ? args->offset : 0u; }
    if(resource_id != NULL) { *resource_id = args != NULL ? args->resource_id : 0u; }
    if(level != NULL) { *level = args != NULL ? args->level : 0u; }
    if(stride != NULL) { *stride = args != NULL ? args->stride : 0u; }
    if(layer_stride != NULL) { *layer_stride = args != NULL ? args->layer_stride : 0u; }
}
void hs_common_virtio_gpu_scanout_cfg_init(hs_common_virtio_gpu_scanout_cfg_t *cfg)
{
    if(cfg == NULL) { return; }
    memset(cfg, 0, sizeof(*cfg));
}
void hs_common_virtio_gpu_scanout_cfg_set_rect(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    if(cfg == NULL) { return; }
    cfg->x = x; cfg->y = y; cfg->width = width; cfg->height = height;
}
void hs_common_virtio_gpu_scanout_cfg_get_rect(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height)
{
    if(x != NULL) { *x = cfg != NULL ? cfg->x : 0u; }
    if(y != NULL) { *y = cfg != NULL ? cfg->y : 0u; }
    if(width != NULL) { *width = cfg != NULL ? cfg->width : 0u; }
    if(height != NULL) { *height = cfg != NULL ? cfg->height : 0u; }
}
void hs_common_virtio_gpu_scanout_cfg_set_target(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t resource_id, uint32_t enabled)
{
    if(cfg == NULL) { return; }
    cfg->resource_id = resource_id; cfg->enabled = enabled;
}
void hs_common_virtio_gpu_scanout_cfg_get_target(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *resource_id, uint32_t *enabled)
{
    if(resource_id != NULL) { *resource_id = cfg != NULL ? cfg->resource_id : 0u; }
    if(enabled != NULL) { *enabled = cfg != NULL ? cfg->enabled : 0u; }
}
void hs_common_virtio_gpu_caps_init(hs_common_virtio_gpu_caps_t *caps)
{
    if(caps == NULL) { return; }
    memset(caps, 0, sizeof(*caps));
}
void hs_common_virtio_gpu_caps_set_features(hs_common_virtio_gpu_caps_t *caps,
        bool virgl, bool edid, bool resource_uuid, bool resource_blob,
        bool context_init, bool blob_alignment_valid, bool has_host_visible_shm)
{
    if(caps == NULL) { return; }
    caps->virgl = virgl ? 1u : 0u;
    caps->edid = edid ? 1u : 0u;
    caps->resource_uuid = resource_uuid ? 1u : 0u;
    caps->resource_blob = resource_blob ? 1u : 0u;
    caps->context_init = context_init ? 1u : 0u;
    caps->blob_alignment_valid = blob_alignment_valid ? 1u : 0u;
    caps->has_host_visible_shm = has_host_visible_shm ? 1u : 0u;
    caps->reserved = 0u;
}
void hs_common_virtio_gpu_caps_get_features(const hs_common_virtio_gpu_caps_t *caps,
        bool *virgl, bool *edid, bool *resource_uuid, bool *resource_blob,
        bool *context_init, bool *blob_alignment_valid, bool *has_host_visible_shm)
{
    if(virgl != NULL) { *virgl = caps != NULL && caps->virgl != 0; }
    if(edid != NULL) { *edid = caps != NULL && caps->edid != 0; }
    if(resource_uuid != NULL) { *resource_uuid = caps != NULL && caps->resource_uuid != 0; }
    if(resource_blob != NULL) { *resource_blob = caps != NULL && caps->resource_blob != 0; }
    if(context_init != NULL) { *context_init = caps != NULL && caps->context_init != 0; }
    if(blob_alignment_valid != NULL) {
        *blob_alignment_valid = caps != NULL && caps->blob_alignment_valid != 0;
    }
    if(has_host_visible_shm != NULL) {
        *has_host_visible_shm = caps != NULL && caps->has_host_visible_shm != 0;
    }
}
void hs_common_virtio_gpu_caps_set_config(hs_common_virtio_gpu_caps_t *caps,
        uint32_t num_scanouts, uint32_t num_capsets, uint32_t blob_alignment,
        uint32_t max_capset_size, uint64_t host_visible_shm_size)
{
    if(caps == NULL) { return; }
    caps->num_scanouts = num_scanouts; caps->num_capsets = num_capsets;
    caps->blob_alignment = blob_alignment; caps->max_capset_size = max_capset_size;
    caps->host_visible_shm_size = host_visible_shm_size;
}
void hs_common_virtio_gpu_caps_get_config(const hs_common_virtio_gpu_caps_t *caps,
        uint32_t *num_scanouts, uint32_t *num_capsets, uint32_t *blob_alignment,
        uint32_t *max_capset_size, uint64_t *host_visible_shm_size)
{
    if(num_scanouts != NULL) { *num_scanouts = caps != NULL ? caps->num_scanouts : 0u; }
    if(num_capsets != NULL) { *num_capsets = caps != NULL ? caps->num_capsets : 0u; }
    if(blob_alignment != NULL) { *blob_alignment = caps != NULL ? caps->blob_alignment : 0u; }
    if(max_capset_size != NULL) { *max_capset_size = caps != NULL ? caps->max_capset_size : 0u; }
    if(host_visible_shm_size != NULL) {
        *host_visible_shm_size = caps != NULL ? caps->host_visible_shm_size : 0u;
    }
}
void hs_common_virtio_gpu_backend_set_caps_display(
        hs_common_virtio_gpu_backend_t *backend,
        const hs_common_virtio_gpu_caps_t *caps,
        uint32_t queue_size, uint32_t max_resources,
        uint32_t max_backing_entries, uint32_t max_contexts,
        int (*get_caps)(hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_caps_t *caps),
        int (*get_shm_region)(hs_common_virtio_gpu_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (*get_display_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, hs_common_virtio_gpu_scanout_cfg_t *info),
        int (*get_edid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, uint8_t edid[1024], uint32_t *size),
        int (*get_capset_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t index, uint32_t *capset_id, uint32_t *max_version,
                uint32_t *max_size),
        int (*read_capset)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t capset_id, uint32_t version, uint32_t offset,
                uint8_t *buf, uint32_t len, uint32_t *copied))
{
    if(backend == NULL) { return; }
    if(caps != NULL) { backend->caps = *caps; } else { hs_common_virtio_gpu_caps_init(&backend->caps); }
    backend->queue_size = queue_size;
    backend->max_resources = max_resources;
    backend->max_backing_entries = max_backing_entries;
    backend->max_contexts = max_contexts;
    backend->get_caps = get_caps;
    backend->get_shm_region = get_shm_region;
    backend->get_display_info = get_display_info;
    backend->get_edid = get_edid;
    backend->get_capset_info = get_capset_info;
    backend->read_capset = read_capset;
}
void hs_common_virtio_gpu_backend_get_caps_display(
        const hs_common_virtio_gpu_backend_t *backend,
        hs_common_virtio_gpu_caps_t *caps,
        uint32_t *queue_size, uint32_t *max_resources,
        uint32_t *max_backing_entries, uint32_t *max_contexts,
        int (**get_caps)(hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_caps_t *caps),
        int (**get_shm_region)(hs_common_virtio_gpu_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (**get_display_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, hs_common_virtio_gpu_scanout_cfg_t *info),
        int (**get_edid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, uint8_t edid[1024], uint32_t *size),
        int (**get_capset_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t index, uint32_t *capset_id, uint32_t *max_version,
                uint32_t *max_size),
        int (**read_capset)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t capset_id, uint32_t version, uint32_t offset,
                uint8_t *buf, uint32_t len, uint32_t *copied))
{
    if(caps != NULL) {
        if(backend != NULL) { *caps = backend->caps; } else { hs_common_virtio_gpu_caps_init(caps); }
    }
    if(queue_size != NULL) { *queue_size = backend != NULL ? backend->queue_size : 0u; }
    if(max_resources != NULL) { *max_resources = backend != NULL ? backend->max_resources : 0u; }
    if(max_backing_entries != NULL) { *max_backing_entries = backend != NULL ? backend->max_backing_entries : 0u; }
    if(max_contexts != NULL) { *max_contexts = backend != NULL ? backend->max_contexts : 0u; }
    if(get_caps != NULL) { *get_caps = backend != NULL ? backend->get_caps : NULL; }
    if(get_shm_region != NULL) { *get_shm_region = backend != NULL ? backend->get_shm_region : NULL; }
    if(get_display_info != NULL) { *get_display_info = backend != NULL ? backend->get_display_info : NULL; }
    if(get_edid != NULL) { *get_edid = backend != NULL ? backend->get_edid : NULL; }
    if(get_capset_info != NULL) { *get_capset_info = backend != NULL ? backend->get_capset_info : NULL; }
    if(read_capset != NULL) { *read_capset = backend != NULL ? backend->read_capset : NULL; }
}
void hs_common_virtio_gpu_backend_set_scanout_cursor(
        hs_common_virtio_gpu_backend_t *backend,
        int (*set_scanout)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, const hs_common_virtio_gpu_scanout_cfg_t *cfg,
                uint32_t format, const uint32_t strides[4], const uint32_t offsets[4],
                uint64_t blob_size),
        int (*flush)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, const hs_common_virtio_gpu_rect_t *rect),
        int (*cursor_update)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos,
                uint32_t resource_id, uint32_t hot_x, uint32_t hot_y),
        int (*cursor_move)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos))
{
    if(backend == NULL) { return; }
    backend->set_scanout = set_scanout;
    backend->flush = flush;
    backend->cursor_update = cursor_update;
    backend->cursor_move = cursor_move;
}
void hs_common_virtio_gpu_backend_get_scanout_cursor(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**set_scanout)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, const hs_common_virtio_gpu_scanout_cfg_t *cfg,
                uint32_t format, const uint32_t strides[4], const uint32_t offsets[4],
                uint64_t blob_size),
        int (**flush)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, const hs_common_virtio_gpu_rect_t *rect),
        int (**cursor_update)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos,
                uint32_t resource_id, uint32_t hot_x, uint32_t hot_y),
        int (**cursor_move)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos))
{
    if(set_scanout != NULL) { *set_scanout = backend != NULL ? backend->set_scanout : NULL; }
    if(flush != NULL) { *flush = backend != NULL ? backend->flush : NULL; }
    if(cursor_update != NULL) { *cursor_update = backend != NULL ? backend->cursor_update : NULL; }
    if(cursor_move != NULL) { *cursor_move = backend != NULL ? backend->cursor_move : NULL; }
}
void hs_common_virtio_gpu_backend_set_resource_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
int (*resource_create_2d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint32_t format, uint32_t width, uint32_t height),
int (*resource_unref)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, int is_blob, int is_3d),
int (*resource_attach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, const hs_common_virtio_gpu_mem_entry_t *entries, uint32_t nr_entries),
int (*resource_detach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id),
int (*resource_write)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, const uint8_t *data, uint32_t len),
int (*resource_read)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, uint8_t *data, uint32_t len),
int (*resource_create_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint32_t blob_mem, uint32_t blob_flags, uint64_t blob_id, uint64_t size),
int (*resource_uuid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint8_t uuid[16]),
int (*map_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, uint32_t *map_info),
int (*unmap_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id))
{
    if(backend == NULL) { return; }
    backend->resource_create_2d = resource_create_2d;
    backend->resource_unref = resource_unref;
    backend->resource_attach_backing = resource_attach_backing;
    backend->resource_detach_backing = resource_detach_backing;
    backend->resource_write = resource_write;
    backend->resource_read = resource_read;
    backend->resource_create_blob = resource_create_blob;
    backend->resource_uuid = resource_uuid;
    backend->map_blob = map_blob;
    backend->unmap_blob = unmap_blob;
}
void hs_common_virtio_gpu_backend_get_resource_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
int (**resource_create_2d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint32_t format, uint32_t width, uint32_t height),
int (**resource_unref)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, int is_blob, int is_3d),
int (**resource_attach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, const hs_common_virtio_gpu_mem_entry_t *entries, uint32_t nr_entries),
int (**resource_detach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id),
int (**resource_write)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, const uint8_t *data, uint32_t len),
int (**resource_read)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, uint8_t *data, uint32_t len),
int (**resource_create_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint32_t blob_mem, uint32_t blob_flags, uint64_t blob_id, uint64_t size),
int (**resource_uuid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint8_t uuid[16]),
int (**map_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset, uint32_t *map_info),
int (**unmap_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id))
{
    if(resource_create_2d != NULL) { *resource_create_2d = backend != NULL ? backend->resource_create_2d : NULL; }
    if(resource_unref != NULL) { *resource_unref = backend != NULL ? backend->resource_unref : NULL; }
    if(resource_attach_backing != NULL) { *resource_attach_backing = backend != NULL ? backend->resource_attach_backing : NULL; }
    if(resource_detach_backing != NULL) { *resource_detach_backing = backend != NULL ? backend->resource_detach_backing : NULL; }
    if(resource_write != NULL) { *resource_write = backend != NULL ? backend->resource_write : NULL; }
    if(resource_read != NULL) { *resource_read = backend != NULL ? backend->resource_read : NULL; }
    if(resource_create_blob != NULL) { *resource_create_blob = backend != NULL ? backend->resource_create_blob : NULL; }
    if(resource_uuid != NULL) { *resource_uuid = backend != NULL ? backend->resource_uuid : NULL; }
    if(map_blob != NULL) { *map_blob = backend != NULL ? backend->map_blob : NULL; }
    if(unmap_blob != NULL) { *unmap_blob = backend != NULL ? backend->unmap_blob : NULL; }
}
void hs_common_virtio_gpu_backend_set_3d_context_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
int (*ctx_create)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t context_init, const char *debug_name),
int (*ctx_destroy)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id),
int (*ctx_attach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id),
int (*ctx_detach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id),
int (*resource_create_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, const hs_common_virtio_gpu_resource_create_3d_t *args),
int (*transfer_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, const hs_common_virtio_guest_mem_t *mem, uint32_t ctx_id, uint32_t resource_id, const hs_common_virtio_gpu_transfer_host_3d_t *args, int to_host),
int (*submit_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, const uint8_t *cmd, uint32_t size))
{
    if(backend == NULL) { return; }
    backend->ctx_create = ctx_create;
    backend->ctx_destroy = ctx_destroy;
    backend->ctx_attach_resource = ctx_attach_resource;
    backend->ctx_detach_resource = ctx_detach_resource;
    backend->resource_create_3d = resource_create_3d;
    backend->transfer_3d = transfer_3d;
    backend->submit_3d = submit_3d;
}
void hs_common_virtio_gpu_backend_get_3d_context_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
int (**ctx_create)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t context_init, const char *debug_name),
int (**ctx_destroy)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id),
int (**ctx_attach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id),
int (**ctx_detach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id),
int (**resource_create_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, const hs_common_virtio_gpu_resource_create_3d_t *args),
int (**transfer_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, const hs_common_virtio_guest_mem_t *mem, uint32_t ctx_id, uint32_t resource_id, const hs_common_virtio_gpu_transfer_host_3d_t *args, int to_host),
int (**submit_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, const uint8_t *cmd, uint32_t size))
{
    if(ctx_create != NULL) { *ctx_create = backend != NULL ? backend->ctx_create : NULL; }
    if(ctx_destroy != NULL) { *ctx_destroy = backend != NULL ? backend->ctx_destroy : NULL; }
    if(ctx_attach_resource != NULL) { *ctx_attach_resource = backend != NULL ? backend->ctx_attach_resource : NULL; }
    if(ctx_detach_resource != NULL) { *ctx_detach_resource = backend != NULL ? backend->ctx_detach_resource : NULL; }
    if(resource_create_3d != NULL) { *resource_create_3d = backend != NULL ? backend->resource_create_3d : NULL; }
    if(transfer_3d != NULL) { *transfer_3d = backend != NULL ? backend->transfer_3d : NULL; }
    if(submit_3d != NULL) { *submit_3d = backend != NULL ? backend->submit_3d : NULL; }
}

void hs_common_virtio_gpu_backend_set_completion_events_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (*poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx))
{
    if(backend == NULL) { return; }
    backend->poll_completions = poll_completions;
    backend->poll_events = poll_events;
}
void hs_common_virtio_gpu_backend_get_completion_events_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (**poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx))
{
    if(poll_completions != NULL) {
        *poll_completions = backend != NULL ? backend->poll_completions : NULL;
    }
    if(poll_events != NULL) { *poll_events = backend != NULL ? backend->poll_events : NULL; }
}
void hs_common_virtio_gpu_backend_set_lifecycle_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        void (*cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_gpu_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_gpu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        void (**cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_gpu_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
