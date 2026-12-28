/***************************************************************
 * Name:      usb_types.h
 * Purpose:   声明USB公共类型与常量
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_CORE_USB_TYPES_H__
#define __HS_COMMON_USB_CORE_USB_TYPES_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HS_COMMON_USB_OK = 0,
    HS_COMMON_USB_ERR_INVALID_ARG = -1,
    HS_COMMON_USB_ERR_NOT_SUPPORTED = -2,
    HS_COMMON_USB_ERR_STATE = -3,
    HS_COMMON_USB_ERR_RANGE = -4,
    HS_COMMON_USB_ERR_ALIGN = -5,
    HS_COMMON_USB_ERR_FULL = -6,
    HS_COMMON_USB_ERR_NOT_FOUND = -7,
    HS_COMMON_USB_ERR_IO = -8,
    HS_COMMON_USB_ERR_NAK = -9,
    HS_COMMON_USB_ERR_STALL = -10,
    HS_COMMON_USB_ERR_BUSY = -11,
} hs_common_usb_error_t;

typedef struct hs_common_usb_lock hs_common_usb_lock_t;

struct hs_common_usb_lock
{
    void (*lock)(hs_common_usb_lock_t *lock);
    void (*unlock)(hs_common_usb_lock_t *lock);
    void *usr;
};

void hs_common_usb_lock_init(hs_common_usb_lock_t *lock);
void hs_common_usb_lock_callbacks_set(hs_common_usb_lock_t *lock,
        void (*lock_cb)(hs_common_usb_lock_t *lock),
        void (*unlock_cb)(hs_common_usb_lock_t *lock), void *usr);
void hs_common_usb_lock_callbacks_get(const hs_common_usb_lock_t *lock,
        void (**lock_cb)(hs_common_usb_lock_t *lock),
        void (**unlock_cb)(hs_common_usb_lock_t *lock), void **usr);

typedef struct hs_common_usb_guest_mem
{
    bool (*read)(void *usr, uint64_t addr, uint8_t *buf, size_t len);
    bool (*write)(void *usr, uint64_t addr, const uint8_t *buf, size_t len);
    void *usr;
} hs_common_usb_guest_mem_t;

void hs_common_usb_guest_mem_init(hs_common_usb_guest_mem_t *mem);
void hs_common_usb_guest_mem_callbacks_set(hs_common_usb_guest_mem_t *mem,
        bool (*read_cb)(void *usr, uint64_t addr, uint8_t *buf, size_t len),
        bool (*write_cb)(void *usr, uint64_t addr, const uint8_t *buf, size_t len),
        void *usr);
void hs_common_usb_guest_mem_callbacks_get(const hs_common_usb_guest_mem_t *mem,
        bool (**read_cb)(void *usr, uint64_t addr, uint8_t *buf, size_t len),
        bool (**write_cb)(void *usr, uint64_t addr, const uint8_t *buf, size_t len),
        void **usr);

typedef void (*hs_common_usb_irq_callback_t)(void *usr, bool level);

typedef struct hs_common_usb_setup
{
    uint8_t request_type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
} hs_common_usb_setup_t;

void hs_common_usb_setup_init(hs_common_usb_setup_t *setup);
void hs_common_usb_setup_request_set(hs_common_usb_setup_t *setup,
        uint8_t request_type, uint8_t request);
void hs_common_usb_setup_request_get(const hs_common_usb_setup_t *setup,
        uint8_t *request_type, uint8_t *request);
void hs_common_usb_setup_params_set(hs_common_usb_setup_t *setup,
        uint16_t value, uint16_t index, uint16_t length);
void hs_common_usb_setup_params_get(const hs_common_usb_setup_t *setup,
        uint16_t *value, uint16_t *index, uint16_t *length);

/* 速度 */
#define HS_COMMON_USB_SPEED_FULL 0u
#define HS_COMMON_USB_SPEED_LOW 1u
#define HS_COMMON_USB_SPEED_HIGH 2u
#define HS_COMMON_USB_SPEED_SUPER 3u

/* 描述符类型 */
#define HS_COMMON_USB_DESC_DEVICE 0x01u
#define HS_COMMON_USB_DESC_CONFIG 0x02u
#define HS_COMMON_USB_DESC_STRING 0x03u
#define HS_COMMON_USB_DESC_INTERFACE 0x04u
#define HS_COMMON_USB_DESC_ENDPOINT 0x05u
#define HS_COMMON_USB_DESC_DEVICE_QUALIFIER 0x06u
#define HS_COMMON_USB_DESC_OTHER_SPEED_CONFIG 0x07u
#define HS_COMMON_USB_DESC_HID 0x21u
#define HS_COMMON_USB_DESC_REPORT 0x22u

/* 标准请求 */
#define HS_COMMON_USB_REQ_GET_STATUS 0x00u
#define HS_COMMON_USB_REQ_CLEAR_FEATURE 0x01u
#define HS_COMMON_USB_REQ_SET_FEATURE 0x03u
#define HS_COMMON_USB_REQ_SET_ADDRESS 0x05u
#define HS_COMMON_USB_REQ_GET_DESCRIPTOR 0x06u
#define HS_COMMON_USB_REQ_SET_DESCRIPTOR 0x07u
#define HS_COMMON_USB_REQ_GET_CONFIGURATION 0x08u
#define HS_COMMON_USB_REQ_SET_CONFIGURATION 0x09u
#define HS_COMMON_USB_REQ_GET_INTERFACE 0x0au
#define HS_COMMON_USB_REQ_SET_INTERFACE 0x0bu
#define HS_COMMON_USB_REQ_SYNCH_FRAME 0x0cu

/* 请求类型 */
#define HS_COMMON_USB_REQ_TYPE_DIR_IN 0x80u
#define HS_COMMON_USB_REQ_TYPE_TYPE_MASK 0x60u
#define HS_COMMON_USB_REQ_TYPE_STANDARD 0x00u
#define HS_COMMON_USB_REQ_TYPE_CLASS 0x20u
#define HS_COMMON_USB_REQ_TYPE_VENDOR 0x40u
#define HS_COMMON_USB_REQ_TYPE_RECIP_MASK 0x1fu
#define HS_COMMON_USB_REQ_RECIP_DEVICE 0x00u
#define HS_COMMON_USB_REQ_RECIP_INTERFACE 0x01u
#define HS_COMMON_USB_REQ_RECIP_ENDPOINT 0x02u

/* 特性 */
#define HS_COMMON_USB_FEATURE_ENDPOINT_HALT 0u
#define HS_COMMON_USB_FEATURE_DEVICE_REMOTE_WAKEUP 1u
#define HS_COMMON_USB_FEATURE_TEST_MODE 2u

/* 端点 */
#define HS_COMMON_USB_EP_DIR_IN 0x80u
#define HS_COMMON_USB_EP_NUM_MASK 0x0fu
#define HS_COMMON_USB_EP_ATTR_CONTROL 0u
#define HS_COMMON_USB_EP_ATTR_ISO 1u
#define HS_COMMON_USB_EP_ATTR_BULK 2u
#define HS_COMMON_USB_EP_ATTR_INTERRUPT 3u
#define HS_COMMON_USB_EP_ATTR_MASK 0x03u

/* HID 常量 */
#define HS_COMMON_USB_HID_KIND_KEYBOARD 1u
#define HS_COMMON_USB_HID_KIND_MOUSE 2u
#define HS_COMMON_USB_HID_KIND_TABLET 3u

#define HS_COMMON_USB_HID_REQ_GET_REPORT 0x01u
#define HS_COMMON_USB_HID_REQ_GET_IDLE 0x02u
#define HS_COMMON_USB_HID_REQ_GET_PROTOCOL 0x03u
#define HS_COMMON_USB_HID_REQ_SET_REPORT 0x09u
#define HS_COMMON_USB_HID_REQ_SET_IDLE 0x0au
#define HS_COMMON_USB_HID_REQ_SET_PROTOCOL 0x0bu

#define HS_COMMON_USB_HID_REPORT_INPUT 1u
#define HS_COMMON_USB_HID_REPORT_OUTPUT 2u
#define HS_COMMON_USB_HID_REPORT_FEATURE 3u
#define HS_COMMON_USB_HID_PROTOCOL_BOOT 0u
#define HS_COMMON_USB_HID_PROTOCOL_REPORT 1u

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_TYPES_H__
