/***************************************************************
 * Name:      ehci.h
 * Purpose:   声明EHCI MMIO控制器接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_EHCI_H__
#define __HS_COMMON_USB_EHCI_H__
#include "../usb_port.h"
#include "../usb_guest_mem.h"
#include "ehci_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_ehci hs_common_usb_ehci_t;

typedef struct hs_common_usb_ehci_config
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t max_qh_per_loop;
    uint32_t max_qtd_per_qh;
    uint32_t uframes_per_loop;
    uint32_t reserved;
} hs_common_usb_ehci_config_t;

struct hs_common_usb_ehci
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t usbcmd;
    uint32_t usbsts;
    uint32_t usbintr;
    uint32_t frindex;
    uint32_t ctrldssegment;
    uint32_t periodiclistbase;
    uint32_t asynclistaddr;
    uint32_t configflag;
    uint32_t portsc[HS_COMMON_USB_EHCI_PORTS];
    hs_common_usb_port_t ports[HS_COMMON_USB_EHCI_PORTS];
    uint32_t max_qh_per_loop;
    uint32_t max_qtd_per_qh;
    uint32_t uframes_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t irq_level : 1;
        uint32_t iaad_pending : 1;
        uint32_t guest_error : 1;
        uint32_t reserved : 28;
    } flags;
    uint8_t io_buf[4096];
};

size_t hs_common_usb_ehci_get_size(void);
hs_common_usb_error_t hs_common_usb_ehci_init(hs_common_usb_ehci_t *ehci,
        const hs_common_usb_ehci_config_t *cfg);
void hs_common_usb_ehci_deinit(hs_common_usb_ehci_t *ehci);
hs_common_usb_error_t hs_common_usb_ehci_reset(hs_common_usb_ehci_t *ehci);
hs_common_usb_error_t hs_common_usb_ehci_loop(hs_common_usb_ehci_t *ehci);
hs_common_usb_error_t hs_common_usb_ehci_usb_attach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, hs_common_usb_device_t *dev);
hs_common_usb_error_t hs_common_usb_ehci_usb_detach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index);
hs_common_usb_device_t *hs_common_usb_ehci_port_device_get(hs_common_usb_ehci_t *ehci,
        uint8_t port_index);
uint64_t hs_common_usb_ehci_mmio_read(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width);
void hs_common_usb_ehci_mmio_write(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width, uint64_t data);


/* Config setter/getter APIs */
void hs_common_usb_ehci_config_init(hs_common_usb_ehci_config_t *cfg);
void hs_common_usb_ehci_config_mem_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_guest_mem_t *value);
void hs_common_usb_ehci_config_mem_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_guest_mem_t *value);
void hs_common_usb_ehci_config_lock_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_lock_t *value);
void hs_common_usb_ehci_config_lock_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_lock_t *value);
void hs_common_usb_ehci_config_irq_set(hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr);
void hs_common_usb_ehci_config_irq_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr);
void hs_common_usb_ehci_config_loop_budget_set(hs_common_usb_ehci_config_t *cfg, uint32_t max_qh_per_loop, uint32_t max_qtd_per_qh, uint32_t uframes_per_loop);
void hs_common_usb_ehci_config_loop_budget_get(const hs_common_usb_ehci_config_t *cfg, uint32_t *max_qh_per_loop, uint32_t *max_qtd_per_qh, uint32_t *uframes_per_loop);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_EHCI_H__
