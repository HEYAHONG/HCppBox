/***************************************************************
 * Name:      pci_bus.c
 * Purpose:   实现PCI总线配置路由与MMIO分发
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

size_t hs_common_pci_bus_get_size(void)
{
    return sizeof(hs_common_pci_bus_t);
}

hs_common_pci_error_t hs_common_pci_bus_init(hs_common_pci_bus_t *bus,
        uint8_t bus_num, hs_common_pci_host_t *host)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(bus, 0, sizeof(*bus));
    bus->bus_num = bus_num;
    bus->subordinate_bus = 255u;
    bus->host = host;
    bus->flags.initialized = 1;
    bus->flags.express = (host != NULL) ? 1u : 0u;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_bus_deinit(hs_common_pci_bus_t *bus)
{
    if(bus == NULL)
    {
        return;
    }
    while(bus->flags.initialized && bus->dev_count > 0)
    {
        uint8_t devfn = bus->entries[0].devfn;
        hs_common_pci_bus_remove_device(bus, devfn);
    }
    if(bus->flags.initialized)
    {
        for(uint8_t i = 0; i < bus->child_count; i++)
        {
            if(bus->children[i] != NULL)
            {
                hs_common_pci_bus_propagate_host(bus->children[i], NULL);
                bus->children[i]->parent_bridge = NULL;
                bus->children[i]->flags.linked = 0;
            }
        }
    }
    memset(bus, 0, sizeof(*bus));
}

static int hs_common_pci_bus_find_entry(const hs_common_pci_bus_t *bus, uint8_t devfn)
{
    if(bus == NULL)
    {
        return -1;
    }
    for(uint8_t i = 0; i < bus->dev_count; i++)
    {
        if(bus->entries[i].dev != NULL && bus->entries[i].devfn == devfn)
        {
            return (int)i;
        }
    }
    return -1;
}

hs_common_pci_error_t hs_common_pci_bus_add_device(hs_common_pci_bus_t *bus,
        uint8_t devfn, hs_common_pci_device_t *dev)
{
    if(bus == NULL || dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized || !dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->flags.attached || dev->bus != NULL)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(hs_common_pci_bus_find_entry(bus, devfn) >= 0)
    {
        return HS_COMMON_PCI_ERR_BUSY;
    }
    if(bus->dev_count >= HS_COMMON_PCI_BUS_DEV_MAX)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    bus->entries[bus->dev_count].dev = dev;
    bus->entries[bus->dev_count].devfn = devfn;
    bus->dev_count++;
    dev->bus = bus;
    dev->devfn = devfn;
    dev->flags.attached = 1;
    if(dev->flags.intx_out != 0 && dev->interrupt_pin != 0)
    {
        hs_common_pci_bus_intx_notify(bus, dev,
                (uint8_t)(dev->interrupt_pin - 1u), true);
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bus_remove_device(hs_common_pci_bus_t *bus,
        uint8_t devfn)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    int idx = hs_common_pci_bus_find_entry(bus, devfn);
    if(idx < 0)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    hs_common_pci_device_t *dev = bus->entries[idx].dev;
    if(dev != NULL)
    {
        bool was_high = false;
        uint8_t pin = dev->interrupt_pin;
        hs_common_pci_device_lock(dev);
        was_high = (dev->flags.intx_out != 0);
        dev->flags.intx_raw = 0;
        dev->flags.intx_out = 0;
        dev->flags.intx_notify_pending = 0;
        uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
        status &= (uint16_t)(~HS_COMMON_PCI_STATUS_INTERRUPT);
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
        hs_common_pci_device_unlock(dev);
        if(was_high && pin != 0)
        {
            hs_common_pci_bus_intx_notify(bus, dev, (uint8_t)(pin - 1u), false);
        }
        hs_common_pci_device_lock(dev);
        dev->bus = NULL;
        dev->devfn = 0;
        dev->flags.attached = 0;
        hs_common_pci_device_unlock(dev);
    }
    for(uint8_t i = (uint8_t)idx; i + 1u < bus->dev_count; i++)
    {
        bus->entries[i] = bus->entries[i + 1u];
    }
    bus->dev_count--;
    memset(&bus->entries[bus->dev_count], 0, sizeof(bus->entries[bus->dev_count]));
    return HS_COMMON_PCI_OK;
}

hs_common_pci_device_t *hs_common_pci_bus_find_device(hs_common_pci_bus_t *bus,
        uint8_t devfn)
{
    if(bus == NULL || !bus->flags.initialized)
    {
        return NULL;
    }
    int idx = hs_common_pci_bus_find_entry(bus, devfn);
    if(idx < 0)
    {
        return NULL;
    }
    return bus->entries[idx].dev;
}

static bool hs_common_pci_bus_contains(const hs_common_pci_bus_t *bus,
        const hs_common_pci_bus_t *target)
{
    if(bus == NULL || target == NULL)
    {
        return false;
    }
    if(bus == target)
    {
        return true;
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        if(hs_common_pci_bus_contains(bus->children[i], target))
        {
            return true;
        }
    }
    return false;
}

hs_common_pci_error_t hs_common_pci_bus_add_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child, struct hs_common_pci_bridge *bridge)
{
    if(bus == NULL || child == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized || !child->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(child == bus || hs_common_pci_bus_contains(child, bus))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(child->flags.linked || child->parent_bridge != NULL)
    {
        return HS_COMMON_PCI_ERR_BUSY;
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        if(bus->children[i] == child)
        {
            return HS_COMMON_PCI_ERR_BUSY;
        }
    }
    if(bus->child_count >= HS_COMMON_PCI_BUS_CHILD_MAX)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    child->parent_bridge = bridge;
    child->flags.linked = 1;
    hs_common_pci_bus_propagate_host(child, bus->host);
    bus->children[bus->child_count] = child;
    bus->child_count++;
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bus_remove_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child)
{
    if(bus == NULL || child == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        if(bus->children[i] == child)
        {
            for(uint8_t j = i; j + 1u < bus->child_count; j++)
            {
                bus->children[j] = bus->children[j + 1u];
            }
            bus->child_count--;
            bus->children[bus->child_count] = NULL;
            child->parent_bridge = NULL;
            child->flags.linked = 0;
            hs_common_pci_bus_propagate_host(child, NULL);
            return HS_COMMON_PCI_OK;
        }
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_bus_t *hs_common_pci_bus_find(hs_common_pci_bus_t *bus, uint8_t bus_num)
{
    if(bus == NULL || !bus->flags.initialized)
    {
        return NULL;
    }
    if(bus->bus_num == bus_num)
    {
        return bus;
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        hs_common_pci_bus_t *child = bus->children[i];
        if(child == NULL || !child->flags.initialized)
        {
            continue;
        }
        if(child->bus_num <= child->subordinate_bus &&
           child->bus_num != bus->bus_num &&
           bus_num >= child->bus_num && bus_num <= child->subordinate_bus)
        {
            hs_common_pci_bus_t *found = hs_common_pci_bus_find(child, bus_num);
            if(found != NULL)
            {
                return found;
            }
        }
    }
    return NULL;
}

hs_common_pci_error_t hs_common_pci_bus_config_read(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = 0xffffffffu;
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(offset, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    hs_common_pci_bus_t *target = hs_common_pci_bus_find(bus, bus_num);
    if(target == NULL)
    {
        return HS_COMMON_PCI_OK;
    }
    hs_common_pci_device_t *dev = hs_common_pci_bus_find_device(target, devfn);
    if(dev == NULL)
    {
        return HS_COMMON_PCI_OK;
    }
    hs_common_pci_error_t err = hs_common_pci_device_config_read(dev, offset, width, value);
    if(err != HS_COMMON_PCI_OK)
    {
        *value = 0xffffffffu;
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_bus_config_write(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t data)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(offset, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    hs_common_pci_bus_t *target = hs_common_pci_bus_find(bus, bus_num);
    if(target == NULL)
    {
        return HS_COMMON_PCI_OK;
    }
    hs_common_pci_device_t *dev = hs_common_pci_bus_find_device(target, devfn);
    if(dev == NULL)
    {
        return HS_COMMON_PCI_OK;
    }
    return hs_common_pci_device_config_write(dev, offset, width, data);
}

void hs_common_pci_bus_intx_notify(hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index, bool level)
{
    if(bus == NULL)
    {
        return;
    }
    if(bus->host != NULL)
    {
        hs_common_pci_host_intx_route(bus->host, bus, dev, pin_index, level);
    }
    else if(bus->intx != NULL)
    {
        bus->intx(bus->intx_usr, bus, dev, pin_index, level);
    }
}

hs_common_pci_error_t hs_common_pci_bus_loop(hs_common_pci_bus_t *bus)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_error_t first_err = HS_COMMON_PCI_OK;
    for(uint8_t i = 0; i < bus->dev_count; i++)
    {
        hs_common_pci_device_t *dev = bus->entries[i].dev;
        if(dev != NULL)
        {
            hs_common_pci_error_t err = hs_common_pci_device_loop(dev);
            if(first_err == HS_COMMON_PCI_OK && err != HS_COMMON_PCI_OK)
            {
                first_err = err;
            }
        }
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        hs_common_pci_bus_t *child = bus->children[i];
        if(child != NULL)
        {
            hs_common_pci_error_t err = hs_common_pci_bus_loop(child);
            if(first_err == HS_COMMON_PCI_OK && err != HS_COMMON_PCI_OK)
            {
                first_err = err;
            }
        }
    }
    return first_err;
}

hs_common_pci_error_t hs_common_pci_bus_reset(hs_common_pci_bus_t *bus)
{
    if(bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_error_t first_err = HS_COMMON_PCI_OK;
    for(uint8_t i = 0; i < bus->dev_count; i++)
    {
        hs_common_pci_device_t *dev = bus->entries[i].dev;
        if(dev != NULL)
        {
            hs_common_pci_error_t err = hs_common_pci_device_reset(dev);
            if(first_err == HS_COMMON_PCI_OK && err != HS_COMMON_PCI_OK)
            {
                first_err = err;
            }
        }
    }
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        hs_common_pci_bus_t *child = bus->children[i];
        if(child != NULL)
        {
            hs_common_pci_error_t err = hs_common_pci_bus_reset(child);
            if(first_err == HS_COMMON_PCI_OK && err != HS_COMMON_PCI_OK)
            {
                first_err = err;
            }
        }
    }
    return first_err;
}

void hs_common_pci_bus_propagate_host(hs_common_pci_bus_t *bus,
        hs_common_pci_host_t *host)
{
    if(bus == NULL)
    {
        return;
    }
    bus->host = host;
    for(uint8_t i = 0; i < bus->child_count; i++)
    {
        if(bus->children[i] != NULL)
        {
            hs_common_pci_bus_propagate_host(bus->children[i], host);
        }
    }
}
