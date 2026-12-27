/***************************************************************
 * Name:      virtio_device_config.c
 * Purpose:   实现virtio设备配置空间与ConfigGeneration
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_device.h"
#include <string.h>

uint32_t hs_common_virtio_device_config_size_get_locked(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL || dev->ops == NULL)
    {
        return 0;
    }
    uint32_t size = dev->config_size_max;
    if(dev->ops->config_size_get != NULL)
    {
        size = dev->ops->config_size_get((hs_common_virtio_device_t *)dev);
        if(size > dev->config_size_max)
        {
            size = dev->config_size_max;
        }
    }
    return size;
}

uint32_t hs_common_virtio_device_config_size_get(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    uint32_t size = hs_common_virtio_device_config_size_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return size;
}

static hs_common_virtio_error_t hs_common_virtio_device_config_validate_args(
        const hs_common_virtio_device_t *dev, uint32_t offset, const void *buf,
        size_t len)
{
    if(dev == NULL || buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(len != 1u && len != 2u && len != 4u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(offset % (uint32_t)len != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t size = hs_common_virtio_device_config_size_get_locked(dev);
    if((uint64_t)offset + (uint64_t)len > (uint64_t)size)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_config_read_locked(
        hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    if(buf != NULL && len > 0)
    {
        memset(buf, 0, len);
    }
    hs_common_virtio_error_t err = hs_common_virtio_device_config_validate_args(dev, offset, buf, len);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(dev->ops == NULL || dev->ops->config_read == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED;
    }
    if(!dev->ops->config_read(dev, offset, buf, len, legacy_native))
    {
        memset(buf, 0, len);
        return HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_config_write_locked(
        hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_error_t err = hs_common_virtio_device_config_validate_args(dev, offset, buf, len);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->ops == NULL || dev->ops->config_write == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED;
    }
    if(!dev->ops->config_write(dev, offset, buf, len, legacy_native))
    {
        return HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_config_read(
        hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_config_read_locked(
            dev, offset, buf, len, legacy_native);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_config_write(
        hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err = hs_common_virtio_device_config_write_locked(
            dev, offset, buf, len, legacy_native);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

uint32_t hs_common_virtio_device_config_generation_get_locked(
        const hs_common_virtio_device_t *dev)
{
    return dev != NULL ? dev->config_generation : 0;
}

uint32_t hs_common_virtio_device_config_generation_get(
        const hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *d = (hs_common_virtio_device_t *)dev;
    hs_common_virtio_device_lock(d);
    uint32_t gen = hs_common_virtio_device_config_generation_get_locked(dev);
    hs_common_virtio_device_unlock_and_flush(d);
    return gen;
}

hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump_locked(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    dev->config_generation++;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump(
        hs_common_virtio_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err =
            hs_common_virtio_device_config_generation_bump_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_config_changed_locked(
        hs_common_virtio_device_t *dev, bool notify)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    dev->config_generation++;
    if(notify && (dev->status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0)
    {
        dev->isr |= 0x2u;
        dev->flags.irq_dirty = 1;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_device_config_changed_ex(
        hs_common_virtio_device_t *dev, bool notify)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_error_t err =
            hs_common_virtio_device_config_changed_locked(dev, notify);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

hs_common_virtio_error_t hs_common_virtio_device_config_changed(
        hs_common_virtio_device_t *dev)
{
    return hs_common_virtio_device_config_changed_ex(dev, true);
}
