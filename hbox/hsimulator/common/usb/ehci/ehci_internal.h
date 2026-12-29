/***************************************************************
 * Name:      ehci_internal.h
 * Purpose:   声明EHCI内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_EHCI_INTERNAL_H__
#define __HS_COMMON_USB_EHCI_INTERNAL_H__
#include "ehci.h"

typedef struct hs_common_usb_ehci_qtd
{
    uint32_t next;
    uint32_t altnext;
    uint32_t token;
    uint32_t bufptr[5];
} hs_common_usb_ehci_qtd_t;

typedef struct hs_common_usb_ehci_qh
{
    uint32_t next;
    uint32_t epchar;
    uint32_t epcap;
    uint32_t current_qtd;
    uint32_t next_qtd;
    uint32_t altnext_qtd;
    uint32_t token;
    uint32_t bufptr[5];
} hs_common_usb_ehci_qh_t;

/**
 * \brief 更新EHCI状态
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_update_irq_locked(hs_common_usb_ehci_t *ehci);
/**
 * \brief 复位EHCI实例
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_reset_locked(hs_common_usb_ehci_t *ehci);
/**
 * \brief 更新EHCI状态
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_update_status_locked(hs_common_usb_ehci_t *ehci);
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_guest_error_locked(hs_common_usb_ehci_t *ehci);
/**
 * \brief 写入EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param data 写入数据
 */
void hs_common_usb_ehci_port_write_locked(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, uint32_t data);
/**
 * \brief 执行EHCI公开接口操作
 * \param a a 参数
 * \param b b 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_ehci_lock_same(const hs_common_usb_lock_t *a,
        const hs_common_usb_lock_t *b);

/**
 * \brief 读取EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param qtd qtd 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_qtd_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qtd_t *qtd);
/**
 * \brief 写入EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param qtd qtd 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_qtd_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qtd_t *qtd);
/**
 * \brief 读取EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param qh qh 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_qh_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qh_t *qh);
/**
 * \brief 写入EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param qh qh 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_qh_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qh_t *qh);

/**
 * \brief 读取EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param bufptr bufptr 参数
 * \param cpage cpage 参数
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_buf_read_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, uint8_t *buf, uint32_t len);
/**
 * \brief 写入EHCI相关数据/寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param bufptr bufptr 参数
 * \param cpage cpage 参数
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_buf_write_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, const uint8_t *buf, uint32_t len);
/**
 * \brief 执行EHCI公开接口操作
 * \param bufptr_in bufptr_in 参数
 * \param cpage cpage 参数
 * \param offset 偏移量
 * \param len 数据长度（字节）
 */
void hs_common_usb_ehci_buf_advance(const uint32_t bufptr_in[5], uint8_t *cpage,
        uint16_t *offset, uint32_t len);

/* 返回值: 1 有进展, 0 无工作, -1 已停止/错误 */
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 * \param qh qh 参数
 * \param next_ptr next_ptr 参数
 * \param altnext altnext 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_qh_advance_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, uint32_t next_ptr, uint32_t altnext);
/**
 * \brief 执行EHCI公开接口操作
 * \param qh qh 参数
 * \param qtd qtd 参数
 * \param inline_first inline_first 参数
 * \param source_addr source_addr 地址参数
 */
void hs_common_usb_ehci_qh_halt_locked(hs_common_usb_ehci_qh_t *qh,
        const hs_common_usb_ehci_qtd_t *qtd, bool inline_first, uint32_t source_addr);
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 * \param qh qh 参数
 * \param source source 参数
 * \param inline_first inline_first 参数
 * \param source_addr source_addr 地址参数
 * \return 返回对应数值或状态值
 */
int hs_common_usb_ehci_process_control_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, const hs_common_usb_ehci_qtd_t *source,
        bool inline_first, uint32_t source_addr);
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 * \param qh_addr qh_addr 地址参数
 * \param periodic periodic 参数
 * \param qtd_budget qtd_budget 参数
 * \return 返回对应数值或状态值
 */
int hs_common_usb_ehci_process_qh_locked(hs_common_usb_ehci_t *ehci,
        uint32_t qh_addr, bool periodic, uint32_t qtd_budget);
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_sched_periodic_locked(hs_common_usb_ehci_t *ehci);
/**
 * \brief 执行EHCI公开接口操作
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_sched_async_locked(hs_common_usb_ehci_t *ehci);

#endif // __HS_COMMON_USB_EHCI_INTERNAL_H__
