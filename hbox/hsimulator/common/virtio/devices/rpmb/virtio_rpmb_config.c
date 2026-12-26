/***************************************************************
 * Name:      virtio_rpmb_config.c
 * Purpose:   实现virtio-rpmb配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rpmb_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_rpmb_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    (void)usr;
    (void)base;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_rpmb_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_rpmb_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return 3u;
}

bool virtio_rpmb_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)usr;
    if(dev == NULL || buf == NULL || offset > 3u || len > 3u - offset)
    {
        return false;
    }
    uint8_t snap[3];
    snap[0] = dev->config.capacity;
    snap[1] = dev->config.max_wr_cnt;
    snap[2] = dev->config.max_rd_cnt;
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_rpmb_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)usr;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}
