/***************************************************************
 * Name:      virtio_blk_zoned.c
 * Purpose:   实现virtio-blk zoned状态机与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_blk_internal.h"
#include <string.h>

static bool hs_common_virtio_blk_zone_is_seq(const hs_common_virtio_blk_zone_t *z)
{
    return z != NULL && (z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWR ||
                         z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWP);
}

const hs_common_virtio_blk_zone_t *virtio_blk_zone_find(hs_common_virtio_blk_t *dev,
        uint64_t sector, uint32_t *zone_idx)
{
    if(dev == NULL || dev->config.zone_sectors == 0)
    {
        return NULL;
    }
    uint64_t idx = sector / dev->config.zone_sectors;
    if(idx >= dev->zone_count)
    {
        return NULL;
    }
    if(zone_idx != NULL)
    {
        *zone_idx = (uint32_t)idx;
    }
    return &dev->zones[idx];
}

hs_common_virtio_error_t virtio_blk_zone_check_sector(hs_common_virtio_blk_t *dev,
        uint64_t sector, uint32_t *zone_idx, uint32_t *status)
{
    if(status != NULL)
    {
        *status = HS_COMMON_VIRTIO_BLK_S_OK;
    }
    if(dev == NULL || dev->config.zone_sectors == 0)
    {
        if(status != NULL)
        {
            *status = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
        }
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    uint64_t idx = sector / dev->config.zone_sectors;
    if(idx >= dev->zone_count || sector >= dev->capacity_sectors)
    {
        if(status != NULL)
        {
            *status = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
        }
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(zone_idx != NULL)
    {
        *zone_idx = (uint32_t)idx;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_blk_zone_init_locked(hs_common_virtio_blk_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->zone_count = 0;
    dev->open_zones = 0;
    dev->active_zones = 0;
    memset(dev->zones, 0, sizeof(dev->zones));
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    if(c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_NONE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(c->zoned_model != HS_COMMON_VIRTIO_BLK_Z_HM &&
       c->zoned_model != HS_COMMON_VIRTIO_BLK_Z_HA)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->zone_sectors == 0 || c->write_granularity == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->max_append_sectors > 0)
    {
        if(c->seg_max == 0 || c->size_max == 0 ||
           (uint64_t)c->max_append_sectors >
                   (uint64_t)c->seg_max * (uint64_t)c->size_max)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    else if(c->seg_max == 0 || c->size_max == 0)
    {
        /* max_append_sectors 必须为 0，此处已满足 */
    }
    if(c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM && c->supports_discard != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(c->supports_secure_erase != 0 &&
       (c->secure_erase_sector_alignment % c->zone_sectors) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t nr = 0;
    if(dev->capacity_sectors > 0)
    {
        /* ceil(capacity/zone_sectors)，避免 capacity 接近 UINT64_MAX 时加法回绕 */
        nr = 1u + (dev->capacity_sectors - 1u) / (uint64_t)c->zone_sectors;
    }
    if(nr > HS_COMMON_VIRTIO_BLK_MAX_ZONES)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->zone_count = (uint32_t)nr;
    for(uint32_t i = 0; i < dev->zone_count; i++)
    {
        hs_common_virtio_blk_zone_t *z = &dev->zones[i];
        z->z_start = (uint64_t)i * (uint64_t)c->zone_sectors;
        uint64_t remain = dev->capacity_sectors - z->z_start;
        z->z_cap = remain < c->zone_sectors ? remain : c->zone_sectors;
        uint8_t type;
        if(dev->backend_copy.zone_type != NULL)
        {
            type = dev->backend_copy.zone_type(dev, i);
        }
        else
        {
            type = (c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM) ?
                    HS_COMMON_VIRTIO_BLK_ZT_SWR : HS_COMMON_VIRTIO_BLK_ZT_SWP;
        }
        if(c->zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM)
        {
            if(type != HS_COMMON_VIRTIO_BLK_ZT_CONV &&
               type != HS_COMMON_VIRTIO_BLK_ZT_SWR)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
        else
        {
            if(type != HS_COMMON_VIRTIO_BLK_ZT_CONV &&
               type != HS_COMMON_VIRTIO_BLK_ZT_SWP)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
        z->z_type = type;
        if(type == HS_COMMON_VIRTIO_BLK_ZT_CONV)
        {
            z->z_state = HS_COMMON_VIRTIO_BLK_ZS_NOT_WP;
            z->z_wp = 0;
        }
        else
        {
            z->z_state = HS_COMMON_VIRTIO_BLK_ZS_EMPTY;
            z->z_wp = z->z_start;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_blk_zone_check_resources(hs_common_virtio_blk_t *dev,
        int32_t open_delta, int32_t active_delta)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
    }
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    int64_t new_open = (int64_t)dev->open_zones + (int64_t)open_delta;
    int64_t new_active = (int64_t)dev->active_zones + (int64_t)active_delta;
    bool active_exceed = c->max_active_zones != 0 &&
            new_active > (int64_t)c->max_active_zones;
    bool open_exceed = c->max_open_zones != 0 &&
            new_open > (int64_t)c->max_open_zones;
    if(active_exceed)
    {
        return HS_COMMON_VIRTIO_BLK_S_ZONE_ACTIVE_RESOURCE;
    }
    if(open_exceed)
    {
        return HS_COMMON_VIRTIO_BLK_S_ZONE_OPEN_RESOURCE;
    }
    return HS_COMMON_VIRTIO_BLK_S_OK;
}

static void hs_common_virtio_blk_zone_reset_one(hs_common_virtio_blk_t *dev, uint32_t idx)
{
    hs_common_virtio_blk_zone_t *z = &dev->zones[idx];
    if(z->z_type == HS_COMMON_VIRTIO_BLK_ZT_CONV ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_RDONLY ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE)
    {
        return;
    }
    if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
    {
        if(dev->open_zones > 0)
        {
            dev->open_zones--;
        }
        if(dev->active_zones > 0)
        {
            dev->active_zones--;
        }
    }
    else if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
    {
        if(dev->active_zones > 0)
        {
            dev->active_zones--;
        }
    }
    z->z_state = HS_COMMON_VIRTIO_BLK_ZS_EMPTY;
    z->z_wp = z->z_start;
}

void virtio_blk_zone_apply_slot_success(hs_common_virtio_blk_t *dev,
        hs_common_virtio_blk_slot_t *slot)
{
    if(dev == NULL || slot == NULL)
    {
        return;
    }
    uint32_t action = slot->zone_action;
    uint32_t idx = slot->zone_idx;
    if(action == VIRTIO_BLK_ZONE_ACTION_NONE)
    {
        return;
    }
    if(action == VIRTIO_BLK_ZONE_ACTION_RESET_ALL)
    {
        for(uint32_t i = 0; i < dev->zone_count; i++)
        {
            hs_common_virtio_blk_zone_t *z = &dev->zones[i];
            if(!hs_common_virtio_blk_zone_is_seq(z))
            {
                continue;
            }
            if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_RDONLY ||
               z->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE)
            {
                continue;
            }
            if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
               z->z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN ||
               z->z_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED ||
               z->z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL)
            {
                z->z_state = HS_COMMON_VIRTIO_BLK_ZS_EMPTY;
                z->z_wp = z->z_start;
            }
        }
        dev->open_zones = 0;
        dev->active_zones = 0;
        return;
    }
    if(action == VIRTIO_BLK_ZONE_ACTION_SECURE_ERASE)
    {
        uint32_t count = slot->segment_count;
        for(uint32_t i = 0; i < count; i++)
        {
            uint8_t seg_buf[16];
            uint64_t off = (uint64_t)slot->data_offset + (uint64_t)i * 16u;
            if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem,
                    off, seg_buf, sizeof(seg_buf), NULL) != HS_COMMON_VIRTIO_OK)
            {
                break;
            }
            uint64_t sector = hs_common_virtio_decode_u64(seg_buf, slot->legacy != 0);
            uint32_t num = hs_common_virtio_decode_u32(seg_buf + 8, slot->legacy != 0);
            if(num == 0 || dev->config.zone_sectors == 0)
            {
                continue;
            }
            uint64_t first = sector / dev->config.zone_sectors;
            uint64_t zones = ((uint64_t)num + dev->config.zone_sectors - 1u) /
                             dev->config.zone_sectors;
            for(uint64_t z = first; z < first + zones && z < dev->zone_count; z++)
            {
                hs_common_virtio_blk_zone_reset_one(dev, (uint32_t)z);
            }
        }
        return;
    }
    if(idx >= dev->zone_count)
    {
        return;
    }
    hs_common_virtio_blk_zone_t *z = &dev->zones[idx];
    if(action == VIRTIO_BLK_ZONE_ACTION_RESET)
    {
        hs_common_virtio_blk_zone_reset_one(dev, idx);
        return;
    }
    if(action == VIRTIO_BLK_ZONE_ACTION_WRITE ||
       action == VIRTIO_BLK_ZONE_ACTION_APPEND)
    {
        z->z_state = (uint8_t)slot->zone_new_state;
        z->z_wp = slot->zone_new_wp;
        dev->open_zones = (uint32_t)((int32_t)dev->open_zones + slot->open_delta);
        dev->active_zones = (uint32_t)((int32_t)dev->active_zones + slot->active_delta);
    }
}

void virtio_blk_zone_contrib(uint8_t state, int32_t *open, int32_t *active)
{
    *open = 0;
    *active = 0;
    if(state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
       state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
    {
        *open = 1;
        *active = 1;
    }
    else if(state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
    {
        *active = 1;
    }
}

bool virtio_blk_zone_seq(const hs_common_virtio_blk_zone_t *z)
{
    return z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWR ||
           z->z_type == HS_COMMON_VIRTIO_BLK_ZT_SWP;
}


void virtio_blk_zone_direct_apply(hs_common_virtio_blk_t *dev, uint32_t idx,
        uint32_t new_state, uint64_t new_wp, int32_t open_delta, int32_t active_delta)
{
    if(idx >= dev->zone_count)
    {
        return;
    }
    dev->zones[idx].z_state = (uint8_t)new_state;
    if(new_wp != 0 || new_state != HS_COMMON_VIRTIO_BLK_ZS_NOT_WP)
    {
        dev->zones[idx].z_wp = new_wp;
    }
    dev->open_zones = (uint32_t)((int32_t)dev->open_zones + open_delta);
    dev->active_zones = (uint32_t)((int32_t)dev->active_zones + active_delta);
}

hs_common_virtio_error_t virtio_blk_handle_zone_report_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, const hs_common_virtio_chain_t *chain,
        uint64_t sector, uint64_t wlen, bool legacy)
{
    if(wlen < 65 || wlen > 0xffffffffULL)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint32_t w = (uint32_t)wlen;
    hs_common_virtio_error_t err = virtio_blk_zero_writable_locked(dev, chain, 0, w);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t status = HS_COMMON_VIRTIO_BLK_S_OK;
    if(sector >= dev->capacity_sectors)
    {
        status = HS_COMMON_VIRTIO_BLK_S_IOERR;
    }
    else if(dev->config.zone_sectors == 0 || dev->zone_count == 0)
    {
        status = HS_COMMON_VIRTIO_BLK_S_IOERR;
    }
    else
    {
        uint64_t start = sector / dev->config.zone_sectors;
        uint32_t data_len = w - 1u;
        uint32_t desc_cap = (data_len - 64u) / 64u;
        uint32_t avail = start < dev->zone_count ?
                (uint32_t)(dev->zone_count - start) : 0u;
        uint32_t nr = desc_cap < avail ? desc_cap : avail;
        uint8_t hdr[8];
        hs_common_virtio_encode_u64(hdr, nr, legacy);
        err = hs_common_virtio_chain_write(chain, &dev->base.mem, 0, hdr, 8, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        for(uint32_t k = 0; k < nr; k++)
        {
            const hs_common_virtio_blk_zone_t *z = &dev->zones[start + k];
            uint8_t desc[64];
            memset(desc, 0, sizeof(desc));
            hs_common_virtio_encode_u64(desc + 0, z->z_cap, legacy);
            hs_common_virtio_encode_u64(desc + 8, z->z_start, legacy);
            uint64_t wp = z->z_type == HS_COMMON_VIRTIO_BLK_ZT_CONV ? 0 : z->z_wp;
            hs_common_virtio_encode_u64(desc + 16, wp, legacy);
            desc[24] = z->z_type;
            desc[25] = z->z_state;
            err = hs_common_virtio_chain_write(chain, &dev->base.mem,
                    64u + (uint64_t)k * 64u, desc, sizeof(desc), NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    uint8_t st = (uint8_t)status;
    err = hs_common_virtio_chain_write(chain, &dev->base.mem, w - 1u, &st, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_blk_complete_chain_locked(dev, qidx, chain, w, true);
}

hs_common_virtio_error_t virtio_blk_handle_zone_mgmt_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint32_t type, uint64_t sector,
        uint64_t wlen, bool legacy)
{
    if(wlen != 1)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    if(dev->config.read_only)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    if(type == HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL)
    {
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
        slot->zone_action = VIRTIO_BLK_ZONE_ACTION_RESET_ALL;
        hs_common_virtio_blk_req_view_t view;
        memset(&view, 0, sizeof(view));
        view.type = type;
        view.legacy = legacy ? 1u : 0u;
        return virtio_blk_submit_slot_locked(dev, slot, &view);
    }
    if(dev->config.zone_sectors == 0 ||
       (sector % dev->config.zone_sectors) != 0 ||
       sector >= dev->capacity_sectors)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    uint32_t idx = (uint32_t)(sector / dev->config.zone_sectors);
    if(idx >= dev->zone_count)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    hs_common_virtio_blk_zone_t *z = &dev->zones[idx];
    uint8_t st = z->z_state;
    if(type == HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN ||
       type == HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE ||
       type == HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH)
    {
        if(z->z_type == HS_COMMON_VIRTIO_BLK_ZT_CONV ||
           st == HS_COMMON_VIRTIO_BLK_ZS_RDONLY ||
           st == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE)
        {
            return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                    HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
        }
        uint8_t new_state = st;
        int32_t o_delta = 0, a_delta = 0;
        uint32_t result = HS_COMMON_VIRTIO_BLK_S_OK;
        if(type == HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN)
        {
            if(st == HS_COMMON_VIRTIO_BLK_ZS_FULL)
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_EMPTY)
            {
                o_delta = 1;
                a_delta = 1;
                result = virtio_blk_zone_check_resources(dev, o_delta, a_delta);
                new_state = HS_COMMON_VIRTIO_BLK_ZS_EOPEN;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
            {
                o_delta = 1;
                result = virtio_blk_zone_check_resources(dev, o_delta, 0);
                new_state = HS_COMMON_VIRTIO_BLK_ZS_EOPEN;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_IOPEN)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_EOPEN;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_EOPEN;
            }
            else
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
        }
        else if(type == HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE)
        {
            if(st == HS_COMMON_VIRTIO_BLK_ZS_EMPTY ||
               st == HS_COMMON_VIRTIO_BLK_ZS_FULL)
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_IOPEN)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_CLOSED;
                o_delta = -1;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
            {
                o_delta = -1;
                if(z->z_wp == z->z_start)
                {
                    new_state = HS_COMMON_VIRTIO_BLK_ZS_EMPTY;
                    a_delta = -1;
                }
                else
                {
                    new_state = HS_COMMON_VIRTIO_BLK_ZS_CLOSED;
                }
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_CLOSED;
            }
            else
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
        }
        else
        {
            if(st == HS_COMMON_VIRTIO_BLK_ZS_EMPTY)
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_FULL)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_FULL;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_FULL;
                a_delta = -1;
            }
            else if(st == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
                    st == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
            {
                new_state = HS_COMMON_VIRTIO_BLK_ZS_FULL;
                o_delta = -1;
                a_delta = -1;
            }
            else
            {
                result = HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD;
            }
        }
        if(result == HS_COMMON_VIRTIO_BLK_S_OK)
        {
            if(new_state != st || o_delta != 0 || a_delta != 0)
            {
                virtio_blk_zone_direct_apply(dev, idx, new_state, z->z_wp,
                        o_delta, a_delta);
            }
        }
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain, result, false);
    }
    /* ZONE_RESET */
    if(st == HS_COMMON_VIRTIO_BLK_ZS_EMPTY)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_OK, false);
    }
    if(st == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
       st == HS_COMMON_VIRTIO_BLK_ZS_EOPEN ||
       st == HS_COMMON_VIRTIO_BLK_ZS_CLOSED ||
       st == HS_COMMON_VIRTIO_BLK_ZS_FULL)
    {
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
        slot->zone_action = VIRTIO_BLK_ZONE_ACTION_RESET;
        slot->zone_idx = idx;
        hs_common_virtio_blk_req_view_t view;
        memset(&view, 0, sizeof(view));
        view.type = type;
        view.sector = sector;
        view.legacy = legacy ? 1u : 0u;
        return virtio_blk_submit_slot_locked(dev, slot, &view);
    }
    return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
}

hs_common_virtio_error_t virtio_blk_handle_append_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint64_t sector, uint64_t rlen,
        uint64_t wlen, bool legacy)
{
    if(wlen != 9)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, true);
    }
    uint64_t data_len = rlen - 16u;
    if(dev->config.read_only)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_IOERR, false);
    }
    uint32_t dstatus = HS_COMMON_VIRTIO_BLK_S_OK;
    if(!virtio_blk_check_data_limits(dev, chain, false, 16, data_len, &dstatus))
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                dstatus, false);
    }
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    if(c->zone_sectors == 0 || dev->zone_count == 0 || sector >= dev->capacity_sectors ||
       (sector % c->zone_sectors) != 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    uint32_t idx = (uint32_t)(sector / c->zone_sectors);
    if(idx >= dev->zone_count)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    const hs_common_virtio_blk_zone_t *z = &dev->zones[idx];
    if(z->z_type != HS_COMMON_VIRTIO_BLK_ZT_SWR)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_OFFLINE ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_RDONLY ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    if(data_len == 0 || (data_len % 512u) != 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    if(data_len > (uint64_t)c->max_append_sectors * 512u)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    uint32_t gran = c->write_granularity;
    uint64_t nsectors = data_len / 512u;
    uint64_t end = z->z_wp + nsectors;
    uint64_t cap_end = z->z_start + z->z_cap;
    if(end > cap_end || end > dev->capacity_sectors)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD, false);
    }
    if(gran == 0 || (data_len % gran) != 0 ||
       ((z->z_wp * 512u + data_len) % gran) != 0)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain,
                HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP, false);
    }
    int32_t acq_open = 0, acq_active = 0;
    if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY)
    {
        acq_open = 1;
        acq_active = 1;
    }
    else if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED)
    {
        acq_open = 1;
    }
    uint32_t rs = virtio_blk_zone_check_resources(dev, acq_open, acq_active);
    if(rs != HS_COMMON_VIRTIO_BLK_S_OK)
    {
        return virtio_blk_complete_status_direct_locked(dev, qidx, chain, rs, false);
    }
    uint8_t new_state = HS_COMMON_VIRTIO_BLK_ZS_IOPEN;
    if(z->z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN ||
       z->z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN)
    {
        new_state = z->z_state;
    }
    if(end >= cap_end)
    {
        new_state = HS_COMMON_VIRTIO_BLK_ZS_FULL;
    }
    int32_t orig_open = 0, orig_active = 0, fin_open = 0, fin_active = 0;
    virtio_blk_zone_contrib(z->z_state, &orig_open, &orig_active);
    virtio_blk_zone_contrib(new_state, &fin_open, &fin_active);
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
    slot->cmd_type = HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND;
    slot->sector = sector;
    slot->data_len = data_len;
    slot->data_offset = 16;
    slot->zone_action = VIRTIO_BLK_ZONE_ACTION_APPEND;
    slot->zone_idx = idx;
    slot->zone_new_state = new_state;
    slot->zone_new_wp = end;
    slot->open_delta = fin_open - orig_open;
    slot->active_delta = fin_active - orig_active;
    slot->append_sector = z->z_wp;
    slot->writeback_snapshot = dev->writeback;
    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND;
    view.sector = sector;
    view.data_len = data_len;
    view.data_offset = 16;
    view.zone_index = idx;
    view.writeback_snapshot = dev->writeback;
    view.legacy = legacy ? 1u : 0u;
    return virtio_blk_submit_slot_locked(dev, slot, &view);
}

