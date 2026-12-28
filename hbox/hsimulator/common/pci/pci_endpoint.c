/***************************************************************
 * Name:      pci_endpoint.c
 * Purpose:   实现PCI端点封装
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_endpoint.h"
#include "pci_regs.h"
#include "pci_pcie.h"
#include <string.h>

size_t hs_common_pci_endpoint_get_size(void)
{
    return sizeof(hs_common_pci_endpoint_t);
}

hs_common_pci_error_t hs_common_pci_endpoint_init(hs_common_pci_endpoint_t *ep,
        const hs_common_pci_endpoint_config_t *cfg)
{
    if(ep == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(ep, 0, sizeof(*ep));
    hs_common_pci_device_config_t dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.ops = cfg->ops;
    dcfg.usr = cfg->usr;
    dcfg.mem = cfg->mem;
    dcfg.lock = cfg->lock;
    dcfg.msi_send = cfg->msi_send;
    dcfg.msi_usr = cfg->msi_usr;
    dcfg.intx = cfg->intx;
    dcfg.intx_usr = cfg->intx_usr;
    dcfg.config_size = (cfg->config_size == 0) ? HS_COMMON_PCI_CFG_SPACE_SIZE : cfg->config_size;
    dcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_VENDOR_ID_DEFAULT : cfg->vendor_id;
    dcfg.device_id = cfg->device_id;
    dcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    dcfg.subsystem_id = cfg->subsystem_id;
    dcfg.revision = cfg->revision;
    dcfg.prog_if = cfg->prog_if;
    dcfg.subclass = cfg->subclass;
    dcfg.class_code = cfg->class_code;
    dcfg.header_type = HS_COMMON_PCI_HEADER_TYPE_0;
    dcfg.interrupt_pin = (cfg->interrupt_pin == 0) ? HS_COMMON_PCI_INTERRUPT_PIN_INTA :
                         cfg->interrupt_pin;
    dcfg.multifunction = 0;
    hs_common_pci_error_t err = hs_common_pci_device_init(&ep->dev, &dcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    if(cfg->pcie && cfg->pcie_cfg != NULL)
    {
        err = hs_common_pci_pcie_init(&ep->dev, cfg->pcie_cfg, NULL);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_device_deinit(&ep->dev);
            return err;
        }
    }
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_endpoint_deinit(hs_common_pci_endpoint_t *ep)
{
    if(ep == NULL)
    {
        return;
    }
    hs_common_pci_device_deinit(&ep->dev);
}

hs_common_pci_error_t hs_common_pci_endpoint_loop(hs_common_pci_endpoint_t *ep)
{
    if(ep == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_device_loop(&ep->dev);
}

hs_common_pci_device_t *hs_common_pci_endpoint_device_get(hs_common_pci_endpoint_t *ep)
{
    if(ep == NULL)
    {
        return NULL;
    }
    return &ep->dev;
}
