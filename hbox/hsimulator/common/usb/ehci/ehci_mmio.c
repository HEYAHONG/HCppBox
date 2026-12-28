/***************************************************************
 * Name:      ehci_mmio.c
 * Purpose:   实现EHCI MMIO寄存器访问
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"

static uint64_t hs_common_usb_ehci_mmio_read_locked(hs_common_usb_ehci_t *ehci,
        uint64_t offset, uint8_t width)
{
    if(offset < 0x10u)
    {
        if(width != 1u && width != 2u && width != 4u)
        {
            return 0;
        }
        if(!hs_common_usb_access_aligned(offset, width) ||
           offset + width > 0x10u)
        {
            return 0;
        }
        uint8_t cap[16];
        hs_common_usb_store_le32(cap + 0, HS_COMMON_USB_EHCI_CAP_DWORD0);
        hs_common_usb_store_le32(cap + 4, HS_COMMON_USB_EHCI_HCSPARAMS_VALUE);
        hs_common_usb_store_le32(cap + 8, HS_COMMON_USB_EHCI_HCCPARAMS_VALUE);
        hs_common_usb_store_le32(cap + 12, 0);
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
    case HS_COMMON_USB_EHCI_REG_USBCMD:
        return ehci->usbcmd;
    case HS_COMMON_USB_EHCI_REG_USBSTS:
        return ehci->usbsts;
    case HS_COMMON_USB_EHCI_REG_USBINTR:
        return ehci->usbintr;
    case HS_COMMON_USB_EHCI_REG_FRINDEX:
        return ehci->frindex;
    case HS_COMMON_USB_EHCI_REG_CTRLDSSEGMENT:
        return ehci->ctrldssegment;
    case HS_COMMON_USB_EHCI_REG_PERIODICLISTBASE:
        return ehci->periodiclistbase;
    case HS_COMMON_USB_EHCI_REG_ASYNCLISTADDR:
        return ehci->asynclistaddr;
    case HS_COMMON_USB_EHCI_REG_CONFIGFLAG:
        return ehci->configflag;
    default:
        if(offset >= HS_COMMON_USB_EHCI_REG_PORTSC_BASE &&
           offset < HS_COMMON_USB_EHCI_REG_PORTSC_BASE +
                   4u * HS_COMMON_USB_EHCI_PORTS)
        {
            uint32_t idx = (uint32_t)((offset - HS_COMMON_USB_EHCI_REG_PORTSC_BASE) / 4u);
            return ehci->portsc[idx];
        }
        return 0;
    }
}

static void hs_common_usb_ehci_mmio_write_locked(hs_common_usb_ehci_t *ehci,
        uint64_t offset, uint8_t width, uint32_t data)
{
    if(offset < 0x10u || width != 4u || !hs_common_usb_access_aligned(offset, width))
    {
        return;
    }
    switch((uint32_t)offset)
    {
    case HS_COMMON_USB_EHCI_REG_USBCMD:
        if((data & HS_COMMON_USB_EHCI_USBCMD_HCRESET) != 0)
        {
            hs_common_usb_ehci_reset_locked(ehci);
            break;
        }
        if((data & HS_COMMON_USB_EHCI_USBCMD_IAAD) != 0)
        {
            ehci->flags.iaad_pending = 1;
        }
        ehci->usbcmd = data & HS_COMMON_USB_EHCI_USBCMD_WMASK;
        hs_common_usb_ehci_update_status_locked(ehci);
        hs_common_usb_ehci_update_irq_locked(ehci);
        break;
    case HS_COMMON_USB_EHCI_REG_USBSTS:
        ehci->usbsts &= ~(data & HS_COMMON_USB_EHCI_USBSTS_W1C_MASK);
        hs_common_usb_ehci_update_status_locked(ehci);
        hs_common_usb_ehci_update_irq_locked(ehci);
        break;
    case HS_COMMON_USB_EHCI_REG_USBINTR:
        ehci->usbintr = data & HS_COMMON_USB_EHCI_USBSTS_W1C_MASK;
        hs_common_usb_ehci_update_irq_locked(ehci);
        break;
    case HS_COMMON_USB_EHCI_REG_FRINDEX:
        ehci->frindex = data & 0x3fffu;
        break;
    case HS_COMMON_USB_EHCI_REG_CTRLDSSEGMENT:
        ehci->ctrldssegment = data;
        break;
    case HS_COMMON_USB_EHCI_REG_PERIODICLISTBASE:
        ehci->periodiclistbase = data & 0xfffff000u;
        break;
    case HS_COMMON_USB_EHCI_REG_ASYNCLISTADDR:
        ehci->asynclistaddr = data & 0xffffffe0u;
        break;
    case HS_COMMON_USB_EHCI_REG_CONFIGFLAG:
        ehci->configflag = data & 1u;
        break;
    default:
        if(offset >= HS_COMMON_USB_EHCI_REG_PORTSC_BASE &&
           offset < HS_COMMON_USB_EHCI_REG_PORTSC_BASE +
                   4u * HS_COMMON_USB_EHCI_PORTS)
        {
            uint8_t idx = (uint8_t)((offset - HS_COMMON_USB_EHCI_REG_PORTSC_BASE) / 4u);
            hs_common_usb_ehci_port_write_locked(ehci, idx, data);
        }
        break;
    }
}

uint64_t hs_common_usb_ehci_mmio_read(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width)
{
    if(ehci == NULL || !ehci->flags.initialized)
    {
        return 0;
    }
    if(ehci->lock.lock != NULL)
    {
        ehci->lock.lock(&ehci->lock);
    }
    uint64_t v = hs_common_usb_ehci_mmio_read_locked(ehci, offset, width);
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
    return v;
}

void hs_common_usb_ehci_mmio_write(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width, uint64_t data)
{
    if(ehci == NULL || !ehci->flags.initialized)
    {
        return;
    }
    if(ehci->lock.lock != NULL)
    {
        ehci->lock.lock(&ehci->lock);
    }
    hs_common_usb_ehci_mmio_write_locked(ehci, offset, width, (uint32_t)data);
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
}
