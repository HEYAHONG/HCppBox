/***************************************************************
 * Name:      ehci_control.c
 * Purpose:   实现EHCI控制传输链处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "ehci_internal.h"
#include <string.h>

#define HS_COMMON_USB_EHCI_CTRL_OK 1
#define HS_COMMON_USB_EHCI_CTRL_NAK 0
#define HS_COMMON_USB_EHCI_CTRL_STOP -1

static uint32_t hs_common_usb_ehci_ctrl_len(uint32_t token)
{
    return (token & HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_MASK) >>
           HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_SHIFT;
}

static void hs_common_usb_ehci_ctrl_qtd_done(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qtd_t *qtd, bool toggle, uint32_t remaining, uint8_t errors)
{
    qtd->token &= ~(HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE |
                    HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_MASK |
                    HS_COMMON_USB_EHCI_QTD_TOKEN_ERROR_MASK);
    qtd->token |= ((remaining & 0x7fffu) << HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_SHIFT);
    qtd->token |= errors;
    if(toggle)
    {
        qtd->token ^= HS_COMMON_USB_EHCI_QTD_TOKEN_TOGGLE;
    }
    (void)ehci;
}

static hs_common_usb_device_t *hs_common_usb_ehci_ctrl_lookup_device(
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

static int hs_common_usb_ehci_ctrl_fail_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, hs_common_usb_ehci_qtd_t *source,
        bool inline_first, uint32_t source_addr, uint8_t errors)
{
    hs_common_usb_ehci_ctrl_qtd_done(ehci, source, false,
            hs_common_usb_ehci_ctrl_len(source->token), errors);
    if(!inline_first && source_addr != 0)
    {
        if(hs_common_usb_ehci_qtd_write_locked(ehci, source_addr, source) !=
           HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_CTRL_STOP;
        }
    }
    hs_common_usb_ehci_qh_halt_locked(qh, source, inline_first, source_addr);
    ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_ERRINT;
    return HS_COMMON_USB_EHCI_CTRL_STOP;
}

int hs_common_usb_ehci_process_control_locked(hs_common_usb_ehci_t *ehci,
        hs_common_usb_ehci_qh_t *qh, const hs_common_usb_ehci_qtd_t *source,
        bool inline_first, uint32_t source_addr)
{
    if(ehci == NULL || qh == NULL || source == NULL)
    {
        return HS_COMMON_USB_EHCI_CTRL_STOP;
    }
    hs_common_usb_ehci_qtd_t chain[8];
    uint32_t chain_addr[8];
    bool chain_inline[8];
    memset(chain, 0, sizeof(chain));
    memset(chain_addr, 0, sizeof(chain_addr));
    memset(chain_inline, 0, sizeof(chain_inline));
    memset(&chain[0], 0, sizeof(chain[0]));
    chain[0] = *source;
    chain_addr[0] = source_addr;
    chain_inline[0] = inline_first;
    uint32_t count = 1;
    uint32_t next_ptr = source->next;
    while((next_ptr & 1u) == 0 && next_ptr != 0)
    {
        if(count >= 8u)
        {
            return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                    inline_first, source_addr,
                    HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        }
        uint32_t a = next_ptr & ~0x1fu;
        if(a == 0 || hs_common_usb_ehci_qtd_read_locked(ehci, a, &chain[count]) !=
           HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_CTRL_STOP;
        }
        if((chain[count].token & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0)
        {
            break;
        }
        chain_addr[count] = a;
        chain_inline[count] = false;
        count++;
        next_ptr = chain[count - 1].next;
    }
    if(count < 2u || hs_common_usb_ehci_ctrl_len(chain[count - 1].token) != 0)
    {
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
    }
    uint32_t setup_len = hs_common_usb_ehci_ctrl_len(chain[0].token);
    if(setup_len != 8u)
    {
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
    }
    uint8_t setup8[8];
    uint8_t cpage0 = (uint8_t)((chain[0].token & HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK) >>
                               HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT);
    if(hs_common_usb_ehci_buf_read_locked(ehci, chain[0].bufptr, cpage0,
            setup8, 8) != HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return HS_COMMON_USB_EHCI_CTRL_STOP;
    }
    hs_common_usb_setup_t setup;
    if(!hs_common_usb_setup_parse(setup8, &setup))
    {
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
    }
    bool dir_in = (setup8[0] & HS_COMMON_USB_REQ_TYPE_DIR_IN) != 0;
    uint32_t expected_data_pid = dir_in ? HS_COMMON_USB_EHCI_QTD_PID_IN :
                                         HS_COMMON_USB_EHCI_QTD_PID_OUT;
    uint32_t expected_status_pid = dir_in ? HS_COMMON_USB_EHCI_QTD_PID_OUT :
                                           HS_COMMON_USB_EHCI_QTD_PID_IN;
    for(uint32_t i = 1; i + 1u < count; i++)
    {
        uint32_t pid = (chain[i].token & HS_COMMON_USB_EHCI_QTD_TOKEN_PID_MASK) >>
                       HS_COMMON_USB_EHCI_QTD_TOKEN_PID_SHIFT;
        if(pid != expected_data_pid)
        {
            return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                    inline_first, source_addr,
                    HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        }
    }
    if(((chain[count - 1u].token & HS_COMMON_USB_EHCI_QTD_TOKEN_PID_MASK) >>
        HS_COMMON_USB_EHCI_QTD_TOKEN_PID_SHIFT) != expected_status_pid)
    {
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr,
                HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
    }
    uint32_t data_total = 0;
    for(uint32_t i = 1; i + 1u < count; i++)
    {
        uint32_t l = hs_common_usb_ehci_ctrl_len(chain[i].token);
        if(data_total + l > 4096u)
        {
            return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                    inline_first, source_addr,
                    HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        }
        data_total += l;
    }
    if(!dir_in)
    {
        if(data_total < setup.length)
        {
            return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                    inline_first, source_addr,
                    HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        }
        uint32_t pos = 0;
        for(uint32_t i = 1; i + 1u < count; i++)
        {
            uint32_t l = hs_common_usb_ehci_ctrl_len(chain[i].token);
            if(l == 0)
            {
                continue;
            }
            uint8_t cp = (uint8_t)((chain[i].token & HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK) >>
                                   HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT);
            if(hs_common_usb_ehci_buf_read_locked(ehci, chain[i].bufptr, cp,
                    ehci->io_buf + pos, l) != HS_COMMON_USB_OK)
            {
                hs_common_usb_ehci_guest_error_locked(ehci);
                return HS_COMMON_USB_EHCI_CTRL_STOP;
            }
            pos += l;
        }
    }
    hs_common_usb_device_t *dev = hs_common_usb_ehci_ctrl_lookup_device(ehci,
            (uint8_t)(qh->epchar & HS_COMMON_USB_EHCI_QH_EPCHAR_DEVADDR_MASK));
    if(dev == NULL)
    {
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr, HS_COMMON_USB_EHCI_QTD_TOKEN_HALT);
    }
    size_t actual = 0;
    hs_common_usb_error_t err = hs_common_usb_device_control(dev, setup8,
            ehci->io_buf, data_total, &actual);
    if(err == HS_COMMON_USB_ERR_NAK)
    {
        return HS_COMMON_USB_EHCI_CTRL_NAK;
    }
    if(err != HS_COMMON_USB_OK)
    {
        uint8_t em = (err == HS_COMMON_USB_ERR_STALL) ?
                     HS_COMMON_USB_EHCI_QTD_TOKEN_HALT :
                     (HS_COMMON_USB_EHCI_QTD_TOKEN_HALT | HS_COMMON_USB_EHCI_QTD_TOKEN_XACTERR);
        return hs_common_usb_ehci_ctrl_fail_locked(ehci, qh, &chain[0],
                inline_first, source_addr, em);
    }
    if(actual > data_total)
    {
        actual = data_total;
    }
    bool dtc = (qh->epchar & HS_COMMON_USB_EHCI_QH_EPCHAR_DTC) != 0;
    bool int_pending = false;
    bool short_packet = false;
    uint32_t left = (uint32_t)actual;
    uint32_t pos = 0;
    hs_common_usb_ehci_ctrl_qtd_done(ehci, &chain[0], false, 0, 0);
    if(!chain_inline[0])
    {
        if(hs_common_usb_ehci_qtd_write_locked(ehci, chain_addr[0], &chain[0]) !=
           HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_CTRL_STOP;
        }
    }
    for(uint32_t i = 1; i + 1u < count; i++)
    {
        uint32_t len = hs_common_usb_ehci_ctrl_len(chain[i].token);
        uint32_t consumed = 0;
        if(dir_in && len != 0)
        {
            consumed = left;
            if(consumed > len)
            {
                consumed = len;
            }
            if(consumed != 0)
            {
                uint8_t cp = (uint8_t)((chain[i].token & HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK) >>
                                       HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT);
                if(hs_common_usb_ehci_buf_write_locked(ehci, chain[i].bufptr, cp,
                        ehci->io_buf + pos, consumed) != HS_COMMON_USB_OK)
                {
                    hs_common_usb_ehci_guest_error_locked(ehci);
                    return HS_COMMON_USB_EHCI_CTRL_STOP;
                }
                uint16_t off = (uint16_t)(chain[i].bufptr[0] & 0xfffu);
                hs_common_usb_ehci_buf_advance(chain[i].bufptr, &cp, &off, consumed);
                chain[i].bufptr[0] = (chain[i].bufptr[0] & 0xfffff000u) | off;
                chain[i].token &= ~HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK;
                chain[i].token |= ((uint32_t)cp << HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_SHIFT) &
                                  HS_COMMON_USB_EHCI_QTD_TOKEN_CPAGE_MASK;
                left -= consumed;
                pos += consumed;
            }
            if(consumed < len)
            {
                short_packet = true;
            }
        }
        if((chain[i].token & HS_COMMON_USB_EHCI_QTD_TOKEN_IOC) != 0)
        {
            int_pending = true;
        }
        uint32_t remaining = dir_in ? (len - consumed) : 0u;
        hs_common_usb_ehci_ctrl_qtd_done(ehci, &chain[i], dtc, remaining, 0);
        if(hs_common_usb_ehci_qtd_write_locked(ehci, chain_addr[i], &chain[i]) !=
           HS_COMMON_USB_OK)
        {
            hs_common_usb_ehci_guest_error_locked(ehci);
            return HS_COMMON_USB_EHCI_CTRL_STOP;
        }
    }
    uint32_t status_idx = count - 1u;
    if((chain[status_idx].token & HS_COMMON_USB_EHCI_QTD_TOKEN_IOC) != 0)
    {
        int_pending = true;
    }
    hs_common_usb_ehci_ctrl_qtd_done(ehci, &chain[status_idx], false, 0, 0);
    if(hs_common_usb_ehci_qtd_write_locked(ehci, chain_addr[status_idx],
            &chain[status_idx]) != HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return HS_COMMON_USB_EHCI_CTRL_STOP;
    }
    if(short_packet || int_pending)
    {
        ehci->usbsts |= HS_COMMON_USB_EHCI_USBSTS_INT;
    }
    if(hs_common_usb_ehci_qh_advance_locked(ehci, qh, chain[status_idx].next,
            chain[status_idx].altnext) != HS_COMMON_USB_OK)
    {
        hs_common_usb_ehci_guest_error_locked(ehci);
        return HS_COMMON_USB_EHCI_CTRL_STOP;
    }
    return HS_COMMON_USB_EHCI_CTRL_OK;
}
