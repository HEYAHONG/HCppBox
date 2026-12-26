/***************************************************************
 * Name:      virtio_scsi_config.c
 * Purpose:   实现virtio-scsi配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scsi_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_scsi_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    (void)base;
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(dev->config.supports_inout)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_SCSI_F_INOUT);
    }
    if(dev->config.supports_hotplug)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_SCSI_F_HOTPLUG);
    }
    if(dev->config.supports_change && dev->backend_copy.lun_info != NULL)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_SCSI_F_CHANGE);
    }
    if(dev->config.supports_t10_pi)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_SCSI_F_T10_PI);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scsi_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_scsi_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return 36u;
}

static void virtio_scsi_config_build_snapshot(hs_common_virtio_scsi_t *dev,
        uint8_t snap[36], bool legacy_native)
{
    memset(snap, 0, 36);
    hs_common_virtio_encode_u32(snap + 0, dev->config.num_queues, legacy_native);
    hs_common_virtio_encode_u32(snap + 4, dev->config.seg_max, legacy_native);
    hs_common_virtio_encode_u32(snap + 8, dev->config.max_sectors, legacy_native);
    hs_common_virtio_encode_u32(snap + 12, dev->config.cmd_per_lun, legacy_native);
    hs_common_virtio_encode_u32(snap + 16, 16u, legacy_native);
    hs_common_virtio_encode_u32(snap + 20, dev->sense_size, legacy_native);
    hs_common_virtio_encode_u32(snap + 24, dev->cdb_size, legacy_native);
    hs_common_virtio_encode_u16(snap + 28, dev->config.max_channel, legacy_native);
    hs_common_virtio_encode_u16(snap + 30, dev->config.max_target, legacy_native);
    hs_common_virtio_encode_u32(snap + 32, dev->config.max_lun, legacy_native);
}

bool virtio_scsi_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL || buf == NULL || offset > 36u || len > 36u - offset)
    {
        return false;
    }
    uint8_t snap[36];
    virtio_scsi_config_build_snapshot(dev, snap, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_scsi_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)usr;
    if(dev == NULL || buf == NULL || offset > 36u || len > 36u - offset || len == 0)
    {
        return false;
    }
    bool touches_sense = (offset < 24u && offset + len > 20u);
    bool touches_cdb = (offset < 28u && offset + len > 24u);
    if(!touches_sense && !touches_cdb)
    {
        return false;
    }
    uint8_t snap[36];
    virtio_scsi_config_build_snapshot(dev, snap, legacy_native);
    memcpy(snap + offset, buf, len);
    uint32_t new_sense = hs_common_virtio_decode_u32(snap + 20, legacy_native);
    uint32_t new_cdb = hs_common_virtio_decode_u32(snap + 24, legacy_native);
    if(new_sense == dev->sense_size && new_cdb == dev->cdb_size)
    {
        return true;
    }
    uint32_t old_sense = dev->sense_size;
    uint32_t old_cdb = dev->cdb_size;
    dev->sense_size = new_sense;
    dev->cdb_size = new_cdb;
    hs_common_virtio_error_t err =
        hs_common_virtio_device_config_generation_bump_locked(&dev->base);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        dev->sense_size = old_sense;
        dev->cdb_size = old_cdb;
        return false;
    }
    return true;
}
