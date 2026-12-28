/***************************************************************
 * Name:      xhci_cmd_slot.c
 * Purpose:   实现XHCI Slot与设备级命令
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

uint8_t hs_common_usb_xhci_enable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t *event_slot)
{
    for(uint8_t i = 1; i <= HS_COMMON_USB_XHCI_MAX_SLOTS; i++)
    {
        if(!xhci->slots[i].enabled)
        {
            memset(&xhci->slots[i], 0, sizeof(xhci->slots[i]));
            xhci->slots[i].enabled = 1;
            xhci->slots[i].state = HS_COMMON_USB_XHCI_SLOT_STATE_DISABLED;
            *event_slot = i;
            return HS_COMMON_USB_XHCI_CC_SUCCESS;
        }
    }
    return HS_COMMON_USB_XHCI_CC_NO_SLOTS;
}

uint8_t hs_common_usb_xhci_disable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id)
{
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    memset(slot, 0, sizeof(*slot));
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

uint8_t hs_common_usb_xhci_address_device_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    uint8_t slot_id = (uint8_t)((trb->control >> 24) & 0xffu);
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    uint64_t input = trb->parameter & ~0xfull;
    if(input == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t icc[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input, icc))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if(icc[0] != 0 || (icc[1] & 0x3u) != 0x3u)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t in_slot[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input + 32u, in_slot))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t in_ep0[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input + 64u, in_ep0))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint8_t port = (uint8_t)((in_slot[1] >> 16) & 0xffu);
    if(port == 0 || port > HS_COMMON_USB_XHCI_PORTS ||
       !xhci->ports[port - 1u].flags.attached || xhci->ports[port - 1u].dev == NULL)
    {
        return HS_COMMON_USB_XHCI_CC_USB_TRANSACTION_ERROR;
    }
    for(uint8_t i = 1; i <= HS_COMMON_USB_XHCI_MAX_SLOTS; i++)
    {
        if(i != slot_id && xhci->slots[i].enabled &&
           xhci->slots[i].state != HS_COMMON_USB_XHCI_SLOT_STATE_DISABLED &&
           xhci->slots[i].port == port)
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
    }
    if(xhci->dcbaap == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint64_t out_ctx = 0;
    if(hs_common_usb_guest_mem_read_u64(&xhci->mem,
            xhci->dcbaap + (uint64_t)slot_id * 8u, &out_ctx) != HS_COMMON_USB_OK)
    {
        hs_common_usb_xhci_hce_locked(xhci);
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if(out_ctx == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    hs_common_usb_device_t *dev = xhci->ports[port - 1u].dev;
    (void)hs_common_usb_device_reset(dev);
    bool bsr = (trb->control & (1u << 9)) != 0;
    if(!bsr)
    {
        uint8_t setup8[8];
        memset(setup8, 0, sizeof(setup8));
        setup8[0] = 0x00;
        setup8[1] = HS_COMMON_USB_REQ_SET_ADDRESS;
        setup8[2] = slot_id;
        size_t actual = 0;
        if(hs_common_usb_device_control(dev, setup8, NULL, 0, &actual) !=
           HS_COMMON_USB_OK)
        {
            return HS_COMMON_USB_XHCI_CC_USB_TRANSACTION_ERROR;
        }
    }
    uint32_t max_packet = (in_ep0[1] >> 16) & 0xffffu;
    if(max_packet == 0)
    {
        max_packet = 64u;
    }
    uint64_t dequeue = ((uint64_t)in_ep0[3] << 32) |
                       (uint64_t)(in_ep0[2] & 0xfffffff0u);
    uint8_t dcs = (in_ep0[2] & 1u) ? 1u : 0u;
    slot->port = port;
    slot->out_ctx = out_ctx;
    uint32_t out_slot[8];
    memcpy(out_slot, in_slot, sizeof(out_slot));
    out_slot[0] &= ~(0xfu << 20);
    out_slot[0] |= ((uint32_t)HS_COMMON_USB_XHCI_SPEED_HIGH << 20);
    if(((out_slot[0] >> 27) & 0x1fu) == 0)
    {
        out_slot[0] |= (1u << 27);
    }
    slot->state = bsr ? HS_COMMON_USB_XHCI_SLOT_STATE_DEFAULT :
                        HS_COMMON_USB_XHCI_SLOT_STATE_ADDRESSED;
    out_slot[3] = (out_slot[3] & ~0xffu) | (bsr ? 0u : (uint32_t)slot_id);
    out_slot[3] = (out_slot[3] & ~(0x1fu << 27)) |
                  ((uint32_t)slot->state << 27);
    if(!hs_common_usb_xhci_ctx_write_locked(xhci, out_ctx, out_slot))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t out_ep0[8];
    memcpy(out_ep0, in_ep0, sizeof(out_ep0));
    out_ep0[0] = (out_ep0[0] & ~0x7u) | HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
    out_ep0[1] = (out_ep0[1] & ~(0x7u << 3)) |
                 ((uint32_t)HS_COMMON_USB_XHCI_EP_TYPE_CONTROL << 3);
    out_ep0[1] = (out_ep0[1] & ~0xffff0000u) | (max_packet << 16);
    out_ep0[2] = (uint32_t)(dequeue & 0xfffffff0u) | (dcs ? 1u : 0u);
    out_ep0[3] = (uint32_t)(dequeue >> 32);
    if(!hs_common_usb_xhci_ctx_write_locked(xhci, out_ctx + 32u, out_ep0))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    hs_common_usb_xhci_ep_t *ep = &slot->ep[1];
    memset(ep, 0, sizeof(*ep));
    ep->dci = 1;
    ep->type = HS_COMMON_USB_XHCI_EP_TYPE_CONTROL;
    ep->max_packet = (uint16_t)max_packet;
    ep->dequeue = dequeue;
    ep->dcs = dcs;
    ep->state = HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
    ep->flags.enabled = 1;
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

uint8_t hs_common_usb_xhci_configure_endpoint_locked(
        hs_common_usb_xhci_t *xhci, const hs_common_usb_xhci_trb_t *trb)
{
    uint8_t slot_id = (uint8_t)((trb->control >> 24) & 0xffu);
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    if(slot->state != HS_COMMON_USB_XHCI_SLOT_STATE_ADDRESSED &&
       slot->state != HS_COMMON_USB_XHCI_SLOT_STATE_CONFIGURED)
    {
        return HS_COMMON_USB_XHCI_CC_CONTEXT_STATE_ERROR;
    }
    uint64_t input = trb->parameter & ~0xfull;
    if(input == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t icc[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input, icc))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if((trb->control & (1u << 9)) != 0)
    {
        for(uint8_t d = 2; d <= 31u; d++)
        {
            hs_common_usb_xhci_ep_disable_locked(xhci, slot, d);
        }
        slot->state = HS_COMMON_USB_XHCI_SLOT_STATE_ADDRESSED;
        hs_common_usb_xhci_slot_ctx_update_locked(xhci, slot_id);
        return HS_COMMON_USB_XHCI_CC_SUCCESS;
    }
    for(uint8_t d = 2; d <= 31u; d++)
    {
        if((icc[0] & (1u << d)) != 0)
        {
            hs_common_usb_xhci_ep_disable_locked(xhci, slot, d);
        }
    }
    uint32_t in_slot[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input + 32u, in_slot))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    for(uint8_t d = 2; d <= 31u; d++)
    {
        if((icc[1] & (1u << d)) == 0)
        {
            continue;
        }
        uint32_t epctx[8];
        if(!hs_common_usb_xhci_ctx_read_locked(xhci,
                input + (uint64_t)(d + 1u) * 32u, epctx))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        uint8_t eptype = (uint8_t)((epctx[1] >> 3) & 0x7u);
        uint32_t maxp = (epctx[1] >> 16) & 0xffffu;
        if((eptype != HS_COMMON_USB_XHCI_EP_TYPE_BULK_OUT &&
            eptype != HS_COMMON_USB_XHCI_EP_TYPE_INT_OUT &&
            eptype != HS_COMMON_USB_XHCI_EP_TYPE_BULK_IN &&
            eptype != HS_COMMON_USB_XHCI_EP_TYPE_INT_IN) ||
           maxp == 0 || maxp > 1024u)
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        uint64_t dequeue = ((uint64_t)epctx[3] << 32) |
                           (uint64_t)(epctx[2] & 0xfffffff0u);
        uint8_t dcs = (epctx[2] & 1u) ? 1u : 0u;
        uint32_t out[8];
        memcpy(out, epctx, sizeof(out));
        out[0] = (out[0] & ~0x7u) | HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
        out[1] = (out[1] & ~(0x7u << 3)) | ((uint32_t)eptype << 3);
        out[1] = (out[1] & ~0xffff0000u) | (maxp << 16);
        out[2] = (uint32_t)(dequeue & 0xfffffff0u) | (dcs ? 1u : 0u);
        out[3] = (uint32_t)(dequeue >> 32);
        if(!hs_common_usb_xhci_ctx_write_locked(xhci,
                slot->out_ctx + (uint64_t)d * 32u, out))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        hs_common_usb_xhci_ep_t *ep = &slot->ep[d];
        memset(ep, 0, sizeof(*ep));
        ep->dci = d;
        ep->type = eptype;
        ep->max_packet = (uint16_t)maxp;
        ep->interval = (uint16_t)((epctx[0] >> 16) & 0xffu);
        ep->dequeue = dequeue;
        ep->dcs = dcs;
        ep->state = HS_COMMON_USB_XHCI_EP_STATE_RUNNING;
        ep->flags.enabled = 1;
    }
    if(slot->out_ctx != 0)
    {
        uint32_t out_slot[8];
        if(!hs_common_usb_xhci_ctx_read_locked(xhci, slot->out_ctx, out_slot))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        uint32_t entries = (in_slot[0] >> 27) & 0x1fu;
        if(entries != 0)
        {
            out_slot[0] = (out_slot[0] & ~(0x1fu << 27)) | (entries << 27);
        }
        slot->state = HS_COMMON_USB_XHCI_SLOT_STATE_CONFIGURED;
        out_slot[3] = (out_slot[3] & ~(0x1fu << 27)) |
                      ((uint32_t)slot->state << 27);
        if(!hs_common_usb_xhci_ctx_write_locked(xhci, slot->out_ctx, out_slot))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
    }
    slot->state = HS_COMMON_USB_XHCI_SLOT_STATE_CONFIGURED;
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

uint8_t hs_common_usb_xhci_evaluate_context_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    uint8_t slot_id = (uint8_t)((trb->control >> 24) & 0xffu);
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    uint64_t input = trb->parameter & ~0xfull;
    if(input == 0 || slot->out_ctx == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t icc[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, input, icc))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if(icc[0] != 0 || (icc[1] & ~0x3u) != 0 || icc[1] == 0)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    uint32_t out_slot[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, slot->out_ctx, out_slot))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if((icc[1] & 1u) != 0)
    {
        uint32_t in_slot[8];
        if(!hs_common_usb_xhci_ctx_read_locked(xhci, input + 32u, in_slot))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        out_slot[1] = (out_slot[1] & ~0xffffu) | (in_slot[1] & 0xffffu);
        out_slot[2] = (out_slot[2] & ~(0x3ffu << 22)) |
                      (in_slot[2] & (0x3ffu << 22));
    }
    if(!hs_common_usb_xhci_ctx_write_locked(xhci, slot->out_ctx, out_slot))
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    if((icc[1] & 2u) != 0)
    {
        uint32_t epctx[8];
        if(!hs_common_usb_xhci_ctx_read_locked(xhci, input + 64u, epctx))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        uint32_t maxp = (epctx[1] >> 16) & 0xffffu;
        if(maxp == 0)
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        uint32_t out_ep[8];
        if(!hs_common_usb_xhci_ctx_read_locked(xhci, slot->out_ctx + 32u, out_ep))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        out_ep[1] = (out_ep[1] & ~0xffff0000u) | (maxp << 16);
        if(!hs_common_usb_xhci_ctx_write_locked(xhci, slot->out_ctx + 32u, out_ep))
        {
            return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
        }
        slot->ep[1].max_packet = (uint16_t)maxp;
    }
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

