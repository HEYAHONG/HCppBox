/***************************************************************
 * Name:      usb_hid_mouse.c
 * Purpose:   实现USB HID鼠标设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_hid.h"
#include <string.h>

size_t hs_common_usb_hid_mouse_get_size(void)
{
    return sizeof(hs_common_usb_hid_mouse_t);
}

hs_common_usb_error_t hs_common_usb_hid_mouse_init(hs_common_usb_hid_mouse_t *dev,
        const hs_common_usb_hid_config_t *cfg)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_hid_init(&dev->hid, HS_COMMON_USB_HID_KIND_MOUSE, cfg);
}

void hs_common_usb_hid_mouse_deinit(hs_common_usb_hid_mouse_t *dev)
{
    if(dev != NULL)
    {
        memset(dev, 0, sizeof(*dev));
    }
}

hs_common_usb_error_t hs_common_usb_hid_mouse_loop(hs_common_usb_hid_mouse_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_device_loop(&dev->hid.dev);
}

hs_common_usb_device_t *hs_common_usb_hid_mouse_device_get(hs_common_usb_hid_mouse_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->hid.dev;
}

bool hs_common_usb_hid_mouse_event(hs_common_usb_hid_mouse_t *dev,
        uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel)
{
    if(dev == NULL || !dev->hid.flags.initialized)
    {
        return false;
    }
    hs_common_usb_hid_t *hid = &dev->hid;
    uint8_t report[4];
    hs_common_usb_device_lock(&hid->dev);
    hid->state.mouse.buttons = (uint8_t)(buttons & 0x1fu);
    hid->state.mouse.dx = dx;
    hid->state.mouse.dy = dy;
    hid->state.mouse.wheel = wheel;
    report[0] = hid->state.mouse.buttons;
    report[1] = (uint8_t)dx;
    report[2] = (uint8_t)dy;
    report[3] = (uint8_t)wheel;
    memcpy(hid->current_report, report, 4);
    hid->current_len = 4;
    bool ok = hs_common_usb_hid_push_locked(hid, report, 4);
    hs_common_usb_device_unlock(&hid->dev);
    return ok;
}

bool hs_common_usb_hid_mouse_move(hs_common_usb_hid_mouse_t *dev, int8_t dx, int8_t dy)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_mouse_event(dev, dev->hid.state.mouse.buttons, dx, dy, 0);
}

bool hs_common_usb_hid_mouse_button_set(hs_common_usb_hid_mouse_t *dev, uint8_t buttons)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_mouse_event(dev, buttons, 0, 0, 0);
}

bool hs_common_usb_hid_mouse_wheel(hs_common_usb_hid_mouse_t *dev, int8_t wheel)
{
    if(dev == NULL)
    {
        return false;
    }
    return hs_common_usb_hid_mouse_event(dev, dev->hid.state.mouse.buttons, 0, 0, wheel);
}
