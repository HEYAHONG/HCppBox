/***************************************************************
 * Name:      usb_hid.h
 * Purpose:   声明USB HID公共接口与键盘/鼠标/平板设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_HID_USB_HID_H__
#define __HS_COMMON_USB_HID_USB_HID_H__
#include "usb_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_USB_HID_QUEUE_SIZE
#define HS_COMMON_USB_HID_QUEUE_SIZE 8u
#endif
#define HS_COMMON_USB_HID_REPORT_MAX 8u

typedef struct hs_common_usb_hid_config
{
    hs_common_usb_lock_t lock;
    uint32_t reserved;
} hs_common_usb_hid_config_t;

typedef struct hs_common_usb_hid
{
    hs_common_usb_device_t dev;
    uint8_t kind;
    uint8_t protocol;
    uint8_t idle;
    uint8_t leds;
    uint8_t queue_head;
    uint8_t queue_tail;
    uint8_t queue_count;
    uint8_t current_len;
    uint8_t queue_data[HS_COMMON_USB_HID_QUEUE_SIZE][HS_COMMON_USB_HID_REPORT_MAX];
    uint8_t queue_len[HS_COMMON_USB_HID_QUEUE_SIZE];
    uint8_t current_report[HS_COMMON_USB_HID_REPORT_MAX];
    union
    {
        struct
        {
            uint8_t modifiers;
            uint8_t keys[6];
        } keyboard;
        struct
        {
            uint8_t buttons;
            int8_t dx;
            int8_t dy;
            int8_t wheel;
            int8_t last_dx;
            int8_t last_dy;
            int8_t last_wheel;
        } mouse;
        struct
        {
            uint8_t buttons;
            uint16_t x;
            uint16_t y;
            int8_t wheel;
        } tablet;
    } state;
    struct
    {
        uint32_t initialized : 1;
        uint32_t reserved : 31;
    } flags;
} hs_common_usb_hid_t;

typedef struct hs_common_usb_hid_keyboard
{
    hs_common_usb_hid_t hid;
} hs_common_usb_hid_keyboard_t;

typedef struct hs_common_usb_hid_mouse
{
    hs_common_usb_hid_t hid;
} hs_common_usb_hid_mouse_t;

typedef struct hs_common_usb_hid_tablet
{
    hs_common_usb_hid_t hid;
} hs_common_usb_hid_tablet_t;

size_t hs_common_usb_hid_keyboard_get_size(void);
hs_common_usb_error_t hs_common_usb_hid_keyboard_init(hs_common_usb_hid_keyboard_t *dev,
        const hs_common_usb_hid_config_t *cfg);
void hs_common_usb_hid_keyboard_deinit(hs_common_usb_hid_keyboard_t *dev);
hs_common_usb_error_t hs_common_usb_hid_keyboard_loop(hs_common_usb_hid_keyboard_t *dev);
hs_common_usb_device_t *hs_common_usb_hid_keyboard_device_get(hs_common_usb_hid_keyboard_t *dev);
bool hs_common_usb_hid_keyboard_key_set(hs_common_usb_hid_keyboard_t *dev,
        uint8_t keycode, bool pressed);
bool hs_common_usb_hid_keyboard_key_release_all(hs_common_usb_hid_keyboard_t *dev);

size_t hs_common_usb_hid_mouse_get_size(void);
hs_common_usb_error_t hs_common_usb_hid_mouse_init(hs_common_usb_hid_mouse_t *dev,
        const hs_common_usb_hid_config_t *cfg);
void hs_common_usb_hid_mouse_deinit(hs_common_usb_hid_mouse_t *dev);
hs_common_usb_error_t hs_common_usb_hid_mouse_loop(hs_common_usb_hid_mouse_t *dev);
hs_common_usb_device_t *hs_common_usb_hid_mouse_device_get(hs_common_usb_hid_mouse_t *dev);
bool hs_common_usb_hid_mouse_event(hs_common_usb_hid_mouse_t *dev,
        uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel);
bool hs_common_usb_hid_mouse_move(hs_common_usb_hid_mouse_t *dev, int8_t dx, int8_t dy);
bool hs_common_usb_hid_mouse_button_set(hs_common_usb_hid_mouse_t *dev, uint8_t buttons);
bool hs_common_usb_hid_mouse_wheel(hs_common_usb_hid_mouse_t *dev, int8_t wheel);

size_t hs_common_usb_hid_tablet_get_size(void);
hs_common_usb_error_t hs_common_usb_hid_tablet_init(hs_common_usb_hid_tablet_t *dev,
        const hs_common_usb_hid_config_t *cfg);
void hs_common_usb_hid_tablet_deinit(hs_common_usb_hid_tablet_t *dev);
hs_common_usb_error_t hs_common_usb_hid_tablet_loop(hs_common_usb_hid_tablet_t *dev);
hs_common_usb_device_t *hs_common_usb_hid_tablet_device_get(hs_common_usb_hid_tablet_t *dev);
bool hs_common_usb_hid_tablet_event(hs_common_usb_hid_tablet_t *dev,
        uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel);
bool hs_common_usb_hid_tablet_move(hs_common_usb_hid_tablet_t *dev, uint16_t x, uint16_t y);
bool hs_common_usb_hid_tablet_button_set(hs_common_usb_hid_tablet_t *dev, uint8_t buttons);
bool hs_common_usb_hid_tablet_wheel(hs_common_usb_hid_tablet_t *dev, int8_t wheel);

/* 内部共享 */
hs_common_usb_error_t hs_common_usb_hid_init(hs_common_usb_hid_t *hid, uint8_t kind,
        const hs_common_usb_hid_config_t *cfg);
bool hs_common_usb_hid_push_locked(hs_common_usb_hid_t *hid, const uint8_t *report, uint8_t len);


/* Config setter/getter APIs */
void hs_common_usb_hid_config_init(hs_common_usb_hid_config_t *cfg);
void hs_common_usb_hid_config_lock_set(hs_common_usb_hid_config_t *cfg, const hs_common_usb_lock_t *value);
void hs_common_usb_hid_config_lock_get(const hs_common_usb_hid_config_t *cfg, hs_common_usb_lock_t *value);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_HID_USB_HID_H__
