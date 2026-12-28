/***************************************************************
 * Name:      usb_hid.c
 * Purpose:   实现USB HID公共模型与控制/输入端点
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "usb_hid.h"
#include "usb_hid_desc.h"
#include <string.h>

static hs_common_usb_hid_t *hs_common_usb_hid_from_device(hs_common_usb_device_t *dev)
{
    return (hs_common_usb_hid_t *)dev;
}

static uint8_t hs_common_usb_hid_report_len(uint8_t kind)
{
    if(kind == HS_COMMON_USB_HID_KIND_KEYBOARD)
    {
        return 8;
    }
    if(kind == HS_COMMON_USB_HID_KIND_MOUSE)
    {
        return 4;
    }
    return 6;
}

static hs_common_usb_error_t hs_common_usb_hid_descriptor_get(
        hs_common_usb_device_t *dev, uint8_t type, uint8_t index,
        const uint8_t **data, size_t *len)
{
    if(dev == NULL || data == NULL || len == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_hid_t *hid = hs_common_usb_hid_from_device(dev);
    const uint8_t *cfg = hs_common_usb_hid_cfg_kbd;
    const uint8_t *rep = hs_common_usb_hid_kbd_report_desc;
    const uint8_t *str_prod = hs_common_usb_hid_str_kbd;
    const uint8_t *str_ser = hs_common_usb_hid_str_ser_kbd;
    if(hid->kind == HS_COMMON_USB_HID_KIND_MOUSE)
    {
        cfg = hs_common_usb_hid_cfg_mouse;
        rep = hs_common_usb_hid_mouse_report_desc;
        str_prod = hs_common_usb_hid_str_mouse;
        str_ser = hs_common_usb_hid_str_ser_mouse;
    }
    else if(hid->kind == HS_COMMON_USB_HID_KIND_TABLET)
    {
        cfg = hs_common_usb_hid_cfg_tablet;
        rep = hs_common_usb_hid_tablet_report_desc;
        str_prod = hs_common_usb_hid_str_tablet;
        str_ser = hs_common_usb_hid_str_ser_tablet;
    }
    const uint8_t *dev_desc = hs_common_usb_hid_dev_kbd;
    if(hid->kind == HS_COMMON_USB_HID_KIND_MOUSE)
    {
        dev_desc = hs_common_usb_hid_dev_mouse;
    }
    else if(hid->kind == HS_COMMON_USB_HID_KIND_TABLET)
    {
        dev_desc = hs_common_usb_hid_dev_tablet;
    }
    switch(type)
    {
    case HS_COMMON_USB_DESC_DEVICE:
        *data = dev_desc;
        *len = sizeof(hs_common_usb_hid_dev_kbd);
        break;
    case HS_COMMON_USB_DESC_CONFIG:
        *data = cfg;
        *len = sizeof(hs_common_usb_hid_cfg_kbd);
        break;
    case HS_COMMON_USB_DESC_HID:
        *data = cfg + 18u;
        *len = 9;
        break;
    case HS_COMMON_USB_DESC_REPORT:
        *data = rep;
        *len = (hid->kind == HS_COMMON_USB_HID_KIND_KEYBOARD) ?
               sizeof(hs_common_usb_hid_kbd_report_desc) :
               (hid->kind == HS_COMMON_USB_HID_KIND_MOUSE) ?
               sizeof(hs_common_usb_hid_mouse_report_desc) :
               sizeof(hs_common_usb_hid_tablet_report_desc);
        break;
    case HS_COMMON_USB_DESC_STRING:
        if(index == 0)
        {
            *data = hs_common_usb_hid_str_lang;
            *len = sizeof(hs_common_usb_hid_str_lang);
        }
        else if(index == 1)
        {
            *data = hs_common_usb_hid_str_vendor;
            *len = sizeof(hs_common_usb_hid_str_vendor);
        }
        else if(index == 2)
        {
            *data = str_prod;
            *len = (hid->kind == HS_COMMON_USB_HID_KIND_KEYBOARD) ?
                   sizeof(hs_common_usb_hid_str_kbd) :
                   (hid->kind == HS_COMMON_USB_HID_KIND_MOUSE) ?
                   sizeof(hs_common_usb_hid_str_mouse) :
                   sizeof(hs_common_usb_hid_str_tablet);
        }
        else if(index == 3)
        {
            *data = str_ser;
            *len = sizeof(hs_common_usb_hid_str_ser_kbd);
        }
        else
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        break;
    default:
        return HS_COMMON_USB_ERR_STALL;
    }
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t hs_common_usb_hid_control(
        hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup,
        uint8_t *data, size_t capacity, size_t *actual)
{
    if(dev == NULL || setup == NULL || actual == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    hs_common_usb_hid_t *hid = hs_common_usb_hid_from_device(dev);
    if((setup->request_type & HS_COMMON_USB_REQ_TYPE_TYPE_MASK) !=
       HS_COMMON_USB_REQ_TYPE_CLASS ||
       (setup->request_type & HS_COMMON_USB_REQ_TYPE_RECIP_MASK) !=
       HS_COMMON_USB_REQ_RECIP_INTERFACE)
    {
        return HS_COMMON_USB_ERR_STALL;
    }
    bool dir_in = (setup->request_type & HS_COMMON_USB_REQ_TYPE_DIR_IN) != 0;
    uint8_t rlen = hs_common_usb_hid_report_len(hid->kind);
    switch(setup->request)
    {
    case HS_COMMON_USB_HID_REQ_GET_REPORT:
        if(!dir_in || ((setup->value >> 8) & 0xffu) != HS_COMMON_USB_HID_REPORT_INPUT ||
           (setup->value & 0xffu) != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(setup->length > capacity || (setup->length != 0 && data == NULL))
        {
            return HS_COMMON_USB_ERR_RANGE;
        }
        {
            size_t n = rlen;
            if(n > setup->length)
            {
                n = setup->length;
            }
            if(n != 0)
            {
                memcpy(data, hid->current_report, n);
            }
            *actual = n;
        }
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_HID_REQ_SET_REPORT:
        if(dir_in || ((setup->value >> 8) & 0xffu) != HS_COMMON_USB_HID_REPORT_OUTPUT ||
           (setup->value & 0xffu) != 0 || hid->kind != HS_COMMON_USB_HID_KIND_KEYBOARD)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(setup->length > capacity)
        {
            return HS_COMMON_USB_ERR_RANGE;
        }
        if(setup->length != 0 && data == NULL)
        {
            return HS_COMMON_USB_ERR_INVALID_ARG;
        }
        hid->leds = setup->length != 0 ? data[0] : 0;
        *actual = 0;
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_HID_REQ_GET_IDLE:
        if(!dir_in)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(setup->length > capacity || (setup->length != 0 && data == NULL))
        {
            return HS_COMMON_USB_ERR_RANGE;
        }
        if(setup->length == 0)
        {
            *actual = 0;
        }
        else
        {
            data[0] = hid->idle;
            *actual = 1;
        }
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_HID_REQ_SET_IDLE:
        if(dir_in || setup->length != 0)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        hid->idle = (uint8_t)((setup->value >> 8) & 0xffu);
        *actual = 0;
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_HID_REQ_GET_PROTOCOL:
        if(!dir_in || hid->kind == HS_COMMON_USB_HID_KIND_TABLET)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        if(setup->length > capacity || (setup->length != 0 && data == NULL))
        {
            return HS_COMMON_USB_ERR_RANGE;
        }
        if(setup->length == 0)
        {
            *actual = 0;
        }
        else
        {
            data[0] = hid->protocol;
            *actual = 1;
        }
        return HS_COMMON_USB_OK;
    case HS_COMMON_USB_HID_REQ_SET_PROTOCOL:
        if(dir_in || hid->kind == HS_COMMON_USB_HID_KIND_TABLET ||
           setup->length != 0 || setup->value > 1u)
        {
            return HS_COMMON_USB_ERR_STALL;
        }
        hid->protocol = (uint8_t)(setup->value & 0xffu);
        *actual = 0;
        return HS_COMMON_USB_OK;
    default:
        return HS_COMMON_USB_ERR_STALL;
    }
}

static hs_common_usb_error_t hs_common_usb_hid_endpoint_in(
        hs_common_usb_device_t *dev, uint8_t ep_addr, uint8_t *buf,
        size_t max_len, size_t *actual)
{
    if(dev == NULL || actual == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    *actual = 0;
    hs_common_usb_hid_t *hid = hs_common_usb_hid_from_device(dev);
    if(ep_addr != 0x81u)
    {
        return HS_COMMON_USB_ERR_STALL;
    }
    if(hid->queue_count == 0)
    {
        return HS_COMMON_USB_ERR_NAK;
    }
    uint8_t len = hid->queue_len[hid->queue_head];
    if(max_len < len)
    {
        return HS_COMMON_USB_ERR_STALL;
    }
    if(buf == NULL && len != 0)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    if(len != 0)
    {
        memcpy(buf, hid->queue_data[hid->queue_head], len);
    }
    hid->queue_head = (uint8_t)((hid->queue_head + 1u) % HS_COMMON_USB_HID_QUEUE_SIZE);
    hid->queue_count--;
    *actual = len;
    return HS_COMMON_USB_OK;
}

static hs_common_usb_error_t hs_common_usb_hid_endpoint_out(
        hs_common_usb_device_t *dev, uint8_t ep_addr, const uint8_t *buf,
        size_t len, size_t *actual)
{
    (void)dev;
    (void)ep_addr;
    (void)buf;
    (void)len;
    if(actual != NULL)
    {
        *actual = 0;
    }
    return HS_COMMON_USB_ERR_STALL;
}

static void hs_common_usb_hid_reset_dev(hs_common_usb_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_usb_hid_t *hid = hs_common_usb_hid_from_device(dev);
    hid->protocol = HS_COMMON_USB_HID_PROTOCOL_BOOT;
    hid->idle = 0;
    hid->leds = 0;
    hid->queue_head = 0;
    hid->queue_tail = 0;
    hid->queue_count = 0;
    hid->current_len = hs_common_usb_hid_report_len(hid->kind);
    memset(hid->current_report, 0, sizeof(hid->current_report));
    memset(hid->state.keyboard.keys, 0, sizeof(hid->state.keyboard.keys));
    hid->state.keyboard.modifiers = 0;
    hid->state.mouse.buttons = 0;
    hid->state.mouse.dx = 0;
    hid->state.mouse.dy = 0;
    hid->state.mouse.wheel = 0;
    hid->state.mouse.last_dx = 0;
    hid->state.mouse.last_dy = 0;
    hid->state.mouse.last_wheel = 0;
    hid->state.tablet.buttons = 0;
    hid->state.tablet.x = 0;
    hid->state.tablet.y = 0;
    hid->state.tablet.wheel = 0;
}

static hs_common_usb_error_t hs_common_usb_hid_loop_dev(hs_common_usb_device_t *dev)
{
    (void)dev;
    return HS_COMMON_USB_OK;
}

static const hs_common_usb_device_ops_t hs_common_usb_hid_dev_ops =
{
    hs_common_usb_hid_descriptor_get,
    hs_common_usb_hid_control,
    hs_common_usb_hid_endpoint_in,
    hs_common_usb_hid_endpoint_out,
    hs_common_usb_hid_reset_dev,
    hs_common_usb_hid_loop_dev
};

hs_common_usb_error_t hs_common_usb_hid_init(hs_common_usb_hid_t *hid, uint8_t kind,
        const hs_common_usb_hid_config_t *cfg)
{
    if(hid == NULL || cfg == NULL ||
       (kind != HS_COMMON_USB_HID_KIND_KEYBOARD &&
        kind != HS_COMMON_USB_HID_KIND_MOUSE &&
        kind != HS_COMMON_USB_HID_KIND_TABLET))
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    memset(hid, 0, sizeof(*hid));
    hid->kind = kind;
    hs_common_usb_hid_reset_dev(&hid->dev);
    hs_common_usb_device_config_t dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.ops = &hs_common_usb_hid_dev_ops;
    dcfg.usr = hid;
    dcfg.lock = cfg->lock;
    dcfg.speed = HS_COMMON_USB_SPEED_HIGH;
    hs_common_usb_error_t err = hs_common_usb_device_init(&hid->dev, &dcfg);
    if(err != HS_COMMON_USB_OK)
    {
        memset(hid, 0, sizeof(*hid));
        return err;
    }
    hid->kind = kind;
    hid->current_len = hs_common_usb_hid_report_len(kind);
    hid->flags.initialized = 1;
    return HS_COMMON_USB_OK;
}

bool hs_common_usb_hid_push_locked(hs_common_usb_hid_t *hid, const uint8_t *report, uint8_t len)
{
    if(hid == NULL || report == NULL || len == 0 || len > HS_COMMON_USB_HID_REPORT_MAX)
    {
        return false;
    }
    if(hid->queue_count >= HS_COMMON_USB_HID_QUEUE_SIZE)
    {
        return false;
    }
    memcpy(hid->queue_data[hid->queue_tail], report, len);
    hid->queue_len[hid->queue_tail] = len;
    hid->queue_tail = (uint8_t)((hid->queue_tail + 1u) % HS_COMMON_USB_HID_QUEUE_SIZE);
    hid->queue_count++;
    return true;
}
