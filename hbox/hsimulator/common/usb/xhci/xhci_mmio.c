/***************************************************************
 * Name:      xhci_mmio.c
 * Purpose:   实现XHCI MMIO寄存器访问
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"

static uint32_t hs_common_usb_xhci_crcr_read_locked(hs_common_usb_xhci_t *xhci)
{
    uint32_t low = (uint32_t)(xhci->cmd_dequeue & 0xffffffffu) |
                   (xhci->cmd_ccs ? 1u : 0u) |
                   (xhci->crcr_lo & (HS_COMMON_USB_XHCI_CRCR_CS |
                                     HS_COMMON_USB_XHCI_CRCR_CA |
                                     HS_COMMON_USB_XHCI_CRCR_CRR));
    return low;
}

static uint64_t hs_common_usb_xhci_mmio_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t offset, uint8_t width)
{
    if(offset < 0x40u)
    {
        if(width != 1u && width != 2u && width != 4u)
        {
            return 0;
        }
        if(!hs_common_usb_access_aligned(offset, width) || offset + width > 0x30u)
        {
            return 0;
        }
        uint8_t cap[0x30];
        hs_common_usb_xhci_cap_fill(cap);
        uint64_t v = 0;
        for(uint8_t i = 0; i < width; i++)
        {
            v |= ((uint64_t)cap[offset + i]) << (i * 8u);
        }
        return v;
    }
    if(width != 4u || !hs_common_usb_access_aligned(offset, width))
    {
        return 0;
    }
    switch((uint32_t)offset)
    {
    case HS_COMMON_USB_XHCI_OP_USBCMD:
        return xhci->usbcmd;
    case HS_COMMON_USB_XHCI_OP_USBSTS:
        return xhci->usbsts;
    case HS_COMMON_USB_XHCI_OP_PAGESIZE:
        return xhci->pagesize;
    case HS_COMMON_USB_XHCI_OP_DNCTRL:
        return xhci->dnctrl;
    case HS_COMMON_USB_XHCI_OP_CRCR:
        return hs_common_usb_xhci_crcr_read_locked(xhci);
    case HS_COMMON_USB_XHCI_OP_CRCR + 4u:
        return (uint32_t)(xhci->cmd_dequeue >> 32);
    case HS_COMMON_USB_XHCI_OP_DCBAAP:
        return (uint32_t)(xhci->dcbaap & 0xffffffffu);
    case HS_COMMON_USB_XHCI_OP_DCBAAP + 4u:
        return (uint32_t)(xhci->dcbaap >> 32);
    case HS_COMMON_USB_XHCI_OP_CONFIG:
        return xhci->config;
    case HS_COMMON_USB_XHCI_MFINDEX:
        return xhci->mfindex;
    case HS_COMMON_USB_XHCI_IMAN:
        return xhci->iman;
    case HS_COMMON_USB_XHCI_IMOD:
        return xhci->imod;
    case HS_COMMON_USB_XHCI_ERSTSZ:
        return xhci->erstsz;
    case HS_COMMON_USB_XHCI_ERSTBA:
        return (uint32_t)(xhci->erstba & ~0x3full);
    case HS_COMMON_USB_XHCI_ERSTBA + 4u:
        return (uint32_t)(xhci->erstba >> 32);
    case HS_COMMON_USB_XHCI_ERDP:
        return (uint32_t)(xhci->erdp & 0xffffffffu);
    case HS_COMMON_USB_XHCI_ERDP + 4u:
        return (uint32_t)(xhci->erdp >> 32);
    default:
        break;
    }
    if(offset >= HS_COMMON_USB_XHCI_PORT_BASE &&
       offset < HS_COMMON_USB_XHCI_PORT_BASE +
                (uint64_t)HS_COMMON_USB_XHCI_PORTS * 0x10u)
    {
        uint32_t rel = (uint32_t)(offset - HS_COMMON_USB_XHCI_PORT_BASE);
        if((rel % 0x10u) == 0)
        {
            return xhci->portsc[rel / 0x10u];
        }
        return 0;
    }
    return 0;
}

static void hs_common_usb_xhci_mmio_port_write_locked(hs_common_usb_xhci_t *xhci,
        uint32_t rel, uint32_t data)
{
    if((rel % 0x10u) == 0)
    {
        hs_common_usb_xhci_port_write_locked(xhci, (uint8_t)(rel / 0x10u), data);
    }
}

static void hs_common_usb_xhci_mmio_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t offset, uint8_t width, uint32_t data)
{
    if(offset < 0x40u || width != 4u || !hs_common_usb_access_aligned(offset, width))
    {
        return;
    }
    switch((uint32_t)offset)
    {
    case HS_COMMON_USB_XHCI_OP_USBCMD:
        if((data & HS_COMMON_USB_XHCI_CMD_HCRST) != 0)
        {
            hs_common_usb_xhci_reset_locked(xhci);
            break;
        }
        {
            bool old_rs = (xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0;
            xhci->usbcmd = data & HS_COMMON_USB_XHCI_CMD_WMASK;
            bool new_rs = (xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0;
            if(new_rs)
            {
                xhci->usbsts &= ~HS_COMMON_USB_XHCI_STS_HCH;
            }
            else
            {
                xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCH;
            }
            if(!old_rs && new_rs)
            {
                bool any_csc = false;
                for(uint8_t i = 0; i < HS_COMMON_USB_XHCI_PORTS; i++)
                {
                    if((xhci->portsc[i] & HS_COMMON_USB_XHCI_PORTSC_CSC) != 0)
                    {
                        any_csc = true;
                        (void)hs_common_usb_xhci_event_post_locked(xhci,
                                (uint64_t)((uint32_t)(i + 1u) << 24), 0,
                                HS_COMMON_USB_XHCI_TRB_PORT_STATUS_CHANGE, 0, 0, 0);
                    }
                }
                if(any_csc)
                {
                    xhci->usbsts |= HS_COMMON_USB_XHCI_STS_PCD;
                }
            }
            else if(old_rs && !new_rs)
            {
                xhci->flags.cmd_pending = 0;
                for(uint8_t i = 1; i <= HS_COMMON_USB_XHCI_MAX_SLOTS; i++)
                {
                    xhci->slots[i].pending_mask = 0;
                    for(uint8_t d = 1; d < 32u; d++)
                    {
                        xhci->slots[i].ep[d].flags.pending = 0;
                    }
                }
            }
            hs_common_usb_xhci_update_irq_locked(xhci);
        }
        break;
    case HS_COMMON_USB_XHCI_OP_USBSTS:
        xhci->usbsts &= ~(data & HS_COMMON_USB_XHCI_STS_W1C_MASK);
        hs_common_usb_xhci_update_irq_locked(xhci);
        break;
    case HS_COMMON_USB_XHCI_OP_DNCTRL:
        xhci->dnctrl = data & 0xffffu;
        break;
    case HS_COMMON_USB_XHCI_OP_CRCR:
        xhci->crcr_lo = (data & ~0x38u) |
                        (xhci->crcr_lo & HS_COMMON_USB_XHCI_CRCR_CRR);
        break;
    case HS_COMMON_USB_XHCI_OP_CRCR + 4u:
        {
            bool old_crr = (xhci->crcr_lo & HS_COMMON_USB_XHCI_CRCR_CRR) != 0;
            bool stop_req = old_crr &&
                    (xhci->crcr_lo & (HS_COMMON_USB_XHCI_CRCR_CS |
                                      HS_COMMON_USB_XHCI_CRCR_CA)) != 0;
            xhci->crcr_hi = data;
            xhci->crcr_lo &= ~(HS_COMMON_USB_XHCI_CRCR_CS |
                               HS_COMMON_USB_XHCI_CRCR_CA |
                               HS_COMMON_USB_XHCI_CRCR_CRR);
            if(stop_req)
            {
                xhci->flags.cmd_pending = 0;
                (void)hs_common_usb_xhci_event_post_locked(xhci, 0,
                        ((uint32_t)HS_COMMON_USB_XHCI_CC_COMMAND_RING_STOPPED << 24),
                        HS_COMMON_USB_XHCI_TRB_COMMAND_COMPLETION, 0, 0, 0);
            }
            else
            {
                xhci->cmd_dequeue = ((uint64_t)data << 32) |
                                    (xhci->crcr_lo & ~0x3fu);
                xhci->cmd_ccs = (xhci->crcr_lo & HS_COMMON_USB_XHCI_CRCR_RCS) ? 1u : 0u;
                xhci->flags.cmd_pending = 0;
                if((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0)
                {
                    xhci->crcr_lo |= HS_COMMON_USB_XHCI_CRCR_CRR;
                }
            }
        }
        break;
    case HS_COMMON_USB_XHCI_OP_DCBAAP:
        xhci->dcbaap = (xhci->dcbaap & 0xffffffff00000000ull) |
                       ((uint64_t)(data & ~0x3fu));
        break;
    case HS_COMMON_USB_XHCI_OP_DCBAAP + 4u:
        xhci->dcbaap = (xhci->dcbaap & 0xffffffffull) |
                       ((uint64_t)data << 32);
        break;
    case HS_COMMON_USB_XHCI_OP_CONFIG:
        xhci->config = data & 0xffu;
        break;
    case HS_COMMON_USB_XHCI_MFINDEX:
        break;
    case HS_COMMON_USB_XHCI_IMAN:
        if((data & HS_COMMON_USB_XHCI_IMAN_IP) != 0)
        {
            xhci->iman &= ~HS_COMMON_USB_XHCI_IMAN_IP;
        }
        xhci->iman = (xhci->iman & ~HS_COMMON_USB_XHCI_IMAN_IE) |
                     (data & HS_COMMON_USB_XHCI_IMAN_IE);
        hs_common_usb_xhci_update_irq_locked(xhci);
        break;
    case HS_COMMON_USB_XHCI_IMOD:
        xhci->imod = data;
        break;
    case HS_COMMON_USB_XHCI_ERSTSZ:
        xhci->erstsz = data & 0xffffu;
        if(xhci->erstsz != 1u)
        {
            xhci->er_size = 0;
            xhci->flags.er_full = 0;
        }
        else
        {
            hs_common_usb_xhci_event_configure_locked(xhci);
        }
        break;
    case HS_COMMON_USB_XHCI_ERSTBA:
        xhci->erstba = (xhci->erstba & 0xffffffff00000000ull) |
                       ((uint64_t)(data & ~0x3fu));
        if(xhci->erstsz == 1u)
        {
            hs_common_usb_xhci_event_configure_locked(xhci);
        }
        break;
    case HS_COMMON_USB_XHCI_ERSTBA + 4u:
        xhci->erstba = (xhci->erstba & 0xffffffffull) |
                       ((uint64_t)data << 32);
        if(xhci->erstsz == 1u)
        {
            hs_common_usb_xhci_event_configure_locked(xhci);
        }
        break;
    case HS_COMMON_USB_XHCI_ERDP:
        {
            uint64_t old = xhci->erdp;
            bool old_ehb = (old & HS_COMMON_USB_XHCI_ERDP_EHB) != 0;
            bool clear_ehb = (data & HS_COMMON_USB_XHCI_ERDP_EHB) != 0;
            bool new_ehb = clear_ehb ? false : old_ehb;
            uint32_t low = (data & ~0xfu) | (new_ehb ? HS_COMMON_USB_XHCI_ERDP_EHB : 0u);
            xhci->erdp = (old & 0xffffffff00000000ull) | low;
            if(xhci->er_size != 0 && xhci->er_base != 0)
            {
                uint64_t ptr = xhci->erdp & ~0xfu;
                if(ptr >= xhci->er_base &&
                   ((ptr - xhci->er_base) / 16u) < xhci->er_size)
                {
                    xhci->er_deq_idx = (uint32_t)((ptr - xhci->er_base) / 16u);
                }
                else
                {
                    xhci->er_deq_idx = 0;
                }
            }
            if(clear_ehb)
            {
                if(xhci->er_size == 1u)
                {
                    xhci->flags.er_full = 0;
                }
                bool pending = (xhci->er_size != 0) &&
                        (xhci->er_enq_idx != xhci->er_deq_idx ||
                         xhci->flags.er_full != 0);
                if(pending)
                {
                    xhci->iman |= HS_COMMON_USB_XHCI_IMAN_IP;
                    xhci->erdp |= HS_COMMON_USB_XHCI_ERDP_EHB;
                    xhci->usbsts |= HS_COMMON_USB_XHCI_STS_EINT;
                }
            }
            hs_common_usb_xhci_update_irq_locked(xhci);
        }
        break;
    case HS_COMMON_USB_XHCI_ERDP + 4u:
        xhci->erdp = (xhci->erdp & 0xffffffffull) | ((uint64_t)data << 32);
        if(xhci->er_size != 0 && xhci->er_base != 0)
        {
            uint64_t ptr = xhci->erdp & ~0xfu;
            if(ptr >= xhci->er_base &&
               ((ptr - xhci->er_base) / 16u) < xhci->er_size)
            {
                xhci->er_deq_idx = (uint32_t)((ptr - xhci->er_base) / 16u);
            }
            else
            {
                xhci->er_deq_idx = 0;
            }
        }
        hs_common_usb_xhci_update_irq_locked(xhci);
        break;
    default:
        if(offset >= HS_COMMON_USB_XHCI_PORT_BASE &&
           offset < HS_COMMON_USB_XHCI_PORT_BASE +
                    (uint64_t)HS_COMMON_USB_XHCI_PORTS * 0x10u)
        {
            hs_common_usb_xhci_mmio_port_write_locked(xhci,
                    (uint32_t)(offset - HS_COMMON_USB_XHCI_PORT_BASE), data);
        }
        else if(offset >= HS_COMMON_USB_XHCI_DOORBELL_BASE &&
                offset < HS_COMMON_USB_XHCI_DOORBELL_BASE + 0x1000u)
        {
            uint32_t db = (uint32_t)((offset - HS_COMMON_USB_XHCI_DOORBELL_BASE) / 4u);
            if((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0 && !xhci->flags.guest_error)
            {
                if(db == 0)
                {
                    xhci->flags.cmd_pending = 1;
                    uint32_t budget = xhci->max_cmds_per_loop ? xhci->max_cmds_per_loop : 8u;
                    hs_common_usb_xhci_process_commands_locked(xhci, budget);
                }
                else if(db <= HS_COMMON_USB_XHCI_MAX_SLOTS)
                {
                    hs_common_usb_xhci_slot_t *slot = &xhci->slots[db];
                    uint8_t dci = (uint8_t)(data & 0xffu);
                    if(slot->enabled && dci >= 1u && dci <= 31u &&
                       slot->ep[dci].flags.enabled)
                    {
                        slot->ep[dci].flags.pending = 1;
                        slot->pending_mask |= (1u << dci);
                        uint32_t budget = xhci->max_trbs_per_loop ?
                                          xhci->max_trbs_per_loop : 16u;
                        hs_common_usb_xhci_process_ep_locked(xhci, (uint8_t)db,
                                dci, &budget);
                    }
                }
                hs_common_usb_xhci_update_irq_locked(xhci);
            }
        }
        break;
    }
}

uint64_t hs_common_usb_xhci_mmio_read(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width)
{
    if(xhci == NULL || !xhci->flags.initialized)
    {
        return 0;
    }
    if(xhci->lock.lock != NULL)
    {
        xhci->lock.lock(&xhci->lock);
    }
    uint64_t v = hs_common_usb_xhci_mmio_read_locked(xhci, offset, width);
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
    return v;
}

void hs_common_usb_xhci_mmio_write(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width, uint64_t data)
{
    if(xhci == NULL || !xhci->flags.initialized)
    {
        return;
    }
    if(xhci->lock.lock != NULL)
    {
        xhci->lock.lock(&xhci->lock);
    }
    hs_common_usb_xhci_mmio_write_locked(xhci, offset, width, (uint32_t)data);
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
}
