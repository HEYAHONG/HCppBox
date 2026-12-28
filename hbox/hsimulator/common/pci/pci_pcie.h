/***************************************************************
 * Name:      pci_pcie.h
 * Purpose:   声明PCIe Capability接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_PCIE_H__
#define __HS_COMMON_PCI_CORE_PCI_PCIE_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef enum
{
    HS_COMMON_PCI_PCIE_TYPE_ENDPOINT = 0,
    HS_COMMON_PCI_PCIE_TYPE_LEGACY_ENDPOINT = 1,
    HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT = 4,
    HS_COMMON_PCI_PCIE_TYPE_UPSTREAM_PORT = 5,
    HS_COMMON_PCI_PCIE_TYPE_DOWNSTREAM_PORT = 6,
    HS_COMMON_PCI_PCIE_TYPE_ROOT_COMPLEX_INTEGRATED = 9
} hs_common_pci_pcie_type_t;

typedef struct hs_common_pci_pcie_config
{
    uint8_t port_type;
    uint32_t slot_implemented : 1;
    uint32_t reserved : 31;
    uint32_t device_cap;
    uint16_t device_ctl;
    uint16_t device_ctl_wmask;
    uint32_t link_cap;
    uint16_t link_ctl;
    uint16_t link_ctl_wmask;
    uint16_t link_status;
    uint32_t slot_cap;
    uint16_t slot_ctl;
    uint16_t slot_ctl_wmask;
    uint16_t slot_status;
    uint16_t root_ctl;
    uint16_t root_ctl_wmask;
    uint16_t root_cap;
    uint32_t root_status;
    uint32_t device_cap2;
    uint16_t device_ctl2;
    uint16_t device_ctl2_wmask;
    uint16_t device_status2;
    uint32_t link_cap2;
    uint16_t link_ctl2;
    uint16_t link_ctl2_wmask;
    uint16_t link_status2;
} hs_common_pci_pcie_config_t;

hs_common_pci_error_t hs_common_pci_pcie_init(struct hs_common_pci_device *dev,
        const hs_common_pci_pcie_config_t *cfg, uint8_t *cap_offset);


/* Config setter/getter APIs */
void hs_common_pci_pcie_config_init(hs_common_pci_pcie_config_t *cfg);
void hs_common_pci_pcie_config_type_set(hs_common_pci_pcie_config_t *cfg, uint8_t port_type);
uint8_t hs_common_pci_pcie_config_type_get(const hs_common_pci_pcie_config_t *cfg);
void hs_common_pci_pcie_config_slot_implemented_set(hs_common_pci_pcie_config_t *cfg, bool slot_implemented);
bool hs_common_pci_pcie_config_slot_implemented_get(const hs_common_pci_pcie_config_t *cfg);
void hs_common_pci_pcie_config_device_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap, uint16_t device_ctl, uint16_t device_ctl_wmask);
void hs_common_pci_pcie_config_device_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap, uint16_t *device_ctl, uint16_t *device_ctl_wmask);
void hs_common_pci_pcie_config_device2_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap2, uint16_t device_ctl2, uint16_t device_ctl2_wmask, uint16_t device_status2);
void hs_common_pci_pcie_config_device2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap2, uint16_t *device_ctl2, uint16_t *device_ctl2_wmask, uint16_t *device_status2);
void hs_common_pci_pcie_config_link_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap, uint16_t link_ctl, uint16_t link_ctl_wmask, uint16_t link_status);
void hs_common_pci_pcie_config_link_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap, uint16_t *link_ctl, uint16_t *link_ctl_wmask, uint16_t *link_status);
void hs_common_pci_pcie_config_link2_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap2, uint16_t link_ctl2, uint16_t link_ctl2_wmask, uint16_t link_status2);
void hs_common_pci_pcie_config_link2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap2, uint16_t *link_ctl2, uint16_t *link_ctl2_wmask, uint16_t *link_status2);
void hs_common_pci_pcie_config_slot_set(hs_common_pci_pcie_config_t *cfg, uint32_t slot_cap, uint16_t slot_ctl, uint16_t slot_ctl_wmask, uint16_t slot_status);
void hs_common_pci_pcie_config_slot_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *slot_cap, uint16_t *slot_ctl, uint16_t *slot_ctl_wmask, uint16_t *slot_status);
void hs_common_pci_pcie_config_root_set(hs_common_pci_pcie_config_t *cfg, uint16_t root_ctl, uint16_t root_ctl_wmask, uint16_t root_cap, uint32_t root_status);
void hs_common_pci_pcie_config_root_get(const hs_common_pci_pcie_config_t *cfg, uint16_t *root_ctl, uint16_t *root_ctl_wmask, uint16_t *root_cap, uint32_t *root_status);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_PCIE_H__
