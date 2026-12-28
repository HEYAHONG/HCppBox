/***************************************************************
 * Name:      pci_config_api_dev.c
 * Purpose:   实现PCI设备/端点配置访问器
 **************************************************************/
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_endpoint.h"
#include <string.h>

/* pci_device */
void hs_common_pci_device_config_init(hs_common_pci_device_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    cfg->interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
}

void hs_common_pci_device_config_ops_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_device_ops_t *ops, void *usr)
{
    if(cfg == NULL) return;
    cfg->ops = ops;
    cfg->usr = usr;
}

void hs_common_pci_device_config_ops_get(const hs_common_pci_device_config_t *cfg, const hs_common_pci_device_ops_t **ops, void **usr)
{
    if(cfg == NULL) return;
    if(ops != NULL) *ops = cfg->ops;
    if(usr != NULL) *usr = cfg->usr;
}

void hs_common_pci_device_config_mem_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_device_config_mem_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_device_config_lock_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_device_config_lock_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_device_config_msi_set(hs_common_pci_device_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_device_config_msi_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_device_config_intx_set(hs_common_pci_device_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_device_config_intx_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_device_config_ids_set(hs_common_pci_device_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_device_config_ids_get(const hs_common_pci_device_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_device_config_class_set(hs_common_pci_device_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if)
{
    if(cfg == NULL) return;
    cfg->class_code = class_code;
    cfg->subclass = subclass;
    cfg->prog_if = prog_if;
}

void hs_common_pci_device_config_class_get(const hs_common_pci_device_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if)
{
    if(cfg == NULL) return;
    if(class_code != NULL) *class_code = cfg->class_code;
    if(subclass != NULL) *subclass = cfg->subclass;
    if(prog_if != NULL) *prog_if = cfg->prog_if;
}

void hs_common_pci_device_config_header_set(hs_common_pci_device_config_t *cfg, uint8_t header_type, uint8_t interrupt_pin)
{
    if(cfg == NULL) return;
    cfg->header_type = header_type;
    cfg->interrupt_pin = interrupt_pin;
}

void hs_common_pci_device_config_header_get(const hs_common_pci_device_config_t *cfg, uint8_t *header_type, uint8_t *interrupt_pin)
{
    if(cfg == NULL) return;
    if(header_type != NULL) *header_type = cfg->header_type;
    if(interrupt_pin != NULL) *interrupt_pin = cfg->interrupt_pin;
}

void hs_common_pci_device_config_multifunction_set(hs_common_pci_device_config_t *cfg, bool multifunction)
{
    if(cfg == NULL) return;
    cfg->multifunction = multifunction ? 1u : 0u;
}

bool hs_common_pci_device_config_multifunction_get(const hs_common_pci_device_config_t *cfg)
{
    return cfg != NULL && cfg->multifunction != 0;
}

void hs_common_pci_device_config_config_size_set(hs_common_pci_device_config_t *cfg, uint32_t config_size)
{
    if(cfg == NULL) return;
    cfg->config_size = config_size;
}

uint32_t hs_common_pci_device_config_config_size_get(const hs_common_pci_device_config_t *cfg)
{
    return cfg != NULL ? cfg->config_size : 0;
}

/* pci_endpoint */
void hs_common_pci_endpoint_config_init(hs_common_pci_endpoint_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    cfg->interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
}

void hs_common_pci_endpoint_config_ops_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t *ops, void *usr)
{
    if(cfg == NULL) return;
    cfg->ops = ops;
    cfg->usr = usr;
}

void hs_common_pci_endpoint_config_ops_get(const hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t **ops, void **usr)
{
    if(cfg == NULL) return;
    if(ops != NULL) *ops = cfg->ops;
    if(usr != NULL) *usr = cfg->usr;
}

void hs_common_pci_endpoint_config_mem_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_endpoint_config_mem_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_endpoint_config_lock_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_endpoint_config_lock_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_endpoint_config_msi_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_endpoint_config_msi_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_endpoint_config_intx_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_endpoint_config_intx_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_endpoint_config_ids_set(hs_common_pci_endpoint_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_endpoint_config_ids_get(const hs_common_pci_endpoint_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_endpoint_config_class_set(hs_common_pci_endpoint_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if)
{
    if(cfg == NULL) return;
    cfg->class_code = class_code;
    cfg->subclass = subclass;
    cfg->prog_if = prog_if;
}

void hs_common_pci_endpoint_config_class_get(const hs_common_pci_endpoint_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if)
{
    if(cfg == NULL) return;
    if(class_code != NULL) *class_code = cfg->class_code;
    if(subclass != NULL) *subclass = cfg->subclass;
    if(prog_if != NULL) *prog_if = cfg->prog_if;
}

void hs_common_pci_endpoint_config_interrupt_set(hs_common_pci_endpoint_config_t *cfg, uint8_t interrupt_pin)
{
    if(cfg == NULL) return;
    cfg->interrupt_pin = interrupt_pin;
}

uint8_t hs_common_pci_endpoint_config_interrupt_get(const hs_common_pci_endpoint_config_t *cfg)
{
    return cfg != NULL ? cfg->interrupt_pin : 0;
}

void hs_common_pci_endpoint_config_config_size_set(hs_common_pci_endpoint_config_t *cfg, uint32_t config_size)
{
    if(cfg == NULL) return;
    cfg->config_size = config_size;
}

uint32_t hs_common_pci_endpoint_config_config_size_get(const hs_common_pci_endpoint_config_t *cfg)
{
    return cfg != NULL ? cfg->config_size : 0;
}

void hs_common_pci_endpoint_config_pcie_set(hs_common_pci_endpoint_config_t *cfg, bool pcie, const hs_common_pci_pcie_config_t *pcie_cfg)
{
    if(cfg == NULL) return;
    cfg->pcie = pcie ? 1u : 0u;
    cfg->pcie_cfg = pcie_cfg;
}

void hs_common_pci_endpoint_config_pcie_get(const hs_common_pci_endpoint_config_t *cfg, bool *pcie, const hs_common_pci_pcie_config_t **pcie_cfg)
{
    if(cfg == NULL) return;
    if(pcie != NULL) *pcie = cfg->pcie != 0;
    if(pcie_cfg != NULL) *pcie_cfg = cfg->pcie_cfg;
}

