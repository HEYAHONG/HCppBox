/***************************************************************
 * Name:      virtio_sound_config.c
 * Purpose:   实现virtio-sound特性、配置与队列属性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_sound_internal.h"
#include <string.h>

#define VIRTIO_SOUND_CONFIG_SIZE 16u

bool virtio_sound_neg_locked(const hs_common_virtio_sound_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_sound_feature_offered(const hs_common_virtio_sound_t *dev, uint32_t bit)
{
    if(dev == NULL)
    {
        return false;
    }
    if(bit == VIRTIO_SND_F_CTLS)
    {
        return dev->control_count > 0 &&
               dev->backend != NULL &&
               dev->backend->ctl_read != NULL &&
               dev->backend->ctl_write != NULL &&
               dev->backend->ctl_enum_item != NULL &&
               dev->backend->tlv_info != NULL &&
               dev->backend->tlv_read != NULL &&
               dev->backend->tlv_write != NULL &&
               dev->backend->tlv_command != NULL;
    }
    return false;
}

hs_common_virtio_error_t virtio_sound_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_sound_t *dev = (hs_common_virtio_sound_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(virtio_sound_feature_offered(dev, VIRTIO_SND_F_CTLS))
    {
        hs_common_virtio_feature_set(out, VIRTIO_SND_F_CTLS);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)legacy;
    if(usr != NULL && base != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(base);
    }
}

uint32_t virtio_sound_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return VIRTIO_SOUND_CONFIG_SIZE;
}

bool virtio_sound_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_sound_t *dev = (hs_common_virtio_sound_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_SOUND_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_SOUND_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    uint32_t controls = virtio_sound_feature_offered(dev, VIRTIO_SND_F_CTLS) ?
            dev->control_count : 0;
    hs_common_virtio_encode_u32(image + 0, dev->jack_count, legacy_native);
    hs_common_virtio_encode_u32(image + 4, dev->stream_count, legacy_native);
    hs_common_virtio_encode_u32(image + 8, dev->chmap_count, legacy_native);
    hs_common_virtio_encode_u32(image + 12, controls, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_sound_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_sound_t *dev = (hs_common_virtio_sound_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_SOUND_CONFIG_SIZE)
    {
        return false;
    }
    return true;
}

uint32_t virtio_sound_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    hs_common_virtio_sound_t *dev = (hs_common_virtio_sound_t *)usr;
    (void)base;
    if(dev == NULL || index > 3u)
    {
        return 0;
    }
    return dev->queue_size;
}

uint32_t virtio_sound_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    (void)usr;
    switch(index)
    {
    case 0u:
        return HS_COMMON_VIRTIO_SND_ROLE_CONTROL;
    case 1u:
        return HS_COMMON_VIRTIO_SND_ROLE_EVENT;
    case 2u:
        return HS_COMMON_VIRTIO_SND_ROLE_TX;
    case 3u:
        return HS_COMMON_VIRTIO_SND_ROLE_RX;
    default:
        return 0;
    }
}
