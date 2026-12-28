/***************************************************************
 * Name:      pci_msix.c
 * Purpose:   实现PCI MSI-X Capability与table/PBA
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_msix.h"
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_msix_cap_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data);

static uint32_t hs_common_pci_msix_table_bytes(const hs_common_pci_device_t *dev)
{
    return (uint32_t)dev->msix.entries * HS_COMMON_PCI_MSIX_ENTRY_SIZE;
}

static uint32_t hs_common_pci_msix_pba_bytes(const hs_common_pci_device_t *dev)
{
    return (((uint32_t)dev->msix.entries + 31u) / 32u) * 4u;
}

static bool hs_common_pci_msix_pba_bit_get(const hs_common_pci_device_t *dev, uint32_t vector)
{
    uint32_t word = vector / 32u;
    if(word >= (sizeof(dev->msix.pba) / sizeof(dev->msix.pba[0])))
    {
        return false;
    }
    return (dev->msix.pba[word] & (1u << (vector % 32u))) != 0;
}

static void hs_common_pci_msix_pba_bit_set(hs_common_pci_device_t *dev, uint32_t vector, bool set)
{
    uint32_t word = vector / 32u;
    if(word >= (sizeof(dev->msix.pba) / sizeof(dev->msix.pba[0])))
    {
        return;
    }
    uint32_t bit = 1u << (vector % 32u);
    if(set)
    {
        dev->msix.pba[word] |= bit;
    }
    else
    {
        dev->msix.pba[word] &= ~bit;
    }
}

static void hs_common_pci_msix_pba_clear(hs_common_pci_device_t *dev)
{
    for(size_t i = 0; i < (sizeof(dev->msix.pba) / sizeof(dev->msix.pba[0])); i++)
    {
        dev->msix.pba[i] = 0;
    }
}

static bool hs_common_pci_msix_emit_locked(hs_common_pci_device_t *dev, uint32_t vector)
{
    if(dev == NULL || vector >= dev->msix.entries)
    {
        return false;
    }
    uint32_t base = vector * 4u;
    uint32_t addr_lo = dev->msix.table[base];
    uint32_t addr_hi = dev->msix.table[base + 1u];
    uint32_t data = dev->msix.table[base + 2u];
    uint64_t addr = (uint64_t)addr_lo | ((uint64_t)addr_hi << 32);
    if(dev->msi_send != NULL)
    {
        return dev->msi_send(dev->msi_usr, dev, addr, data);
    }
    return hs_common_pci_guest_mem_write_u32(&dev->mem, addr, data) == HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_msix_init(hs_common_pci_device_t *dev,
        const hs_common_pci_msix_config_t *cfg)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->flags.attached || dev->caps.msix_offset != 0)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(cfg->entries == 0 || cfg->entries > HS_COMMON_PCI_MSIX_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->table_bar >= HS_COMMON_PCI_BAR_MAX || cfg->pba_bar >= HS_COMMON_PCI_BAR_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    const hs_common_pci_bar_t *tb = &dev->bars[cfg->table_bar];
    const hs_common_pci_bar_t *pb = &dev->bars[cfg->pba_bar];
    if(!tb->flags.present || tb->flags.upper || tb->flags.is_io ||
       !pb->flags.present || pb->flags.upper || pb->flags.is_io)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((cfg->table_offset & 7u) != 0 || (cfg->pba_offset & 7u) != 0)
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    uint32_t table_bytes = (uint32_t)cfg->entries * HS_COMMON_PCI_MSIX_ENTRY_SIZE;
    uint32_t pba_bytes = (((uint32_t)cfg->entries + 31u) / 32u) * 4u;
    if((uint64_t)cfg->table_offset > tb->size ||
       (uint64_t)table_bytes > tb->size - cfg->table_offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if((uint64_t)cfg->pba_offset > pb->size ||
       (uint64_t)pba_bytes > pb->size - cfg->pba_offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(cfg->table_bar == cfg->pba_bar)
    {
        uint64_t t0 = cfg->table_offset;
        uint64_t t1 = t0 + table_bytes;
        uint64_t p0 = cfg->pba_offset;
        uint64_t p1 = p0 + pba_bytes;
        if(t0 < p1 && p0 < t1)
        {
            return HS_COMMON_PCI_ERR_OVERLAP;
        }
    }
    uint8_t off = 0;
    hs_common_pci_error_t err = hs_common_pci_device_cap_add(dev, HS_COMMON_PCI_CAP_ID_MSIX,
            0x0cu, &off);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    dev->caps.msix_offset = off;
    dev->msix.entries = cfg->entries;
    dev->msix.table_bar = cfg->table_bar;
    dev->msix.pba_bar = cfg->pba_bar;
    dev->msix.table_offset = cfg->table_offset;
    dev->msix.pba_offset = cfg->pba_offset;
    dev->msix.flags.enabled = 0;
    dev->msix.flags.func_masked = 0;
    memset(dev->msix.table, 0, sizeof(dev->msix.table));
    memset(dev->msix.pba, 0, sizeof(dev->msix.pba));
    uint16_t ctrl = (uint16_t)((cfg->entries - 1u) & HS_COMMON_PCI_MSIX_CTRL_TABLE_SIZE_MASK);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_MSIX_REG_CTRL], ctrl);
    uint32_t table_reg = (uint32_t)(cfg->table_bar & HS_COMMON_PCI_MSIX_TABLE_BIR_MASK) |
                         (cfg->table_offset & HS_COMMON_PCI_MSIX_TABLE_OFFSET_MASK);
    uint32_t pba_reg = (uint32_t)(cfg->pba_bar & HS_COMMON_PCI_MSIX_TABLE_BIR_MASK) |
                       (cfg->pba_offset & HS_COMMON_PCI_MSIX_TABLE_OFFSET_MASK);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_MSIX_REG_TABLE], table_reg);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_MSIX_REG_PBA], pba_reg);
    dev->wmask[off + HS_COMMON_PCI_MSIX_REG_CTRL + 1u] = 0xc0u;
    err = hs_common_pci_device_cap_hooks_set(dev, off, NULL, hs_common_pci_msix_cap_write);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    return HS_COMMON_PCI_OK;
}

bool hs_common_pci_msix_enabled(const hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msix_offset == 0)
    {
        return false;
    }
    uint16_t ctrl = hs_common_pci_load_le16(
            &dev->config[dev->caps.msix_offset + HS_COMMON_PCI_MSIX_REG_CTRL]);
    return (ctrl & HS_COMMON_PCI_MSIX_CTRL_ENABLE) != 0;
}

uint8_t hs_common_pci_msix_entries_get(const hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    return dev->msix.entries;
}

static void hs_common_pci_msix_cap_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data)
{
    (void)data;
    if(dev == NULL || dev->caps.msix_offset == 0)
    {
        return;
    }
    uint32_t base = dev->caps.msix_offset;
    uint32_t end = offset + width;
    if(!(offset < base + HS_COMMON_PCI_MSIX_REG_CTRL + 2u &&
         end > base + HS_COMMON_PCI_MSIX_REG_CTRL))
    {
        return;
    }
    uint16_t ctrl = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSIX_REG_CTRL]);
    bool enabled = (ctrl & HS_COMMON_PCI_MSIX_CTRL_ENABLE) != 0;
    bool func_masked = (ctrl & HS_COMMON_PCI_MSIX_CTRL_FUNC_MASK) != 0;
    dev->msix.flags.enabled = enabled ? 1u : 0u;
    dev->msix.flags.func_masked = func_masked ? 1u : 0u;
    if(!enabled)
    {
        hs_common_pci_msix_pba_clear(dev);
    }
    else if(!func_masked)
    {
        hs_common_pci_msix_flush_pending_locked(dev);
    }
    hs_common_pci_irq_update_intx_locked(dev);
}

hs_common_pci_error_t hs_common_pci_msix_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(dev->caps.msix_offset == 0 || !hs_common_pci_msix_enabled(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(vector >= dev->msix.entries)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!level)
    {
        hs_common_pci_msix_pba_bit_set(dev, vector, false);
        return HS_COMMON_PCI_OK;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    bool bus_master = (cmd & HS_COMMON_PCI_CMD_BUS_MASTER) != 0;
    bool vector_masked = (dev->msix.table[vector * 4u + 3u] & 1u) != 0;
    if(!bus_master || dev->msix.flags.func_masked || vector_masked)
    {
        hs_common_pci_msix_pba_bit_set(dev, vector, true);
        return HS_COMMON_PCI_OK;
    }
    if(!hs_common_pci_msix_emit_locked(dev, vector))
    {
        hs_common_pci_msix_pba_bit_set(dev, vector, true);
        return HS_COMMON_PCI_ERR_IO;
    }
    hs_common_pci_msix_pba_bit_set(dev, vector, false);
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_msix_flush_pending_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msix_offset == 0 || !hs_common_pci_msix_enabled(dev))
    {
        return;
    }
    if(dev->msix.flags.func_masked)
    {
        return;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    if((cmd & HS_COMMON_PCI_CMD_BUS_MASTER) == 0)
    {
        return;
    }
    for(uint32_t v = 0; v < dev->msix.entries; v++)
    {
        if(!hs_common_pci_msix_pba_bit_get(dev, v))
        {
            continue;
        }
        if((dev->msix.table[v * 4u + 3u] & 1u) != 0)
        {
            continue;
        }
        if(!hs_common_pci_msix_emit_locked(dev, v))
        {
            break;
        }
        hs_common_pci_msix_pba_bit_set(dev, v, false);
    }
}

void hs_common_pci_msix_reset_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msix_offset == 0)
    {
        return;
    }
    uint32_t base = dev->caps.msix_offset;
    uint16_t ctrl = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSIX_REG_CTRL]);
    ctrl &= (uint16_t)(~(HS_COMMON_PCI_MSIX_CTRL_ENABLE | HS_COMMON_PCI_MSIX_CTRL_FUNC_MASK));
    hs_common_pci_store_le16(&dev->config[base + HS_COMMON_PCI_MSIX_REG_CTRL], ctrl);
    memset(dev->msix.table, 0, sizeof(dev->msix.table));
    hs_common_pci_msix_pba_clear(dev);
    dev->msix.flags.enabled = 0;
    dev->msix.flags.func_masked = 0;
}

static uint32_t hs_common_pci_msix_bytes_read(const uint32_t *words, uint32_t byte_offset, uint8_t width)
{
    uint32_t value = 0;
    for(uint8_t i = 0; i < width; i++)
    {
        uint32_t pos = byte_offset + i;
        uint32_t word = words[pos / 4u];
        uint32_t byte = (word >> ((pos % 4u) * 8u)) & 0xffu;
        value |= byte << (i * 8u);
    }
    return value;
}

bool hs_common_pci_msix_bar_read_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t *value, hs_common_pci_error_t *err)
{
    if(err != NULL)
    {
        *err = HS_COMMON_PCI_OK;
    }
    if(dev == NULL || dev->msix.entries == 0)
    {
        return false;
    }
    uint32_t table_bytes = hs_common_pci_msix_table_bytes(dev);
    if(bar == dev->msix.table_bar && offset >= dev->msix.table_offset &&
       offset < (uint64_t)dev->msix.table_offset + table_bytes)
    {
        if((uint64_t)width > (uint64_t)dev->msix.table_offset + table_bytes - offset)
        {
            if(value != NULL)
            {
                *value = ~0ull;
            }
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(width == 8u)
        {
            if(value != NULL)
            {
                *value = ~0ull;
            }
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(!hs_common_pci_width_valid(width))
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            return true;
        }
        uint32_t byte_off = (uint32_t)(offset - dev->msix.table_offset);
        uint32_t val = hs_common_pci_msix_bytes_read(dev->msix.table, byte_off, width);
        if(value != NULL)
        {
            *value = val;
        }
        return true;
    }
    uint32_t pba_bytes = hs_common_pci_msix_pba_bytes(dev);
    if(bar == dev->msix.pba_bar && offset >= dev->msix.pba_offset &&
       offset < (uint64_t)dev->msix.pba_offset + pba_bytes)
    {
        if((uint64_t)width > (uint64_t)dev->msix.pba_offset + pba_bytes - offset)
        {
            if(value != NULL)
            {
                *value = ~0ull;
            }
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(width == 8u)
        {
            if(value != NULL)
            {
                *value = ~0ull;
            }
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(!hs_common_pci_width_valid(width))
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            return true;
        }
        uint32_t byte_off = (uint32_t)(offset - dev->msix.pba_offset);
        uint32_t val = hs_common_pci_msix_bytes_read(dev->msix.pba, byte_off, width);
        if(value != NULL)
        {
            *value = val;
        }
        return true;
    }
    return false;
}

bool hs_common_pci_msix_bar_write_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data, hs_common_pci_error_t *err)
{
    if(err != NULL)
    {
        *err = HS_COMMON_PCI_OK;
    }
    if(dev == NULL || dev->msix.entries == 0)
    {
        return false;
    }
    uint32_t table_bytes = hs_common_pci_msix_table_bytes(dev);
    if(bar == dev->msix.table_bar && offset >= dev->msix.table_offset &&
       offset < (uint64_t)dev->msix.table_offset + table_bytes)
    {
        if((uint64_t)width > (uint64_t)dev->msix.table_offset + table_bytes - offset)
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(width == 8u)
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(!hs_common_pci_width_valid(width))
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            return true;
        }
        uint32_t byte_off = (uint32_t)(offset - dev->msix.table_offset);
        bool vector_unmasked = false;
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = byte_off + i;
            uint32_t word_index = pos / 4u;
            uint32_t byte_index = pos % 4u;
            uint8_t data_byte = (uint8_t)((data >> (i * 8u)) & 0xffu);
            if((word_index % 4u) == 3u)
            {
                if(byte_index == 0)
                {
                    uint32_t old = dev->msix.table[word_index] & 1u;
                    uint32_t new_bit = data_byte & 1u;
                    dev->msix.table[word_index] = new_bit;
                    if(old != 0 && new_bit == 0)
                    {
                        vector_unmasked = true;
                    }
                }
            }
            else
            {
                uint32_t shift = byte_index * 8u;
                uint32_t mask = 0xffu << shift;
                dev->msix.table[word_index] =
                    (dev->msix.table[word_index] & ~mask) | ((uint32_t)data_byte << shift);
            }
        }
        if(vector_unmasked && hs_common_pci_msix_enabled(dev) && !dev->msix.flags.func_masked)
        {
            hs_common_pci_msix_flush_pending_locked(dev);
        }
        return true;
    }
    uint32_t pba_bytes = hs_common_pci_msix_pba_bytes(dev);
    if(bar == dev->msix.pba_bar && offset >= dev->msix.pba_offset &&
       offset < (uint64_t)dev->msix.pba_offset + pba_bytes)
    {
        if((uint64_t)width > (uint64_t)dev->msix.pba_offset + pba_bytes - offset)
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(width == 8u)
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_NOT_SUPPORTED;
            }
            return true;
        }
        if(!hs_common_pci_width_valid(width))
        {
            if(err != NULL)
            {
                *err = HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            return true;
        }
        return true;
    }
    return false;
}
