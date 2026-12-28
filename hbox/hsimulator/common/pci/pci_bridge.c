/***************************************************************
 * Name:      pci_bridge.c
 * Purpose:   实现PCI桥与PCIe端口设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_bridge.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_bridge_decode_windows(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL)
    {
        return;
    }
    const uint8_t *cfg = bridge->ep.dev.config;
    uint16_t mem_base_reg = hs_common_pci_load_le16(&cfg[HS_COMMON_PCI_REG_MEMORY_BASE]);
    uint16_t mem_limit_reg = hs_common_pci_load_le16(&cfg[HS_COMMON_PCI_REG_MEMORY_LIMIT]);
    uint64_t mem_base = ((uint64_t)(mem_base_reg & 0xfff0u)) << 16;
    uint64_t mem_limit = (((uint64_t)(mem_limit_reg & 0xfff0u)) << 16) | 0xfffffull;
    if(mem_base != 0 && mem_base <= mem_limit)
    {
        bridge->mem_base = mem_base;
        bridge->mem_limit = mem_limit;
    }
    else
    {
        bridge->mem_base = 1;
        bridge->mem_limit = 0;
    }
    uint16_t pref_base_reg = hs_common_pci_load_le16(&cfg[HS_COMMON_PCI_REG_PREF_MEMORY_BASE]);
    uint16_t pref_limit_reg = hs_common_pci_load_le16(&cfg[HS_COMMON_PCI_REG_PREF_MEMORY_LIMIT]);
    uint64_t pref_base = ((uint64_t)(pref_base_reg & 0xfff0u)) << 16;
    uint64_t pref_limit = (((uint64_t)(pref_limit_reg & 0xfff0u)) << 16) | 0xfffffull;
    if(pref_base != 0 && pref_base <= pref_limit)
    {
        bridge->pref_base = pref_base;
        bridge->pref_limit = pref_limit;
    }
    else
    {
        bridge->pref_base = 1;
        bridge->pref_limit = 0;
    }
    bridge->io_base = (uint16_t)(((uint16_t)cfg[HS_COMMON_PCI_REG_IO_BASE] & 0xf0u) << 8);
    bridge->io_limit = (uint16_t)((((uint16_t)cfg[HS_COMMON_PCI_REG_IO_LIMIT] & 0xf0u) << 8) |
                                  0x0fffu);
}

static void hs_common_pci_bridge_sync_bus_numbers(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL)
    {
        return;
    }
    uint8_t secondary = bridge->ep.dev.config[HS_COMMON_PCI_REG_SECONDARY_BUS];
    uint8_t subordinate = bridge->ep.dev.config[HS_COMMON_PCI_REG_SUBORDINATE_BUS];
    bridge->child_bus.bus_num = secondary;
    bridge->child_bus.subordinate_bus = subordinate;
}

static void hs_common_pci_bridge_config_write(hs_common_pci_device_t *dev, uint32_t offset,
        uint8_t width, uint32_t data)
{
    (void)data;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_bridge_t *bridge = (hs_common_pci_bridge_t *)dev->usr;
    uint32_t end = offset + width;
    if(offset < HS_COMMON_PCI_REG_SECONDARY_BUS + 2u &&
       end > HS_COMMON_PCI_REG_SECONDARY_BUS)
    {
        hs_common_pci_bridge_sync_bus_numbers(bridge);
    }
    hs_common_pci_bridge_decode_windows(bridge);
    if(offset < HS_COMMON_PCI_REG_BRIDGE_CONTROL + 2u &&
       end > HS_COMMON_PCI_REG_BRIDGE_CONTROL)
    {
        uint16_t ctl = hs_common_pci_load_le16(
                &dev->config[HS_COMMON_PCI_REG_BRIDGE_CONTROL]);
        bool sec_reset = (ctl & HS_COMMON_PCI_BRIDGE_CTL_SEC_RESET) != 0;
        if(sec_reset && !bridge->flags.secondary_reset_active)
        {
            bridge->flags.secondary_reset_active = 1;
            bridge->flags.secondary_reset_pending = 1;
        }
        else if(!sec_reset)
        {
            bridge->flags.secondary_reset_active = 0;
            bridge->flags.secondary_reset_pending = 0;
        }
    }
}

static hs_common_pci_error_t hs_common_pci_bridge_reset(hs_common_pci_device_t *dev, bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_bridge_t *bridge = (hs_common_pci_bridge_t *)dev->usr;
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_BRIDGE_CONTROL], 0);
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_SEC_STATUS], 0);
    hs_common_pci_bridge_sync_bus_numbers(bridge);
    hs_common_pci_bridge_decode_windows(bridge);
    bridge->flags.secondary_reset_active = 0;
    bridge->flags.secondary_reset_pending = 0;
    return HS_COMMON_PCI_OK;
}

static void hs_common_pci_bridge_flush(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_bridge_t *bridge = (hs_common_pci_bridge_t *)dev->usr;
    hs_common_pci_device_lock(dev);
    bool pending = (bridge->flags.secondary_reset_pending != 0);
    bridge->flags.secondary_reset_pending = 0;
    hs_common_pci_device_unlock(dev);
    if(pending)
    {
        (void)hs_common_pci_bus_reset(&bridge->child_bus);
    }
}

static const hs_common_pci_device_ops_t hs_common_pci_bridge_ops =
{
    NULL,
    NULL,
    NULL,
    hs_common_pci_bridge_config_write,
    NULL,
    NULL,
    NULL,
    hs_common_pci_bridge_reset,
    NULL,
    hs_common_pci_bridge_flush
};

size_t hs_common_pci_bridge_get_size(void)
{
    return sizeof(hs_common_pci_bridge_t);
}

hs_common_pci_error_t hs_common_pci_bridge_init(hs_common_pci_bridge_t *bridge,
        const hs_common_pci_bridge_config_t *cfg)
{
    if(bridge == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->type != HS_COMMON_PCI_BRIDGE_TYPE_PCI &&
       cfg->type != HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT &&
       cfg->type != HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM &&
       cfg->type != HS_COMMON_PCI_BRIDGE_TYPE_PCIE_DOWNSTREAM)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(bridge, 0, sizeof(*bridge));
    bool pcie = (cfg->type != HS_COMMON_PCI_BRIDGE_TYPE_PCI);
    uint8_t secondary = (cfg->secondary_bus == 0) ? 1u : cfg->secondary_bus;
    uint8_t subordinate = (cfg->subordinate_bus == 0) ? 255u : cfg->subordinate_bus;
    uint32_t config_size = cfg->config_size;
    if(config_size == 0)
    {
        config_size = pcie ? HS_COMMON_PCI_CFG_SPACE_EXP_SIZE : HS_COMMON_PCI_CFG_SPACE_SIZE;
    }
    hs_common_pci_device_config_t dcfg;
    memset(&dcfg, 0, sizeof(dcfg));
    dcfg.ops = &hs_common_pci_bridge_ops;
    dcfg.usr = bridge;
    dcfg.mem = cfg->mem;
    dcfg.lock = cfg->lock;
    dcfg.msi_send = cfg->msi_send;
    dcfg.msi_usr = cfg->msi_usr;
    dcfg.intx = cfg->intx;
    dcfg.intx_usr = cfg->intx_usr;
    dcfg.config_size = config_size;
    dcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_VENDOR_ID_DEFAULT : cfg->vendor_id;
    dcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_DEVICE_ID_BRIDGE : cfg->device_id;
    dcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    dcfg.subsystem_id = cfg->subsystem_id;
    dcfg.revision = cfg->revision;
    dcfg.prog_if = 0;
    dcfg.subclass = HS_COMMON_PCI_SUBCLASS_BRIDGE_PCI;
    dcfg.class_code = HS_COMMON_PCI_CLASS_BRIDGE;
    dcfg.header_type = HS_COMMON_PCI_HEADER_TYPE_1;
    dcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    dcfg.multifunction = 0;
    hs_common_pci_error_t err = hs_common_pci_device_init(&bridge->ep.dev, &dcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(bridge, 0, sizeof(*bridge));
        return err;
    }
    err = hs_common_pci_bus_init(&bridge->child_bus, secondary, NULL);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_device_deinit(&bridge->ep.dev);
        memset(bridge, 0, sizeof(*bridge));
        return err;
    }
    bridge->child_bus.subordinate_bus = subordinate;
    bridge->child_bus.flags.express = pcie ? 1u : 0u;
    bridge->type = cfg->type;
    bridge->flags.pcie = pcie ? 1u : 0u;
    bridge->ep.dev.config[HS_COMMON_PCI_REG_PRIMARY_BUS] = 0;
    bridge->ep.dev.config[HS_COMMON_PCI_REG_SECONDARY_BUS] = secondary;
    bridge->ep.dev.config[HS_COMMON_PCI_REG_SUBORDINATE_BUS] = subordinate;
    if(pcie)
    {
        hs_common_pci_pcie_config_t pcie_cfg = cfg->pcie_cfg;
        if(cfg->type == HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT)
        {
            pcie_cfg.port_type = HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT;
        }
        else if(cfg->type == HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM)
        {
            pcie_cfg.port_type = HS_COMMON_PCI_PCIE_TYPE_UPSTREAM_PORT;
        }
        else
        {
            pcie_cfg.port_type = HS_COMMON_PCI_PCIE_TYPE_DOWNSTREAM_PORT;
        }
        err = hs_common_pci_pcie_init(&bridge->ep.dev, &pcie_cfg, NULL);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_bus_deinit(&bridge->child_bus);
            hs_common_pci_device_deinit(&bridge->ep.dev);
            memset(bridge, 0, sizeof(*bridge));
            return err;
        }
    }
    hs_common_pci_bridge_sync_bus_numbers(bridge);
    hs_common_pci_bridge_decode_windows(bridge);
    bridge->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_bridge_deinit(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL)
    {
        return;
    }
    if(bridge->flags.initialized)
    {
        if(bridge->flags.attached)
        {
            hs_common_pci_bridge_detach(bridge);
        }
        hs_common_pci_bus_deinit(&bridge->child_bus);
        hs_common_pci_device_deinit(&bridge->ep.dev);
    }
    memset(bridge, 0, sizeof(*bridge));
}

hs_common_pci_error_t hs_common_pci_bridge_loop(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bridge->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_device_loop(&bridge->ep.dev);
}

hs_common_pci_error_t hs_common_pci_bridge_attach(hs_common_pci_bridge_t *bridge,
        hs_common_pci_bus_t *parent_bus, uint8_t devfn)
{
    if(bridge == NULL || parent_bus == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bridge->flags.initialized || !parent_bus->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(bridge->flags.attached)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_error_t err = hs_common_pci_bus_add_device(parent_bus, devfn,
            &bridge->ep.dev);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    bridge->parent_bus = parent_bus;
    bridge->devfn = devfn;
    bridge->flags.attached = 1;
    bridge->ep.dev.config[HS_COMMON_PCI_REG_PRIMARY_BUS] = parent_bus->bus_num;
    hs_common_pci_bridge_sync_bus_numbers(bridge);
    err = hs_common_pci_bus_add_child(parent_bus, &bridge->child_bus, bridge);
    if(err != HS_COMMON_PCI_OK)
    {
        hs_common_pci_bus_remove_device(parent_bus, devfn);
        bridge->ep.dev.config[HS_COMMON_PCI_REG_PRIMARY_BUS] = 0;
        bridge->parent_bus = NULL;
        bridge->devfn = 0;
        bridge->flags.attached = 0;
        return err;
    }
    bridge->flags.child_linked = 1;
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_bridge_detach(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!bridge->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!bridge->flags.attached)
    {
        return HS_COMMON_PCI_OK;
    }
    if(bridge->flags.child_linked && bridge->parent_bus != NULL)
    {
        hs_common_pci_bus_remove_child(bridge->parent_bus, &bridge->child_bus);
        bridge->flags.child_linked = 0;
    }
    if(bridge->parent_bus != NULL)
    {
        hs_common_pci_bus_remove_device(bridge->parent_bus, bridge->devfn);
    }
    bridge->ep.dev.config[HS_COMMON_PCI_REG_PRIMARY_BUS] = 0;
    bridge->parent_bus = NULL;
    bridge->devfn = 0;
    bridge->flags.attached = 0;
    return HS_COMMON_PCI_OK;
}

hs_common_pci_bus_t *hs_common_pci_bridge_child_bus_get(hs_common_pci_bridge_t *bridge)
{
    if(bridge == NULL || !bridge->flags.initialized)
    {
        return NULL;
    }
    return &bridge->child_bus;
}
