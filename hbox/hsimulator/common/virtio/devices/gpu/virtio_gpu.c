/***************************************************************
 * Name:      virtio_gpu.c
 * Purpose:   实现virtio-gpu设备包装、初始化与状态管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_gpu_internal.h"
#include <string.h>

uint64_t virtio_gpu_next_token_locked(hs_common_virtio_gpu_t *dev)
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

hs_common_virtio_gpu_resource_t *virtio_gpu_resource_find_locked(
        hs_common_virtio_gpu_t *dev, uint32_t resource_id)
{
    if(dev == NULL || resource_id == 0)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_resources; i++)
    {
        if(dev->resources[i].used != 0 &&
           dev->resources[i].resource_id == resource_id)
        {
            return &dev->resources[i];
        }
    }
    return NULL;
}

hs_common_virtio_gpu_context_t *virtio_gpu_context_find_locked(
        hs_common_virtio_gpu_t *dev, uint32_t ctx_id)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_contexts; i++)
    {
        if(dev->contexts[i].used != 0 && dev->contexts[i].ctx_id == ctx_id)
        {
            return &dev->contexts[i];
        }
    }
    return NULL;
}

hs_common_virtio_gpu_context_t *virtio_gpu_context_alloc_locked(
        hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_contexts; i++)
    {
        if(dev->contexts[i].used == 0)
        {
            return &dev->contexts[i];
        }
    }
    return NULL;
}

hs_common_virtio_gpu_resource_t *virtio_gpu_resource_alloc_locked(
        hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_resources; i++)
    {
        if(dev->resources[i].used == 0)
        {
            return &dev->resources[i];
        }
    }
    return NULL;
}

void virtio_gpu_resource_clear_locked(hs_common_virtio_gpu_resource_t *res)
{
    if(res == NULL)
    {
        return;
    }
    memset(res, 0, sizeof(*res));
}

bool virtio_gpu_format_valid(uint32_t format)
{
    switch(format)
    {
    case 1u: /* B8G8R8A8_UNORM */
    case 2u: /* B8G8R8X8_UNORM */
    case 3u: /* A8R8G8B8_UNORM */
    case 4u: /* X8R8G8B8_UNORM */
    case 67u: /* R8G8B8A8_UNORM */
    case 68u: /* X8B8G8R8_UNORM */
    case 121u: /* A8B8G8R8_UNORM */
    case 134u: /* R8G8B8X8_UNORM */
        return true;
    default:
        return false;
    }
}

void virtio_gpu_slot_release_locked(hs_common_virtio_gpu_slot_t *slot)
{
    if(slot == NULL)
    {
        return;
    }
    hs_common_virtio_gpu_t *dev = slot->dev;
    uint32_t qidx = slot->qidx;
    memset(slot, 0, sizeof(*slot));
    slot->dev = dev;
    slot->qidx = qidx;
}

hs_common_virtio_error_t virtio_gpu_complete_slot_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t used_len, bool has_write)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, slot->qidx);
    if(q == NULL)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = used_len;
    c.has_write = has_write ? 1u : 0u;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    virtio_gpu_slot_release_locked(slot);
    return err;
}

static void virtio_gpu_fill_hdr(const hs_common_virtio_gpu_slot_t *slot,
        uint8_t *buf, uint32_t type)
{
    bool fence = (slot->req_flags & VIRTIO_GPU_FLAG_FENCE) != 0;
    memset(buf, 0, 24);
    hs_common_virtio_encode_u32(buf + 0, type, false);
    hs_common_virtio_encode_u32(buf + 4, fence ? VIRTIO_GPU_FLAG_FENCE : 0, false);
    hs_common_virtio_encode_u64(buf + 8, fence ? slot->fence_id : 0, false);
    hs_common_virtio_encode_u32(buf + 16, slot->req_ctx_id, false);
    buf[20] = 0;
}

hs_common_virtio_error_t virtio_gpu_respond_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t resp_type, const uint8_t *payload,
        uint32_t payload_len)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t need = 24u + (uint64_t)payload_len;
    if(need > slot->chain.writable_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t hdr[24];
    virtio_gpu_fill_hdr(slot, hdr, resp_type);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, hdr, sizeof(hdr),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(payload_len > 0)
    {
        if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 24, payload,
                payload_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_gpu_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    return virtio_gpu_complete_slot_locked(dev, slot, (uint32_t)need, true);
}

hs_common_virtio_error_t virtio_gpu_respond_error_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t resp_type)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(slot->chain.writable_len < 24u)
    {
        return virtio_gpu_complete_slot_locked(dev, slot, 0, false);
    }
    uint8_t hdr[24];
    virtio_gpu_fill_hdr(slot, hdr, resp_type);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, hdr, sizeof(hdr),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return virtio_gpu_complete_slot_locked(dev, slot, 24, true);
}

int virtio_gpu_map_backend_error(int status)
{
    if(status == 0)
    {
        return HS_COMMON_VIRTIO_GPU_OK;
    }
    if(status >= 0x1200 && status <= 0x1205)
    {
        return status;
    }
    switch(status)
    {
    case -12:
    case -28:
        return HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY;
    case -22:
        return HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER;
    case -2:
    case -19:
        return HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID;
    default:
        return HS_COMMON_VIRTIO_GPU_ERR_UNSPEC;
    }
}

static void virtio_gpu_cleanup_locked(hs_common_virtio_gpu_t *dev, bool cancel_backend)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *slot = &dev->slots[i];
        if(slot->token != 0 && dev->backend != NULL &&
           dev->backend->cancel != NULL)
        {
            dev->backend->cancel(dev->backend->usr, slot->token, slot);
        }
        slot->token = 0;
        virtio_gpu_slot_release_locked(slot);
    }
    if(cancel_backend && dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
    memset(dev->resources, 0, sizeof(dev->resources));
    memset(dev->contexts, 0, sizeof(dev->contexts));
    memset(dev->scanouts, 0, sizeof(dev->scanouts));
    memset(dev->capsets, 0, sizeof(dev->capsets));
    dev->pending_events = 0;
    dev->deferred_display_event = 0;
}

hs_common_virtio_error_t virtio_gpu_ops_init_cb(void *usr)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_gpu_backend_t *b = dev->backend;
    dev->caps = b->caps;
    if(b->get_caps != NULL)
    {
        hs_common_virtio_gpu_caps_t tmp = dev->caps;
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
    if(dev->caps.num_scanouts < 1u || dev->caps.num_scanouts > VIRTIO_GPU_MAX_SCANOUTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->caps.num_capsets > HS_COMMON_VIRTIO_GPU_MAX_CAPSETS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->queue_size < 1u ||
       b->queue_size > HS_COMMON_VIRTIO_GPU_MAX_QUEUE_SIZE ||
       b->queue_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->queue_size = b->queue_size;
    dev->num_scanouts = dev->caps.num_scanouts;
    dev->num_capsets = dev->caps.num_capsets;
    dev->max_capset_size = dev->caps.max_capset_size;
    dev->max_resources = b->max_resources == 0 ? HS_COMMON_VIRTIO_GPU_MAX_RESOURCES : b->max_resources;
    if(dev->max_resources > HS_COMMON_VIRTIO_GPU_MAX_RESOURCES)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->max_backing_entries = b->max_backing_entries == 0 ?
            HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES : b->max_backing_entries;
    if(dev->max_backing_entries > HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->max_contexts = b->max_contexts == 0 ?
            HS_COMMON_VIRTIO_GPU_MAX_CONTEXTS : b->max_contexts;
    if(dev->max_contexts > HS_COMMON_VIRTIO_GPU_MAX_CONTEXTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->blob_alignment = 0;
    if(dev->caps.blob_alignment_valid != 0)
    {
        uint32_t a = dev->caps.blob_alignment;
        if(a == 0 || (a & (a - 1u)) != 0 || a > 0x80000000u)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        dev->blob_alignment = a;
    }
    for(uint32_t i = 0; i < 2u; i++)
    {
        memset(&dev->slots[i], 0, sizeof(dev->slots[i]));
        dev->slots[i].dev = dev;
        dev->slots[i].qidx = i;
    }
    memset(dev->resources, 0, sizeof(dev->resources));
    memset(dev->contexts, 0, sizeof(dev->contexts));
    memset(dev->scanouts, 0, sizeof(dev->scanouts));
    memset(dev->capsets, 0, sizeof(dev->capsets));
    dev->next_token = 0;
    dev->pending_events = 0;
    dev->deferred_display_event = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_gpu_ops_deinit_cb(void *usr)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_gpu_cleanup_locked(dev, true);
}

size_t hs_common_virtio_gpu_get_size(void)
{
    return sizeof(hs_common_virtio_gpu_t);
}

hs_common_virtio_error_t hs_common_virtio_gpu_init(hs_common_virtio_gpu_t *dev,
        const hs_common_virtio_gpu_backend_t *backend,
        const hs_common_virtio_gpu_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_GPU;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 20u;
    ops->queue_count_max = 2u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_gpu_get_features_cb;
    ops->validate_features = virtio_gpu_validate_features_cb;
    ops->features_commit = virtio_gpu_features_commit_cb;
    ops->config_size_get = virtio_gpu_config_size_cb;
    ops->config_read = virtio_gpu_config_read_cb;
    ops->config_write = virtio_gpu_config_write_cb;
    ops->queue_size_max_get = virtio_gpu_queue_size_max_get_cb;
    ops->queue_role_get = virtio_gpu_queue_role_get_cb;
    ops->get_shm_region = virtio_gpu_get_shm_region_cb;
    ops->queue_notify = virtio_gpu_queue_notify_cb;
    ops->queue_reset = virtio_gpu_queue_reset_cb;
    ops->reset = virtio_gpu_reset_cb;
    ops->loop = virtio_gpu_loop_cb;
    ops->init = virtio_gpu_ops_init_cb;
    ops->deinit = virtio_gpu_ops_deinit_cb;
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

void hs_common_virtio_gpu_deinit(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_gpu_loop(hs_common_virtio_gpu_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_gpu_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_gpu_cleanup_locked(dev, true);
}

hs_common_virtio_error_t virtio_gpu_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
    if(dev == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_gpu_slot_t *slot = &dev->slots[queue_index];
    if(slot->token != 0 && dev->backend != NULL && dev->backend->cancel != NULL)
    {
        dev->backend->cancel(dev->backend->usr, slot->token, slot);
    }
    slot->token = 0;
    virtio_gpu_slot_release_locked(slot);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_gpu_guest_read_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len)
{
    if(dev == NULL || token == 0 || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool valid = false;
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *s = &dev->slots[i];
        if(s->in_use && s->token == token && ctx == (void *)s)
        {
            valid = true;
            break;
        }
    }
    if(!valid)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_read(&dev->base.mem, addr, buf, len);
}

hs_common_virtio_error_t hs_common_virtio_gpu_guest_write_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    if(dev == NULL || token == 0 || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool valid = false;
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *s = &dev->slots[i];
        if(s->in_use && s->token == token && ctx == (void *)s)
        {
            valid = true;
            break;
        }
    }
    if(!valid)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_write(&dev->base.mem, addr, buf, len);
}

static void virtio_gpu_completion_cb(void *poll_ctx, uint64_t token,
        void *req_ctx, int status)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)poll_ctx;
    if(dev == NULL || token == 0)
    {
        return;
    }
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *s = &dev->slots[i];
        if(s->in_use && s->pending && s->token == token &&
           req_ctx == (void *)s && !s->completion_ready)
        {
            s->completion_status = status;
            s->completion_ready = 1;
            break;
        }
    }
}

hs_common_virtio_error_t virtio_gpu_handle_completion_locked(
        hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_slot_t *slot, int status)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(status == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->pending = 0;
    slot->completion_ready = 0;
    uint32_t op = slot->op;
    if(status != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                (uint32_t)virtio_gpu_map_backend_error(status));
    }
    uint8_t payload[1056];
    memset(payload, 0, sizeof(payload));
    switch(op)
    {
    case VIRTIO_GPU_OP_EDID:
        if(slot->edid_size > sizeof(slot->edid))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
        }
        hs_common_virtio_encode_u32(payload + 0, slot->edid_size, false);
        memset(payload + 4, 0, 4);
        memcpy(payload + 8, slot->edid, 1024);
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_EDID,
                payload, 1056u - 24u);
    case VIRTIO_GPU_OP_CREATE_2D:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_alloc_locked(dev);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
        }
        memset(res, 0, sizeof(*res));
        res->used = 1;
        res->resource_id = slot->resource_id;
        res->kind = 1;
        res->format = slot->format;
        res->width = slot->width;
        res->height = slot->height;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_ATTACH:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                slot->resource_id);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        res->backing_count = slot->nr_entries;
        res->backing_total = 0;
        uint32_t count = slot->nr_entries;
        if(count > HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES)
        {
            count = HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES;
        }
        for(uint32_t i = 0; i < count; i++)
        {
            res->backing[i] = slot->entries[i];
            res->backing_total += slot->entries[i].length;
        }
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_DETACH:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                slot->resource_id);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        memset(res->backing, 0, sizeof(res->backing));
        res->backing_count = 0;
        res->backing_total = 0;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_SET_SCANOUT:
    case VIRTIO_GPU_OP_SET_SCANOUT_BLOB:
    {
        hs_common_virtio_gpu_scanout_state_t *so = &dev->scanouts[slot->scanout_id];
        memset(so, 0, sizeof(*so));
        so->enabled = slot->scanout_cfg.enabled;
        so->resource_id = slot->scanout_cfg.resource_id;
        so->x = slot->scanout_cfg.x;
        so->y = slot->scanout_cfg.y;
        so->width = slot->scanout_cfg.width;
        so->height = slot->scanout_cfg.height;
        so->format = slot->scanout_format;
        memcpy(so->strides, slot->strides, sizeof(so->strides));
        memcpy(so->offsets, slot->offsets, sizeof(so->offsets));
        so->blob_size = slot->blob_size;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_FLUSH:
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    case VIRTIO_GPU_OP_CAPSET_INFO:
    {
        if(slot->capset_id < 1u || slot->capset_id > 5u)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
        }
        if(slot->capset_index < HS_COMMON_VIRTIO_GPU_MAX_CAPSETS)
        {
            hs_common_virtio_gpu_capset_cache_t *cache = &dev->capsets[slot->capset_index];
            cache->valid = 1;
            cache->capset_id = slot->capset_id;
            cache->max_version = slot->capset_max_version;
            cache->max_size = slot->capset_max_size;
        }
        hs_common_virtio_encode_u32(payload + 0, slot->capset_id, false);
        hs_common_virtio_encode_u32(payload + 4, slot->capset_max_version, false);
        hs_common_virtio_encode_u32(payload + 8, slot->capset_max_size, false);
        hs_common_virtio_encode_u32(payload + 12, 0, false);
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_CAPSET_INFO,
                payload, 16);
    }
    case VIRTIO_GPU_OP_UUID:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                slot->resource_id);
        if(res != NULL)
        {
            memcpy(res->uuid, slot->uuid, 16);
            res->uuid_valid = 1;
        }
        memcpy(payload, slot->uuid, 16);
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_RESOURCE_UUID,
                payload, 16);
    }
    case VIRTIO_GPU_OP_CREATE_BLOB:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_alloc_locked(dev);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
        }
        memset(res, 0, sizeof(*res));
        res->used = 1;
        res->resource_id = slot->resource_id;
        res->kind = 3;
        res->blob_mem = slot->blob_mem;
        res->blob_flags = slot->blob_flags;
        res->blob_id = slot->blob_id;
        res->size = slot->blob_size;
        res->backing_count = 0;
        res->backing_total = 0;
        uint32_t n = slot->nr_entries;
        if(n > HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES)
        {
            n = HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES;
        }
        for(uint32_t i = 0; i < n; i++)
        {
            res->backing[i] = slot->entries[i];
            res->backing_total += slot->entries[i].length;
        }
        res->backing_count = n;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_MAP_BLOB:
    {
        uint32_t m = slot->map_info & VIRTIO_GPU_MAP_CACHE_MASK;
        if(m > VIRTIO_GPU_MAP_CACHE_WC)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
        }
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                slot->resource_id);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        res->mapped = 1;
        res->mapped_offset = slot->blob_id;
        hs_common_virtio_encode_u32(payload + 0, m, false);
        hs_common_virtio_encode_u32(payload + 4, 0, false);
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_MAP_INFO,
                payload, 8);
    }
    case VIRTIO_GPU_OP_UNMAP_BLOB:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                slot->resource_id);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        res->mapped = 0;
        res->mapped_offset = 0;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_CTX_CREATE:
    {
        hs_common_virtio_gpu_context_t *ctx = virtio_gpu_context_alloc_locked(dev);
        if(ctx == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
        }
        memset(ctx, 0, sizeof(*ctx));
        ctx->used = 1;
        ctx->ctx_id = slot->req_ctx_id;
        ctx->context_init = slot->context_init;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_CTX_DESTROY:
    {
        hs_common_virtio_gpu_context_t *ctx = virtio_gpu_context_find_locked(dev,
                slot->req_ctx_id);
        if(ctx != NULL)
        {
            memset(ctx, 0, sizeof(*ctx));
        }
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_CTX_ATTACH:
    case VIRTIO_GPU_OP_CTX_DETACH:
    case VIRTIO_GPU_OP_CURSOR_UPDATE:
    case VIRTIO_GPU_OP_CURSOR_MOVE:
    case VIRTIO_GPU_OP_TRANSFER_3D:
    case VIRTIO_GPU_OP_SUBMIT_3D:
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    case VIRTIO_GPU_OP_CREATE_3D:
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_alloc_locked(dev);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
        }
        memset(res, 0, sizeof(*res));
        res->used = 1;
        res->resource_id = slot->resource_id;
        res->kind = 2;
        res->format = slot->args3d.format;
        res->width = slot->args3d.width;
        res->height = slot->args3d.height;
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
    }
    case VIRTIO_GPU_OP_UNREF:
        return virtio_gpu_blob_handle_locked(dev, slot);
    default:
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
}

hs_common_virtio_error_t virtio_gpu_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_gpu_t *dev = (hs_common_virtio_gpu_t *)usr;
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
        virtio_gpu_apply_deferred_event_locked(dev);
        virtio_gpu_poll_events_locked(dev);
    }
    bool any_pending = false;
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *s = &dev->slots[i];
        if(!s->pending)
        {
            continue;
        }
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, i);
        if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
           !hs_common_virtio_queue_is_resetting_locked(q))
        {
            any_pending = true;
        }
    }
    if(any_pending && dev->backend != NULL && dev->backend->poll_completions != NULL)
    {
        (void)dev->backend->poll_completions(dev->backend->usr,
                virtio_gpu_completion_cb, dev, 8u);
    }
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_gpu_slot_t *s = &dev->slots[i];
        if(s->in_use && s->pending && s->completion_ready)
        {
            s->pending = 0;
            int status = s->completion_status;
            s->completion_ready = 0;
            hs_common_virtio_error_t err =
                    virtio_gpu_handle_completion_locked(dev, s, status);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    if(active)
    {
        for(uint32_t i = 0; i < 2u; i++)
        {
            if(dev->slots[i].in_use)
            {
                continue;
            }
            hs_common_virtio_error_t err = virtio_gpu_process_queue_locked(dev, i);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    (void)drain;
    return HS_COMMON_VIRTIO_OK;
}
