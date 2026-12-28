/***************************************************************
 * Name:      pci_host.c
 * Purpose:   实现PCI主机桥/Root Complex(ECAM/legacy/MMIO/INTx)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_host.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_host_lock(hs_common_pci_host_t *host)
{
    if(host != NULL && host->lock.lock != NULL)
    {
        host->lock.lock(&host->lock);
    }
}

static void hs_common_pci_host_unlock(hs_common_pci_host_t *host)
{
    if(host != NULL && host->lock.unlock != NULL)
    {
        host->lock.unlock(&host->lock);
    }
}

size_t hs_common_pci_host_get_size(void)
{
    return sizeof(hs_common_pci_host_t);
}

hs_common_pci_error_t hs_common_pci_host_init(hs_common_pci_host_t *host,
        const hs_common_pci_host_config_t *cfg)
{
    if(host == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->flags.ecam)
    {
        uint32_t last_bus = (uint32_t)cfg->ecam_start_bus + (uint32_t)cfg->ecam_bus_count;
        if(cfg->ecam_bus_count == 0 || last_bus > 256u ||
           cfg->ecam_size < (uint64_t)cfg->ecam_bus_count * 0x100000ull ||
           (cfg->ecam_base & 0xfffull) != 0 ||
           !hs_common_pci_range_valid(cfg->ecam_base, cfg->ecam_size))
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
    }
    uint16_t cfg_addr_port = HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT;
    uint16_t cfg_data_port = HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT;
    if(cfg->flags.legacy_cf8)
    {
        cfg_addr_port = (cfg->cfg_addr_port == 0) ? HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT :
                        cfg->cfg_addr_port;
        cfg_data_port = (cfg->cfg_data_port == 0) ? HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT :
                        cfg->cfg_data_port;
        if((cfg_addr_port & 3u) != 0 || (cfg_data_port & 3u) != 0 ||
           (uint32_t)cfg_addr_port + 4u > 0x10000u ||
           (uint32_t)cfg_data_port + 4u > 0x10000u)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        bool overlap = !(((uint32_t)cfg_addr_port + 4u <= (uint32_t)cfg_data_port) ||
                         ((uint32_t)cfg_data_port + 4u <= (uint32_t)cfg_addr_port));
        if(overlap)
        {
            return HS_COMMON_PCI_ERR_OVERLAP;
        }
    }
    for(uint8_t i = 0; i < HS_COMMON_PCI_HOST_WINDOWS_MAX; i++)
    {
        uint64_t size = cfg->windows[i].size;
        uint64_t base = cfg->windows[i].base;
        if(size == 0)
        {
            continue;
        }
        if((base & 3ull) != 0 || !hs_common_pci_range_valid(base, size))
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        for(uint8_t j = 0; j < i; j++)
        {
            if(cfg->windows[j].size == 0)
            {
                continue;
            }
            uint64_t b0 = cfg->windows[j].base;
            uint64_t b1 = b0 + cfg->windows[j].size;
            uint64_t a0 = base;
            uint64_t a1 = base + size;
            if(a0 < b1 && b0 < a1)
            {
                return HS_COMMON_PCI_ERR_OVERLAP;
            }
        }
    }
    memset(host, 0, sizeof(*host));
    host->lock = cfg->lock;
    for(uint8_t i = 0; i < HS_COMMON_PCI_HOST_WINDOWS_MAX; i++)
    {
        host->windows[i] = cfg->windows[i];
    }
    host->ecam_base = cfg->ecam_base;
    host->ecam_size = cfg->ecam_size;
    host->ecam_start_bus = cfg->ecam_start_bus;
    host->ecam_bus_count = cfg->ecam_bus_count;
    host->cfg_addr_port = cfg_addr_port;
    host->cfg_data_port = cfg_data_port;
    host->cfg_addr = 0;
    host->irq = cfg->irq;
    host->irq_map = cfg->irq_map;
    host->irq_usr = cfg->irq_usr;
    host->irq_levels = 0;
    host->flags.ecam = cfg->flags.ecam ? 1u : 0u;
    host->flags.legacy_cf8 = cfg->flags.legacy_cf8 ? 1u : 0u;
    hs_common_pci_error_t err = hs_common_pci_bus_init(&host->root_bus,
            cfg->root_bus_num, host);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(host, 0, sizeof(*host));
        return err;
    }
    host->root_bus.subordinate_bus = 255u;
    host->root_bus.flags.express = 1;
    host->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_host_deinit(hs_common_pci_host_t *host)
{
    if(host == NULL)
    {
        return;
    }
    uint8_t old_levels = host->irq_levels;
    hs_common_pci_host_irq_callback_t irq = host->irq;
    void *irq_usr = host->irq_usr;
    bool was_initialized = host->flags.initialized != 0;
    if(was_initialized)
    {
        host->flags.initialized = 0;
        hs_common_pci_bus_deinit(&host->root_bus);
    }
    memset(host, 0, sizeof(*host));
    if(was_initialized && irq != NULL)
    {
        for(uint8_t line = 0; line < 4u; line++)
        {
            if((old_levels & (1u << line)) != 0)
            {
                irq(irq_usr, line, false);
            }
        }
    }
}

hs_common_pci_bus_t *hs_common_pci_host_root_bus_get(hs_common_pci_host_t *host)
{
    if(host == NULL || !host->flags.initialized)
    {
        return NULL;
    }
    return &host->root_bus;
}

void hs_common_pci_host_intx_route(hs_common_pci_host_t *host,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev,
        uint8_t pin_index, bool level)
{
    if(host == NULL || !host->flags.initialized)
    {
        return;
    }
    uint8_t pin = (uint8_t)(pin_index & 3u);
    hs_common_pci_bus_t *b = bus;
    if(dev != NULL && b != NULL)
    {
        pin = (uint8_t)((HS_COMMON_PCI_DEVFN_SLOT(dev->devfn) + pin) & 3u);
        while(b->parent_bridge != NULL && b->parent_bridge->parent_bus != NULL)
        {
            hs_common_pci_bridge_t *bridge = b->parent_bridge;
            pin = (uint8_t)((HS_COMMON_PCI_DEVFN_SLOT(bridge->devfn) + pin) & 3u);
            b = bridge->parent_bus;
        }
    }
    uint8_t line = pin;
    if(host->irq_map != NULL)
    {
        uint8_t mapped = host->irq_map(host->irq_usr, bus, dev, pin_index);
        if(mapped >= 4u)
        {
            return;
        }
        line = mapped;
    }
    hs_common_pci_host_lock(host);
    if(host->flags.reset_in_progress || dev == NULL)
    {
        hs_common_pci_host_unlock(host);
        return;
    }
    int32_t idx = -1;
    for(uint32_t i = 0; i < HS_COMMON_PCI_HOST_INTX_SOURCES_MAX; i++)
    {
        if(host->intx_sources[i].active && host->intx_sources[i].dev == dev)
        {
            idx = (int32_t)i;
            break;
        }
    }
    if(level)
    {
        if(idx < 0)
        {
            for(uint32_t i = 0; i < HS_COMMON_PCI_HOST_INTX_SOURCES_MAX; i++)
            {
                if(!host->intx_sources[i].active)
                {
                    idx = (int32_t)i;
                    break;
                }
            }
        }
        if(idx < 0)
        {
            hs_common_pci_host_unlock(host);
            return;
        }
        host->intx_sources[idx].dev = dev;
        host->intx_sources[idx].line = line;
        host->intx_sources[idx].active = 1;
    }
    else if(idx >= 0)
    {
        host->intx_sources[idx].active = 0;
        host->intx_sources[idx].dev = NULL;
    }
    uint8_t old_levels = host->irq_levels;
    uint8_t new_levels = 0;
    for(uint32_t i = 0; i < HS_COMMON_PCI_HOST_INTX_SOURCES_MAX; i++)
    {
        if(host->intx_sources[i].active && host->intx_sources[i].line < 4u)
        {
            new_levels |= (uint8_t)(1u << host->intx_sources[i].line);
        }
    }
    host->irq_levels = new_levels;
    uint8_t changed = (uint8_t)(old_levels ^ new_levels);
    hs_common_pci_host_irq_callback_t irq = host->irq;
    void *irq_usr = host->irq_usr;
    hs_common_pci_host_unlock(host);
    if(irq != NULL)
    {
        for(uint8_t l = 0; l < 4u; l++)
        {
            if((changed & (uint8_t)(1u << l)) != 0)
            {
                irq(irq_usr, l, (new_levels & (uint8_t)(1u << l)) != 0);
            }
        }
    }
}

hs_common_pci_error_t hs_common_pci_host_loop(hs_common_pci_host_t *host)
{
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_bus_loop(&host->root_bus);
}

hs_common_pci_error_t hs_common_pci_host_reset(hs_common_pci_host_t *host)
{
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_host_lock(host);
    uint8_t old_levels = host->irq_levels;
    host->irq_levels = 0;
    memset(host->intx_sources, 0, sizeof(host->intx_sources));
    host->cfg_addr = 0;
    host->flags.reset_in_progress = 1;
    hs_common_pci_host_unlock(host);
    hs_common_pci_error_t err = hs_common_pci_bus_reset(&host->root_bus);
    hs_common_pci_host_lock(host);
    host->flags.reset_in_progress = 0;
    host->irq_levels = 0;
    hs_common_pci_host_irq_callback_t irq = host->irq;
    void *irq_usr = host->irq_usr;
    hs_common_pci_host_unlock(host);
    if(irq != NULL)
    {
        for(uint8_t line = 0; line < 4u; line++)
        {
            if((old_levels & (1u << line)) != 0)
            {
                irq(irq_usr, line, false);
            }
        }
    }
    return err;
}
