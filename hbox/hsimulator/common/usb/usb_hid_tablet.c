/***************************************************************
 * Name:      usb_hid_tablet.c
 * Purpose:   实现USB HID平板设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_hid.h"
#include <string.h>

size_t hs_common_usb_hid_tablet_get_size(void)
{
    return sizeof(hs_common_usb_hid_tablet_t);
}

hs_common_usb_error_t hs_common_usb_hid_tablet_init(hs_common_usb_hid_tablet_t *dev,
        const hs_common_usb_hid_config_t *cfg)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_hid_init(&dev->hid, HS_COMMON_USB_HID_KIND_TABLET, cfg);
}

void hs_common_usb_hid_tablet_deinit(hs_common_usb_hid_tablet_t *dev)
{
    if(dev != NULL)
    {
        memset(dev, 0, sizeof(*dev));
    }
}

hs_common_usb_error_t hs_common_usb_hid_tablet_loop(hs_common_usb_hid_tablet_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_device_loop(&dev->hid.dev);
}

hs_common_usb_device_t *hs_common_usb_hid_tablet_device_get(hs_common_usb_hid_tablet_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->hid.dev;
}

bool hs_common_usb_hid_tablet_event(hs_common_usb_hid_tablet_t *dev,
        uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel)
{
    if(dev == NULL || !dev->hid.flags.initialized)
    {
        return false;
    }
    hs_common_usb_hid_t *hid = &dev->hid;
    if(x > 0x7fffu)
    {
        x = 0x7fffu;
    }
    if(y > 0x7fffu)
    {
        y = 0x7fffu;
    }
    uint8_t report[6];
    hs_common_usb_device_lock(&hid->dev);
    hid->state.tablet.buttons = (uint8_t)(buttons & 0x1fu);
    hid->state.tablet.x = x;
    hid->state.tablet.y = y;
    hid->state.tablet.wheel = wheel;
    report[0] = hid->state.tablet.buttons;
    report[1] = (uint8_t)(x & 0xffu);
    report[2] = (uint8_t)((x >> 8) & 0xffu);
    report[3] = (uint8_t)(y & 0xffu);
    report[4] = (uint8_t)((y >> 8) & 0xffu);
    report[5] = (uint8_t)wheel;
    memcpy(hid->current_report, report, 6);
    hid->current_len = 6;
    bool ok = hs_common_usb_hid_push_locked(hid, report, 6);
    hs_common_usb_device_unlock(&hid->dev);
    return ok;
}

bool hs_common_usb_hid_tablet_move(hs_common_usb_hid_tablet_t *dev, uint16_t x, uint16_t y)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_tablet_event(dev, dev->hid.state.tablet.buttons, x, y, 0);
}

bool hs_common_usb_hid_tablet_button_set(hs_common_usb_hid_tablet_t *dev, uint8_t buttons)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_tablet_event(dev, buttons,
            dev->hid.state.tablet.x, dev->hid.state.tablet.y, 0);
}

bool hs_common_usb_hid_tablet_wheel(hs_common_usb_hid_tablet_t *dev, int8_t wheel)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_tablet_event(dev, dev->hid.state.tablet.buttons,
            dev->hid.state.tablet.x, dev->hid.state.tablet.y, wheel);
}
