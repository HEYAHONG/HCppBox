/***************************************************************
 * Name:      virtio_mmio.c
 * Purpose:   实现virtio MMIO传输公共接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio.h"
#include "virtio_mmio_v1.h"
#include "virtio_mmio_v2.h"
#include "virtio_mmio_v3.h"
#include <string.h>

size_t hs_common_virtio_mmio_get_size(void)
{
    return sizeof(hs_common_virtio_mmio_t);
}

hs_common_virtio_error_t hs_common_virtio_mmio_init(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_device_t *dev, uint32_t version)
{
    if(mmio == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(version != HS_COMMON_VIRTIO_MMIO_VERSION_1 &&
       version != HS_COMMON_VIRTIO_MMIO_VERSION_2 &&
       version != HS_COMMON_VIRTIO_MMIO_VERSION_3)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(version != dev->transport_version)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->flags.transport_bound)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    memset(mmio, 0, sizeof(*mmio));
    mmio->dev = dev;
    mmio->version = version;
    mmio->shm_sel = HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE;
    mmio->flags.legacy = (version == HS_COMMON_VIRTIO_MMIO_VERSION_1) ? 1u : 0u;
    mmio->flags.initialized = 1;
    dev->flags.transport_bound = 1;
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_mmio_deinit(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL)
    {
        return;
    }
    if(mmio->flags.initialized && mmio->dev != NULL && mmio->dev->flags.transport_bound)
    {
        mmio->dev->flags.transport_bound = 0;
    }
    memset(mmio, 0, sizeof(*mmio));
}

uint32_t hs_common_virtio_mmio_bus_read(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width)
{
    if(mmio == NULL || !mmio->flags.initialized || mmio->dev == NULL)
    {
        return 0;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    hs_common_virtio_device_lock(dev);
    uint32_t value = 0;
    if(offset >= HS_COMMON_VIRTIO_MMIO_CONFIG_BASE)
    {
        if(width == 1u || width == 2u || width == 4u)
        {
            value = hs_common_virtio_mmio_config_read_locked(mmio,
                    offset - HS_COMMON_VIRTIO_MMIO_CONFIG_BASE, width);
        }
    }
    else if(width == 4u)
    {
        if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_1)
        {
            value = hs_common_virtio_mmio_v1_read_locked(mmio, offset);
        }
        else if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_3 &&
                mmio->flags.reset_pending)
        {
            if(offset == 0x060u || offset == 0x044u || offset == 0x0c0u)
            {
                value = 0;
            }
            else
            {
                value = hs_common_virtio_mmio_regs_read_locked(mmio, offset);
            }
        }
        else
        {
            value = hs_common_virtio_mmio_regs_read_locked(mmio, offset);
        }
    }
    hs_common_virtio_device_unlock_and_flush(dev);
    return value;
}

void hs_common_virtio_mmio_bus_write(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width, uint32_t data)
{
    if(mmio == NULL || !mmio->flags.initialized || mmio->dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    hs_common_virtio_device_lock(dev);
    bool blocked = (mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_3 &&
                    mmio->flags.reset_pending) ? true : false;
    if(!blocked)
    {
        if(offset >= HS_COMMON_VIRTIO_MMIO_CONFIG_BASE)
        {
            if(width == 1u || width == 2u || width == 4u)
            {
                hs_common_virtio_mmio_config_write_locked(mmio,
                        offset - HS_COMMON_VIRTIO_MMIO_CONFIG_BASE, width, data);
            }
        }
        else if(width == 4u)
        {
            if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_1)
            {
                hs_common_virtio_mmio_v1_write_locked(mmio, offset, data);
            }
            else
            {
                hs_common_virtio_mmio_regs_write_locked(mmio, offset, data);
            }
        }
    }
    hs_common_virtio_device_unlock_and_flush(dev);
}

hs_common_virtio_error_t hs_common_virtio_mmio_loop(hs_common_virtio_mmio_t *mmio)
{
    if(mmio == NULL || !mmio->flags.initialized || mmio->dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_t *dev = mmio->dev;
    hs_common_virtio_device_lock(dev);
    if(mmio->version == HS_COMMON_VIRTIO_MMIO_VERSION_3)
    {
        hs_common_virtio_mmio_v3_process_pending_locked(mmio);
    }
    hs_common_virtio_error_t err = hs_common_virtio_device_loop_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}
