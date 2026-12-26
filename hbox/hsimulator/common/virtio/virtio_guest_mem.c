/***************************************************************
 * Name:      virtio_guest_mem.c
 * Purpose:   实现virtio guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_guest_mem.h"
#include "virtio_util.h"

hs_common_virtio_error_t hs_common_virtio_guest_mem_read(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, void *buf, size_t len)
{
    if(m == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(len > 0 && buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(len == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(m->read == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_range_valid(addr, (uint64_t)len))
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(!m->read((hs_common_virtio_guest_mem_t *)m, addr, (uint8_t *)buf, len))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_write(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, const void *buf, size_t len)
{
    if(m == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(len > 0 && buf == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(len == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(m->write == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_range_valid(addr, (uint64_t)len))
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(!m->write((hs_common_virtio_guest_mem_t *)m, addr, (const uint8_t *)buf, len))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u16(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint16_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t buf[2];
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    *val = hs_common_virtio_decode_u16(buf, legacy_native);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u32(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint32_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t buf[4];
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    *val = hs_common_virtio_decode_u32(buf, legacy_native);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u64(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint64_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t buf[8];
    hs_common_virtio_error_t err = hs_common_virtio_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    *val = hs_common_virtio_decode_u64(buf, legacy_native);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u16(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint16_t val)
{
    uint8_t buf[2];
    hs_common_virtio_encode_u16(buf, val, legacy_native);
    return hs_common_virtio_guest_mem_write(m, addr, buf, sizeof(buf));
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u32(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint32_t val)
{
    uint8_t buf[4];
    hs_common_virtio_encode_u32(buf, val, legacy_native);
    return hs_common_virtio_guest_mem_write(m, addr, buf, sizeof(buf));
}

hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u64(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint64_t val)
{
    uint8_t buf[8];
    hs_common_virtio_encode_u64(buf, val, legacy_native);
    return hs_common_virtio_guest_mem_write(m, addr, buf, sizeof(buf));
}
