/***************************************************************
 * Name:      pci_msix.h
 * Purpose:   声明PCI MSI-X接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_MSIX_H__
#define __HS_COMMON_PCI_CORE_PCI_MSIX_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_msix_config
{
    uint8_t entries;
    uint8_t table_bar;
    uint32_t table_offset;
    uint8_t pba_bar;
    uint32_t pba_offset;
} hs_common_pci_msix_config_t;

hs_common_pci_error_t hs_common_pci_msix_init(struct hs_common_pci_device *dev,
        const hs_common_pci_msix_config_t *cfg);
bool hs_common_pci_msix_enabled(const struct hs_common_pci_device *dev);
uint8_t hs_common_pci_msix_entries_get(const struct hs_common_pci_device *dev);


/* Config setter/getter APIs */
void hs_common_pci_msix_config_init(hs_common_pci_msix_config_t *cfg);
void hs_common_pci_msix_config_table_set(hs_common_pci_msix_config_t *cfg, uint8_t entries, uint8_t table_bar, uint32_t table_offset);
void hs_common_pci_msix_config_table_get(const hs_common_pci_msix_config_t *cfg, uint8_t *entries, uint8_t *table_bar, uint32_t *table_offset);
void hs_common_pci_msix_config_pba_set(hs_common_pci_msix_config_t *cfg, uint8_t pba_bar, uint32_t pba_offset);
void hs_common_pci_msix_config_pba_get(const hs_common_pci_msix_config_t *cfg, uint8_t *pba_bar, uint32_t *pba_offset);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_MSIX_H__
