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

hs_common_usb_error_t hs_common_usb_port_init(hs_common_usb_port_t *port, uint8_t port_id);
hs_common_usb_error_t hs_common_usb_port_attach(hs_common_usb_port_t *port,
        hs_common_usb_device_t *dev);
hs_common_usb_error_t hs_common_usb_port_detach(hs_common_usb_port_t *port);
hs_common_usb_error_t hs_common_usb_port_reset(hs_common_usb_port_t *port);
hs_common_usb_device_t *hs_common_usb_port_device_get(hs_common_usb_port_t *port);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_PORT_H__
