/***************************************************************
 * Name:      usb_device.c
 * Purpose:   实现USB设备生命周期与端点分发
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_device.h"
#include "usb_util.h"
#include <string.h>

size_t hs_common_usb_device_get_size(void)
{
    return sizeof(hs_common_usb_device_t);
}

hs_common_usb_error_t hs_common_usb_device_init(hs_common_usb_device_t *dev,
        const hs_common_usb_device_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->ops == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->ops = cfg->ops;
    dev->usr = cfg->usr;
    dev->lock = cfg->lock;
    dev->speed = cfg->speed;
    dev->flags.initialized = 1;
    return HS_COMMON_USB_OK;
}

void hs_common_usb_device_deinit(hs_common_usb_device_t *dev)
{
    if(dev != NULL)
    {
        memset(dev, 0, sizeof(*dev));
    }
}

void hs_common_usb_device_lock(hs_common_usb_device_t *dev)
{
    if(dev != NULL && dev->lock.lock != NULL)
    {
        dev->lock.lock(&dev->lock);
    }
}

void hs_common_usb_device_unlock(hs_common_usb_device_t *dev)
{
    if(dev != NULL && dev->lock.unlock != NULL)
    {
        dev->lock.unlock(&dev->lock);
    }
}

void hs_common_usb_device_reset_locked(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->address = 0;
    dev->configuration = 0;
    dev->ep_halt_in = 0;
    dev->ep_halt_out = 0;
    dev->flags.suspended = 0;
    dev->flags.remote_wakeup = 0;
    if(dev->ops != NULL && dev->ops->reset != NULL)
    {
        dev->ops->reset(dev);
    }
}

hs_common_usb_error_t hs_common_usb_device_reset(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    hs_common_usb_device_lock(dev);
    hs_common_usb_device_reset_locked(dev);
    hs_common_usb_device_unlock(dev);
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_device_loop(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    hs_common_usb_device_lock(dev);
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    if(dev->ops != NULL && dev->ops->loop != NULL)
    {
        err = dev->ops->loop(dev);
    }
    hs_common_usb_device_unlock(dev);
    return err;
}

uint8_t hs_common_usb_device_address_get(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_usb_device_lock(dev);
    uint8_t v = dev->address;
    hs_common_usb_device_unlock(dev);
    return v;
}

uint8_t hs_common_usb_device_configuration_get(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    hs_common_usb_device_lock(dev);
    uint8_t v = dev->configuration;
    hs_common_usb_device_unlock(dev);
    return v;
}

bool hs_common_usb_device_remote_wakeup_get(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_usb_device_lock(dev);
    bool v = dev->flags.remote_wakeup != 0;
    hs_common_usb_device_unlock(dev);
    return v;
}

bool hs_common_usb_device_endpoint_halt_get(hs_common_usb_device_t *dev, uint8_t ep_addr)
{
    if(dev == NULL)
    {
        return false;
    }
    uint8_t ep = ep_addr & HS_COMMON_USB_EP_NUM_MASK;
    if(ep == 0 || ep > 15u)
    {
        return false;
    }
    hs_common_usb_device_lock(dev);
    bool v = ((ep_addr & HS_COMMON_USB_EP_DIR_IN) != 0) ?
             ((dev->ep_halt_in & (1u << ep)) != 0) :
             ((dev->ep_halt_out & (1u << ep)) != 0);
    hs_common_usb_device_unlock(dev);
    return v;
}

bool hs_common_usb_device_initialized(const hs_common_usb_device_t *dev)
{
    return dev != NULL && dev->flags.initialized != 0;
}

hs_common_usb_error_t hs_common_usb_device_endpoint_in(hs_common_usb_device_t *dev,
        uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual)
{
    if(dev == NULL || actual == NULL || (buf == NULL && max_len != 0))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    *actual = 0;
    if((ep_addr & HS_COMMON_USB_EP_DIR_IN) == 0 ||
       (ep_addr & HS_COMMON_USB_EP_NUM_MASK) == 0)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    hs_common_usb_device_lock(dev);
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    uint8_t ep = ep_addr & HS_COMMON_USB_EP_NUM_MASK;
    if((dev->ep_halt_in & (1u << ep)) != 0)
    {
        err = HS_COMMON_USB_ERR_STALL;
    }
    else if(dev->ops == NULL || dev->ops->endpoint_in == NULL)
    {
        err = HS_COMMON_USB_ERR_STALL;
    }
    else
    {
        err = dev->ops->endpoint_in(dev, ep_addr, buf, max_len, actual);
        if(err == HS_COMMON_USB_OK && *actual > max_len)
        {
            err = HS_COMMON_USB_ERR_IO;
        }
    }
    hs_common_usb_device_unlock(dev);
    return err;
}

hs_common_usb_error_t hs_common_usb_device_endpoint_out(hs_common_usb_device_t *dev,
        uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual)
{
    if(dev == NULL || actual == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    *actual = 0;
    if((ep_addr & HS_COMMON_USB_EP_DIR_IN) != 0 ||
       (ep_addr & HS_COMMON_USB_EP_NUM_MASK) == 0)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    hs_common_usb_device_lock(dev);
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    uint8_t ep = ep_addr & HS_COMMON_USB_EP_NUM_MASK;
    if((dev->ep_halt_out & (1u << ep)) != 0)
    {
        err = HS_COMMON_USB_ERR_STALL;
    }
    else if(dev->ops == NULL || dev->ops->endpoint_out == NULL)
    {
        err = HS_COMMON_USB_ERR_STALL;
    }
    else
    {
        err = dev->ops->endpoint_out(dev, ep_addr, buf, len, actual);
        if(err == HS_COMMON_USB_OK && *actual > len)
        {
            err = HS_COMMON_USB_ERR_IO;
        }
    }
    hs_common_usb_device_unlock(dev);
    return err;
}
