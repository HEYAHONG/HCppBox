/***************************************************************
 * Name:      pci_config_api_cap.c
 * Purpose:   实现PCI能力/串口配置访问器
 **************************************************************/
#include "pci_msi.h"
#include "pci_msix.h"
#include "pci_pcie.h"
#include "pci_serial.h"
#include <string.h>

/* pci_msi */
void hs_common_pci_msi_config_init(hs_common_pci_msi_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_msi_config_params_set(hs_common_pci_msi_config_t *cfg, uint8_t vector_count, bool maskable)
{
    if(cfg == NULL) return;
    cfg->vector_count = vector_count;
    cfg->maskable = maskable ? 1u : 0u;
}

void hs_common_pci_msi_config_params_get(const hs_common_pci_msi_config_t *cfg, uint8_t *vector_count, bool *maskable)
{
    if(cfg == NULL) return;
    if(vector_count != NULL) *vector_count = cfg->vector_count;
    if(maskable != NULL) *maskable = cfg->maskable != 0;
}

/* pci_msix */
void hs_common_pci_msix_config_init(hs_common_pci_msix_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_msix_config_table_set(hs_common_pci_msix_config_t *cfg, uint8_t entries, uint8_t table_bar, uint32_t table_offset)
{
    if(cfg == NULL) return;
    cfg->entries = entries;
    cfg->table_bar = table_bar;
    cfg->table_offset = table_offset;
}

void hs_common_pci_msix_config_table_get(const hs_common_pci_msix_config_t *cfg, uint8_t *entries, uint8_t *table_bar, uint32_t *table_offset)
{
    if(cfg == NULL) return;
    if(entries != NULL) *entries = cfg->entries;
    if(table_bar != NULL) *table_bar = cfg->table_bar;
    if(table_offset != NULL) *table_offset = cfg->table_offset;
}

void hs_common_pci_msix_config_pba_set(hs_common_pci_msix_config_t *cfg, uint8_t pba_bar, uint32_t pba_offset)
{
    if(cfg == NULL) return;
    cfg->pba_bar = pba_bar;
    cfg->pba_offset = pba_offset;
}

void hs_common_pci_msix_config_pba_get(const hs_common_pci_msix_config_t *cfg, uint8_t *pba_bar, uint32_t *pba_offset)
{
    if(cfg == NULL) return;
    if(pba_bar != NULL) *pba_bar = cfg->pba_bar;
    if(pba_offset != NULL) *pba_offset = cfg->pba_offset;
}

/* pci_pcie */
void hs_common_pci_pcie_config_init(hs_common_pci_pcie_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_pcie_config_type_set(hs_common_pci_pcie_config_t *cfg, uint8_t port_type)
{
    if(cfg == NULL) return;
    cfg->port_type = port_type;
}

uint8_t hs_common_pci_pcie_config_type_get(const hs_common_pci_pcie_config_t *cfg)
{
    return cfg != NULL ? cfg->port_type : 0;
}

void hs_common_pci_pcie_config_slot_implemented_set(hs_common_pci_pcie_config_t *cfg, bool slot_implemented)
{
    if(cfg == NULL) return;
    cfg->slot_implemented = slot_implemented ? 1u : 0u;
}

bool hs_common_pci_pcie_config_slot_implemented_get(const hs_common_pci_pcie_config_t *cfg)
{
    return cfg != NULL && cfg->slot_implemented != 0;
}

void hs_common_pci_pcie_config_device_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap, uint16_t device_ctl, uint16_t device_ctl_wmask)
{
    if(cfg == NULL) return;
    cfg->device_cap = device_cap;
    cfg->device_ctl = device_ctl;
    cfg->device_ctl_wmask = device_ctl_wmask;
}

void hs_common_pci_pcie_config_device_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap, uint16_t *device_ctl, uint16_t *device_ctl_wmask)
{
    if(cfg == NULL) return;
    if(device_cap != NULL) *device_cap = cfg->device_cap;
    if(device_ctl != NULL) *device_ctl = cfg->device_ctl;
    if(device_ctl_wmask != NULL) *device_ctl_wmask = cfg->device_ctl_wmask;
}

void hs_common_pci_pcie_config_device2_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap2, uint16_t device_ctl2, uint16_t device_ctl2_wmask, uint16_t device_status2)
{
    if(cfg == NULL) return;
    cfg->device_cap2 = device_cap2;
    cfg->device_ctl2 = device_ctl2;
    cfg->device_ctl2_wmask = device_ctl2_wmask;
    cfg->device_status2 = device_status2;
}

void hs_common_pci_pcie_config_device2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap2, uint16_t *device_ctl2, uint16_t *device_ctl2_wmask, uint16_t *device_status2)
{
    if(cfg == NULL) return;
    if(device_cap2 != NULL) *device_cap2 = cfg->device_cap2;
    if(device_ctl2 != NULL) *device_ctl2 = cfg->device_ctl2;
    if(device_ctl2_wmask != NULL) *device_ctl2_wmask = cfg->device_ctl2_wmask;
    if(device_status2 != NULL) *device_status2 = cfg->device_status2;
}

void hs_common_pci_pcie_config_link_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap, uint16_t link_ctl, uint16_t link_ctl_wmask, uint16_t link_status)
{
    if(cfg == NULL) return;
    cfg->link_cap = link_cap;
    cfg->link_ctl = link_ctl;
    cfg->link_ctl_wmask = link_ctl_wmask;
    cfg->link_status = link_status;
}

void hs_common_pci_pcie_config_link_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap, uint16_t *link_ctl, uint16_t *link_ctl_wmask, uint16_t *link_status)
{
    if(cfg == NULL) return;
    if(link_cap != NULL) *link_cap = cfg->link_cap;
    if(link_ctl != NULL) *link_ctl = cfg->link_ctl;
    if(link_ctl_wmask != NULL) *link_ctl_wmask = cfg->link_ctl_wmask;
    if(link_status != NULL) *link_status = cfg->link_status;
}

void hs_common_pci_pcie_config_link2_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap2, uint16_t link_ctl2, uint16_t link_ctl2_wmask, uint16_t link_status2)
{
    if(cfg == NULL) return;
    cfg->link_cap2 = link_cap2;
    cfg->link_ctl2 = link_ctl2;
    cfg->link_ctl2_wmask = link_ctl2_wmask;
    cfg->link_status2 = link_status2;
}

void hs_common_pci_pcie_config_link2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap2, uint16_t *link_ctl2, uint16_t *link_ctl2_wmask, uint16_t *link_status2)
{
    if(cfg == NULL) return;
    if(link_cap2 != NULL) *link_cap2 = cfg->link_cap2;
    if(link_ctl2 != NULL) *link_ctl2 = cfg->link_ctl2;
    if(link_ctl2_wmask != NULL) *link_ctl2_wmask = cfg->link_ctl2_wmask;
    if(link_status2 != NULL) *link_status2 = cfg->link_status2;
}

void hs_common_pci_pcie_config_slot_set(hs_common_pci_pcie_config_t *cfg, uint32_t slot_cap, uint16_t slot_ctl, uint16_t slot_ctl_wmask, uint16_t slot_status)
{
    if(cfg == NULL) return;
    cfg->slot_cap = slot_cap;
    cfg->slot_ctl = slot_ctl;
    cfg->slot_ctl_wmask = slot_ctl_wmask;
    cfg->slot_status = slot_status;
}

void hs_common_pci_pcie_config_slot_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *slot_cap, uint16_t *slot_ctl, uint16_t *slot_ctl_wmask, uint16_t *slot_status)
{
    if(cfg == NULL) return;
    if(slot_cap != NULL) *slot_cap = cfg->slot_cap;
    if(slot_ctl != NULL) *slot_ctl = cfg->slot_ctl;
    if(slot_ctl_wmask != NULL) *slot_ctl_wmask = cfg->slot_ctl_wmask;
    if(slot_status != NULL) *slot_status = cfg->slot_status;
}

void hs_common_pci_pcie_config_root_set(hs_common_pci_pcie_config_t *cfg, uint16_t root_ctl, uint16_t root_ctl_wmask, uint16_t root_cap, uint32_t root_status)
{
    if(cfg == NULL) return;
    cfg->root_ctl = root_ctl;
    cfg->root_ctl_wmask = root_ctl_wmask;
    cfg->root_cap = root_cap;
    cfg->root_status = root_status;
}

void hs_common_pci_pcie_config_root_get(const hs_common_pci_pcie_config_t *cfg, uint16_t *root_ctl, uint16_t *root_ctl_wmask, uint16_t *root_cap, uint32_t *root_status)
{
    if(cfg == NULL) return;
    if(root_ctl != NULL) *root_ctl = cfg->root_ctl;
    if(root_ctl_wmask != NULL) *root_ctl_wmask = cfg->root_ctl_wmask;
    if(root_cap != NULL) *root_cap = cfg->root_cap;
    if(root_status != NULL) *root_status = cfg->root_status;
}

/* pci_serial */
void hs_common_pci_serial_config_init(hs_common_pci_serial_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_serial_config_mem_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_serial_config_mem_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_serial_config_lock_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_serial_config_lock_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_serial_config_msi_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_serial_config_msi_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_serial_config_intx_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_serial_config_intx_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_serial_config_ids_set(hs_common_pci_serial_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_serial_config_ids_get(const hs_common_pci_serial_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_serial_config_io_set(hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->io = callback;
    cfg->io_usr = usr;
}

void hs_common_pci_serial_config_io_get(const hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->io;
    if(usr != NULL) *usr = cfg->io_usr;
}

void hs_common_pci_serial_config_clk_freq_set(hs_common_pci_serial_config_t *cfg, size_t clk_freq)
{
    if(cfg == NULL) return;
    cfg->clk_freq = clk_freq;
}

size_t hs_common_pci_serial_config_clk_freq_get(const hs_common_pci_serial_config_t *cfg)
{
    return cfg != NULL ? cfg->clk_freq : 0;
}

void hs_common_pci_serial_config_msi_enable_set(hs_common_pci_serial_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_serial_config_msi_enable_get(const hs_common_pci_serial_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

