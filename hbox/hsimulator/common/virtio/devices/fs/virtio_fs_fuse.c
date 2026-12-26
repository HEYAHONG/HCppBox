/***************************************************************
 * Name:      virtio_fs_fuse.c
 * Purpose:   实现virtio-fs FUSE端序辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_fs_internal.h"
#include <string.h>

void virtio_fs_encode_u16_endian(uint8_t *buf, uint16_t v, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return;
    }
    if(big_endian)
    {
        buf[0] = (uint8_t)(v >> 8);
        buf[1] = (uint8_t)(v & 0xffu);
    }
    else
    {
        buf[0] = (uint8_t)(v & 0xffu);
        buf[1] = (uint8_t)(v >> 8);
    }
}

void virtio_fs_encode_u32_endian(uint8_t *buf, uint32_t v, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return;
    }
    if(big_endian)
    {
        buf[0] = (uint8_t)(v >> 24);
        buf[1] = (uint8_t)(v >> 16);
        buf[2] = (uint8_t)(v >> 8);
        buf[3] = (uint8_t)(v & 0xffu);
    }
    else
    {
        buf[0] = (uint8_t)(v & 0xffu);
        buf[1] = (uint8_t)(v >> 8);
        buf[2] = (uint8_t)(v >> 16);
        buf[3] = (uint8_t)(v >> 24);
    }
}

void virtio_fs_encode_u64_endian(uint8_t *buf, uint64_t v, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return;
    }
    if(big_endian)
    {
        virtio_fs_encode_u32_endian(buf, (uint32_t)(v >> 32), 1);
        virtio_fs_encode_u32_endian(buf + 4, (uint32_t)v, 1);
    }
    else
    {
        virtio_fs_encode_u32_endian(buf, (uint32_t)v, 0);
        virtio_fs_encode_u32_endian(buf + 4, (uint32_t)(v >> 32), 0);
    }
}

uint32_t virtio_fs_encode_u32_big(uint8_t *buf, uint32_t v, uint32_t big_endian)
{
    virtio_fs_encode_u32_endian(buf, v, big_endian);
    return v;
}

uint16_t virtio_fs_decode_u16_big(const uint8_t *buf, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(big_endian)
    {
        return (uint16_t)(((uint16_t)buf[0] << 8) | (uint16_t)buf[1]);
    }
    return (uint16_t)((uint16_t)buf[0] | ((uint16_t)buf[1] << 8));
}

uint32_t virtio_fs_decode_u32_big(const uint8_t *buf, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(big_endian)
    {
        return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) |
               ((uint32_t)buf[2] << 8) | (uint32_t)buf[3];
    }
    return (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
           ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
}

uint64_t virtio_fs_decode_u64_big(const uint8_t *buf, uint32_t big_endian)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(big_endian)
    {
        uint64_t hi = virtio_fs_decode_u32_big(buf, 1);
        uint64_t lo = virtio_fs_decode_u32_big(buf + 4, 1);
        return (hi << 32) | lo;
    }
    uint64_t lo = virtio_fs_decode_u32_big(buf, 0);
    uint64_t hi = virtio_fs_decode_u32_big(buf + 4, 0);
    return (hi << 32) | lo;
}
