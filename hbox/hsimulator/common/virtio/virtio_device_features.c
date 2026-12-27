/***************************************************************
 * Name:      virtio_device_features.c
 * Purpose:   实现virtio设备特性协商
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"
#include <string.h>

static bool hs_common_virtio_device_features_modern_allowed(uint32_t bit)
{
    if(bit <= 23u || bit == 42u || bit >= 50u)
    {
        return true;
    }
    switch(bit)
    {
    case HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC:
    case HS_COMMON_VIRTIO_F_RING_EVENT_IDX:
    case HS_COMMON_VIRTIO_F_VERSION_1:
    case HS_COMMON_VIRTIO_F_ACCESS_PLATFORM:
    case HS_COMMON_VIRTIO_F_RING_PACKED:
    case HS_COMMON_VIRTIO_F_IN_ORDER:
    case HS_COMMON_VIRTIO_F_ORDER_PLATFORM:
    case HS_COMMON_VIRTIO_F_NOTIFICATION_DATA:
    case HS_COMMON_VIRTIO_F_RING_RESET:
    case HS_COMMON_VIRTIO_F_SUSPEND:
        return true;
    default:
        return false;
    }
}

static hs_common_virtio_error_t hs_common_virtio_device_features_build(
        const hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    if(dev == NULL || dev->ops == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_t raw;
    hs_common_virtio_features_zero(&raw);
    if(dev->ops->get_features != NULL)
    {
        hs_common_virtio_error_t err = dev->ops->get_features((hs_common_virtio_device_t *)dev, &raw);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    else
    {
        raw = dev->ops->device_features;
    }
    hs_common_virtio_features_zero(out);
    if(dev->transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1)
    {
        uint32_t allowed = 0x00ffffffu | (1u << 24) | (1u << 28) | (1u << 29);
        out->word[0] = raw.word[0] & allowed;
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_ANY_LAYOUT);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_BAD_FEATURE);
    }
    else
    {
        for(uint32_t bit = 0; bit < HS_COMMON_VIRTIO_FEATURE_BITS; bit++)
        {
            if(hs_common_virtio_device_features_modern_allowed(bit) &&
               hs_common_virtio_feature_test(&raw, bit))
            {
                hs_common_virtio_feature_set(out, bit);
            }
        }
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_VERSION_1);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_features_calc_locked(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_t tmp;
    hs_common_virtio_error_t err = hs_common_virtio_device_features_build(dev, &tmp);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    dev->host_features = tmp;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t hs_common_virtio_device_transport_version_get_locked(
        const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? dev->transport_version : 0;
}

uint32_t hs_common_virtio_device_transport_version_get(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    uint32_t v = hs_common_virtio_device_transport_version_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return v;
}

bool hs_common_virtio_device_is_legacy_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.legacy != 0;
}

bool hs_common_virtio_device_is_legacy(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_is_legacy_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_features_ok_locked(const hs_common_virtio_device_t *dev)
{
    return dev != NULL && dev->flags.features_ok != 0;
}

bool hs_common_virtio_device_features_ok(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_features_ok_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_features_negotiated_locked(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    return dev->flags.legacy != 0 || dev->flags.features_ok != 0;
}

bool hs_common_virtio_device_features_negotiated(const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_features_negotiated_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

bool hs_common_virtio_device_feature_negotiated_locked(
        const hs_common_virtio_device_t *dev, uint32_t bit)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_virtio_feature_test(&dev->guest_features, bit) &&
           (dev->flags.legacy != 0 || dev->flags.features_ok != 0);
}

bool hs_common_virtio_device_feature_negotiated(
        const hs_common_virtio_device_t *dev, uint32_t bit)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    bool r = hs_common_virtio_device_feature_negotiated_locked(dev, bit);
    hs_common_virtio_device_unlock_and_flush(d);
    return r;
}

const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get_locked(
        const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? &dev->host_features : NULL;
}

const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    const hs_common_virtio_features_t *f = hs_common_virtio_device_host_features_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return f;
}

const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get_locked(
        const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? &dev->guest_features : NULL;
}

const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    const hs_common_virtio_features_t *f = hs_common_virtio_device_guest_features_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return f;
}

uint32_t hs_common_virtio_device_host_features_read_locked(
        const hs_common_virtio_device_t *dev, uint32_t sel)
{
    if(dev == NULL || sel >= HS_COMMON_VIRTIO_FEATURE_WORDS)
    {
        return 0;
    }
    return dev->host_features.word[sel];
}

uint32_t hs_common_virtio_device_host_features_read(
        const hs_common_virtio_device_t *dev, uint32_t sel)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    uint32_t v = hs_common_virtio_device_host_features_read_locked(dev, sel);
    hs_common_virtio_device_unlock_and_flush(d);
    return v;
}

hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh_locked(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL || !dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->flags.features_ok)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    bool guest_zero = true;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        if(dev->guest_features.word[i] != 0)
        {
            guest_zero = false;
            break;
        }
    }
    if(!guest_zero)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if((dev->status & (HS_COMMON_VIRTIO_STATUS_FEATURES_OK |
                       HS_COMMON_VIRTIO_STATUS_DRIVER_OK)) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_features_t tmp;
    hs_common_virtio_error_t err = hs_common_virtio_device_features_build(dev, &tmp);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!hs_common_virtio_features_equal(&tmp, &dev->host_features))
    {
        dev->host_features = tmp;
        dev->config_generation++;
    }
    hs_common_virtio_device_queues_refresh_locked(dev);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_host_features_refresh_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_driver_features_write_locked(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(sel >= HS_COMMON_VIRTIO_FEATURE_WORDS)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->flags.features_ok)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    dev->guest_features.word[sel] = value;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_driver_features_write(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err =
            hs_common_virtio_device_driver_features_write_locked(dev, sel, value);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}
