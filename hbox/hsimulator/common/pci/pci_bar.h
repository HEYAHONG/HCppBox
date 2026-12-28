/***************************************************************
 * Name:      pci_bar.h
 * Purpose:   声明PCI BAR接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BAR_H__
#define __HS_COMMON_PCI_CORE_PCI_BAR_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_bar
{
    uint64_t size;
    uint64_t addr;
    struct
    {
        uint32_t present : 1;
        uint32_t is_io : 1;
        uint32_t is_64 : 1;
        uint32_t prefetch : 1;
        uint32_t upper : 1;
        uint32_t probe : 1;
        uint32_t reserved : 26;
    } flags;
} hs_common_pci_bar_t;

hs_common_pci_error_t hs_common_pci_bar_add(struct hs_common_pci_device *dev,
        uint8_t index, uint64_t size, uint32_t flags);
hs_common_pci_error_t hs_common_pci_bar_remove(struct hs_common_pci_device *dev,
        uint8_t index);
hs_common_pci_error_t hs_common_pci_bar_rom_add(struct hs_common_pci_device *dev,
        uint64_t size, uint32_t flags);
hs_common_pci_error_t hs_common_pci_bar_rom_remove(struct hs_common_pci_device *dev);
uint64_t hs_common_pci_bar_addr_get(struct hs_common_pci_device *dev, uint8_t index);
uint64_t hs_common_pci_bar_size_get(struct hs_common_pci_device *dev, uint8_t index);
bool hs_common_pci_bar_present(struct hs_common_pci_device *dev, uint8_t index);
bool hs_common_pci_bar_rom_enabled(struct hs_common_pci_device *dev);

hs_common_pci_error_t hs_common_pci_device_bar_read(struct hs_common_pci_device *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t *value);
hs_common_pci_error_t hs_common_pci_device_bar_write(struct hs_common_pci_device *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BAR_H__
