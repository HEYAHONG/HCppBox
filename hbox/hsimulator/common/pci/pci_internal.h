/***************************************************************
 * Name:      pci_internal.h
 * Purpose:   声明PCI/PCIe内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
#define __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
#include "pci_device.h"
#include "pci_bus.h"
#include "pci_bridge.h"
#include "pci_host.h"

uint32_t hs_common_pci_bar_config_read_locked(hs_common_pci_device_t *dev, uint8_t slot);
void hs_common_pci_bar_config_write_locked(hs_common_pci_device_t *dev,
        uint8_t slot, uint32_t data);
uint32_t hs_common_pci_bar_rom_config_read_locked(hs_common_pci_device_t *dev);
void hs_common_pci_bar_rom_config_write_locked(hs_common_pci_device_t *dev,
        uint32_t data);

void hs_common_pci_irq_update_intx_locked(hs_common_pci_device_t *dev);
hs_common_pci_error_t hs_common_pci_irq_set_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);

hs_common_pci_error_t hs_common_pci_msi_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);
void hs_common_pci_msi_flush_pending_locked(hs_common_pci_device_t *dev);
void hs_common_pci_msi_reset_locked(hs_common_pci_device_t *dev);

hs_common_pci_error_t hs_common_pci_msix_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);
void hs_common_pci_msix_flush_pending_locked(hs_common_pci_device_t *dev);
void hs_common_pci_msix_reset_locked(hs_common_pci_device_t *dev);
bool hs_common_pci_msix_bar_read_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t *value, hs_common_pci_error_t *err);
bool hs_common_pci_msix_bar_write_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data, hs_common_pci_error_t *err);

void hs_common_pci_host_intx_route(hs_common_pci_host_t *host,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev,
        uint8_t pin_index, bool level);
void hs_common_pci_bus_propagate_host(hs_common_pci_bus_t *bus,
        hs_common_pci_host_t *host);

#endif // __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
