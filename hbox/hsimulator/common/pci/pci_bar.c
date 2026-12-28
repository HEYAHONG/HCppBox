/***************************************************************
 * Name:      pci_bar.c
 * Purpose:   实现PCI BAR探测与MMIO分发
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_bar.h"
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static bool hs_common_pci_bar_register_allowed(const hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    if(dev->flags.attached)
    {
        return false;
    }
    return (dev->flags.initializing != 0) || (dev->flags.initialized != 0);
}

static int hs_common_pci_bar_parent_index(const hs_common_pci_device_t *dev, uint8_t index)
{
    if(dev == NULL || index >= HS_COMMON_PCI_BAR_MAX)
    {
        return -1;
    }
    if(!dev->bars[index].flags.present)
    {
        return -1;
    }
    if(dev->bars[index].flags.upper)
    {
        if(index == 0)
        {
            return -1;
        }
        uint8_t parent = (uint8_t)(index - 1u);
        if(!dev->bars[parent].flags.present || !dev->bars[parent].flags.is_64 ||
           dev->bars[parent].flags.upper)
        {
            return -1;
        }
        return (int)parent;
    }
    return (int)index;
}

hs_common_pci_error_t hs_common_pci_bar_add(hs_common_pci_device_t *dev,
        uint8_t index, uint64_t size, uint32_t flags)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_bar_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(index >= HS_COMMON_PCI_BAR_MAX || !hs_common_pci_power_of_two(size))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((flags & ~(HS_COMMON_PCI_BAR_F_IO | HS_COMMON_PCI_BAR_F_64 |
                  HS_COMMON_PCI_BAR_F_PREFETCH)) != 0)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    bool is_io = (flags & HS_COMMON_PCI_BAR_F_IO) != 0;
    bool is_64 = (flags & HS_COMMON_PCI_BAR_F_64) != 0;
    uint64_t min_size = is_io ? 4u : (is_64 ? 16u : 8u);
    uint64_t max_size = is_io ? 0x10000ull : (is_64 ? 0x1000000000000ull : 0x80000000ull);
    if(size < min_size || size > max_size)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(dev->bars[index].flags.present)
    {
        return HS_COMMON_PCI_ERR_BUSY;
    }
    if(index > 0 && dev->bars[index - 1u].flags.present &&
       dev->bars[index - 1u].flags.is_64 && !dev->bars[index - 1u].flags.upper)
    {
        return HS_COMMON_PCI_ERR_BUSY;
    }
    if(is_64)
    {
        if(index + 1u >= HS_COMMON_PCI_BAR_MAX)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        if(dev->bars[index + 1u].flags.present)
        {
            return HS_COMMON_PCI_ERR_BUSY;
        }
    }
    memset(&dev->bars[index], 0, sizeof(dev->bars[index]));
    dev->bars[index].size = size;
    dev->bars[index].flags.present = 1;
    dev->bars[index].flags.is_io = is_io ? 1u : 0u;
    dev->bars[index].flags.is_64 = is_64 ? 1u : 0u;
    dev->bars[index].flags.prefetch = (flags & HS_COMMON_PCI_BAR_F_PREFETCH) ? 1u : 0u;
    if(is_64)
    {
        memset(&dev->bars[index + 1u], 0, sizeof(dev->bars[index + 1u]));
        dev->bars[index + 1u].size = size;
        dev->bars[index + 1u].flags.present = 1;
        dev->bars[index + 1u].flags.is_64 = 1;
        dev->bars[index + 1u].flags.prefetch = dev->bars[index].flags.prefetch;
        dev->bars[index + 1u].flags.upper = 1;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bar_remove(hs_common_pci_device_t *dev, uint8_t index)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_bar_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(index >= HS_COMMON_PCI_BAR_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->bars[index].flags.present)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    int parent = hs_common_pci_bar_parent_index(dev, index);
    if(parent < 0)
    {
        memset(&dev->bars[index], 0, sizeof(dev->bars[index]));
        return HS_COMMON_PCI_OK;
    }
    uint8_t pi = (uint8_t)parent;
    bool was_64 = (dev->bars[pi].flags.is_64 != 0);
    memset(&dev->bars[pi], 0, sizeof(dev->bars[pi]));
    if(was_64 && (pi + 1u) < HS_COMMON_PCI_BAR_MAX)
    {
        memset(&dev->bars[pi + 1u], 0, sizeof(dev->bars[pi + 1u]));
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bar_rom_add(hs_common_pci_device_t *dev,
        uint64_t size, uint32_t flags)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_bar_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_power_of_two(size) || size < 2048u || size > 0x80000000ull)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((flags & ~(HS_COMMON_PCI_BAR_F_PREFETCH)) != 0)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(dev->rom_bar.flags.present)
    {
        return HS_COMMON_PCI_ERR_BUSY;
    }
    memset(&dev->rom_bar, 0, sizeof(dev->rom_bar));
    dev->rom_bar.size = size;
    dev->rom_bar.flags.present = 1;
    dev->rom_bar.flags.prefetch = (flags & HS_COMMON_PCI_BAR_F_PREFETCH) ? 1u : 0u;
    dev->flags.rom_enabled = 0;
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bar_rom_remove(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_bar_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!dev->rom_bar.flags.present)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    memset(&dev->rom_bar, 0, sizeof(dev->rom_bar));
    dev->flags.rom_enabled = 0;
    return HS_COMMON_PCI_OK;
}

uint64_t hs_common_pci_bar_addr_get(hs_common_pci_device_t *dev, uint8_t index)
{
    if(dev == NULL || index >= HS_COMMON_PCI_BAR_MAX)
    {
        return 0;
    }
    int parent = hs_common_pci_bar_parent_index(dev, index);
    if(parent < 0)
    {
        return 0;
    }
    return dev->bars[parent].addr;
}

uint64_t hs_common_pci_bar_size_get(hs_common_pci_device_t *dev, uint8_t index)
{
    if(dev == NULL || index >= HS_COMMON_PCI_BAR_MAX)
    {
        return 0;
    }
    int parent = hs_common_pci_bar_parent_index(dev, index);
    if(parent < 0)
    {
        return 0;
    }
    return dev->bars[parent].size;
}

bool hs_common_pci_bar_present(hs_common_pci_device_t *dev, uint8_t index)
{
    if(dev == NULL || index >= HS_COMMON_PCI_BAR_MAX)
    {
        return false;
    }
    return dev->bars[index].flags.present != 0;
}

bool hs_common_pci_bar_rom_enabled(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    return (dev->rom_bar.flags.present != 0) && (dev->flags.rom_enabled != 0);
}

uint32_t hs_common_pci_bar_config_read_locked(hs_common_pci_device_t *dev, uint8_t slot)
{
    if(dev == NULL || slot >= HS_COMMON_PCI_BAR_MAX)
    {
        return 0;
    }
    int parent = hs_common_pci_bar_parent_index(dev, slot);
    if(parent < 0)
    {
        return 0;
    }
    const hs_common_pci_bar_t *bar = &dev->bars[parent];
    if(dev->bars[slot].flags.upper)
    {
        if(bar->flags.probe)
        {
            uint64_t mask = ~(bar->size - 1u);
            return (uint32_t)(mask >> 32);
        }
        return (uint32_t)(bar->addr >> 32);
    }
    if(bar->flags.probe)
    {
        uint64_t mask = ~(bar->size - 1u);
        if(bar->flags.is_io)
        {
            return (uint32_t)((mask & ~0x3ull) | 0x1ull);
        }
        uint32_t type = (bar->flags.is_64 ? 0x4u : 0u) |
                        (bar->flags.prefetch ? 0x8u : 0u);
        return ((uint32_t)mask) | type;
    }
    if(bar->flags.is_io)
    {
        return ((uint32_t)bar->addr & ~0x3u) | 0x1u;
    }
    uint32_t type = (bar->flags.is_64 ? 0x4u : 0u) |
                    (bar->flags.prefetch ? 0x8u : 0u);
    return ((uint32_t)bar->addr) | type;
}

void hs_common_pci_bar_config_write_locked(hs_common_pci_device_t *dev,
        uint8_t slot, uint32_t data)
{
    if(dev == NULL || slot >= HS_COMMON_PCI_BAR_MAX)
    {
        return;
    }
    int parent = hs_common_pci_bar_parent_index(dev, slot);
    if(parent < 0)
    {
        return;
    }
    hs_common_pci_bar_t *bar = &dev->bars[parent];
    if(data == 0xffffffffu)
    {
        bar->flags.probe = 1;
        return;
    }
    bar->flags.probe = 0;
    if(dev->bars[slot].flags.upper)
    {
        uint64_t new_addr = ((uint64_t)data << 32) | (bar->addr & 0xffffffffull);
        bar->addr = hs_common_pci_align_down(new_addr, bar->size);
        return;
    }
    if(bar->flags.is_io)
    {
        uint64_t new_addr = (uint64_t)data & ~0x3ull;
        bar->addr = hs_common_pci_align_down(new_addr, bar->size);
    }
    else if(bar->flags.is_64)
    {
        uint64_t low = (uint64_t)data & ~0xfull;
        uint64_t new_addr = (bar->addr & 0xffffffff00000000ull) | low;
        bar->addr = hs_common_pci_align_down(new_addr, bar->size);
    }
    else
    {
        uint64_t new_addr = (uint64_t)data & ~0xfull;
        bar->addr = hs_common_pci_align_down(new_addr, bar->size);
    }
}

uint32_t hs_common_pci_bar_rom_config_read_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || !dev->rom_bar.flags.present)
    {
        return 0;
    }
    if(dev->rom_bar.flags.probe)
    {
        uint64_t mask = ~(dev->rom_bar.size - 1u);
        return ((uint32_t)mask & HS_COMMON_PCI_ROM_MASK) | HS_COMMON_PCI_ROM_ENABLE;
    }
    return ((uint32_t)dev->rom_bar.addr & HS_COMMON_PCI_ROM_MASK) |
           (dev->flags.rom_enabled ? HS_COMMON_PCI_ROM_ENABLE : 0u);
}

void hs_common_pci_bar_rom_config_write_locked(hs_common_pci_device_t *dev, uint32_t data)
{
    if(dev == NULL || !dev->rom_bar.flags.present)
    {
        return;
    }
    if(data == 0xffffffffu)
    {
        dev->rom_bar.flags.probe = 1;
        return;
    }
    dev->rom_bar.flags.probe = 0;
    dev->flags.rom_enabled = (data & HS_COMMON_PCI_ROM_ENABLE) ? 1u : 0u;
    uint64_t addr = (uint64_t)(data & HS_COMMON_PCI_ROM_MASK);
    dev->rom_bar.addr = hs_common_pci_align_down(addr, dev->rom_bar.size);
}

static hs_common_pci_error_t hs_common_pci_device_bar_read_locked(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = ~0ull;
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(bar >= HS_COMMON_PCI_BAR_MAX || !dev->bars[bar].flags.present)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    if(dev->bars[bar].flags.upper || dev->bars[bar].flags.is_io)
    {
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(offset, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    if(offset >= dev->bars[bar].size)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if((uint64_t)width > dev->bars[bar].size - offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    hs_common_pci_error_t err = HS_COMMON_PCI_OK;
    if(hs_common_pci_msix_bar_read_locked(dev, bar, offset, width, value, &err))
    {
        return err;
    }
    if(dev->ops != NULL && dev->ops->bar_access_valid != NULL &&
       !dev->ops->bar_access_valid(dev, bar, offset, width))
    {
        *value = ~0ull;
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    uint64_t val = 0;
    if(dev->ops != NULL && dev->ops->bar_read != NULL)
    {
        val = dev->ops->bar_read(dev, bar, offset, width);
    }
    if(width < 8)
    {
        val &= ((1ull << (width * 8u)) - 1u);
    }
    *value = val;
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_device_bar_write_locked(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(bar >= HS_COMMON_PCI_BAR_MAX || !dev->bars[bar].flags.present)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    if(dev->bars[bar].flags.upper || dev->bars[bar].flags.is_io)
    {
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(offset, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    if(offset >= dev->bars[bar].size)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if((uint64_t)width > dev->bars[bar].size - offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    if((cmd & HS_COMMON_PCI_CMD_MEMORY) == 0)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    hs_common_pci_error_t err = HS_COMMON_PCI_OK;
    if(hs_common_pci_msix_bar_write_locked(dev, bar, offset, width, data, &err))
    {
        return err;
    }
    if(dev->ops != NULL && dev->ops->bar_access_valid != NULL &&
       !dev->ops->bar_access_valid(dev, bar, offset, width))
    {
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    if(dev->ops != NULL && dev->ops->bar_write != NULL)
    {
        dev->ops->bar_write(dev, bar, offset, width, data);
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_device_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t *value)
{
    if(dev == NULL)
    {
        if(value != NULL)
        {
            *value = ~0ull;
        }
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_bar_read_locked(dev, bar, offset, width, value);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_bar_write_locked(dev, bar, offset, width, data);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}
