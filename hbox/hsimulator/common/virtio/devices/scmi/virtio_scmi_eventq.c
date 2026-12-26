/***************************************************************
 * Name:      virtio_scmi_eventq.c
 * Purpose:   实现virtio-scmi事件队列与P2A通知/延迟响应
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scmi_internal.h"
#include <string.h>

#define VIRTIO_SCMI_EINVAL 22
#define VIRTIO_SCMI_ENOSPC 28

static void se_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static bool se_chain_only_write(const hs_common_virtio_chain_t *chain)
{
    if(chain == NULL || chain->readable_len != 0 || !chain->has_write)
    {
        return false;
    }
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        if(chain->segs[i].write == 0)
        {
            return false;
        }
    }
    return true;
}

void virtio_scmi_event_clear_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->ring_head = 0;
    dev->ring_count = 0;
    dev->notif_count = 0;
    dev->delayed_count = 0;
}

int virtio_scmi_event_push_internal_locked(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg)
{
    if(dev == NULL || msg == NULL)
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    if(!virtio_scmi_neg_locked(dev, VIRTIO_SCMI_F_P2A_CHANNELS))
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    uint32_t kind = msg->kind;
    uint32_t type = (msg->hdr >> 8) & 0x3u;
    if(kind == 1u)
    {
        if(type != 3u)
        {
            return -VIRTIO_SCMI_EINVAL;
        }
    }
    else if(kind == 2u)
    {
        if(type != 2u || msg->payload_len < 4u)
        {
            return -VIRTIO_SCMI_EINVAL;
        }
    }
    else
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    uint64_t total = 4u + (uint64_t)msg->payload_len;
    if(total > HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE)
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    if(msg->payload_len > 0 && msg->payload == NULL)
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    if(kind == 1u &&
       dev->notif_count >= HS_COMMON_VIRTIO_SCMI_MAX_PENDING_NOTIFICATIONS)
    {
        return -VIRTIO_SCMI_ENOSPC;
    }
    if(kind == 2u &&
       dev->delayed_count >= HS_COMMON_VIRTIO_SCMI_MAX_PENDING_DELAYED)
    {
        return -VIRTIO_SCMI_ENOSPC;
    }
    if(dev->ring_count >= HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING)
    {
        return -VIRTIO_SCMI_ENOSPC;
    }
    uint32_t idx = (dev->ring_head + dev->ring_count) %
            HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING;
    hs_common_virtio_scmi_p2a_entry_t *entry = &dev->ring[idx];
    memset(entry, 0, sizeof(*entry));
    entry->kind = (uint8_t)kind;
    entry->hdr = msg->hdr;
    entry->payload_len = msg->payload_len;
    if(msg->payload_len > 0)
    {
        memcpy(entry->payload, msg->payload, msg->payload_len);
    }
    dev->ring_count++;
    if(kind == 1u)
    {
        dev->notif_count++;
    }
    else
    {
        dev->delayed_count++;
    }
    return 0;
}

int hs_common_virtio_scmi_event_push_locked(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg)
{
    return virtio_scmi_event_push_internal_locked(dev, msg);
}

int hs_common_virtio_scmi_event_push(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg)
{
    if(dev == NULL)
    {
        return -VIRTIO_SCMI_EINVAL;
    }
    hs_common_virtio_device_lock(&dev->base);
    int r = hs_common_virtio_scmi_event_push_locked(dev, msg);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return r;
}

bool virtio_scmi_eventq_valid_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return false;
    }
    hs_common_virtio_queue_cursor_t cursor;
    memset(&cursor, 0, sizeof(cursor));
    if(hs_common_virtio_queue_peek_begin_locked(q, &cursor) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    hs_common_virtio_error_t err = hs_common_virtio_queue_peek_next_locked(q,
            &cursor, &chain);
    bool valid = false;
    if(err == HS_COMMON_VIRTIO_OK)
    {
        valid = se_chain_only_write(&chain) && chain.writable_len >= 4u;
    }
    hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
    return valid;
}

hs_common_virtio_error_t virtio_scmi_events_send_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->ring_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(uint32_t limit = 0; limit < 32u; limit++)
    {
        if(dev->ring_count == 0)
        {
            break;
        }
        hs_common_virtio_queue_cursor_t cursor;
        memset(&cursor, 0, sizeof(cursor));
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_peek_begin_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err == HS_COMMON_VIRTIO_ERR_STATE ? HS_COMMON_VIRTIO_OK : err;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        err = hs_common_virtio_queue_peek_next_locked(q, &cursor, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            return err == HS_COMMON_VIRTIO_ERR_STATE ? HS_COMMON_VIRTIO_OK : err;
        }
        if(!se_chain_only_write(&chain) || chain.writable_len < 4u)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        hs_common_virtio_scmi_p2a_entry_t *entry = &dev->ring[dev->ring_head];
        uint32_t eff_len = entry->payload_len;
        if(entry->kind == 2u)
        {
            uint32_t status = hs_common_virtio_decode_u32(entry->payload, false);
            if(status != 0)
            {
                eff_len = 4u;
            }
        }
        uint64_t total = 4u + (uint64_t)eff_len;
        if(total > chain.writable_len)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            if(entry->kind == 1u)
            {
                /* 通知放不下可丢弃，不消费缓冲 */
                if(dev->notif_count > 0)
                {
                    dev->notif_count--;
                }
                dev->ring_head = (dev->ring_head + 1u) %
                        HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING;
                dev->ring_count--;
                continue;
            }
            break;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint8_t hbuf[4];
        se_wr32(hbuf, entry->hdr);
        if(hs_common_virtio_chain_write(&chain, &dev->base.mem, 0, hbuf,
                sizeof(hbuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(eff_len > 0)
        {
            if(hs_common_virtio_chain_write(&chain, &dev->base.mem, 4,
                    entry->payload, eff_len, NULL) != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.len = (uint32_t)total;
        c.has_write = 1;
        bool notified = false;
        err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(entry->kind == 1u && dev->notif_count > 0)
        {
            dev->notif_count--;
        }
        else if(entry->kind == 2u && dev->delayed_count > 0)
        {
            dev->delayed_count--;
        }
        dev->ring_head = (dev->ring_head + 1u) %
                HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING;
        dev->ring_count--;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void se_event_cb(void *poll_ctx, const hs_common_virtio_scmi_p2a_msg_t *m)
{
    hs_common_virtio_scmi_t *dev = (hs_common_virtio_scmi_t *)poll_ctx;
    if(dev == NULL || m == NULL)
    {
        return;
    }
    (void)virtio_scmi_event_push_internal_locked(dev, m);
}

void virtio_scmi_events_poll_locked(hs_common_virtio_scmi_t *dev)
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
    if(!virtio_scmi_neg_locked(dev, VIRTIO_SCMI_F_P2A_CHANNELS))
    {
        return;
    }
    if(!virtio_scmi_eventq_valid_locked(dev))
    {
        return;
    }
    if(dev->notif_count >= HS_COMMON_VIRTIO_SCMI_MAX_PENDING_NOTIFICATIONS ||
       dev->delayed_count >= HS_COMMON_VIRTIO_SCMI_MAX_PENDING_DELAYED ||
       dev->ring_count >= HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING)
    {
        return;
    }
    uint32_t free_notif = HS_COMMON_VIRTIO_SCMI_MAX_PENDING_NOTIFICATIONS -
            dev->notif_count;
    uint32_t free_delayed = HS_COMMON_VIRTIO_SCMI_MAX_PENDING_DELAYED -
            dev->delayed_count;
    uint32_t free_ring = HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING - dev->ring_count;
    uint32_t max = free_notif < free_delayed ? free_notif : free_delayed;
    if(free_ring < max)
    {
        max = free_ring;
    }
    if(max > 8u)
    {
        max = 8u;
    }
    (void)dev->backend->poll_events(dev->backend->usr, se_event_cb, dev, max);
}
