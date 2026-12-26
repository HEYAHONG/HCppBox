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

static uint32_t virtio_balloon_capabilities(const hs_common_virtio_balloon_t *dev)
{
    return dev->backend_copy.feature_capabilities & 0x3Fu;
}

static uint32_t virtio_balloon_config_size_of(const hs_common_virtio_balloon_t *dev)
{
    uint32_t caps = virtio_balloon_capabilities(dev);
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

static bool virtio_balloon_banned_contains(const hs_common_virtio_balloon_t *dev,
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

static int32_t virtio_balloon_banned_free_slot(const hs_common_virtio_balloon_t *dev)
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

static bool virtio_balloon_banned_add(hs_common_virtio_balloon_t *dev, uint32_t cmd_id)
{
    int32_t slot = virtio_balloon_banned_free_slot(dev);
    if(slot < 0)
    {
        return false;
    }
    dev->banned_id[slot] = cmd_id;
    dev->banned_valid_bits |= (1u << slot);
    return true;
}

static bool virtio_balloon_hint_begin_apply_locked(hs_common_virtio_balloon_t *dev,
        uint32_t cmd_id, bool *changed)
{
    if(dev == NULL || cmd_id < 2u ||
       virtio_balloon_banned_contains(dev, cmd_id) ||
       dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED ||
       virtio_balloon_banned_free_slot(dev) < 0)
    {
        return false;
    }
    if(!virtio_balloon_banned_add(dev, cmd_id))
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

static bool virtio_balloon_hint_stop_apply_locked(hs_common_virtio_balloon_t *dev,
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

static bool virtio_balloon_hint_done_apply_locked(hs_common_virtio_balloon_t *dev,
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

static hs_common_virtio_error_t virtio_balloon_apply_pending_config_locked(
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
            ok = virtio_balloon_hint_begin_apply_locked(dev, cmd, &ch);
        }
        else if(op == HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP)
        {
            ok = virtio_balloon_hint_stop_apply_locked(dev, &ch);
        }
        else if(op == HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE)
        {
            ok = virtio_balloon_hint_done_apply_locked(dev, &ch);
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

static hs_common_virtio_error_t virtio_balloon_get_features(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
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
    uint32_t caps = virtio_balloon_capabilities(dev);
    for(uint32_t bit = 0; bit <= HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING; bit++)
    {
        if((caps & (1u << bit)) != 0)
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_balloon_validate_features(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    (void)base;
    if(dev == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool offered_bit0 = (virtio_balloon_capabilities(dev) &
            (1u << HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST)) != 0;
    if(offered_bit0 && dev->backend_copy.require_must_tell_host &&
       !hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t virtio_balloon_config_size_get(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    (void)base;
    return dev != NULL ? virtio_balloon_config_size_of(dev) : 0u;
}

static bool virtio_balloon_config_read(void *usr, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || buf == NULL)
    {
        return false;
    }
    uint32_t size = virtio_balloon_config_size_of(dev);
    if(offset > size || len > size - offset)
    {
        return false;
    }
    uint8_t snap[16];
    memset(snap, 0, sizeof(snap));
    uint32_t caps = virtio_balloon_capabilities(dev);
    hs_common_virtio_encode_u32(snap, dev->num_pages, false);
    hs_common_virtio_encode_u32(snap + 4, dev->actual, false);
    uint32_t hint_cmd = (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT)) != 0 ?
            dev->free_page_hint_cmd_id : 0u;
    uint32_t poison = (caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) != 0 ?
            dev->poison_val : 0u;
    hs_common_virtio_encode_u32(snap + 8, hint_cmd, false);
    hs_common_virtio_encode_u32(snap + 12, poison, false);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool virtio_balloon_config_write(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || buf == NULL)
    {
        return false;
    }
    uint32_t size = virtio_balloon_config_size_of(dev);
    uint64_t start = offset;
    uint64_t end = (uint64_t)offset + (uint64_t)len;
    if(start > size || end > size)
    {
        return false;
    }
    uint32_t caps = virtio_balloon_capabilities(dev);
    if(start < 8 && end > 4)
    {
        uint64_t s = start > 4 ? start : 4;
        uint64_t e = end < 8 ? end : 8;
        for(uint64_t pos = s; pos < e; pos++)
        {
            dev->actual_shadow[pos - 4] = buf[pos - start];
        }
        if(start <= 7 && end > 7)
        {
            uint32_t val = hs_common_virtio_decode_u32(dev->actual_shadow, false);
            bool changed = val != dev->actual;
            dev->actual = val;
            if(dev->backend_copy.actual_changed != NULL)
            {
                dev->backend_copy.actual_changed(dev->backend_copy.usr, val);
            }
            if(changed)
            {
                (void)hs_common_virtio_device_config_generation_bump_locked(&dev->base);
            }
        }
    }
    if((caps & (1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON)) != 0 &&
       start < 16 && end > 12)
    {
        bool write_allowed = (dev->base.status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0 &&
            (!hs_common_virtio_device_features_ok_locked(&dev->base) ||
             hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                     HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON));
        if(write_allowed)
        {
            uint64_t s = start > 12 ? start : 12;
            uint64_t e = end < 16 ? end : 16;
            for(uint64_t pos = s; pos < e; pos++)
            {
                dev->poison_shadow[pos - 12] = buf[pos - start];
            }
            if(start <= 15 && end > 15)
            {
                uint32_t val = hs_common_virtio_decode_u32(dev->poison_shadow, false);
                bool changed = val != dev->poison_val;
                dev->poison_val = val;
                if(dev->backend_copy.poison_val_changed != NULL)
                {
                    dev->backend_copy.poison_val_changed(dev->backend_copy.usr, val);
                }
                if(changed)
                {
                    (void)hs_common_virtio_device_config_generation_bump_locked(&dev->base);
                }
            }
        }
    }
    return true;
}

static uint32_t virtio_balloon_queue_size_max_get(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return 0;
    }
    switch(index)
    {
    case 0: return HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX;
    case 1: return HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX;
    case 2:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ) ?
                HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX : 0u;
    case 3:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT) ?
                HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX : 0u;
    case 4:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING) ?
                HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX : 0u;
    default:
        return 0;
    }
}

static uint32_t virtio_balloon_queue_role_get(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return 0;
    }
    switch(index)
    {
    case 0: return 1;
    case 1: return 2;
    case 2:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ) ? 3u : 0u;
    case 3:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT) ? 4u : 0u;
    case 4:
        return hs_common_virtio_device_feature_negotiated_locked(base,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING) ? 5u : 0u;
    default:
        return 0;
    }
}

static hs_common_virtio_error_t virtio_balloon_enqueue_fifo_locked(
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

static hs_common_virtio_error_t virtio_balloon_queue_notify(void *usr,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    switch(queue_index)
    {
    case 0:
        return virtio_balloon_enqueue_fifo_locked(dev, 0, dev->inflate_fifo,
                HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX, &dev->inflate_head,
                &dev->inflate_tail, &dev->inflate_count);
    case 1:
        return virtio_balloon_enqueue_fifo_locked(dev, 1, dev->deflate_fifo,
                HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX, &dev->deflate_head,
                &dev->deflate_tail, &dev->deflate_count);
    case 2:
        return virtio_balloon_enqueue_fifo_locked(dev, 2, dev->stats_fifo,
                HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX, &dev->stats_head,
                &dev->stats_tail, &dev->stats_count);
    case 3:
        return virtio_balloon_enqueue_fifo_locked(dev, 3, dev->free_page_fifo,
                HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX, &dev->free_page_head,
                &dev->free_page_tail, &dev->free_page_count);
    case 4:
        return virtio_balloon_enqueue_fifo_locked(dev, 4, dev->reporting_fifo,
                HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX, &dev->reporting_head,
                &dev->reporting_tail, &dev->reporting_count);
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
}

static void virtio_balloon_clear_fifos_locked(hs_common_virtio_balloon_t *dev)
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

static hs_common_virtio_error_t virtio_balloon_queue_reset(void *usr, uint32_t queue_index)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    switch(queue_index)
    {
    case 0:
        memset(dev->inflate_fifo, 0, sizeof(dev->inflate_fifo));
        dev->inflate_head = dev->inflate_tail = dev->inflate_count = 0;
        return HS_COMMON_VIRTIO_OK;
    case 1:
        memset(dev->deflate_fifo, 0, sizeof(dev->deflate_fifo));
        dev->deflate_head = dev->deflate_tail = dev->deflate_count = 0;
        return HS_COMMON_VIRTIO_OK;
    case 2:
        if(!hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        memset(dev->stats_fifo, 0, sizeof(dev->stats_fifo));
        dev->stats_head = dev->stats_tail = dev->stats_count = 0;
        dev->stats_retained_valid = 0;
        memset(&dev->stats_retained, 0, sizeof(dev->stats_retained));
        dev->stats_requested = 0;
        return HS_COMMON_VIRTIO_OK;
    case 3:
        if(!hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        memset(dev->free_page_fifo, 0, sizeof(dev->free_page_fifo));
        dev->free_page_head = dev->free_page_tail = dev->free_page_count = 0;
        memset(&dev->hint_ctx, 0, sizeof(dev->hint_ctx));
        dev->pending_hint_op_valid = 0;
        dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
        dev->pending_hint_cmd = 0;
        dev->priv_generation++;
        return HS_COMMON_VIRTIO_OK;
    case 4:
        if(!hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        if(dev->report_ctx.active && dev->report_ctx.token != 0 &&
           dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, dev->report_ctx.token,
                    &dev->report_ctx);
        }
        memset(&dev->report_ctx, 0, sizeof(dev->report_ctx));
        memset(dev->reporting_fifo, 0, sizeof(dev->reporting_fifo));
        dev->reporting_head = dev->reporting_tail = dev->reporting_count = 0;
        dev->priv_generation++;
        return HS_COMMON_VIRTIO_OK;
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
}

static void virtio_balloon_reset(void *usr, const hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    if(dev->report_ctx.active && dev->report_ctx.token != 0 &&
       dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev->backend_copy.usr, dev->report_ctx.token,
                &dev->report_ctx);
    }
    memset(&dev->report_ctx, 0, sizeof(dev->report_ctx));
    memset(&dev->hint_ctx, 0, sizeof(dev->hint_ctx));
    virtio_balloon_clear_fifos_locked(dev);
    dev->num_pages = 0;
    dev->actual = 0;
    dev->poison_val = 0;
    dev->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    memset(dev->actual_shadow, 0, sizeof(dev->actual_shadow));
    memset(dev->poison_shadow, 0, sizeof(dev->poison_shadow));
    dev->priv_generation++;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
    dev->banned_valid_bits = 0;
    memset(dev->banned_id, 0, sizeof(dev->banned_id));
    dev->stats_first_done = 0;
    dev->stats_requested = 0;
    dev->stop_seen = 0;
    dev->hint_done_active = 0;
    dev->pending_num_pages_valid = 0;
    dev->pending_hint_op_valid = 0;
    dev->pending_num_pages = 0;
    dev->pending_hint_cmd = 0;
    if(dev->backend_copy.stats_reset != NULL)
    {
        dev->backend_copy.stats_reset(dev->backend_copy.usr);
    }
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev->backend_copy.usr);
    }
}

static hs_common_virtio_error_t virtio_balloon_loop_internal(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(active)
    {
        hs_common_virtio_error_t err = virtio_balloon_apply_pending_config_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_balloon_process_queues_locked(dev, true);
    }
    if(drain)
    {
        return hs_common_virtio_balloon_process_queues_locked(dev, false);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_suspend_result_t virtio_balloon_suspend_ready(void *usr,
        const hs_common_virtio_device_t *base, bool suspend)
{
    (void)base;
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(dev->inflate_count || dev->deflate_count || dev->stats_count ||
       dev->free_page_count || dev->reporting_count ||
       dev->stats_retained_valid || dev->report_ctx.active ||
       dev->hint_ctx.active)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(dev->backend_copy.suspend != NULL)
    {
        return dev->backend_copy.suspend(dev->backend_copy.usr, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t virtio_balloon_ops_init(void *usr)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_balloon_backend_t *b = dev->backend;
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
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *b;
    dev->backend = &dev->backend_copy;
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
    memset(&dev->hint_ctx, 0, sizeof(dev->hint_ctx));
    memset(&dev->report_ctx, 0, sizeof(dev->report_ctx));
    dev->num_pages = 0;
    dev->actual = 0;
    dev->poison_val = 0;
    dev->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    memset(dev->actual_shadow, 0, sizeof(dev->actual_shadow));
    memset(dev->poison_shadow, 0, sizeof(dev->poison_shadow));
    dev->next_token = 0;
    dev->priv_generation = 0;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE;
    dev->banned_valid_bits = 0;
    memset(dev->banned_id, 0, sizeof(dev->banned_id));
    dev->stats_first_done = 0;
    dev->stats_requested = 0;
    dev->stop_seen = 0;
    dev->hint_done_active = 0;
    dev->pending_num_pages_valid = 0;
    dev->pending_hint_op_valid = 0;
    dev->stats_retained_valid = 0;
    dev->pending_num_pages = 0;
    dev->pending_hint_cmd = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_balloon_ops_deinit(void *usr)
{
    hs_common_virtio_balloon_t *dev = (hs_common_virtio_balloon_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    if(dev->report_ctx.active && dev->report_ctx.token != 0 &&
       dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev->backend_copy.usr, dev->report_ctx.token,
                &dev->report_ctx);
    }
    memset(&dev->hint_ctx, 0, sizeof(dev->hint_ctx));
    memset(&dev->report_ctx, 0, sizeof(dev->report_ctx));
    if(dev->backend != NULL && dev->backend->deinit != NULL)
    {
        dev->backend->deinit(dev->backend->usr);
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
    if(cmd_id < 2u || virtio_balloon_banned_contains(dev, cmd_id))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(virtio_balloon_banned_free_slot(dev) < 0)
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
    if(!virtio_balloon_hint_begin_apply_locked(dev, cmd_id, &changed))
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
    (void)virtio_balloon_hint_stop_apply_locked(dev, &changed);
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
    (void)virtio_balloon_hint_done_apply_locked(dev, &changed);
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
    ops->get_features = virtio_balloon_get_features;
    ops->validate_features = virtio_balloon_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_balloon_config_size_get;
    ops->config_read = virtio_balloon_config_read;
    ops->config_write = virtio_balloon_config_write;
    ops->queue_size_max_get = virtio_balloon_queue_size_max_get;
    ops->queue_role_get = virtio_balloon_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = virtio_balloon_queue_notify;
    ops->queue_reset = virtio_balloon_queue_reset;
    ops->suspend_ready = virtio_balloon_suspend_ready;
    ops->reset = virtio_balloon_reset;
    ops->loop = virtio_balloon_loop_internal;
    ops->init = virtio_balloon_ops_init;
    ops->deinit = virtio_balloon_ops_deinit;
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
