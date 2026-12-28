/***************************************************************
 * Name:      pci_msi.c
 * Purpose:   实现PCI MSI Capability与消息中断
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_msi.h"
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_msi_cap_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data);

static uint8_t hs_common_pci_msi_log2(uint8_t value)
{
    uint8_t log = 0;
    uint8_t v = value;
    while(v > 1u)
    {
        v >>= 1;
        log++;
    }
    return log;
}

static void hs_common_pci_msi_sync_pending_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msi_offset == 0 || !dev->caps.msi_maskable)
    {
        return;
    }
    hs_common_pci_store_le32(
            &dev->config[dev->caps.msi_offset + HS_COMMON_PCI_MSI_REG_PENDING],
            dev->caps.msi_pending);
}

static void hs_common_pci_msi_set_pending_locked(hs_common_pci_device_t *dev, uint32_t vector)
{
    if(dev == NULL || vector >= 32u)
    {
        return;
    }
    dev->caps.msi_pending |= (1u << vector);
    hs_common_pci_msi_sync_pending_locked(dev);
}

static void hs_common_pci_msi_clear_pending_locked(hs_common_pci_device_t *dev, uint32_t vector)
{
    if(dev == NULL || vector >= 32u)
    {
        return;
    }
    dev->caps.msi_pending &= ~(1u << vector);
    hs_common_pci_msi_sync_pending_locked(dev);
}

static bool hs_common_pci_msi_emit_locked(hs_common_pci_device_t *dev, uint32_t vector)
{
    if(dev == NULL || dev->caps.msi_offset == 0)
    {
        return false;
    }
    uint32_t base = dev->caps.msi_offset;
    uint16_t ctrl = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_CTRL]);
    uint32_t mme = (ctrl >> HS_COMMON_PCI_MSI_CTRL_MME_SHIFT) &
                   (HS_COMMON_PCI_MSI_CTRL_MME_MASK >> HS_COMMON_PCI_MSI_CTRL_MME_SHIFT);
    uint32_t addr_lo = hs_common_pci_load_le32(&dev->config[base + HS_COMMON_PCI_MSI_REG_ADDR_LO]);
    uint32_t addr_hi = hs_common_pci_load_le32(&dev->config[base + HS_COMMON_PCI_MSI_REG_ADDR_HI]);
    uint64_t addr = (uint64_t)addr_lo | ((uint64_t)addr_hi << 32);
    uint32_t data = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_DATA]);
    if(mme > 0)
    {
        uint32_t mask = (1u << mme) - 1u;
        data = (data & ~mask) | (vector & mask);
    }
    if(dev->msi_send != NULL)
    {
        return dev->msi_send(dev->msi_usr, dev, addr, data);
    }
    return hs_common_pci_guest_mem_write_u32(&dev->mem, addr, data) == HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_msi_init(hs_common_pci_device_t *dev,
        const hs_common_pci_msi_config_t *cfg, uint8_t *cap_offset)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->flags.attached || dev->caps.msi_offset != 0)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    uint8_t vectors = cfg->vector_count;
    if(vectors == 0 || vectors == 1)
    {
        vectors = 1;
    }
    else if(!hs_common_pci_power_of_two(vectors) || vectors > 32u)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint8_t mmc = hs_common_pci_msi_log2(vectors);
    uint16_t cap_size = cfg->maskable ? 0x18u : 0x10u;
    uint8_t off = 0;
    hs_common_pci_error_t err = hs_common_pci_device_cap_add(dev, HS_COMMON_PCI_CAP_ID_MSI,
            cap_size, &off);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    dev->caps.msi_offset = off;
    dev->caps.msi_vectors = vectors;
    dev->caps.msi_maskable = cfg->maskable ? 1u : 0u;
    dev->caps.msi_enabled = 0;
    dev->caps.msi_pending = 0;
    uint16_t ctrl = (uint16_t)(((uint16_t)mmc << HS_COMMON_PCI_MSI_CTRL_MMC_SHIFT) |
            HS_COMMON_PCI_MSI_CTRL_64BIT |
            (cfg->maskable ? HS_COMMON_PCI_MSI_CTRL_MASKABLE : 0u));
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_MSI_REG_CTRL], ctrl);
    dev->wmask[off + HS_COMMON_PCI_MSI_REG_CTRL] = 0x01u;
    dev->wmask[off + HS_COMMON_PCI_MSI_REG_CTRL + 1u] = 0x07u;
    for(uint32_t i = 0; i < 4u; i++)
    {
        dev->wmask[off + HS_COMMON_PCI_MSI_REG_ADDR_LO + i] = 0xffu;
        dev->wmask[off + HS_COMMON_PCI_MSI_REG_ADDR_HI + i] = 0xffu;
    }
    dev->wmask[off + HS_COMMON_PCI_MSI_REG_DATA] = 0xffu;
    dev->wmask[off + HS_COMMON_PCI_MSI_REG_DATA + 1u] = 0xffu;
    if(cfg->maskable)
    {
        for(uint32_t i = 0; i < 4u; i++)
        {
            dev->wmask[off + HS_COMMON_PCI_MSI_REG_MASK + i] = 0xffu;
        }
    }
    err = hs_common_pci_device_cap_hooks_set(dev, off, NULL, hs_common_pci_msi_cap_write);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    if(cap_offset != NULL)
    {
        *cap_offset = off;
    }
    return HS_COMMON_PCI_OK;
}

bool hs_common_pci_msi_enabled(const hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msi_offset == 0)
    {
        return false;
    }
    uint16_t ctrl = hs_common_pci_load_le16(
            &dev->config[dev->caps.msi_offset + HS_COMMON_PCI_MSI_REG_CTRL]);
    return (ctrl & HS_COMMON_PCI_MSI_CTRL_ENABLE) != 0;
}

static void hs_common_pci_msi_cap_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data)
{
    (void)data;
    if(dev == NULL || dev->caps.msi_offset == 0)
    {
        return;
    }
    uint32_t base = dev->caps.msi_offset;
    uint32_t end = offset + width;
    bool ctrl_touched = (offset < base + HS_COMMON_PCI_MSI_REG_CTRL + 2u) &&
                        (end > base + HS_COMMON_PCI_MSI_REG_CTRL);
    bool mask_touched = dev->caps.msi_maskable &&
                        (offset < base + HS_COMMON_PCI_MSI_REG_MASK + 4u) &&
                        (end > base + HS_COMMON_PCI_MSI_REG_MASK);
    if(ctrl_touched)
    {
        uint16_t ctrl = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_CTRL]);
        uint8_t mmc = (uint8_t)((ctrl & HS_COMMON_PCI_MSI_CTRL_MMC_MASK) >>
                                HS_COMMON_PCI_MSI_CTRL_MMC_SHIFT);
        uint8_t mme = (uint8_t)((ctrl & HS_COMMON_PCI_MSI_CTRL_MME_MASK) >>
                                HS_COMMON_PCI_MSI_CTRL_MME_SHIFT);
        if(mme > mmc)
        {
            mme = mmc;
            ctrl = (uint16_t)((ctrl & ~HS_COMMON_PCI_MSI_CTRL_MME_MASK) |
                              ((uint16_t)mme << HS_COMMON_PCI_MSI_CTRL_MME_SHIFT));
            hs_common_pci_store_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_CTRL], ctrl);
        }
        bool enabled = (ctrl & HS_COMMON_PCI_MSI_CTRL_ENABLE) != 0;
        if(!enabled)
        {
            dev->caps.msi_pending = 0;
            hs_common_pci_msi_sync_pending_locked(dev);
        }
        dev->caps.msi_enabled = enabled ? 1u : 0u;
        if(enabled)
        {
            hs_common_pci_msi_flush_pending_locked(dev);
        }
        hs_common_pci_irq_update_intx_locked(dev);
    }
    else if(mask_touched)
    {
        if(dev->caps.msi_enabled)
        {
            hs_common_pci_msi_flush_pending_locked(dev);
        }
    }
}

hs_common_pci_error_t hs_common_pci_msi_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(dev->caps.msi_offset == 0 || !hs_common_pci_msi_enabled(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(vector >= dev->caps.msi_vectors)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!level)
    {
        hs_common_pci_msi_clear_pending_locked(dev, vector);
        return HS_COMMON_PCI_OK;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    bool bus_master = (cmd & HS_COMMON_PCI_CMD_BUS_MASTER) != 0;
    bool masked = false;
    if(dev->caps.msi_maskable)
    {
        uint32_t mask = hs_common_pci_load_le32(
                &dev->config[dev->caps.msi_offset + HS_COMMON_PCI_MSI_REG_MASK]);
        masked = (mask & (1u << vector)) != 0;
    }
    if(!bus_master || masked)
    {
        hs_common_pci_msi_set_pending_locked(dev, vector);
        return HS_COMMON_PCI_OK;
    }
    if(!hs_common_pci_msi_emit_locked(dev, vector))
    {
        hs_common_pci_msi_set_pending_locked(dev, vector);
        return HS_COMMON_PCI_ERR_IO;
    }
    hs_common_pci_msi_clear_pending_locked(dev, vector);
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_msi_flush_pending_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msi_offset == 0 || !hs_common_pci_msi_enabled(dev))
    {
        return;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    if((cmd & HS_COMMON_PCI_CMD_BUS_MASTER) == 0)
    {
        return;
    }
    uint32_t mask = 0;
    if(dev->caps.msi_maskable)
    {
        mask = hs_common_pci_load_le32(
                &dev->config[dev->caps.msi_offset + HS_COMMON_PCI_MSI_REG_MASK]);
    }
    for(uint32_t v = 0; v < dev->caps.msi_vectors; v++)
    {
        uint32_t bit = (1u << v);
        if((dev->caps.msi_pending & bit) == 0)
        {
            continue;
        }
        if((mask & bit) != 0)
        {
            continue;
        }
        if(!hs_common_pci_msi_emit_locked(dev, v))
        {
            break;
        }
        dev->caps.msi_pending &= ~bit;
    }
    hs_common_pci_msi_sync_pending_locked(dev);
}

void hs_common_pci_msi_reset_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->caps.msi_offset == 0)
    {
        return;
    }
    uint32_t base = dev->caps.msi_offset;
    uint16_t ctrl = hs_common_pci_load_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_CTRL]);
    ctrl &= (uint16_t)(~(HS_COMMON_PCI_MSI_CTRL_ENABLE | HS_COMMON_PCI_MSI_CTRL_MME_MASK));
    hs_common_pci_store_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_CTRL], ctrl);
    hs_common_pci_store_le32(&dev->config[base + HS_COMMON_PCI_MSI_REG_ADDR_LO], 0);
    hs_common_pci_store_le32(&dev->config[base + HS_COMMON_PCI_MSI_REG_ADDR_HI], 0);
    hs_common_pci_store_le16(&dev->config[base + HS_COMMON_PCI_MSI_REG_DATA], 0);
    if(dev->caps.msi_maskable)
    {
        hs_common_pci_store_le32(&dev->config[base + HS_COMMON_PCI_MSI_REG_MASK], 0);
    }
    dev->caps.msi_enabled = 0;
    dev->caps.msi_pending = 0;
    hs_common_pci_msi_sync_pending_locked(dev);
}
