/***************************************************************
 * Name:      ehci.c
 * Purpose:   实现EHCI控制器生命周期、端口、irq与loop
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"
#include <string.h>

bool hs_common_usb_ehci_lock_same(const hs_common_usb_lock_t *a,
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

void hs_common_usb_ehci_update_status_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return;
    }
    bool run = (ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_RS) != 0;
    if(run)
    {
        ehci->usbsts &= ~HS_COMMON_USB_EHCI_USBSTS_HALT;
    }
    else
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_HALT;
    }
    if(run && (ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_PSE) != 0)
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_PSS;
    }
    else
    {
        ehci->usbsts &= ~HS_COMMON_USB_EHCI_USBSTS_PSS;
    }
    if(run && (ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_ASE) != 0)
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ASS;
    }
    else
    {
        ehci->usbsts &= ~HS_COMMON_USB_EHCI_USBSTS_ASS;
    }
}

void hs_common_usb_ehci_update_irq_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return;
    }
    bool level = (ehci->usbsts & ehci->usbintr &
                  HS_COMMON_USB_EHCI_USBSTS_W1C_MASK) != 0;
    if(level != (ehci->flags.irq_level != 0))
    {
        ehci->flags.irq_level = level ? 1u : 0u;
        if(ehci->irq != NULL)
        {
            ehci->irq(ehci->irq_usr, level);
        }
    }
}

void hs_common_usb_ehci_guest_error_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return;
    }
    ehci->flags.guest_error = 1;
    ehci->usbcmd &= ~HS_COMMON_USB_EHCI_USBCMD_RS;
    ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_HSE;
    hs_common_usb_ehci_update_status_locked(ehci);
    hs_common_usb_ehci_update_irq_locked(ehci);
}

void hs_common_usb_ehci_reset_locked(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return;
    }
    ehci->usbcmd = HS_COMMON_USB_EHCI_DEFAULT_USBCMD;
    ehci->usbsts = 0;
    ehci->usbintr = 0;
    ehci->frindex = 0;
    ehci->ctrldssegment = 0;
    ehci->periodiclistbase = 0;
    ehci->asynclistaddr = 0;
    ehci->configflag = 0;
    ehci->flags.iaad_pending = 0;
    ehci->flags.guest_error = 0;
    bool any = false;
    for(uint8_t i = 0; i < HS_COMMON_USB_EHCI_PORTS; i++)
    {
        ehci->portsc[i] = HS_COMMON_USB_EHCI_PORTSC_PPOWER;
        if(ehci->ports[i].flags.initialized && ehci->ports[i].flags.attached &&
           ehci->ports[i].dev != NULL)
        {
            (void)hs_common_usb_port_reset(&ehci->ports[i]);
            ehci->portsc[i] |= HS_COMMON_USB_EHCI_PORTSC_CCS |
                               HS_COMMON_USB_EHCI_PORTSC_CSC;
            any = true;
        }
    }
    if(any)
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_PCD;
    }
    hs_common_usb_ehci_update_status_locked(ehci);
    hs_common_usb_ehci_update_irq_locked(ehci);
}

size_t hs_common_usb_ehci_get_size(void)
{
    return sizeof(hs_common_usb_ehci_t);
}

hs_common_usb_error_t hs_common_usb_ehci_init(hs_common_usb_ehci_t *ehci,
        const hs_common_usb_ehci_config_t *cfg)
{
    if(ehci == NULL || cfg == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    memset(ehci, 0, sizeof(*ehci));
    ehci->mem = cfg->mem;
    ehci->lock = cfg->lock;
    ehci->irq = cfg->irq;
    ehci->irq_usr = cfg->irq_usr;
    ehci->max_qh_per_loop = cfg->max_qh_per_loop ? cfg->max_qh_per_loop : 8u;
    ehci->max_qtd_per_qh = cfg->max_qtd_per_qh ? cfg->max_qtd_per_qh : 4u;
    ehci->uframes_per_loop = cfg->uframes_per_loop ? cfg->uframes_per_loop : 8u;
    for(uint8_t i = 0; i < HS_COMMON_USB_EHCI_PORTS; i++)
    {
        if(hs_common_usb_port_init(&ehci->ports[i], (uint8_t)(i + 1u)) !=
           HS_COMMON_USB_OK)
        {
            return HS_COMMON_USB_ERR_STATE;
        }
    }
    ehci->flags.initialized = 1;
    hs_common_usb_ehci_reset_locked(ehci);
    return HS_COMMON_USB_OK;
}

void hs_common_usb_ehci_deinit(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return;
    }
    if(ehci->flags.initialized && ehci->flags.irq_level != 0 && ehci->irq != NULL)
    {
        ehci->irq(ehci->irq_usr, false);
    }
    memset(ehci, 0, sizeof(*ehci));
}

hs_common_usb_error_t hs_common_usb_ehci_reset(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!ehci->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(ehci->lock.lock != NULL)
    {
        ehci->lock.lock(&ehci->lock);
    }
    hs_common_usb_ehci_reset_locked(ehci);
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_ehci_loop(hs_common_usb_ehci_t *ehci)
{
    if(ehci == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!ehci->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(ehci->lock.lock != NULL)
    {
        ehci->lock.lock(&ehci->lock);
    }
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    if((ehci->usbcmd & HS_COMMON_USB_EHCI_USBCMD_RS) != 0 && !ehci->flags.guest_error)
    {
        uint32_t inc = ehci->uframes_per_loop ? ehci->uframes_per_loop : 8u;
        uint32_t old = ehci->frindex & 0x3fffu;
        uint32_t raw = old + inc;
        if(old < 0x2000u && raw >= 0x2000u)
        {
            ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_FLR;
        }
        ehci->frindex = raw & 0x3fffu;
        hs_common_usb_ehci_sched_periodic_locked(ehci);
        if(!ehci->flags.guest_error)
        {
            hs_common_usb_ehci_sched_async_locked(ehci);
        }
        if(!ehci->flags.guest_error && ehci->flags.iaad_pending)
        {
            ehci->flags.iaad_pending = 0;
            ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_IAA;
        }
        hs_common_usb_ehci_update_irq_locked(ehci);
    }
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
    return err;
}
