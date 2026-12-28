/***************************************************************
 * Name:      xhci_event.c
 * Purpose:   实现XHCI事件环配置与事件投递
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

void hs_common_usb_xhci_event_configure_locked(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return;
    }
    if(xhci->erstsz != 1u)
    {
        xhci->er_size = 0;
        xhci->flags.er_full = 0;
        return;
    }
    uint64_t erst_addr = xhci->erstba & ~0x3full;
    uint8_t raw[16];
    bool fail = false;
    if(erst_addr == 0 ||
       hs_common_usb_guest_mem_read(&xhci->mem, erst_addr, raw, sizeof(raw)) !=
       HS_COMMON_USB_OK)
    {
        fail = true;
    }
    uint64_t seg_base = 0;
    uint32_t seg_size = 0;
    if(!fail)
    {
        seg_base = hs_common_usb_load_le64(raw);
        seg_size = hs_common_usb_load_le16(raw + 8);
        if(seg_base == 0 || seg_size < 16u || seg_size > 4096u)
        {
            fail = true;
        }
    }
    if(fail)
    {
        xhci->er_size = 0;
        xhci->flags.erstba_error = 1;
        if((xhci->usbsts & HS_COMMON_USB_XHCI_STS_HCE) == 0)
        {
            xhci->flags.erstba_hce_owned = 1;
        }
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
        hs_common_usb_xhci_update_irq_locked(xhci);
        return;
    }
    bool had_err = xhci->flags.erstba_error != 0;
    bool owned = xhci->flags.erstba_hce_owned != 0;
    xhci->er_base = seg_base & ~0x3full;
    xhci->er_size = seg_size;
    xhci->er_enq_idx = 0;
    xhci->er_deq_idx = 0;
    xhci->er_cycle = 1;
    xhci->flags.er_full = 0;
    xhci->flags.erstba_error = 0;
    xhci->flags.erstba_hce_owned = 0;
    if(had_err && owned)
    {
        xhci->usbsts &= ~HS_COMMON_USB_XHCI_STS_HCE;
    }
    hs_common_usb_xhci_update_irq_locked(xhci);
}

bool hs_common_usb_xhci_event_post_locked(hs_common_usb_xhci_t *xhci,
        uint64_t parameter, uint32_t status, uint8_t type, uint8_t slot_id,
        uint8_t ep_id, uint32_t flags)
{
    if(xhci == NULL)
    {
        return false;
    }
    if(xhci->er_size == 0)
    {
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
        hs_common_usb_xhci_update_irq_locked(xhci);
        return false;
    }
    if(xhci->flags.er_full)
    {
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
        hs_common_usb_xhci_update_irq_locked(xhci);
        return false;
    }
    if(xhci->er_size > 1u &&
       ((xhci->er_enq_idx + 1u) % xhci->er_size) == xhci->er_deq_idx)
    {
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
        hs_common_usb_xhci_update_irq_locked(xhci);
        return false;
    }
    hs_common_usb_xhci_trb_t trb;
    memset(&trb, 0, sizeof(trb));
    trb.parameter = parameter;
    trb.status = status;
    trb.control = ((uint32_t)slot_id << 24) |
                  ((uint32_t)ep_id << 16) |
                  (flags & 4u) |
                  (((uint32_t)type) << HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT) |
                  (xhci->er_cycle ? 1u : 0u);
    uint64_t addr = xhci->er_base + (uint64_t)xhci->er_enq_idx * 16u;
    if(hs_common_usb_xhci_trb_write_locked(xhci, addr, &trb) != HS_COMMON_USB_OK)
    {
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
        xhci->flags.guest_error = 1;
        hs_common_usb_xhci_update_irq_locked(xhci);
        return false;
    }
    if(xhci->er_size == 1u)
    {
        xhci->flags.er_full = 1;
    }
    xhci->er_enq_idx++;
    if(xhci->er_enq_idx >= xhci->er_size)
    {
        xhci->er_enq_idx = 0;
        xhci->er_cycle ^= 1u;
    }
    xhci->iman |= HS_COMMON_USB_XHCI_IMAN_IP;
    xhci->erdp |= HS_COMMON_USB_XHCI_ERDP_EHB;
    xhci->usbsts |= HS_COMMON_USB_XHCI_STS_EINT;
    hs_common_usb_xhci_update_irq_locked(xhci);
    return true;
}
