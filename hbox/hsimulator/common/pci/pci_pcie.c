/***************************************************************
 * Name:      pci_pcie.c
 * Purpose:   实现PCIe Capability
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_pcie.h"
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_pcie_wmask16(hs_common_pci_device_t *dev, uint32_t offset, uint16_t mask)
{
    dev->wmask[offset] = (uint8_t)(mask & 0xffu);
    dev->wmask[offset + 1u] = (uint8_t)((mask >> 8) & 0xffu);
}

hs_common_pci_error_t hs_common_pci_pcie_init(hs_common_pci_device_t *dev,
        const hs_common_pci_pcie_config_t *cfg, uint8_t *cap_offset)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->flags.attached || dev->caps.pcie_offset != 0)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    uint8_t off = 0;
    hs_common_pci_error_t err = hs_common_pci_device_cap_add(dev, HS_COMMON_PCI_CAP_ID_PCIE,
            HS_COMMON_PCI_PCIE_CAP_SIZE, &off);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    dev->caps.pcie_offset = off;
    uint16_t cap = (uint16_t)(HS_COMMON_PCI_PCIE_CAP_VERSION |
            ((uint16_t)(cfg->port_type & 0x0fu) << HS_COMMON_PCI_PCIE_CAP_TYPE_SHIFT) |
            (cfg->slot_implemented ? HS_COMMON_PCI_PCIE_CAP_SLOT_IMPL : 0u));
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_CAP], cap);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_CAP], cfg->device_cap);
    uint16_t devctl_wmask = cfg->device_ctl_wmask ? cfg->device_ctl_wmask :
                            HS_COMMON_PCI_PCIE_DEVCTL_DEFAULT_WMASK;
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_CTL],
            (uint16_t)(cfg->device_ctl & devctl_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_DEV_CTL, devctl_wmask);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_STA], 0);

    uint32_t link_cap = cfg->link_cap;
    if(link_cap == 0)
    {
        link_cap = 0x00100011u;
    }
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_CAP], link_cap);
    uint16_t link_ctl_wmask = cfg->link_ctl_wmask ? cfg->link_ctl_wmask :
                              HS_COMMON_PCI_PCIE_LNKCTL_DEFAULT_WMASK;
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_CTL],
            (uint16_t)(cfg->link_ctl & link_ctl_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_LNK_CTL, link_ctl_wmask);
    uint16_t link_status = cfg->link_status;
    if(link_status == 0)
    {
        uint16_t speed = (uint16_t)(link_cap & HS_COMMON_PCI_PCIE_LNKCAP_SPEED_MASK);
        uint16_t width = (uint16_t)((link_cap & HS_COMMON_PCI_PCIE_LNKCAP_WIDTH_MASK) >>
                                    HS_COMMON_PCI_PCIE_LNKCAP_WIDTH_SHIFT);
        link_status = (uint16_t)(speed |
                (width << HS_COMMON_PCI_PCIE_LNKSTA_WIDTH_SHIFT) |
                HS_COMMON_PCI_PCIE_LNKSTA_SLOT_CLK |
                HS_COMMON_PCI_PCIE_LNKSTA_DLL_ACTIVE);
    }
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_STA], link_status);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_SLT_CAP], cfg->slot_cap);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_SLT_CTL],
            (uint16_t)(cfg->slot_ctl & cfg->slot_ctl_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_SLT_CTL, cfg->slot_ctl_wmask);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_SLT_STA], cfg->slot_status);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_ROOT_CTL],
            (uint16_t)(cfg->root_ctl & cfg->root_ctl_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_ROOT_CTL, cfg->root_ctl_wmask);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_ROOT_CAP], cfg->root_cap);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_ROOT_STA], cfg->root_status);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_CAP2], cfg->device_cap2);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_CTL2],
            (uint16_t)(cfg->device_ctl2 & cfg->device_ctl2_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_DEV_CTL2, cfg->device_ctl2_wmask);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_DEV_STA2],
            cfg->device_status2);
    hs_common_pci_store_le32(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_CAP2], cfg->link_cap2);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_CTL2],
            (uint16_t)(cfg->link_ctl2 & cfg->link_ctl2_wmask));
    hs_common_pci_pcie_wmask16(dev, off + HS_COMMON_PCI_PCIE_REG_LNK_CTL2, cfg->link_ctl2_wmask);
    hs_common_pci_store_le16(&dev->config[off + HS_COMMON_PCI_PCIE_REG_LNK_STA2],
            cfg->link_status2);
    if(cap_offset != NULL)
    {
        *cap_offset = off;
    }
    return HS_COMMON_PCI_OK;
}
