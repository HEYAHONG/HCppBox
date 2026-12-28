/***************************************************************
 * Name:      usb_device_desc.c
 * Purpose:   实现USB设备描述符请求处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_device.h"
#include "usb_util.h"
#include <string.h>

static hs_common_usb_error_t hs_common_usb_device_desc_copy(const uint8_t *src,
        size_t len, uint8_t *data, size_t max, size_t *actual)
{
    if(src == NULL)
    {
        return HS_COMMON_USB_ERR_STALL;
    }
    size_t n = len;
    if(n > max)
    {
        n = max;
    }
    if(data == NULL && n != 0)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(n != 0)
    {
        memcpy(data, src, n);
    }
    *actual = n;
    return HS_COMMON_USB_OK;
}

hs_common_usb_error_t hs_common_usb_device_get_descriptor_locked(
        hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup,
        uint8_t *data, size_t *actual)
{
    if(dev == NULL || setup == NULL || actual == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    uint8_t type = (uint8_t)((setup->value >> 8) & 0xffu);
    uint8_t index = (uint8_t)(setup->value & 0xffu);
    size_t max = setup->length;
    if(dev->ops == NULL || dev->ops->descriptor_get == NULL)
    {
        return HS_COMMON_USB_ERR_STALL;
    }
    const uint8_t *ptr = NULL;
    size_t len = 0;
    if(type == HS_COMMON_USB_DESC_DEVICE ||
       type == HS_COMMON_USB_DESC_CONFIG ||
       type == HS_COMMON_USB_DESC_STRING)
    {
        hs_common_usb_error_t err = dev->ops->descriptor_get(dev, type, index, &ptr, &len);
        if(err != HS_COMMON_USB_OK)
        {
            return err == HS_COMMON_USB_ERR_NOT_SUPPORTED ? HS_COMMON_USB_ERR_STALL : err;
        }
        if(ptr == NULL || len == 0 || (len >= 2 && ptr[1] != type && type != HS_COMMON_USB_DESC_STRING))
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(type == HS_COMMON_USB_DESC_STRING && len >= 2 && ptr[1] != HS_COMMON_USB_DESC_STRING)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(type == HS_COMMON_USB_DESC_DEVICE && len < 18u)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        return hs_common_usb_device_desc_copy(ptr, len, data, max, actual);
    }
    if(type == HS_COMMON_USB_DESC_DEVICE_QUALIFIER)
    {
        hs_common_usb_error_t err = dev->ops->descriptor_get(dev,
                HS_COMMON_USB_DESC_DEVICE, 0, &ptr, &len);
        if(err != HS_COMMON_USB_OK || ptr == NULL || len < 18u)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        uint8_t q[10];
        memset(q, 0, sizeof(q));
        q[0] = 10;
        q[1] = HS_COMMON_USB_DESC_DEVICE_QUALIFIER;
        q[2] = ptr[2];
        q[3] = ptr[3];
        q[4] = ptr[4];
        q[5] = ptr[5];
        q[6] = ptr[6];
        q[7] = ptr[7];
        q[8] = ptr[17];
        return hs_common_usb_device_desc_copy(q, sizeof(q), data, max, actual);
    }
    if(type == HS_COMMON_USB_DESC_OTHER_SPEED_CONFIG)
    {
        hs_common_usb_error_t err = dev->ops->descriptor_get(dev,
                HS_COMMON_USB_DESC_CONFIG, index, &ptr, &len);
        if(err != HS_COMMON_USB_OK || ptr == NULL || len < 2u ||
           ptr[1] != HS_COMMON_USB_DESC_CONFIG)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        size_t n = len;
        if(n > max)
        {
            n = max;
        }
        if(data == NULL && n != 0)
        {
            return HS_COMMON_USB_ERR_INVALID_ARG;
        }
        if(n != 0)
        {
            memcpy(data, ptr, n);
        }
        if(n >= 2)
        {
            data[1] = HS_COMMON_USB_DESC_OTHER_SPEED_CONFIG;
        }
        *actual = n;
        return HS_COMMON_USB_OK;
    }
    hs_common_usb_error_t err = dev->ops->descriptor_get(dev, type, index, &ptr, &len);
    if(err != HS_COMMON_USB_OK)
    {
        return err == HS_COMMON_USB_ERR_NOT_SUPPORTED ? HS_COMMON_USB_ERR_STALL : err;
    }
    return hs_common_usb_device_desc_copy(ptr, len, data, max, actual);
}
