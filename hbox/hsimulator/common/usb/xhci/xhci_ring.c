/***************************************************************
 * Name:      xhci_ring.c
 * Purpose:   实现XHCI TRB与环形队列读取
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"

hs_common_usb_error_t hs_common_usb_xhci_trb_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, hs_common_usb_xhci_trb_t *trb)
{
    if(xhci == NULL || trb == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[16];
    hs_common_usb_error_t err = hs_common_usb_guest_mem_read(&xhci->mem, addr, raw,
            sizeof(raw));
    if(err != HS_COMMON_USB_OK)
    {
        return err;
    }
    trb->parameter = hs_common_usb_load_le64(raw + 0);
    trb->status = hs_common_usb_load_le32(raw + 8);
    trb->control = hs_common_usb_load_le32(raw + 12);
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_xhci_trb_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const hs_common_usb_xhci_trb_t *trb)
{
    if(xhci == NULL || trb == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t raw[16];
    hs_common_usb_store_le64(raw + 0, trb->parameter);
    hs_common_usb_store_le32(raw + 8, trb->status);
    hs_common_usb_store_le32(raw + 12, trb->control);
    return hs_common_usb_guest_mem_write(&xhci->mem, addr, raw, sizeof(raw));
}

hs_common_usb_error_t hs_common_usb_xhci_ring_next_locked(hs_common_usb_xhci_t *xhci,
        uint64_t *dequeue, uint8_t *ccs, uint64_t *trb_addr,
        hs_common_usb_xhci_trb_t *trb)
{
    if(xhci == NULL || dequeue == NULL || ccs == NULL || trb_addr == NULL ||
       trb == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint64_t d = *dequeue;
    uint8_t c = *ccs;
    for(uint32_t i = 0; i < 8u; i++)
    {
        hs_common_usb_error_t err = hs_common_usb_xhci_trb_read_locked(xhci, d, trb);
        if(err != HS_COMMON_USB_OK)
        {
            return err;
        }
        if((trb->control & HS_COMMON_USB_XHCI_TRB_CYCLE) != c)
        {
            return HS_COMMON_USB_ERR_NOT_FOUND;
        }
        uint32_t type = (trb->control & HS_COMMON_USB_XHCI_TRB_TYPE_MASK) >>
                        HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT;
        if(type == HS_COMMON_USB_XHCI_TRB_LINK)
        {
            uint64_t next = trb->parameter & ~0x3full;
            if(next == 0)
            {
                return HS_COMMON_USB_ERR_RANGE;
            }
            if((trb->control & HS_COMMON_USB_XHCI_TRB_TC) != 0)
            {
                c ^= 1u;
            }
            d = next;
            continue;
        }
        *trb_addr = d;
        *dequeue = d + 16u;
        *ccs = c;
        return HS_COMMON_USB_OK;
    }
    return HS_COMMON_USB_ERR_RANGE;
}
