/***************************************************************
 * Name:      ehci_port.c
 * Purpose:   实现EHCI端口操作
 **************************************************************/
#include "ehci_internal.h"

hs_common_usb_error_t hs_common_usb_ehci_usb_attach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, hs_common_usb_device_t *dev)
{
    if(ehci == NULL || dev == NULL || port_index >= HS_COMMON_USB_EHCI_PORTS)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!ehci->flags.initialized || !dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(hs_common_usb_ehci_lock_same(&ehci->lock, &dev->lock))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(ehci->lock.lock != NULL)
    {
        ehci->lock.lock(&ehci->lock);
    }
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    if(ehci->ports[port_index].flags.attached)
    {
        err = HS_COMMON_USB_ERR_BUSY;
    }
    else
    {
        for(uint8_t i = 0; i < HS_COMMON_USB_EHCI_PORTS; i++)
        {
            if(ehci->ports[i].flags.attached && ehci->ports[i].dev == dev)
            {
                err = HS_COMMON_USB_ERR_BUSY;
                break;
            }
        }
    }
    if(err == HS_COMMON_USB_OK)
    {
        err = hs_common_usb_port_attach(&ehci->ports[port_index], dev);
    }
    if(err == HS_COMMON_USB_OK)
    {
        ehci->portsc[port_index] =
            (ehci->portsc[port_index] & (HS_COMMON_USB_EHCI_PORTSC_PIC_MASK |
                                        HS_COMMON_USB_EHCI_PORTSC_PTC_MASK |
                                        HS_COMMON_USB_EHCI_PORTSC_WK_MASK)) |
            HS_COMMON_USB_EHCI_PORTSC_PPOWER |
            HS_COMMON_USB_EHCI_PORTSC_CCS |
            HS_COMMON_USB_EHCI_PORTSC_CSC;
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_PCD;
        hs_common_usb_ehci_update_irq_locked(ehci);
    }
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
    return err;
}

hs_common_usb_error_t hs_common_usb_ehci_usb_detach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index)
{
    if(ehci == NULL || port_index >= HS_COMMON_USB_EHCI_PORTS)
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
    (void)hs_common_usb_port_detach(&ehci->ports[port_index]);
    ehci->portsc[port_index] =
        (ehci->portsc[port_index] & (HS_COMMON_USB_EHCI_PORTSC_PIC_MASK |
                                    HS_COMMON_USB_EHCI_PORTSC_PTC_MASK |
                                    HS_COMMON_USB_EHCI_PORTSC_WK_MASK)) |
        HS_COMMON_USB_EHCI_PORTSC_PPOWER |
        HS_COMMON_USB_EHCI_PORTSC_CSC;
    ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_PCD;
    hs_common_usb_ehci_update_irq_locked(ehci);
    if(ehci->lock.unlock != NULL)
    {
        ehci->lock.unlock(&ehci->lock);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_device_t *hs_common_usb_ehci_port_device_get(hs_common_usb_ehci_t *ehci,
        uint8_t port_index)
{
    if(ehci == NULL || port_index >= HS_COMMON_USB_EHCI_PORTS)
    {
        return NULL;
    }
    return hs_common_usb_port_device_get(&ehci->ports[port_index]);
}

void hs_common_usb_ehci_port_write_locked(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, uint32_t data)
{
    if(ehci == NULL || port_index >= HS_COMMON_USB_EHCI_PORTS)
    {
        return;
    }
    uint32_t old = ehci->portsc[port_index];
    uint32_t v = old;
    v &= ~(data & (HS_COMMON_USB_EHCI_PORTSC_CSC |
                   HS_COMMON_USB_EHCI_PORTSC_PEDC |
                   HS_COMMON_USB_EHCI_PORTSC_OCC));
    if((old & HS_COMMON_USB_EHCI_PORTSC_PED) != 0 &&
       (data & HS_COMMON_USB_EHCI_PORTSC_PED) == 0)
    {
        v &= ~HS_COMMON_USB_EHCI_PORTSC_PED;
    }
    v = (v & ~HS_COMMON_USB_EHCI_PORTSC_WRITE_MASK) |
        (data & HS_COMMON_USB_EHCI_PORTSC_WRITE_MASK);
    if((old & HS_COMMON_USB_EHCI_PORTSC_FPRES) != 0 &&
       (data & HS_COMMON_USB_EHCI_PORTSC_FPRES) == 0)
    {
        v &= ~HS_COMMON_USB_EHCI_PORTSC_SUSPEND;
    }
    bool old_preset = (old & HS_COMMON_USB_EHCI_PORTSC_PRESET) != 0;
    bool req_preset = (data & HS_COMMON_USB_EHCI_PORTSC_PRESET) != 0;
    bool reset_done = false;
    if(req_preset)
    {
        v |= HS_COMMON_USB_EHCI_PORTSC_PRESET;
    }
    else if(old_preset)
    {
        v &= ~HS_COMMON_USB_EHCI_PORTSC_PRESET;
        (void)hs_common_usb_port_reset(&ehci->ports[port_index]);
        if(ehci->ports[port_index].flags.attached &&
           ehci->ports[port_index].dev != NULL)
        {
            v |= HS_COMMON_USB_EHCI_PORTSC_PED |
                 HS_COMMON_USB_EHCI_PORTSC_PEDC;
            v &= ~(HS_COMMON_USB_EHCI_PORTSC_CSC |
                   HS_COMMON_USB_EHCI_PORTSC_SUSPEND |
                   HS_COMMON_USB_EHCI_PORTSC_FPRES |
                   HS_COMMON_USB_EHCI_PORTSC_PRESET);
        }
        else
        {
            v &= ~(HS_COMMON_USB_EHCI_PORTSC_PED |
                   HS_COMMON_USB_EHCI_PORTSC_PRESET);
        }
        reset_done = true;
    }
    else
    {
        v &= ~HS_COMMON_USB_EHCI_PORTSC_PRESET;
    }
    v |= HS_COMMON_USB_EHCI_PORTSC_PPOWER;
    if(ehci->ports[port_index].flags.attached)
    {
        v |= HS_COMMON_USB_EHCI_PORTSC_CCS;
    }
    else
    {
        v &= ~HS_COMMON_USB_EHCI_PORTSC_CCS;
    }
    ehci->portsc[port_index] = v;
    if(reset_done)
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_PCD;
        hs_common_usb_ehci_update_irq_locked(ehci);
    }
}

