/***************************************************************
 * Name:      pci_bridge.h
 * Purpose:   声明PCI桥/PCIe端口接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
#define __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
#include "pci_endpoint.h"
#include "pci_bus.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HS_COMMON_PCI_BRIDGE_TYPE_PCI = 0,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT = 1,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM = 2,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_DOWNSTREAM = 3
} hs_common_pci_bridge_type_t;

typedef struct hs_common_pci_bridge_config
{
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    hs_common_pci_bridge_type_t type;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t secondary_bus;
    uint8_t subordinate_bus;
    uint32_t config_size;
    hs_common_pci_pcie_config_t pcie_cfg;
} hs_common_pci_bridge_config_t;

typedef struct hs_common_pci_bridge
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_bus_t child_bus;
    hs_common_pci_bus_t *parent_bus;
    uint8_t devfn;
    hs_common_pci_bridge_type_t type;
    uint64_t mem_base;
    uint64_t mem_limit;
    uint64_t pref_base;
    uint64_t pref_limit;
    uint16_t io_base;
    uint16_t io_limit;
    struct
    {
        uint32_t initialized : 1;
        uint32_t child_linked : 1;
        uint32_t attached : 1;
        uint32_t secondary_reset_active : 1;
        uint32_t secondary_reset_pending : 1;
        uint32_t pcie : 1;
        uint32_t reserved : 26;
    } flags;
} hs_common_pci_bridge_t;

size_t hs_common_pci_bridge_get_size(void);
hs_common_pci_error_t hs_common_pci_bridge_init(hs_common_pci_bridge_t *bridge,
        const hs_common_pci_bridge_config_t *cfg);
void hs_common_pci_bridge_deinit(hs_common_pci_bridge_t *bridge);
hs_common_pci_error_t hs_common_pci_bridge_loop(hs_common_pci_bridge_t *bridge);
hs_common_pci_error_t hs_common_pci_bridge_attach(hs_common_pci_bridge_t *bridge,
        hs_common_pci_bus_t *parent_bus, uint8_t devfn);
hs_common_pci_error_t hs_common_pci_bridge_detach(hs_common_pci_bridge_t *bridge);
hs_common_pci_bus_t *hs_common_pci_bridge_child_bus_get(hs_common_pci_bridge_t *bridge);


/* Config setter/getter APIs */
void hs_common_pci_bridge_config_init(hs_common_pci_bridge_config_t *cfg);
void hs_common_pci_bridge_config_mem_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_bridge_config_mem_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_bridge_config_lock_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_bridge_config_lock_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_bridge_config_msi_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_bridge_config_msi_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_bridge_config_intx_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_bridge_config_intx_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_bridge_config_ids_set(hs_common_pci_bridge_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_bridge_config_ids_get(const hs_common_pci_bridge_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_bridge_config_bus_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t type, uint8_t secondary_bus, uint8_t subordinate_bus);
void hs_common_pci_bridge_config_bus_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t *type, uint8_t *secondary_bus, uint8_t *subordinate_bus);
void hs_common_pci_bridge_config_config_size_set(hs_common_pci_bridge_config_t *cfg, uint32_t config_size);
uint32_t hs_common_pci_bridge_config_config_size_get(const hs_common_pci_bridge_config_t *cfg);
void hs_common_pci_bridge_config_pcie_cfg_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_pcie_config_t *value);
void hs_common_pci_bridge_config_pcie_cfg_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_pcie_config_t *value);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
