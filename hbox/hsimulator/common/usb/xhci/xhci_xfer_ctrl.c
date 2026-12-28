/***************************************************************
 * Name:      xhci_xfer_ctrl.c
 * Purpose:   实现XHCI控制传输与TD辅助
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

uint32_t hs_common_usb_xhci_td_type(const hs_common_usb_xhci_trb_t *trb)
{
    return (trb->control & HS_COMMON_USB_XHCI_TRB_TYPE_MASK) >>
           HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT;
}

uint32_t hs_common_usb_xhci_td_len(const hs_common_usb_xhci_trb_t *trb)
{
    return trb->status & HS_COMMON_USB_XHCI_TRB_LEN_MASK;
}

hs_common_usb_device_t *hs_common_usb_xhci_td_device_locked(
        hs_common_usb_xhci_t *xhci, hs_common_usb_xhci_slot_t *slot)
{
    if(slot->port >= 1u && slot->port <= HS_COMMON_USB_XHCI_PORTS &&
       xhci->ports[slot->port - 1u].flags.attached &&
       xhci->ports[slot->port - 1u].dev != NULL)
    {
        return xhci->ports[slot->port - 1u].dev;
    }
    return NULL;
}

void hs_common_usb_xhci_td_post_event(hs_common_usb_xhci_t *xhci,
        uint64_t trb_addr, uint8_t cc, uint32_t length, uint8_t slot_id, uint8_t dci)
{
    (void)hs_common_usb_xhci_event_post_locked(xhci, trb_addr,
            ((uint32_t)cc << 24) | (length & 0x1ffffu),
            HS_COMMON_USB_XHCI_TRB_TRANSFER_EVENT, slot_id, dci, 0);
}

void hs_common_usb_xhci_td_halt_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        uint64_t dq, uint8_t ccs, uint8_t cc, uint64_t param, bool hce)
{
    hs_common_usb_xhci_ep_t *ep = &slot->ep[dci];
    ep->dequeue = dq;
    ep->dcs = ccs;
    ep->state = HS_COMMON_USB_XHCI_EP_STATE_HALTED;
    ep->flags.pending = 0;
    slot->pending_mask &= ~(1u << dci);
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_HALTED);
    if(hce)
    {
        hs_common_usb_xhci_hce_locked(xhci);
    }
    hs_common_usb_xhci_td_post_event(xhci, param, cc, 0, slot_id, dci);
}

bool hs_common_usb_xhci_td_event_needed(const hs_common_usb_xhci_td_item_t *items,
        uint32_t count, bool short_packet, uint32_t *chosen, bool *has_ioc)
{
    *chosen = count;
    *has_ioc = false;
    for(uint32_t i = 0; i < count; i++)
    {
        if((items[i].trb.control & HS_COMMON_USB_XHCI_TRB_IOC) != 0)
        {
            *chosen = i;
            *has_ioc = true;
        }
    }
    if(*has_ioc)
    {
        return true;
    }
    if(short_packet)
    {
        for(uint32_t i = 0; i < count; i++)
        {
            if((items[i].trb.control & HS_COMMON_USB_XHCI_TRB_ISP) != 0)
            {
                *chosen = i;
                return true;
            }
        }
    }
    return false;
}

int hs_common_usb_xhci_td_control_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        hs_common_usb_xhci_td_item_t *items, uint32_t count,
        uint64_t dq, uint8_t ccs)
{
    if(count < 2u ||
       hs_common_usb_xhci_td_type(&items[0].trb) != HS_COMMON_USB_XHCI_TRB_SETUP ||
       hs_common_usb_xhci_td_type(&items[count - 1u].trb) != HS_COMMON_USB_XHCI_TRB_STATUS)
    {
        hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[0].addr, false);
        return HS_COMMON_USB_XHCI_TD_STOP;
    }
    if((items[0].trb.control & HS_COMMON_USB_XHCI_TRB_IDT) == 0 ||
       hs_common_usb_xhci_td_len(&items[0].trb) != 8u)
    {
        hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[0].addr, false);
        return HS_COMMON_USB_XHCI_TD_STOP;
    }
    uint8_t setup8[8];
    hs_common_usb_store_le64(setup8, items[0].trb.parameter);
    hs_common_usb_setup_t setup;
    hs_common_usb_setup_parse(setup8, &setup);
    bool dir_in = (setup8[0] & HS_COMMON_USB_REQ_TYPE_DIR_IN) != 0;
    if(setup.length > 4096u)
    {
        hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[0].addr, false);
        return HS_COMMON_USB_XHCI_TD_STOP;
    }
    uint32_t total = 0;
    for(uint32_t i = 1; i + 1u < count; i++)
    {
        uint32_t type = hs_common_usb_xhci_td_type(&items[i].trb);
        if(type != HS_COMMON_USB_XHCI_TRB_DATA)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
        bool dir_bit = (items[i].trb.control & HS_COMMON_USB_XHCI_TRB_DIR) != 0;
        if(dir_bit != dir_in)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        bool idt = (items[i].trb.control & HS_COMMON_USB_XHCI_TRB_IDT) != 0;
        if(idt && dir_in)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        if(total + len > 4096u)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[i].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        total += len;
    }
    if(!dir_in)
    {
        if(total < setup.length)
        {
            hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                    HS_COMMON_USB_XHCI_CC_TRB_ERROR, items[0].addr, false);
            return HS_COMMON_USB_XHCI_TD_STOP;
        }
        uint32_t pos = 0;
        for(uint32_t i = 1; i + 1u < count; i++)
        {
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            bool idt = (items[i].trb.control & HS_COMMON_USB_XHCI_TRB_IDT) != 0;
            if(idt && len <= 8u)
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
    hs_common_usb_device_t *dev = hs_common_usb_xhci_td_device_locked(xhci, slot);
    if(dev == NULL)
    {
        hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci, dq, ccs,
                HS_COMMON_USB_XHCI_CC_USB_TRANSACTION_ERROR, items[0].addr, false);
        return HS_COMMON_USB_XHCI_TD_STOP;
    }
    size_t actual = 0;
    hs_common_usb_error_t err = hs_common_usb_device_control(dev, setup8,
            xhci->io_buf, total, &actual);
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
    if(actual > total)
    {
        actual = total;
    }
    if(dir_in)
    {
        uint32_t left = (uint32_t)actual;
        for(uint32_t i = 1; i + 1u < count && left != 0; i++)
        {
            uint32_t len = hs_common_usb_xhci_td_len(&items[i].trb);
            uint32_t n = left < len ? left : len;
            if(n != 0 && hs_common_usb_guest_mem_write(&xhci->mem,
                    items[i].trb.parameter, xhci->io_buf + (actual - left), n) !=
               HS_COMMON_USB_OK)
            {
                hs_common_usb_xhci_td_halt_locked(xhci, slot, slot_id, dci,
                        dq, ccs, HS_COMMON_USB_XHCI_CC_DATA_BUFFER_ERROR,
                        items[i].addr, true);
                return HS_COMMON_USB_XHCI_TD_STOP;
            }
            left -= n;
        }
    }
    uint32_t transferred = dir_in ? (uint32_t)actual : setup.length;
    uint32_t residual = setup.length > transferred ? setup.length - transferred : 0u;
    bool short_packet = dir_in && transferred < setup.length;
    uint32_t chosen = 0;
    bool has_ioc = false;
    if(hs_common_usb_xhci_td_event_needed(items, count, short_packet, &chosen, &has_ioc))
    {
        uint8_t cc = short_packet ? HS_COMMON_USB_XHCI_CC_SHORT_PACKET :
                                    HS_COMMON_USB_XHCI_CC_SUCCESS;
        hs_common_usb_xhci_td_post_event(xhci, items[chosen].addr, cc, residual,
                slot_id, dci);
    }
    slot->ep[dci].dequeue = dq;
    slot->ep[dci].dcs = ccs;
    slot->ep[dci].state = HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_RUNNING);
    return HS_COMMON_USB_XHCI_TD_OK;
}

