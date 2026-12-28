/***************************************************************
 * Name:      xhci_port.c
 * Purpose:   实现XHCI端口操作
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

void hs_common_usb_xhci_port_event_locked(hs_common_usb_xhci_t *xhci, uint8_t port_id)
{
    if(xhci == NULL)
    {
        return;
    }
    xhci->usbsts |= HS_COMMON_USB_XHCI_STS_PCD;
    if((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0 && port_id != 0)
    {
        (void)hs_common_usb_xhci_event_post_locked(xhci,
                (uint64_t)((uint32_t)port_id << 24), 0,
                HS_COMMON_USB_XHCI_TRB_PORT_STATUS_CHANGE, 0, 0, 0);
    }
    hs_common_usb_xhci_update_irq_locked(xhci);
}

static uint32_t hs_common_usb_xhci_speed_code(uint8_t speed)
{
    if(speed == HS_COMMON_USB_SPEED_HIGH)
    {
        return HS_COMMON_USB_XHCI_SPEED_HIGH;
    }
    if(speed == HS_COMMON_USB_SPEED_LOW)
    {
        return HS_COMMON_USB_XHCI_SPEED_LOW;
    }
    return HS_COMMON_USB_XHCI_SPEED_FULL;
}

hs_common_usb_error_t hs_common_usb_xhci_usb_attach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, hs_common_usb_device_t *dev)
{
    if(xhci == NULL || dev == NULL || port_index >= HS_COMMON_USB_XHCI_PORTS)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!xhci->flags.initialized || !dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(hs_common_usb_xhci_lock_same(&xhci->lock, &dev->lock))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(xhci->lock.lock != NULL)
    {
        xhci->lock.lock(&xhci->lock);
    }
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    if(xhci->ports[port_index].flags.attached)
    {
        err = HS_COMMON_USB_ERR_BUSY;
    }
    else
    {
        for(uint8_t i = 0; i < HS_COMMON_USB_XHCI_PORTS; i++)
        {
            if(xhci->ports[i].flags.attached && xhci->ports[i].dev == dev)
            {
                err = HS_COMMON_USB_ERR_BUSY;
                break;
            }
        }
    }
    if(err == HS_COMMON_USB_OK)
    {
        err = hs_common_usb_port_attach(&xhci->ports[port_index], dev);
    }
    if(err == HS_COMMON_USB_OK)
    {
        xhci->portsc[port_index] = HS_COMMON_USB_XHCI_PORTSC_PP |
                HS_COMMON_USB_XHCI_PORTSC_CCS |
                (hs_common_usb_xhci_speed_code(dev->speed) <<
                 HS_COMMON_USB_XHCI_PORTSC_SPEED_SHIFT) |
                ((uint32_t)HS_COMMON_USB_XHCI_PLS_POLLING <<
                 HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) |
                HS_COMMON_USB_XHCI_PORTSC_CSC;
        hs_common_usb_xhci_port_event_locked(xhci, (uint8_t)(port_index + 1u));
    }
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
    return err;
}

hs_common_usb_error_t hs_common_usb_xhci_usb_detach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index)
{
    if(xhci == NULL || port_index >= HS_COMMON_USB_XHCI_PORTS)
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
    bool was = xhci->ports[port_index].flags.attached != 0;
    (void)hs_common_usb_port_detach(&xhci->ports[port_index]);
    xhci->portsc[port_index] = HS_COMMON_USB_XHCI_PORTSC_PP |
            ((uint32_t)HS_COMMON_USB_XHCI_PLS_RX_DETECT <<
             HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) |
            HS_COMMON_USB_XHCI_PORTSC_CSC;
    if(was)
    {
        hs_common_usb_xhci_port_event_locked(xhci, (uint8_t)(port_index + 1u));
    }
    if(xhci->lock.unlock != NULL)
    {
        xhci->lock.unlock(&xhci->lock);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_device_t *hs_common_usb_xhci_port_device_get(hs_common_usb_xhci_t *xhci,
        uint8_t port_index)
{
    if(xhci == NULL || port_index >= HS_COMMON_USB_XHCI_PORTS)
    {
        return NULL;
    }
    return hs_common_usb_port_device_get(&xhci->ports[port_index]);
}

void hs_common_usb_xhci_port_write_locked(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, uint32_t data)
{
    if(xhci == NULL || port_index >= HS_COMMON_USB_XHCI_PORTS)
    {
        return;
    }
    uint32_t old = xhci->portsc[port_index];
    uint32_t v = old;
    v &= ~(data & HS_COMMON_USB_XHCI_PORTSC_W1C_MASK);
    uint32_t rw_mask = HS_COMMON_USB_XHCI_PORTSC_PP |
                       HS_COMMON_USB_XHCI_PORTSC_WCE |
                       HS_COMMON_USB_XHCI_PORTSC_WDE |
                       HS_COMMON_USB_XHCI_PORTSC_WOE |
                       HS_COMMON_USB_XHCI_PORTSC_PIC_MASK;
    v = (v & ~rw_mask) | (data & rw_mask);
    if((data & HS_COMMON_USB_XHCI_PORTSC_LWS) != 0)
    {
        uint32_t new_pls = (data >> HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) & 0xfu;
        uint32_t old_pls = (old >> HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT) & 0xfu;
        if(new_pls == HS_COMMON_USB_XHCI_PLS_U0 || new_pls == HS_COMMON_USB_XHCI_PLS_U3)
        {
            if(new_pls != old_pls)
            {
                v |= HS_COMMON_USB_XHCI_PORTSC_PLC;
            }
            v = (v & ~HS_COMMON_USB_XHCI_PORTSC_PLS_MASK) |
                (new_pls << HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT);
        }
    }
    bool reset_req = (data & (HS_COMMON_USB_XHCI_PORTSC_PR |
                              HS_COMMON_USB_XHCI_PORTSC_WPR)) != 0;
    v &= ~(HS_COMMON_USB_XHCI_PORTSC_PR | HS_COMMON_USB_XHCI_PORTSC_WPR);
    if(reset_req)
    {
        (void)hs_common_usb_port_reset(&xhci->ports[port_index]);
        if(xhci->ports[port_index].flags.attached &&
           xhci->ports[port_index].dev != NULL)
        {
            v &= ~HS_COMMON_USB_XHCI_PORTSC_PLS_MASK;
            v |= HS_COMMON_USB_XHCI_PORTSC_PED | HS_COMMON_USB_XHCI_PORTSC_PRC;
            v = (v & ~HS_COMMON_USB_XHCI_PORTSC_PLS_MASK) |
                ((uint32_t)HS_COMMON_USB_XHCI_PLS_U0 <<
                 HS_COMMON_USB_XHCI_PORTSC_PLS_SHIFT);
            if((data & HS_COMMON_USB_XHCI_PORTSC_WPR) != 0)
            {
                v |= HS_COMMON_USB_XHCI_PORTSC_WRC;
            }
            if((xhci->usbcmd & HS_COMMON_USB_XHCI_CMD_RS) != 0)
            {
                hs_common_usb_xhci_port_event_locked(xhci, (uint8_t)(port_index + 1u));
            }
        }
    }
    xhci->portsc[port_index] = v;
    hs_common_usb_xhci_update_irq_locked(xhci);
}

