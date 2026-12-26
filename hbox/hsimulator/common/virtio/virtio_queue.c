/***************************************************************
 * Name:      virtio_queue.c
 * Purpose:   实现virtio队列分发接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_queue.h"
#include "virtio_split.h"
#include "virtio_packed.h"
#include "virtio_device.h"
#include <string.h>

hs_common_virtio_error_t hs_common_virtio_queue_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_avail_count_locked(q, max_count, count);
    }
    return hs_common_virtio_split_avail_count_locked(q, max_count, count);
}

hs_common_virtio_error_t hs_common_virtio_queue_has_avail_locked(
        hs_common_virtio_queue_t *q, bool *has)
{
    if(has == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    *has = false;
    uint32_t count = 0;
    hs_common_virtio_error_t err = hs_common_virtio_queue_avail_count_locked(q, 1, &count);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    *has = count > 0;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_queue_peek_begin_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor)
{
    if(q == NULL || cursor == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!q->flags.ready || q->flags.broken || q->flags.resetting ||
       q->size == 0 || !hs_common_virtio_device_can_process_locked(q->dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    memset(cursor, 0, sizeof(*cursor));
    cursor->initialized = 1;
    cursor->peeked = 0;
    cursor->inuse_add = 0;
    cursor->seq_base = q->seq_next;
    if(q->flags.packed)
    {
        cursor->packed_off = q->next_avail_off;
        cursor->packed_wrap = q->avail_wrap;
    }
    else
    {
        cursor->split_next_idx = q->last_avail_idx;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_queue_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain)
{
    if(q == NULL || cursor == NULL || chain == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!cursor->initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_peek_next_locked(q, cursor, chain);
    }
    return hs_common_virtio_split_peek_next_locked(q, cursor, chain);
}

hs_common_virtio_error_t hs_common_virtio_queue_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor)
{
    if(q == NULL || cursor == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!cursor->initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_peek_commit_locked(q, cursor);
    }
    return hs_common_virtio_split_peek_commit_locked(q, cursor);
}

void hs_common_virtio_queue_peek_rollback_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor)
{
    (void)q;
    if(cursor == NULL)
    {
        return;
    }
    memset(cursor, 0, sizeof(*cursor));
}

hs_common_virtio_error_t hs_common_virtio_queue_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain)
{
    if(q == NULL || chain == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_pop_locked(q, chain);
    }
    return hs_common_virtio_split_pop_locked(q, chain);
}

hs_common_virtio_error_t hs_common_virtio_queue_complete_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *completion,
        bool *notified)
{
    if(q == NULL || completion == NULL)
    {
        if(notified != NULL)
        {
            *notified = false;
        }
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_queue_complete_batch_locked(q, completion, 1, false, notified);
}

hs_common_virtio_error_t hs_common_virtio_queue_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified)
{
    if(q == NULL)
    {
        if(notified != NULL)
        {
            *notified = false;
        }
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_complete_batch_locked(q, items, count,
                defer_notify, notified);
    }
    return hs_common_virtio_split_complete_batch_locked(q, items, count,
            defer_notify, notified);
}

bool hs_common_virtio_queue_notify_used_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL)
    {
        return false;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_notify_used_locked(q);
    }
    return hs_common_virtio_split_notify_used_locked(q);
}

hs_common_virtio_error_t hs_common_virtio_queue_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify)
{
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(q->flags.packed)
    {
        return hs_common_virtio_packed_set_avail_notify_suppress_locked(q, enable_notify);
    }
    return hs_common_virtio_split_set_avail_notify_suppress_locked(q, enable_notify);
}

bool hs_common_virtio_queue_is_empty_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL)
    {
        return true;
    }
    if(!q->flags.ready || q->flags.broken || q->flags.resetting ||
       !hs_common_virtio_device_can_process_locked(q->dev))
    {
        return true;
    }
    uint32_t count = 0;
    hs_common_virtio_error_t err = hs_common_virtio_queue_avail_count_locked(q, 1, &count);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return true;
    }
    return count == 0;
}
