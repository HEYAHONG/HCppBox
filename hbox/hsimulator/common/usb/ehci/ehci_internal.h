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

void hs_common_usb_ehci_update_irq_locked(hs_common_usb_ehci_t *ehci);
void hs_common_usb_ehci_reset_locked(hs_common_usb_ehci_t *ehci);
void hs_common_usb_ehci_update_status_locked(hs_common_usb_ehci_t *ehci);
void hs_common_usb_ehci_guest_error_locked(hs_common_usb_ehci_t *ehci);
void hs_common_usb_ehci_port_write_locked(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, uint32_t data);
bool hs_common_usb_ehci_lock_same(const hs_common_usb_lock_t *a,
        const hs_common_usb_lock_t *b);

hs_common_usb_error_t hs_common_usb_ehci_qtd_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qtd_t *qtd);
hs_common_usb_error_t hs_common_usb_ehci_qtd_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qtd_t *qtd);
hs_common_usb_error_t hs_common_usb_ehci_qh_read_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, hs_common_usb_ehci_qh_t *qh);
hs_common_usb_error_t hs_common_usb_ehci_qh_write_locked(hs_common_usb_ehci_t *ehci,
        uint32_t addr, const hs_common_usb_ehci_qh_t *qh);

hs_common_usb_error_t hs_common_usb_ehci_buf_read_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, uint8_t *buf, uint32_t len);
hs_common_usb_error_t hs_common_usb_ehci_buf_write_locked(hs_common_usb_ehci_t *ehci,
        const uint32_t bufptr[5], uint8_t cpage, const uint8_t *buf, uint32_t len);
void hs_common_usb_ehci_buf_advance(const uint32_t bufptr_in[5], uint8_t *cpage,
        uint16_t *offset, uint32_t len);

/* 返回值: 1 有进展, 0 无工作, -1 已停止/错误 */
hs_common_usb_error_t hs_common_usb_ehci_qh_advance_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, uint32_t next_ptr, uint32_t altnext);
void hs_common_usb_ehci_qh_halt_locked(hs_common_usb_ehci_qh_t *qh,
        const hs_common_usb_ehci_qtd_t *qtd, bool inline_first, uint32_t source_addr);
int hs_common_usb_ehci_process_control_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, const hs_common_usb_ehci_qtd_t *source,
        bool inline_first, uint32_t source_addr);
int hs_common_usb_ehci_process_qh_locked(hs_common_usb_ehci_t *ehci,
        uint32_t qh_addr, bool periodic, uint32_t qtd_budget);
void hs_common_usb_ehci_sched_periodic_locked(hs_common_usb_ehci_t *ehci);
void hs_common_usb_ehci_sched_async_locked(hs_common_usb_ehci_t *ehci);

#endif // __HS_COMMON_USB_EHCI_INTERNAL_H__
