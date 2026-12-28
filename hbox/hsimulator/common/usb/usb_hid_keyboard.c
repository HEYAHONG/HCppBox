/***************************************************************
 * Name:      usb_hid_keyboard.c
 * Purpose:   实现USB HID键盘设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_hid.h"
#include <string.h>

size_t hs_common_usb_hid_keyboard_get_size(void)
{
    return sizeof(hs_common_usb_hid_keyboard_t);
}

hs_common_usb_error_t hs_common_usb_hid_keyboard_init(hs_common_usb_hid_keyboard_t *dev,
        const hs_common_usb_hid_config_t *cfg)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_hid_init(&dev->hid, HS_COMMON_USB_HID_KIND_KEYBOARD, cfg);
}

void hs_common_usb_hid_keyboard_deinit(hs_common_usb_hid_keyboard_t *dev)
{
    if(dev != NULL)
    {
        memset(dev, 0, sizeof(*dev));
    }
}

hs_common_usb_error_t hs_common_usb_hid_keyboard_loop(hs_common_usb_hid_keyboard_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    return hs_common_usb_device_loop(&dev->hid.dev);
}

hs_common_usb_device_t *hs_common_usb_hid_keyboard_device_get(hs_common_usb_hid_keyboard_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->hid.dev;
}

static bool hs_common_usb_hid_keyboard_emit_locked(hs_common_usb_hid_t *hid)
{
    uint8_t report[8];
    report[0] = hid->state.keyboard.modifiers;
    report[1] = 0;
    memcpy(report + 2, hid->state.keyboard.keys, 6);
    memcpy(hid->current_report, report, 8);
    hid->current_len = 8;
    return hs_common_usb_hid_push_locked(hid, report, 8);
}

bool hs_common_usb_hid_keyboard_key_set(hs_common_usb_hid_keyboard_t *dev,
        uint8_t keycode, bool pressed)
{
    if(dev == NULL || !dev->hid.flags.initialized)
    {
        return false;
    }
    hs_common_usb_hid_t *hid = &dev->hid;
    bool changed = false;
    hs_common_usb_device_lock(&hid->dev);
    if(keycode >= 0xe0u && keycode <= 0xe7u)
    {
        uint8_t mask = (uint8_t)(1u << (keycode - 0xe0u));
        uint8_t old = hid->state.keyboard.modifiers;
        if(pressed)
        {
            hid->state.keyboard.modifiers |= mask;
        }
        else
        {
            hid->state.keyboard.modifiers &= (uint8_t)(~mask);
        }
        changed = old != hid->state.keyboard.modifiers;
    }
    else if(keycode != 0)
    {
        if(pressed)
        {
            bool found = false;
            int32_t free_idx = -1;
            for(uint32_t i = 0; i < 6u; i++)
            {
                if(hid->state.keyboard.keys[i] == keycode)
                {
                    found = true;
                    break;
                }
                if(free_idx < 0 && hid->state.keyboard.keys[i] == 0)
                {
                    free_idx = (int32_t)i;
                }
            }
            if(!found && free_idx >= 0)
            {
                hid->state.keyboard.keys[free_idx] = keycode;
                changed = true;
            }
        }
        else
        {
            for(uint32_t i = 0; i < 6u; i++)
            {
                if(hid->state.keyboard.keys[i] == keycode)
                {
                    hid->state.keyboard.keys[i] = 0;
                    changed = true;
                    break;
                }
            }
        }
    }
    bool ok = true;
    if(changed)
    {
        ok = hs_common_usb_hid_keyboard_emit_locked(hid);
    }
    hs_common_usb_device_unlock(&hid->dev);
    return ok;
}

bool hs_common_usb_hid_keyboard_key_release_all(hs_common_usb_hid_keyboard_t *dev)
{
    if(dev == NULL || !dev->hid.flags.initialized)
    {
        return false;
    }
    hs_common_usb_hid_t *hid = &dev->hid;
    hs_common_usb_device_lock(&hid->dev);
    memset(hid->state.keyboard.keys, 0, sizeof(hid->state.keyboard.keys));
    hid->state.keyboard.modifiers = 0;
    bool ok = hs_common_usb_hid_keyboard_emit_locked(hid);
    hs_common_usb_device_unlock(&hid->dev);
    return ok;
}
