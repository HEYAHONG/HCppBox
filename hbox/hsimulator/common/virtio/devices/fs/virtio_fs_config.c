/***************************************************************
 * Name:      virtio_fs_config.c
 * Purpose:   实现virtio-fs配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_fs_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_fs_get_features_cb(hs_common_virtio_device_t *base,
        hs_common_virtio_features_t *out)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(dev->flags.notify_supported)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_FS_F_NOTIFICATION);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_fs_validate_features_cb(hs_common_virtio_device_t *base,
        const hs_common_virtio_features_t *guest)
{
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_fs_config_size_cb(hs_common_virtio_device_t *base)
{
    (void)base;
    return 44u;
}

bool virtio_fs_config_read_cb(hs_common_virtio_device_t *base, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_fs_t *dev = (hs_common_virtio_fs_t *)base;
    if(dev == NULL || buf == NULL || offset > 44u || len > 44u - offset)
    {
        return false;
    }
    uint8_t snap[44];
    memset(snap, 0, sizeof(snap));
    memcpy(snap, dev->config.tag, 36);
    hs_common_virtio_encode_u32(snap + 36, dev->config.num_request_queues,
            legacy_native);
    uint32_t nbuf = 0;
    if(dev->flags.notify_supported)
    {
        nbuf = dev->config.notify_buf_size;
    }
    hs_common_virtio_encode_u32(snap + 40, nbuf, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

bool virtio_fs_config_write_cb(hs_common_virtio_device_t *base, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    (void)base;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

uint32_t virtio_fs_queue_role_for_index(hs_common_virtio_fs_t *dev, uint32_t index)
{
    if(dev == NULL)
    {
        return 0;
    }
    uint32_t n = dev->config.num_request_queues;
    bool notify = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_FS_F_NOTIFICATION);
    if(notify)
    {
        if(index == 0)
        {
            return HS_COMMON_VIRTIO_FS_ROLE_HIPRIO;
        }
        if(index == 1)
        {
            return HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION;
        }
        if(index >= 2 && index < 2u + n)
        {
            return HS_COMMON_VIRTIO_FS_ROLE_REQUEST;
        }
        return 0;
    }
    if(index == 0)
    {
        return HS_COMMON_VIRTIO_FS_ROLE_HIPRIO;
    }
    if(index >= 1 && index <= n)
    {
        return HS_COMMON_VIRTIO_FS_ROLE_REQUEST;
    }
    return 0;
}

void hs_common_virtio_fs_backend_config_init(hs_common_virtio_fs_backend_config_t *config)
{
    if(config == NULL)
    {
        return;
    }
    memset(config, 0, sizeof(*config));
    memcpy(config->tag, "virtio-fs", 9u);
    config->num_request_queues = 1u;
    config->supports_notification = 0u;
    config->notify_buf_size = 64u;
}

void hs_common_virtio_fs_backend_config_set_tag(
        hs_common_virtio_fs_backend_config_t *config, const uint8_t tag[36])
{
    if(config == NULL)
    {
        return;
    }
    if(tag != NULL) memcpy(config->tag, tag, 36u);
    else memset(config->tag, 0, sizeof(config->tag));
}

void hs_common_virtio_fs_backend_config_get_tag(
        const hs_common_virtio_fs_backend_config_t *config, uint8_t tag[36])
{
    if(tag == NULL)
    {
        return;
    }
    if(config != NULL) memcpy(tag, config->tag, 36u);
    else memset(tag, 0, 36u);
}

void hs_common_virtio_fs_backend_config_set_queues(
        hs_common_virtio_fs_backend_config_t *config, uint32_t num_request_queues)
{
    if(config != NULL)
    {
        config->num_request_queues = num_request_queues;
    }
}

uint32_t hs_common_virtio_fs_backend_config_get_queues(
        const hs_common_virtio_fs_backend_config_t *config)
{
    return config != NULL ? config->num_request_queues : 0u;
}

void hs_common_virtio_fs_backend_config_set_notification(
        hs_common_virtio_fs_backend_config_t *config,
        uint8_t supports_notification, uint32_t notify_buf_size)
{
    if(config == NULL)
    {
        return;
    }
    config->supports_notification = supports_notification;
    config->notify_buf_size = notify_buf_size;
}

void hs_common_virtio_fs_backend_config_get_notification(
        const hs_common_virtio_fs_backend_config_t *config,
        uint8_t *supports_notification, uint32_t *notify_buf_size)
{
    if(supports_notification != NULL)
    {
        *supports_notification = config != NULL ? config->supports_notification : 0u;
    }
    if(notify_buf_size != NULL)
    {
        *notify_buf_size = config != NULL ? config->notify_buf_size : 0u;
    }
}
