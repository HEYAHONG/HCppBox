/***************************************************************
 * Name:      pci_virtio_internal.h
 * Purpose:   声明virtio-pci内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
#include "pci_virtio.h"

void hs_common_pci_virtio_default_class(uint8_t device_id, uint8_t *class_code,
        uint8_t *subclass, uint8_t *prog_if);
hs_common_pci_error_t hs_common_pci_virtio_add_vendor_cap(
        hs_common_pci_device_t *dev, uint8_t cfg_type, uint32_t offset,
        uint32_t length);
uint64_t hs_common_pci_virtio_common_read_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width);
void hs_common_pci_virtio_common_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data);
uint64_t hs_common_pci_virtio_config_read_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width);
void hs_common_pci_virtio_config_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data);

#endif // __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
