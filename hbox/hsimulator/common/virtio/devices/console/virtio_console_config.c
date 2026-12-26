/***************************************************************
 * Name:      virtio_console_config.c
 * Purpose:   实现virtio-console配置与特性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_console_internal.h"
#include <string.h>

#define VIRTIO_CONSOLE_CONFIG_SIZE 12u

bool virtio_console_neg_locked(const hs_common_virtio_console_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_console_host_has_cb(const hs_common_virtio_console_t *dev, uint32_t bit)
{
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get_locked(&dev->base);
    return host != NULL && hs_common_virtio_feature_test(host, bit);
}

static bool virtio_console_feature_offered_locked(const hs_common_virtio_console_t *dev,
        uint32_t bit)
{
    if((dev->features_requested & (1u << bit)) == 0)
    {
        return false;
    }
    if(bit == HS_COMMON_VIRTIO_CONSOLE_F_SIZE)
    {
        return dev->params.cols_rows_valid != 0;
    }
    if(bit == HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT)
    {
        return dev->max_nr_ports >= 1u &&
               dev->max_nr_ports <= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
               (2u + 2u * dev->max_nr_ports) <= HS_COMMON_VIRTIO_QUEUE_MAX;
    }
    if(bit == HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE)
    {
        return true;
    }
    return false;
}

hs_common_virtio_error_t virtio_console_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || base == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 3u; bit++)
    {
        if(virtio_console_feature_offered_locked(dev, bit))
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    bool legacy = hs_common_virtio_device_is_legacy_locked(base);
    if(legacy)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
        for(uint32_t i = 1; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
        {
            out->word[i] = 0;
        }
    }
    else
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_console_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return VIRTIO_CONSOLE_CONFIG_SIZE;
}

bool virtio_console_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_CONSOLE_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_CONSOLE_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    if(virtio_console_host_has_cb(dev, HS_COMMON_VIRTIO_CONSOLE_F_SIZE))
    {
        hs_common_virtio_encode_u16(image + 0, dev->cols, legacy_native);
        hs_common_virtio_encode_u16(image + 2, dev->rows, legacy_native);
    }
    if(virtio_console_host_has_cb(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        hs_common_virtio_encode_u32(image + 4, dev->max_nr_ports, legacy_native);
    }
    /* emerg_wr 读恒0 */
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_console_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_CONSOLE_CONFIG_SIZE)
    {
        return false;
    }
    if(!virtio_console_host_has_cb(dev, HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE))
    {
        return true;
    }
    if(offset <= 8u && (uint64_t)offset + (uint64_t)len > 8u)
    {
        uint8_t ch = buf[8u - offset];
        if(ch != 0 && dev->backend_copy.emerg_write != NULL)
        {
            dev->backend_copy.emerg_write(dev->backend_copy.usr, ch);
        }
    }
    return true;
}
