/***************************************************************
 * Name:      pci_config.c
 * Purpose:   实现PCI配置空间读写
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static uint32_t hs_common_pci_config_bytes_load(const uint8_t *bytes, uint8_t width)
{
    uint32_t value = 0;
    for(uint8_t i = 0; i < width; i++)
    {
        value |= ((uint32_t)bytes[i]) << (i * 8u);
    }
    return value;
}

static void hs_common_pci_config_bytes_store(uint8_t *bytes, uint32_t value, uint8_t width)
{
    for(uint8_t i = 0; i < width; i++)
    {
        bytes[i] = (uint8_t)((value >> (i * 8u)) & 0xffu);
    }
}

static bool hs_common_pci_config_access_in_range(uint32_t offset, uint8_t width,
        uint32_t start, uint32_t end)
{
    uint32_t a0 = offset;
    uint32_t a1 = offset + width;
    return (a0 < end) && (a1 > start);
}

hs_common_pci_error_t hs_common_pci_device_config_read_locked(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = 0xffffffffu;
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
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
    if(offset >= dev->config_size)
    {
        if(offset < HS_COMMON_PCI_CFG_SPACE_EXP_SIZE &&
           (uint32_t)width <= HS_COMMON_PCI_CFG_SPACE_EXP_SIZE - offset)
        {
            *value = 0;
            return HS_COMMON_PCI_OK;
        }
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if((uint32_t)width > dev->config_size - offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }

    uint8_t bytes[4] = {0, 0, 0, 0};
    for(uint8_t i = 0; i < width; i++)
    {
        bytes[i] = dev->config[offset + i];
    }

    uint32_t bar_start = HS_COMMON_PCI_REG_BAR0;
    uint32_t bar_end = dev->flags.header_type1 ? HS_COMMON_PCI_REG_PRIMARY_BUS :
                       (HS_COMMON_PCI_REG_BAR0 + HS_COMMON_PCI_BAR_MAX * 4u);
    for(uint8_t i = 0; i < width; i++)
    {
        uint32_t pos = offset + i;
        if(pos >= bar_start && pos < bar_end)
        {
            uint8_t slot = (uint8_t)((pos - bar_start) / 4u);
            uint32_t bar_value = hs_common_pci_bar_config_read_locked(dev, slot);
            uint8_t byte_index = (uint8_t)((pos - bar_start) % 4u);
            bytes[i] = (uint8_t)((bar_value >> (byte_index * 8u)) & 0xffu);
        }
    }

    uint32_t rom_reg = dev->flags.header_type1 ? HS_COMMON_PCI_REG_ROM1 : HS_COMMON_PCI_REG_ROM;
    if(hs_common_pci_config_access_in_range(offset, width, rom_reg, rom_reg + 4u))
    {
        uint32_t rom_value = hs_common_pci_bar_rom_config_read_locked(dev);
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos >= rom_reg && pos < rom_reg + 4u)
            {
                bytes[i] = (uint8_t)((rom_value >> ((pos - rom_reg) * 8u)) & 0xffu);
            }
        }
    }

    if(hs_common_pci_config_access_in_range(offset, width, HS_COMMON_PCI_REG_STATUS, HS_COMMON_PCI_REG_STATUS + 2u))
    {
        uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
        status &= (uint16_t)(~(HS_COMMON_PCI_STATUS_INTERRUPT | HS_COMMON_PCI_STATUS_CAP_LIST));
        if(dev->flags.intx_out)
        {
            status |= HS_COMMON_PCI_STATUS_INTERRUPT;
        }
        if(dev->flags.cap_list)
        {
            status |= HS_COMMON_PCI_STATUS_CAP_LIST;
        }
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos == HS_COMMON_PCI_REG_STATUS)
            {
                bytes[i] = (uint8_t)(status & 0xffu);
            }
            else if(pos == HS_COMMON_PCI_REG_STATUS + 1u)
            {
                bytes[i] = (uint8_t)((status >> 8) & 0xffu);
            }
        }
    }

    uint32_t result = hs_common_pci_config_bytes_load(bytes, width);

    for(uint8_t i = 0; i < dev->caps.caps_count; i++)
    {
        const hs_common_pci_cap_t *cap = &dev->caps.caps[i];
        if(!cap->flags.active || cap->read == NULL)
        {
            continue;
        }
        uint32_t c0 = cap->offset;
        uint32_t c1 = (uint32_t)cap->offset + cap->size;
        if(offset >= c0 && offset + (uint32_t)width <= c1)
        {
            result = cap->read(dev, offset, width, result);
        }
    }
    for(uint8_t i = 0; i < dev->caps.ext_caps_count; i++)
    {
        const hs_common_pci_ext_cap_t *cap = &dev->caps.ext_caps[i];
        if(!cap->flags.active || cap->read == NULL)
        {
            continue;
        }
        uint32_t c0 = cap->offset;
        uint32_t c1 = (uint32_t)cap->offset + cap->size;
        if(offset >= c0 && offset + (uint32_t)width <= c1)
        {
            result = cap->read(dev, offset, width, result);
        }
    }

    if(dev->ops != NULL && dev->ops->config_read != NULL)
    {
        uint32_t override_value = result;
        if(dev->ops->config_read(dev, offset, width, &override_value))
        {
            result = override_value;
        }
    }
    *value = result;
    return HS_COMMON_PCI_OK;
}

static void hs_common_pci_config_write_byte_masked(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t data)
{
    uint8_t mask = dev->wmask[offset];
    dev->config[offset] = (uint8_t)((dev->config[offset] & ~mask) | (data & mask));
}

hs_common_pci_error_t hs_common_pci_device_config_write_locked(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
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
    if(offset >= dev->config_size)
    {
        if(offset < HS_COMMON_PCI_CFG_SPACE_EXP_SIZE &&
           (uint32_t)width <= HS_COMMON_PCI_CFG_SPACE_EXP_SIZE - offset)
        {
            return HS_COMMON_PCI_OK;
        }
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if((uint32_t)width > dev->config_size - offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }

    uint8_t bytes[4] = {0, 0, 0, 0};
    hs_common_pci_config_bytes_store(bytes, data, width);
    bool consumed[4] = {false, false, false, false};

    /* Command 与 Status */
    if(hs_common_pci_config_access_in_range(offset, width, HS_COMMON_PCI_REG_COMMAND,
                                  HS_COMMON_PCI_REG_COMMAND + 4u))
    {
        uint16_t old_cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
        uint16_t new_cmd = old_cmd;
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos == HS_COMMON_PCI_REG_COMMAND)
            {
                new_cmd = (uint16_t)((new_cmd & 0xff00u) | bytes[i]);
                consumed[i] = true;
            }
            else if(pos == HS_COMMON_PCI_REG_COMMAND + 1u)
            {
                new_cmd = (uint16_t)((new_cmd & 0x00ffu) | ((uint16_t)bytes[i] << 8));
                consumed[i] = true;
            }
        }
        new_cmd &= HS_COMMON_PCI_CMD_VALID_MASK;
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND], new_cmd);

        uint16_t write_status = 0;
        bool status_touched = false;
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos == HS_COMMON_PCI_REG_STATUS)
            {
                write_status |= (uint16_t)bytes[i];
                consumed[i] = true;
                status_touched = true;
            }
            else if(pos == HS_COMMON_PCI_REG_STATUS + 1u)
            {
                write_status |= ((uint16_t)bytes[i] << 8);
                consumed[i] = true;
                status_touched = true;
            }
        }
        if(status_touched)
        {
            uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
            status &= (uint16_t)(~(write_status & HS_COMMON_PCI_STATUS_W1C_MASK));
            hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
        }
        if((old_cmd & HS_COMMON_PCI_CMD_INTX_DISABLE) !=
           (new_cmd & HS_COMMON_PCI_CMD_INTX_DISABLE))
        {
            hs_common_pci_irq_update_intx_locked(dev);
        }
        if((new_cmd & HS_COMMON_PCI_CMD_BUS_MASTER) != 0 &&
           (old_cmd & HS_COMMON_PCI_CMD_BUS_MASTER) == 0)
        {
            hs_common_pci_msi_flush_pending_locked(dev);
            hs_common_pci_msix_flush_pending_locked(dev);
        }
    }

    /* BAR 区域 */
    uint32_t bar_start = HS_COMMON_PCI_REG_BAR0;
    uint32_t bar_end = dev->flags.header_type1 ? HS_COMMON_PCI_REG_PRIMARY_BUS :
                       (HS_COMMON_PCI_REG_BAR0 + HS_COMMON_PCI_BAR_MAX * 4u);
    if(hs_common_pci_config_access_in_range(offset, width, bar_start, bar_end))
    {
        if(width == 4u && offset >= bar_start && offset < bar_end)
        {
            uint8_t slot = (uint8_t)((offset - bar_start) / 4u);
            hs_common_pci_bar_config_write_locked(dev, slot, data);
        }
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos >= bar_start && pos < bar_end)
            {
                consumed[i] = true;
            }
        }
    }

    /* Expansion ROM BAR */
    uint32_t rom_reg = dev->flags.header_type1 ? HS_COMMON_PCI_REG_ROM1 : HS_COMMON_PCI_REG_ROM;
    if(hs_common_pci_config_access_in_range(offset, width, rom_reg, rom_reg + 4u))
    {
        if(width == 4u && offset == rom_reg)
        {
            hs_common_pci_bar_rom_config_write_locked(dev, data);
        }
        for(uint8_t i = 0; i < width; i++)
        {
            uint32_t pos = offset + i;
            if(pos >= rom_reg && pos < rom_reg + 4u)
            {
                consumed[i] = true;
            }
        }
    }

    /* type1 特殊字段 */
    if(dev->flags.header_type1)
    {
        if(hs_common_pci_config_access_in_range(offset, width, HS_COMMON_PCI_REG_SEC_STATUS,
                                      HS_COMMON_PCI_REG_SEC_STATUS + 2u))
        {
            uint16_t write_status = 0;
            bool touched = false;
            for(uint8_t i = 0; i < width; i++)
            {
                uint32_t pos = offset + i;
                if(pos == HS_COMMON_PCI_REG_SEC_STATUS)
                {
                    write_status |= (uint16_t)bytes[i];
                    consumed[i] = true;
                    touched = true;
                }
                else if(pos == HS_COMMON_PCI_REG_SEC_STATUS + 1u)
                {
                    write_status |= ((uint16_t)bytes[i] << 8);
                    consumed[i] = true;
                    touched = true;
                }
            }
            if(touched)
            {
                uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_SEC_STATUS]);
                status &= (uint16_t)(~(write_status & HS_COMMON_PCI_STATUS_W1C_MASK));
                hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_SEC_STATUS], status);
            }
        }
        if(hs_common_pci_config_access_in_range(offset, width, HS_COMMON_PCI_REG_BRIDGE_CONTROL,
                                      HS_COMMON_PCI_REG_BRIDGE_CONTROL + 2u))
        {
            uint16_t write_ctl = 0;
            for(uint8_t i = 0; i < width; i++)
            {
                uint32_t pos = offset + i;
                if(pos == HS_COMMON_PCI_REG_BRIDGE_CONTROL)
                {
                    write_ctl |= (uint16_t)bytes[i];
                    consumed[i] = true;
                }
                else if(pos == HS_COMMON_PCI_REG_BRIDGE_CONTROL + 1u)
                {
                    write_ctl |= ((uint16_t)bytes[i] << 8);
                    consumed[i] = true;
                }
            }
            uint16_t ctl = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_BRIDGE_CONTROL]);
            ctl = (uint16_t)((ctl & ~HS_COMMON_PCI_BRIDGE_CTL_VALID_MASK) |
                             (write_ctl & HS_COMMON_PCI_BRIDGE_CTL_VALID_MASK));
            hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_BRIDGE_CONTROL], ctl);
        }
    }

    /* 通用可写掩码字节 */
    for(uint8_t i = 0; i < width; i++)
    {
        if(!consumed[i])
        {
            hs_common_pci_config_write_byte_masked(dev, offset + i, bytes[i]);
        }
    }

    /* Capability 写钩子 */
    for(uint8_t i = 0; i < dev->caps.caps_count; i++)
    {
        const hs_common_pci_cap_t *cap = &dev->caps.caps[i];
        if(!cap->flags.active || cap->write == NULL)
        {
            continue;
        }
        uint32_t c0 = cap->offset;
        uint32_t c1 = (uint32_t)cap->offset + cap->size;
        if(offset >= c0 && offset + (uint32_t)width <= c1)
        {
            cap->write(dev, offset, width, data);
        }
    }
    for(uint8_t i = 0; i < dev->caps.ext_caps_count; i++)
    {
        const hs_common_pci_ext_cap_t *cap = &dev->caps.ext_caps[i];
        if(!cap->flags.active || cap->write == NULL)
        {
            continue;
        }
        uint32_t c0 = cap->offset;
        uint32_t c1 = (uint32_t)cap->offset + cap->size;
        if(offset >= c0 && offset + (uint32_t)width <= c1)
        {
            cap->write(dev, offset, width, data);
        }
    }

    if(dev->ops != NULL && dev->ops->config_write != NULL)
    {
        dev->ops->config_write(dev, offset, width, data);
    }
    return HS_COMMON_PCI_OK;
}
