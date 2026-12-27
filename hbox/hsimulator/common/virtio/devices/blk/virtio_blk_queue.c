/***************************************************************
 * Name:      virtio_blk_queue.c
 * Purpose:   实现virtio-blk队列调度、复位与访问器
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_blk_internal.h"
#include <string.h>

static bool hs_common_virtio_blk_has_active_zone_slot_locked(hs_common_virtio_blk_t *dev)
{
    for(uint32_t p = 0; p < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; p++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
        {
            hs_common_virtio_blk_slot_t *s = &dev->req_slots[p][i];
            if(s->state == VIRTIO_BLK_SLOT_ACTIVE &&
               s->zone_action != VIRTIO_BLK_ZONE_ACTION_NONE)
            {
                return true;
            }
        }
    }
    return false;
}

static bool hs_common_virtio_blk_chain_zone_modifies_locked(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_chain_t *chain)
{
    if(chain == NULL || chain->readable_len < 16)
    {
        return false;
    }
    uint8_t hdr[16];
    if(hs_common_virtio_chain_read(chain, &dev->base.mem, 0, hdr, sizeof(hdr),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint32_t type = hs_common_virtio_decode_u32(hdr, legacy);
    if(legacy)
    {
        type &= 0x7fffffffu;
    }
    switch(type)
    {
    case HS_COMMON_VIRTIO_BLK_T_OUT:
    case HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_RESET:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL:
        return true;
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_blk_consume_queue_locked(hs_common_virtio_blk_t *dev,
        uint32_t qidx, uint32_t pool_index)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, qidx);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(;;)
    {
        if(hs_common_virtio_blk_has_active_zone_slot_locked(dev))
        {
            bool has = false;
            hs_common_virtio_error_t pe =
                hs_common_virtio_queue_has_avail_locked(q, &has);
            if(pe == HS_COMMON_VIRTIO_ERR_EMPTY ||
               pe == HS_COMMON_VIRTIO_ERR_STATE || !has)
            {
                break;
            }
            if(pe != HS_COMMON_VIRTIO_OK)
            {
                return pe;
            }
            hs_common_virtio_queue_cursor_t cursor;
            memset(&cursor, 0, sizeof(cursor));
            pe = hs_common_virtio_queue_peek_begin_locked(q, &cursor);
            if(pe == HS_COMMON_VIRTIO_ERR_EMPTY ||
               pe == HS_COMMON_VIRTIO_ERR_STATE)
            {
                break;
            }
            if(pe != HS_COMMON_VIRTIO_OK)
            {
                return pe;
            }
            hs_common_virtio_chain_t next;
            pe = hs_common_virtio_queue_peek_next_locked(q, &cursor, &next);
            bool conflict = false;
            if(pe == HS_COMMON_VIRTIO_OK)
            {
                conflict = hs_common_virtio_blk_chain_zone_modifies_locked(dev, &next);
            }
            else if(pe != HS_COMMON_VIRTIO_ERR_EMPTY &&
                    pe != HS_COMMON_VIRTIO_ERR_STATE)
            {
                hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
                return pe;
            }
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            if(conflict)
            {
                /* 同/跨 zone 状态并发风险：待当前 zoned 槽完成后再 pop 下一条。 */
                break;
            }
        }
        if(virtio_blk_alloc_slot(dev, pool_index) == NULL)
        {
            break;
        }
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
        err = virtio_blk_handle_chain_locked(dev, qidx, pool_index, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_blk_process_done_slots_locked(hs_common_virtio_blk_t *dev,
        bool active)
{
    (void)active;
    bool progress = true;
    while(progress)
    {
        progress = false;
        for(uint32_t p = 0; p < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; p++)
        {
            hs_common_virtio_blk_slot_t *s = virtio_blk_oldest_active_in_pool(dev, p);
            if(s != NULL && s->done && s->has_result)
            {
                hs_common_virtio_error_t err = virtio_blk_complete_slot_locked(dev, s);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                progress = true;
                break;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_blk_apply_pending_config_locked(hs_common_virtio_blk_t *dev)
{
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->pending_capacity_valid)
    {
        uint64_t old = dev->capacity_sectors;
        if(old != dev->pending_capacity)
        {
            dev->capacity_sectors = dev->pending_capacity;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->capacity_sectors = old;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_capacity_valid = 0;
    }
    if(dev->pending_wz_valid)
    {
        uint8_t old = dev->write_zeroes_may_unmap;
        uint8_t nv = dev->pending_wz_value ? 1u : 0u;
        if(old != nv)
        {
            dev->write_zeroes_may_unmap = nv;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->write_zeroes_may_unmap = old;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_wz_valid = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_blk_effective_queues_locked(hs_common_virtio_blk_t *dev)
{
    bool mq = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_MQ);
    if(mq && dev->config.num_queues > 1 &&
       dev->config.num_queues <= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        return dev->config.num_queues;
    }
    return 1;
}

hs_common_virtio_error_t virtio_blk_queue_notify_cb(hs_common_virtio_device_t *base, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index >= hs_common_virtio_blk_effective_queues_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    return virtio_blk_consume_queue_locked(dev, queue_index, queue_index);
}

static void hs_common_virtio_blk_cancel_pool_locked(hs_common_virtio_blk_t *dev, uint32_t pool,
        uint32_t only_qidx, bool match_q)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
    {
        hs_common_virtio_blk_slot_t *s = &dev->req_slots[pool][i];
        if(s->state != VIRTIO_BLK_SLOT_ACTIVE)
        {
            continue;
        }
        if(match_q && s->queue_index != only_qidx)
        {
            continue;
        }
        if(s->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev, s->token, s);
        }
        virtio_blk_slot_reset(s);
    }
}

hs_common_virtio_error_t virtio_blk_queue_reset_cb(hs_common_virtio_device_t *base, uint32_t queue_index)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index >= hs_common_virtio_blk_effective_queues_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_blk_cancel_pool_locked(dev, queue_index, queue_index, true);
    return HS_COMMON_VIRTIO_OK;
}

void virtio_blk_reset_cb(hs_common_virtio_device_t *base, bool legacy)
{
    (void)legacy;
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t p = 0; p < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; p++)
    {
        hs_common_virtio_blk_cancel_pool_locked(dev, p, 0, false);
    }
    dev->writeback = dev->initial_writeback;
    dev->zoned_hidden = 0;
    dev->pending_capacity_valid = 0;
    dev->pending_wz_valid = 0;
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev);
    }
}

hs_common_virtio_error_t virtio_blk_loop_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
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
    hs_common_virtio_error_t err = virtio_blk_process_done_slots_locked(dev, active);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    err = virtio_blk_apply_pending_config_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_STATE)
    {
        return err;
    }
    uint32_t nq = hs_common_virtio_blk_effective_queues_locked(dev);
    for(uint32_t q = 0; q < nq; q++)
    {
        err = virtio_blk_consume_queue_locked(dev, q, q);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_blk_req_read_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, void *buf, uint32_t len)
{
    hs_common_virtio_blk_slot_t *s = virtio_blk_find_slot_by_token_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > s->chain.readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem, offset,
            buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_blk_req_write_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, const void *buf, uint32_t len)
{
    hs_common_virtio_blk_slot_t *s = virtio_blk_find_slot_by_token_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > s->chain.writable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem, offset,
            buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_blk_req_segment_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t idx, hs_common_virtio_blk_discard_write_zeroes_t *seg)
{
    hs_common_virtio_blk_slot_t *s = virtio_blk_find_slot_by_token_locked(dev, token);
    if(s == NULL || seg == NULL || idx >= s->segment_count)
    {
        return false;
    }
    uint8_t buf[16];
    uint64_t off = (uint64_t)s->data_offset + (uint64_t)idx * 16u;
    if(hs_common_virtio_chain_read(&s->chain, &dev->base.mem, off, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    bool legacy = s->legacy != 0;
    seg->sector = hs_common_virtio_decode_u64(buf, legacy);
    seg->num_sectors = hs_common_virtio_decode_u32(buf + 8, legacy);
    uint32_t raw = hs_common_virtio_decode_u32(buf + 12, legacy);
    seg->flags.unmap = raw & 1u;
    seg->flags.reserved = raw >> 1;
    return true;
}

void hs_common_virtio_blk_req_complete_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector)
{
    hs_common_virtio_blk_slot_t *s = virtio_blk_find_slot_by_token_locked(dev, token);
    if(s == NULL || s->done)
    {
        return;
    }
    if(ctx != NULL && ctx != (void *)s)
    {
        return;
    }
    if(status == HS_COMMON_VIRTIO_BLK_BACKEND_PENDING)
    {
        return;
    }
    uint32_t st = (uint32_t)status;
    s->result_status = virtio_blk_map_status(st);
    if(status == HS_COMMON_VIRTIO_BLK_BACKEND_OK && append_sector != 0)
    {
        s->result_append = append_sector;
        s->append_override = 1;
    }
    else
    {
        s->result_append = append_sector;
    }
    s->has_result = 1;
    s->done = 1;
}

bool hs_common_virtio_blk_req_read(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_blk_req_read_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_blk_req_write(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_blk_req_write_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_blk_req_segment(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t idx, hs_common_virtio_blk_discard_write_zeroes_t *seg)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_blk_req_segment_locked(dev, token, idx, seg);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_blk_req_complete(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_blk_req_complete_locked(dev, token, ctx, status, append_sector);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}
