/***************************************************************
 * Name:      pci_irq.c
 * Purpose:   实现PCI统一中断分发(MSI-X/MSI/INTx)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_device.h"
#include "pci_msi.h"
#include "pci_msix.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"

void hs_common_pci_irq_update_intx_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    uint16_t cmd = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND]);
    bool vector_mode = hs_common_pci_msi_enabled(dev) ||
                       hs_common_pci_msix_enabled(dev);
    bool new_out = (dev->flags.intx_raw != 0) &&
                   (dev->interrupt_pin != 0) &&
                   ((cmd & HS_COMMON_PCI_CMD_INTX_DISABLE) == 0) &&
                   !vector_mode;
    uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
    if(new_out)
    {
        status |= HS_COMMON_PCI_STATUS_INTERRUPT;
    }
    else
    {
        status &= (uint16_t)(~HS_COMMON_PCI_STATUS_INTERRUPT);
    }
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
    if((dev->flags.intx_out != 0) != new_out)
    {
        dev->flags.intx_out = new_out ? 1u : 0u;
        dev->flags.intx_notify_pending = 1;
    }
}

hs_common_pci_error_t hs_common_pci_irq_set_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(vector == 0)
    {
        dev->flags.intx_raw = level ? 1u : 0u;
    }
    if(dev->caps.msix_offset != 0 && hs_common_pci_msix_enabled(dev))
    {
        if(vector == 0)
        {
            hs_common_pci_irq_update_intx_locked(dev);
        }
        return hs_common_pci_msix_send_vector_locked(dev, vector, level);
    }
    if(dev->caps.msi_offset != 0 && hs_common_pci_msi_enabled(dev))
    {
        if(vector == 0)
        {
            hs_common_pci_irq_update_intx_locked(dev);
        }
        return hs_common_pci_msi_send_vector_locked(dev, vector, level);
    }
    hs_common_pci_irq_update_intx_locked(dev);
    return HS_COMMON_PCI_OK;
}
