/***************************************************************
 * Name:      virtio_split.c
 * Purpose:   实现virtio split ring
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_split.h"
#include "virtio_device.h"
#include <string.h>

static hs_common_virtio_error_t hs_common_virtio_split_fatal(hs_common_virtio_queue_t *q,
        hs_common_virtio_error_t err)
{
    if(q != NULL && q->dev != NULL)
    {
        hs_common_virtio_device_queue_error_locked(q->dev, q);
    }
    return err;
}

static hs_common_virtio_error_t hs_common_virtio_split_read_desc(hs_common_virtio_queue_t *q,
        uint32_t index, uint64_t *addr, uint32_t *len, uint16_t *flags, uint16_t *next)
{
    uint8_t buf[16];
    bool legacy = q->flags.legacy != 0;
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(
            &q->dev->mem, q->desc_addr + (uint64_t)index * 16u, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(addr != NULL)
    {
        *addr = hs_common_virtio_decode_u64(buf + 0, legacy);
    }
    if(len != NULL)
    {
        *len = hs_common_virtio_decode_u32(buf + 8, legacy);
    }
    if(flags != NULL)
    {
        *flags = hs_common_virtio_decode_u16(buf + 12, legacy);
    }
    if(next != NULL)
    {
        *next = hs_common_virtio_decode_u16(buf + 14, legacy);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_split_add_segment(hs_common_virtio_chain_t *chain,
        uint64_t addr, uint32_t len, bool write)
{
    if(!hs_common_virtio_range_valid(addr, len))
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(len == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(chain->seg_count >= HS_COMMON_VIRTIO_CHAIN_SEG_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_DESC_LIMIT;
    }
    uint64_t total = (write ? chain->writable_len : chain->readable_len) + (uint64_t)len;
    if(total > 0xffffffffULL)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    hs_common_virtio_seg_t *seg = &chain->segs[chain->seg_count];
    seg->addr = addr;
    seg->len = len;
    seg->write = write ? 1u : 0u;
    chain->seg_count++;
    if(write)
    {
        chain->writable_len = total;
        chain->has_write = 1;
    }
    else
    {
        chain->readable_len = total;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_split_parse_chain(hs_common_virtio_queue_t *q,
        uint32_t head, hs_common_virtio_chain_t *chain)
{
    memset(chain, 0, sizeof(*chain));
    chain->id = head;
    chain->legacy = q->flags.legacy ? 1u : 0u;
    uint32_t main_count = 0;
    uint32_t cur = head;
    for(;;)
    {
        if(cur >= q->size)
        {
            return HS_COMMON_VIRTIO_ERR_DESC;
        }
        uint64_t addr = 0;
        uint32_t len = 0;
        uint16_t flags = 0;
        uint16_t next = 0;
        hs_common_virtio_error_t err = hs_common_virtio_split_read_desc(q, cur, &addr, &len, &flags, &next);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        main_count++;
        if(main_count > q->size)
        {
            return HS_COMMON_VIRTIO_ERR_DESC;
        }
        chain->ndescs = main_count;
        if((flags & HS_COMMON_VIRTIO_DESC_F_INDIRECT) != 0)
        {
            if(!hs_common_virtio_device_feature_negotiated_locked(q->dev,
                    HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC))
            {
                return HS_COMMON_VIRTIO_ERR_DESC;
            }
            if((flags & HS_COMMON_VIRTIO_DESC_F_NEXT) != 0)
            {
                return HS_COMMON_VIRTIO_ERR_DESC;
            }
            if(len == 0 || (len % 16u) != 0)
            {
                return HS_COMMON_VIRTIO_ERR_DESC;
            }
            uint32_t table_count = len / 16u;
            if(table_count > q->size || !hs_common_virtio_range_valid(addr, len))
            {
                return HS_COMMON_VIRTIO_ERR_RANGE;
            }
            uint32_t entry = 0;
            uint32_t steps = 0;
            for(;;)
            {
                if(entry >= table_count || steps >= table_count)
                {
                    return HS_COMMON_VIRTIO_ERR_DESC;
                }
                uint8_t buf[16];
                err = hs_common_virtio_guest_mem_read(&q->dev->mem,
                        addr + (uint64_t)entry * 16u, buf, sizeof(buf));
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                bool legacy = q->flags.legacy != 0;
                uint64_t eaddr = hs_common_virtio_decode_u64(buf + 0, legacy);
                uint32_t elen = hs_common_virtio_decode_u32(buf + 8, legacy);
                uint16_t eflags = hs_common_virtio_decode_u16(buf + 12, legacy);
                uint16_t enext = hs_common_virtio_decode_u16(buf + 14, legacy);
                if((eflags & HS_COMMON_VIRTIO_DESC_F_INDIRECT) != 0)
                {
                    return HS_COMMON_VIRTIO_ERR_DESC;
                }
                bool ewrite = (eflags & HS_COMMON_VIRTIO_DESC_F_WRITE) != 0;
                err = hs_common_virtio_split_add_segment(chain, eaddr, elen, ewrite);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                steps++;
                if((eflags & HS_COMMON_VIRTIO_DESC_F_NEXT) != 0)
                {
                    if(enext >= table_count)
                    {
                        return HS_COMMON_VIRTIO_ERR_DESC;
                    }
                    entry = enext;
                }
                else
                {
                    break;
                }
            }
            chain->indirect = 1;
            break;
        }
        bool write = (flags & HS_COMMON_VIRTIO_DESC_F_WRITE) != 0;
        err = hs_common_virtio_split_add_segment(chain, addr, len, write);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if((flags & HS_COMMON_VIRTIO_DESC_F_NEXT) != 0)
        {
            if(next >= q->size)
            {
                return HS_COMMON_VIRTIO_ERR_DESC;
            }
            cur = next;
            continue;
        }
        break;
    }
    chain->ndescs = main_count;
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_split_pop_state_ok(hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL || !q->flags.ready ||
       q->flags.broken || q->flags.resetting || q->size == 0)
    {
        return false;
    }
    return hs_common_virtio_device_can_process_locked(q->dev);
}

hs_common_virtio_error_t hs_common_virtio_split_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain)
{
    if(q == NULL || chain == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_split_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    bool legacy = q->flags.legacy != 0;
    uint16_t avail_idx = 0;
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
            &q->dev->mem, q->driver_addr + 2u, legacy, &avail_idx);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    hs_common_virtio_read_barrier();
    uint16_t avail = (uint16_t)(avail_idx - q->last_avail_idx);
    if(avail > q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    if(avail == 0)
    {
        return HS_COMMON_VIRTIO_ERR_EMPTY;
    }
    if(q->inuse >= q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    uint16_t next_idx = q->last_avail_idx;
    uint16_t head = 0;
    err = hs_common_virtio_guest_mem_read_u16(&q->dev->mem,
            q->driver_addr + 4u + 2u * (uint32_t)(next_idx % q->size), legacy, &head);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    next_idx++;
    if(head >= q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    err = hs_common_virtio_split_parse_chain(q, head, chain);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, err);
    }
    q->last_avail_idx = next_idx;
    q->inuse++;
    chain->seq = q->seq_next;
    q->seq_next++;
    hs_common_virtio_write_barrier();
    if(hs_common_virtio_device_feature_negotiated_locked(q->dev,
            HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
    {
        err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem,
                q->device_addr + 4u + 8u * (uint64_t)q->size, legacy, q->last_avail_idx);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_split_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain)
{
    if(q == NULL || cursor == NULL || chain == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!cursor->initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(!hs_common_virtio_split_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    bool legacy = q->flags.legacy != 0;
    uint16_t avail_idx = 0;
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
            &q->dev->mem, q->driver_addr + 2u, legacy, &avail_idx);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    hs_common_virtio_read_barrier();
    uint16_t avail = (uint16_t)(avail_idx - cursor->split_next_idx);
    if(avail > q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    if(avail == 0)
    {
        return HS_COMMON_VIRTIO_ERR_EMPTY;
    }
    uint16_t next_idx = cursor->split_next_idx;
    uint16_t head = 0;
    err = hs_common_virtio_guest_mem_read_u16(&q->dev->mem,
            q->driver_addr + 4u + 2u * (uint32_t)(next_idx % q->size), legacy, &head);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    next_idx++;
    if(head >= q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    err = hs_common_virtio_split_parse_chain(q, head, chain);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, err);
    }
    if((uint64_t)q->inuse + cursor->inuse_add + 1u > q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    chain->seq = cursor->seq_base + cursor->peeked;
    cursor->peeked++;
    cursor->inuse_add++;
    cursor->split_next_idx = next_idx;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_split_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor)
{
    if(q == NULL || cursor == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!cursor->initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(!hs_common_virtio_split_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint16_t committed_idx = cursor->split_next_idx;
    uint32_t committed_inuse = cursor->inuse_add;
    uint32_t committed_seq = cursor->seq_base + cursor->peeked;
    memset(cursor, 0, sizeof(*cursor));
    q->last_avail_idx = committed_idx;
    q->inuse += committed_inuse;
    q->seq_next = committed_seq;
    hs_common_virtio_write_barrier();
    if(hs_common_virtio_device_feature_negotiated_locked(q->dev,
            HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
    {
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem,
                q->device_addr + 4u + 8u * (uint64_t)q->size,
                q->flags.legacy != 0, q->last_avail_idx);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_split_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count)
{
    if(q == NULL || count == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!q->flags.ready || q->flags.broken || q->flags.resetting ||
       !hs_common_virtio_device_can_process_locked(q->dev) || q->size == 0)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(max_count == 0)
    {
        *count = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    bool legacy = q->flags.legacy != 0;
    uint16_t avail_idx = 0;
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
            &q->dev->mem, q->driver_addr + 2u, legacy, &avail_idx);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    hs_common_virtio_read_barrier();
    uint16_t avail = (uint16_t)(avail_idx - q->last_avail_idx);
    if(avail > q->size)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    *count = avail < max_count ? (uint32_t)avail : max_count;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_split_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified)
{
    if(notified != NULL)
    {
        *notified = false;
    }
    if(q == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_t *dev = q->dev;
    if(!q->flags.ready || q->flags.broken || q->flags.resetting || q->size == 0 ||
       dev->flags.resetting || dev->flags.suspended || dev->flags.resume_pending)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(count == 0 || items == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(count > q->inuse)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    bool inorder = hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_IN_ORDER);
    if(inorder)
    {
        for(uint32_t i = 0; i < count; i++)
        {
            if(items[i].seq != (uint32_t)(q->seq_complete + i))
            {
                return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_ORDER);
            }
        }
    }
    bool legacy = q->flags.legacy != 0;
    for(uint32_t i = 0; i < count; i++)
    {
        uint16_t slot = (uint16_t)(((uint16_t)(q->used_idx + (uint16_t)i)) % q->size);
        uint64_t elem = q->device_addr + 4u + 8u * (uint64_t)slot;
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u32(
                &dev->mem, elem, legacy, items[i].id);
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_guest_mem_write_u32(&dev->mem, elem + 4u, legacy, items[i].len);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
    }
    uint16_t old_used = q->used_idx;
    uint16_t new_used = (uint16_t)(q->used_idx + (uint16_t)count);
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(
            &dev->mem, q->device_addr + 2u, legacy, new_used);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    q->used_idx = new_used;
    q->inuse -= count;
    if(inorder)
    {
        q->seq_complete += count;
    }
    hs_common_virtio_write_barrier();
    if(!q->flags.notify_pending)
    {
        q->notify_old = old_used;
        q->flags.notify_pending = 1;
    }
    q->notify_new = new_used;
    if(!defer_notify)
    {
        bool res = hs_common_virtio_split_notify_used_locked(q);
        if(notified != NULL)
        {
            *notified = res;
        }
        if(q->flags.broken)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_split_notify_used_locked(hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *dev = q->dev;
    if(!q->flags.ready || q->flags.broken || q->flags.resetting ||
       dev->flags.resetting || dev->flags.suspended || dev->flags.resume_pending)
    {
        q->flags.notify_pending = 0;
        q->flags.notify_wrap_toggled = 0;
        q->notify_old = 0;
        q->notify_new = 0;
        return false;
    }
    if(!q->flags.notify_pending)
    {
        return false;
    }
    bool legacy = q->flags.legacy != 0;
    uint16_t new_idx = (uint16_t)q->notify_new;
    uint16_t old_idx = (uint16_t)q->notify_old;
    bool notify = false;
    bool io_err = false;
    if(!io_err && hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY) && q->inuse == 0)
    {
        uint16_t avail_idx = 0;
        if(hs_common_virtio_guest_mem_read_u16(&dev->mem,
                q->driver_addr + 2u, legacy, &avail_idx) != HS_COMMON_VIRTIO_OK)
        {
            io_err = true;
        }
        else
        {
            hs_common_virtio_read_barrier();
            if(avail_idx == q->last_avail_idx)
            {
                notify = true;
            }
        }
    }
    if(!io_err && !notify)
    {
        if(hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
        {
            uint16_t used_event = 0;
            if(hs_common_virtio_guest_mem_read_u16(&dev->mem,
                    q->driver_addr + 4u + 2u * (uint64_t)q->size,
                    legacy, &used_event) != HS_COMMON_VIRTIO_OK)
            {
                io_err = true;
            }
            else
            {
                hs_common_virtio_read_barrier();
                notify = hs_common_virtio_need_event(used_event, new_idx, old_idx);
            }
        }
        else
        {
            uint16_t flags = 0;
            if(hs_common_virtio_guest_mem_read_u16(&dev->mem,
                    q->driver_addr, legacy, &flags) != HS_COMMON_VIRTIO_OK)
            {
                io_err = true;
            }
            else
            {
                hs_common_virtio_read_barrier();
                notify = (flags & HS_COMMON_VIRTIO_AVAIL_F_NO_INTERRUPT) == 0;
            }
        }
    }
    q->flags.notify_pending = 0;
    q->flags.notify_wrap_toggled = 0;
    q->notify_old = 0;
    q->notify_new = 0;
    if(io_err)
    {
        hs_common_virtio_device_queue_error_locked(dev, q);
        hs_common_virtio_device_interrupt_raise_locked(dev, 0x1u);
        return true;
    }
    if(notify)
    {
        hs_common_virtio_device_interrupt_raise_locked(dev, 0x1u);
    }
    return notify;
}

hs_common_virtio_error_t hs_common_virtio_split_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify)
{
    if(q == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!q->flags.ready || q->flags.broken || q->flags.resetting ||
       !hs_common_virtio_device_config_update_allowed_locked(q->dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    bool legacy = q->flags.legacy != 0;
    if(hs_common_virtio_device_feature_negotiated_locked(q->dev,
            HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
    {
        uint16_t flags = 0;
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
                &q->dev->mem, q->device_addr, legacy, &flags);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        if((flags & HS_COMMON_VIRTIO_USED_F_NO_NOTIFY) != 0)
        {
            flags &= (uint16_t)~HS_COMMON_VIRTIO_USED_F_NO_NOTIFY;
            err = hs_common_virtio_guest_mem_write_u16(
                    &q->dev->mem, q->device_addr, legacy, flags);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
            }
        }
        uint16_t event = enable_notify ? q->last_avail_idx :
                (uint16_t)(q->last_avail_idx + (uint16_t)q->size - 1u);
        err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem,
                q->device_addr + 4u + 8u * (uint64_t)q->size, legacy, event);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
    }
    else
    {
        uint16_t flags = 0;
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
                &q->dev->mem, q->device_addr, legacy, &flags);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        if(enable_notify)
        {
            flags &= (uint16_t)~HS_COMMON_VIRTIO_USED_F_NO_NOTIFY;
        }
        else
        {
            flags |= (uint16_t)HS_COMMON_VIRTIO_USED_F_NO_NOTIFY;
        }
        err = hs_common_virtio_guest_mem_write_u16(
                &q->dev->mem, q->device_addr, legacy, flags);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_split_enable_init_locked(
        hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool legacy = q->flags.legacy != 0;
    hs_common_virtio_error_t err;
    if(hs_common_virtio_device_feature_negotiated_locked(q->dev,
            HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
    {
        err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem,
                q->device_addr + 4u + 8u * (uint64_t)q->size, legacy, q->last_avail_idx);
    }
    else
    {
        uint16_t flags = 0;
        err = hs_common_virtio_guest_mem_read_u16(&q->dev->mem,
                q->device_addr, legacy, &flags);
        if(err == HS_COMMON_VIRTIO_OK)
        {
            flags &= (uint16_t)~HS_COMMON_VIRTIO_USED_F_NO_NOTIFY;
            err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem,
                    q->device_addr, legacy, flags);
        }
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_split_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    hs_common_virtio_write_barrier();
    return HS_COMMON_VIRTIO_OK;
}
