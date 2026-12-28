/***************************************************************
 * Name:      pci_bochs_display.c
 * Purpose:   实现Bochs Display设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_bochs_display.h"
#include "pci_bochs_internal.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static bool hs_common_pci_bochs_vbe_valid(uint64_t offset, uint8_t width)
{
    return offset >= HS_COMMON_PCI_BOCHS_REG_VBE_BASE &&
           offset < HS_COMMON_PCI_BOCHS_REG_VBE_END &&
           width == 2u && (offset & 1u) == 0;
}

static bool hs_common_pci_bochs_qext_valid(uint64_t offset, uint8_t width)
{
    return (offset == HS_COMMON_PCI_BOCHS_REG_QEXT_SIZE ||
            offset == HS_COMMON_PCI_BOCHS_REG_QEXT_BYTEORDER) &&
           width == 4u;
}

static hs_common_pci_error_t hs_common_pci_bochs_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_bochs_display_t *disp = (hs_common_pci_bochs_display_t *)dev->usr;
    hs_common_pci_error_t err = hs_common_pci_bar_add(dev, 0, (uint64_t)disp->vram_size,
            HS_COMMON_PCI_BAR_F_PREFETCH);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    err = hs_common_pci_bar_add(dev, 2, HS_COMMON_PCI_BOCHS_BAR2_SIZE, 0);
    return err;
}

static bool hs_common_pci_bochs_ops_bar_access_valid(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return false;
    }
    hs_common_pci_bochs_display_t *disp = (hs_common_pci_bochs_display_t *)dev->usr;
    if(bar == 0)
    {
        return hs_common_pci_mmio_width_valid(width) &&
               offset < (uint64_t)disp->vram_size &&
               (uint64_t)width <= (uint64_t)disp->vram_size - offset;
    }
    if(bar == 2)
    {
        if(offset >= HS_COMMON_PCI_BOCHS_BAR2_SIZE ||
           (uint64_t)width > (uint64_t)HS_COMMON_PCI_BOCHS_BAR2_SIZE - offset)
        {
            return false;
        }
        if(offset >= HS_COMMON_PCI_BOCHS_REG_VBE_BASE &&
           offset < HS_COMMON_PCI_BOCHS_REG_VBE_END)
        {
            return hs_common_pci_bochs_vbe_valid(offset, width);
        }
        if(offset >= HS_COMMON_PCI_BOCHS_REG_QEXT_BASE &&
           offset < HS_COMMON_PCI_BOCHS_REG_QEXT_END)
        {
            return hs_common_pci_bochs_qext_valid(offset, width);
        }
        return width == 1u || width == 2u || width == 4u;
    }
    return false;
}

static uint64_t hs_common_pci_bochs_ops_bar_read(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_bochs_display_t *disp = (hs_common_pci_bochs_display_t *)dev->usr;
    if(bar == 0)
    {
        uint64_t value = 0;
        for(uint8_t i = 0; i < width; i++)
        {
            value |= ((uint64_t)disp->vram[offset + i]) << (i * 8u);
        }
        return value;
    }
    if(bar == 2)
    {
        if(hs_common_pci_bochs_vbe_valid(offset, width))
        {
            return hs_common_pci_bochs_vbe_read_locked(disp, (uint32_t)offset);
        }
        if(hs_common_pci_bochs_qext_valid(offset, width))
        {
            return hs_common_pci_bochs_qext_read_locked(disp, (uint32_t)offset);
        }
        return 0;
    }
    return 0;
}

static void hs_common_pci_bochs_ops_bar_write(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_bochs_display_t *disp = (hs_common_pci_bochs_display_t *)dev->usr;
    if(bar == 0)
    {
        for(uint8_t i = 0; i < width; i++)
        {
            disp->vram[offset + i] = (uint8_t)((data >> (i * 8u)) & 0xffu);
        }
        return;
    }
    if(bar == 2)
    {
        if(hs_common_pci_bochs_vbe_valid(offset, width))
        {
            hs_common_pci_bochs_vbe_write_locked(disp, (uint32_t)offset, (uint16_t)data);
        }
        else if(hs_common_pci_bochs_qext_valid(offset, width))
        {
            hs_common_pci_bochs_qext_write_locked(disp, (uint32_t)offset, (uint32_t)data);
        }
    }
}

static hs_common_pci_error_t hs_common_pci_bochs_ops_reset(hs_common_pci_device_t *dev, bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_bochs_display_t *disp = (hs_common_pci_bochs_display_t *)dev->usr;
    hs_common_pci_bochs_defaults_locked(disp);
    hs_common_pci_bochs_mode_update_locked(disp);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_bochs_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_common_pci_bochs_ops =
{
    hs_common_pci_bochs_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_bochs_ops_bar_read,
    hs_common_pci_bochs_ops_bar_write,
    hs_common_pci_bochs_ops_bar_access_valid,
    hs_common_pci_bochs_ops_reset,
    hs_common_pci_bochs_ops_loop,
    NULL
};

size_t hs_common_pci_bochs_display_get_size(void)
{
    return sizeof(hs_common_pci_bochs_display_t);
}

hs_common_pci_error_t hs_common_pci_bochs_display_init(
        hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->vram == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_power_of_two((uint64_t)cfg->vram_size) ||
       cfg->vram_size < HS_COMMON_PCI_BOCHS_VRAM_SIZE_MIN ||
       cfg->vram_size > HS_COMMON_PCI_BOCHS_VRAM_SIZE_MAX)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->vram = cfg->vram;
    dev->vram_size = cfg->vram_size;
    dev->update = cfg->update;
    dev->update_usr = cfg->update_usr;
    hs_common_pci_bochs_defaults_locked(dev);
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_bochs_ops;
    epcfg.usr = dev;
    epcfg.lock = cfg->lock;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_BOCHS_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_BOCHS_DEVICE_ID : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_BOCHS_REVISION : cfg->revision;
    epcfg.prog_if = 0;
    epcfg.subclass = 0x80;
    epcfg.class_code = 0x03;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_bochs_display_deinit(hs_common_pci_bochs_display_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_bochs_display_loop(
        hs_common_pci_bochs_display_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_endpoint_loop(&dev->ep);
}

hs_common_pci_device_t *hs_common_pci_bochs_display_device_get(
        hs_common_pci_bochs_display_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}

hs_common_pci_error_t hs_common_pci_bochs_display_mode_get(
        hs_common_pci_bochs_display_t *dev,
        hs_common_pci_bochs_display_mode_t *mode)
{
    if(dev == NULL || mode == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_device_lock(&dev->ep.dev);
    *mode = dev->mode;
    hs_common_pci_device_unlock(&dev->ep.dev);
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bochs_display_vram_get(
        hs_common_pci_bochs_display_t *dev,
        const uint8_t **vram, size_t *size)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_device_lock(&dev->ep.dev);
    if(vram != NULL)
    {
        *vram = dev->vram;
    }
    if(size != NULL)
    {
        *size = dev->vram_size;
    }
    hs_common_pci_device_unlock(&dev->ep.dev);
    return HS_COMMON_PCI_OK;
}
