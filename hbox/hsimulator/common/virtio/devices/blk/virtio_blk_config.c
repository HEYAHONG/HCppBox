/***************************************************************
 * Name:      virtio_blk_config.c
 * Purpose:   实现virtio-blk配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_blk_internal.h"
#include <string.h>

static bool hs_common_virtio_blk_wce_offered(const hs_common_virtio_blk_t *dev)
{
    return dev != NULL && dev->config.supports_config_wce != 0 &&
           dev->config.supports_flush != 0 &&
           dev->backend_copy.set_cache_mode != NULL;
}

static bool hs_common_virtio_blk_zoned_feature_offered(const hs_common_virtio_blk_t *dev)
{
    return dev != NULL && dev->zoned_offered != 0;
}

hs_common_virtio_error_t virtio_blk_get_features_cb(hs_common_virtio_device_t *base,
        hs_common_virtio_features_t *out)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    if(c->size_max > 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_SIZE_MAX);
    }
    if(c->seg_max > 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_SEG_MAX);
    }
    if(c->geometry_valid && c->geometry_heads > 0 && c->geometry_sectors > 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_GEOMETRY);
    }
    if(c->read_only)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_RO);
    }
    if(c->blk_size != 0 && (c->blk_size % 512u) == 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_BLK_SIZE);
    }
    if(c->supports_flush)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_FLUSH);
    }
    if(c->topology_valid)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_TOPOLOGY);
    }
    if(hs_common_virtio_blk_wce_offered(dev))
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE);
    }
    if(c->num_queues > 1 && c->num_queues <= HS_COMMON_VIRTIO_BLK_MAX_QUEUES)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_MQ);
    }
    if(c->supports_discard && c->max_discard_sectors > 0 &&
       c->max_discard_seg > 0 && c->zoned_model != HS_COMMON_VIRTIO_BLK_Z_HM)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_DISCARD);
    }
    if(c->supports_write_zeroes && c->max_write_zeroes_sectors > 0 &&
       c->max_write_zeroes_seg > 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_WRITE_ZEROES);
    }
    if(c->supports_lifetime && dev->backend_copy.get_lifetime != NULL)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_LIFETIME);
    }
    if(c->supports_secure_erase && c->max_secure_erase_sectors > 0 &&
       c->max_secure_erase_seg > 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_SECURE_ERASE);
    }
    if(dev->zoned_offered &&
       hs_common_virtio_device_transport_version_get_locked(base) !=
               HS_COMMON_VIRTIO_MMIO_VERSION_1)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_ZONED);
    }
    if(c->supports_req_flags)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS);
        if(c->supports_req_flags_fua)
        {
            hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA);
        }
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_blk_validate_features_cb(hs_common_virtio_device_t *base,
        const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool neg_req_flags = hs_common_virtio_feature_test(guest,
            HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS);
    bool neg_out_fua = hs_common_virtio_feature_test(guest,
            HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA);
    if(neg_out_fua && !neg_req_flags)
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(dev->config.zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM &&
       hs_common_virtio_blk_zoned_feature_offered(dev) &&
       hs_common_virtio_feature_test(&dev->base.host_features,
               HS_COMMON_VIRTIO_BLK_F_ZONED) &&
       !hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_BLK_F_ZONED))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_blk_features_commit_cb(hs_common_virtio_device_t *base,
        bool legacy)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL)
    {
        return;
    }
    bool neg_wce = hs_common_virtio_device_feature_negotiated_locked(base,
            HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE);
    bool neg_flush = hs_common_virtio_device_feature_negotiated_locked(base,
            HS_COMMON_VIRTIO_BLK_F_FLUSH);
    if(!legacy && neg_wce && !neg_flush && hs_common_virtio_blk_wce_offered(dev))
    {
        uint8_t old_wb = dev->writeback;
        dev->writeback = 0;
        if(dev->backend_copy.set_cache_mode != NULL)
        {
            (void)dev->backend_copy.set_cache_mode(dev, false);
        }
        if(old_wb != 0)
        {
            if(hs_common_virtio_device_config_generation_bump_locked(base) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->writeback = old_wb;
                if(dev->backend_copy.set_cache_mode != NULL)
                {
                    (void)dev->backend_copy.set_cache_mode(dev,
                            old_wb != 0);
                }
            }
        }
    }
    bool neg_zoned = hs_common_virtio_device_feature_negotiated_locked(base,
            HS_COMMON_VIRTIO_BLK_F_ZONED);
    bool should_hide = hs_common_virtio_blk_zoned_feature_offered(dev) &&
            hs_common_virtio_device_transport_version_get_locked(base) !=
                    HS_COMMON_VIRTIO_MMIO_VERSION_1 &&
            dev->config.zoned_model == HS_COMMON_VIRTIO_BLK_Z_HA && !neg_zoned;
    if((dev->zoned_hidden != 0) != should_hide)
    {
        uint32_t old_hidden = dev->zoned_hidden;
        dev->zoned_hidden = should_hide ? 1u : 0u;
        if(hs_common_virtio_device_config_generation_bump_locked(base) !=
           HS_COMMON_VIRTIO_OK)
        {
            dev->zoned_hidden = old_hidden;
        }
    }
    hs_common_virtio_device_queues_refresh_locked(base);
}

uint32_t virtio_blk_config_size_cb(hs_common_virtio_device_t *base)
{
    (void)base;
    return 96u;
}

static bool hs_common_virtio_blk_feature_offered(const hs_common_virtio_blk_t *dev, uint32_t bit)
{
    return hs_common_virtio_feature_test(&dev->base.host_features, bit);
}

bool virtio_blk_config_read_cb(hs_common_virtio_device_t *base, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL || buf == NULL || offset > 96u || len > 96u - offset)
    {
        return false;
    }
    uint8_t snap[96];
    memset(snap, 0, sizeof(snap));
    const hs_common_virtio_blk_backend_config_t *c = &dev->config;
    hs_common_virtio_encode_u64(snap + 0, dev->capacity_sectors, legacy_native);
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_SIZE_MAX))
    {
        hs_common_virtio_encode_u32(snap + 8, c->size_max, legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_SEG_MAX))
    {
        hs_common_virtio_encode_u32(snap + 12, c->seg_max, legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_GEOMETRY))
    {
        hs_common_virtio_encode_u16(snap + 16, c->geometry_cylinders, legacy_native);
        snap[18] = c->geometry_heads;
        snap[19] = c->geometry_sectors;
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_BLK_SIZE))
    {
        hs_common_virtio_encode_u32(snap + 20, c->blk_size, legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_TOPOLOGY))
    {
        snap[24] = c->physical_block_exp;
        snap[25] = c->alignment_offset;
        hs_common_virtio_encode_u16(snap + 26, c->min_io_size, legacy_native);
        hs_common_virtio_encode_u32(snap + 28, c->opt_io_size, legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE))
    {
        snap[32] = dev->writeback;
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_MQ))
    {
        hs_common_virtio_encode_u16(snap + 34, c->num_queues, legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_DISCARD))
    {
        hs_common_virtio_encode_u32(snap + 36, c->max_discard_sectors, legacy_native);
        hs_common_virtio_encode_u32(snap + 40, c->max_discard_seg, legacy_native);
        hs_common_virtio_encode_u32(snap + 44, c->discard_sector_alignment,
                legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_WRITE_ZEROES))
    {
        hs_common_virtio_encode_u32(snap + 48, c->max_write_zeroes_sectors,
                legacy_native);
        hs_common_virtio_encode_u32(snap + 52, c->max_write_zeroes_seg,
                legacy_native);
        snap[56] = dev->write_zeroes_may_unmap;
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_SECURE_ERASE))
    {
        hs_common_virtio_encode_u32(snap + 60, c->max_secure_erase_sectors,
                legacy_native);
        hs_common_virtio_encode_u32(snap + 64, c->max_secure_erase_seg,
                legacy_native);
        hs_common_virtio_encode_u32(snap + 68, c->secure_erase_sector_alignment,
                legacy_native);
    }
    if(hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_ZONED) &&
       !dev->zoned_hidden)
    {
        hs_common_virtio_encode_u32(snap + 72, c->zone_sectors, legacy_native);
        hs_common_virtio_encode_u32(snap + 76, c->max_open_zones, legacy_native);
        hs_common_virtio_encode_u32(snap + 80, c->max_active_zones, legacy_native);
        hs_common_virtio_encode_u32(snap + 84, c->max_append_sectors, legacy_native);
        hs_common_virtio_encode_u32(snap + 88, c->write_granularity, legacy_native);
        snap[92] = c->zoned_model;
    }
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_blk_config_write_cb(hs_common_virtio_device_t *base, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_blk_t *dev = (hs_common_virtio_blk_t *)base;
    if(dev == NULL || buf == NULL || offset > 96u || len > 96u - offset)
    {
        return false;
    }
    if(!hs_common_virtio_blk_feature_offered(dev, HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE))
    {
        return false;
    }
    if(!(offset <= 32u && offset + len > 32u))
    {
        return false;
    }
    uint32_t idx = 32u - offset;
    bool wb = buf[idx] != 0;
    if(dev->backend_copy.set_cache_mode == NULL)
    {
        return false;
    }
    if(!dev->backend_copy.set_cache_mode(dev, wb))
    {
        return false;
    }
    uint8_t new_val = wb ? 1u : 0u;
    if(dev->writeback != new_val)
    {
        uint8_t old = dev->writeback;
        dev->writeback = new_val;
        if(hs_common_virtio_device_config_generation_bump_locked(&dev->base) !=
           HS_COMMON_VIRTIO_OK)
        {
            dev->writeback = old;
            (void)dev->backend_copy.set_cache_mode(dev,
                    old != 0);
            return false;
        }
    }
    return true;
}
