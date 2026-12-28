/***************************************************************
 * Name:      xhci_internal.h
 * Purpose:   声明XHCI内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_XHCI_INTERNAL_H__
#define __HS_COMMON_USB_XHCI_INTERNAL_H__
#include "xhci.h"

typedef struct hs_common_usb_xhci_trb
{
    uint64_t parameter;
    uint32_t status;
    uint32_t control;
} hs_common_usb_xhci_trb_t;

void hs_common_usb_xhci_update_irq_locked(hs_common_usb_xhci_t *xhci);
void hs_common_usb_xhci_reset_locked(hs_common_usb_xhci_t *xhci);
void hs_common_usb_xhci_hce_locked(hs_common_usb_xhci_t *xhci);
bool hs_common_usb_xhci_lock_same(const hs_common_usb_lock_t *a,
        const hs_common_usb_lock_t *b);
void hs_common_usb_xhci_port_write_locked(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, uint32_t data);
void hs_common_usb_xhci_port_event_locked(hs_common_usb_xhci_t *xhci, uint8_t port_id);

hs_common_usb_error_t hs_common_usb_xhci_trb_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, hs_common_usb_xhci_trb_t *trb);
hs_common_usb_error_t hs_common_usb_xhci_trb_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const hs_common_usb_xhci_trb_t *trb);
hs_common_usb_error_t hs_common_usb_xhci_ring_next_locked(hs_common_usb_xhci_t *xhci,
        uint64_t *dequeue, uint8_t *ccs, uint64_t *trb_addr,
        hs_common_usb_xhci_trb_t *trb);

bool hs_common_usb_xhci_event_post_locked(hs_common_usb_xhci_t *xhci,
        uint64_t parameter, uint32_t status, uint8_t type, uint8_t slot_id,
        uint8_t ep_id, uint32_t flags);
void hs_common_usb_xhci_event_configure_locked(hs_common_usb_xhci_t *xhci);

void hs_common_usb_xhci_process_commands_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget);
void hs_common_usb_xhci_process_ep_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, uint8_t dci, uint32_t *trb_budget);
void hs_common_usb_xhci_process_pending_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget);
void hs_common_usb_xhci_ep_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci, uint8_t state);
typedef struct hs_common_usb_xhci_td_item
{
    hs_common_usb_xhci_trb_t trb;
    uint64_t addr;
} hs_common_usb_xhci_td_item_t;

#define HS_COMMON_USB_XHCI_TD_OK 1
#define HS_COMMON_USB_XHCI_TD_NAK 0
#define HS_COMMON_USB_XHCI_TD_STOP -1


uint32_t hs_common_usb_xhci_td_type(const hs_common_usb_xhci_trb_t *trb);
uint32_t hs_common_usb_xhci_td_len(const hs_common_usb_xhci_trb_t *trb);
hs_common_usb_device_t *hs_common_usb_xhci_td_device_locked(
        hs_common_usb_xhci_t *xhci, hs_common_usb_xhci_slot_t *slot);
void hs_common_usb_xhci_td_post_event(hs_common_usb_xhci_t *xhci,
        uint64_t trb_addr, uint8_t cc, uint32_t length, uint8_t slot_id, uint8_t dci);
void hs_common_usb_xhci_td_halt_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        uint64_t dq, uint8_t ccs, uint8_t cc, uint64_t param, bool hce);
bool hs_common_usb_xhci_td_event_needed(const hs_common_usb_xhci_td_item_t *items,
        uint32_t count, bool short_packet, uint32_t *chosen, bool *has_ioc);
int hs_common_usb_xhci_td_control_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        hs_common_usb_xhci_td_item_t *items, uint32_t count,
        uint64_t dq, uint8_t ccs);

bool hs_common_usb_xhci_ctx_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, uint32_t dw[8]);
bool hs_common_usb_xhci_ctx_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const uint32_t dw[8]);
void hs_common_usb_xhci_slot_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id);
uint8_t hs_common_usb_xhci_slot_check_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, hs_common_usb_xhci_slot_t **slot_out);
void hs_common_usb_xhci_ep_disable_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci);
uint8_t hs_common_usb_xhci_enable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t *event_slot);
uint8_t hs_common_usb_xhci_disable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id);
uint8_t hs_common_usb_xhci_address_device_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
uint8_t hs_common_usb_xhci_configure_endpoint_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
uint8_t hs_common_usb_xhci_evaluate_context_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
void hs_common_usb_xhci_cap_fill(uint8_t cap[0x30]);

#endif // __HS_COMMON_USB_XHCI_INTERNAL_H__
