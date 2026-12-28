/***************************************************************
 * Name:      pci_bus.h
 * Purpose:   声明PCI总线接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BUS_H__
#define __HS_COMMON_PCI_CORE_PCI_BUS_H__
#include "pci_types.h"
#include "pci_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_host;
struct hs_common_pci_bridge;
typedef struct hs_common_pci_bus hs_common_pci_bus_t;

typedef struct hs_common_pci_bus_entry
{
    hs_common_pci_device_t *dev;
    uint8_t devfn;
} hs_common_pci_bus_entry_t;

typedef void (*hs_common_pci_bus_intx_callback_t)(void *usr,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev,
        uint8_t pin_index, bool level);

struct hs_common_pci_bus
{
    uint8_t bus_num;
    uint8_t subordinate_bus;
    struct hs_common_pci_host *host;
    struct hs_common_pci_bridge *parent_bridge;
    hs_common_pci_bus_t *children[HS_COMMON_PCI_BUS_CHILD_MAX];
    uint8_t child_count;
    hs_common_pci_bus_entry_t entries[HS_COMMON_PCI_BUS_DEV_MAX];
    uint8_t dev_count;
    hs_common_pci_bus_intx_callback_t intx;
    void *intx_usr;
    struct
    {
        uint32_t initialized : 1;
        uint32_t express : 1;
        uint32_t linked : 1;
        uint32_t reserved : 29;
    } flags;
};

size_t hs_common_pci_bus_get_size(void);
hs_common_pci_error_t hs_common_pci_bus_init(hs_common_pci_bus_t *bus,
        uint8_t bus_num, struct hs_common_pci_host *host);
void hs_common_pci_bus_deinit(hs_common_pci_bus_t *bus);
hs_common_pci_error_t hs_common_pci_bus_add_device(hs_common_pci_bus_t *bus,
        uint8_t devfn, hs_common_pci_device_t *dev);
hs_common_pci_error_t hs_common_pci_bus_remove_device(hs_common_pci_bus_t *bus,
        uint8_t devfn);
hs_common_pci_device_t *hs_common_pci_bus_find_device(hs_common_pci_bus_t *bus,
        uint8_t devfn);
hs_common_pci_error_t hs_common_pci_bus_add_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child, struct hs_common_pci_bridge *bridge);
hs_common_pci_error_t hs_common_pci_bus_remove_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child);
hs_common_pci_bus_t *hs_common_pci_bus_find(hs_common_pci_bus_t *bus, uint8_t bus_num);
hs_common_pci_error_t hs_common_pci_bus_config_read(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t *value);
hs_common_pci_error_t hs_common_pci_bus_config_write(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t data);
hs_common_pci_error_t hs_common_pci_bus_mmio_read(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t *value);
hs_common_pci_error_t hs_common_pci_bus_mmio_write(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t data);
hs_common_pci_error_t hs_common_pci_bus_loop(hs_common_pci_bus_t *bus);
hs_common_pci_error_t hs_common_pci_bus_reset(hs_common_pci_bus_t *bus);
void hs_common_pci_bus_intx_notify(hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index, bool level);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BUS_H__
