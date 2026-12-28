/***************************************************************
 * Name:      pci_bochs_internal.h
 * Purpose:   声明Bochs Display内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
#include "pci_bochs_display.h"

void hs_common_pci_bochs_defaults_locked(hs_common_pci_bochs_display_t *dev);
void hs_common_pci_bochs_mode_update_locked(hs_common_pci_bochs_display_t *dev);
uint16_t hs_common_pci_bochs_vbe_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset);
void hs_common_pci_bochs_vbe_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint16_t value);
uint32_t hs_common_pci_bochs_qext_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset);
void hs_common_pci_bochs_qext_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint32_t value);

#endif // __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
