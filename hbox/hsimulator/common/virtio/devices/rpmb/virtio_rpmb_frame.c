/***************************************************************
 * Name:      virtio_rpmb_frame.c
 * Purpose:   实现virtio-rpmb帧与访问器辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rpmb_internal.h"
#include <string.h>

void virtio_rpmb_put_u16_be(uint8_t *p, uint16_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

void virtio_rpmb_put_u32_be(uint8_t *p, uint32_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}

uint16_t virtio_rpmb_get_u16_be(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

uint32_t virtio_rpmb_get_u32_be(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

void virtio_rpmb_frame_init(uint8_t frame[512])
{
    if(frame != NULL)
    {
        memset(frame, 0, 512);
    }
}

bool hs_common_virtio_rpmb_req_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL || !dev->active || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > dev->active_ctx.chain.readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&dev->active_ctx.chain, &dev->base.mem,
            offset, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_rpmb_req_frame_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len)
{
    if(dev == NULL || (buf == NULL && len != 0) || frame_off > 512u ||
       len > 512u - frame_off)
    {
        return false;
    }
    uint64_t off = (uint64_t)frame_idx * 512u + frame_off;
    if(off > 0xffffffffULL)
    {
        return false;
    }
    return hs_common_virtio_rpmb_req_read_locked(dev, (uint32_t)off, buf, len);
}

bool hs_common_virtio_rpmb_req_write_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL || !dev->active || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > dev->active_ctx.chain.writable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&dev->active_ctx.chain, &dev->base.mem,
            offset, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_rpmb_req_read(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_read_locked(dev, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_rpmb_req_frame_read(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx, frame_off,
            buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_rpmb_req_write(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_write_locked(dev, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}
