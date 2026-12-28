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

hs_common_virtio_error_t virtio_scsi_get_features_cb(hs_common_virtio_device_t *base,
        hs_common_virtio_features_t *out)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)base;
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

hs_common_virtio_error_t virtio_scsi_validate_features_cb(hs_common_virtio_device_t *base,
        const hs_common_virtio_features_t *guest)
{
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_scsi_config_size_cb(hs_common_virtio_device_t *base)
{
    (void)base;
    return 36u;
}

static void hs_common_virtio_scsi_config_build_snapshot(hs_common_virtio_scsi_t *dev,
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

bool virtio_scsi_config_read_cb(hs_common_virtio_device_t *base, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)base;
    if(dev == NULL || buf == NULL || offset > 36u || len > 36u - offset)
    {
        return false;
    }
    uint8_t snap[36];
    hs_common_virtio_scsi_config_build_snapshot(dev, snap, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_scsi_config_write_cb(hs_common_virtio_device_t *base, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_scsi_t *dev = (hs_common_virtio_scsi_t *)base;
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
    hs_common_virtio_scsi_config_build_snapshot(dev, snap, legacy_native);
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

void hs_common_virtio_scsi_backend_config_init(hs_common_virtio_scsi_backend_config_t *config)
{
    if(config == NULL)
    {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->num_queues = 2u;
    config->seg_max = 32u;
    config->max_sectors = 1024u;
    config->cmd_per_lun = 1u;
    config->max_channel = 0u;
    config->max_target = 255u;
    config->max_lun = 16383u;
}

void hs_common_virtio_scsi_backend_config_set_queues(
        hs_common_virtio_scsi_backend_config_t *config,
        uint32_t num_queues, uint32_t cmd_per_lun)
{
    if(config == NULL)
    {
        return;
    }
    config->num_queues = num_queues;
    config->cmd_per_lun = cmd_per_lun;
}

void hs_common_virtio_scsi_backend_config_get_queues(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint32_t *num_queues, uint32_t *cmd_per_lun)
{
    if(num_queues != NULL)
    {
        *num_queues = config != NULL ? config->num_queues : 0u;
    }
    if(cmd_per_lun != NULL)
    {
        *cmd_per_lun = config != NULL ? config->cmd_per_lun : 0u;
    }
}

void hs_common_virtio_scsi_backend_config_set_limits(
        hs_common_virtio_scsi_backend_config_t *config,
        uint32_t seg_max, uint32_t max_sectors)
{
    if(config == NULL)
    {
        return;
    }
    config->seg_max = seg_max;
    config->max_sectors = max_sectors;
}

void hs_common_virtio_scsi_backend_config_get_limits(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint32_t *seg_max, uint32_t *max_sectors)
{
    if(seg_max != NULL)
    {
        *seg_max = config != NULL ? config->seg_max : 0u;
    }
    if(max_sectors != NULL)
    {
        *max_sectors = config != NULL ? config->max_sectors : 0u;
    }
}

void hs_common_virtio_scsi_backend_config_set_addressing(
        hs_common_virtio_scsi_backend_config_t *config,
        uint16_t max_channel, uint16_t max_target, uint32_t max_lun)
{
    if(config == NULL)
    {
        return;
    }
    config->max_channel = max_channel;
    config->max_target = max_target;
    config->max_lun = max_lun;
}

void hs_common_virtio_scsi_backend_config_get_addressing(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint16_t *max_channel, uint16_t *max_target, uint32_t *max_lun)
{
    if(max_channel != NULL)
    {
        *max_channel = config != NULL ? config->max_channel : 0u;
    }
    if(max_target != NULL)
    {
        *max_target = config != NULL ? config->max_target : 0u;
    }
    if(max_lun != NULL)
    {
        *max_lun = config != NULL ? config->max_lun : 0u;
    }
}

void hs_common_virtio_scsi_backend_config_set_features(
        hs_common_virtio_scsi_backend_config_t *config,
        uint8_t supports_inout, uint8_t supports_hotplug,
        uint8_t supports_change, uint8_t supports_t10_pi)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_inout = supports_inout;
    config->supports_hotplug = supports_hotplug;
    config->supports_change = supports_change;
    config->supports_t10_pi = supports_t10_pi;
}

void hs_common_virtio_scsi_backend_config_get_features(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint8_t *supports_inout, uint8_t *supports_hotplug,
        uint8_t *supports_change, uint8_t *supports_t10_pi)
{
    if(supports_inout != NULL)
    {
        *supports_inout = config != NULL ? config->supports_inout : 0u;
    }
    if(supports_hotplug != NULL)
    {
        *supports_hotplug = config != NULL ? config->supports_hotplug : 0u;
    }
    if(supports_change != NULL)
    {
        *supports_change = config != NULL ? config->supports_change : 0u;
    }
    if(supports_t10_pi != NULL)
    {
        *supports_t10_pi = config != NULL ? config->supports_t10_pi : 0u;
    }
}

void hs_common_virtio_scsi_lun_info_init(hs_common_virtio_scsi_lun_info_t *info)
{
    if(info != NULL)
    {
        memset(info, 0, sizeof(*info));
    }
}

void hs_common_virtio_scsi_lun_info_set(hs_common_virtio_scsi_lun_info_t *info,
        uint8_t exists, uint8_t inquiry_type)
{
    if(info == NULL)
    {
        return;
    }
    info->exists = exists;
    info->inquiry_type = inquiry_type;
    info->reserved[0] = 0u;
    info->reserved[1] = 0u;
}

void hs_common_virtio_scsi_lun_info_get(const hs_common_virtio_scsi_lun_info_t *info,
        uint8_t *exists, uint8_t *inquiry_type)
{
    if(exists != NULL)
    {
        *exists = info != NULL ? info->exists : 0u;
    }
    if(inquiry_type != NULL)
    {
        *inquiry_type = info != NULL ? info->inquiry_type : 0u;
    }
}

void hs_common_virtio_scsi_cmd_result_init(hs_common_virtio_scsi_cmd_result_t *result)
{
    if(result != NULL)
    {
        memset(result, 0, sizeof(*result));
    }
}

void hs_common_virtio_scsi_cmd_result_set(hs_common_virtio_scsi_cmd_result_t *result,
        uint32_t sense_len, uint32_t residual, uint16_t status_qualifier,
        uint8_t status, uint8_t response, uint32_t data_in_len)
{
    if(result == NULL)
    {
        return;
    }
    result->sense_len = sense_len;
    result->residual = residual;
    result->status_qualifier = status_qualifier;
    result->status = status;
    result->response = response;
    result->data_in_len = data_in_len;
}

void hs_common_virtio_scsi_cmd_result_get(const hs_common_virtio_scsi_cmd_result_t *result,
        uint32_t *sense_len, uint32_t *residual, uint16_t *status_qualifier,
        uint8_t *status, uint8_t *response, uint32_t *data_in_len)
{
    if(sense_len != NULL) *sense_len = result != NULL ? result->sense_len : 0u;
    if(residual != NULL) *residual = result != NULL ? result->residual : 0u;
    if(status_qualifier != NULL)
    {
        *status_qualifier = result != NULL ? result->status_qualifier : 0u;
    }
    if(status != NULL) *status = result != NULL ? result->status : 0u;
    if(response != NULL) *response = result != NULL ? result->response : 0u;
    if(data_in_len != NULL) *data_in_len = result != NULL ? result->data_in_len : 0u;
}
