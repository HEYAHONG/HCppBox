/***************************************************************
 * Name:      virtio_sound_pcm.c
 * Purpose:   实现virtio-sound PCM队列与事件队列
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_sound_internal.h"
#include <string.h>

#define VIRTIO_SOUND_LOOP_LIMIT 16u
#define VIRTIO_SOUND_ENOSPC 28
#define VIRTIO_SOUND_EINVAL 22

static uint32_t hs_common_sp_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static void hs_common_sp_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static void hs_common_sp_wr16(uint8_t *buf, uint16_t v)
{
    hs_common_virtio_encode_u16(buf, v, false);
}

static void hs_common_sp_slot_clear(hs_common_virtio_sound_io_slot_t *slot)
{
    if(slot == NULL)
    {
        return;
    }
    hs_common_virtio_sound_t *dev = slot->dev;
    memset(slot, 0, sizeof(*slot));
    slot->dev = dev;
}

hs_common_virtio_error_t virtio_sound_pcm_drain_stream_io_locked(
        hs_common_virtio_sound_t *dev, uint32_t stream_id);

static hs_common_virtio_error_t hs_common_sp_complete_chain_status_locked(
        hs_common_virtio_sound_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint64_t offset,
        bool have_status, uint32_t status, uint32_t latency, uint32_t used_len)
{
    if(have_status)
    {
        uint8_t stbuf[8];
        hs_common_sp_wr32(stbuf + 0, status);
        hs_common_sp_wr32(stbuf + 4, latency);
        if(hs_common_virtio_chain_write(chain, &dev->base.mem, offset, stbuf,
                sizeof(stbuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = used_len;
    c.has_write = used_len > 0 ? 1u : 0u;
    bool notified = false;
    return hs_common_virtio_queue_complete_locked(q, &c, &notified);
}

static hs_common_virtio_error_t hs_common_sp_complete_slot_locked(
        hs_common_virtio_sound_t *dev, hs_common_virtio_sound_io_slot_t *slot,
        uint64_t offset, uint32_t status, uint32_t latency, uint32_t used_len)
{
    uint32_t qidx = slot->direction ? 3u : 2u;
    hs_common_virtio_error_t err = hs_common_sp_complete_chain_status_locked(dev, qidx,
            &slot->chain, offset, true, status, latency, used_len);
    slot->token = 0;
    hs_common_sp_slot_clear(slot);
    return err;
}

static bool hs_common_sp_find_free_slot(hs_common_virtio_sound_io_slot_t *slots,
        uint32_t *index_out)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
    {
        if(!slots[i].active)
        {
            *index_out = i;
            return true;
        }
    }
    return false;
}

static bool hs_common_sp_find_next_slot(hs_common_virtio_sound_io_slot_t *slots,
        bool stream_filter, uint32_t stream_id, uint32_t *index_out)
{
    bool found = false;
    uint32_t best = 0;
    uint32_t best_seq = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
    {
        hs_common_virtio_sound_io_slot_t *s = &slots[i];
        if(!s->active)
        {
            continue;
        }
        if(stream_filter && s->stream_id != stream_id)
        {
            continue;
        }
        if(!found || s->seq < best_seq)
        {
            found = true;
            best = i;
            best_seq = s->seq;
        }
    }
    if(found)
    {
        *index_out = best;
    }
    return found;
}

hs_common_virtio_error_t virtio_sound_pcm_process_tx_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_SOUND_LOOP_LIMIT; limit++)
    {
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(chain.writable_len < 8u)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 2u, &chain, 0, false, 0, 0, 0);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(chain.readable_len < 4u)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 2u, &chain, 0, true,
                    VIRTIO_SND_S_BAD_MSG, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t xbuf[4];
        if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, xbuf, sizeof(xbuf),
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            hs_common_sp_complete_chain_status_locked(dev, 2u, &chain, 0, false, 0, 0, 0);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t stream_id = hs_common_sp_rd32(xbuf, 0);
        bool ok = stream_id < dev->stream_count &&
                dev->streams[stream_id].cfg.direction == VIRTIO_SND_D_OUTPUT &&
                (dev->streams[stream_id].state == VIRTIO_SOUND_STATE_PREPARED ||
                 dev->streams[stream_id].state == VIRTIO_SOUND_STATE_STARTED) &&
                !dev->streams[stream_id].releasing;
        uint64_t frame64 = chain.readable_len - 4u;
        if(!ok || frame64 > 0xffffffffu)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 2u, &chain, 0, true,
                    VIRTIO_SND_S_BAD_MSG, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint32_t idx = 0;
        if(!hs_common_sp_find_free_slot(dev->tx_slots, &idx))
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 2u, &chain, 0, true,
                    VIRTIO_SND_S_IO_ERR, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        hs_common_virtio_sound_io_slot_t *slot = &dev->tx_slots[idx];
        hs_common_sp_slot_clear(slot);
        slot->dev = dev;
        slot->active = 1;
        slot->direction = 0;
        slot->chain = chain;
        slot->stream_id = stream_id;
        slot->frame_len = (uint32_t)frame64;
        slot->consumed = 0;
        slot->seq = dev->tx_seq++;
        slot->token = virtio_sound_next_token_locked(dev);
    }
    for(uint32_t sid = 0; sid < dev->stream_count; sid++)
    {
        hs_common_virtio_sound_stream_state_t *stream = &dev->streams[sid];
        if(stream->releasing || stream->state != VIRTIO_SOUND_STATE_STARTED)
        {
            continue;
        }
        for(;;)
        {
            uint32_t idx = 0;
            if(!hs_common_sp_find_next_slot(dev->tx_slots, true, sid, &idx))
            {
                break;
            }
            hs_common_virtio_sound_io_slot_t *slot = &dev->tx_slots[idx];
            if(slot->frame_len == 0 || slot->consumed >= slot->frame_len)
            {
                hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot, 0,
                        VIRTIO_SND_S_OK, stream->latency_bytes, 8u);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
            bool slot_done = false;
            while(slot->consumed < slot->frame_len)
            {
                uint32_t chunk = slot->frame_len - slot->consumed;
                if(chunk > HS_COMMON_VIRTIO_SND_CHUNK_SIZE)
                {
                    chunk = HS_COMMON_VIRTIO_SND_CHUNK_SIZE;
                }
                if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem,
                        4u + (uint64_t)slot->consumed, dev->chunk, chunk,
                        NULL) != HS_COMMON_VIRTIO_OK)
                {
                    slot->token = 0;
                    hs_common_sp_slot_clear(slot);
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                uint32_t written = 0;
                uint32_t latency = stream->latency_bytes;
                int st = dev->backend->pcm_write != NULL ?
                        dev->backend->pcm_write(dev, slot->token, slot,
                                slot->stream_id, dev->chunk, chunk, &written, &latency) :
                        -1;
                if(st != 0)
                {
                    hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot, 0,
                            VIRTIO_SND_S_IO_ERR, 0, 8u);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        return err;
                    }
                    slot_done = true;
                    break;
                }
                stream->latency_bytes = latency;
                if(written > chunk)
                {
                    written = chunk;
                }
                if(written == 0)
                {
                    break;
                }
                slot->consumed += written;
                if(slot->consumed >= slot->frame_len)
                {
                    hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot, 0,
                            VIRTIO_SND_S_OK, stream->latency_bytes, 8u);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        return err;
                    }
                    slot_done = true;
                    break;
                }
            }
            if(!slot_done)
            {
                break;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_pcm_process_rx_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 3u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_SOUND_LOOP_LIMIT; limit++)
    {
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(chain.writable_len < 8u)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 3u, &chain, 0, false, 0, 0, 0);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(chain.readable_len < 4u)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 3u, &chain, 0, true,
                    VIRTIO_SND_S_BAD_MSG, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t xbuf[4];
        if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, xbuf, sizeof(xbuf),
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            hs_common_sp_complete_chain_status_locked(dev, 3u, &chain, 0, false, 0, 0, 0);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t stream_id = hs_common_sp_rd32(xbuf, 0);
        bool ok = stream_id < dev->stream_count &&
                dev->streams[stream_id].cfg.direction == VIRTIO_SND_D_INPUT &&
                (dev->streams[stream_id].state == VIRTIO_SOUND_STATE_PREPARED ||
                 dev->streams[stream_id].state == VIRTIO_SOUND_STATE_STARTED) &&
                !dev->streams[stream_id].releasing;
        uint64_t cap64 = chain.writable_len - 8u;
        if(!ok || cap64 > 0xffffffffu)
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 3u, &chain, 0, true,
                    VIRTIO_SND_S_BAD_MSG, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint32_t idx = 0;
        if(!hs_common_sp_find_free_slot(dev->rx_slots, &idx))
        {
            err = hs_common_sp_complete_chain_status_locked(dev, 3u, &chain, 0, true,
                    VIRTIO_SND_S_IO_ERR, 0, 8u);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        hs_common_virtio_sound_io_slot_t *slot = &dev->rx_slots[idx];
        hs_common_sp_slot_clear(slot);
        slot->dev = dev;
        slot->active = 1;
        slot->direction = 1;
        slot->chain = chain;
        slot->stream_id = stream_id;
        slot->capacity = (uint32_t)cap64;
        slot->recorded = 0;
        slot->seq = dev->rx_seq++;
        slot->token = virtio_sound_next_token_locked(dev);
    }
    for(uint32_t sid = 0; sid < dev->stream_count; sid++)
    {
        hs_common_virtio_sound_stream_state_t *stream = &dev->streams[sid];
        if(stream->releasing || stream->state != VIRTIO_SOUND_STATE_STARTED)
        {
            continue;
        }
        for(;;)
        {
            uint32_t idx = 0;
            if(!hs_common_sp_find_next_slot(dev->rx_slots, true, sid, &idx))
            {
                break;
            }
            hs_common_virtio_sound_io_slot_t *slot = &dev->rx_slots[idx];
            if(slot->recorded >= slot->capacity)
            {
                hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot,
                        slot->recorded, VIRTIO_SND_S_OK, stream->latency_bytes,
                        slot->recorded + 8u);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
            bool slot_done = false;
            while(slot->recorded < slot->capacity)
            {
                uint32_t ask = slot->capacity - slot->recorded;
                if(ask > HS_COMMON_VIRTIO_SND_CHUNK_SIZE)
                {
                    ask = HS_COMMON_VIRTIO_SND_CHUNK_SIZE;
                }
                uint32_t got = 0;
                uint32_t latency = stream->latency_bytes;
                int st = dev->backend->pcm_read != NULL ?
                        dev->backend->pcm_read(dev, slot->token, slot,
                                slot->stream_id, dev->chunk, ask, &got, &latency) :
                        -1;
                if(st != 0)
                {
                    hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot, 0,
                            VIRTIO_SND_S_IO_ERR, 0, 8u);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        return err;
                    }
                    slot_done = true;
                    break;
                }
                stream->latency_bytes = latency;
                if(got > ask)
                {
                    got = ask;
                }
                if(got == 0)
                {
                    break;
                }
                if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem,
                        (uint64_t)slot->recorded, dev->chunk, got,
                        NULL) != HS_COMMON_VIRTIO_OK)
                {
                    slot->token = 0;
                    hs_common_sp_slot_clear(slot);
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                slot->recorded += got;
                if(slot->recorded >= slot->capacity)
                {
                    hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot,
                            slot->recorded, VIRTIO_SND_S_OK, stream->latency_bytes,
                            slot->recorded + 8u);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        return err;
                    }
                    slot_done = true;
                    break;
                }
            }
            if(!slot_done)
            {
                break;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_pcm_clear_slots_locked(hs_common_virtio_sound_t *dev, bool tx, bool rx)
{
    if(dev == NULL)
    {
        return;
    }
    if(tx)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
        {
            hs_common_virtio_sound_io_slot_t *slot = &dev->tx_slots[i];
            if(slot->active && slot->token != 0 && dev->backend != NULL &&
               dev->backend->cancel != NULL)
            {
                dev->backend->cancel(dev, slot->token, slot);
            }
            slot->token = 0;
            hs_common_sp_slot_clear(slot);
            slot->dev = dev;
        }
        dev->tx_seq = 0;
    }
    if(rx)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
        {
            hs_common_virtio_sound_io_slot_t *slot = &dev->rx_slots[i];
            if(slot->active && slot->token != 0 && dev->backend != NULL &&
               dev->backend->cancel != NULL)
            {
                dev->backend->cancel(dev, slot->token, slot);
            }
            slot->token = 0;
            hs_common_sp_slot_clear(slot);
            slot->dev = dev;
        }
        dev->rx_seq = 0;
    }
}

hs_common_virtio_error_t virtio_sound_pcm_reset_stream_locked(
        hs_common_virtio_sound_t *dev, uint32_t stream_id)
{
    if(dev == NULL || stream_id >= dev->stream_count)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_sound_stream_state_t *s = &dev->streams[stream_id];
    s->state = VIRTIO_SOUND_STATE_UNINIT;
    memset(&s->params, 0, sizeof(s->params));
    s->latency_bytes = 0;
    s->releasing = 0;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_pcm_drain_stream_io_locked(
        hs_common_virtio_sound_t *dev, uint32_t stream_id)
{
    for(;;)
    {
        uint32_t idx = 0;
        if(!hs_common_sp_find_next_slot(dev->tx_slots, true, stream_id, &idx))
        {
            break;
        }
        hs_common_virtio_sound_io_slot_t *slot = &dev->tx_slots[idx];
        uint32_t latency = slot->stream_id < dev->stream_count ?
                dev->streams[slot->stream_id].latency_bytes : 0;
        hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot, 0,
                VIRTIO_SND_S_OK, latency, 8u);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    for(;;)
    {
        uint32_t idx = 0;
        if(!hs_common_sp_find_next_slot(dev->rx_slots, true, stream_id, &idx))
        {
            break;
        }
        hs_common_virtio_sound_io_slot_t *slot = &dev->rx_slots[idx];
        uint32_t latency = slot->stream_id < dev->stream_count ?
                dev->streams[slot->stream_id].latency_bytes : 0;
        hs_common_virtio_error_t err = hs_common_sp_complete_slot_locked(dev, slot,
                slot->recorded, VIRTIO_SND_S_OK, latency, slot->recorded + 8u);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_pcm_reset_all_streams_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < dev->stream_count; i++)
    {
        dev->streams[i].state = VIRTIO_SOUND_STATE_UNINIT;
        memset(&dev->streams[i].params, 0, sizeof(dev->streams[i].params));
        dev->streams[i].latency_bytes = 0;
        dev->streams[i].releasing = 0;
    }
}

bool virtio_sound_io_token_valid_locked(const hs_common_virtio_sound_t *dev,
        uint64_t token, void *ctx)
{
    if(dev == NULL || token == 0)
    {
        return false;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
    {
        const hs_common_virtio_sound_io_slot_t *s = &dev->tx_slots[i];
        if(s->active && s->dev == dev && s->token == token && ctx == (void *)s)
        {
            return true;
        }
        s = &dev->rx_slots[i];
        if(s->active && s->dev == dev && s->token == token && ctx == (void *)s)
        {
            return true;
        }
    }
    return false;
}

hs_common_virtio_error_t hs_common_virtio_sound_guest_read_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len)
{
    if(dev == NULL || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!virtio_sound_io_token_valid_locked(dev, token, ctx))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_read(&dev->base.mem, addr, buf, len);
}

hs_common_virtio_error_t hs_common_virtio_sound_guest_write_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    if(dev == NULL || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!virtio_sound_io_token_valid_locked(dev, token, ctx))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return hs_common_virtio_guest_mem_write(&dev->base.mem, addr, buf, len);
}

static bool hs_common_sp_chain_only_write(const hs_common_virtio_chain_t *chain)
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

bool virtio_sound_eventq_valid_buffer_locked(hs_common_virtio_sound_t *dev)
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
        valid = hs_common_sp_chain_only_write(&chain) && chain.writable_len >= 8u;
    }
    hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
    return valid;
}

static void hs_common_sp_serialize_event(const hs_common_virtio_sound_event_rec_t *ev,
        uint8_t out[8])
{
    memset(out, 0, 8);
    hs_common_sp_wr32(out + 0, ev->type);
    if(ev->type == VIRTIO_SND_EVT_CTL_NOTIFY)
    {
        uint16_t id = (uint16_t)(ev->arg0 & 0xffffu);
        uint16_t mask = (uint16_t)(ev->arg1 & 0xffffu);
        hs_common_sp_wr16(out + 4, id);
        hs_common_sp_wr16(out + 6, mask);
    }
    else
    {
        hs_common_sp_wr32(out + 4, ev->arg0);
    }
}

void virtio_sound_apply_pending_jacks_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL || dev->pending_jack_valid_mask == 0)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    for(uint32_t i = 0; i < dev->jack_count && i < HS_COMMON_VIRTIO_SND_MAX_JACKS; i++)
    {
        if((dev->pending_jack_valid_mask & (1u << i)) != 0)
        {
            dev->jacks[i].connected = (dev->pending_jack_connected_mask & (1u << i)) ?
                    1u : 0u;
        }
    }
    dev->pending_jack_valid_mask = 0;
    dev->pending_jack_connected_mask = 0;
}

int virtio_sound_event_push_internal_locked(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev)
{
    if(dev == NULL || ev == NULL)
    {
        return -VIRTIO_SOUND_EINVAL;
    }
    bool valid = false;
    uint32_t connected_state = 0;
    switch(ev->type)
    {
    case VIRTIO_SND_EVT_JACK_CONNECTED:
    case VIRTIO_SND_EVT_JACK_DISCONNECTED:
        valid = ev->arg0 < dev->jack_count;
        connected_state = ev->type == VIRTIO_SND_EVT_JACK_CONNECTED ? 1u : 0u;
        break;
    case VIRTIO_SND_EVT_PCM_PERIOD_ELAPSED:
        valid = false;
        break;
    case VIRTIO_SND_EVT_PCM_XRUN:
    {
        if(ev->arg0 >= dev->stream_count)
        {
            valid = false;
        }
        else
        {
            hs_common_virtio_sound_stream_state_t *st = &dev->streams[ev->arg0];
            valid = (st->cfg.features & (1u << VIRTIO_SND_PCM_F_EVT_XRUNS)) != 0 &&
                    (st->params.features & (1u << VIRTIO_SND_PCM_F_EVT_XRUNS)) != 0 &&
                    st->state == VIRTIO_SOUND_STATE_STARTED;
        }
        break;
    }
    case VIRTIO_SND_EVT_CTL_NOTIFY:
        valid = virtio_sound_neg_locked(dev, VIRTIO_SND_F_CTLS) &&
                ev->arg0 < dev->control_count &&
                ev->arg1 != 0 && (ev->arg1 & ~0x7u) == 0;
        break;
    default:
        valid = false;
        break;
    }
    if(!valid)
    {
        return -VIRTIO_SOUND_EINVAL;
    }
    if(dev->events_count >= HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS)
    {
        return -VIRTIO_SOUND_ENOSPC;
    }
    uint32_t idx = (dev->events_head + dev->events_count) %
            HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS;
    dev->events[idx] = *ev;
    dev->events_count++;
    if(ev->type == VIRTIO_SND_EVT_JACK_CONNECTED ||
       ev->type == VIRTIO_SND_EVT_JACK_DISCONNECTED)
    {
        uint32_t id = ev->arg0;
        if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->jacks[id].connected = connected_state;
            dev->pending_jack_valid_mask &= ~(1u << id);
            dev->pending_jack_connected_mask &= ~(1u << id);
        }
        else
        {
            dev->pending_jack_valid_mask |= (1u << id);
            if(connected_state != 0)
            {
                dev->pending_jack_connected_mask |= (1u << id);
            }
            else
            {
                dev->pending_jack_connected_mask &= ~(1u << id);
            }
        }
    }
    return 0;
}

int hs_common_virtio_sound_event_push_locked(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev)
{
    return virtio_sound_event_push_internal_locked(dev, ev);
}

int hs_common_virtio_sound_event_push(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev)
{
    if(dev == NULL)
    {
        return -VIRTIO_SOUND_EINVAL;
    }
    hs_common_virtio_device_lock(&dev->base);
    int r = hs_common_virtio_sound_event_push_locked(dev, ev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return r;
}

int hs_common_virtio_sound_jack_set_connected_locked(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected)
{
    if(dev == NULL || jack_id >= dev->jack_count)
    {
        return -VIRTIO_SOUND_EINVAL;
    }
    hs_common_virtio_sound_event_rec_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = connected ? VIRTIO_SND_EVT_JACK_CONNECTED :
            VIRTIO_SND_EVT_JACK_DISCONNECTED;
    ev.arg0 = jack_id;
    return virtio_sound_event_push_internal_locked(dev, &ev);
}

int hs_common_virtio_sound_jack_set_connected(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected)
{
    if(dev == NULL)
    {
        return -VIRTIO_SOUND_EINVAL;
    }
    hs_common_virtio_device_lock(&dev->base);
    int r = hs_common_virtio_sound_jack_set_connected_locked(dev, jack_id, connected);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return r;
}

hs_common_virtio_error_t virtio_sound_event_try_send_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    virtio_sound_apply_pending_jacks_locked(dev);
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
    for(uint32_t limit = 0; limit < VIRTIO_SOUND_LOOP_LIMIT; limit++)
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
        if(!hs_common_sp_chain_only_write(&chain) || chain.writable_len < 8u)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            break;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint8_t evbuf[8];
        hs_common_sp_serialize_event(&dev->events[dev->events_head], evbuf);
        if(hs_common_virtio_chain_write(&chain, &dev->base.mem, 0, evbuf,
                sizeof(evbuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.len = 8u;
        c.has_write = 1;
        bool notified = false;
        err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->events_head = (dev->events_head + 1u) %
                HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS;
        dev->events_count--;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_events_clear_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->events, 0, sizeof(dev->events));
    dev->events_head = 0;
    dev->events_count = 0;
    dev->pending_jack_valid_mask = 0;
    dev->pending_jack_connected_mask = 0;
}

static void hs_common_sp_event_cb(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev)
{
    if(dev == NULL || ev == NULL)
    {
        return;
    }
    (void)virtio_sound_event_push_internal_locked(dev, ev);
}

void virtio_sound_events_poll_locked(hs_common_virtio_sound_t *dev)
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
    if(!virtio_sound_eventq_valid_buffer_locked(dev))
    {
        return;
    }
    if(dev->events_count >= HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS)
    {
        return;
    }
    uint32_t free_slots = HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS - dev->events_count;
    uint32_t max = free_slots > 8u ? 8u : free_slots;
    (void)dev->backend->poll_events(dev, hs_common_sp_event_cb, dev, max);
}
