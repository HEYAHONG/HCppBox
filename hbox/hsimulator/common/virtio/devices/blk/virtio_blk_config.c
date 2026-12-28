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

void hs_common_virtio_blk_backend_config_init(hs_common_virtio_blk_backend_config_t *config)
{
    if(config == NULL)
    {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->capacity_sectors = 0x100u;
    config->size_max = 4096u;
    config->seg_max = 32u;
    config->blk_size = 512u;
    config->num_queues = 1u;
    config->geometry_valid = 1u;
    config->geometry_cylinders = 16u;
    config->geometry_heads = 2u;
    config->geometry_sectors = 8u;
    config->topology_valid = 1u;
    config->physical_block_exp = 1u;
    config->alignment_offset = 2u;
    config->min_io_size = 4u;
    config->opt_io_size = 8u;
    config->read_only = 0u;
    config->supports_flush = 1u;
    config->supports_config_wce = 1u;
    config->initial_writeback = 1u;
    config->supports_discard = 1u;
    config->max_discard_sectors = 8u;
    config->max_discard_seg = 2u;
    config->discard_sector_alignment = 1u;
    config->supports_write_zeroes = 1u;
    config->max_write_zeroes_sectors = 8u;
    config->max_write_zeroes_seg = 2u;
    config->write_zeroes_may_unmap = 1u;
    config->supports_lifetime = 1u;
    config->supports_secure_erase = 1u;
    config->max_secure_erase_sectors = 8u;
    config->max_secure_erase_seg = 2u;
    config->secure_erase_sector_alignment = 1u;
    config->zoned_model = HS_COMMON_VIRTIO_BLK_Z_NONE;
    config->write_granularity = 512u;
    config->supports_req_flags = 1u;
    config->supports_req_flags_fua = 1u;
    memcpy(config->id, "virtio-blk", 10u);
}

void hs_common_virtio_blk_backend_config_set_capacity(hs_common_virtio_blk_backend_config_t *config,
        uint64_t capacity_sectors, uint32_t size_max, uint32_t seg_max)
{
    if(config == NULL)
    {
        return;
    }
    config->capacity_sectors = capacity_sectors;
    config->size_max = size_max;
    config->seg_max = seg_max;
}

void hs_common_virtio_blk_backend_config_get_capacity(
        const hs_common_virtio_blk_backend_config_t *config,
        uint64_t *capacity_sectors, uint32_t *size_max, uint32_t *seg_max)
{
    if(capacity_sectors != NULL)
    {
        *capacity_sectors = config != NULL ? config->capacity_sectors : 0u;
    }
    if(size_max != NULL)
    {
        *size_max = config != NULL ? config->size_max : 0u;
    }
    if(seg_max != NULL)
    {
        *seg_max = config != NULL ? config->seg_max : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_block_size(
        hs_common_virtio_blk_backend_config_t *config, uint32_t blk_size)
{
    if(config != NULL)
    {
        config->blk_size = blk_size;
    }
}

uint32_t hs_common_virtio_blk_backend_config_get_block_size(
        const hs_common_virtio_blk_backend_config_t *config)
{
    return config != NULL ? config->blk_size : 0u;
}

void hs_common_virtio_blk_backend_config_set_queues(
        hs_common_virtio_blk_backend_config_t *config, uint16_t num_queues)
{
    if(config != NULL)
    {
        config->num_queues = num_queues;
    }
}

uint16_t hs_common_virtio_blk_backend_config_get_queues(
        const hs_common_virtio_blk_backend_config_t *config)
{
    return config != NULL ? config->num_queues : 0u;
}

void hs_common_virtio_blk_backend_config_set_cache(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t read_only, uint8_t supports_flush,
        uint8_t supports_config_wce, uint8_t initial_writeback)
{
    if(config == NULL)
    {
        return;
    }
    config->read_only = read_only;
    config->supports_flush = supports_flush;
    config->supports_config_wce = supports_config_wce;
    config->initial_writeback = initial_writeback;
}

void hs_common_virtio_blk_backend_config_get_cache(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *read_only, uint8_t *supports_flush,
        uint8_t *supports_config_wce, uint8_t *initial_writeback)
{
    if(read_only != NULL)
    {
        *read_only = config != NULL ? config->read_only : 0u;
    }
    if(supports_flush != NULL)
    {
        *supports_flush = config != NULL ? config->supports_flush : 0u;
    }
    if(supports_config_wce != NULL)
    {
        *supports_config_wce = config != NULL ? config->supports_config_wce : 0u;
    }
    if(initial_writeback != NULL)
    {
        *initial_writeback = config != NULL ? config->initial_writeback : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_geometry(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint16_t cylinders, uint8_t heads, uint8_t sectors)
{
    if(config == NULL)
    {
        return;
    }
    config->geometry_valid = valid;
    config->geometry_cylinders = cylinders;
    config->geometry_heads = heads;
    config->geometry_sectors = sectors;
}

void hs_common_virtio_blk_backend_config_get_geometry(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint16_t *cylinders, uint8_t *heads, uint8_t *sectors)
{
    if(valid != NULL)
    {
        *valid = config != NULL ? config->geometry_valid : 0u;
    }
    if(cylinders != NULL)
    {
        *cylinders = config != NULL ? config->geometry_cylinders : 0u;
    }
    if(heads != NULL)
    {
        *heads = config != NULL ? config->geometry_heads : 0u;
    }
    if(sectors != NULL)
    {
        *sectors = config != NULL ? config->geometry_sectors : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_topology(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint8_t physical_block_exp, uint8_t alignment_offset,
        uint16_t min_io_size, uint32_t opt_io_size)
{
    if(config == NULL)
    {
        return;
    }
    config->topology_valid = valid;
    config->physical_block_exp = physical_block_exp;
    config->alignment_offset = alignment_offset;
    config->min_io_size = min_io_size;
    config->opt_io_size = opt_io_size;
}

void hs_common_virtio_blk_backend_config_get_topology(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint8_t *physical_block_exp, uint8_t *alignment_offset,
        uint16_t *min_io_size, uint32_t *opt_io_size)
{
    if(valid != NULL)
    {
        *valid = config != NULL ? config->topology_valid : 0u;
    }
    if(physical_block_exp != NULL)
    {
        *physical_block_exp = config != NULL ? config->physical_block_exp : 0u;
    }
    if(alignment_offset != NULL)
    {
        *alignment_offset = config != NULL ? config->alignment_offset : 0u;
    }
    if(min_io_size != NULL)
    {
        *min_io_size = config != NULL ? config->min_io_size : 0u;
    }
    if(opt_io_size != NULL)
    {
        *opt_io_size = config != NULL ? config->opt_io_size : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_discard(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_discard, uint32_t max_discard_sectors,
        uint32_t max_discard_seg, uint32_t discard_sector_alignment)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_discard = supports_discard;
    config->max_discard_sectors = max_discard_sectors;
    config->max_discard_seg = max_discard_seg;
    config->discard_sector_alignment = discard_sector_alignment;
}

void hs_common_virtio_blk_backend_config_get_discard(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_discard, uint32_t *max_discard_sectors,
        uint32_t *max_discard_seg, uint32_t *discard_sector_alignment)
{
    if(supports_discard != NULL)
    {
        *supports_discard = config != NULL ? config->supports_discard : 0u;
    }
    if(max_discard_sectors != NULL)
    {
        *max_discard_sectors = config != NULL ? config->max_discard_sectors : 0u;
    }
    if(max_discard_seg != NULL)
    {
        *max_discard_seg = config != NULL ? config->max_discard_seg : 0u;
    }
    if(discard_sector_alignment != NULL)
    {
        *discard_sector_alignment = config != NULL ?
                config->discard_sector_alignment : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_write_zeroes(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_write_zeroes, uint32_t max_write_zeroes_sectors,
        uint32_t max_write_zeroes_seg, uint8_t write_zeroes_may_unmap)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_write_zeroes = supports_write_zeroes;
    config->max_write_zeroes_sectors = max_write_zeroes_sectors;
    config->max_write_zeroes_seg = max_write_zeroes_seg;
    config->write_zeroes_may_unmap = write_zeroes_may_unmap;
}

void hs_common_virtio_blk_backend_config_get_write_zeroes(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_write_zeroes, uint32_t *max_write_zeroes_sectors,
        uint32_t *max_write_zeroes_seg, uint8_t *write_zeroes_may_unmap)
{
    if(supports_write_zeroes != NULL)
    {
        *supports_write_zeroes = config != NULL ? config->supports_write_zeroes : 0u;
    }
    if(max_write_zeroes_sectors != NULL)
    {
        *max_write_zeroes_sectors = config != NULL ?
                config->max_write_zeroes_sectors : 0u;
    }
    if(max_write_zeroes_seg != NULL)
    {
        *max_write_zeroes_seg = config != NULL ? config->max_write_zeroes_seg : 0u;
    }
    if(write_zeroes_may_unmap != NULL)
    {
        *write_zeroes_may_unmap = config != NULL ?
                config->write_zeroes_may_unmap : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_lifetime(
        hs_common_virtio_blk_backend_config_t *config, uint8_t supports_lifetime)
{
    if(config != NULL)
    {
        config->supports_lifetime = supports_lifetime;
    }
}

uint8_t hs_common_virtio_blk_backend_config_get_lifetime(
        const hs_common_virtio_blk_backend_config_t *config)
{
    return config != NULL ? config->supports_lifetime : 0u;
}

void hs_common_virtio_blk_backend_config_set_secure_erase(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_secure_erase, uint32_t max_secure_erase_sectors,
        uint32_t max_secure_erase_seg, uint32_t secure_erase_sector_alignment)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_secure_erase = supports_secure_erase;
    config->max_secure_erase_sectors = max_secure_erase_sectors;
    config->max_secure_erase_seg = max_secure_erase_seg;
    config->secure_erase_sector_alignment = secure_erase_sector_alignment;
}

void hs_common_virtio_blk_backend_config_get_secure_erase(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_secure_erase, uint32_t *max_secure_erase_sectors,
        uint32_t *max_secure_erase_seg, uint32_t *secure_erase_sector_alignment)
{
    if(supports_secure_erase != NULL)
    {
        *supports_secure_erase = config != NULL ?
                config->supports_secure_erase : 0u;
    }
    if(max_secure_erase_sectors != NULL)
    {
        *max_secure_erase_sectors = config != NULL ?
                config->max_secure_erase_sectors : 0u;
    }
    if(max_secure_erase_seg != NULL)
    {
        *max_secure_erase_seg = config != NULL ?
                config->max_secure_erase_seg : 0u;
    }
    if(secure_erase_sector_alignment != NULL)
    {
        *secure_erase_sector_alignment = config != NULL ?
                config->secure_erase_sector_alignment : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_zoned(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t zoned_model, uint32_t zone_sectors, uint32_t max_open_zones,
        uint32_t max_active_zones, uint32_t max_append_sectors,
        uint32_t write_granularity)
{
    if(config == NULL)
    {
        return;
    }
    config->zoned_model = zoned_model;
    config->zone_sectors = zone_sectors;
    config->max_open_zones = max_open_zones;
    config->max_active_zones = max_active_zones;
    config->max_append_sectors = max_append_sectors;
    config->write_granularity = write_granularity;
}

void hs_common_virtio_blk_backend_config_get_zoned(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *zoned_model, uint32_t *zone_sectors, uint32_t *max_open_zones,
        uint32_t *max_active_zones, uint32_t *max_append_sectors,
        uint32_t *write_granularity)
{
    if(zoned_model != NULL)
    {
        *zoned_model = config != NULL ? config->zoned_model : 0u;
    }
    if(zone_sectors != NULL)
    {
        *zone_sectors = config != NULL ? config->zone_sectors : 0u;
    }
    if(max_open_zones != NULL)
    {
        *max_open_zones = config != NULL ? config->max_open_zones : 0u;
    }
    if(max_active_zones != NULL)
    {
        *max_active_zones = config != NULL ? config->max_active_zones : 0u;
    }
    if(max_append_sectors != NULL)
    {
        *max_append_sectors = config != NULL ? config->max_append_sectors : 0u;
    }
    if(write_granularity != NULL)
    {
        *write_granularity = config != NULL ? config->write_granularity : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_req_flags(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_req_flags, uint8_t supports_req_flags_fua)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_req_flags = supports_req_flags;
    config->supports_req_flags_fua = supports_req_flags_fua;
}

void hs_common_virtio_blk_backend_config_get_req_flags(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_req_flags, uint8_t *supports_req_flags_fua)
{
    if(supports_req_flags != NULL)
    {
        *supports_req_flags = config != NULL ? config->supports_req_flags : 0u;
    }
    if(supports_req_flags_fua != NULL)
    {
        *supports_req_flags_fua = config != NULL ?
                config->supports_req_flags_fua : 0u;
    }
}

void hs_common_virtio_blk_backend_config_set_id(
        hs_common_virtio_blk_backend_config_t *config, const uint8_t id[20])
{
    if(config == NULL)
    {
        return;
    }
    if(id != NULL)
    {
        memcpy(config->id, id, 20u);
    }
    else
    {
        memset(config->id, 0, sizeof(config->id));
    }
}

void hs_common_virtio_blk_backend_config_get_id(
        const hs_common_virtio_blk_backend_config_t *config, uint8_t id[20])
{
    if(id == NULL)
    {
        return;
    }
    if(config != NULL)
    {
        memcpy(id, config->id, 20u);
    }
    else
    {
        memset(id, 0, 20u);
    }
}
