/***************************************************************
 * Name:      usb_port.c
 * Purpose:   实现USB端口抽象
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_port.h"
#include <string.h>

hs_common_usb_error_t hs_common_usb_port_init(hs_common_usb_port_t *port, uint8_t port_id)
{
    if(port == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    memset(port, 0, sizeof(*port));
    port->port_id = port_id;
    port->flags.initialized = 1;
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_port_attach(hs_common_usb_port_t *port,
        hs_common_usb_device_t *dev)
{
    if(port == NULL || dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!port->flags.initialized || !dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(port->flags.attached)
    {
        return HS_COMMON_USB_ERR_BUSY;
    }
    hs_common_usb_error_t err = hs_common_usb_device_reset(dev);
    if(err != HS_COMMON_USB_OK)
    {
        return err;
    }
    port->dev = dev;
    port->speed = dev->speed;
    port->flags.attached = 1;
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_port_detach(hs_common_usb_port_t *port)
{
    if(port == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!port->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(port->flags.attached && port->dev != NULL)
    {
        (void)hs_common_usb_device_reset(port->dev);
    }
    port->dev = NULL;
    port->speed = 0;
    port->flags.attached = 0;
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_port_reset(hs_common_usb_port_t *port)
{
    if(port == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!port->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    if(port->flags.attached && port->dev != NULL)
    {
        return hs_common_usb_device_reset(port->dev);
    }
    return HS_COMMON_USB_OK;
}

hs_common_usb_device_t *hs_common_usb_port_device_get(hs_common_usb_port_t *port)
{
    if(port == NULL || !port->flags.initialized || !port->flags.attached)
    {
        return NULL;
    }
    return port->dev;
}
