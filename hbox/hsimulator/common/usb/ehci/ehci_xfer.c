/***************************************************************
 * Name:      ehci_xfer.c
 * Purpose:   实现EHCI qTD/QH读写、非控制传输与QH处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"
#include <string.h>

#define HS_COMMON_USB_EHCI_XFER_OK 1
#define HS_COMMON_USB_EHCI_XFER_NAK 0
#define HS_COMMON_USB_EHCI_XFER_STOP -1

static uint32_t hs_common_usb_ehci_qtd_len(uint32_t token)
{
    return (token & HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_MASK) >>
           HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_SHIFT;
}

static void hs_common_usb_ehci_qtd_clear_active(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qtd_t *qtd, bool dtc, uint32_t remaining, uint8_t errors)
{
    qtd->token &= ~(HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE |
                    HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_MASK |
                    HS_COMMON_USB_EHCI_QTD_TOKEN_ERROR_MASK);
    qtd->token |= ((remaining & 0x7fffu) << HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_SHIFT);
    qtd->token |= errors;
    if(dtc)
    {
        qtd->token ^= HS_COMMON_USB_EHCI_QTD_TOKEN_TOGGLE;
    }
    (void)ehci;
}

static uint32_t hs_common_usb_ehci_qh_get_devaddr(const hs_common_usb_ehci_qh_t *qh)
{
    return qh->epchar & HS_COMMON_USB_EHCI_QH_EPCHAR_DEVADDR_MASK;
}

static hs_common_usb_device_t *hs_common_usb_ehci_lookup_device_locked(
        hs_common_usb_ehci_t *ehci, uint8_t addr)
{
    for(uint8_t i = 0; i < HS_COMMON_USB_EHCI_PORTS; i++)
    {
        if(ehci->ports[i].flags.attached && ehci->ports[i].dev != NULL)
        {
            if(addr == 0 || ehci->ports[i].dev->address == addr)
            {
                return ehci->ports[i].dev;
            }
        }
    }
    return NULL;
}

hs_common_usb_error_t hs_common_usb_ehci_qh_advance_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, uint32_t next_ptr, uint32_t altnext)
{
    if(ehci == NULL || qh == NULL)
    {
        return HS_COMMON_USB_ERR_INVALID_ARG;
    }
    qh->altnext_qtd = altnext;
    if((next_ptr & 1u) != 0 || (next_ptr & ~0x1fu) == 0)
    {
        qh->current_qtd = 0;
        qh->next_qtd = next_ptr != 0 ? next_ptr : 1u;
        qh->token = 0;
        memset(qh->bufptr, 0, sizeof(qh->bufptr));
        return HS_COMMON_USB_OK;
    }
    uint32_t addr = next_ptr & ~0x1fu;
    hs_common_usb_ehci_qtd_t nq;
    hs_common_usb_error_t err = hs_common_usb_ehci_qtd_read_locked(ehci, addr, &nq);
    if(err != HS_COMMON_USB_OK)
    {
        return err;
    }
    qh->token = nq.token;
    memcpy(qh->bufptr, nq.bufptr, sizeof(qh->bufptr));
    if((nq.token & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) != 0)
    {
        qh->current_qtd = addr;
        qh->next_qtd = nq.next;
        qh->altnext_qtd = nq.altnext;
    }
    else
    {
        qh->current_qtd = 0;
        qh->next_qtd = next_ptr;
    }
    return HS_COMMON_USB_OK;
}

void hs_common_usb_ehci_qh_halt_locked(hs_common_usb_ehci_qh_t *qh,
        const hs_common_usb_ehci_qtd_t *qtd, bool inline_first, uint32_t source_addr)
{
    if(qh == NULL || qtd == NULL)
    {
        return;
    }
    qh->token = qtd->token;
    memcpy(qh->bufptr, qtd->bufptr, sizeof(qh->bufptr));
    if(inline_first)
    {
        qh->current_qtd = 0;
        qh->next_qtd = qtd->next;
    }
    else
    {
        qh->current_qtd = 0;
        qh->next_qtd = source_addr;
        qh->altnext_qtd = qtd->altnext;
    }
}

static hs_common_usb_error_t hs_common_usb_ehci_select_qtd_locked(
        hs_common_usb_ehci_t *ehci, const hs_common_usb_ehci_qh_t *qh,
        bool *inline_first, uint32_t *addr, hs_common_usb_ehci_qtd_t *qtd)
{
    *inline_first = false;
    *addr = 0;
    if(qh->current_qtd != 0 && (qh->current_qtd & 1u) == 0)
    {
        uint32_t a = qh->current_qtd & ~0x1fu;
        if(a != 0)
        {
            if(hs_common_usb_ehci_qtd_read_locked(ehci, a, qtd) != HS_COMMON_USB_OK)
            {
                return HS_COMMON_USB_ERR_IO;
            }
            if((qtd->token & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) != 0)
            {
                *addr = a;
                return HS_COMMON_USB_OK;
            }
        }
    }
    if((qh->token & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) != 0)
    {
        qtd->next = qh->next_qtd;
        qtd->altnext = qh->altnext_qtd;
        qtd->token = qh->token;
        memcpy(qtd->bufptr, qh->bufptr, sizeof(qtd->bufptr));
        *inline_first = true;
        return HS_COMMON_USB_OK;
    }
    if((qh->next_qtd & 1u) == 0 && qh->next_qtd != 0)
    {
        uint32_t a = qh->next_qtd & ~0x1fu;
        if(a != 0)
        {
            if(hs_common_usb_ehci_qtd_read_locked(ehci, a, qtd) != HS_COMMON_USB_OK)
            {
                return HS_COMMON_USB_ERR_IO;
            }
            if((qtd->token & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) != 0)
            {
                *addr = a;
                return HS_COMMON_USB_OK;
            }
        }
    }
    return HS_COMMON_USB_ERR_NOT_FOUND;
}

int hs_common_usb_ehci_process_control_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, const hs_common_usb_ehci_qtd_t *source,
        bool inline_first, uint32_t source_addr);

static int hs_common_usb_ehci_process_noncontrol_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, hs_common_usb_ehci_qtd_t *qtd,
        bool inline_first, uint32_t addr)
{
    uint32_t pid = (qtd->token & HS_COMMON_USB_EHCI_QTD_TOKEN_PID_MASK) >>
                   HS_COMMON_USB_EHCI_QTD_TOKEN_PID_SHIFT;
    uint32_t len = hs_common_usb_ehci_qtd_len(qtd->token);
    uint8_t cpage = (uint8_t)((qtd->token & HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK) >>
                              HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT);
    bool dtc = (qh->epchar & HS_COMMON_USB_EHCI_QH_EPCHAR_DTC) != 0;
    uint8_t epnum = (uint8_t)((qh->epchar >> HS_COMMON_USB_EHCI_QH_EPCHAR_EP_SHIFT) & 0x0fu);
    if(pid != HS_COMMON_USB_EHCI_QTD_PID_IN && pid != HS_COMMON_USB_EHCI_QTD_PID_OUT)
    {
        hs_common_usb_ehci_qtd_clear_active(ehci, qtd, false, len,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        if(!inline_first)
        {
            (void)hs_common_usb_ehci_qtd_write_locked(ehci, addr, qtd);
        }
        hs_common_usb_ehci_qh_halt_locked(qh, qtd, inline_first, addr);
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ERRINT;
        return HS_COMMON_USB_EHCI_XFER_STOP;
    }
    if(len > 4096u || epnum == 0)
    {
        hs_common_usb_ehci_qtd_clear_active(ehci, qtd, false, len,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        if(!inline_first)
        {
            (void)hs_common_usb_ehci_qtd_write_locked(ehci, addr, qtd);
        }
        hs_common_usb_ehci_qh_halt_locked(qh, qtd, inline_first, addr);
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ERRINT;
        return HS_COMMON_USB_EHCI_XFER_STOP;
    }
    hs_common_usb_device_t *dev = hs_common_usb_ehci_lookup_device_locked(ehci,
            (uint8_t)hs_common_usb_ehci_qh_get_devaddr(qh));
    if(dev == NULL)
    {
        hs_common_usb_ehci_qtd_clear_active(ehci, qtd, false, len,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT);
        if(!inline_first)
        {
            (void)hs_common_usb_ehci_qtd_write_locked(ehci, addr, qtd);
        }
        hs_common_usb_ehci_qh_halt_locked(qh, qtd, inline_first, addr);
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ERRINT;
        return HS_COMMON_USB_EHCI_XFER_STOP;
    }
    size_t actual = 0;
    hs_common_usb_error_t err;
    bool in = pid == HS_COMMON_USB_EHCI_QTD_PID_IN;
    if(in)
    {
        err = hs_common_usb_device_endpoint_in(dev, epnum | HS_COMMON_USB_EP_DIR_IN,
                ehci->io_buf, len, &actual);
    }
    else
    {
        err = hs_common_usb_ehci_buf_read_locked(ehci, qtd->bufptr, cpage,
                ehci->io_buf, len);
        if(err != HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_XFER_STOP;
        }
        err = hs_common_usb_device_endpoint_out(dev, epnum, ehci->io_buf, len, &actual);
    }
    if(err == HS_COMMON_USB_ERR_NAK)
    {
        return HS_COMMON_USB_EHCI_XFER_NAK;
    }
    if(err != HS_COMMON_USB_OK)
    {
        uint8_t em = (err == HS_COMMON_USB_ERR_STALL) ?
                     HS_COMMON_USB_EHCI_QTD_TOKEN_HALT :
                     (HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        hs_common_usb_ehci_qtd_clear_active(ehci, qtd, false, len, em);
        if(!inline_first)
        {
            (void)hs_common_usb_ehci_qtd_write_locked(ehci, addr, qtd);
        }
        hs_common_usb_ehci_qh_halt_locked(qh, qtd, inline_first, addr);
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ERRINT;
        return HS_COMMON_USB_EHCI_XFER_STOP;
    }
    if(actual > len)
    {
        actual = len;
    }
    uint32_t remaining = in ? (len - (uint32_t)actual) : 0u;
    if(in)
    {
        if(actual != 0)
        {
            hs_common_usb_error_t werr = hs_common_usb_ehci_buf_write_locked(ehci,
                    qtd->bufptr, cpage, ehci->io_buf, (uint32_t)actual);
            if(werr != HS_COMMON_USB_OK)
            {
                hs_common_usb_ehci_guest_error_locked(ehci);
                return HS_COMMON_USB_EHCI_XFER_STOP;
            }
            uint16_t off = (uint16_t)(qtd->bufptr[0] & 0xfffu);
            hs_common_usb_ehci_buf_advance(qtd->bufptr, &cpage, &off, (uint32_t)actual);
            qtd->bufptr[0] = (qtd->bufptr[0] & 0xfffff000u) | off;
        }
    }
    uint32_t oldtoken = qtd->token;
    hs_common_usb_ehci_qtd_clear_active(ehci, qtd, dtc, remaining, 0);
    qtd->token &= ~HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK;
    qtd->token |= ((uint32_t)cpage << HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT) &
                  HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK;
    if(!inline_first)
    {
        if(hs_common_usb_ehci_qtd_write_locked(ehci, addr, qtd) != HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_XFER_STOP;
        }
    }
    if((oldtoken & HS_COMMON_USB_EHCI_QTD_TOKEN_IOC) != 0 ||
       (in && (uint32_t)actual < len))
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_INT;
    }
    if(hs_common_usb_ehci_qh_advance_locked(ehci, qh, qtd->next, qtd->altnext) !=
       HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return HS_COMMON_USB_EHCI_XFER_STOP;
    }
    return HS_COMMON_USB_EHCI_XFER_OK;
}

int hs_common_usb_ehci_process_qh_locked(hs_common_usb_ehci_t *ehci,
        uint32_t qh_addr, bool periodic, uint32_t qtd_budget)
{
    (void)periodic;
    if(ehci == NULL || ehci->flags.guest_error)
    {
        return -1;
    }
    hs_common_usb_ehci_qh_t qh;
    if(hs_common_usb_ehci_qh_read_locked(ehci, qh_addr, &qh) != HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return -1;
    }
    int progress = 0;
    for(uint32_t i = 0; i < qtd_budget && !ehci->flags.guest_error; i++)
    {
        bool inline_first = false;
        uint32_t addr = 0;
        hs_common_usb_ehci_qtd_t qtd;
        hs_common_usb_error_t err = hs_common_usb_ehci_select_qtd_locked(ehci,
                &qh, &inline_first, &addr, &qtd);
        if(err == HS_COMMON_USB_ERR_NOT_FOUND)
        {
            break;
        }
        if(err != HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return -1;
        }
        int result;
        if(((qtd.token & HS_COMMON_USB_EHCI_QTD_TOKEN_PID_MASK) >>
            HS_COMMON_USB_EHCI_QTD_TOKEN_PID_SHIFT) == HS_COMMON_USB_EHCI_QTD_PID_SETUP)
        {
            result = hs_common_usb_ehci_process_control_locked(ehci, &qh, &qtd,
                    inline_first, addr);
        }
        else
        {
            result = hs_common_usb_ehci_process_noncontrol_locked(ehci, &qh, &qtd,
                    inline_first, addr);
        }
        if(result == HS_COMMON_USB_EHCI_XFER_OK)
        {
            progress = 1;
            if(hs_common_usb_ehci_qh_write_locked(ehci, qh_addr, &qh) != HS_COMMON_USB_OK)
            {
                hs_common_usb_ehci_guest_error_locked(ehci);
                return -1;
            }
        }
        else
        {
            if(!ehci->flags.guest_error &&
               hs_common_usb_ehci_qh_write_locked(ehci, qh_addr, &qh) != HS_COMMON_USB_OK)
            {
                hs_common_usb_ehci_guest_error_locked(ehci);
                return -1;
            }
            break;
        }
    }
    return progress;
}
