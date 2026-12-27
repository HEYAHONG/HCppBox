/***************************************************************
 * Name:      virtio_mmio_config.c
 * Purpose:   实现virtio MMIO配置空间访问
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_mmio.h"

static bool hs_common_virtio_mmio_config_args_valid(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width, uint32_t *size_out)
{
    if(mmio == NULL || mmio->dev == NULL)
    {
        return false;
    }
    if(width != 1u && width != 2u && width != 4u)
    {
        return false;
    }
    if((config_offset % (uint32_t)width) != 0)
    {
        return false;
    }
    uint32_t size = hs_common_virtio_device_config_size_get_locked(mmio->dev);
    if((uint64_t)config_offset + (uint64_t)width > (uint64_t)size)
    {
        return false;
    }
    if(size_out != NULL)
    {
        *size_out = size;
    }
    return true;
}

uint32_t hs_common_virtio_mmio_config_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width)
{
    if(!hs_common_virtio_mmio_config_args_valid(mmio, config_offset, width, NULL))
    {
        return 0;
    }
    uint8_t buf[4] = { 0, 0, 0, 0 };
    bool legacy_native = mmio->flags.legacy != 0;
    hs_common_virtio_error_t err = hs_common_virtio_device_config_read_locked(mmio->dev,
            config_offset, buf, width, legacy_native);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return 0;
    }
    if(width == 1u)
    {
        return (uint32_t)buf[0];
    }
    if(width == 2u)
    {
        return (uint32_t)hs_common_virtio_decode_u16(buf, legacy_native);
    }
    return hs_common_virtio_decode_u32(buf, legacy_native);
}

void hs_common_virtio_mmio_config_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width, uint32_t data)
{
    if(!hs_common_virtio_mmio_config_args_valid(mmio, config_offset, width, NULL))
    {
        return;
    }
    uint8_t buf[4] = { 0, 0, 0, 0 };
    bool legacy_native = mmio->flags.legacy != 0;
    if(width == 1u)
    {
        buf[0] = (uint8_t)data;
    }
    else if(width == 2u)
    {
        hs_common_virtio_encode_u16(buf, (uint16_t)data, legacy_native);
    }
    else
    {
        hs_common_virtio_encode_u32(buf, data, legacy_native);
    }
    (void)hs_common_virtio_device_config_write_locked(mmio->dev,
            config_offset, buf, width, legacy_native);
}
