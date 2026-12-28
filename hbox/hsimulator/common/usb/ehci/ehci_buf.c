/***************************************************************
 * Name:      ehci_buf.c
 * Purpose:   实现EHCI qTD缓冲区页读写
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"

static hs_common_usb_error_t hs_common_usb_ehci_buf_transfer_locked(
        hs_common_usb_ehci_t *ehci, const uint32_t bufptr[5], uint8_t cpage,
        uint8_t *buf, uint32_t len, bool write)
{
    if(ehci == NULL || bufptr == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(cpage > 4u || len > 4096u)
    {
        return HS_COMMON_USB_ERR_RANGE;
    }
    uint32_t page = cpage;
    uint32_t off = bufptr[0] & 0xfffu;
    uint32_t left = len;
    uint32_t pos = 0;
    while(left != 0)
    {
        if(page > 4u)
        {
            return HS_COMMON_USB_ERR_RANGE;
        }
        uint64_t addr = (uint64_t)(bufptr[page] & 0xfffff000u) + off;
        uint32_t chunk = 4096u - off;
        if(chunk > left)
        {
            chunk = left;
        }
        hs_common_usb_error_t err;
        if(write)
        {
            err = hs_common_usb_guest_mem_write(&ehci->mem, addr, buf + pos, chunk);
        }
        else
        {
            err = hs_common_usb_guest_mem_read(&ehci->mem, addr, buf + pos, chunk);
        }
        if(err != HS_COMMON_USB_OK)
        {
            return err;
        }
        pos += chunk;
        left -= chunk;
        page++;
        off = 0;
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_ehci_buf_read_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, uint8_t *buf, uint32_t len)
{
    return hs_common_usb_ehci_buf_transfer_locked(ehci, bufptr, cpage, buf, len, false);
}

hs_common_usb_error_t hs_common_usb_ehci_buf_write_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, const uint8_t *buf, uint32_t len)
{
    return hs_common_usb_ehci_buf_transfer_locked(ehci, bufptr, cpage,
            (uint8_t *)buf, len, true);
}

void hs_common_usb_ehci_buf_advance(const uint32_t bufptr_in[5], uint8_t *cpage,
        uint16_t *offset, uint32_t len)
{
    if(bufptr_in == NULL || cpage == NULL || offset == NULL)
    {
        return;
    }
    uint32_t total = (bufptr_in[0] & 0xfffu) + len;
    uint32_t page_add = total / 4096u;
    uint32_t new_page = (uint32_t)(*cpage) + page_add;
    if(new_page > 4u)
    {
        new_page = 4u;
    }
    *cpage = (uint8_t)new_page;
    *offset = (uint16_t)(total % 4096u);
}
