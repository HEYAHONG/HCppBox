/***************************************************************
 * Name:      pci_bus_mmio.c
 * Purpose:   实现PCI总线MMIO分发
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_bus.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static bool hs_common_pci_bus_bridge_window_match(const hs_common_pci_bridge_t *bridge,
        uint64_t addr, uint8_t width)
{
    if(bridge == NULL || !bridge->flags.initialized)
    {
        return false;
    }
    uint64_t end = addr + (uint64_t)(width - 1u);
    if(end < addr)
    {
        return false;
    }
    if(bridge->mem_base != 0 && bridge->mem_base <= bridge->mem_limit &&
       addr >= bridge->mem_base && end <= bridge->mem_limit)
    {
        return true;
    }
    if(bridge->pref_base != 0 && bridge->pref_base <= bridge->pref_limit &&
       addr >= bridge->pref_base && end <= bridge->pref_limit)
    {
        return true;
    }
    return false;
}

hs_common_pci_error_t hs_common_pci_bus_mmio_read(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = ~0ull;
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    for(uint8_t i = 0; i < bus->dev_count; i++)
    {
        hs_common_pci_device_t *dev = bus->entries[i].dev;
        if(dev == NULL || !dev->flags.attached)
        {
            continue;
        }
        uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
        if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
        {
            continue;
        }
        for(uint8_t b = 0; b < HS_COMMON_PCI_BAR_MAX; b++)
        {
            hs_common_pci_bar_t *bar = &dev->bars[b];
            if(!bar->flags.present || bar->flags.upper || bar->flags.is_io || bar->addr == 0)
            {
                continue;
            }
            if(addr >= bar->addr && (addr - bar->addr) < bar->size &&
               (uint64_t)width <= bar->size - (addr - bar->addr))
            {
                uint64_t off = addr - bar->addr;
                hs_common_pci_error_t err = hs_common_pci_device_bar_read(dev, b, off, width, value);
                if(err == HS_COMMON_PCI_ERR_NOT_FOUND)
                {
                    continue;
                }
                return err;
            }
        }
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        hs_common_pci_bus_t *child = bus->children[i];
        if(child == NULL || !child->flags.initialized)
        {
            continue;
        }
        hs_common_pci_bridge_t *bridge = child->parent_bridge;
        if(bridge == NULL || !bridge->flags.initialized)
        {
            continue;
        }
        uint16_t cmd = hs_common_pci_load_le16(&bridge->ep.dev.config[HS_COMMON_PCI_REG_COMMAND]);
        if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
        {
            continue;
        }
        if(hs_common_pci_bus_bridge_window_match(bridge, addr, width))
        {
            hs_common_pci_error_t err = hs_common_pci_bus_mmio_read(child, addr, width, value);
            if(err == HS_COMMON_PCI_ERR_NOT_FOUND)
            {
                continue;
            }
            return err;
        }
    }
    *value = ~0ull;
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_bus_mmio_write(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t data)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    for(uint8_t i = 0; i < bus->dev_count; i++)
    {
        hs_common_pci_device_t *dev = bus->entries[i].dev;
        if(dev == NULL || !dev->flags.attached)
        {
            continue;
        }
        uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
        if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
        {
            continue;
        }
        for(uint8_t b = 0; b < HS_COMMON_PCI_BAR_MAX; b++)
        {
            hs_common_pci_bar_t *bar = &dev->bars[b];
            if(!bar->flags.present || bar->flags.upper || bar->flags.is_io || bar->addr == 0)
            {
                continue;
            }
            if(addr >= bar->addr && (addr - bar->addr) < bar->size &&
               (uint64_t)width <= bar->size - (addr - bar->addr))
            {
                uint64_t off = addr - bar->addr;
                hs_common_pci_error_t err = hs_common_pci_device_bar_write(dev, b, off, width, data);
                if(err == HS_COMMON_PCI_ERR_NOT_FOUND)
                {
                    continue;
                }
                return err;
            }
        }
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        hs_common_pci_bus_t *child = bus->children[i];
        if(child == NULL || !child->flags.initialized)
        {
            continue;
        }
        hs_common_pci_bridge_t *bridge = child->parent_bridge;
        if(bridge == NULL || !bridge->flags.initialized)
        {
            continue;
        }
        uint16_t cmd = hs_common_pci_load_le16(&bridge->ep.dev.config[HS_COMMON_PCI_REG_COMMAND]);
        if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
        {
            continue;
        }
        if(hs_common_pci_bus_bridge_window_match(bridge, addr, width))
        {
            hs_common_pci_error_t err = hs_common_pci_bus_mmio_write(child, addr, width, data);
            if(err == HS_COMMON_PCI_ERR_NOT_FOUND)
            {
                continue;
            }
            return err;
        }
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

