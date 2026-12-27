/***************************************************************
 * Name:      virtio_backend.c
 * Purpose:   实现virtio设备后端公共辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_backend.h"
#include "virtio_device.h"
#include <string.h>

static hs_common_virtio_error_t hs_common_virtio_backend_chain_transfer(
        const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, bool is_write,
        uint64_t offset, void *buf, const void *cbuf, size_t len, size_t *actual_len)
{
    if(actual_len != NULL)
    {
        *actual_len = 0;
    }
    if(chain == NULL || mem == NULL || (len > 0 && buf == NULL && cbuf == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t total = is_write ? chain->writable_len : chain->readable_len;
    if(offset > total || (uint64_t)len > total - offset)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(len == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint64_t pos = offset;
    size_t remaining = len;
    size_t actual = 0;
    for(uint32_t i = 0; i < chain->seg_count && remaining > 0; i++)
    {
        const hs_common_virtio_seg_t *seg = &chain->segs[i];
        if((seg->write != 0) != is_write)
        {
            continue;
        }
        if(pos >= seg->len)
        {
            pos -= seg->len;
            continue;
        }
        uint32_t seg_off = (uint32_t)pos;
        uint32_t avail = seg->len - seg_off;
        size_t take = remaining < (size_t)avail ? remaining : (size_t)avail;
        hs_common_virtio_error_t err;
        if(is_write)
        {
            err = hs_common_virtio_guest_mem_write(mem, seg->addr + seg_off,
                    (const uint8_t *)cbuf + actual, take);
        }
        else
        {
            err = hs_common_virtio_guest_mem_read(mem, seg->addr + seg_off,
                    (uint8_t *)buf + actual, take);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            if(actual_len != NULL)
            {
                *actual_len = actual;
            }
            return err;
        }
        actual += take;
        remaining -= take;
        pos = 0;
    }
    if(actual_len != NULL)
    {
        *actual_len = actual;
    }
    if(remaining != 0)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_chain_read(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, void *buf, size_t len,
        size_t *actual_len)
{
    return hs_common_virtio_backend_chain_transfer(chain, mem, false, offset, buf, NULL, len, actual_len);
}

hs_common_virtio_error_t hs_common_virtio_chain_write(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, const void *buf, size_t len,
        size_t *actual_len)
{
    return hs_common_virtio_backend_chain_transfer(chain, mem, true, offset, NULL, buf, len, actual_len);
}

size_t hs_common_virtio_backend_get_size(void)
{
    return sizeof(hs_common_virtio_backend_t);
}

hs_common_virtio_error_t hs_common_virtio_backend_init(hs_common_virtio_backend_t *b,
        hs_common_virtio_device_t *dev, hs_common_virtio_backend_slot_t *slots,
        uint32_t slot_count)
{
    if(b == NULL || dev == NULL || slots == NULL || slot_count == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(b, 0, sizeof(*b));
    b->dev = dev;
    b->slots = slots;
    b->slot_count = slot_count;
    b->next_token = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        b->head[i] = -1;
        b->tail[i] = -1;
    }
    memset(slots, 0, sizeof(*slots) * slot_count);
    for(uint32_t i = 0; i < slot_count; i++)
    {
        slots[i].next = -1;
    }
    b->flags.initialized = 1;
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_backend_deinit(hs_common_virtio_backend_t *b)
{
    if(b == NULL)
    {
        return;
    }
    hs_common_virtio_backend_slot_t *slots = b->slots;
    uint32_t count = b->slot_count;
    if(slots != NULL && count > 0)
    {
        memset(slots, 0, sizeof(*slots) * count);
        for(uint32_t i = 0; i < count; i++)
        {
            slots[i].next = -1;
        }
    }
    memset(b, 0, sizeof(*b));
}

hs_common_virtio_error_t hs_common_virtio_backend_enqueue_locked(hs_common_virtio_backend_t *b,
        hs_common_virtio_queue_t *queue, const hs_common_virtio_chain_t *chain, void *ctx,
        uint32_t *slot_index_out, uint64_t *token_out)
{
    if(b == NULL || !b->flags.initialized || queue == NULL || chain == NULL ||
       b->slots == NULL || b->slot_count == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue->index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    int32_t found = -1;
    for(uint32_t i = 0; i < b->slot_count; i++)
    {
        if(!b->slots[i].in_use)
        {
            found = (int32_t)i;
            break;
        }
    }
    if(found < 0)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    uint64_t token = 0;
    do
    {
        token = ++b->next_token;
        if(token == 0)
        {
            token = ++b->next_token;
        }
        bool duplicate = false;
        for(uint32_t j = 0; j < b->slot_count; j++)
        {
            if(b->slots[j].in_use && b->slots[j].token == token)
            {
                duplicate = true;
                break;
            }
        }
        if(!duplicate)
        {
            break;
        }
    } while(true);
    hs_common_virtio_backend_slot_t *slot = &b->slots[found];
    slot->queue = queue;
    slot->completion.id = chain->id;
    slot->completion.len = 0;
    slot->completion.ndescs = chain->ndescs;
    slot->completion.seq = chain->seq;
    slot->completion.has_write = 0;
    slot->ctx = ctx;
    slot->token = token;
    slot->next = -1;
    slot->used_len = 0;
    slot->in_use = 1;
    slot->done = 0;
    slot->success = 0;
    slot->has_write = 0;
    uint32_t qidx = queue->index;
    if(b->tail[qidx] < 0)
    {
        b->head[qidx] = found;
        b->tail[qidx] = found;
    }
    else
    {
        b->slots[b->tail[qidx]].next = found;
        b->tail[qidx] = found;
    }
    if(slot_index_out != NULL)
    {
        *slot_index_out = (uint32_t)found;
    }
    if(token_out != NULL)
    {
        *token_out = token;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_backend_mark_done_locked(hs_common_virtio_backend_t *b,
        uint32_t slot_index, uint64_t token, uint32_t used_len, bool has_write, bool success)
{
    if(b == NULL || !b->flags.initialized || b->slots == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(slot_index >= b->slot_count)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_backend_slot_t *slot = &b->slots[slot_index];
    if(!slot->in_use)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(slot->token != token || token == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(slot->done)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    slot->done = 1;
    slot->used_len = used_len;
    slot->has_write = has_write ? 1u : 0u;
    slot->success = success ? 1u : 0u;
    slot->completion.len = used_len;
    slot->completion.has_write = has_write ? 1u : 0u;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_backend_loop_locked(hs_common_virtio_backend_t *b)
{
    if(b == NULL || !b->flags.initialized || b->slots == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    for(uint32_t qidx = 0; qidx < HS_COMMON_VIRTIO_QUEUE_MAX; qidx++)
    {
        while(b->head[qidx] >= 0)
        {
            int32_t idx = b->head[qidx];
            if(idx < 0 || (uint32_t)idx >= b->slot_count)
            {
                b->head[qidx] = -1;
                b->tail[qidx] = -1;
                if(first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = HS_COMMON_VIRTIO_ERR_STATE;
                }
                break;
            }
            hs_common_virtio_backend_slot_t *slot = &b->slots[idx];
            if(!slot->in_use)
            {
                b->head[qidx] = slot->next;
                if(b->head[qidx] < 0)
                {
                    b->tail[qidx] = -1;
                }
                continue;
            }
            if(!slot->done)
            {
                break;
            }
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = slot->completion.id;
            c.ndescs = slot->completion.ndescs;
            c.seq = slot->completion.seq;
            c.len = slot->used_len;
            c.has_write = slot->has_write ? 1u : 0u;
            bool notified = false;
            hs_common_virtio_queue_t *q = slot->queue;
            hs_common_virtio_error_t err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                if(first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
                if(b->dev != NULL)
                {
                    hs_common_virtio_device_queue_error_locked(b->dev, q);
                }
                break;
            }
            b->head[qidx] = slot->next;
            if(b->head[qidx] < 0)
            {
                b->tail[qidx] = -1;
            }
            slot->in_use = 0;
            slot->done = 0;
            slot->queue = NULL;
            slot->ctx = NULL;
            slot->token = 0;
            slot->next = -1;
            slot->used_len = 0;
            slot->has_write = 0;
            slot->success = 0;
        }
    }
    return first_err;
}

hs_common_virtio_error_t hs_common_virtio_backend_cancel_queue_locked(
        hs_common_virtio_backend_t *b, uint32_t queue_index)
{
    if(b == NULL || !b->flags.initialized || b->slots == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index >= HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    int32_t idx = b->head[queue_index];
    while(idx >= 0)
    {
        if((uint32_t)idx >= b->slot_count)
        {
            break;
        }
        hs_common_virtio_backend_slot_t *slot = &b->slots[idx];
        int32_t next = slot->next;
        slot->in_use = 0;
        slot->done = 0;
        slot->queue = NULL;
        slot->ctx = NULL;
        slot->token = 0;
        slot->next = -1;
        slot->used_len = 0;
        slot->has_write = 0;
        slot->success = 0;
        idx = next;
    }
    b->head[queue_index] = -1;
    b->tail[queue_index] = -1;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_backend_cancel_all_locked(hs_common_virtio_backend_t *b)
{
    if(b == NULL || !b->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        hs_common_virtio_error_t err = hs_common_virtio_backend_cancel_queue_locked(b, i);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
