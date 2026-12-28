/***************************************************************
 * Name:      usb_guest_mem.h
 * Purpose:   声明USB guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_CORE_USB_GUEST_MEM_H__
#define __HS_COMMON_USB_CORE_USB_GUEST_MEM_H__
#include "usb_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

hs_common_usb_error_t hs_common_usb_guest_mem_read(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, void *buf, size_t len);
hs_common_usb_error_t hs_common_usb_guest_mem_write(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, const void *buf, size_t len);
hs_common_usb_error_t hs_common_usb_guest_mem_read_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t *val);
hs_common_usb_error_t hs_common_usb_guest_mem_read_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t *val);
hs_common_usb_error_t hs_common_usb_guest_mem_read_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t *val);
hs_common_usb_error_t hs_common_usb_guest_mem_write_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t val);
hs_common_usb_error_t hs_common_usb_guest_mem_write_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t val);
hs_common_usb_error_t hs_common_usb_guest_mem_write_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t val);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_GUEST_MEM_H__
