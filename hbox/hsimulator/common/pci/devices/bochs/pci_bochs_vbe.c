/***************************************************************
 * Name:      pci_bochs_vbe.c
 * Purpose:   实现Bochs Display VBE/QEXT寄存器与模式计算
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_bochs_internal.h"
#include <string.h>

void hs_common_pci_bochs_defaults_locked(hs_common_pci_bochs_display_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    dev->xres = 640;
    dev->yres = 480;
    dev->bpp = 32;
    dev->enable = 0;
    dev->bank = 0;
    dev->virt_width = 0;
    dev->virt_height = 0;
    dev->x_offset = 0;
    dev->y_offset = 0;
    dev->flags.big_endian = 0;
}

static bool hs_common_pci_bochs_mode_equal(const hs_common_pci_bochs_display_mode_t *a,
        const hs_common_pci_bochs_display_mode_t *b)
{
    return a->width == b->width && a->height == b->height &&
           a->bpp == b->bpp && a->bytepp == b->bytepp &&
           a->stride == b->stride && a->virt_width == b->virt_width &&
           a->x_offset == b->x_offset && a->y_offset == b->y_offset &&
           a->offset == b->offset && a->size == b->size &&
           a->valid == b->valid && a->big_endian == b->big_endian;
}

void hs_common_pci_bochs_mode_update_locked(hs_common_pci_bochs_display_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_pci_bochs_display_mode_t mode;
    memset(&mode, 0, sizeof(mode));
    if((dev->enable & HS_COMMON_PCI_BOCHS_ENABLE_ENABLED) != 0)
    {
        uint32_t bytepp = 0;
        if(dev->bpp == 16)
        {
            bytepp = 2;
        }
        else if(dev->bpp == 32)
        {
            bytepp = 4;
        }
        uint32_t width = dev->xres;
        uint32_t height = dev->yres;
        if(bytepp != 0 &&
           width >= HS_COMMON_PCI_BOCHS_MIN_DIM && width <= HS_COMMON_PCI_BOCHS_MAX_XRES &&
           height >= HS_COMMON_PCI_BOCHS_MIN_DIM && height <= HS_COMMON_PCI_BOCHS_MAX_YRES)
        {
            uint32_t virt_width = (dev->virt_width > width) ? dev->virt_width : width;
            uint64_t stride64 = (uint64_t)virt_width * bytepp;
            uint64_t size64 = stride64 * height;
            uint64_t offset64 = (uint64_t)dev->x_offset * bytepp +
                                (uint64_t)dev->y_offset * stride64;
            if(stride64 <= 0xffffffffull &&
               size64 <= UINT64_MAX - offset64 &&
               offset64 + size64 <= (uint64_t)dev->vram_size)
            {
                mode.width = width;
                mode.height = height;
                mode.bpp = dev->bpp;
                mode.bytepp = bytepp;
                mode.stride = (uint32_t)stride64;
                mode.virt_width = virt_width;
                mode.x_offset = dev->x_offset;
                mode.y_offset = dev->y_offset;
                mode.offset = offset64;
                mode.size = size64;
                mode.valid = 1;
                mode.big_endian = dev->flags.big_endian ? 1u : 0u;
            }
        }
    }
    if(!hs_common_pci_bochs_mode_equal(&mode, &dev->mode))
    {
        dev->mode = mode;
        if(dev->update != NULL)
        {
            dev->update(dev->update_usr, dev, &dev->mode);
        }
    }
}

uint16_t hs_common_pci_bochs_vbe_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset)
{
    if(dev == NULL)
    {
        return 0;
    }
    switch(offset)
    {
    case HS_COMMON_PCI_BOCHS_REG_ID:
        return HS_COMMON_PCI_BOCHS_VBE_ID_VALUE;
    case HS_COMMON_PCI_BOCHS_REG_XRES:
        return dev->xres;
    case HS_COMMON_PCI_BOCHS_REG_YRES:
        return dev->yres;
    case HS_COMMON_PCI_BOCHS_REG_BPP:
        return dev->bpp;
    case HS_COMMON_PCI_BOCHS_REG_ENABLE:
        return dev->enable;
    case HS_COMMON_PCI_BOCHS_REG_BANK:
        return dev->bank;
    case HS_COMMON_PCI_BOCHS_REG_VIRT_WIDTH:
        return dev->virt_width;
    case HS_COMMON_PCI_BOCHS_REG_VIRT_HEIGHT:
        return dev->virt_height;
    case HS_COMMON_PCI_BOCHS_REG_X_OFFSET:
        return dev->x_offset;
    case HS_COMMON_PCI_BOCHS_REG_Y_OFFSET:
        return dev->y_offset;
    case HS_COMMON_PCI_BOCHS_REG_VRAM_64K:
        return (uint16_t)(dev->vram_size >> 16);
    default:
        return 0;
    }
}

void hs_common_pci_bochs_vbe_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint16_t value)
{
    if(dev == NULL)
    {
        return;
    }
    bool enabled = (dev->enable & HS_COMMON_PCI_BOCHS_ENABLE_ENABLED) != 0;
    switch(offset)
    {
    case HS_COMMON_PCI_BOCHS_REG_XRES:
        if(!enabled)
        {
            dev->xres = value;
            hs_common_pci_bochs_mode_update_locked(dev);
        }
        break;
    case HS_COMMON_PCI_BOCHS_REG_YRES:
        if(!enabled)
        {
            dev->yres = value;
            hs_common_pci_bochs_mode_update_locked(dev);
        }
        break;
    case HS_COMMON_PCI_BOCHS_REG_BPP:
        if(!enabled)
        {
            dev->bpp = value;
            hs_common_pci_bochs_mode_update_locked(dev);
        }
        break;
    case HS_COMMON_PCI_BOCHS_REG_ENABLE:
        dev->enable = (uint16_t)(value & HS_COMMON_PCI_BOCHS_ENABLE_MASK);
        hs_common_pci_bochs_mode_update_locked(dev);
        break;
    case HS_COMMON_PCI_BOCHS_REG_BANK:
        dev->bank = value;
        break;
    case HS_COMMON_PCI_BOCHS_REG_VIRT_WIDTH:
        dev->virt_width = value;
        hs_common_pci_bochs_mode_update_locked(dev);
        break;
    case HS_COMMON_PCI_BOCHS_REG_VIRT_HEIGHT:
        dev->virt_height = value;
        break;
    case HS_COMMON_PCI_BOCHS_REG_X_OFFSET:
        dev->x_offset = value;
        hs_common_pci_bochs_mode_update_locked(dev);
        break;
    case HS_COMMON_PCI_BOCHS_REG_Y_OFFSET:
        dev->y_offset = value;
        hs_common_pci_bochs_mode_update_locked(dev);
        break;
    default:
        break;
    }
}

uint32_t hs_common_pci_bochs_qext_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset)
{
    if(dev == NULL)
    {
        return 0;
    }
    if(offset == HS_COMMON_PCI_BOCHS_REG_QEXT_SIZE)
    {
        return HS_COMMON_PCI_BOCHS_QEXT_SIZE_VALUE;
    }
    if(offset == HS_COMMON_PCI_BOCHS_REG_QEXT_BYTEORDER)
    {
        return dev->flags.big_endian ? HS_COMMON_PCI_BOCHS_QEXT_BIG_ENDIAN :
               HS_COMMON_PCI_BOCHS_QEXT_LITTLE_ENDIAN;
    }
    return 0;
}

void hs_common_pci_bochs_qext_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint32_t value)
{
    if(dev == NULL)
    {
        return;
    }
    if(offset == HS_COMMON_PCI_BOCHS_REG_QEXT_BYTEORDER)
    {
        if(value == HS_COMMON_PCI_BOCHS_QEXT_BIG_ENDIAN)
        {
            dev->flags.big_endian = 1;
        }
        else if(value == HS_COMMON_PCI_BOCHS_QEXT_LITTLE_ENDIAN)
        {
            dev->flags.big_endian = 0;
        }
        else
        {
            return;
        }
        hs_common_pci_bochs_mode_update_locked(dev);
    }
}
