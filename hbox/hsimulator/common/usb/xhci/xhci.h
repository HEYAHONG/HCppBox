/***************************************************************
 * Name:      xhci.h
 * Purpose:   声明XHCI MMIO控制器接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_XHCI_H__
#define __HS_COMMON_USB_XHCI_H__
#include "../usb_port.h"
#include "../usb_guest_mem.h"
#include "xhci_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_xhci hs_common_usb_xhci_t;

typedef struct hs_common_usb_xhci_ep
{
    uint64_t dequeue;
    uint16_t max_packet;
    uint16_t interval;
    uint8_t dci;
    uint8_t type;
    uint8_t state;
    uint8_t dcs;
    struct
    {
        uint32_t enabled : 1;
        uint32_t pending : 1;
        uint32_t reserved : 30;
    } flags;
} hs_common_usb_xhci_ep_t;

typedef struct hs_common_usb_xhci_slot
{
    uint64_t out_ctx;
    uint32_t pending_mask;
    uint8_t enabled;
    uint8_t state;
    uint8_t port;
    uint8_t reserved;
    hs_common_usb_xhci_ep_t ep[32];
} hs_common_usb_xhci_slot_t;

typedef struct hs_common_usb_xhci_config
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    uint32_t reserved;
} hs_common_usb_xhci_config_t;

struct hs_common_usb_xhci
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t usbcmd;
    uint32_t usbsts;
    uint32_t pagesize;
    uint32_t dnctrl;
    uint32_t crcr_lo;
    uint32_t crcr_hi;
    uint64_t cmd_dequeue;
    uint8_t cmd_ccs;
    uint64_t dcbaap;
    uint32_t config;
    uint32_t mfindex;
    uint32_t iman;
    uint32_t imod;
    uint32_t erstsz;
    uint64_t erstba;
    uint64_t erdp;
    uint64_t er_base;
    uint32_t er_size;
    uint32_t er_enq_idx;
    uint32_t er_deq_idx;
    uint8_t er_cycle;
    uint32_t portsc[HS_COMMON_USB_XHCI_PORTS];
    hs_common_usb_port_t ports[HS_COMMON_USB_XHCI_PORTS];
    hs_common_usb_xhci_slot_t slots[HS_COMMON_USB_XHCI_MAX_SLOTS + 1u];
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t irq_level : 1;
        uint32_t cmd_pending : 1;
        uint32_t guest_error : 1;
        uint32_t er_full : 1;
        uint32_t erstba_error : 1;
        uint32_t erstba_hce_owned : 1;
        uint32_t reserved : 25;
    } flags;
    uint8_t io_buf[4096];
};

size_t hs_common_usb_xhci_get_size(void);
hs_common_usb_error_t hs_common_usb_xhci_init(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_config_t *cfg);
void hs_common_usb_xhci_deinit(hs_common_usb_xhci_t *xhci);
hs_common_usb_error_t hs_common_usb_xhci_reset(hs_common_usb_xhci_t *xhci);
hs_common_usb_error_t hs_common_usb_xhci_loop(hs_common_usb_xhci_t *xhci);
hs_common_usb_error_t hs_common_usb_xhci_usb_attach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, hs_common_usb_device_t *dev);
hs_common_usb_error_t hs_common_usb_xhci_usb_detach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index);
hs_common_usb_device_t *hs_common_usb_xhci_port_device_get(hs_common_usb_xhci_t *xhci,
        uint8_t port_index);
uint64_t hs_common_usb_xhci_mmio_read(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width);
void hs_common_usb_xhci_mmio_write(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width, uint64_t data);


/* Config setter/getter APIs */
void hs_common_usb_xhci_config_init(hs_common_usb_xhci_config_t *cfg);
void hs_common_usb_xhci_config_mem_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_guest_mem_t *value);
void hs_common_usb_xhci_config_mem_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_guest_mem_t *value);
void hs_common_usb_xhci_config_lock_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_lock_t *value);
void hs_common_usb_xhci_config_lock_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_lock_t *value);
void hs_common_usb_xhci_config_irq_set(hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr);
void hs_common_usb_xhci_config_irq_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr);
void hs_common_usb_xhci_config_loop_budget_set(hs_common_usb_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop);
void hs_common_usb_xhci_config_loop_budget_get(const hs_common_usb_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_XHCI_H__
