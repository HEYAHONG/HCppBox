/***************************************************************
 * Name:      xhci_cmd.c
 * Purpose:   实现XHCI命令环与设备/端点上下文管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "xhci_internal.h"
#include <string.h>

static uint8_t hs_common_usb_xhci_ep_cmd_check_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb, hs_common_usb_xhci_slot_t **slot_out,
        uint8_t *dci_out)
{
    uint8_t slot_id = (uint8_t)((trb->control >> 24) & 0xffu);
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    uint8_t dci = (uint8_t)((trb->control >> 16) & 0x1fu);
    if(dci == 0 || dci > 31u || !slot->ep[dci].flags.enabled)
    {
        return HS_COMMON_USB_XHCI_CC_ENDPOINT_NOT_ENABLED;
    }
    *slot_out = slot;
    *dci_out = dci;
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

static uint8_t hs_common_usb_xhci_reset_endpoint_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t dci = 0;
    uint8_t cc = hs_common_usb_xhci_ep_cmd_check_locked(xhci, trb, &slot, &dci);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    if(slot->ep[dci].state != HS_COMMON_USB_XHCI_EP_STATE_HALTED)
    {
        return HS_COMMON_USB_XHCI_CC_CONTEXT_STATE_ERROR;
    }
    slot->ep[dci].state = HS_COMMON_USB_XHCI_EP_STATE_STOPPED;
    slot->ep[dci].flags.pending = 0;
    slot->pending_mask &= ~(1u << dci);
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_STOPPED);
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

static uint8_t hs_common_usb_xhci_stop_endpoint_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t dci = 0;
    uint8_t cc = hs_common_usb_xhci_ep_cmd_check_locked(xhci, trb, &slot, &dci);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    slot->ep[dci].state = HS_COMMON_USB_XHCI_EP_STATE_STOPPED;
    slot->ep[dci].flags.pending = 0;
    slot->pending_mask &= ~(1u << dci);
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_STOPPED);
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

static uint8_t hs_common_usb_xhci_set_dequeue_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t dci = 0;
    uint8_t cc = hs_common_usb_xhci_ep_cmd_check_locked(xhci, trb, &slot, &dci);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    if(slot->ep[dci].state != HS_COMMON_USB_XHCI_EP_STATE_STOPPED)
    {
        return HS_COMMON_USB_XHCI_CC_CONTEXT_STATE_ERROR;
    }
    slot->ep[dci].dequeue = trb->parameter & ~0xfull;
    slot->ep[dci].dcs = (trb->parameter & 1u) ? 1u : 0u;
    slot->ep[dci].state = HS_COMMON_USB_XHCI_EP_STATE_STOPPED;
    slot->ep[dci].flags.pending = 0;
    slot->pending_mask &= ~(1u << dci);
    hs_common_usb_xhci_ep_ctx_update_locked(xhci, slot, dci,
            HS_COMMON_USB_XHCI_EP_STATE_STOPPED);
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

static uint8_t hs_common_usb_xhci_reset_device_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb)
{
    uint8_t slot_id = (uint8_t)((trb->control >> 24) & 0xffu);
    hs_common_usb_xhci_slot_t *slot = NULL;
    uint8_t cc = hs_common_usb_xhci_slot_check_locked(xhci, slot_id, &slot);
    if(cc != HS_COMMON_USB_XHCI_CC_SUCCESS)
    {
        return cc;
    }
    if(slot->port >= 1u && slot->port <= HS_COMMON_USB_XHCI_PORTS &&
       xhci->ports[slot->port - 1u].flags.attached &&
       xhci->ports[slot->port - 1u].dev != NULL)
    {
        (void)hs_common_usb_device_reset(xhci->ports[slot->port - 1u].dev);
    }
    for(uint8_t d = 2; d <= 31u; d++)
    {
        hs_common_usb_xhci_ep_disable_locked(xhci, slot, d);
    }
    slot->state = HS_COMMON_USB_XHCI_SLOT_STATE_DEFAULT;
    hs_common_usb_xhci_slot_ctx_update_locked(xhci, slot_id);
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

static uint8_t hs_common_usb_xhci_cmd_dispatch_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb, uint8_t *event_slot)
{
    uint32_t type = (trb->control & HS_COMMON_USB_XHCI_TRB_TYPE_MASK) >>
                    HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT;
    uint8_t req_slot = (uint8_t)((trb->control >> 24) & 0xffu);
    *event_slot = 0;
    switch(type)
    {
    case HS_COMMON_USB_XHCI_TRB_ENABLE_SLOT:
        return hs_common_usb_xhci_enable_slot_locked(xhci, event_slot);
    case HS_COMMON_USB_XHCI_TRB_DISABLE_SLOT:
        *event_slot = req_slot;
        return hs_common_usb_xhci_disable_slot_locked(xhci, req_slot);
    case HS_COMMON_USB_XHCI_TRB_ADDRESS_DEVICE:
        *event_slot = req_slot;
        return hs_common_usb_xhci_address_device_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_CONFIGURE_ENDPOINT:
        *event_slot = req_slot;
        return hs_common_usb_xhci_configure_endpoint_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_EVALUATE_CONTEXT:
        *event_slot = req_slot;
        return hs_common_usb_xhci_evaluate_context_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_RESET_ENDPOINT:
        *event_slot = req_slot;
        return hs_common_usb_xhci_reset_endpoint_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_STOP_ENDPOINT:
        *event_slot = req_slot;
        return hs_common_usb_xhci_stop_endpoint_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_SET_TR_DEQUEUE:
        *event_slot = req_slot;
        return hs_common_usb_xhci_set_dequeue_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_RESET_DEVICE:
        *event_slot = req_slot;
        return hs_common_usb_xhci_reset_device_locked(xhci, trb);
    case HS_COMMON_USB_XHCI_TRB_CMD_NOOP:
        return HS_COMMON_USB_XHCI_CC_SUCCESS;
    default:
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
}

void hs_common_usb_xhci_process_commands_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget)
{
    if(xhci == NULL || budget == 0 || xhci->flags.guest_error)
    {
        return;
    }
    xhci->crcr_lo |= HS_COMMON_USB_XHCI_CRCR_CRR;
    uint32_t processed = 0;
    for(uint32_t i = 0; i < budget && !xhci->flags.guest_error; i++)
    {
        uint64_t dq = xhci->cmd_dequeue;
        uint8_t ccs = xhci->cmd_ccs;
        uint64_t trb_addr = 0;
        hs_common_usb_xhci_trb_t trb;
        hs_common_usb_error_t err = hs_common_usb_xhci_ring_next_locked(xhci,
                &dq, &ccs, &trb_addr, &trb);
        if(err == HS_COMMON_USB_ERR_NOT_FOUND)
        {
            xhci->flags.cmd_pending = 0;
            break;
        }
        if(err != HS_COMMON_USB_OK)
        {
            hs_common_usb_xhci_hce_locked(xhci);
            break;
        }
        xhci->cmd_dequeue = dq;
        xhci->cmd_ccs = ccs;
        uint8_t event_slot = 0;
        uint8_t cc = hs_common_usb_xhci_cmd_dispatch_locked(xhci, &trb, &event_slot);
        (void)hs_common_usb_xhci_event_post_locked(xhci, trb_addr,
                ((uint32_t)cc << 24), HS_COMMON_USB_XHCI_TRB_COMMAND_COMPLETION,
                event_slot, 0, 0);
        processed++;
    }
    if(processed >= budget)
    {
        xhci->flags.cmd_pending = 1;
    }
    else if(!xhci->flags.guest_error)
    {
        xhci->flags.cmd_pending = 0;
    }
}
