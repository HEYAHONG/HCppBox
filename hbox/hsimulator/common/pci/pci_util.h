/***************************************************************
 * Name:      pci_util.h
 * Purpose:   声明PCI/PCIe工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_UTIL_H__
#define __HS_COMMON_PCI_CORE_PCI_UTIL_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

uint16_t hs_common_pci_load_le16(const uint8_t *p);
uint32_t hs_common_pci_load_le32(const uint8_t *p);
uint64_t hs_common_pci_load_le64(const uint8_t *p);
void hs_common_pci_store_le16(uint8_t *p, uint16_t v);
void hs_common_pci_store_le32(uint8_t *p, uint32_t v);
void hs_common_pci_store_le64(uint8_t *p, uint64_t v);

bool hs_common_pci_range_valid(uint64_t addr, uint64_t len);
bool hs_common_pci_width_valid(uint8_t width);
bool hs_common_pci_mmio_width_valid(uint8_t width);
bool hs_common_pci_access_aligned(uint64_t offset, uint8_t width);
bool hs_common_pci_power_of_two(uint64_t v);
uint64_t hs_common_pci_align_down(uint64_t v, uint64_t align);
uint64_t hs_common_pci_align_up(uint64_t v, uint64_t align);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_UTIL_H__
