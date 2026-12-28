/***************************************************************
 * Name:      ehci_sched.c
 * Purpose:   实现EHCI异步与周期调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"

static bool hs_common_usb_ehci_is_qh_link(uint32_t link)
{
    if((link & 1u) != 0)
    {
        return false;
    }
    return ((link >> 1) & 0x3u) == HS_COMMON_USB_EHCI_QH_TYPE_QH;
}

static void hs_common_usb_ehci_sched_chain_locked(hs_common_usb_ehci_t *ehci,
        uint32_t start_link, bool periodic)
{
    uint32_t link = start_link;
    uint32_t max_qh = ehci->max_qh_per_loop ? ehci->max_qh_per_loop : 8u;
    if(max_qh > 32u)
    {
        max_qh = 32u;
    }
    for(uint32_t i = 0; i < max_qh && !ehci->flags.guest_error; i++)
    {
        if(!hs_common_usb_ehci_is_qh_link(link))
        {
            break;
        }
        uint32_t qh_addr = link & ~0x1fu;
        if(qh_addr == 0)
        {
            break;
        }
        hs_common_usb_ehci_qh_t qh;
        if(hs_common_usb_ehci_qh_read_locked(ehci, qh_addr, &qh) != HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            break;
        }
        uint32_t next_link = qh.next;
        bool process = true;
        if(!periodic && (qh.epchar & HS_COMMON_USB_EHCI_QH_EPCHAR_H) != 0)
        {
            if((ehci->usbsts & HS_COMMON_USB_EHCI_USBSTS_REC) != 0)
            {
                ehci->usbsts &= ~HS_COMMON_USB_EHCI_USBSTS_REC;
            }
            else
            {
                process = false;
            }
        }
        if(process)
        {
            uint32_t budget = ehci->max_qtd_per_qh ? ehci->max_qtd_per_qh : 4u;
            (void)hs_common_usb_ehci_process_qh_locked(ehci, qh_addr, periodic, budget);
            if(ehci->flags.guest_error)
            {
                break;
            }
        }
        if(hs_common_usb_ehci_is_qh_link(next_link) &&
           (next_link & ~0x1fu) == qh_addr)
        {
            break;
        }
        link = next_link;
    }
}

void hs_common_usb_ehci_sched_periodic_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL || ehci->flags.guest_error)
    {
        return;
    }
    if((ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_RS) == 0 ||
       (ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_PSE) == 0 ||
       ehci->periodiclistbase == 0)
    {
        return;
    }
    uint32_t frame = (ehci->frindex >> 3) & 0x3ffu;
    uint64_t addr = (uint64_t)(ehci->periodiclistbase & 0xfffff000u) +
                    (uint64_t)frame * 4u;
    uint32_t entry = 0;
    if(hs_common_usb_guest_mem_read_u32(&ehci->mem, addr, &entry) != HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return;
    }
    hs_common_usb_ehci_sched_chain_locked(ehci, entry, true);
}

void hs_common_usb_ehci_sched_async_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL || ehci->flags.guest_error)
    {
        return;
    }
    if((ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_RS) == 0 ||
       (ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_ASE) == 0 ||
       (ehci->asynclistaddr & ~0x1fu) == 0)
    {
        return;
    }
    ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_REC;
    uint32_t start = ehci->asynclistaddr & ~0x1fu;
    uint32_t link = (start | (HS_COMMON_USB_EHCI_QH_TYPE_QH << 1));
    hs_common_usb_ehci_sched_chain_locked(ehci, link, false);
}
