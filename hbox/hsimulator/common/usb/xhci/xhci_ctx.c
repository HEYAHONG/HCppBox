/***************************************************************
 * Name:      xhci_ctx.c
 * Purpose:   实现XHCI上下文读写辅助
 **************************************************************/
#include "xhci_internal.h"

bool hs_common_usb_xhci_ctx_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, uint32_t dw[8])
{
    uint8_t raw[32];
    if(hs_common_usb_guest_mem_read(&xhci->mem, addr, raw, sizeof(raw)) !=
       HS_COMMON_USB_OK)
    {
        hs_common_usb_xhci_hce_locked(xhci);
        return false;
    }
    for(uint32_t i = 0; i < 8u; i++)
    {
        dw[i] = hs_common_usb_load_le32(raw + i * 4u);
    }
    return true;
}

bool hs_common_usb_xhci_ctx_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const uint32_t dw[8])
{
    uint8_t raw[32];
    for(uint32_t i = 0; i < 8u; i++)
    {
        hs_common_usb_store_le32(raw + i * 4u, dw[i]);
    }
    if(hs_common_usb_guest_mem_write(&xhci->mem, addr, raw, sizeof(raw)) !=
       HS_COMMON_USB_OK)
    {
        hs_common_usb_xhci_hce_locked(xhci);
        return false;
    }
    return true;
}

void hs_common_usb_xhci_ep_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci, uint8_t state)
{
    if(xhci == NULL || slot == NULL || dci == 0 || dci > 31u || slot->out_ctx == 0)
    {
        return;
    }
    uint64_t addr = slot->out_ctx + (uint64_t)dci * 32u;
    uint32_t dw[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, addr, dw))
    {
        return;
    }
    dw[0] = (dw[0] & ~0x7u) | (state & 0x7u);
    dw[2] = ((uint32_t)(slot->ep[dci].dequeue & 0xfffffff0u)) |
            (slot->ep[dci].dcs ? 1u : 0u);
    dw[3] = (uint32_t)(slot->ep[dci].dequeue >> 32);
    (void)hs_common_usb_xhci_ctx_write_locked(xhci, addr, dw);
}

void hs_common_usb_xhci_slot_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id)
{
    if(xhci == NULL || slot_id == 0 || slot_id > HS_COMMON_USB_XHCI_MAX_SLOTS)
    {
        return;
    }
    hs_common_usb_xhci_slot_t *slot = &xhci->slots[slot_id];
    if(slot->out_ctx == 0)
    {
        return;
    }
    uint32_t dw[8];
    if(!hs_common_usb_xhci_ctx_read_locked(xhci, slot->out_ctx, dw))
    {
        return;
    }
    dw[3] = (dw[3] & ~(0x1fu << 27)) | ((uint32_t)(slot->state & 0x1fu) << 27);
    (void)hs_common_usb_xhci_ctx_write_locked(xhci, slot->out_ctx, dw);
}

uint8_t hs_common_usb_xhci_slot_check_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, hs_common_usb_xhci_slot_t **slot_out)
{
    if(slot_out != NULL)
    {
        *slot_out = NULL;
    }
    if(slot_id == 0 || slot_id > HS_COMMON_USB_XHCI_MAX_SLOTS)
    {
        return HS_COMMON_USB_XHCI_CC_TRB_ERROR;
    }
    hs_common_usb_xhci_slot_t *slot = &xhci->slots[slot_id];
    if(!slot->enabled)
    {
        return HS_COMMON_USB_XHCI_CC_SLOT_NOT_ENABLED;
    }
    if(slot_out != NULL)
    {
        *slot_out = slot;
    }
    return HS_COMMON_USB_XHCI_CC_SUCCESS;
}

void hs_common_usb_xhci_ep_disable_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci)
{
    if(dci == 0 || dci > 31u)
    {
        return;
    }
    memset(&slot->ep[dci], 0, sizeof(slot->ep[dci]));
    slot->ep[dci].dci = dci;
    slot->pending_mask &= ~(1u << dci);
    if(slot->out_ctx != 0)
    {
        uint32_t dw[8];
        memset(dw, 0, sizeof(dw));
        (void)hs_common_usb_xhci_ctx_write_locked(xhci,
                slot->out_ctx + (uint64_t)dci * 32u, dw);
    }
}

