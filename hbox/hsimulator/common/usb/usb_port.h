/***************************************************************
 * Name:      usb_port.h
 * Purpose:   声明USB端口抽象接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_CORE_USB_PORT_H__
#define __HS_COMMON_USB_CORE_USB_PORT_H__
#include "usb_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_port
{
    hs_common_usb_device_t *dev;
    uint8_t port_id;
    uint8_t speed;
    struct
    {
        uint32_t initialized : 1;
        uint32_t attached : 1;
        uint32_t reserved : 30;
    } flags;
} hs_common_usb_port_t;

/**
 * \brief 初始化USB 端口实例
 * \param port 端口实例指针，可为空
 * \param port_id 端口编号
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_port_init(hs_common_usb_port_t *port, uint8_t port_id);
/**
 * \brief 挂载USB 端口对象
 * \param port 端口实例指针，可为空
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_port_attach(hs_common_usb_port_t *port,
        hs_common_usb_device_t *dev);
/**
 * \brief 卸载USB 端口对象
 * \param port 端口实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_port_detach(hs_common_usb_port_t *port);
/**
 * \brief 复位USB 端口实例
 * \param port 端口实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_port_reset(hs_common_usb_port_t *port);
/**
 * \brief 获取USB 端口对应的底层设备指针
 * \param port 端口实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_port_device_get(hs_common_usb_port_t *port);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_PORT_H__
