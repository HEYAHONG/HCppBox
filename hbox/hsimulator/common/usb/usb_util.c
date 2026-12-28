/***************************************************************
 * Name:      usb_util.c
 * Purpose:   实现USB工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_util.h"

uint16_t hs_common_usb_load_le16(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

uint32_t hs_common_usb_load_le32(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint64_t hs_common_usb_load_le64(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return (uint64_t)hs_common_usb_load_le32(p) |
           ((uint64_t)hs_common_usb_load_le32(p + 4) << 32);
}

void hs_common_usb_store_le16(uint8_t *p, uint16_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
}

void hs_common_usb_store_le32(uint8_t *p, uint32_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

void hs_common_usb_store_le64(uint8_t *p, uint64_t v)
{
    if(p == NULL)
    {
        return;
    }
    hs_common_usb_store_le32(p, (uint32_t)(v & 0xffffffffu));
    hs_common_usb_store_le32(p + 4, (uint32_t)(v >> 32));
}

bool hs_common_usb_range_valid(uint64_t addr, uint64_t len)
{
    if(len == 0)
    {
        return true;
    }
    return addr <= UINT64_MAX - len;
}

bool hs_common_usb_width_valid(uint8_t width)
{
    return width == 1u || width == 2u || width == 4u || width == 8u;
}

bool hs_common_usb_access_aligned(uint64_t offset, uint8_t width)
{
    if(width == 0 || (width & (width - 1u)) != 0)
    {
        return false;
    }
    return (offset & ((uint64_t)width - 1u)) == 0;
}
