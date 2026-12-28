/***************************************************************
 * Name:      pci_caps.c
 * Purpose:   实现PCI Capability链管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_caps.h"
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include <string.h>

static bool hs_common_pci_caps_register_allowed(const hs_common_pci_device_t *dev)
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

hs_common_pci_error_t hs_common_pci_device_cap_add(hs_common_pci_device_t *dev,
        uint8_t id, uint16_t size, uint8_t *offset)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_caps_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(size < 4u)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint64_t aligned_size = hs_common_pci_align_up((uint64_t)size, 4u);
    if(aligned_size > 0x100u)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    if(dev->caps.caps_count >= HS_COMMON_PCI_CAP_MAX)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    for(uint8_t i = 0; i < dev->caps.caps_count; i++)
    {
        if(dev->caps.caps[i].flags.active && dev->caps.caps[i].id == id &&
           id != HS_COMMON_PCI_CAP_ID_VENDOR)
        {
            return HS_COMMON_PCI_ERR_STATE;
        }
    }
    uint32_t off = 0;
    if(dev->caps.caps_count == 0)
    {
        off = 0x40u;
    }
    else
    {
        const hs_common_pci_cap_t *prev = &dev->caps.caps[dev->caps.caps_count - 1u];
        off = (uint32_t)hs_common_pci_align_up((uint64_t)prev->offset + prev->size, 4u);
    }
    if(off < 0x40u || off + aligned_size > 0x100u)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    uint8_t cap_offset = (uint8_t)off;
    memset(&dev->config[off], 0, (size_t)aligned_size);
    memset(&dev->wmask[off], 0, (size_t)aligned_size);
    dev->config[cap_offset] = id;
    dev->config[cap_offset + 1u] = 0;
    if(dev->caps.caps_count == 0)
    {
        dev->config[HS_COMMON_PCI_REG_CAP_PTR] = cap_offset;
        dev->caps.cap_head = cap_offset;
    }
    else
    {
        hs_common_pci_cap_t *prev = &dev->caps.caps[dev->caps.caps_count - 1u];
        dev->config[prev->offset + 1u] = cap_offset;
    }
    uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
    status |= HS_COMMON_PCI_STATUS_CAP_LIST;
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
    dev->flags.cap_list = 1;
    hs_common_pci_cap_t *cap = &dev->caps.caps[dev->caps.caps_count];
    memset(cap, 0, sizeof(*cap));
    cap->id = id;
    cap->offset = cap_offset;
    cap->size = (uint8_t)aligned_size;
    cap->flags.active = 1;
    dev->caps.caps_count++;
    if(offset != NULL)
    {
        *offset = cap_offset;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_device_cap_find(hs_common_pci_device_t *dev,
        uint8_t id, uint8_t *offset)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint8_t off = dev->caps.cap_head;
    for(uint8_t i = 0; i <= HS_COMMON_PCI_CAP_MAX && off != 0; i++)
    {
        if(off < 0x40u)
        {
            break;
        }
        if(dev->config[off] == id)
        {
            if(offset != NULL)
            {
                *offset = off;
            }
            return HS_COMMON_PCI_OK;
        }
        if((uint32_t)off + 1u >= dev->config_size)
        {
            break;
        }
        off = dev->config[off + 1u];
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_device_ext_cap_add(hs_common_pci_device_t *dev,
        uint16_t id, uint8_t version, uint16_t size, uint16_t *offset)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_caps_register_allowed(dev))
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->config_size != HS_COMMON_PCI_CFG_SPACE_EXP_SIZE)
    {
        return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
    }
    if(id == 0 || id == 0xffffu || size < 8u)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint64_t aligned_size = hs_common_pci_align_up((uint64_t)size, 4u);
    if(aligned_size > dev->config_size)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    if(dev->caps.ext_caps_count >= HS_COMMON_PCI_EXT_CAP_MAX)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    for(uint8_t i = 0; i < dev->caps.ext_caps_count; i++)
    {
        if(dev->caps.ext_caps[i].flags.active && dev->caps.ext_caps[i].id == id)
        {
            return HS_COMMON_PCI_ERR_STATE;
        }
    }
    uint32_t off = 0;
    if(dev->caps.ext_caps_count == 0)
    {
        off = 0x100u;
    }
    else
    {
        const hs_common_pci_ext_cap_t *prev = &dev->caps.ext_caps[dev->caps.ext_caps_count - 1u];
        off = (uint32_t)hs_common_pci_align_up((uint64_t)prev->offset + prev->size, 4u);
    }
    if(off < 0x100u || off + aligned_size > dev->config_size)
    {
        return HS_COMMON_PCI_ERR_FULL;
    }
    memset(&dev->config[off], 0, (size_t)aligned_size);
    memset(&dev->wmask[off], 0, (size_t)aligned_size);
    uint32_t header = (uint32_t)(id & 0xffffu) |
                      ((uint32_t)(version & 0x0fu) << HS_COMMON_PCI_EXT_CAP_VER_SHIFT);
    hs_common_pci_store_le32(&dev->config[off], header);
    if(dev->caps.ext_caps_count > 0)
    {
        hs_common_pci_ext_cap_t *prev = &dev->caps.ext_caps[dev->caps.ext_caps_count - 1u];
        uint32_t prev_header = hs_common_pci_load_le32(&dev->config[prev->offset]);
        prev_header &= ~HS_COMMON_PCI_EXT_CAP_NEXT_MASK;
        prev_header |= ((uint32_t)off & 0x0fffu) << HS_COMMON_PCI_EXT_CAP_NEXT_SHIFT;
        hs_common_pci_store_le32(&dev->config[prev->offset], prev_header);
    }
    hs_common_pci_ext_cap_t *cap = &dev->caps.ext_caps[dev->caps.ext_caps_count];
    memset(cap, 0, sizeof(*cap));
    cap->id = id;
    cap->offset = (uint16_t)off;
    cap->size = (uint16_t)aligned_size;
    cap->flags.active = 1;
    dev->caps.ext_caps_count++;
    if(offset != NULL)
    {
        *offset = (uint16_t)off;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_device_ext_cap_find(hs_common_pci_device_t *dev,
        uint16_t id, uint16_t *offset)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(dev->config_size != HS_COMMON_PCI_CFG_SPACE_EXP_SIZE)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    uint32_t off = 0x100u;
    for(uint8_t i = 0; i <= HS_COMMON_PCI_EXT_CAP_MAX && off >= 0x100u; i++)
    {
        if(off + 4u > dev->config_size || (off & 3u) != 0)
        {
            break;
        }
        uint32_t header = hs_common_pci_load_le32(&dev->config[off]);
        uint16_t cap_id = (uint16_t)(header & 0xffffu);
        if(cap_id == 0 || cap_id == 0xffffu)
        {
            break;
        }
        if(cap_id == id)
        {
            if(offset != NULL)
            {
                *offset = (uint16_t)off;
            }
            return HS_COMMON_PCI_OK;
        }
        uint32_t next = (header & HS_COMMON_PCI_EXT_CAP_NEXT_MASK) >>
                        HS_COMMON_PCI_EXT_CAP_NEXT_SHIFT;
        if(next == 0 || next <= off)
        {
            break;
        }
        off = next;
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_device_cap_hooks_set(hs_common_pci_device_t *dev,
        uint8_t offset, hs_common_pci_cap_read_callback_t read,
        hs_common_pci_cap_write_callback_t write)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    for(uint8_t i = 0; i < dev->caps.caps_count; i++)
    {
        if(dev->caps.caps[i].flags.active && dev->caps.caps[i].offset == offset)
        {
            dev->caps.caps[i].read = read;
            dev->caps.caps[i].write = write;
            return HS_COMMON_PCI_OK;
        }
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_device_ext_cap_hooks_set(hs_common_pci_device_t *dev,
        uint16_t offset, hs_common_pci_cap_read_callback_t read,
        hs_common_pci_cap_write_callback_t write)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    for(uint8_t i = 0; i < dev->caps.ext_caps_count; i++)
    {
        if(dev->caps.ext_caps[i].flags.active && dev->caps.ext_caps[i].offset == offset)
        {
            dev->caps.ext_caps[i].read = read;
            dev->caps.ext_caps[i].write = write;
            return HS_COMMON_PCI_OK;
        }
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}
