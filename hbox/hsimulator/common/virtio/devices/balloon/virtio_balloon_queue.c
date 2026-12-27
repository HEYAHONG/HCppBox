/***************************************************************
 * Name:      virtio_balloon_queue.c
 * Purpose:   实现virtio-balloon队列处理与页访问器
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_balloon_internal.h"
#include <string.h>

#define VIRTIO_BALLOON_SLOT_QUEUED 1u
#define VIRTIO_BALLOON_SLOT_WAIT 2u

static uint64_t hs_common_virtio_balloon_next_token(hs_common_virtio_balloon_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool hs_common_virtio_balloon_seg_find(const hs_common_virtio_chain_t *chain,
        uint16_t index, uint64_t *addr, uint32_t *len, uint64_t *stream_off)
{
    uint32_t ordinal = 0;
    uint64_t offset = 0;
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        const hs_common_virtio_seg_t *seg = &chain->segs[i];
        if(seg->write == 0)
        {
            continue;
        }
        if(ordinal == index)
        {
            if(addr != NULL) *addr = seg->addr;
            if(len != NULL) *len = seg->len;
            if(stream_off != NULL) *stream_off = offset;
            return true;
        }
        ordinal++;
        offset += seg->len;
    }
    return false;
}

static uint16_t hs_common_virtio_balloon_seg_count(const hs_common_virtio_chain_t *chain)
{
    uint16_t count = 0;
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        if(chain->segs[i].write != 0)
        {
            count++;
        }
    }
    return count;
}

static bool hs_common_virtio_balloon_ctx_aligned(
        const hs_common_virtio_balloon_page_ctx_t *ctx)
{
    return ctx != NULL &&
           (((uintptr_t)ctx) % _Alignof(hs_common_virtio_balloon_page_ctx_t)) == 0;
}

static bool hs_common_virtio_balloon_pages_validate(
        hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
        uint32_t generation, bool is_report,
        hs_common_virtio_balloon_t **dev_out,
        hs_common_virtio_balloon_page_ctx_t **ctx_out)
{
    if(!hs_common_virtio_balloon_ctx_aligned(ctx) || token == 0)
    {
        return false;
    }
    if(ctx->owner == NULL ||
       (((uintptr_t)ctx->owner) % _Alignof(hs_common_virtio_balloon_t)) != 0)
    {
        return false;
    }
    hs_common_virtio_balloon_t *dev = ctx->owner;
    hs_common_virtio_balloon_page_ctx_t *expected = is_report ?
            &dev->report_ctx : &dev->hint_ctx;
    if(ctx != expected || !ctx->active || ctx->done ||
       ctx->token != token || token == 0 ||
       ctx->generation != generation)
    {
        return false;
    }
    if(is_report)
    {
        if(ctx->phase != VIRTIO_BALLOON_PAGE_PHASE_SYNC &&
           ctx->phase != VIRTIO_BALLOON_PAGE_PHASE_WAIT)
        {
            return false;
        }
    }
    else if(ctx->phase != VIRTIO_BALLOON_PAGE_PHASE_SYNC)
    {
        return false;
    }
    *dev_out = dev;
    *ctx_out = ctx;
    return true;
}

static bool hs_common_virtio_balloon_pages_get_callback(hs_common_virtio_balloon_page_ctx_t *ctxp, uint64_t token,
        uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len)
{
    hs_common_virtio_balloon_t *dev = NULL;
    hs_common_virtio_balloon_page_ctx_t *ctx = NULL;
    if(!hs_common_virtio_balloon_pages_validate(ctxp, token, generation, true, &dev, &ctx))
    {
        return false;
    }
    (void)dev;
    if(index >= ctx->count || gpa == NULL || len == NULL)
    {
        return false;
    }
    uint64_t addr = 0;
    uint32_t seg_len = 0;
    if(!hs_common_virtio_balloon_seg_find(&ctx->chain, index, &addr, &seg_len, NULL))
    {
        return false;
    }
    *gpa = addr;
    *len = seg_len;
    return true;
}

static bool hs_common_virtio_balloon_pages_write_callback(hs_common_virtio_balloon_page_ctx_t *ctxp, uint64_t token,
        uint32_t generation, uint16_t index, size_t off,
        const uint8_t *data, size_t len)
{
    hs_common_virtio_balloon_t *dev = NULL;
    hs_common_virtio_balloon_page_ctx_t *ctx = NULL;
    if(!hs_common_virtio_balloon_pages_validate(ctxp, token, generation, true, &dev, &ctx))
    {
        return false;
    }
    if(index >= ctx->count || (len > 0 && data == NULL))
    {
        return false;
    }
    uint64_t addr = 0;
    uint32_t seg_len = 0;
    uint64_t stream_off = 0;
    if(!hs_common_virtio_balloon_seg_find(&ctx->chain, index, &addr, &seg_len, &stream_off))
    {
        return false;
    }
    if((uint64_t)off > (uint64_t)seg_len ||
       (uint64_t)len > (uint64_t)seg_len - (uint64_t)off)
    {
        return false;
    }
    if(ctx->poison_negotiated)
    {
        for(size_t k = 0; k < len; k++)
        {
            uint64_t abs_addr = addr + (uint64_t)off + (uint64_t)k;
            uint8_t expected = (uint8_t)((ctx->poison_val >>
                    (8u * ((uint32_t)(abs_addr & 3u)))) & 0xffu);
            if(data[k] != expected)
            {
                return false;
            }
        }
    }
    if(len == 0)
    {
        return true;
    }
    return hs_common_virtio_chain_write(&ctx->chain, &dev->base.mem,
            stream_off + (uint64_t)off, data, len, NULL) == HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_balloon_hint_get_callback(hs_common_virtio_balloon_page_ctx_t *ctxp, uint64_t token,
        uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len)
{
    hs_common_virtio_balloon_t *dev = NULL;
    hs_common_virtio_balloon_page_ctx_t *ctx = NULL;
    if(!hs_common_virtio_balloon_pages_validate(ctxp, token, generation, false, &dev, &ctx))
    {
        return false;
    }
    (void)dev;
    if(index >= ctx->count || gpa == NULL || len == NULL)
    {
        return false;
    }
    uint64_t addr = 0;
    uint32_t seg_len = 0;
    if(!hs_common_virtio_balloon_seg_find(&ctx->chain, index, &addr, &seg_len, NULL))
    {
        return false;
    }
    *gpa = addr;
    *len = seg_len;
    return true;
}

static bool hs_common_virtio_balloon_hint_write_callback(hs_common_virtio_balloon_page_ctx_t *ctxp, uint64_t token,
        uint32_t generation, uint16_t index, size_t off,
        const uint8_t *data, size_t len)
{
    hs_common_virtio_balloon_t *dev = NULL;
    hs_common_virtio_balloon_page_ctx_t *ctx = NULL;
    if(!hs_common_virtio_balloon_pages_validate(ctxp, token, generation, false, &dev, &ctx))
    {
        return false;
    }
    if(index >= ctx->count || (len > 0 && data == NULL))
    {
        return false;
    }
    uint64_t addr = 0;
    uint32_t seg_len = 0;
    uint64_t stream_off = 0;
    if(!hs_common_virtio_balloon_seg_find(&ctx->chain, index, &addr, &seg_len, &stream_off))
    {
        return false;
    }
    (void)addr;
    if((uint64_t)off > (uint64_t)seg_len ||
       (uint64_t)len > (uint64_t)seg_len - (uint64_t)off)
    {
        return false;
    }
    if(len == 0)
    {
        return true;
    }
    return hs_common_virtio_chain_write(&ctx->chain, &dev->base.mem,
            stream_off + (uint64_t)off, data, len, NULL) == HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_complete_chain_q_locked(
        hs_common_virtio_balloon_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.len = used_len;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.has_write = has_write ? 1u : 0u;
    return hs_common_virtio_queue_complete_locked(q, &c, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_balloon_finish_fifo_head_locked(
        hs_common_virtio_balloon_t *dev, uint32_t qidx,
        hs_common_virtio_balloon_chain_slot_t *slots, uint32_t max,
        uint32_t *head, uint32_t *tail, uint32_t *count)
{
    (void)tail;
    if(*count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_balloon_chain_slot_t *slot = &slots[*head];
    hs_common_virtio_chain_t chain = slot->chain;
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_complete_chain_q_locked(dev, qidx, &chain, 0, false);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(slot, 0, sizeof(*slot));
    *head = (*head + 1u) % max;
    (*count)--;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_process_inflate_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    while(dev->inflate_count > 0)
    {
        hs_common_virtio_balloon_chain_slot_t *slot =
                &dev->inflate_fifo[dev->inflate_head];
        if(active)
        {
            bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
            uint64_t pfn_count = slot->chain.readable_len / 4u;
            for(uint64_t i = 0; i < pfn_count; i++)
            {
                uint8_t buf[4];
                hs_common_virtio_error_t err = hs_common_virtio_chain_read(&slot->chain,
                        &dev->base.mem, i * 4u, buf, sizeof(buf), NULL);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                uint32_t pfn = hs_common_virtio_decode_u32(buf, legacy);
                (void)dev->backend_copy.inflate_pfn(dev, pfn);
            }
        }
        hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 0,
                dev->inflate_fifo, HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX,
                &dev->inflate_head, &dev->inflate_tail, &dev->inflate_count);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_process_deflate_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    while(dev->deflate_count > 0)
    {
        hs_common_virtio_balloon_chain_slot_t *slot =
                &dev->deflate_fifo[dev->deflate_head];
        if(active)
        {
            bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
            uint64_t pfn_count = slot->chain.readable_len / 4u;
            for(uint64_t i = 0; i < pfn_count; i++)
            {
                uint8_t buf[4];
                hs_common_virtio_error_t err = hs_common_virtio_chain_read(&slot->chain,
                        &dev->base.mem, i * 4u, buf, sizeof(buf), NULL);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                uint32_t pfn = hs_common_virtio_decode_u32(buf, legacy);
                (void)dev->backend_copy.deflate_pfn(dev, pfn);
            }
        }
        hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 1,
                dev->deflate_fifo, HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX,
                &dev->deflate_head, &dev->deflate_tail, &dev->deflate_count);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_complete_stats_retained_locked(
        hs_common_virtio_balloon_t *dev)
{
    if(!dev->stats_retained_valid)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t chain = dev->stats_retained.chain;
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_complete_chain_q_locked(dev, 2, &chain, 0, false);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(&dev->stats_retained, 0, sizeof(dev->stats_retained));
    dev->stats_retained_valid = 0;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_process_stats_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    if(!active)
    {
        /* retained 链早于 stats FIFO，先归还以保持 IN_ORDER 完成顺序 */
        if(dev->stats_retained_valid)
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_balloon_complete_stats_retained_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            dev->stats_requested = 0;
        }
        while(dev->stats_count > 0)
        {
            hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 2,
                    dev->stats_fifo, HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX,
                    &dev->stats_head, &dev->stats_tail, &dev->stats_count);
            if(err != HS_COMMON_VIRTIO_OK) return err;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    while(true)
    {
        if(dev->stats_retained_valid && dev->stats_count > 0)
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_balloon_complete_stats_retained_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        if(dev->stats_count > 0)
        {
            hs_common_virtio_balloon_chain_slot_t *slot =
                    &dev->stats_fifo[dev->stats_head];
            hs_common_virtio_chain_t chain = slot->chain;
            memset(&dev->stats_retained, 0, sizeof(dev->stats_retained));
            dev->stats_retained.chain = chain;
            dev->stats_retained_valid = 1;
            memset(slot, 0, sizeof(*slot));
            dev->stats_head = (dev->stats_head + 1u) %
                    HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX;
            dev->stats_count--;
            bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
            if(legacy && !dev->stats_first_done)
            {
                dev->stats_first_done = 1;
            }
            else
            {
                uint64_t count = chain.readable_len / 10u;
                if(dev->backend_copy.stats_begin != NULL)
                {
                    dev->backend_copy.stats_begin(dev);
                }
                for(uint64_t i = 0; i < count; i++)
                {
                    uint8_t item[10];
                    hs_common_virtio_error_t err = hs_common_virtio_chain_read(&chain,
                            &dev->base.mem, i * 10u, item, sizeof(item), NULL);
                    if(err != HS_COMMON_VIRTIO_OK) return err;
                    uint16_t tag = hs_common_virtio_decode_u16(item, legacy);
                    uint64_t val = hs_common_virtio_decode_u64(item + 2, legacy);
                    if(tag <= 9 && dev->backend_copy.stats_tag != NULL)
                    {
                        dev->backend_copy.stats_tag(dev, tag, val);
                    }
                }
                if(dev->backend_copy.stats_commit != NULL)
                {
                    dev->backend_copy.stats_commit(dev);
                }
            }
            continue;
        }
        if(dev->stats_retained_valid &&
           hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                   HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ))
        {
            bool do_complete = dev->stats_requested != 0;
            if(dev->backend_copy.stats_poll != NULL &&
               dev->backend_copy.stats_poll(dev))
            {
                do_complete = true;
            }
            if(do_complete)
            {
                hs_common_virtio_error_t err =
                        hs_common_virtio_balloon_complete_stats_retained_locked(dev);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                dev->stats_requested = 0;
            }
        }
        break;
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_balloon_hint_error_stop_apply_locked(
        hs_common_virtio_balloon_t *dev, bool *changed)
{
    bool ch = dev->free_page_hint_cmd_id != HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP ||
              dev->hint_state != HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->free_page_hint_cmd_id = HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP;
    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
    dev->hint_done_active = 0;
    if(changed != NULL) *changed = ch;
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_hint_error_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    if(active && hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        bool changed = false;
        (void)hs_common_virtio_balloon_hint_error_stop_apply_locked(dev, &changed);
        if(changed)
        {
            return hs_common_virtio_device_config_changed_locked(&dev->base, true);
        }
        return HS_COMMON_VIRTIO_OK;
    }
    dev->pending_hint_op_valid = 1;
    dev->pending_hint_op = HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP;
    dev->pending_hint_cmd = 0;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_hint_process_pages_locked(
        hs_common_virtio_balloon_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t cmd_id, bool active)
{
    uint16_t count = hs_common_virtio_balloon_seg_count(chain);
    if(count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint64_t token = hs_common_virtio_balloon_next_token(dev);
    hs_common_virtio_balloon_page_ctx_t *ctx = &dev->hint_ctx;
    memset(ctx, 0, sizeof(*ctx));
    ctx->owner = dev;
    ctx->chain = *chain;
    ctx->token = token;
    ctx->generation = dev->priv_generation;
    ctx->count = count;
    ctx->phase = VIRTIO_BALLOON_PAGE_PHASE_SYNC;
    ctx->active = 1;
    ctx->done = 0;
    ctx->ok = 0;
    hs_common_virtio_balloon_pages_t pages;
    memset(&pages, 0, sizeof(pages));
    pages.ctx = ctx;
    pages.count = count;
    pages.get = hs_common_virtio_balloon_hint_get_callback;
    pages.write = hs_common_virtio_balloon_hint_write_callback;
    hs_common_virtio_balloon_backend_result_t res = dev->backend_copy.hint_pages(
            dev, token, ctx, cmd_id, &pages);
    ctx->active = 0;
    ctx->phase = VIRTIO_BALLOON_PAGE_PHASE_IDLE;
    ctx->done = 1;
    if(res != HS_COMMON_VIRTIO_BALLOON_BACKEND_OK)
    {
        return hs_common_virtio_balloon_hint_error_locked(dev, active);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_process_free_page_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    while(dev->free_page_count > 0)
    {
        hs_common_virtio_balloon_chain_slot_t *slot =
                &dev->free_page_fifo[dev->free_page_head];
        hs_common_virtio_chain_t chain = slot->chain;
        if(active)
        {
            uint64_t out_len = chain.readable_len;
            bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
            if(out_len == 0)
            {
                if(dev->hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE &&
                   dev->free_page_hint_cmd_id >= 2u && !dev->hint_done_active)
                {
                    hs_common_virtio_error_t err =
                            hs_common_virtio_balloon_hint_process_pages_locked(dev, &chain,
                                    dev->free_page_hint_cmd_id, active);
                    if(err != HS_COMMON_VIRTIO_OK) return err;
                }
            }
            else if(out_len < 4)
            {
                /* 非法 out，忽略整链 */
            }
            else
            {
                uint8_t cmd_buf[4];
                hs_common_virtio_error_t err = hs_common_virtio_chain_read(&chain,
                        &dev->base.mem, 0, cmd_buf, sizeof(cmd_buf), NULL);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                uint32_t cmd = hs_common_virtio_decode_u32(cmd_buf, legacy);
                if(cmd == HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP)
                {
                    dev->stop_seen = 1;
                    dev->banned_valid_bits = 0;
                    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
                }
                else if(cmd == HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE)
                {
                    dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED;
                }
                else if(cmd >= 2)
                {
                    if(cmd == dev->free_page_hint_cmd_id &&
                       dev->hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED)
                    {
                        dev->hint_state = HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE;
                        err = hs_common_virtio_balloon_hint_process_pages_locked(dev, &chain,
                                dev->free_page_hint_cmd_id, active);
                        if(err != HS_COMMON_VIRTIO_OK) return err;
                    }
                    else if(cmd == dev->free_page_hint_cmd_id &&
                            dev->hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE)
                    {
                        /* 驱动重复当前 ID，忽略页 */
                    }
                }
            }
        }
        hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 3,
                dev->free_page_fifo, HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX,
                &dev->free_page_head, &dev->free_page_tail, &dev->free_page_count);
        if(err != HS_COMMON_VIRTIO_OK) return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_balloon_process_reporting_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    while(dev->reporting_count > 0)
    {
        hs_common_virtio_balloon_chain_slot_t *slot =
                &dev->reporting_fifo[dev->reporting_head];
        if(slot->state == VIRTIO_BALLOON_SLOT_WAIT)
        {
            if(!dev->report_ctx.done)
            {
                break;
            }
            memset(&dev->report_ctx, 0, sizeof(dev->report_ctx));
            hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 4,
                    dev->reporting_fifo,
                    HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX,
                    &dev->reporting_head, &dev->reporting_tail,
                    &dev->reporting_count);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        if(!active)
        {
            hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 4,
                    dev->reporting_fifo,
                    HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX,
                    &dev->reporting_head, &dev->reporting_tail,
                    &dev->reporting_count);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        hs_common_virtio_chain_t chain = slot->chain;
        uint16_t count = hs_common_virtio_balloon_seg_count(&chain);
        if(count == 0 || chain.writable_len == 0)
        {
            hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 4,
                    dev->reporting_fifo,
                    HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX,
                    &dev->reporting_head, &dev->reporting_tail,
                    &dev->reporting_count);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        uint64_t token = hs_common_virtio_balloon_next_token(dev);
        hs_common_virtio_balloon_page_ctx_t *ctx = &dev->report_ctx;
        memset(ctx, 0, sizeof(*ctx));
        ctx->owner = dev;
        ctx->chain = chain;
        ctx->token = token;
        ctx->generation = dev->priv_generation;
        ctx->count = count;
        ctx->phase = VIRTIO_BALLOON_PAGE_PHASE_SYNC;
        ctx->active = 1;
        ctx->done = 0;
        ctx->ok = 0;
        ctx->poison_negotiated = hs_common_virtio_device_feature_negotiated_locked(
                &dev->base, HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON) ? 1u : 0u;
        ctx->poison_val = dev->poison_val;
        hs_common_virtio_balloon_pages_t pages;
        memset(&pages, 0, sizeof(pages));
        pages.ctx = ctx;
        pages.count = count;
        pages.get = hs_common_virtio_balloon_pages_get_callback;
        pages.write = hs_common_virtio_balloon_pages_write_callback;
        hs_common_virtio_balloon_backend_result_t res = dev->backend_copy.report_pages(
                dev, token, ctx, &pages,
                ctx->poison_negotiated != 0, ctx->poison_val);
        if(res == HS_COMMON_VIRTIO_BALLOON_BACKEND_PENDING)
        {
            ctx->phase = VIRTIO_BALLOON_PAGE_PHASE_WAIT;
            slot->state = VIRTIO_BALLOON_SLOT_WAIT;
            slot->token = token;
            slot->generation = ctx->generation;
            slot->done = 0;
            break;
        }
        ctx->active = 0;
        ctx->phase = VIRTIO_BALLOON_PAGE_PHASE_IDLE;
        ctx->done = 1;
        memset(ctx, 0, sizeof(*ctx));
        hs_common_virtio_error_t err = hs_common_virtio_balloon_finish_fifo_head_locked(dev, 4,
                dev->reporting_fifo,
                HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX,
                &dev->reporting_head, &dev->reporting_tail,
                &dev->reporting_count);
        if(err != HS_COMMON_VIRTIO_OK) return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_balloon_process_queues_locked(
        hs_common_virtio_balloon_t *dev, bool active)
{
    hs_common_virtio_error_t err =
            hs_common_virtio_balloon_process_inflate_locked(dev, active);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    err = hs_common_virtio_balloon_process_deflate_locked(dev, active);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    err = hs_common_virtio_balloon_process_stats_locked(dev, active);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    err = hs_common_virtio_balloon_process_free_page_locked(dev, active);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    return hs_common_virtio_balloon_process_reporting_locked(dev, active);
}
