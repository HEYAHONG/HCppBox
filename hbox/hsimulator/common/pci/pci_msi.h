/***************************************************************
 * Name:      pci_msi.h
 * Purpose:   声明PCI MSI接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_MSI_H__
#define __HS_COMMON_PCI_CORE_PCI_MSI_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_msi_config
{
    uint8_t vector_count;
    uint32_t maskable : 1;
    uint32_t reserved : 31;
} hs_common_pci_msi_config_t;

hs_common_pci_error_t hs_common_pci_msi_init(struct hs_common_pci_device *dev,
        const hs_common_pci_msi_config_t *cfg, uint8_t *cap_offset);
bool hs_common_pci_msi_enabled(const struct hs_common_pci_device *dev);


/* Config setter/getter APIs */
void hs_common_pci_msi_config_init(hs_common_pci_msi_config_t *cfg);
void hs_common_pci_msi_config_params_set(hs_common_pci_msi_config_t *cfg, uint8_t vector_count, bool maskable);
void hs_common_pci_msi_config_params_get(const hs_common_pci_msi_config_t *cfg, uint8_t *vector_count, bool *maskable);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_MSI_H__
