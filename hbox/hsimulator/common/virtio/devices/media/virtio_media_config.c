/***************************************************************
 * Name:      virtio_media_config.c
 * Purpose:   实现virtio-media特性、配置与刷新
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>

#define VIRTIO_MEDIA_CONFIG_SIZE 40u

void virtio_media_config_normalize_card(uint8_t card[32])
{
    for(uint32_t i = 0; i < 32u; i++)
    {
        if(card[i] == 0)
        {
            memset(card + i, 0, 32u - i);
            return;
        }
    }
}

hs_common_virtio_error_t virtio_media_get_features_cb(void *usr,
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
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_media_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_media_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    if(usr != NULL && base != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(base);
    }
}

uint32_t virtio_media_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return VIRTIO_MEDIA_CONFIG_SIZE;
}

bool virtio_media_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_MEDIA_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_MEDIA_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u32(image + 0, dev->config.device_caps, legacy_native);
    hs_common_virtio_encode_u32(image + 4, dev->config.device_type, legacy_native);
    memcpy(image + 8, dev->config.card, 32);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_media_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_MEDIA_CONFIG_SIZE)
    {
        return false;
    }
    return true;
}

uint32_t virtio_media_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    (void)base;
    if(dev == NULL || index > 1u)
    {
        return 0;
    }
    return dev->queue_size;
}

uint32_t virtio_media_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)usr;
    (void)base;
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_MEDIA_ROLE_COMMAND;
    }
    if(index == 1u)
    {
        return HS_COMMON_VIRTIO_MEDIA_ROLE_EVENT;
    }
    return 0;
}

bool virtio_media_get_shm_region_cb(void *usr, const hs_common_virtio_device_t *base,
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_media_t *dev = (hs_common_virtio_media_t *)usr;
    (void)base;
    if(dev == NULL || shmid != 0)
    {
        return false;
    }
    if(dev->backend != NULL && dev->backend->get_shm_region != NULL)
    {
        uint64_t b = 0, l = 0;
        int ret = dev->backend->get_shm_region(dev->backend->usr, shmid, &b, &l);
        if(ret < 0 || l == 0 || !hs_common_virtio_range_valid(b, l))
        {
            return false;
        }
        if(base_out != NULL)
        {
            *base_out = b;
        }
        if(length_out != NULL)
        {
            *length_out = l;
        }
        return true;
    }
    if(dev->shm0_size == 0)
    {
        return false;
    }
    if(base_out != NULL)
    {
        *base_out = dev->shm0_base;
    }
    if(length_out != NULL)
    {
        *length_out = dev->shm0_size;
    }
    return true;
}

void virtio_media_config_apply_pending_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL || dev->pending_config_valid == 0)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if(dev->config.device_caps == dev->pending_config.device_caps &&
       dev->config.device_type == dev->pending_config.device_type &&
       memcmp(dev->config.card, dev->pending_config.card, 32) == 0)
    {
        dev->pending_config_valid = 0;
        return;
    }
    hs_common_virtio_media_config_t old = dev->config;
    dev->config = dev->pending_config;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) ==
       HS_COMMON_VIRTIO_OK)
    {
        dev->pending_config_valid = 0;
    }
    else
    {
        dev->config = old;
    }
}

void virtio_media_config_snapshot_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL || dev->backend == NULL || dev->backend->get_config == NULL)
    {
        return;
    }
    hs_common_virtio_media_config_t tmp = dev->config;
    int ret = dev->backend->get_config(dev->backend->usr, &tmp);
    if(ret < 0)
    {
        return;
    }
    virtio_media_config_normalize_card(tmp.card);
    dev->pending_config = tmp;
    dev->pending_config_valid = 1;
    virtio_media_config_apply_pending_locked(dev);
}

void hs_common_virtio_media_config_refresh_locked(hs_common_virtio_media_t *dev)
{
    virtio_media_config_snapshot_locked(dev);
}

void hs_common_virtio_media_config_refresh(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_media_config_refresh_locked(dev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}
