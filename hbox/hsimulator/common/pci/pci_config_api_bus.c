/***************************************************************
 * Name:      pci_config_api_bus.c
 * Purpose:   实现PCI桥/主机桥配置访问器
 **************************************************************/
#include "pci_bridge.h"
#include "pci_host.h"
#include <string.h>

/* pci_host_mmio_window */
void hs_common_pci_host_mmio_window_init(hs_common_pci_host_mmio_window_t *window)
{
    if(window == NULL) return;
    memset(window, 0, sizeof(*window));
}

void hs_common_pci_host_mmio_window_set(hs_common_pci_host_mmio_window_t *window,
        uint64_t base, uint64_t size)
{
    if(window == NULL) return;
    window->base = base;
    window->size = size;
}

void hs_common_pci_host_mmio_window_get(const hs_common_pci_host_mmio_window_t *window,
        uint64_t *base, uint64_t *size)
{
    if(window == NULL) return;
    if(base != NULL) *base = window->base;
    if(size != NULL) *size = window->size;
}

/* pci_bridge */
void hs_common_pci_bridge_config_init(hs_common_pci_bridge_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_bridge_config_mem_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_bridge_config_mem_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_bridge_config_lock_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_bridge_config_lock_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_bridge_config_msi_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_bridge_config_msi_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_bridge_config_intx_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_bridge_config_intx_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_bridge_config_ids_set(hs_common_pci_bridge_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_bridge_config_ids_get(const hs_common_pci_bridge_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_bridge_config_bus_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t type, uint8_t secondary_bus, uint8_t subordinate_bus)
{
    if(cfg == NULL) return;
    cfg->type = type;
    cfg->secondary_bus = secondary_bus;
    cfg->subordinate_bus = subordinate_bus;
}

void hs_common_pci_bridge_config_bus_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t *type, uint8_t *secondary_bus, uint8_t *subordinate_bus)
{
    if(cfg == NULL) return;
    if(type != NULL) *type = cfg->type;
    if(secondary_bus != NULL) *secondary_bus = cfg->secondary_bus;
    if(subordinate_bus != NULL) *subordinate_bus = cfg->subordinate_bus;
}

void hs_common_pci_bridge_config_config_size_set(hs_common_pci_bridge_config_t *cfg, uint32_t config_size)
{
    if(cfg == NULL) return;
    cfg->config_size = config_size;
}

uint32_t hs_common_pci_bridge_config_config_size_get(const hs_common_pci_bridge_config_t *cfg)
{
    return cfg != NULL ? cfg->config_size : 0;
}

void hs_common_pci_bridge_config_pcie_cfg_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_pcie_config_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->pcie_cfg = *value;
}

void hs_common_pci_bridge_config_pcie_cfg_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_pcie_config_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->pcie_cfg;
}

/* pci_host */
void hs_common_pci_host_config_init(hs_common_pci_host_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->cfg_addr_port = HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT;
    cfg->cfg_data_port = HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT;
}

void hs_common_pci_host_config_lock_set(hs_common_pci_host_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_host_config_lock_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_host_config_root_bus_set(hs_common_pci_host_config_t *cfg, uint8_t root_bus_num)
{
    if(cfg == NULL) return;
    cfg->root_bus_num = root_bus_num;
}

uint8_t hs_common_pci_host_config_root_bus_get(const hs_common_pci_host_config_t *cfg)
{
    return cfg != NULL ? cfg->root_bus_num : 0;
}

void hs_common_pci_host_config_ecam_set(hs_common_pci_host_config_t *cfg, bool enable, uint64_t base, uint64_t size, uint8_t start_bus, uint16_t bus_count)
{
    if(cfg == NULL) return;
    cfg->flags.ecam = enable ? 1u : 0u;
    cfg->ecam_base = base;
    cfg->ecam_size = size;
    cfg->ecam_start_bus = start_bus;
    cfg->ecam_bus_count = bus_count;
}

void hs_common_pci_host_config_ecam_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint64_t *base, uint64_t *size, uint8_t *start_bus, uint16_t *bus_count)
{
    if(cfg == NULL) return;
    if(enable != NULL) *enable = cfg->flags.ecam != 0;
    if(base != NULL) *base = cfg->ecam_base;
    if(size != NULL) *size = cfg->ecam_size;
    if(start_bus != NULL) *start_bus = cfg->ecam_start_bus;
    if(bus_count != NULL) *bus_count = cfg->ecam_bus_count;
}

void hs_common_pci_host_config_legacy_set(hs_common_pci_host_config_t *cfg, bool enable, uint16_t addr_port, uint16_t data_port)
{
    if(cfg == NULL) return;
    cfg->flags.legacy_cf8 = enable ? 1u : 0u;
    cfg->cfg_addr_port = addr_port;
    cfg->cfg_data_port = data_port;
}

void hs_common_pci_host_config_legacy_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint16_t *addr_port, uint16_t *data_port)
{
    if(cfg == NULL) return;
    if(enable != NULL) *enable = cfg->flags.legacy_cf8 != 0;
    if(addr_port != NULL) *addr_port = cfg->cfg_addr_port;
    if(data_port != NULL) *data_port = cfg->cfg_data_port;
}

bool hs_common_pci_host_config_window_set(hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t base, uint64_t size)
{
    if(cfg == NULL || index >= HS_COMMON_PCI_HOST_WINDOWS_MAX) return false;
    cfg->windows[index].base = base;
    cfg->windows[index].size = size;
    return true;
}

bool hs_common_pci_host_config_window_get(const hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t *base, uint64_t *size)
{
    if(cfg == NULL || index >= HS_COMMON_PCI_HOST_WINDOWS_MAX) return false;
    if(base != NULL) *base = cfg->windows[index].base;
    if(size != NULL) *size = cfg->windows[index].size;
    return true;
}

void hs_common_pci_host_config_irq_set(hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t irq, hs_common_pci_host_irq_map_callback_t irq_map, void *usr)
{
    if(cfg == NULL) return;
    cfg->irq = irq;
    cfg->irq_map = irq_map;
    cfg->irq_usr = usr;
}

void hs_common_pci_host_config_irq_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t *irq, hs_common_pci_host_irq_map_callback_t *irq_map, void **usr)
{
    if(cfg == NULL) return;
    if(irq != NULL) *irq = cfg->irq;
    if(irq_map != NULL) *irq_map = cfg->irq_map;
    if(usr != NULL) *usr = cfg->irq_usr;
}

