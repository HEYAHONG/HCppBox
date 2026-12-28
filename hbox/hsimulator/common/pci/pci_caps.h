/***************************************************************
 * Name:      pci_caps.h
 * Purpose:   声明PCI Capability接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_CAPS_H__
#define __HS_COMMON_PCI_CORE_PCI_CAPS_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef uint32_t (*hs_common_pci_cap_read_callback_t)(struct hs_common_pci_device *dev,
        uint32_t offset, uint8_t width, uint32_t raw);
typedef void (*hs_common_pci_cap_write_callback_t)(struct hs_common_pci_device *dev,
        uint32_t offset, uint8_t width, uint32_t data);

typedef struct hs_common_pci_cap
{
    uint8_t id;
    uint8_t offset;
    uint8_t size;
    struct
    {
        uint32_t active : 1;
        uint32_t reserved : 31;
    } flags;
    hs_common_pci_cap_read_callback_t read;
    hs_common_pci_cap_write_callback_t write;
} hs_common_pci_cap_t;

typedef struct hs_common_pci_ext_cap
{
    uint16_t id;
    uint16_t offset;
    uint16_t size;
    struct
    {
        uint32_t active : 1;
        uint32_t reserved : 31;
    } flags;
    hs_common_pci_cap_read_callback_t read;
    hs_common_pci_cap_write_callback_t write;
} hs_common_pci_ext_cap_t;

hs_common_pci_error_t hs_common_pci_device_cap_add(struct hs_common_pci_device *dev,
        uint8_t id, uint16_t size, uint8_t *offset);
hs_common_pci_error_t hs_common_pci_device_cap_find(struct hs_common_pci_device *dev,
        uint8_t id, uint8_t *offset);
hs_common_pci_error_t hs_common_pci_device_ext_cap_add(struct hs_common_pci_device *dev,
        uint16_t id, uint8_t version, uint16_t size, uint16_t *offset);
hs_common_pci_error_t hs_common_pci_device_ext_cap_find(struct hs_common_pci_device *dev,
        uint16_t id, uint16_t *offset);
hs_common_pci_error_t hs_common_pci_device_cap_hooks_set(struct hs_common_pci_device *dev,
        uint8_t offset, hs_common_pci_cap_read_callback_t read,
        hs_common_pci_cap_write_callback_t write);
hs_common_pci_error_t hs_common_pci_device_ext_cap_hooks_set(struct hs_common_pci_device *dev,
        uint16_t offset, hs_common_pci_cap_read_callback_t read,
        hs_common_pci_cap_write_callback_t write);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_CAPS_H__
