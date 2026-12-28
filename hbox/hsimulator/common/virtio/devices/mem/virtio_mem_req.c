/***************************************************************
 * Name:      virtio_mem_req.c
 * Purpose:   实现virtio-mem请求处理与状态管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mem_internal.h"
#include <string.h>

#define VIRTIO_MEM_REQ_SIZE 24u
#define VIRTIO_MEM_RESP_SIZE 10u

static uint64_t hs_common_virtio_mem_next_token(hs_common_virtio_mem_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static void hs_common_virtio_mem_slot_clear(hs_common_virtio_mem_t *dev)
{
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_MEM_STATE_IDLE;
}

static bool hs_common_virtio_mem_bit_get(const hs_common_virtio_mem_t *dev, uint32_t block)
{
    if(block >= HS_COMMON_VIRTIO_MEM_MAX_BLOCKS)
    {
        return false;
    }
    return (dev->plugged_bitmap[block / 8u] & (uint8_t)(1u << (block % 8u))) != 0;
}

static void hs_common_virtio_mem_bit_set(hs_common_virtio_mem_t *dev, uint32_t block, bool value)
{
    if(block >= HS_COMMON_VIRTIO_MEM_MAX_BLOCKS)
    {
        return;
    }
    uint8_t mask = (uint8_t)(1u << (block % 8u));
    if(value)
    {
        dev->plugged_bitmap[block / 8u] |= mask;
    }
    else
    {
        dev->plugged_bitmap[block / 8u] &= (uint8_t)~mask;
    }
}

static bool hs_common_virtio_mem_range_check(hs_common_virtio_mem_t *dev, uint64_t addr,
        uint16_t nb_blocks, uint32_t *first_block)
{
    if(nb_blocks == 0 || dev->block_size == 0)
    {
        return false;
    }
    if((addr % dev->block_size) != 0 || addr < dev->addr)
    {
        return false;
    }
    uint64_t offset = addr - dev->addr;
    if((offset % dev->block_size) != 0 || offset > dev->usable_region_size)
    {
        return false;
    }
    if((uint64_t)nb_blocks > (dev->usable_region_size - offset) / dev->block_size)
    {
        return false;
    }
    uint64_t first = offset / dev->block_size;
    if(first > HS_COMMON_VIRTIO_MEM_MAX_BLOCKS ||
       (uint64_t)nb_blocks > (uint64_t)HS_COMMON_VIRTIO_MEM_MAX_BLOCKS - first)
    {
        return false;
    }
    if(first_block != NULL)
    {
        *first_block = (uint32_t)first;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_mem_write_resp_locked(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_chain_t *chain, uint16_t resp_type, uint16_t state,
        bool *has_write)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint8_t buf[VIRTIO_MEM_RESP_SIZE];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u16(buf, resp_type, legacy_native);
    hs_common_virtio_encode_u16(buf + 8, state, legacy_native);
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain, &dev->base.mem,
            0, buf, sizeof(buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(has_write != NULL)
    {
        *has_write = true;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_mem_complete_chain_locked(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0);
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

static hs_common_virtio_error_t hs_common_virtio_mem_commit_result_locked(hs_common_virtio_mem_t *dev,
        bool active)
{
    hs_common_virtio_chain_t chain = dev->active_ctx.chain;
    uint32_t req_type = dev->active_ctx.req_type;
    uint32_t resp_type = dev->active_ctx.resp_type;
    uint64_t addr = dev->active_ctx.addr;
    uint16_t nb_blocks = dev->active_ctx.nb_blocks;
    uint32_t first_block = 0;
    /* 结果提交：仅在 WAIT 且完成标记时执行 */
    if(dev->active_ctx.state != VIRTIO_MEM_STATE_WAIT || !dev->active_ctx.done)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(req_type == HS_COMMON_VIRTIO_MEM_REQ_PLUG || req_type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG)
    {
        if(resp_type == HS_COMMON_VIRTIO_MEM_RESP_ACK)
        {
            if(!hs_common_virtio_mem_range_check(dev, addr, nb_blocks, &first_block))
            {
                resp_type = HS_COMMON_VIRTIO_MEM_RESP_ERROR;
            }
            else
            {
                bool plug = req_type == HS_COMMON_VIRTIO_MEM_REQ_PLUG;
                for(uint32_t i = 0; i < nb_blocks; i++)
                {
                    hs_common_virtio_mem_bit_set(dev, first_block + i, plug);
                }
                if(plug)
                {
                    dev->plugged_count += nb_blocks;
                    dev->plugged_size += (uint64_t)nb_blocks * dev->block_size;
                }
                else
                {
                    dev->plugged_count -= nb_blocks;
                    dev->plugged_size -= (uint64_t)nb_blocks * dev->block_size;
                }
                if(active)
                {
                    (void)hs_common_virtio_device_config_generation_bump_locked(&dev->base);
                }
            }
        }
    }
    else if(req_type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL)
    {
        if(resp_type == HS_COMMON_VIRTIO_MEM_RESP_ACK)
        {
            memset(dev->plugged_bitmap, 0, sizeof(dev->plugged_bitmap));
            dev->plugged_count = 0;
            dev->plugged_size = 0;
            dev->usable_region_size = dev->requested_size;
            if(active)
            {
                (void)hs_common_virtio_device_config_generation_bump_locked(&dev->base);
            }
        }
        else if(resp_type != HS_COMMON_VIRTIO_MEM_RESP_BUSY)
        {
            resp_type = HS_COMMON_VIRTIO_MEM_RESP_BUSY;
        }
    }
    uint16_t state = 0;
    if(req_type == HS_COMMON_VIRTIO_MEM_REQ_STATE &&
       resp_type == HS_COMMON_VIRTIO_MEM_RESP_ACK)
    {
        state = dev->active_ctx.resp_state;
    }
    bool wrote = false;
    hs_common_virtio_error_t err = hs_common_virtio_mem_write_resp_locked(dev, &chain,
            (uint16_t)resp_type, state, &wrote);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_mem_complete_chain_locked(dev, &chain, VIRTIO_MEM_RESP_SIZE, true);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_mem_slot_clear(dev);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_mem_backend_result_t hs_common_virtio_mem_backend_result(
        hs_common_virtio_mem_backend_result_t r)
{
    switch(r)
    {
    case HS_COMMON_VIRTIO_MEM_BACKEND_ACK:
        return HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    case HS_COMMON_VIRTIO_MEM_BACKEND_BUSY:
        return HS_COMMON_VIRTIO_MEM_BACKEND_BUSY;
    case HS_COMMON_VIRTIO_MEM_BACKEND_ERROR:
        return HS_COMMON_VIRTIO_MEM_BACKEND_ERROR;
    case HS_COMMON_VIRTIO_MEM_BACKEND_PENDING:
        return HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    default:
        return HS_COMMON_VIRTIO_MEM_BACKEND_ERROR;
    }
}

static hs_common_virtio_error_t hs_common_virtio_mem_finish_direct_locked(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_chain_t *chain, uint16_t resp_type, uint16_t state,
        bool active)
{
    (void)active;
    bool wrote = false;
    hs_common_virtio_error_t err = hs_common_virtio_mem_write_resp_locked(dev, chain, resp_type,
            state, &wrote);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_mem_complete_chain_locked(dev, chain, VIRTIO_MEM_RESP_SIZE, wrote);
}

static hs_common_virtio_error_t hs_common_virtio_mem_handle_chain_locked(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_chain_t *chain, bool active)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint64_t rlen = chain->readable_len;
    uint64_t wlen = chain->writable_len;
    if(wlen < VIRTIO_MEM_RESP_SIZE || rlen < 2)
    {
        return hs_common_virtio_mem_complete_chain_locked(dev, chain, 0, false);
    }
    if(rlen < VIRTIO_MEM_REQ_SIZE)
    {
        return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
    }
    uint8_t req_buf[VIRTIO_MEM_REQ_SIZE];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain, &dev->base.mem,
            0, req_buf, sizeof(req_buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t type = hs_common_virtio_decode_u16(req_buf, legacy_native);
    uint64_t addr = hs_common_virtio_decode_u64(req_buf + 8, legacy_native);
    uint16_t nb = hs_common_virtio_decode_u16(req_buf + 16, legacy_native);
    if(type > HS_COMMON_VIRTIO_MEM_REQ_STATE)
    {
        return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
    }
    if(type == HS_COMMON_VIRTIO_MEM_REQ_STATE)
    {
        uint32_t first = 0;
        if(!hs_common_virtio_mem_range_check(dev, addr, nb, &first))
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
        }
        uint32_t plugged = 0;
        for(uint32_t i = 0; i < nb; i++)
        {
            if(hs_common_virtio_mem_bit_get(dev, first + i))
            {
                plugged++;
            }
        }
        uint16_t state;
        if(plugged == 0)
        {
            state = HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED;
        }
        else if(plugged == nb)
        {
            state = HS_COMMON_VIRTIO_MEM_STATE_PLUGGED;
        }
        else
        {
            state = HS_COMMON_VIRTIO_MEM_STATE_MIXED;
        }
        return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                HS_COMMON_VIRTIO_MEM_RESP_ACK, state, active);
    }
    if(type == HS_COMMON_VIRTIO_MEM_REQ_PLUG)
    {
        uint32_t first = 0;
        if(!hs_common_virtio_mem_range_check(dev, addr, nb, &first))
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
        }
        bool any_plugged = false;
        for(uint32_t i = 0; i < nb; i++)
        {
            if(hs_common_virtio_mem_bit_get(dev, first + i))
            {
                any_plugged = true;
                break;
            }
        }
        if(any_plugged)
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
        }
        uint64_t add = (uint64_t)nb * dev->block_size;
        if(add > dev->requested_size ||
           dev->plugged_size > dev->requested_size - add)
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_NACK, 0, active);
        }
    }
    else if(type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG)
    {
        uint32_t first = 0;
        if(!hs_common_virtio_mem_range_check(dev, addr, nb, &first))
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
        }
        bool any_unplugged = false;
        for(uint32_t i = 0; i < nb; i++)
        {
            if(!hs_common_virtio_mem_bit_get(dev, first + i))
            {
                any_unplugged = true;
                break;
            }
        }
        if(any_unplugged)
        {
            return hs_common_virtio_mem_finish_direct_locked(dev, chain,
                    HS_COMMON_VIRTIO_MEM_RESP_ERROR, 0, active);
        }
    }

    hs_common_virtio_mem_slot_clear(dev);
    dev->active_ctx.chain = *chain;
    dev->active_ctx.req_type = type;
    dev->active_ctx.addr = addr;
    dev->active_ctx.nb_blocks = nb;
    uint64_t token = hs_common_virtio_mem_next_token(dev);
    dev->active_ctx.token = token;
    dev->active_ctx.generation = (uint32_t)token;
    dev->active_ctx.state = VIRTIO_MEM_STATE_WAIT;
    dev->active_ctx.done = 0;
    uint32_t result;
    if(type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL)
    {
        hs_common_virtio_mem_backend_result_t r =
            dev->backend_copy.unplug_all(dev, token,
                    &dev->active_ctx);
        result = (uint32_t)hs_common_virtio_mem_backend_result(r);
        if(result == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_PENDING)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        if(result != (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_ACK &&
           result != (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_BUSY)
        {
            result = (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_BUSY;
        }
    }
    else
    {
        hs_common_virtio_mem_backend_result_t r =
            dev->backend_copy.set_blocks(dev, token,
                    &dev->active_ctx, addr, nb,
                    type == HS_COMMON_VIRTIO_MEM_REQ_PLUG);
        result = (uint32_t)hs_common_virtio_mem_backend_result(r);
        if(result == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_PENDING)
        {
            return HS_COMMON_VIRTIO_OK;
        }
    }
    if(result == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_ACK)
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_ACK;
    }
    else if(result == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_BUSY)
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_BUSY;
    }
    else
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_ERROR;
    }
    dev->active_ctx.result = result;
    dev->active_ctx.done = 1;
    return hs_common_virtio_mem_commit_result_locked(dev, active);
}

hs_common_virtio_error_t virtio_mem_apply_pending_config_locked(hs_common_virtio_mem_t *dev)
{
    if(!dev->flags.pending_requested_valid)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint64_t old_requested = dev->requested_size;
    uint64_t old_usable = dev->usable_region_size;
    uint64_t new_requested = dev->pending_requested;
    uint64_t new_usable = dev->usable_region_size;
    if(new_usable < new_requested)
    {
        new_usable = new_requested;
    }
    if(new_requested == old_requested && new_usable == old_usable)
    {
        dev->flags.pending_requested_valid = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    dev->requested_size = new_requested;
    dev->usable_region_size = new_usable;
    hs_common_virtio_error_t err =
        hs_common_virtio_device_config_changed_locked(&dev->base, true);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        dev->requested_size = old_requested;
        dev->usable_region_size = old_usable;
        return err;
    }
    dev->flags.pending_requested_valid = 0;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_mem_loop_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(!active && !drain)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->backend_copy.poll != NULL)
    {
        dev->backend_copy.poll(dev);
    }
    if(active && dev->active_ctx.state == VIRTIO_MEM_STATE_WAIT &&
       dev->active_ctx.done)
    {
        hs_common_virtio_error_t err = hs_common_virtio_mem_commit_result_locked(dev, true);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(active)
    {
        hs_common_virtio_error_t err = virtio_mem_apply_pending_config_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_STATE)
        {
            return err;
        }
    }
    if(!active || !dev->flags.backend_operational)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->active_ctx.state == VIRTIO_MEM_STATE_IDLE && dev->flags.queue_pending)
    {
        hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
                (hs_common_virtio_device_t *)base, 0);
        if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
        {
            return HS_COMMON_VIRTIO_OK;
        }
        for(;;)
        {
            if(dev->active_ctx.state != VIRTIO_MEM_STATE_IDLE)
            {
                break;
            }
            hs_common_virtio_chain_t chain;
            hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
            if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                dev->flags.queue_pending = 0;
                break;
            }
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            err = hs_common_virtio_mem_handle_chain_locked(dev, &chain, active);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_mem_req_complete_locked(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result)
{
    if(dev == NULL || token == 0 || ctx != (void *)&dev->active_ctx ||
       dev->active_ctx.state != VIRTIO_MEM_STATE_WAIT ||
       dev->active_ctx.token != token || dev->active_ctx.done)
    {
        return;
    }
    /* 允许 ACK/BUSY/ERROR；PENDING/NACK/越界等非法值不得静默丢弃，
       普通请求映射 ERROR，UNPLUG_ALL 非 ACK 统一映射 BUSY。 */
    uint32_t r = (uint32_t)result;
    if(dev->active_ctx.req_type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL)
    {
        if(r == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_ACK)
        {
            dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_ACK;
        }
        else
        {
            dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_BUSY;
        }
    }
    else if(r == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_ACK)
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_ACK;
    }
    else if(r == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_BUSY)
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_BUSY;
    }
    else
    {
        dev->active_ctx.resp_type = HS_COMMON_VIRTIO_MEM_RESP_ERROR;
    }
    dev->active_ctx.result = r;
    dev->active_ctx.done = 1;
    dev->flags.req_done = 1;
}

void hs_common_virtio_mem_req_complete(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_mem_req_complete_locked(dev, token, ctx, result);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

hs_common_virtio_error_t virtio_mem_queue_notify_cb(hs_common_virtio_device_t *base, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(!dev->flags.backend_operational)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    dev->flags.queue_pending = 1;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_mem_queue_reset_cb(hs_common_virtio_device_t *base, uint32_t queue_index)
{
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(dev->active_ctx.state == VIRTIO_MEM_STATE_WAIT &&
       dev->active_ctx.token != 0 && dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev,
                dev->active_ctx.token, &dev->active_ctx);
    }
    hs_common_virtio_mem_slot_clear(dev);
    dev->flags.queue_pending = 0;
    dev->flags.req_done = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_mem_reset_cb(hs_common_virtio_device_t *base, bool legacy)
{
    (void)legacy;
    hs_common_virtio_mem_t *dev = (hs_common_virtio_mem_t *)base;
    if(dev == NULL)
    {
        return;
    }
    if(dev->active_ctx.state == VIRTIO_MEM_STATE_WAIT &&
       dev->active_ctx.token != 0 && dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev,
                dev->active_ctx.token, &dev->active_ctx);
    }
    hs_common_virtio_mem_slot_clear(dev);
    dev->flags.queue_pending = 0;
    dev->flags.req_done = 0;
    dev->flags.backend_operational = 0;
    dev->flags.pending_requested_valid = 0;
    dev->flags.suspending = 0;
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev);
    }
}

void hs_common_virtio_mem_req_init(hs_common_virtio_mem_req_t *req)
{
    if(req != NULL) memset(req, 0, sizeof(*req));
}

void hs_common_virtio_mem_req_set(hs_common_virtio_mem_req_t *req,
        uint16_t type, uint64_t addr, uint16_t nb_blocks)
{
    if(req == NULL)
    {
        return;
    }
    memset(req, 0, sizeof(*req));
    req->type = type;
    req->u.plug.addr = addr;
    req->u.plug.nb_blocks = nb_blocks;
    req->u.unplug.addr = addr;
    req->u.unplug.nb_blocks = nb_blocks;
    req->u.state.addr = addr;
    req->u.state.nb_blocks = nb_blocks;
}

void hs_common_virtio_mem_req_get(const hs_common_virtio_mem_req_t *req,
        uint16_t *type, uint64_t *addr, uint16_t *nb_blocks)
{
    if(type != NULL) *type = req != NULL ? req->type : 0u;
    if(addr != NULL)
    {
        if(req == NULL) *addr = 0u;
        else if(req->type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG) *addr = req->u.unplug.addr;
        else if(req->type == HS_COMMON_VIRTIO_MEM_REQ_STATE) *addr = req->u.state.addr;
        else *addr = req->u.plug.addr;
    }
    if(nb_blocks != NULL)
    {
        if(req == NULL) *nb_blocks = 0u;
        else if(req->type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG)
            *nb_blocks = req->u.unplug.nb_blocks;
        else if(req->type == HS_COMMON_VIRTIO_MEM_REQ_STATE)
            *nb_blocks = req->u.state.nb_blocks;
        else *nb_blocks = req->u.plug.nb_blocks;
    }
}

void hs_common_virtio_mem_resp_init(hs_common_virtio_mem_resp_t *resp)
{
    if(resp != NULL) memset(resp, 0, sizeof(*resp));
}

void hs_common_virtio_mem_resp_set(hs_common_virtio_mem_resp_t *resp,
        uint16_t type, uint16_t state)
{
    if(resp == NULL) return;
    memset(resp, 0, sizeof(*resp));
    resp->type = type;
    resp->u.state.state = state;
}

void hs_common_virtio_mem_resp_get(const hs_common_virtio_mem_resp_t *resp,
        uint16_t *type, uint16_t *state)
{
    if(type != NULL) *type = resp != NULL ? resp->type : 0u;
    if(state != NULL)
    {
        *state = resp != NULL ? resp->u.state.state : 0u;
    }
}

void hs_common_virtio_mem_req_ctx_init(hs_common_virtio_mem_req_ctx_t *ctx)
{
    if(ctx == NULL) return;
    memset(ctx, 0, sizeof(*ctx));
    hs_common_virtio_chain_init(&ctx->chain);
}

void hs_common_virtio_mem_req_ctx_set_chain(hs_common_virtio_mem_req_ctx_t *ctx,
        const hs_common_virtio_chain_t *chain)
{
    if(ctx == NULL) return;
    if(chain != NULL) ctx->chain = *chain;
    else hs_common_virtio_chain_init(&ctx->chain);
}

void hs_common_virtio_mem_req_ctx_get_chain(const hs_common_virtio_mem_req_ctx_t *ctx,
        hs_common_virtio_chain_t *chain)
{
    if(chain == NULL) return;
    if(ctx != NULL) *chain = ctx->chain;
    else hs_common_virtio_chain_init(chain);
}

void hs_common_virtio_mem_req_ctx_set_request(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t req_type, uint64_t addr, uint16_t nb_blocks,
        uint64_t token, uint32_t generation)
{
    if(ctx == NULL) return;
    ctx->req_type = req_type;
    ctx->addr = addr;
    ctx->nb_blocks = nb_blocks;
    ctx->token = token;
    ctx->generation = generation;
}

void hs_common_virtio_mem_req_ctx_get_request(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *req_type, uint64_t *addr, uint16_t *nb_blocks,
        uint64_t *token, uint32_t *generation)
{
    if(req_type != NULL) *req_type = ctx != NULL ? ctx->req_type : 0u;
    if(addr != NULL) *addr = ctx != NULL ? ctx->addr : 0u;
    if(nb_blocks != NULL) *nb_blocks = ctx != NULL ? ctx->nb_blocks : 0u;
    if(token != NULL) *token = ctx != NULL ? ctx->token : 0u;
    if(generation != NULL) *generation = ctx != NULL ? ctx->generation : 0u;
}

void hs_common_virtio_mem_req_ctx_set_result(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t state, uint32_t result, uint32_t resp_type,
        uint16_t resp_state, bool has_write, bool done, uint32_t used_len)
{
    if(ctx == NULL) return;
    ctx->state = state;
    ctx->result = result;
    ctx->resp_type = resp_type;
    ctx->resp_state = resp_state;
    ctx->has_write = has_write ? 1u : 0u;
    ctx->done = done ? 1u : 0u;
    ctx->reserved_flags = 0u;
    ctx->used_len = used_len;
}

void hs_common_virtio_mem_req_ctx_get_result(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *state, uint32_t *result, uint32_t *resp_type,
        uint16_t *resp_state, bool *has_write, bool *done, uint32_t *used_len)
{
    if(state != NULL) *state = ctx != NULL ? ctx->state : 0u;
    if(result != NULL) *result = ctx != NULL ? ctx->result : 0u;
    if(resp_type != NULL) *resp_type = ctx != NULL ? ctx->resp_type : 0u;
    if(resp_state != NULL) *resp_state = ctx != NULL ? ctx->resp_state : 0u;
    if(has_write != NULL)
    {
        *has_write = ctx != NULL ? (ctx->has_write != 0) : false;
    }
    if(done != NULL) *done = ctx != NULL ? (ctx->done != 0) : false;
    if(used_len != NULL) *used_len = ctx != NULL ? ctx->used_len : 0u;
}
