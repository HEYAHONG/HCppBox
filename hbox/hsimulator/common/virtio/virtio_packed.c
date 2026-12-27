/***************************************************************
 * Name:      virtio_packed.c
 * Purpose:   实现virtio packed ring
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_packed.h"
#include "virtio_device.h"
#include <string.h>

static hs_common_virtio_error_t hs_common_virtio_packed_fatal(hs_common_virtio_queue_t *q,
        hs_common_virtio_error_t err)
{
    if(q != NULL && q->dev != NULL)
    {
        hs_common_virtio_device_queue_error_locked(q->dev, q);
    }
    return err;
}

static void hs_common_virtio_packed_advance(uint32_t size, uint32_t *off, uint32_t *wrap, uint32_t n)
{
    if(size == 0 || n == 0)
    {
        return;
    }
    uint64_t v = (uint64_t)*off + (uint64_t)n;
    if(v >= size)
    {
        v %= size;
        *wrap ^= 1u;
        if(*off + n >= 2u * size)
        {
            /* n <= size 时最多切换一次；保留通用写法 */
            *wrap ^= 1u;
        }
    }
    *off = (uint32_t)v;
}

static void hs_common_virtio_packed_retreat(uint32_t size, uint32_t *off, uint32_t *wrap, uint32_t n)
{
    if(size == 0 || n == 0)
    {
        return;
    }
    if(*off >= n)
    {
        *off -= n;
    }
    else
    {
        *off = *off + size - n;
        *wrap ^= 1u;
    }
}

static bool hs_common_virtio_packed_flags_available(uint16_t flags, uint32_t wrap)
{
    bool avail = (flags & HS_COMMON_VIRTIO_DESC_F_AVAIL) != 0;
    bool used = (flags & HS_COMMON_VIRTIO_DESC_F_USED) != 0;
    bool wrap_bit = wrap != 0;
    return (avail != used) && (avail == wrap_bit);
}

static hs_common_virtio_error_t hs_common_virtio_packed_read_flags(hs_common_virtio_queue_t *q,
        uint32_t off, uint16_t *flags)
{
    uint8_t buf[2];
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(&q->dev->mem,
            q->desc_addr + (uint64_t)off * 16u + 14u, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    *flags = hs_common_virtio_decode_u16(buf, false);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_packed_read_desc(hs_common_virtio_queue_t *q,
        uint32_t off, uint64_t *addr, uint32_t *len, uint16_t *id, uint16_t *flags)
{
    uint8_t buf[16];
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(&q->dev->mem,
            q->desc_addr + (uint64_t)off * 16u, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(addr != NULL)
    {
        *addr = hs_common_virtio_decode_u64(buf + 0, false);
    }
    if(len != NULL)
    {
        *len = hs_common_virtio_decode_u32(buf + 8, false);
    }
    if(id != NULL)
    {
        *id = hs_common_virtio_decode_u16(buf + 12, false);
    }
    if(flags != NULL)
    {
        *flags = hs_common_virtio_decode_u16(buf + 14, false);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_packed_add_segment(hs_common_virtio_chain_t *chain,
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

static hs_common_virtio_error_t hs_common_virtio_packed_parse_chain(hs_common_virtio_queue_t *q,
        uint32_t start_off, uint32_t start_wrap, hs_common_virtio_chain_t *chain,
        uint32_t *final_off, uint32_t *final_wrap)
{
    memset(chain, 0, sizeof(*chain));
    uint32_t off = start_off;
    uint32_t wrap = start_wrap;
    uint64_t addr = 0;
    uint32_t len = 0;
    uint16_t id = 0;
    uint16_t flags = 0;
    hs_common_virtio_error_t err = hs_common_virtio_packed_read_desc(q, off, &addr, &len, &id, &flags);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if((flags & HS_COMMON_VIRTIO_DESC_F_INDIRECT) != 0)
    {
        if((flags & HS_COMMON_VIRTIO_DESC_F_NEXT) != 0)
        {
            return HS_COMMON_VIRTIO_ERR_DESC;
        }
        if(!hs_common_virtio_device_feature_negotiated_locked(q->dev,
                HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC))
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
        for(uint32_t entry = 0; entry < table_count; entry++)
        {
            uint8_t buf[16];
            err = hs_common_virtio_guest_mem_read(&q->dev->mem,
                    addr + (uint64_t)entry * 16u, buf, sizeof(buf));
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            uint64_t eaddr = hs_common_virtio_decode_u64(buf + 0, false);
            uint32_t elen = hs_common_virtio_decode_u32(buf + 8, false);
            uint16_t eflags = hs_common_virtio_decode_u16(buf + 12, false);
            err = hs_common_virtio_packed_add_segment(chain, eaddr, elen,
                    (eflags & HS_COMMON_VIRTIO_DESC_F_WRITE) != 0);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        chain->id = id;
        chain->ndescs = 1;
        chain->indirect = 1;
        hs_common_virtio_packed_advance(q->size, &off, &wrap, 1);
        *final_off = off;
        *final_wrap = wrap;
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t ndescs = 0;
    uint16_t last_id = 0;
    bool first = true;
    for(;;)
    {
        if(!first)
        {
            uint16_t next_flags = 0;
            err = hs_common_virtio_packed_read_flags(q, off, &next_flags);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            hs_common_virtio_read_barrier();
            if(!hs_common_virtio_packed_flags_available(next_flags, wrap))
            {
                return HS_COMMON_VIRTIO_ERR_DESC;
            }
            err = hs_common_virtio_packed_read_desc(q, off, &addr, &len, &id, &flags);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        if((flags & HS_COMMON_VIRTIO_DESC_F_INDIRECT) != 0)
        {
            return HS_COMMON_VIRTIO_ERR_DESC;
        }
        err = hs_common_virtio_packed_add_segment(chain, addr, len,
                (flags & HS_COMMON_VIRTIO_DESC_F_WRITE) != 0);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        ndescs++;
        if(ndescs > q->size)
        {
            return HS_COMMON_VIRTIO_ERR_DESC;
        }
        last_id = id;
        first = false;
        hs_common_virtio_packed_advance(q->size, &off, &wrap, 1);
        if((flags & HS_COMMON_VIRTIO_DESC_F_NEXT) == 0)
        {
            break;
        }
    }
    chain->id = last_id;
    chain->ndescs = ndescs;
    *final_off = off;
    *final_wrap = wrap;
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_packed_pop_state_ok(hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL || !q->flags.ready ||
       q->flags.broken || q->flags.resetting || q->size == 0)
    {
        return false;
    }
    return hs_common_virtio_device_can_process_locked(q->dev);
}

hs_common_virtio_error_t hs_common_virtio_packed_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain)
{
    if(q == NULL || chain == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_packed_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint16_t flags = 0;
    hs_common_virtio_error_t err = hs_common_virtio_packed_read_flags(q, q->next_avail_off, &flags);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_packed_fatal(q, err);
    }
    hs_common_virtio_read_barrier();
    if(!hs_common_virtio_packed_flags_available(flags, q->avail_wrap))
    {
        return HS_COMMON_VIRTIO_ERR_EMPTY;
    }
    uint32_t final_off = 0;
    uint32_t final_wrap = 0;
    err = hs_common_virtio_packed_parse_chain(q, q->next_avail_off, q->avail_wrap,
            chain, &final_off, &final_wrap);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_packed_fatal(q, err);
    }
    if((uint64_t)q->inuse + (uint64_t)chain->ndescs > q->size)
    {
        return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    hs_common_virtio_write_barrier();
    q->next_avail_off = final_off;
    q->avail_wrap = final_wrap;
    q->inuse += chain->ndescs;
    chain->seq = q->seq_next;
    q->seq_next++;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_packed_peek_next_locked(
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
    if(!hs_common_virtio_packed_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint16_t flags = 0;
    hs_common_virtio_error_t err = hs_common_virtio_packed_read_flags(q, cursor->packed_off, &flags);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_packed_fatal(q, err);
    }
    hs_common_virtio_read_barrier();
    if(!hs_common_virtio_packed_flags_available(flags, cursor->packed_wrap))
    {
        return HS_COMMON_VIRTIO_ERR_EMPTY;
    }
    uint32_t final_off = 0;
    uint32_t final_wrap = 0;
    err = hs_common_virtio_packed_parse_chain(q, cursor->packed_off, cursor->packed_wrap,
            chain, &final_off, &final_wrap);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_packed_fatal(q, err);
    }
    if((uint64_t)q->inuse + cursor->inuse_add + (uint64_t)chain->ndescs > q->size)
    {
        return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    chain->seq = cursor->seq_base + cursor->peeked;
    cursor->peeked++;
    cursor->inuse_add += chain->ndescs;
    cursor->packed_off = final_off;
    cursor->packed_wrap = final_wrap;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_packed_peek_commit_locked(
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
    if(!hs_common_virtio_packed_pop_state_ok(q))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint32_t off = cursor->packed_off;
    uint32_t wrap = cursor->packed_wrap;
    uint32_t add = cursor->inuse_add;
    uint32_t seq = cursor->seq_base + cursor->peeked;
    memset(cursor, 0, sizeof(*cursor));
    q->next_avail_off = off;
    q->avail_wrap = wrap;
    q->inuse += add;
    q->seq_next = seq;
    hs_common_virtio_write_barrier();
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_packed_avail_count_locked(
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
    uint32_t off = q->next_avail_off;
    uint32_t wrap = q->avail_wrap;
    uint32_t found = 0;
    while(found < max_count)
    {
        uint16_t flags = 0;
        hs_common_virtio_error_t err = hs_common_virtio_packed_read_flags(q, off, &flags);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, err);
        }
        hs_common_virtio_read_barrier();
        if(!hs_common_virtio_packed_flags_available(flags, wrap))
        {
            break;
        }
        hs_common_virtio_chain_t temp;
        uint32_t final_off = 0;
        uint32_t final_wrap = 0;
        err = hs_common_virtio_packed_parse_chain(q, off, wrap, &temp, &final_off, &final_wrap);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, err);
        }
        off = final_off;
        wrap = final_wrap;
        found++;
    }
    *count = found;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_packed_complete_batch_locked(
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
    uint32_t sum_ndescs = 0;
    for(uint32_t i = 0; i < count; i++)
    {
        if(items[i].ndescs == 0 || items[i].ndescs > q->size)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
        }
        if((uint64_t)sum_ndescs + items[i].ndescs > 0xffffffffULL)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_RANGE);
        }
        sum_ndescs += items[i].ndescs;
    }
    if(sum_ndescs > q->inuse)
    {
        return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_DESC);
    }
    bool inorder = hs_common_virtio_device_feature_negotiated_locked(dev,
            HS_COMMON_VIRTIO_F_IN_ORDER);
    if(inorder)
    {
        for(uint32_t i = 0; i < count; i++)
        {
            if(items[i].seq != (uint32_t)(q->seq_complete + i))
            {
                return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_ORDER);
            }
        }
    }
    uint32_t start_wrap = q->used_wrap;
    uint32_t off = q->next_used_off;
    uint32_t wrap = start_wrap;
    for(uint32_t i = 0; i < count; i++)
    {
        uint64_t elem = q->desc_addr + (uint64_t)off * 16u;
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u32(
                &dev->mem, elem + 8u, false, items[i].len);
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_guest_mem_write_u16(&dev->mem, elem + 12u, false, (uint16_t)items[i].id);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_packed_advance(q->size, &off, &wrap, items[i].ndescs);
    }
    hs_common_virtio_write_barrier();
    uint32_t final_off = off;
    uint32_t final_wrap = wrap;
    bool wrap_toggled = (final_wrap != start_wrap);
    uint32_t cur_off = final_off;
    uint32_t cur_wrap = final_wrap;
    for(uint32_t rev = count; rev > 0; rev--)
    {
        uint32_t i = rev - 1;
        hs_common_virtio_packed_retreat(q->size, &cur_off, &cur_wrap, items[i].ndescs);
        uint16_t flags = cur_wrap != 0 ?
                (uint16_t)(HS_COMMON_VIRTIO_DESC_F_AVAIL | HS_COMMON_VIRTIO_DESC_F_USED) : 0u;
        if(items[i].has_write)
        {
            flags |= (uint16_t)HS_COMMON_VIRTIO_DESC_F_WRITE;
        }
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(&dev->mem,
                q->desc_addr + (uint64_t)cur_off * 16u + 14u, false, flags);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
    }
    q->next_used_off = final_off;
    q->used_wrap = final_wrap;
    q->inuse -= sum_ndescs;
    if(inorder)
    {
        q->seq_complete += count;
    }
    hs_common_virtio_write_barrier();
    if(!q->flags.notify_pending)
    {
        q->notify_old = q->signalled_used;
        q->flags.notify_pending = 1;
    }
    q->notify_new = final_off;
    if(wrap_toggled)
    {
        q->flags.notify_wrap_toggled = 1;
    }
    if(!defer_notify)
    {
        bool res = hs_common_virtio_packed_notify_used_locked(q);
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

bool hs_common_virtio_packed_notify_used_locked(hs_common_virtio_queue_t *q)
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
    uint16_t flags16 = 0;
    uint16_t off_wrap = 0;
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read_u16(
            &dev->mem, q->driver_addr + 2u, false, &flags16);
    if(err == HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_read_barrier();
        err = hs_common_virtio_guest_mem_read_u16(
                &dev->mem, q->driver_addr, false, &off_wrap);
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        q->flags.notify_pending = 0;
        q->flags.notify_wrap_toggled = 0;
        q->notify_old = 0;
        q->notify_new = 0;
        hs_common_virtio_device_queue_error_locked(dev, q);
        hs_common_virtio_device_interrupt_raise_locked(dev, 0x1u);
        return true;
    }
    uint16_t ev = flags16 & 0x3u;
    bool valid = q->flags.signalled_used_valid != 0 &&
                 q->flags.notify_wrap_toggled == 0;
    uint16_t old = q->signalled_used;
    uint16_t new_off = (uint16_t)q->notify_new;
    q->signalled_used = new_off;
    q->flags.signalled_used_valid = 1;
    bool notify = false;
    if(ev == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DISABLE)
    {
        notify = false;
    }
    else if(ev == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE)
    {
        notify = true;
    }
    else if(ev == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC)
    {
        if(!hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
        {
            notify = true;
        }
        else if(!valid)
        {
            notify = true;
        }
        else
        {
            int32_t off = (int32_t)(off_wrap & 0x7fffu);
            if((uint16_t)(off_wrap >> 15) != (uint16_t)(q->used_wrap != 0 ? 1u : 0u))
            {
                off -= (int32_t)q->size;
            }
            notify = hs_common_virtio_need_event((uint16_t)off, new_off, old);
        }
    }
    else
    {
        notify = true;
    }
    q->flags.notify_pending = 0;
    q->flags.notify_wrap_toggled = 0;
    q->notify_old = 0;
    q->notify_new = 0;
    if(notify)
    {
        hs_common_virtio_device_interrupt_raise_locked(dev, 0x1u);
    }
    return notify;
}

hs_common_virtio_error_t hs_common_virtio_packed_set_avail_notify_suppress_locked(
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
    if(!enable_notify)
    {
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(
                &q->dev->mem, q->device_addr + 2u, false,
                HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DISABLE);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
    }
    else if(hs_common_virtio_device_feature_negotiated_locked(q->dev,
            HS_COMMON_VIRTIO_F_RING_EVENT_IDX))
    {
        uint16_t off_wrap = (uint16_t)(q->next_avail_off & 0x7fffu);
        if(q->avail_wrap != 0)
        {
            off_wrap |= 0x8000u;
        }
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(
                &q->dev->mem, q->device_addr, false, off_wrap);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
        hs_common_virtio_write_barrier();
        err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem, q->device_addr + 2u, false,
                HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
    }
    else
    {
        hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(
                &q->dev->mem, q->device_addr + 2u, false,
                HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
        }
    }
    hs_common_virtio_write_barrier();
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_packed_enable_init_locked(
        hs_common_virtio_queue_t *q)
{
    if(q == NULL || q->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint16_t off_wrap = (uint16_t)(q->next_avail_off & 0x7fffu);
    if(q->avail_wrap != 0)
    {
        off_wrap |= 0x8000u;
    }
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_write_u16(
            &q->dev->mem, q->device_addr, false, off_wrap);
    if(err == HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_write_barrier();
        err = hs_common_virtio_guest_mem_write_u16(&q->dev->mem, q->device_addr + 2u, false,
                HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return hs_common_virtio_packed_fatal(q, HS_COMMON_VIRTIO_ERR_IO);
    }
    hs_common_virtio_write_barrier();
    return HS_COMMON_VIRTIO_OK;
}
