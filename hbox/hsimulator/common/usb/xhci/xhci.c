/***************************************************************
 * Name:      xhci.c
 * Purpose:   实现XHCI控制器生命周期、端口、loop与中断同步
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

bool hs_common_usb_xhci_lock_same(const hs_common_usb_lock_t *a,
        const hs_common_usb_lock_t *b)
{
    if(a == NULL || b == NULL)
    {
        return false;
    }
    if(a->lock == NULL || b->lock == NULL)
    {
        return false;
    }
    return a->lock == b->lock && a->unlock == b->unlock && a->usr == b->usr;
}

void hs_common_usb_xhci_update_irq_locked(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return;
    }
    bool level = ((xhci->iman & HS_COMMON_USB_XHCI_IMAN_IP) != 0) &&
                 ((xhci->iman & HS_COMMON_USB_XHCI_IMAN_IE) != 0) &&
                 ((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_INTE) != 0);
    if(level != (xhci->flags.irq_level != 0))
    {
        xhci->flags.irq_level = level ? 1u : 0u;
        if(xhci->irq != NULL)
        {
            xhci->irq(xhci->irq_usr, level);
        }
    }
}

void hs_common_usb_xhci_hce_locked(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return;
    }
    xhci->usbsts |= HS_COMMON_USB_XHCI_STS_HCE;
    xhci->flags.guest_error = 1;
}

void hs_common_usb_xhci_reset_locked(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return;
    }
    xhci->usbcmd = 0;
    xhci->usbsts = HS_COMMON_USB_XHCI_STS_HCH;
    xhci->pagesize = 1;
    xhci->dnctrl = 0;
    xhci->crcr_lo = 0;
    xhci->crcr_hi = 0;
    xhci->cmd_dequeue = 0;
    xhci->cmd_ccs = 0;
    xhci->dcbaap = 0;
    xhci->config = 0;
    xhci->mfindex = 0;
    xhci->iman = 0;
    xhci->imod = 0;
    xhci->erstsz = 0;
    xhci->erstba = 0;
    xhci->erdp = 0;
    xhci->er_base = 0;
    xhci->er_size = 0;
    xhci->er_enq_idx = 0;
    xhci->er_deq_idx = 0;
    xhci->er_cycle = 1;
    xhci->flags.cmd_pending = 0;
    xhci->flags.guest_error = 0;
    xhci->flags.er_full = 0;
    xhci->flags.erstba_error = 0;
    xhci->flags.erstba_hce_owned = 0;
    memset(xhci->slots, 0, sizeof(xhci->slots));
    bool any = false;
    for(uint8_t i = 0; i < HS_COMMON_USB_XHCI_PORTS; i++)
    {
        if(xhci->ports[i].flags.initialized && xhci->ports[i].flags.attached &&
           xhci->ports[i].dev != NULL)
        {
            (void)hs_common_usb_port_reset(&xhci->ports[i]);
            xhci->portsc[i] = HS_COMMON_USB_XHCI_PORTSC_PP |
                    HS_COMMON_USB_XHCI_PORTSC_CCS |
                    ((uint32_t)HS_COMMON_USB_XHCI_SPEED_HIGH <<
                     HS_COMMON_USB_XHCI_PORTSC_SPEED_SHIFT) |
                    ((uint32_t)HS_COMMON_USB_XHCI_PLS_POLLING <<
                     HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) |
                    HS_COMMON_USB_XHCI_PORTSC_CSC;
            any = true;
        }
        else
        {
            xhci->portsc[i] = HS_COMMON_USB_XHCI_PORTSC_PP |
                    ((uint32_t)HS_COMMON_USB_XHCI_PLS_RX_DETECT <<
                     HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT);
        }
    }
    if(any)
    {
        xhci->usbsts |= HS_COMMON_USB_XHCI_STS_PCD;
    }
    hs_common_usb_xhci_update_irq_locked(xhci);
}

size_t hs_common_usb_xhci_get_size(void)
{
    return sizeof(hs_common_usb_xhci_t);
}

hs_common_usb_error_t hs_common_usb_xhci_init(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_config_t *cfg)
{
    if(xhci == NULL || cfg == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    memset(xhci, 0, sizeof(*xhci));
    xhci->mem = cfg->mem;
    xhci->lock = cfg->lock;
    xhci->irq = cfg->irq;
    xhci->irq_usr = cfg->irq_usr;
    xhci->max_cmds_per_loop = cfg->max_cmds_per_loop ? cfg->max_cmds_per_loop : 8u;
    xhci->max_trbs_per_loop = cfg->max_trbs_per_loop ? cfg->max_trbs_per_loop : 16u;
    xhci->max_trbs_per_td = cfg->max_trbs_per_td ? cfg->max_trbs_per_td : 8u;
    xhci->uframes_per_loop = cfg->uframes_per_loop ? cfg->uframes_per_loop : 8u;
    for(uint8_t i = 0; i < HS_COMMON_USB_XHCI_PORTS; i++)
    {
        if(hs_common_usb_port_init(&xhci->ports[i], (uint8_t)(i + 1u)) !=
           HS_COMMON_USB_OK)
        {
            return HS_COMMON_USB_ERR_STATE;
        }
    }
    xhci->flags.initialized = 1;
    hs_common_usb_xhci_reset_locked(xhci);
    return HS_COMMON_USB_OK;
}

void hs_common_usb_xhci_deinit(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return;
    }
    if(xhci->flags.initialized && xhci->flags.irq_level != 0 && xhci->irq != NULL)
    {
        xhci->irq(xhci->irq_usr, false);
    }
    memset(xhci, 0, sizeof(*xhci));
}

hs_common_usb_error_t hs_common_usb_xhci_reset(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!xhci->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(xhci->lock.lock != NULL)
    {
        xhci->lock.lock(&xhci->lock);
    }
    hs_common_usb_xhci_reset_locked(xhci);
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_xhci_loop(hs_common_usb_xhci_t *xhci)
{
    if(xhci == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!xhci->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(xhci->lock.lock != NULL)
    {
        xhci->lock.lock(&xhci->lock);
    }
    if((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0 && !xhci->flags.guest_error)
    {
        uint32_t inc = xhci->uframes_per_loop ? xhci->uframes_per_loop : 8u;
        xhci->mfindex = (xhci->mfindex + inc) & 0x3fffu;
        if(xhci->flags.cmd_pending)
        {
            uint32_t budget = xhci->max_cmds_per_loop ? xhci->max_cmds_per_loop : 8u;
            hs_common_usb_xhci_process_commands_locked(xhci, budget);
        }
        if(!xhci->flags.guest_error)
        {
            uint32_t budget = xhci->max_trbs_per_loop ? xhci->max_trbs_per_loop : 16u;
            hs_common_usb_xhci_process_pending_locked(xhci, budget);
        }
        hs_common_usb_xhci_update_irq_locked(xhci);
    }
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
    return HS_COMMON_USB_OK;
}
