/***************************************************************
 * Name:      xhci_xfer.c
 * Purpose:   实现XHCI传输环TD处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

static int hs_common_usb_xhci_td_normal_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        hs_common_usb_xhci_td_item_t *items, uint32_t count,
        uint64_t dq, uint8_t ccs)
{
    hs_common_usb_xhci_ep_t *ep = &slot->ep[dci];
    bool in = (ep->type == HS_COMMON_USB_XHCI_EP_TYPE_BULK_IN ||
               ep->type == HS_COMMON_USB_XHCI_EP_TYPE_INT_IN);
    uint32_t requested = 0;
    for(uint32_t i = 0; i < count; i++)
    {
        uint32_t type = hs_common_usb_xhci_td_type(&items[i].trb);
        if(type == HS_COMMON_USB_XHCI_TRB_ISOCH)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        if(type != HS_COMMON_USB_XHCI_TRB_NORMAL &&
           type != HS_COMMON_USB_XHCI_TRB_EVENT_DATA &&
           type != HS_COMMON_USB_XHCI_TRB_NOOP)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        if(type == HS_COMMON_USB_XHCI_TRB_NORMAL)
        {
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            bool idt = (items[i].trb.control & HS_COMMON_USB_XHCI_TRB_IDT) != 0;
            if(idt && in)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                        HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
                return HS_COMMON_USB_XHCI_TD_STOP;
            }
            if(idt && len > 8u)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                        HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
                return HS_COMMON_USB_XHCI_TD_STOP;
            }
            if(requested + len > 4096u)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                        HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
                return HS_COMMON_USB_XHCI_TD_STOP;
            }
            requested += len;
        }
    }
    if(!in)
    {
        uint32_t pos = 0;
        for(uint32_t i = 0; i < count; i++)
        {
            if(hs_common_usb_xhci_td_type(&items[i].trb) != HS_COMMON_USB_XHCI_TRB_NORMAL)
            {
                continue;
            }
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            bool idt = (items[i].trb.control & HS_COMMON_USB_XHCI_TRB_IDT) != 0;
            if(idt)
            {
                uint8_t tmp[8];
                hs_common_usb_store_le64(tmp, items[i].trb.parameter);
                memcpy(xhci->io_buf + pos, tmp, len);
            }
            else if(len != 0)
            {
                if(hs_common_usb_guest_mem_read(&xhci->mem,
                        items[i].trb.parameter, xhci->io_buf + pos, len) !=
                   HS_COMMON_USB_OK)
                {
                    hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci,
                            dq, ccs, HS_COMMON_USB_XHCI_CC_DATA_BUFFER_ERROR,
                            items[i].addr, true);
                    return HS_COMMON_USB_XHCI_TD_STOP;
                }
            }
            pos += len;
        }
    }
    size_t actual = 0;
    if(requested != 0)
    {
        hs_common_usb_device_t *dev = hs_common_usb_xhci_td_device_locked(xhci, slot);
        uint8_t epnum = (uint8_t)(dci / 2u);
        if(dev == NULL || epnum == 0 || epnum > 15u)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_STALL_ERROR, items[0].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        hs_common_usb_error_t err;
        if(in)
        {
            err = hs_common_usb_device_endpoint_in(dev, epnum | HS_COMMON_USB_EP_DIR_IN,
                    xhci->io_buf, requested, &actual);
        }
        else
        {
            err = hs_common_usb_device_endpoint_out(dev, epnum, xhci->io_buf,
                    requested, &actual);
        }
        if(err == HS_COMMON_USB_ERR_NAK)
        {
            return HS_COMMON_USB_XHCI_TD_NAK;
        }
        if(err == HS_COMMON_USB_ERR_STALL)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_STALL_ERROR, items[count - 1u].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        if(err != HS_COMMON_USB_OK)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[0].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
    }
    if(actual > requested)
    {
        actual = requested;
    }
    if(in && actual != 0)
    {
        uint32_t left = (uint32_t)actual;
        uint32_t pos = 0;
        for(uint32_t i = 0; i < count && left != 0; i++)
        {
            if(hs_common_usb_xhci_td_type(&items[i].trb) != HS_COMMON_USB_XHCI_TRB_NORMAL)
            {
                continue;
            }
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            uint32_t n = left < len ? left : len;
            if(n != 0 && hs_common_usb_guest_mem_write(&xhci->mem,
                    items[i].trb.parameter, xhci->io_buf + pos, n) !=
               HS_COMMON_USB_OK)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci,
                        dq, ccs, HS_COMMON_USB_XHCI_CC_DATA_BUFFER_ERROR,
                        items[i].addr, true);
                return HS_COMMON_USB_XHCI_TD_STOP;
            }
            pos += n;
            left -= n;
        }
    }
    uint32_t transferred = (uint32_t)actual;
    if(transferred > requested)
    {
        transferred = requested;
    }
    uint32_t residual = requested - transferred;
    bool short_packet = transferred < requested;
    uint32_t chosen = 0;
    bool has_ioc = false;
    if(hs_common_usb_xhci_td_event_needed(items, count, short_packet, &chosen, &has_ioc))
    {
        uint8_t cc = short_packet ? HS_COMMON_USB_XHCI_CC_SHORT_PACKET :
                                    HS_COMMON_USB_XHCI_CC_SUCCESS;
        hs_common_usb_xhci_td_post_event(xhci, items[chosen].addr, cc, residual,
                slot_id, dci);
    }
    uint32_t cumulative = 0;
    uint32_t left_xfer = transferred;
    bool posted_normal_event = false;
    if(hs_common_usb_xhci_td_event_needed(items, count, short_packet, &chosen, &has_ioc))
    {
        posted_normal_event = true;
    }
    for(uint32_t i = 0; i < count; i++)
    {
        uint32_t type = hs_common_usb_xhci_td_type(&items[i].trb);
        if(type == HS_COMMON_USB_XHCI_TRB_NORMAL)
        {
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            uint32_t n = left_xfer < len ? left_xfer : len;
            cumulative += n;
            left_xfer -= n;
        }
        else if(type == HS_COMMON_USB_XHCI_TRB_EVENT_DATA)
        {
            (void)hs_common_usb_xhci_event_post_locked(xhci,
                    items[i].trb.parameter,
                    ((uint32_t)HS_COMMON_USB_XHCI_CC_SUCCESS << 24) | cumulative,
                    HS_COMMON_USB_XHCI_TRB_TRANSFER_EVENT, slot_id, dci, 4u);
        }
    }
    if(!posted_normal_event && count != 0 &&
       hs_common_usb_xhci_td_type(&items[count - 1u].trb) == HS_COMMON_USB_XHCI_TRB_NOOP)
    {
        hs_common_usb_xhci_td_post_event(xhci, items[count - 1u].addr,
                HS_COMMON_USB_XHCI_CC_SUCCESS, 0, slot_id, dci);
    }
    ep->dequeue = dq;
    ep->dcs = ccs;
    ep->state = HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_RUNNING);
    return HS_COMMON_USB_XHCI_TD_OK;
}

void hs_common_usb_xhci_process_ep_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, uint8_t dci, uint32_t *trb_budget)
{
    if(xhci == NULL || trb_budget == NULL || slot_id == 0 ||
       slot_id > HS_COMMON_USB_XHCI_MAX_SLOTS || dci == 0 || dci > 31u ||
       xhci->flags.guest_error)
    {
        return;
    }
    hs_common_usb_xhci_slot_t *slot = &xhci->slots[slot_id];
    hs_common_usb_xhci_ep_t *ep = &slot->ep[dci];
    if(!slot->enabled || !ep->flags.enabled || ep->state != HS_COMMON_USB_XHCI_EP_STATE_RUNNING)
    {
        ep->flags.pending = 0;
        slot->pending_mask &= ~(1u << dci);
        return;
    }
    uint32_t max_td = xhci->max_trbs_per_td ? xhci->max_trbs_per_td : 8u;
    if(max_td > 8u)
    {
        max_td = 8u;
    }
    bool ring_empty = false;
    while(*trb_budget > 0u && ep->state == HS_COMMON_USB_XHCI_EP_STATE_RUNNING &&
          !xhci->flags.guest_error && !ring_empty)
    {
        uint64_t dq = ep->dequeue;
        uint8_t ccs = ep->dcs;
        hs_common_usb_xhci_td_item_t items[8];
        uint32_t count = 0;
        bool complete = false;
        while(count < max_td && *trb_budget > 0u)
        {
            uint64_t trb_addr = 0;
            hs_common_usb_xhci_trb_t trb;
            uint64_t local_dq = dq;
            uint8_t local_ccs = ccs;
            hs_common_usb_error_t err = hs_common_usb_xhci_ring_next_locked(xhci,
                    &local_dq, &local_ccs, &trb_addr, &trb);
            if(err == HS_COMMON_USB_ERR_NOT_FOUND)
            {
                ring_empty = true;
                break;
            }
            if(err != HS_COMMON_USB_OK)
            {
                hs_common_usb_xhci_hce_locked(xhci);
                return;
            }
            dq = local_dq;
            ccs = local_ccs;
            memset(&items[count], 0, sizeof(items[count]));
            items[count].trb = trb;
            items[count].addr = trb_addr;
            count++;
            (*trb_budget)--;
            if((trb.control & HS_COMMON_USB_XHCI_TRB_CH) == 0)
            {
                complete = true;
                break;
            }
        }
        if(ring_empty)
        {
            break;
        }
        if(!complete)
        {
            if(count >= max_td)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq,
                        ccs, HS_COMMON_USB_XHCI_CC_TRB_ERROR,
                        items[count - 1u].addr, false);
            }
            break;
        }
        bool control = (dci == 1u) || (ep->type == HS_COMMON_USB_XHCI_EP_TYPE_CONTROL);
        int result;
        if(control)
        {
            result = hs_common_usb_xhci_td_control_locked(xhci, slot, slot_id, dci,
                    items, count, dq, ccs);
        }
        else
        {
            result = hs_common_usb_xhci_td_normal_locked(xhci, slot, slot_id, dci,
                    items, count, dq, ccs);
        }
        if(result != HS_COMMON_USB_XHCI_TD_OK)
        {
            if(result == HS_COMMON_USB_XHCI_TD_NAK)
            {
                ep->flags.pending = 1;
            }
            break;
        }
        if(xhci->flags.guest_error)
        {
            break;
        }
    }
    if(ring_empty && ep->state == HS_COMMON_USB_XHCI_EP_STATE_RUNNING)
    {
        ep->flags.pending = 0;
        slot->pending_mask &= ~(1u << dci);
    }
}

void hs_common_usb_xhci_process_pending_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget)
{
    if(xhci == NULL || budget == 0)
    {
        return;
    }
    for(uint8_t s = 1; s <= HS_COMMON_USB_XHCI_MAX_SLOTS && budget > 0u; s++)
    {
        hs_common_usb_xhci_slot_t *slot = &xhci->slots[s];
        if(!slot->enabled)
        {
            continue;
        }
        for(uint8_t d = 1; d <= 31u && budget > 0u; d++)
        {
            if((slot->pending_mask & (1u << d)) == 0)
            {
                continue;
            }
            hs_common_usb_xhci_process_ep_locked(xhci, s, d, &budget);
            if(xhci->flags.guest_error)
            {
                return;
            }
        }
    }
}
