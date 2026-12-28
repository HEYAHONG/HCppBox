/***************************************************************
 * Name:      virtio_balloon.c
 * Purpose:   实现virtio-balloon设备公共与配置接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_balloon_internal.h"
#include <string.h>

void hs_common_virtio_balloon_backend_set_feature_capabilities(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities)
{
    if(backend != NULL)
    {
        backend->feature_capabilities = capabilities;
    }
}

uint32_t hs_common_virtio_balloon_backend_get_feature_capabilities(
        const hs_common_virtio_balloon_backend_t *backend)
{
    return backend != NULL ? backend->feature_capabilities : 0u;
}

static uint32_t hs_common_virtio_balloon_capabilities(const hs_common_virtio_balloon_t *dev)
{
    return dev->backend_copy.feature_capabilities & 0x3Fu;
}

static uint32_t hs_common_virtio_balloon_config_size_of(const hs_common_virtio_balloon_t *dev)
{
    uint32_t caps = hs_common_virtio_balloon_capabilities(dev);
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) != 0)
    {
        return 16u;
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT)) != 0)
    {
        return 12u;
    }
    return 8u;
}

static bool hs_common_virtio_balloon_banned_contains(const hs_common_virtio_balloon_t *dev,
        uint32_t cmd_id)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BALLOON_ID_HISTORY; i++)
    {
        if((dev->banned_valid_bits & (1u << i)) != 0 &&
           dev->banned_id[i] == cmd_id)
        {
            return true;
        }
    }
    return false;
}

static int32_t hs_common_virtio_balloon_banned_free_slot(const hs_common_virtio_balloon_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BALLOON_ID_HISTORY; i++)
    {
        if((dev->banned_valid_bits & (1u << i)) == 0)
        {
            return (int32_t)i;
        }
    }
    return -1;
}

static bool hs_common_virtio_balloon_banned_add(hs_common_virtio_balloon_t *dev, uint32_t cmd_id)
{
    int32_t slot = hs_common_virtio_balloon_banned_free_slot(dev);
    if(slot < 0)
    {
        return false;
    }
    dev->banned_id[slot] = cmd_id;
    dev->banned_valid_bits |= (1u << slot);
    return true;
}

static bool hs_common_virtio_balloon_hint_begin_apply_locked(hs_common_virtio_balloon_t *dev,
        uint32_t cmd_id, bool *changed)
{
    if(dev == NULL || cmd_id < 2u ||
       hs_common_virtio_balloon_banned_contains(dev, cmd_id) ||
       dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED ||
       hs_common_virtio_balloon_banned_free_slot(dev) < 0)
    {
        return false;
    }
    if(!hs_common_virtio_balloon_banned_add(dev, cmd_id))
    {
        return false;
    }
    dev->free_page_hint_cmd_id = cmd_id;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED;
    dev->hint_done_active = 0;
    dev->stop_seen = 0;
    if(changed != NULL) *changed = true;
    return true;
}

static bool hs_common_virtio_balloon_hint_stop_apply_locked(hs_common_virtio_balloon_t *dev,
        bool *changed)
{
    bool ch = dev->free_page_hint_cmd_id != HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP ||
              dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED ||
              dev->hint_done_active != 0;
    dev->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->hint_done_active = 0;
    if(changed != NULL) *changed = ch;
    return true;
}

static bool hs_common_virtio_balloon_hint_done_apply_locked(hs_common_virtio_balloon_t *dev,
        bool *changed)
{
    bool ch = dev->free_page_hint_cmd_id != HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE ||
              dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED ||
              dev->hint_done_active == 0;
    dev->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->hint_done_active = 1;
    if(changed != NULL) *changed = ch;
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_apply_pending_config_locked(
        hs_common_virtio_balloon_t *dev)
{
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    bool changed = false;
    if(dev->pending_num_pages_valid)
    {
        if(dev->num_pages != dev->pending_num_pages)
        {
            dev->num_pages = dev->pending_num_pages;
            changed = true;
        }
        dev->pending_num_pages_valid = 0;
        dev->pending_num_pages = 0;
    }
    if(dev->pending_hint_op_valid)
    {
        uint8_t op = dev->pending_hint_op;
        uint32_t cmd = dev->pending_hint_cmd;
        dev->pending_hint_op_valid = 0;
        dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
        dev->pending_hint_cmd = 0;
        bool ch = false;
        bool ok = false;
        if(op == HS_COMMON_VIRTIO_BALLOON_PENDING_OP_BEGIN)
        {
            ok = hs_common_virtio_balloon_hint_begin_apply_locked(dev, cmd, &ch);
        }
        else if(op == HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP)
        {
            ok = hs_common_virtio_balloon_hint_stop_apply_locked(dev, &ch);
        }
        else if(op == HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE)
        {
            ok = hs_common_virtio_balloon_hint_done_apply_locked(dev, &ch);
        }
        if(ok && ch)
        {
            changed = true;
        }
    }
    if(changed)
    {
        return hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    uint32_t caps = hs_common_virtio_balloon_capabilities(d);
    for(uint32_t bit = 0; bit <= HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING; bit++)
    {
        if((caps & (1u << bit)) != 0)
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool offered_bit0 = (hs_common_virtio_balloon_capabilities(d) &
            (1u << HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST)) != 0;
    if(offered_bit0 && d->backend_copy.require_must_tell_host &&
       !hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_balloon_config_size_get(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    return d != NULL ? hs_common_virtio_balloon_config_size_of(d) : 0u;
}

static bool hs_common_virtio_balloon_config_read(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    (void)legacy_native;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || buf == NULL)
    {
        return false;
    }
    uint32_t size = hs_common_virtio_balloon_config_size_of(d);
    if(offset > size || len > size - offset)
    {
        return false;
    }
    uint8_t snap[16];
    memset(snap, 0, sizeof(snap));
    uint32_t caps = hs_common_virtio_balloon_capabilities(d);
    hs_common_virtio_encode_u32(snap, d->num_pages, false);
    hs_common_virtio_encode_u32(snap + 4, d->actual, false);
    uint32_t hint_cmd = (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT)) != 0 ?
            d->free_page_hint_cmd_id : 0u;
    uint32_t poison = (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) != 0 ?
            d->poison_val : 0u;
    hs_common_virtio_encode_u32(snap + 8, hint_cmd, false);
    hs_common_virtio_encode_u32(snap + 12, poison, false);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool hs_common_virtio_balloon_config_write(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    (void)legacy_native;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || buf == NULL)
    {
        return false;
    }
    uint32_t size = hs_common_virtio_balloon_config_size_of(d);
    uint64_t start = offset;
    uint64_t end = (uint64_t)offset + (uint64_t)len;
    if(start > size || end > size)
    {
        return false;
    }
    uint32_t caps = hs_common_virtio_balloon_capabilities(d);
    if(start < 8 && end > 4)
    {
        uint64_t s = start > 4 ? start : 4;
        uint64_t e = end < 8 ? end : 8;
        for(uint64_t pos = s; pos < e; pos++)
        {
            d->actual_shadow[pos - 4] = buf[pos - start];
        }
        if(start <= 7 && end > 7)
        {
            uint32_t val = hs_common_virtio_decode_u32(d->actual_shadow, false);
            bool changed = val != d->actual;
            d->actual = val;
            if(d->backend_copy.actual_changed != NULL)
            {
                d->backend_copy.actual_changed(d, val);
            }
            if(changed)
            {
                (void)hs_common_virtio_device_config_generation_bump_locked(&d->base);
            }
        }
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) != 0 &&
       start < 16 && end > 12)
    {
        bool write_allowed = (d->base.status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0 &&
            (!hs_common_virtio_device_features_ok_locked(&d->base) ||
             hs_common_virtio_device_feature_negotiated_locked(&d->base,
                     HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON));
        if(write_allowed)
        {
            uint64_t s = start > 12 ? start : 12;
            uint64_t e = end < 16 ? end : 16;
            for(uint64_t pos = s; pos < e; pos++)
            {
                d->poison_shadow[pos - 12] = buf[pos - start];
            }
            if(start <= 15 && end > 15)
            {
                uint32_t val = hs_common_virtio_decode_u32(d->poison_shadow, false);
                bool changed = val != d->poison_val;
                d->poison_val = val;
                if(d->backend_copy.poison_val_changed != NULL)
                {
                    d->backend_copy.poison_val_changed(d, val);
                }
                if(changed)
                {
                    (void)hs_common_virtio_device_config_generation_bump_locked(&d->base);
                }
            }
        }
    }
    return true;
}

static uint32_t hs_common_virtio_balloon_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return 0;
    }
    switch(index)
    {
    case 0: return HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX;
    case 1: return HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX;
    case 2:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ) ?
                HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX : 0u;
    case 3:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT) ?
                HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX : 0u;
    case 4:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING) ?
                HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX : 0u;
    default:
        return 0;
    }
}

static uint32_t hs_common_virtio_balloon_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return 0;
    }
    switch(index)
    {
    case 0: return 1;
    case 1: return 2;
    case 2:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ) ? 3u : 0u;
    case 3:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT) ? 4u : 0u;
    case 4:
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING) ? 5u : 0u;
    default:
        return 0;
    }
}

static hs_common_virtio_error_t hs_common_virtio_balloon_enqueue_fifo_locked(
        hs_common_virtio_balloon_t *dev, uint32_t queue_index,
        hs_common_virtio_balloon_chain_slot_t *slots, uint32_t max,
        uint32_t *head, uint32_t *tail, uint32_t *count)
{
    (void)head;
    hs_common_virtio_device_queue_refresh_locked(&dev->base, queue_index);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, queue_index);
    if(q == NULL || q->size_max == 0 || q->role == 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    while(*count < max)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_balloon_chain_slot_t *slot = &slots[*tail];
        memset(slot, 0, sizeof(*slot));
        slot->chain = chain;
        slot->state = 1;
        slot->generation = dev->priv_generation;
        slot->done = 0;
        slot->ok = 0;
        *tail = (*tail + 1u) % max;
        (*count)++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    switch(queue_index)
    {
    case 0:
        return hs_common_virtio_balloon_enqueue_fifo_locked(d, 0, d->inflate_fifo,
                HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX, &d->inflate_head,
                &d->inflate_tail, &d->inflate_count);
    case 1:
        return hs_common_virtio_balloon_enqueue_fifo_locked(d, 1, d->deflate_fifo,
                HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX, &d->deflate_head,
                &d->deflate_tail, &d->deflate_count);
    case 2:
        return hs_common_virtio_balloon_enqueue_fifo_locked(d, 2, d->stats_fifo,
                HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX, &d->stats_head,
                &d->stats_tail, &d->stats_count);
    case 3:
        return hs_common_virtio_balloon_enqueue_fifo_locked(d, 3, d->free_page_fifo,
                HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX, &d->free_page_head,
                &d->free_page_tail, &d->free_page_count);
    case 4:
        return hs_common_virtio_balloon_enqueue_fifo_locked(d, 4, d->reporting_fifo,
                HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX, &d->reporting_head,
                &d->reporting_tail, &d->reporting_count);
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
}

static void hs_common_virtio_balloon_clear_fifos_locked(hs_common_virtio_balloon_t *dev)
{
    memset(dev->inflate_fifo, 0, sizeof(dev->inflate_fifo));
    memset(dev->deflate_fifo, 0, sizeof(dev->deflate_fifo));
    memset(dev->stats_fifo, 0, sizeof(dev->stats_fifo));
    memset(dev->free_page_fifo, 0, sizeof(dev->free_page_fifo));
    memset(dev->reporting_fifo, 0, sizeof(dev->reporting_fifo));
    dev->inflate_head = dev->inflate_tail = dev->inflate_count = 0;
    dev->deflate_head = dev->deflate_tail = dev->deflate_count = 0;
    dev->stats_head = dev->stats_tail = dev->stats_count = 0;
    dev->free_page_head = dev->free_page_tail = dev->free_page_count = 0;
    dev->reporting_head = dev->reporting_tail = dev->reporting_count = 0;
    memset(&dev->stats_retained, 0, sizeof(dev->stats_retained));
    dev->stats_retained_valid = 0;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    switch(queue_index)
    {
    case 0:
        memset(d->inflate_fifo, 0, sizeof(d->inflate_fifo));
        d->inflate_head = d->inflate_tail = d->inflate_count = 0;
        return HS_COMMON_VIRTIO_OK;
    case 1:
        memset(d->deflate_fifo, 0, sizeof(d->deflate_fifo));
        d->deflate_head = d->deflate_tail = d->deflate_count = 0;
        return HS_COMMON_VIRTIO_OK;
    case 2:
        if(!hs_common_virtio_device_feature_negotiated_locked(&d->base,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        memset(d->stats_fifo, 0, sizeof(d->stats_fifo));
        d->stats_head = d->stats_tail = d->stats_count = 0;
        d->stats_retained_valid = 0;
        memset(&d->stats_retained, 0, sizeof(d->stats_retained));
        d->stats_requested = 0;
        return HS_COMMON_VIRTIO_OK;
    case 3:
        if(!hs_common_virtio_device_feature_negotiated_locked(&d->base,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        memset(d->free_page_fifo, 0, sizeof(d->free_page_fifo));
        d->free_page_head = d->free_page_tail = d->free_page_count = 0;
        memset(&d->hint_ctx, 0, sizeof(d->hint_ctx));
        d->pending_hint_op_valid = 0;
        d->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
        d->pending_hint_cmd = 0;
        d->priv_generation++;
        return HS_COMMON_VIRTIO_OK;
    case 4:
        if(!hs_common_virtio_device_feature_negotiated_locked(&d->base,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        if(d->report_ctx.active && d->report_ctx.token != 0 &&
           d->backend_copy.cancel != NULL)
        {
            d->backend_copy.cancel(d, d->report_ctx.token,
                    &d->report_ctx);
        }
        memset(&d->report_ctx, 0, sizeof(d->report_ctx));
        memset(d->reporting_fifo, 0, sizeof(d->reporting_fifo));
        d->reporting_head = d->reporting_tail = d->reporting_count = 0;
        d->priv_generation++;
        return HS_COMMON_VIRTIO_OK;
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
}

static void hs_common_virtio_balloon_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->report_ctx.active && d->report_ctx.token != 0 &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->report_ctx.token,
                &d->report_ctx);
    }
    memset(&d->report_ctx, 0, sizeof(d->report_ctx));
    memset(&d->hint_ctx, 0, sizeof(d->hint_ctx));
    hs_common_virtio_balloon_clear_fifos_locked(d);
    d->num_pages = 0;
    d->actual = 0;
    d->poison_val = 0;
    d->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    memset(d->actual_shadow, 0, sizeof(d->actual_shadow));
    memset(d->poison_shadow, 0, sizeof(d->poison_shadow));
    d->priv_generation++;
    d->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    d->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
    d->banned_valid_bits = 0;
    memset(d->banned_id, 0, sizeof(d->banned_id));
    d->stats_first_done = 0;
    d->stats_requested = 0;
    d->stop_seen = 0;
    d->hint_done_active = 0;
    d->pending_num_pages_valid = 0;
    d->pending_hint_op_valid = 0;
    d->pending_num_pages = 0;
    d->pending_hint_cmd = 0;
    if(d->backend_copy.stats_reset != NULL)
    {
        d->backend_copy.stats_reset(d);
    }
    if(d->backend_copy.reset != NULL)
    {
        d->backend_copy.reset(d);
    }
}

static hs_common_virtio_error_t hs_common_virtio_balloon_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    bool drain = hs_common_virtio_device_suspend_pending_locked(dev);
    if(active)
    {
        hs_common_virtio_error_t err = hs_common_virtio_balloon_apply_pending_config_locked(d);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_balloon_process_queues_locked(d, true);
    }
    if(drain)
    {
        return hs_common_virtio_balloon_process_queues_locked(d, false);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_suspend_result_t hs_common_virtio_balloon_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(d->inflate_count || d->deflate_count || d->stats_count ||
       d->free_page_count || d->reporting_count ||
       d->stats_retained_valid || d->report_ctx.active ||
       d->hint_ctx.active)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL || d->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_balloon_backend_t *b = d->backend;
    uint32_t caps = b->feature_capabilities;
    if((caps & ~0x3Fu) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->require_must_tell_host &&
       (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST)) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->inflate_pfn == NULL || b->deflate_pfn == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ)) != 0 &&
       (b->stats_begin == NULL || b->stats_tag == NULL ||
        b->stats_commit == NULL || b->stats_poll == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT)) != 0 &&
       b->hint_pages == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING)) != 0 &&
       b->report_pages == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->reporting_requires_poison &&
       (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING)) != 0 &&
       (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *b;
    d->backend = &d->backend_copy;
    memset(d->inflate_fifo, 0, sizeof(d->inflate_fifo));
    memset(d->deflate_fifo, 0, sizeof(d->deflate_fifo));
    memset(d->stats_fifo, 0, sizeof(d->stats_fifo));
    memset(d->free_page_fifo, 0, sizeof(d->free_page_fifo));
    memset(d->reporting_fifo, 0, sizeof(d->reporting_fifo));
    d->inflate_head = d->inflate_tail = d->inflate_count = 0;
    d->deflate_head = d->deflate_tail = d->deflate_count = 0;
    d->stats_head = d->stats_tail = d->stats_count = 0;
    d->free_page_head = d->free_page_tail = d->free_page_count = 0;
    d->reporting_head = d->reporting_tail = d->reporting_count = 0;
    memset(&d->stats_retained, 0, sizeof(d->stats_retained));
    memset(&d->hint_ctx, 0, sizeof(d->hint_ctx));
    memset(&d->report_ctx, 0, sizeof(d->report_ctx));
    d->num_pages = 0;
    d->actual = 0;
    d->poison_val = 0;
    d->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    memset(d->actual_shadow, 0, sizeof(d->actual_shadow));
    memset(d->poison_shadow, 0, sizeof(d->poison_shadow));
    d->next_token = 0;
    d->priv_generation = 0;
    d->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    d->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
    d->banned_valid_bits = 0;
    memset(d->banned_id, 0, sizeof(d->banned_id));
    d->stats_first_done = 0;
    d->stats_requested = 0;
    d->stop_seen = 0;
    d->hint_done_active = 0;
    d->pending_num_pages_valid = 0;
    d->pending_hint_op_valid = 0;
    d->stats_retained_valid = 0;
    d->pending_num_pages = 0;
    d->pending_hint_cmd = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_balloon_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->report_ctx.active && d->report_ctx.token != 0 &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->report_ctx.token,
                &d->report_ctx);
    }
    memset(&d->hint_ctx, 0, sizeof(d->hint_ctx));
    memset(&d->report_ctx, 0, sizeof(d->report_ctx));
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_balloon_report_complete_locked(hs_common_virtio_balloon_t *dev,
        void *ctxp, uint64_t token, bool ok)
{
    if(dev == NULL || ctxp != (void *)&dev->report_ctx || token == 0)
    {
        return;
    }
    hs_common_virtio_balloon_page_ctx_t *ctx = &dev->report_ctx;
    if(!ctx->active || ctx->phase != VIRTIO_BALLOON_PAGE_PHASE_WAIT ||
       ctx->token != token || ctx->token == 0 ||
       ctx->generation != dev->priv_generation || ctx->done)
    {
        return;
    }
    ctx->ok = ok ? 1u : 0u;
    ctx->done = 1;
}

void hs_common_virtio_balloon_report_complete(hs_common_virtio_balloon_t *dev,
        void *ctx, uint64_t token, bool ok)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_balloon_report_complete_locked(dev, ctx, token, ok);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages_locked(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_num_pages_valid = 1;
        dev->pending_num_pages = num_pages;
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->num_pages == num_pages)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    dev->num_pages = num_pages;
    return hs_common_virtio_device_config_changed_locked(&dev->base, true);
}

hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_set_num_pages_locked(dev, num_pages);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin_locked(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(cmd_id < 2u || hs_common_virtio_balloon_banned_contains(dev, cmd_id))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(hs_common_virtio_balloon_banned_free_slot(dev) < 0)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_hint_op_valid = 1;
        dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_BEGIN;
        dev->pending_hint_cmd = cmd_id;
        return HS_COMMON_VIRTIO_OK;
    }
    bool changed = false;
    if(!hs_common_virtio_balloon_hint_begin_apply_locked(dev, cmd_id, &changed))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(changed)
    {
        return hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_hint_begin_locked(dev, cmd_id);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop_locked(
        hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_hint_op_valid = 1;
        dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP;
        dev->pending_hint_cmd = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    bool changed = false;
    (void)hs_common_virtio_balloon_hint_stop_apply_locked(dev, &changed);
    if(changed)
    {
        return hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop(
        hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_error_t err = hs_common_virtio_balloon_hint_stop_locked(dev);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_done_locked(
        hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_hint_op_valid = 1;
        dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE;
        dev->pending_hint_cmd = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    bool changed = false;
    (void)hs_common_virtio_balloon_hint_done_apply_locked(dev, &changed);
    if(changed)
    {
        return hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_balloon_hint_done(
        hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_error_t err = hs_common_virtio_balloon_hint_done_locked(dev);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
    return err;
}

void hs_common_virtio_balloon_request_stats_locked(hs_common_virtio_balloon_t *dev)
{
    if(dev != NULL)
    {
        dev->stats_requested = 1;
    }
}

void hs_common_virtio_balloon_request_stats(hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_balloon_request_stats_locked(dev);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

uint32_t hs_common_virtio_balloon_get_num_pages_locked(const hs_common_virtio_balloon_t *dev)
{
    return dev != NULL ? dev->num_pages : 0u;
}

uint32_t hs_common_virtio_balloon_get_num_pages(const hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    hs_common_virtio_device_lock(&d->base);
    uint32_t v = hs_common_virtio_balloon_get_num_pages_locked(dev);
    hs_common_virtio_device_unlock(&d->base);
    hs_common_virtio_device_irq_flush(&d->base);
    return v;
}

uint32_t hs_common_virtio_balloon_get_actual_locked(const hs_common_virtio_balloon_t *dev)
{
    return dev != NULL ? dev->actual : 0u;
}

uint32_t hs_common_virtio_balloon_get_actual(const hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    hs_common_virtio_device_lock(&d->base);
    uint32_t v = hs_common_virtio_balloon_get_actual_locked(dev);
    hs_common_virtio_device_unlock(&d->base);
    hs_common_virtio_device_irq_flush(&d->base);
    return v;
}

uint32_t hs_common_virtio_balloon_get_poison_val_locked(
        const hs_common_virtio_balloon_t *dev)
{
    return dev != NULL ? dev->poison_val : 0u;
}

uint32_t hs_common_virtio_balloon_get_poison_val(const hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    hs_common_virtio_device_lock(&d->base);
    uint32_t v = hs_common_virtio_balloon_get_poison_val_locked(dev);
    hs_common_virtio_device_unlock(&d->base);
    hs_common_virtio_device_irq_flush(&d->base);
    return v;
}

uint32_t hs_common_virtio_balloon_get_hint_cmd_id_locked(
        const hs_common_virtio_balloon_t *dev)
{
    return dev != NULL ? dev->free_page_hint_cmd_id : 0u;
}

uint32_t hs_common_virtio_balloon_get_hint_cmd_id(const hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_balloon_t *d = (hs_common_virtio_balloon_t *)dev;
    hs_common_virtio_device_lock(&d->base);
    uint32_t v = hs_common_virtio_balloon_get_hint_cmd_id_locked(dev);
    hs_common_virtio_device_unlock(&d->base);
    hs_common_virtio_device_irq_flush(&d->base);
    return v;
}

size_t hs_common_virtio_balloon_get_size(void)
{
    return sizeof(hs_common_virtio_balloon_t);
}

hs_common_virtio_error_t hs_common_virtio_balloon_init(
        hs_common_virtio_balloon_t *dev,
        const hs_common_virtio_balloon_backend_t *backend,
        const hs_common_virtio_balloon_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_BALLOON;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 16;
    ops->queue_count_max = 5;
    ops->get_features = hs_common_virtio_balloon_get_features;
    ops->validate_features = hs_common_virtio_balloon_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = hs_common_virtio_balloon_config_size_get;
    ops->config_read = hs_common_virtio_balloon_config_read;
    ops->config_write = hs_common_virtio_balloon_config_write;
    ops->queue_size_max_get = hs_common_virtio_balloon_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_balloon_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_balloon_queue_notify;
    ops->queue_reset = hs_common_virtio_balloon_queue_reset;
    ops->suspend_ready = hs_common_virtio_balloon_suspend_ready;
    ops->reset = hs_common_virtio_balloon_reset;
    ops->loop = hs_common_virtio_balloon_loop_internal;
    ops->init = hs_common_virtio_balloon_ops_init;
    ops->deinit = hs_common_virtio_balloon_ops_deinit;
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

void hs_common_virtio_balloon_deinit(hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_balloon_loop(hs_common_virtio_balloon_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_balloon_runtime_init(hs_common_virtio_balloon_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_balloon_runtime_set_io(hs_common_virtio_balloon_runtime_t *runtime,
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

void hs_common_virtio_balloon_runtime_get_io(const hs_common_virtio_balloon_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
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

void hs_common_virtio_balloon_runtime_set_transport_version(hs_common_virtio_balloon_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_balloon_runtime_get_transport_version(const hs_common_virtio_balloon_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_balloon_pages_init(hs_common_virtio_balloon_pages_t *pages)
{
    if(pages == NULL)
    {
        return;
    }
    memset(pages, 0, sizeof(*pages));
}

void hs_common_virtio_balloon_pages_set_accessor(hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t *ctx, uint16_t count,
        bool (*get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (*write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len))
{
    if(pages == NULL)
    {
        return;
    }
    pages->ctx = ctx;
    pages->count = count;
    pages->get = get;
    pages->write = write;
}

void hs_common_virtio_balloon_pages_get_accessor(
        const hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t **ctx, uint16_t *count,
        bool (**get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (**write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len))
{
    if(ctx != NULL)
    {
        *ctx = pages != NULL ? pages->ctx : NULL;
    }
    if(count != NULL)
    {
        *count = pages != NULL ? pages->count : 0u;
    }
    if(get != NULL)
    {
        *get = pages != NULL ? pages->get : NULL;
    }
    if(write != NULL)
    {
        *write = pages != NULL ? pages->write : NULL;
    }
}

void hs_common_virtio_balloon_backend_init(hs_common_virtio_balloon_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_balloon_backend_set_usr(hs_common_virtio_balloon_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_balloon_backend_get_usr(
        const hs_common_virtio_balloon_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_balloon_backend_set_policy(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities,
        bool require_must_tell_host, bool reporting_requires_poison)
{
    if(backend == NULL)
    {
        return;
    }
    backend->feature_capabilities = capabilities;
    backend->require_must_tell_host = require_must_tell_host ? 1u : 0u;
    backend->reporting_requires_poison = reporting_requires_poison ? 1u : 0u;
}

void hs_common_virtio_balloon_backend_get_policy(
        const hs_common_virtio_balloon_backend_t *backend, uint32_t *capabilities,
        bool *require_must_tell_host, bool *reporting_requires_poison)
{
    if(capabilities != NULL)
    {
        *capabilities = backend != NULL ? backend->feature_capabilities : 0u;
    }
    if(require_must_tell_host != NULL)
    {
        *require_must_tell_host = backend != NULL &&
                backend->require_must_tell_host != 0;
    }
    if(reporting_requires_poison != NULL)
    {
        *reporting_requires_poison = backend != NULL &&
                backend->reporting_requires_poison != 0;
    }
}

void hs_common_virtio_balloon_backend_set_page_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        bool (*inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (*deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn))
{
    if(backend == NULL)
    {
        return;
    }
    backend->inflate_pfn = inflate_pfn;
    backend->deflate_pfn = deflate_pfn;
}

void hs_common_virtio_balloon_backend_get_page_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        bool (**inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (**deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn))
{
    if(inflate_pfn != NULL)
    {
        *inflate_pfn = backend != NULL ? backend->inflate_pfn : NULL;
    }
    if(deflate_pfn != NULL)
    {
        *deflate_pfn = backend != NULL ? backend->deflate_pfn : NULL;
    }
}

void hs_common_virtio_balloon_backend_set_stats_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*stats_begin)(hs_common_virtio_balloon_t *dev),
        void (*stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (*stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (*stats_poll)(hs_common_virtio_balloon_t *dev),
        void (*stats_reset)(hs_common_virtio_balloon_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->stats_begin = stats_begin;
    backend->stats_tag = stats_tag;
    backend->stats_commit = stats_commit;
    backend->stats_poll = stats_poll;
    backend->stats_reset = stats_reset;
}

void hs_common_virtio_balloon_backend_get_stats_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**stats_begin)(hs_common_virtio_balloon_t *dev),
        void (**stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (**stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (**stats_poll)(hs_common_virtio_balloon_t *dev),
        void (**stats_reset)(hs_common_virtio_balloon_t *dev))
{
    if(stats_begin != NULL)
    {
        *stats_begin = backend != NULL ? backend->stats_begin : NULL;
    }
    if(stats_tag != NULL)
    {
        *stats_tag = backend != NULL ? backend->stats_tag : NULL;
    }
    if(stats_commit != NULL)
    {
        *stats_commit = backend != NULL ? backend->stats_commit : NULL;
    }
    if(stats_poll != NULL)
    {
        *stats_poll = backend != NULL ? backend->stats_poll : NULL;
    }
    if(stats_reset != NULL)
    {
        *stats_reset = backend != NULL ? backend->stats_reset : NULL;
    }
}

void hs_common_virtio_balloon_backend_set_request_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (*hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (*report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (*cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx))
{
    if(backend == NULL)
    {
        return;
    }
    backend->hint_pages = hint_pages;
    backend->report_pages = report_pages;
    backend->cancel = cancel;
}

void hs_common_virtio_balloon_backend_get_request_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (**hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (**report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (**cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx))
{
    if(hint_pages != NULL)
    {
        *hint_pages = backend != NULL ? backend->hint_pages : NULL;
    }
    if(report_pages != NULL)
    {
        *report_pages = backend != NULL ? backend->report_pages : NULL;
    }
    if(cancel != NULL)
    {
        *cancel = backend != NULL ? backend->cancel : NULL;
    }
}

void hs_common_virtio_balloon_backend_set_config_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (*poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val))
{
    if(backend == NULL)
    {
        return;
    }
    backend->actual_changed = actual_changed;
    backend->poison_val_changed = poison_val_changed;
}

void hs_common_virtio_balloon_backend_get_config_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (**poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val))
{
    if(actual_changed != NULL)
    {
        *actual_changed = backend != NULL ? backend->actual_changed : NULL;
    }
    if(poison_val_changed != NULL)
    {
        *poison_val_changed = backend != NULL ? backend->poison_val_changed : NULL;
    }
}

void hs_common_virtio_balloon_backend_set_lifecycle(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (*reset)(hs_common_virtio_balloon_t *dev),
        void (*deinit)(hs_common_virtio_balloon_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->suspend = suspend;
    backend->reset = reset;
    backend->deinit = deinit;
}

void hs_common_virtio_balloon_backend_get_lifecycle(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (**reset)(hs_common_virtio_balloon_t *dev),
        void (**deinit)(hs_common_virtio_balloon_t *dev))
{
    if(suspend != NULL)
    {
        *suspend = backend != NULL ? backend->suspend : NULL;
    }
    if(reset != NULL)
    {
        *reset = backend != NULL ? backend->reset : NULL;
    }
    if(deinit != NULL)
    {
        *deinit = backend != NULL ? backend->deinit : NULL;
    }
}

