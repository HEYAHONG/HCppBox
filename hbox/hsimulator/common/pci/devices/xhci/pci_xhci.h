/***************************************************************
 * Name:      pci_xhci.h
 * Purpose:   声明XHCI PCI封装设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_XHCI_H__
#define __HS_COMMON_PCI_DEVICE_XHCI_H__
#include "../../pci_endpoint.h"
#include "../../../usb/xhci/xhci.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_xhci hs_common_pci_xhci_t;

typedef struct hs_common_pci_xhci_config
{
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_usb_lock_t usb_lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t interrupt_pin;
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    uint32_t msi_enable : 1;
    uint32_t msix_enable : 1;
    uint32_t reserved : 30;
} hs_common_pci_xhci_config_t;

struct hs_common_pci_xhci
{
    hs_common_pci_endpoint_t ep;
    hs_common_usb_xhci_t xhci;
    hs_common_pci_guest_mem_t pci_mem;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t msix_enable : 1;
        uint32_t usb_irq_pending : 1;
        uint32_t usb_irq_level : 1;
        uint32_t reserved : 27;
    } flags;
};

size_t hs_common_pci_xhci_get_size(void);
hs_common_pci_error_t hs_common_pci_xhci_init(hs_common_pci_xhci_t *dev,
        const hs_common_pci_xhci_config_t *cfg);
void hs_common_pci_xhci_deinit(hs_common_pci_xhci_t *dev);
hs_common_pci_error_t hs_common_pci_xhci_loop(hs_common_pci_xhci_t *dev);
hs_common_pci_device_t *hs_common_pci_xhci_device_get(hs_common_pci_xhci_t *dev);
hs_common_usb_xhci_t *hs_common_pci_xhci_controller_get(hs_common_pci_xhci_t *dev);
hs_common_usb_error_t hs_common_pci_xhci_usb_attach(hs_common_pci_xhci_t *dev,
        uint8_t port_index, hs_common_usb_device_t *usbdev);
hs_common_usb_error_t hs_common_pci_xhci_usb_detach(hs_common_pci_xhci_t *dev,
        uint8_t port_index);


/* Config setter/getter APIs */
void hs_common_pci_xhci_config_init(hs_common_pci_xhci_config_t *cfg);
void hs_common_pci_xhci_config_mem_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_xhci_config_mem_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_xhci_config_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_xhci_config_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_xhci_config_usb_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_usb_lock_t *value);
void hs_common_pci_xhci_config_usb_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_usb_lock_t *value);
void hs_common_pci_xhci_config_msi_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_xhci_config_msi_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_xhci_config_intx_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_xhci_config_intx_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_xhci_config_ids_set(hs_common_pci_xhci_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_xhci_config_ids_get(const hs_common_pci_xhci_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_xhci_config_interrupt_set(hs_common_pci_xhci_config_t *cfg, uint8_t interrupt_pin);
uint8_t hs_common_pci_xhci_config_interrupt_get(const hs_common_pci_xhci_config_t *cfg);
void hs_common_pci_xhci_config_loop_budget_set(hs_common_pci_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop);
void hs_common_pci_xhci_config_loop_budget_get(const hs_common_pci_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop);
void hs_common_pci_xhci_config_msi_enable_set(hs_common_pci_xhci_config_t *cfg, bool msi_enable);
bool hs_common_pci_xhci_config_msi_enable_get(const hs_common_pci_xhci_config_t *cfg);
void hs_common_pci_xhci_config_msix_enable_set(hs_common_pci_xhci_config_t *cfg, bool msix_enable);
bool hs_common_pci_xhci_config_msix_enable_get(const hs_common_pci_xhci_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_XHCI_H__
