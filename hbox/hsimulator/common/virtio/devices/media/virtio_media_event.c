/***************************************************************
 * Name:      virtio_media_event.c
 * Purpose:   实现virtio-media事件环、事件队列与DQBUF指针清理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>
#ifdef errno
#pragma push_macro("errno")
#undef errno
#define HS_MEDIA_EVENT_ERRNO_PUSHED 1
#endif

static void hs_common_me_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static uint32_t hs_common_me_rd32(const uint8_t *buf)
{
    return hs_common_virtio_decode_u32(buf, false);
}

static void hs_common_me_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

void virtio_media_event_clear_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->events_head = 0;
    dev->events_count = 0;
}

static bool hs_common_me_chain_only_write(const hs_common_virtio_chain_t *chain)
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

static bool hs_common_me_prepare_dqbuf(uint8_t p[600])
{
    uint32_t type = hs_common_me_rd32(p + MEDIA_V4L2_BUFFER_OFF_TYPE);
    uint32_t memory = hs_common_me_rd32(p + MEDIA_V4L2_BUFFER_OFF_MEMORY);
    bool multi = (type == MEDIA_V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE ||
                  type == MEDIA_V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE);
    uint8_t *planes = p + MEDIA_V4L2_BUFFER_SIZE;
    if(multi)
    {
        uint32_t count = hs_common_me_rd32(p + MEDIA_V4L2_BUFFER_OFF_LENGTH);
        if(count > VIRTIO_MEDIA_MAX_PLANES)
        {
            return false;
        }
        memset(p + MEDIA_V4L2_BUFFER_OFF_M, 0, 8u);
        if(count < VIRTIO_MEDIA_MAX_PLANES)
        {
            memset(planes + count * MEDIA_V4L2_PLANE_SIZE, 0,
                    (VIRTIO_MEDIA_MAX_PLANES - count) * MEDIA_V4L2_PLANE_SIZE);
        }
        for(uint32_t i = 0; i < count; i++)
        {
            uint8_t *pl = planes + i * MEDIA_V4L2_PLANE_SIZE;
            if(memory == MEDIA_V4L2_MEMORY_USERPTR)
            {
                memset(pl + MEDIA_V4L2_PLANE_OFF_M, 0, 8u);
            }
        }
    }
    else
    {
        memset(planes, 0, VIRTIO_MEDIA_MAX_PLANES * MEDIA_V4L2_PLANE_SIZE);
        if(memory == MEDIA_V4L2_MEMORY_USERPTR)
        {
            memset(p + MEDIA_V4L2_BUFFER_OFF_M, 0, 8u);
        }
    }
    return true;
}

int virtio_media_event_push_internal_locked(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev)
{
    if(dev == NULL || ev == NULL)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
    }
    if(ev->kind == VIRTIO_MEDIA_EVT_CONFIG_CHANGED)
    {
        virtio_media_config_snapshot_locked(dev);
        return 0;
    }
    if(ev->kind != VIRTIO_MEDIA_EVT_ERROR &&
       ev->kind != VIRTIO_MEDIA_EVT_DQBUF &&
       ev->kind != VIRTIO_MEDIA_EVT_EVENT)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
    }
    hs_common_virtio_media_session_t *sess =
            virtio_media_session_find_locked(dev, ev->session_id);
    if(sess == NULL || sess->state != VIRTIO_MEDIA_SESSION_ACTIVE)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
    }
    if(ev->kind == VIRTIO_MEDIA_EVT_ERROR && ev->errno == 0)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
    }
    if(ev->kind == VIRTIO_MEDIA_EVT_DQBUF)
    {
        if(ev->payload == NULL || ev->payload_len != 600u)
        {
            return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
        }
        uint8_t payload[600];
        memcpy(payload, ev->payload, sizeof(payload));
        if(!hs_common_me_prepare_dqbuf(payload))
        {
            return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
        }
        if(dev->events_count >= HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS)
        {
            return (int)HS_COMMON_VIRTIO_MEDIA_ENOSPC;
        }
        uint32_t idx = (dev->events_head + dev->events_count) %
                HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS;
        hs_common_virtio_media_event_entry_t *e = &dev->events[idx];
        memset(e, 0, sizeof(*e));
        e->size = 608u;
        hs_common_me_wr32(e->data + 0, VIRTIO_MEDIA_EVT_DQBUF);
        hs_common_me_wr32(e->data + 4, ev->session_id);
        memcpy(e->data + 8, payload, sizeof(payload));
        dev->events_count++;
        return 0;
    }
    if(ev->kind == VIRTIO_MEDIA_EVT_EVENT)
    {
        if(ev->payload == NULL || ev->payload_len != 136u)
        {
            return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
        }
        if(dev->events_count >= HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS)
        {
            return (int)HS_COMMON_VIRTIO_MEDIA_ENOSPC;
        }
        uint32_t idx = (dev->events_head + dev->events_count) %
                HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS;
        hs_common_virtio_media_event_entry_t *e = &dev->events[idx];
        memset(e, 0, sizeof(*e));
        e->size = 144u;
        hs_common_me_wr32(e->data + 0, VIRTIO_MEDIA_EVT_EVENT);
        hs_common_me_wr32(e->data + 4, ev->session_id);
        memcpy(e->data + 8, ev->payload, 136u);
        dev->events_count++;
        return 0;
    }
    /* ERROR */
    if(dev->events_count >= HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_ENOSPC;
    }
    uint32_t idx = (dev->events_head + dev->events_count) %
            HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS;
    hs_common_virtio_media_event_entry_t *e = &dev->events[idx];
    memset(e, 0, sizeof(*e));
    e->size = 16u;
    hs_common_me_wr32(e->data + 0, VIRTIO_MEDIA_EVT_ERROR);
    hs_common_me_wr32(e->data + 4, ev->session_id);
    hs_common_me_wr32(e->data + 8, ev->errno);
    hs_common_me_wr32(e->data + 12, 0);
    dev->events_count++;
    sess->state = VIRTIO_MEDIA_SESSION_ERRORED;
    sess->err_errno = ev->errno;
    (void)hs_common_me_wr64;
    return 0;
}

int hs_common_virtio_media_event_push_locked(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev)
{
    return virtio_media_event_push_internal_locked(dev, ev);
}

int hs_common_virtio_media_event_push(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev)
{
    if(dev == NULL)
    {
        return (int)HS_COMMON_VIRTIO_MEDIA_EINVAL;
    }
    hs_common_virtio_device_lock(&dev->base);
    int r = hs_common_virtio_media_event_push_locked(dev, ev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return r;
}

bool virtio_media_eventq_valid_locked(hs_common_virtio_media_t *dev)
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
        valid = hs_common_me_chain_only_write(&chain) && chain.writable_len >= 16u;
    }
    hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
    return valid;
}

hs_common_virtio_error_t virtio_media_events_send_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->events_count == 0)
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
    for(uint32_t limit = 0; limit < 16u; limit++)
    {
        if(dev->events_count == 0)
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
        hs_common_virtio_media_event_entry_t *e = &dev->events[dev->events_head];
        if(!hs_common_me_chain_only_write(&chain) || chain.writable_len < e->size)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(hs_common_virtio_chain_write(&chain, &dev->base.mem, 0, e->data,
                e->size, NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.len = e->size;
        c.has_write = 1;
        bool notified = false;
        err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->events_head = (dev->events_head + 1u) %
                HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS;
        dev->events_count--;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_me_event_cb(hs_common_virtio_media_t *dev, const hs_common_virtio_media_event_rec_t *ev)
{
    if(dev == NULL || ev == NULL)
    {
        return;
    }
    (void)virtio_media_event_push_internal_locked(dev, ev);
}

void virtio_media_events_poll_locked(hs_common_virtio_media_t *dev)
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
    if(!virtio_media_eventq_valid_locked(dev))
    {
        return;
    }
    if(dev->events_count >= HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS)
    {
        return;
    }
    uint32_t free_slots = HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS - dev->events_count;
    uint32_t max = free_slots > 8u ? 8u : free_slots;
    (void)dev->backend->poll_events(dev, hs_common_me_event_cb, dev, max);
}

void hs_common_virtio_media_event_rec_init(hs_common_virtio_media_event_rec_t *ev)
{
    if(ev == NULL) { return; }
    memset(ev, 0, sizeof(*ev));
}
void hs_common_virtio_media_event_rec_set_header(hs_common_virtio_media_event_rec_t *ev,
        uint32_t kind, uint32_t session_id, uint32_t err_no)
{
    if(ev == NULL) { return; }
    ev->kind = kind; ev->session_id = session_id; ev->errno = err_no; ev->reserved = 0u;
}
void hs_common_virtio_media_event_rec_get_header(const hs_common_virtio_media_event_rec_t *ev,
        uint32_t *kind, uint32_t *session_id, uint32_t *err_no)
{
    if(kind != NULL) { *kind = ev != NULL ? ev->kind : 0u; }
    if(session_id != NULL) { *session_id = ev != NULL ? ev->session_id : 0u; }
    if(err_no != NULL) { *err_no = ev != NULL ? ev->errno : 0u; }
}
void hs_common_virtio_media_event_rec_set_payload(hs_common_virtio_media_event_rec_t *ev,
        const uint8_t *payload, uint32_t payload_len)
{
    if(ev == NULL) { return; }
    ev->payload = payload;
    ev->payload_len = payload != NULL ? payload_len : 0u;
}
void hs_common_virtio_media_event_rec_get_payload(const hs_common_virtio_media_event_rec_t *ev,
        const uint8_t **payload, uint32_t *payload_len)
{
    if(payload != NULL) { *payload = ev != NULL ? ev->payload : NULL; }
    if(payload_len != NULL) { *payload_len = ev != NULL ? ev->payload_len : 0u; }
}

#ifdef HS_MEDIA_EVENT_ERRNO_PUSHED
#pragma pop_macro("errno")
#undef HS_MEDIA_EVENT_ERRNO_PUSHED
#endif
