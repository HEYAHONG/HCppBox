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

/**
 * \brief 获取USB HID 键盘结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_hid_keyboard_get_size(void);
/**
 * \brief 初始化USB HID 键盘实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_keyboard_init(hs_common_usb_hid_keyboard_t *dev,
        const hs_common_usb_hid_config_t *cfg);
/**
 * \brief 释放并清零USB HID 键盘实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_hid_keyboard_deinit(hs_common_usb_hid_keyboard_t *dev);
/**
 * \brief 推进USB HID 键盘内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_keyboard_loop(hs_common_usb_hid_keyboard_t *dev);
/**
 * \brief 获取USB HID 键盘对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_hid_keyboard_device_get(hs_common_usb_hid_keyboard_t *dev);
/**
 * \brief 设置USB HID 键盘相关参数
 * \param dev 设备实例指针，可为空
 * \param keycode 键码
 * \param pressed 按键是否按下
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_keyboard_key_set(hs_common_usb_hid_keyboard_t *dev,
        uint8_t keycode, bool pressed);
/**
 * \brief 释放 HID 键盘全部按键并推入释放报告
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_keyboard_key_release_all(hs_common_usb_hid_keyboard_t *dev);

/**
 * \brief 获取USB HID 鼠标结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_hid_mouse_get_size(void);
/**
 * \brief 初始化USB HID 鼠标实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_mouse_init(hs_common_usb_hid_mouse_t *dev,
        const hs_common_usb_hid_config_t *cfg);
/**
 * \brief 释放并清零USB HID 鼠标实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_hid_mouse_deinit(hs_common_usb_hid_mouse_t *dev);
/**
 * \brief 推进USB HID 鼠标内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_mouse_loop(hs_common_usb_hid_mouse_t *dev);
/**
 * \brief 获取USB HID 鼠标对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_hid_mouse_device_get(hs_common_usb_hid_mouse_t *dev);
/**
 * \brief 向 HID 鼠标注入按键、移动与滚轮事件
 * \param dev 设备实例指针，可为空
 * \param buttons 按键位掩码
 * \param dx X 相对位移
 * \param dy Y 相对位移
 * \param wheel 滚轮位移
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_mouse_event(hs_common_usb_hid_mouse_t *dev,
        uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel);
/**
 * \brief 向 HID 鼠标注入相对移动事件
 * \param dev 设备实例指针，可为空
 * \param dx X 相对位移
 * \param dy Y 相对位移
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_mouse_move(hs_common_usb_hid_mouse_t *dev, int8_t dx, int8_t dy);
/**
 * \brief 设置USB HID 鼠标相关参数
 * \param dev 设备实例指针，可为空
 * \param buttons 按键位掩码
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_mouse_button_set(hs_common_usb_hid_mouse_t *dev, uint8_t buttons);
/**
 * \brief 向 HID 鼠标注入滚轮事件
 * \param dev 设备实例指针，可为空
 * \param wheel 滚轮位移
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_mouse_wheel(hs_common_usb_hid_mouse_t *dev, int8_t wheel);

/**
 * \brief 获取USB HID 平板结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_hid_tablet_get_size(void);
/**
 * \brief 初始化USB HID 平板实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_tablet_init(hs_common_usb_hid_tablet_t *dev,
        const hs_common_usb_hid_config_t *cfg);
/**
 * \brief 释放并清零USB HID 平板实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_hid_tablet_deinit(hs_common_usb_hid_tablet_t *dev);
/**
 * \brief 推进USB HID 平板内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_tablet_loop(hs_common_usb_hid_tablet_t *dev);
/**
 * \brief 获取USB HID 平板对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_hid_tablet_device_get(hs_common_usb_hid_tablet_t *dev);
/**
 * \brief 向 HID 平板注入按键、坐标与滚轮事件
 * \param dev 设备实例指针，可为空
 * \param buttons 按键位掩码
 * \param x X 坐标
 * \param y Y 坐标
 * \param wheel 滚轮位移
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_tablet_event(hs_common_usb_hid_tablet_t *dev,
        uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel);
/**
 * \brief 向 HID 平板注入绝对坐标事件
 * \param dev 设备实例指针，可为空
 * \param x X 坐标
 * \param y Y 坐标
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_tablet_move(hs_common_usb_hid_tablet_t *dev, uint16_t x, uint16_t y);
/**
 * \brief 设置USB HID 平板相关参数
 * \param dev 设备实例指针，可为空
 * \param buttons 按键位掩码
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_tablet_button_set(hs_common_usb_hid_tablet_t *dev, uint8_t buttons);
/**
 * \brief 向 HID 平板注入滚轮事件
 * \param dev 设备实例指针，可为空
 * \param wheel 滚轮位移
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_tablet_wheel(hs_common_usb_hid_tablet_t *dev, int8_t wheel);

/* 内部共享 */
/**
 * \brief 初始化USB HID实例
 * \param hid HID 实例指针，可为空
 * \param kind 设备类型
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_hid_init(hs_common_usb_hid_t *hid, uint8_t kind,
        const hs_common_usb_hid_config_t *cfg);
/**
 * \brief 在已持锁状态下向 HID 报告队列压入报告
 * \param hid HID 实例指针，可为空
 * \param report report 参数
 * \param len 数据长度（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_hid_push_locked(hs_common_usb_hid_t *hid, const uint8_t *report, uint8_t len);


/* Config setter/getter APIs */
/**
 * \brief 将USB HID配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_usb_hid_config_init(hs_common_usb_hid_config_t *cfg);
/**
 * \brief 设置USB HID配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_hid_config_lock_set(hs_common_usb_hid_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取USB HID配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_hid_config_lock_get(const hs_common_usb_hid_config_t *cfg, hs_common_usb_lock_t *value);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_HID_USB_HID_H__
