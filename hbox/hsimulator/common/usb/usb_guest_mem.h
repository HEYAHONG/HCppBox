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

/**
 * \brief 读取USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_read(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, void *buf, size_t len);
/**
 * \brief 写入USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_write(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, const void *buf, size_t len);
/**
 * \brief 读取USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_read_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t *val);
/**
 * \brief 读取USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_read_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t *val);
/**
 * \brief 读取USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_read_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t *val);
/**
 * \brief 写入USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_write_u16(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint16_t val);
/**
 * \brief 写入USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_write_u32(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint32_t val);
/**
 * \brief 写入USB guest 内存相关数据/寄存器
 * \param m m 参数
 * \param addr 地址（字节单位）
 * \param val 输出值指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_guest_mem_write_u64(
        const hs_common_usb_guest_mem_t *m, uint64_t addr, uint64_t val);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_GUEST_MEM_H__
