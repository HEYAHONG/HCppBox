/***************************************************************
 * Name:      usb_device_control.c
 * Purpose:   实现USB设备控制请求与标准请求
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_device.h"
#include "usb_util.h"
#include <string.h>

bool hs_common_usb_setup_parse(const uint8_t setup[8], hs_common_usb_setup_t *out)
{
    if(setup == NULL || out == NULL)
    {
        return false;
    }
    out->request_type = setup[0];
    out->request = setup[1];
    out->value = hs_common_usb_load_le16(setup + 2);
    out->index = hs_common_usb_load_le16(setup + 4);
    out->length = hs_common_usb_load_le16(setup + 6);
    return true;
}

void hs_common_usb_setup_pack(const hs_common_usb_setup_t *setup, uint8_t out[8])
{
    if(setup == NULL || out == NULL)
    {
        return;
    }
    out[0] = setup->request_type;
    out[1] = setup->request;
    hs_common_usb_store_le16(out + 2, setup->value);
    hs_common_usb_store_le16(out + 4, setup->index);
    hs_common_usb_store_le16(out + 6, setup->length);
}

static hs_common_usb_error_t hs_common_usb_device_control_in(
        const hs_common_usb_setup_t *setup, uint8_t *data, size_t *actual,
        const uint8_t *src, size_t len)
{
    size_t max = setup->length;
    if(max > len)
    {
        max = len;
    }
    if(max != 0 && data == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(max != 0)
    {
        memcpy(data, src, max);
    }
    *actual = max;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t hs_common_usb_device_control_standard_locked(
        hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup,
        uint8_t *data, size_t *actual)
{
    uint8_t dir_in = (setup->request_type & HS_COMMON_USB_REQ_TYPE_DIR_IN);
    uint8_t recip = setup->request_type & HS_COMMON_USB_REQ_TYPE_RECIP_MASK;
    switch(setup->request)
    {
    case HS_COMMON_USB_REQ_GET_DESCRIPTOR:
        if(!dir_in || recip != HS_COMMON_USB_REQ_RECIP_DEVICE)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        return hs_common_usb_device_get_descriptor_locked(dev, setup, data, actual);
    case HS_COMMON_USB_REQ_SET_ADDRESS:
        if(dir_in || recip != HS_COMMON_USB_REQ_RECIP_DEVICE || setup->index != 0 || setup->length != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if((setup->value & 0xff80u) != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        dev->address = (uint8_t)(setup->value & 0x7fu);
        *actual = 0;
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_REQ_SET_CONFIGURATION:
        if(dir_in || recip != HS_COMMON_USB_REQ_RECIP_DEVICE || setup->index != 0 ||
           setup->length != 0 || (setup->value & 0xff00u) != 0 || setup->value > 1u)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        dev->configuration = (uint8_t)(setup->value & 0xffu);
        *actual = 0;
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_REQ_GET_CONFIGURATION:
        if(!dir_in || recip != HS_COMMON_USB_REQ_RECIP_DEVICE || setup->value != 0 ||
           setup->index != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        {
            uint8_t v = dev->configuration;
            return hs_common_usb_device_control_in(setup, data, actual, &v, 1);
        }
    case HS_COMMON_USB_REQ_GET_STATUS:
        if(!dir_in)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(recip == HS_COMMON_USB_REQ_RECIP_DEVICE)
        {
            uint8_t v[2];
            uint16_t st = dev->flags.remote_wakeup ? 0x0002u : 0u;
            hs_common_usb_store_le16(v, st);
            return hs_common_usb_device_control_in(setup, data, actual, v, 2);
        }
        if(recip == HS_COMMON_USB_REQ_RECIP_INTERFACE)
        {
            uint8_t v[2] = {0, 0};
            return hs_common_usb_device_control_in(setup, data, actual, v, 2);
        }
        if(recip == HS_COMMON_USB_REQ_RECIP_ENDPOINT)
        {
            uint8_t ep = (uint8_t)(setup->index & 0xffu);
            uint8_t num = ep & HS_COMMON_USB_EP_NUM_MASK;
            if(num > 15u)
            {
                return HS_COMMON_USB_ERR_STALL;
            }
            uint16_t st = 0;
            if(num != 0)
            {
                if((ep & HS_COMMON_USB_EP_DIR_IN) != 0)
                {
                    st = (dev->ep_halt_in & (1u << num)) ? 1u : 0u;
                }
                else
                {
                    st = (dev->ep_halt_out & (1u << num)) ? 1u : 0u;
                }
            }
            uint8_t v[2];
            hs_common_usb_store_le16(v, st);
            return hs_common_usb_device_control_in(setup, data, actual, v, 2);
        }
        return HS_COMMON_USB_ERR_STALL;
    case HS_COMMON_USB_REQ_SET_FEATURE:
    case HS_COMMON_USB_REQ_CLEAR_FEATURE:
        if(dir_in || setup->length != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        {
            bool set = setup->request == HS_COMMON_USB_REQ_SET_FEATURE;
            if(recip == HS_COMMON_USB_REQ_RECIP_DEVICE)
            {
                if(setup->value != HS_COMMON_USB_FEATURE_DEVICE_REMOTE_WAKEUP ||
                   setup->index != 0)
                {
                    return HS_COMMON_USB_ERR_STALL;
                }
                dev->flags.remote_wakeup = set ? 1u : 0u;
                *actual = 0;
                return HS_COMMON_USB_OK;
            }
            if(recip == HS_COMMON_USB_REQ_RECIP_ENDPOINT)
            {
                if(setup->value != HS_COMMON_USB_FEATURE_ENDPOINT_HALT)
                {
                    return HS_COMMON_USB_ERR_STALL;
                }
                uint8_t ep = (uint8_t)(setup->index & 0xffu);
                uint8_t num = ep & HS_COMMON_USB_EP_NUM_MASK;
                if(num == 0 || num > 15u || (setup->index & 0xff00u) != 0)
                {
                    return HS_COMMON_USB_ERR_STALL;
                }
                if((ep & HS_COMMON_USB_EP_DIR_IN) != 0)
                {
                    if(set)
                    {
                        dev->ep_halt_in |= (uint16_t)(1u << num);
                    }
                    else
                    {
                        dev->ep_halt_in &= (uint16_t)(~(1u << num));
                    }
                }
                else
                {
                    if(set)
                    {
                        dev->ep_halt_out |= (uint16_t)(1u << num);
                    }
                    else
                    {
                        dev->ep_halt_out &= (uint16_t)(~(1u << num));
                    }
                }
                *actual = 0;
                return HS_COMMON_USB_OK;
            }
            return HS_COMMON_USB_ERR_STALL;
        }
    case HS_COMMON_USB_REQ_GET_INTERFACE:
        if(!dir_in || recip != HS_COMMON_USB_REQ_RECIP_INTERFACE || setup->value != 0 ||
           setup->index != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        {
            uint8_t v = 0;
            return hs_common_usb_device_control_in(setup, data, actual, &v, 1);
        }
    case HS_COMMON_USB_REQ_SET_INTERFACE:
        if(dir_in || recip != HS_COMMON_USB_REQ_RECIP_INTERFACE || setup->value != 0 ||
           setup->index != 0 || setup->length != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        *actual = 0;
        return HS_COMMON_USB_OK;
    default:
        return HS_COMMON_USB_ERR_STALL;
    }
}

hs_common_usb_error_t hs_common_usb_device_control(hs_common_usb_device_t *dev,
        const uint8_t setup_raw[8], uint8_t *data, size_t capacity, size_t *actual)
{
    if(dev == NULL || setup_raw == NULL || actual == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    *actual = 0;
    if(!dev->flags.initialized)
    {
        return HS_COMMON_USB_ERR_STATE;
    }
    hs_common_usb_setup_t setup;
    if(!hs_common_usb_setup_parse(setup_raw, &setup))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(setup.length > capacity || (setup.length != 0 && data == NULL))
    {
        return HS_COMMON_USB_ERR_RANGE;
    }
    hs_common_usb_device_lock(dev);
    hs_common_usb_error_t err = HS_COMMON_USB_OK;
    uint8_t type = setup.request_type & HS_COMMON_USB_REQ_TYPE_TYPE_MASK;
    if(type == HS_COMMON_USB_REQ_TYPE_STANDARD)
    {
        err = hs_common_usb_device_control_standard_locked(dev, &setup, data, actual);
    }
    else if(dev->ops != NULL && dev->ops->control != NULL)
    {
        err = dev->ops->control(dev, &setup, data, capacity, actual);
        if(err == HS_COMMON_USB_OK && *actual > capacity)
        {
            err = HS_COMMON_USB_ERR_IO;
        }
    }
    else
    {
        err = HS_COMMON_USB_ERR_STALL;
    }
    hs_common_usb_device_unlock(dev);
    return err;
}
