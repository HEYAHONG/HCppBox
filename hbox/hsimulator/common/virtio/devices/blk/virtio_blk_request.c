/***************************************************************
 * Name:      virtio_blk_request.c
 * Purpose:   实现virtio-blk请求解析与IO命令
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_blk_internal.h"
#include <string.h>

#define VIRTIO_BLK_CMD_T_IN 0u
#define VIRTIO_BLK_CMD_T_OUT 1u

void virtio_blk_slot_reset(hs_common_virtio_blk_slot_t *slot)
{
    if(slot != NULL)
    {
        memset(slot, 0, sizeof(*slot));
        slot->state = VIRTIO_BLK_SLOT_IDLE;
    }
}

uint64_t virtio_blk_next_token_locked(hs_common_virtio_blk_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

hs_common_virtio_blk_slot_t *virtio_blk_find_slot_by_token_locked(
        hs_common_virtio_blk_t *dev, uint64_t token)
{
    if(dev == NULL || token == 0)
    {
        return NULL;
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_BLK_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
        {
            hs_common_virtio_blk_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_BLK_SLOT_ACTIVE && s->token == token)
            {
                return s;
            }
        }
    }
    return NULL;
}

hs_common_virtio_blk_slot_t *virtio_blk_alloc_slot(hs_common_virtio_blk_t *dev,
        uint32_t pool_index)
{
    if(pool_index >= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
    {
        if(dev->req_slots[pool_index][i].state == VIRTIO_BLK_SLOT_IDLE)
        {
            return &dev->req_slots[pool_index][i];
        }
    }
    return NULL;
}

hs_common_virtio_blk_slot_t *virtio_blk_oldest_active_in_pool(
        hs_common_virtio_blk_t *dev, uint32_t pool_index)
{
    if(pool_index >= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        return NULL;
    }
    hs_common_virtio_blk_slot_t *oldest = NULL;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_BLK_REQ_SLOTS; i++)
    {
        hs_common_virtio_blk_slot_t *s = &dev->req_slots[pool_index][i];
        if(s->state == VIRTIO_BLK_SLOT_ACTIVE &&
           (oldest == NULL || s->order < oldest->order))
        {
            oldest = s;
        }
    }
    return oldest;
}

hs_common_virtio_error_t virtio_blk_complete_chain_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, qidx);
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

hs_common_virtio_error_t virtio_blk_zero_writable_locked(
        hs_common_virtio_blk_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t offset, uint32_t len)
{
    uint8_t zeros[128];
    memset(zeros, 0, sizeof(zeros));
    uint32_t done = 0;
    while(done < len)
    {
        uint32_t chunk = len - done;
        if(chunk > sizeof(zeros))
        {
            chunk = sizeof(zeros);
        }
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, (uint64_t)offset + done, zeros, chunk, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        done += chunk;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_blk_complete_status_direct_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t status, bool zero_pre)
{
    uint64_t wlen64 = chain->writable_len;
    if(wlen64 < 1 || wlen64 > 0xffffffffULL)
    {
        return virtio_blk_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    uint32_t wlen = (uint32_t)wlen64;
    if(zero_pre)
    {
        hs_common_virtio_error_t err = virtio_blk_zero_writable_locked(dev, chain,
                0, wlen);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    uint8_t st = (uint8_t)status;
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
            &dev->base.mem, wlen - 1u, &st, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_blk_complete_chain_locked(dev, qidx, chain, wlen, true);
}

uint32_t virtio_blk_map_status(uint32_t status)
{
    return status <= HS_COMMON_VIRTIO_BLK_S_ZONE_ACTIVE_RESOURCE ?
            status : HS_COMMON_VIRTIO_BLK_S_IOERR;
}

hs_common_virtio_error_t virtio_blk_complete_slot_locked(hs_common_virtio_blk_t *dev,
        hs_common_virtio_blk_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_BLK_SLOT_ACTIVE ||
       !slot->done || !slot->has_result)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_chain_t chain = slot->chain;
    uint32_t qidx = slot->queue_index;
    uint32_t status = virtio_blk_map_status(slot->result_status);
    uint64_t wlen64 = chain.writable_len;
    if(wlen64 < 1 || wlen64 > 0xffffffffULL)
    {
        hs_common_virtio_error_t err = virtio_blk_complete_chain_locked(dev, qidx,
                &chain, 0, false);
        virtio_blk_slot_reset(slot);
        return err;
    }
    uint32_t wlen = (uint32_t)wlen64;
    uint32_t used_len = wlen;
    bool has_write = true;
    if(slot->cmd_type == HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND && wlen == 9)
    {
        uint64_t append_sector = 0;
        if(status == HS_COMMON_VIRTIO_BLK_S_OK)
        {
            append_sector = slot->append_override ? slot->result_append :
                    slot->append_sector;
        }
        uint8_t buf[9];
        memset(buf, 0, sizeof(buf));
        hs_common_virtio_encode_u64(buf, append_sector, slot->legacy != 0);
        buf[8] = (uint8_t)status;
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                &dev->base.mem, 0, buf, sizeof(buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 9;
    }
    else
    {
        if(slot->cmd_type == HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND)
        {
            status = HS_COMMON_VIRTIO_BLK_S_IOERR;
        }
        uint8_t st = (uint8_t)status;
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                &dev->base.mem, wlen - 1u, &st, 1, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(status == HS_COMMON_VIRTIO_BLK_S_OK && slot->zone_action != VIRTIO_BLK_ZONE_ACTION_NONE)
    {
        virtio_blk_zone_apply_slot_success(dev, slot);
    }
    hs_common_virtio_error_t err = virtio_blk_complete_chain_locked(dev, qidx,
            &chain, used_len, has_write);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_blk_slot_reset(slot);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_blk_try_complete_slot_locked(
        hs_common_virtio_blk_t *dev, hs_common_virtio_blk_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_BLK_SLOT_ACTIVE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_blk_slot_t *oldest =
            virtio_blk_oldest_active_in_pool(dev, slot->pool_index);
    if(oldest != slot)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!slot->done || !slot->has_result)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_blk_complete_slot_locked(dev, slot);
}

hs_common_virtio_error_t virtio_blk_submit_slot_locked(
        hs_common_virtio_blk_t *dev, hs_common_virtio_blk_slot_t *slot,
        const hs_common_virtio_blk_req_view_t *view)
{
    hs_common_virtio_blk_backend_result_t r = dev->backend_copy.submit(
            dev, view, slot->token, slot);
    if(r == HS_COMMON_VIRTIO_BLK_BACKEND_PENDING)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!slot->done)
    {
        slot->result_status = virtio_blk_map_status((uint32_t)r);
        slot->has_result = 1;
        slot->done = 1;
    }
    return hs_common_virtio_blk_try_complete_slot_locked(dev, slot);
}

bool virtio_blk_neg_locked(hs_common_virtio_blk_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_blk_check_data_limits(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_chain_t *chain, bool is_write,
        uint64_t start, uint64_t len, uint32_t *status)
{
    if(status != NULL)
    {
        *status = HS_COMMON_VIRTIO_BLK_S_OK;
    }
    bool check_size = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_SIZE_MAX);
    bool check_seg = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_SEG_MAX);
    if(!check_size && !check_seg)
    {
        return true;
    }
    if(len == 0)
    {
        return true;
    }
    uint64_t end = start + len;
    uint64_t offset = 0;
    uint32_t segs = 0;
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        const hs_common_virtio_seg_t *seg = &chain->segs[i];
        if((seg->write != 0) != is_write)
        {
            continue;
        }
        uint64_t seg_start = offset;
        uint64_t seg_end = offset + seg->len;
        offset = seg_end;
        if(seg_end <= start || seg_start >= end)
        {
            continue;
        }
        uint64_t overlap_start = seg_start > start ? seg_start : start;
        uint64_t overlap_end = seg_end < end ? seg_end : end;
        uint64_t overlap = overlap_end - overlap_start;
        if(overlap > 0)
        {
            segs++;
            if(check_size && overlap > dev->config.size_max)
            {
                if(status != NULL)
                {
                    *status = HS_COMMON_VIRTIO_BLK_S_IOERR;
                }
                return false;
            }
        }
    }
    if(check_seg && segs > dev->config.seg_max)
    {
        if(status != NULL)
        {
            *status = HS_COMMON_VIRTIO_BLK_S_IOERR;
        }
        return false;
    }
    return true;
}

bool virtio_blk_range_valid(hs_common_virtio_blk_t *dev, uint64_t sector,
        uint64_t num_sectors)
{
    if(sector > dev->capacity_sectors)
    {
        return false;
    }
    if(num_sectors > dev->capacity_sectors - sector)
    {
        return false;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_out_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint32_t flags, uint64_t sector,
        uint64_t rlen, uint64_t wlen, bool legacy, bool fua)
{
    uint64_t data_len = rlen - 16u;
    if((data_len % 512u) != 0 || wlen != 1)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint32_t status = HS_COMMON_VIRTIO_BLK_S_OK;
    if(!virtio_blk_check_data_limits(dev, chain, false, 16, data_len, &status))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                status, false);
    }
    if(dev->config.read_only)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    if(data_len == 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_OK, false);
    }
    uint64_t nsectors = data_len / 512u;
    if(!virtio_blk_range_valid(dev, sector, nsectors))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    uint32_t zone_action = VIRTIO_BLK_ZONE_ACTION_NONE;
    uint32_t zone_idx = 0;
    uint32_t zone_new_state = 0;
    uint64_t zone_new_wp = 0;
    int32_t open_delta = 0;
    int32_t active_delta = 0;
    bool zoned_neg = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_ZONED);
    if(zoned_neg && dev->zone_count > 0 && dev->config.zone_sectors != 0)
    {
        uint64_t end = sector + nsectors;
        uint64_t start_idx64 = sector / dev->config.zone_sectors;
        uint64_t end_idx64 = (end - 1u) / dev->config.zone_sectors;
        if(end_idx64 >= dev->zone_count)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
        }
        bool any_seq = false;
        for(uint64_t z = start_idx64; z <= end_idx64; z++)
        {
            const hs_common_virtio_blk_zone_t *zz = &dev->zones[z];
            if(zz->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE ||
               zz->z_state == HS_COMMON_VIRTIO_BLK_ZS_RDONLY)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            if(virtio_blk_zone_seq(zz))
            {
                any_seq = true;
            }
        }
        if(start_idx64 != end_idx64 && any_seq)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
        }
        const hs_common_virtio_blk_zone_t *z = &dev->zones[start_idx64];
        if(virtio_blk_zone_seq(z))
        {
            if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            uint64_t cap_end = z->z_start + z->z_cap;
            if(end > cap_end)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            uint32_t gran = dev->config.write_granularity;
            if(gran == 0 || (data_len % gran) != 0 ||
               ((sector * 512u) % gran) != 0 ||
               ((end * 512u) % gran) != 0)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP, false);
            }
            if(z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWR && sector != z->z_wp)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP, false);
            }
            uint8_t old_state = z->z_state;
            int32_t acq_open = 0;
            int32_t acq_active = 0;
            if(old_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY)
            {
                acq_open = 1;
                acq_active = 1;
            }
            else if(old_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
            {
                acq_open = 1;
            }
            uint32_t rs = virtio_blk_zone_check_resources(dev, acq_open, acq_active);
            if(rs != HS_COMMON_VIRTIO_BLK_S_OK)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        rs, false);
            }
            uint8_t new_state = old_state;
            uint64_t new_wp = z->z_wp;
            if(old_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY ||
               old_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_IOPEN;
            }
            if(z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWR)
            {
                new_wp = end;
            }
            else
            {
                if(sector == z->z_wp)
                {
                    new_wp = end;
                }
            }
            if(end >= cap_end || new_wp >= cap_end)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_FULL;
            }
            int32_t orig_open = 0, orig_active = 0, fin_open = 0, fin_active = 0;
            virtio_blk_zone_contrib(old_state, &orig_open, &orig_active);
            virtio_blk_zone_contrib(new_state, &fin_open, &fin_active);
            open_delta = fin_open - orig_open;
            active_delta = fin_active - orig_active;
            zone_action = VIRTIO_BLK_ZONE_ACTION_WRITE;
            zone_idx = (uint32_t)start_idx64;
            zone_new_state = new_state;
            zone_new_wp = new_wp;
        }
    }
    hs_common_virtio_blk_slot_t *slot = virtio_blk_alloc_slot(dev, pool_index);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_blk_slot_reset(slot);
    slot->state = VIRTIO_BLK_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_blk_next_token_locked(dev);
    slot->queue_index = qidx;
    slot->pool_index = pool_index;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->cmd_type = HS_COMMON_VIRTIO_BLK_T_OUT;
    slot->req_flags = flags;
    slot->sector = sector;
    slot->data_len = data_len;
    slot->data_offset = 16;
    slot->zone_action = zone_action;
    slot->zone_idx = zone_idx;
    slot->zone_new_state = zone_new_state;
    slot->zone_new_wp = zone_new_wp;
    slot->open_delta = open_delta;
    slot->active_delta = active_delta;
    slot->writeback_snapshot = dev->writeback;
    bool neg_flush = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_FLUSH);
    bool neg_wce = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE);
    bool neg_out_fua = virtio_blk_neg_locked(dev,
            HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA);
    bool offered_flush = hs_common_virtio_feature_test(&dev->base.host_features,
            HS_COMMON_VIRTIO_BLK_F_FLUSH) != 0;
    bool stable = (offered_flush && !neg_wce && !neg_flush) ||
                  (neg_wce && dev->writeback == 0) ||
                  (neg_out_fua && fua);
    slot->stable = stable ? 1u : 0u;
    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = HS_COMMON_VIRTIO_BLK_T_OUT;
    view.flags = flags;
    view.sector = sector;
    view.data_len = data_len;
    view.data_offset = 16;
    view.stable = slot->stable;
    view.writeback_snapshot = dev->writeback;
    view.fua = fua ? 1u : 0u;
    view.legacy = legacy ? 1u : 0u;
    return virtio_blk_submit_slot_locked(dev, slot, &view);
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_in_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint32_t flags, uint64_t sector,
        uint64_t rlen, uint64_t wlen, bool legacy)
{
    (void)rlen;
    (void)flags;
    uint64_t data_len = wlen - 1u;
    if((data_len % 512u) != 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint32_t status = HS_COMMON_VIRTIO_BLK_S_OK;
    if(!virtio_blk_check_data_limits(dev, chain, true, 0, data_len, &status))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                status, false);
    }
    if(data_len == 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_OK, false);
    }
    uint64_t nsectors = data_len / 512u;
    if(!virtio_blk_range_valid(dev, sector, nsectors))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    uint32_t plan_count = 1;
    uint64_t range_sector = sector;
    uint32_t range_len = (uint32_t)data_len;
    uint32_t range_offset = 0;
    bool zoned_neg = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_ZONED);
    if(zoned_neg && dev->zone_count > 0 && dev->config.zone_sectors != 0)
    {
        uint64_t end = sector + nsectors;
        uint64_t start_idx64 = sector / dev->config.zone_sectors;
        uint64_t end_idx64 = (end - 1u) / dev->config.zone_sectors;
        if(end_idx64 >= dev->zone_count)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_IOERR, false);
        }
        bool any_seq = false;
        for(uint64_t z = start_idx64; z <= end_idx64; z++)
        {
            const hs_common_virtio_blk_zone_t *zz = &dev->zones[z];
            if(zz->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            if(virtio_blk_zone_seq(zz))
            {
                any_seq = true;
            }
        }
        if(start_idx64 != end_idx64 && any_seq)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
        }
        const hs_common_virtio_blk_zone_t *z = &dev->zones[start_idx64];
        if(virtio_blk_zone_seq(z))
        {
            uint64_t wp = z->z_wp;
            if(wp > z->z_start + z->z_cap)
            {
                wp = z->z_start + z->z_cap;
            }
            uint64_t wstart = sector > z->z_start ? sector : z->z_start;
            uint64_t wend = end < wp ? end : wp;
            if(wend > wstart)
            {
                plan_count = 1;
                range_sector = wstart;
                range_len = (uint32_t)((wend - wstart) * 512u);
                range_offset = (uint32_t)((wstart - sector) * 512u);
                if(range_len < data_len)
                {
                    hs_common_virtio_error_t err = virtio_blk_zero_writable_locked(
                            dev, chain, 0, (uint32_t)data_len);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        return err;
                    }
                }
            }
            else
            {
                plan_count = 0;
                hs_common_virtio_error_t err = virtio_blk_zero_writable_locked(
                        dev, chain, 0, (uint32_t)data_len);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
            }
        }
    }
    if(plan_count == 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_OK, false);
    }
    hs_common_virtio_blk_slot_t *slot = virtio_blk_alloc_slot(dev, pool_index);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_blk_slot_reset(slot);
    slot->state = VIRTIO_BLK_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_blk_next_token_locked(dev);
    slot->queue_index = qidx;
    slot->pool_index = pool_index;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->cmd_type = HS_COMMON_VIRTIO_BLK_T_IN;
    slot->sector = sector;
    slot->data_len = data_len;
    slot->data_offset = 0;
    slot->plan_count = plan_count;
    slot->plan_index = 0;
    slot->range_sector = range_sector;
    slot->range_len = range_len;
    slot->range_offset = range_offset;
    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = HS_COMMON_VIRTIO_BLK_T_IN;
    view.sector = sector;
    view.data_len = data_len;
    view.data_offset = 0;
    view.read_plan_index = 0;
    view.read_plan_count = plan_count;
    view.read_range_sector = range_sector;
    view.read_range_len = range_len;
    view.read_range_offset = range_offset;
    view.legacy = legacy ? 1u : 0u;
    return virtio_blk_submit_slot_locked(dev, slot, &view);
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_flush_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint64_t sector, uint64_t wlen,
        bool legacy, uint32_t type)
{
    if(wlen != 1)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    hs_common_virtio_blk_slot_t *slot = virtio_blk_alloc_slot(dev, pool_index);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_blk_slot_reset(slot);
    slot->state = VIRTIO_BLK_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_blk_next_token_locked(dev);
    slot->queue_index = qidx;
    slot->pool_index = pool_index;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->cmd_type = type;
    slot->sector = sector;
    slot->stable = 1;
    slot->writeback_snapshot = dev->writeback;
    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = type;
    view.sector = sector;
    view.stable = 1;
    view.writeback_snapshot = dev->writeback;
    view.legacy = legacy ? 1u : 0u;
    return virtio_blk_submit_slot_locked(dev, slot, &view);
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_get_id_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint64_t wlen)
{
    if(wlen != 21)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint8_t buf[20];
    memcpy(buf, dev->config.id, 20);
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
            &dev->base.mem, 0, buf, sizeof(buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint8_t st = HS_COMMON_VIRTIO_BLK_S_OK;
    err = hs_common_virtio_chain_write(chain, &dev->base.mem, 20, &st, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_blk_complete_chain_locked(dev, qidx, chain, 21, true);
}

static uint16_t hs_common_virtio_blk_clamp_lifetime(uint16_t v, uint16_t max_valid)
{
    return v <= max_valid ? v : 0;
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_get_lifetime_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint64_t wlen, bool legacy)
{
    if(wlen != 7)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint16_t pre = 0, typ_a = 0, typ_b = 0;
    if(dev->backend_copy.get_lifetime != NULL)
    {
        dev->backend_copy.get_lifetime(dev, &pre, &typ_a, &typ_b);
    }
    pre = hs_common_virtio_blk_clamp_lifetime(pre, 3);
    typ_a = hs_common_virtio_blk_clamp_lifetime(typ_a, 11);
    typ_b = hs_common_virtio_blk_clamp_lifetime(typ_b, 11);
    uint8_t buf[6];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u16(buf + 0, pre, legacy);
    hs_common_virtio_encode_u16(buf + 2, typ_a, legacy);
    hs_common_virtio_encode_u16(buf + 4, typ_b, legacy);
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
            &dev->base.mem, 0, buf, sizeof(buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint8_t st = HS_COMMON_VIRTIO_BLK_S_OK;
    err = hs_common_virtio_chain_write(chain, &dev->base.mem, 6, &st, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_blk_complete_chain_locked(dev, qidx, chain, 7, true);
}

typedef struct
{
    bool valid;
    bool unmap;
    uint32_t count;
    uint64_t data_len;
} virtio_blk_seg_summary_t;

static hs_common_virtio_error_t hs_common_virtio_blk_parse_segment_cmds_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain,
        uint32_t type, uint64_t rlen, uint64_t wlen, bool legacy,
        virtio_blk_seg_summary_t *summary, bool *completed)
{
    memset(summary, 0, sizeof(*summary));
    if(completed != NULL)
    {
        *completed = false;
    }
    uint64_t data_len = rlen - 16u;
    if(wlen != 1 || data_len < 16 || (data_len % 16u) != 0)
    {
        if(completed != NULL) { *completed = true; }
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint32_t count = (uint32_t)(data_len / 16u);
    /* 步骤 4：仅校验段 flags（先于步骤 6 RO 与步骤 7 段限额）。 */
    for(uint32_t i = 0; i < count; i++)
    {
        uint8_t seg[16];
        hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
                &dev->base.mem, 16u + (uint64_t)i * 16u, seg, sizeof(seg), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t raw_flags = hs_common_virtio_decode_u32(seg + 12, legacy);
        bool unmap = (raw_flags & 1u) != 0;
        uint32_t reserved = raw_flags >> 1;
        if(type == HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES)
        {
            if(reserved != 0)
            {
                if(completed != NULL) { *completed = true; }
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
            }
        }
        else if(raw_flags != 0)
        {
            if(completed != NULL) { *completed = true; }
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
        if(i == 0)
        {
            summary->unmap = unmap;
        }
    }
    summary->valid = true;
    summary->count = count;
    summary->data_len = data_len;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_blk_handle_segment_cmd_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint32_t type, uint64_t rlen,
        uint64_t wlen, bool legacy, uint64_t sector_unused)
{
    (void)sector_unused;
    virtio_blk_seg_summary_t summary;
    bool completed = false;
    hs_common_virtio_error_t err = hs_common_virtio_blk_parse_segment_cmds_locked(dev, qidx,
            chain, type, rlen, wlen, legacy, &summary, &completed);
    if(completed || err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!summary.valid)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    /* 步骤 6：RO 检查（flags 非法已优先 UNSUPP；写类命令返回 IOERR，不调用后端）。 */
    if(dev->config.read_only)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    /* 步骤 7：段数/每段 sectors 限额（UNSUPP） */
    if(type == HS_COMMON_VIRTIO_BLK_T_DISCARD)
    {
        if(summary.count > c->max_discard_seg)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
    }
    else if(type == HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES)
    {
        if(summary.count > c->max_write_zeroes_seg)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
    }
    else
    {
        if(summary.count > c->max_secure_erase_seg)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
    }
    for(uint32_t i = 0; i < summary.count; i++)
    {
        uint8_t seg[16];
        err = hs_common_virtio_chain_read(chain, &dev->base.mem,
                16u + (uint64_t)i * 16u, seg, sizeof(seg), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t num = hs_common_virtio_decode_u32(seg + 8, legacy);
        if(type == HS_COMMON_VIRTIO_BLK_T_DISCARD && num > c->max_discard_sectors)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
        if(type == HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES &&
           num > c->max_write_zeroes_sectors)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
        if(type == HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE &&
           num > c->max_secure_erase_sectors)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, false);
        }
    }
    uint32_t dstatus = HS_COMMON_VIRTIO_BLK_S_OK;
    if(!virtio_blk_check_data_limits(dev, chain, false, 16, summary.data_len,
            &dstatus))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                dstatus, false);
    }
    bool zoned_neg = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_ZONED);
    for(uint32_t i = 0; i < summary.count; i++)
    {
        uint8_t seg[16];
        err = hs_common_virtio_chain_read(chain, &dev->base.mem,
                16u + (uint64_t)i * 16u, seg, sizeof(seg), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint64_t sector = hs_common_virtio_decode_u64(seg, legacy);
        uint32_t num = hs_common_virtio_decode_u32(seg + 8, legacy);
        if(num == 0)
        {
            continue;
        }
        if(type == HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE && zoned_neg)
        {
            if(c->zone_sectors == 0 || (sector % c->zone_sectors) != 0 ||
               (num % c->zone_sectors) != 0)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            if(sector > dev->capacity_sectors ||
               (uint64_t)num > dev->capacity_sectors - sector)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            uint64_t first = sector / c->zone_sectors;
            uint64_t zcnt = (uint64_t)num / c->zone_sectors;
            if(first >= dev->zone_count || zcnt > (uint64_t)dev->zone_count - first)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
            }
            for(uint64_t z = first; z < first + zcnt; z++)
            {
                const hs_common_virtio_blk_zone_t *zz = &dev->zones[z];
                if(zz->z_cap < c->zone_sectors ||
                   zz->z_type == HS_COMMON_VIRTIO_BLK_ZT_CONV ||
                   zz->z_state == HS_COMMON_VIRTIO_BLK_ZS_RDONLY ||
                   zz->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE)
                {
                    return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
                }
            }
        }
        else if(!virtio_blk_range_valid(dev, sector, num))
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_IOERR, false);
        }
    }
    hs_common_virtio_blk_slot_t *slot = virtio_blk_alloc_slot(dev, pool_index);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_blk_slot_reset(slot);
    slot->state = VIRTIO_BLK_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_blk_next_token_locked(dev);
    slot->queue_index = qidx;
    slot->pool_index = pool_index;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->cmd_type = type;
    slot->data_len = summary.data_len;
    slot->data_offset = 16;
    slot->segment_count = summary.count;
    slot->writeback_snapshot = dev->writeback;
    if(type == HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE && zoned_neg)
    {
        slot->zone_action = VIRTIO_BLK_ZONE_ACTION_SECURE_ERASE;
    }
    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = type;
    view.data_len = summary.data_len;
    view.data_offset = 16;
    view.segment_count = summary.count;
    view.unmap = summary.unmap ? 1u : 0u;
    view.writeback_snapshot = dev->writeback;
    view.legacy = legacy ? 1u : 0u;
    return virtio_blk_submit_slot_locked(dev, slot, &view);
}

hs_common_virtio_error_t virtio_blk_handle_chain_locked(hs_common_virtio_blk_t *dev,
        uint32_t qidx, uint32_t pool_index, const hs_common_virtio_chain_t *chain)
{
    uint64_t rlen = chain->readable_len;
    uint64_t wlen = chain->writable_len;
    if(rlen < 16 || wlen < 1)
    {
        return virtio_blk_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    if(rlen > 0xffffffffULL || wlen > 0xffffffffULL)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint8_t hdr[16];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t type = hs_common_virtio_decode_u32(hdr, legacy);
    uint32_t flags = hs_common_virtio_decode_u32(hdr + 4, legacy);
    uint64_t sector = hs_common_virtio_decode_u64(hdr + 8, legacy);
    if(legacy)
    {
        type &= 0x7fffffffu;
        if(type == HS_COMMON_VIRTIO_BLK_T_FLUSH_OUT)
        {
            type = HS_COMMON_VIRTIO_BLK_T_FLUSH;
        }
    }
    bool zoned_type = (type == HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_REPORT ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_RESET ||
                       type == HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL);
    bool zoned_neg = virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_ZONED);
    switch(type)
    {
    case HS_COMMON_VIRTIO_BLK_T_IN:
    case HS_COMMON_VIRTIO_BLK_T_OUT:
    case HS_COMMON_VIRTIO_BLK_T_FLUSH:
    case HS_COMMON_VIRTIO_BLK_T_GET_ID:
        break;
    case HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME:
        if(!virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_LIFETIME))
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
        break;
    case HS_COMMON_VIRTIO_BLK_T_DISCARD:
        if(!virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_DISCARD))
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
        break;
    case HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES:
        if(!virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_WRITE_ZEROES))
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
        break;
    case HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE:
        if(!virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_SECURE_ERASE))
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
        break;
    default:
        if(!zoned_type)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
        break;
    }
    if(zoned_type && !zoned_neg)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
    }
    if(type == HS_COMMON_VIRTIO_BLK_T_FLUSH &&
       !virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_FLUSH))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
    }
    if(type == HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND &&
       dev->config.max_append_sectors == 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
    }
    bool fua = false;
    if(virtio_blk_neg_locked(dev, HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS))
    {
        if(type == HS_COMMON_VIRTIO_BLK_T_OUT)
        {
            if((flags & ~1u) != 0)
            {
                return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                        HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
            }
            if((flags & 1u) != 0)
            {
                if(!virtio_blk_neg_locked(dev,
                        HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA))
                {
                    return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                            HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
                }
                fua = true;
            }
        }
        else if(flags != 0)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
        }
    }
    switch(type)
    {
    case HS_COMMON_VIRTIO_BLK_T_IN:
        return hs_common_virtio_blk_handle_in_locked(dev, qidx, pool_index, chain, flags,
                sector, rlen, wlen, legacy);
    case HS_COMMON_VIRTIO_BLK_T_OUT:
        return hs_common_virtio_blk_handle_out_locked(dev, qidx, pool_index, chain, flags,
                sector, rlen, wlen, legacy, fua);
    case HS_COMMON_VIRTIO_BLK_T_FLUSH:
        return hs_common_virtio_blk_handle_flush_locked(dev, qidx, pool_index, chain,
                sector, wlen, legacy, HS_COMMON_VIRTIO_BLK_T_FLUSH);
    case HS_COMMON_VIRTIO_BLK_T_GET_ID:
        return hs_common_virtio_blk_handle_get_id_locked(dev, qidx, chain, wlen);
    case HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME:
        return hs_common_virtio_blk_handle_get_lifetime_locked(dev, qidx, chain, wlen, legacy);
    case HS_COMMON_VIRTIO_BLK_T_DISCARD:
    case HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES:
    case HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE:
        return hs_common_virtio_blk_handle_segment_cmd_locked(dev, qidx, pool_index, chain,
                type, rlen, wlen, legacy, sector);
    case HS_COMMON_VIRTIO_BLK_T_ZONE_REPORT:
        return virtio_blk_handle_zone_report_locked(dev, qidx, chain, sector,
                wlen, legacy);
    case HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_RESET:
    case HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL:
        return virtio_blk_handle_zone_mgmt_locked(dev, qidx, pool_index, chain,
                type, sector, wlen, legacy);
    case HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND:
        return virtio_blk_handle_append_locked(dev, qidx, pool_index, chain,
                sector, rlen, wlen, legacy);
    default:
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_UNSUPP, true);
    }
}


void hs_common_virtio_blk_discard_write_zeroes_init(
        hs_common_virtio_blk_discard_write_zeroes_t *seg)
{
    if(seg == NULL)
    {
        return;
    }
    memset(seg, 0, sizeof(*seg));
}

void hs_common_virtio_blk_discard_write_zeroes_set(
        hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t sector, uint32_t num_sectors, bool unmap)
{
    if(seg == NULL)
    {
        return;
    }
    seg->sector = sector;
    seg->num_sectors = num_sectors;
    seg->flags.unmap = unmap ? 1u : 0u;
    seg->flags.reserved = 0u;
}

void hs_common_virtio_blk_discard_write_zeroes_get(
        const hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t *sector, uint32_t *num_sectors, bool *unmap)
{
    if(sector != NULL)
    {
        *sector = seg != NULL ? seg->sector : 0u;
    }
    if(num_sectors != NULL)
    {
        *num_sectors = seg != NULL ? seg->num_sectors : 0u;
    }
    if(unmap != NULL)
    {
        *unmap = seg != NULL ? (seg->flags.unmap != 0) : false;
    }
}

void hs_common_virtio_blk_zone_init(hs_common_virtio_blk_zone_t *zone)
{
    if(zone == NULL)
    {
        return;
    }
    memset(zone, 0, sizeof(*zone));
}

void hs_common_virtio_blk_zone_set(hs_common_virtio_blk_zone_t *zone,
        uint64_t z_cap, uint64_t z_start, uint64_t z_wp,
        uint8_t z_type, uint8_t z_state)
{
    if(zone == NULL)
    {
        return;
    }
    zone->z_cap = z_cap;
    zone->z_start = z_start;
    zone->z_wp = z_wp;
    zone->z_type = z_type;
    zone->z_state = z_state;
    zone->reserved = 0u;
}

void hs_common_virtio_blk_zone_get(const hs_common_virtio_blk_zone_t *zone,
        uint64_t *z_cap, uint64_t *z_start, uint64_t *z_wp,
        uint8_t *z_type, uint8_t *z_state)
{
    if(z_cap != NULL)
    {
        *z_cap = zone != NULL ? zone->z_cap : 0u;
    }
    if(z_start != NULL)
    {
        *z_start = zone != NULL ? zone->z_start : 0u;
    }
    if(z_wp != NULL)
    {
        *z_wp = zone != NULL ? zone->z_wp : 0u;
    }
    if(z_type != NULL)
    {
        *z_type = zone != NULL ? zone->z_type : 0u;
    }
    if(z_state != NULL)
    {
        *z_state = zone != NULL ? zone->z_state : 0u;
    }
}

void hs_common_virtio_blk_req_view_init(hs_common_virtio_blk_req_view_t *view)
{
    if(view == NULL)
    {
        return;
    }
    memset(view, 0, sizeof(*view));
}

void hs_common_virtio_blk_req_view_set_request(hs_common_virtio_blk_req_view_t *view,
        uint32_t type, uint32_t flags, uint64_t sector, uint64_t data_len,
        uint32_t fua, uint32_t unmap, uint32_t legacy)
{
    if(view == NULL)
    {
        return;
    }
    view->type = type;
    view->flags = flags;
    view->sector = sector;
    view->data_len = data_len;
    view->fua = fua;
    view->unmap = unmap;
    view->legacy = legacy;
}

void hs_common_virtio_blk_req_view_get_request(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *type, uint32_t *flags, uint64_t *sector, uint64_t *data_len,
        uint32_t *fua, uint32_t *unmap, uint32_t *legacy)
{
    if(type != NULL) *type = view != NULL ? view->type : 0u;
    if(flags != NULL) *flags = view != NULL ? view->flags : 0u;
    if(sector != NULL) *sector = view != NULL ? view->sector : 0u;
    if(data_len != NULL) *data_len = view != NULL ? view->data_len : 0u;
    if(fua != NULL) *fua = view != NULL ? view->fua : 0u;
    if(unmap != NULL) *unmap = view != NULL ? view->unmap : 0u;
    if(legacy != NULL) *legacy = view != NULL ? view->legacy : 0u;
}

void hs_common_virtio_blk_req_view_set_layout(hs_common_virtio_blk_req_view_t *view,
        uint32_t data_offset, uint32_t segment_count, uint32_t data_offset_rd)
{
    if(view == NULL)
    {
        return;
    }
    view->data_offset = data_offset;
    view->segment_count = segment_count;
    view->data_offset_rd = data_offset_rd;
}

void hs_common_virtio_blk_req_view_get_layout(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *data_offset, uint32_t *segment_count, uint32_t *data_offset_rd)
{
    if(data_offset != NULL) *data_offset = view != NULL ? view->data_offset : 0u;
    if(segment_count != NULL) *segment_count = view != NULL ? view->segment_count : 0u;
    if(data_offset_rd != NULL) *data_offset_rd = view != NULL ? view->data_offset_rd : 0u;
}

void hs_common_virtio_blk_req_view_set_stability(hs_common_virtio_blk_req_view_t *view,
        uint32_t stable, uint32_t writeback_snapshot)
{
    if(view == NULL)
    {
        return;
    }
    view->stable = stable;
    view->writeback_snapshot = writeback_snapshot;
}

void hs_common_virtio_blk_req_view_get_stability(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *stable, uint32_t *writeback_snapshot)
{
    if(stable != NULL) *stable = view != NULL ? view->stable : 0u;
    if(writeback_snapshot != NULL)
    {
        *writeback_snapshot = view != NULL ? view->writeback_snapshot : 0u;
    }
}

void hs_common_virtio_blk_req_view_set_read_plan(hs_common_virtio_blk_req_view_t *view,
        uint32_t read_plan_index, uint32_t read_plan_count,
        uint64_t read_range_sector, uint32_t read_range_len,
        uint32_t read_range_offset, uint32_t zone_index)
{
    if(view == NULL)
    {
        return;
    }
    view->read_plan_index = read_plan_index;
    view->read_plan_count = read_plan_count;
    view->read_range_sector = read_range_sector;
    view->read_range_len = read_range_len;
    view->read_range_offset = read_range_offset;
    view->zone_index = zone_index;
}

void hs_common_virtio_blk_req_view_get_read_plan(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *read_plan_index, uint32_t *read_plan_count,
        uint64_t *read_range_sector, uint32_t *read_range_len,
        uint32_t *read_range_offset, uint32_t *zone_index)
{
    if(read_plan_index != NULL)
    {
        *read_plan_index = view != NULL ? view->read_plan_index : 0u;
    }
    if(read_plan_count != NULL)
    {
        *read_plan_count = view != NULL ? view->read_plan_count : 0u;
    }
    if(read_range_sector != NULL)
    {
        *read_range_sector = view != NULL ? view->read_range_sector : 0u;
    }
    if(read_range_len != NULL)
    {
        *read_range_len = view != NULL ? view->read_range_len : 0u;
    }
    if(read_range_offset != NULL)
    {
        *read_range_offset = view != NULL ? view->read_range_offset : 0u;
    }
    if(zone_index != NULL)
    {
        *zone_index = view != NULL ? view->zone_index : 0u;
    }
}
