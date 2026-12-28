/***************************************************************
 * Name:      pci_config_api_dev3.c
 * Purpose:   实现EHCI/XHCI PCI配置访问器
 **************************************************************/
#include "devices/ehci/pci_ehci.h"
#include "devices/xhci/pci_xhci.h"
#include <string.h>

/* pci_ehci */
void hs_common_pci_ehci_config_init(hs_common_pci_ehci_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_ehci_config_mem_set(hs_common_pci_ehci_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_ehci_config_mem_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_ehci_config_lock_set(hs_common_pci_ehci_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_ehci_config_lock_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_ehci_config_usb_lock_set(hs_common_pci_ehci_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->usb_lock = *value;
}

void hs_common_pci_ehci_config_usb_lock_get(const hs_common_pci_ehci_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->usb_lock;
}

void hs_common_pci_ehci_config_msi_set(hs_common_pci_ehci_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_ehci_config_msi_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_ehci_config_intx_set(hs_common_pci_ehci_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_ehci_config_intx_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_ehci_config_ids_set(hs_common_pci_ehci_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_ehci_config_ids_get(const hs_common_pci_ehci_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_ehci_config_interrupt_set(hs_common_pci_ehci_config_t *cfg, uint8_t interrupt_pin)
{
    if(cfg == NULL) return;
    cfg->interrupt_pin = interrupt_pin;
}

uint8_t hs_common_pci_ehci_config_interrupt_get(const hs_common_pci_ehci_config_t *cfg)
{
    return cfg != NULL ? cfg->interrupt_pin : 0;
}

void hs_common_pci_ehci_config_loop_budget_set(hs_common_pci_ehci_config_t *cfg, uint32_t max_qh_per_loop, uint32_t max_qtd_per_qh, uint32_t uframes_per_loop)
{
    if(cfg == NULL) return;
    cfg->max_qh_per_loop = max_qh_per_loop;
    cfg->max_qtd_per_qh = max_qtd_per_qh;
    cfg->uframes_per_loop = uframes_per_loop;
}

void hs_common_pci_ehci_config_loop_budget_get(const hs_common_pci_ehci_config_t *cfg, uint32_t *max_qh_per_loop, uint32_t *max_qtd_per_qh, uint32_t *uframes_per_loop)
{
    if(cfg == NULL) return;
    if(max_qh_per_loop != NULL) *max_qh_per_loop = cfg->max_qh_per_loop;
    if(max_qtd_per_qh != NULL) *max_qtd_per_qh = cfg->max_qtd_per_qh;
    if(uframes_per_loop != NULL) *uframes_per_loop = cfg->uframes_per_loop;
}

void hs_common_pci_ehci_config_msi_enable_set(hs_common_pci_ehci_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_ehci_config_msi_enable_get(const hs_common_pci_ehci_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

/* pci_xhci */
void hs_common_pci_xhci_config_init(hs_common_pci_xhci_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_xhci_config_mem_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_xhci_config_mem_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_xhci_config_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_xhci_config_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_xhci_config_usb_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->usb_lock = *value;
}

void hs_common_pci_xhci_config_usb_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->usb_lock;
}

void hs_common_pci_xhci_config_msi_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_xhci_config_msi_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_xhci_config_intx_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_xhci_config_intx_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_xhci_config_ids_set(hs_common_pci_xhci_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_xhci_config_ids_get(const hs_common_pci_xhci_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_xhci_config_interrupt_set(hs_common_pci_xhci_config_t *cfg, uint8_t interrupt_pin)
{
    if(cfg == NULL) return;
    cfg->interrupt_pin = interrupt_pin;
}

uint8_t hs_common_pci_xhci_config_interrupt_get(const hs_common_pci_xhci_config_t *cfg)
{
    return cfg != NULL ? cfg->interrupt_pin : 0;
}

void hs_common_pci_xhci_config_loop_budget_set(hs_common_pci_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop)
{
    if(cfg == NULL) return;
    cfg->max_cmds_per_loop = max_cmds_per_loop;
    cfg->max_trbs_per_loop = max_trbs_per_loop;
    cfg->max_trbs_per_td = max_trbs_per_td;
    cfg->uframes_per_loop = uframes_per_loop;
}

void hs_common_pci_xhci_config_loop_budget_get(const hs_common_pci_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop)
{
    if(cfg == NULL) return;
    if(max_cmds_per_loop != NULL) *max_cmds_per_loop = cfg->max_cmds_per_loop;
    if(max_trbs_per_loop != NULL) *max_trbs_per_loop = cfg->max_trbs_per_loop;
    if(max_trbs_per_td != NULL) *max_trbs_per_td = cfg->max_trbs_per_td;
    if(uframes_per_loop != NULL) *uframes_per_loop = cfg->uframes_per_loop;
}

void hs_common_pci_xhci_config_msi_enable_set(hs_common_pci_xhci_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_xhci_config_msi_enable_get(const hs_common_pci_xhci_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

void hs_common_pci_xhci_config_msix_enable_set(hs_common_pci_xhci_config_t *cfg, bool msix_enable)
{
    if(cfg == NULL) return;
    cfg->msix_enable = msix_enable ? 1u : 0u;
}

bool hs_common_pci_xhci_config_msix_enable_get(const hs_common_pci_xhci_config_t *cfg)
{
    return cfg != NULL && cfg->msix_enable != 0;
}

