/***************************************************************
 * Name:      usb_guest_mem.c
 * Purpose:   实现USB guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_guest_mem.h"
#include "usb_util.h"

hs_common_usb_error_t hs_common_usb_guest_mem_read(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, void *buf, size_t len)
{
    if(m == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(len == 0)
    {
        return HS_COMMON_USB_OK;
    }
    if(m->read == NULL)
    {
        return HS_COMMON_USB_ERR_IO;
    }
    if(!hs_common_usb_range_valid(addr, len))
    {
        return HS_COMMON_USB_ERR_RANGE;
    }
    if(!m->read(m->usr, addr, (uint8_t *)buf, len))
    {
        return HS_COMMON_USB_ERR_IO;
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_guest_mem_write(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, const void *buf, size_t len)
{
    if(m == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(len == 0)
    {
        return HS_COMMON_USB_OK;
    }
    if(m->write == NULL)
    {
        return HS_COMMON_USB_ERR_IO;
    }
    if(!hs_common_usb_range_valid(addr, len))
    {
        return HS_COMMON_USB_ERR_RANGE;
    }
    if(!m->write(m->usr, addr, (const uint8_t *)buf, len))
    {
        return HS_COMMON_USB_ERR_IO;
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_guest_mem_read_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t b[2];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(m, addr, b, sizeof(b));
    if(err == HS_COMMON_USB_OK)
    {
        *val = hs_common_usb_load_le16(b);
    }
    return err;
}

hs_common_usb_error_t hs_common_usb_guest_mem_read_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t b[4];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(m, addr, b, sizeof(b));
    if(err == HS_COMMON_USB_OK)
    {
        *val = hs_common_usb_load_le32(b);
    }
    return err;
}

hs_common_usb_error_t hs_common_usb_guest_mem_read_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t *val)
{
    if(val == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t b[8];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(m, addr, b, sizeof(b));
    if(err == HS_COMMON_USB_OK)
    {
        *val = hs_common_usb_load_le64(b);
    }
    return err;
}

hs_common_usb_error_t hs_common_usb_guest_mem_write_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t val)
{
    uint8_t b[2];
    hs_common_usb_store_le16(b, val);
    return hs_common_usb_guest_mem_write(m, addr, b, sizeof(b));
}

hs_common_usb_error_t hs_common_usb_guest_mem_write_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t val)
{
    uint8_t b[4];
    hs_common_usb_store_le32(b, val);
    return hs_common_usb_guest_mem_write(m, addr, b, sizeof(b));
}

hs_common_usb_error_t hs_common_usb_guest_mem_write_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t val)
{
    uint8_t b[8];
    hs_common_usb_store_le64(b, val);
    return hs_common_usb_guest_mem_write(m, addr, b, sizeof(b));
}
