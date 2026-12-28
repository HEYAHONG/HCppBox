/***************************************************************
 * Name:      pci_host_access.c
 * Purpose:   实现PCI主机桥ECAM/legacy/MMIO访问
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

static void hs_common_pci_host_access_lock(hs_common_pci_host_t *host)
{
    if(host != NULL && host->lock.lock != NULL)
    {
        host->lock.lock(&host->lock);
    }
}

static void hs_common_pci_host_access_unlock(hs_common_pci_host_t *host)
{
    if(host != NULL && host->lock.unlock != NULL)
    {
        host->lock.unlock(&host->lock);
    }
}

hs_common_pci_error_t hs_common_pci_host_ecam_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = 0xffffffffu;
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!host->flags.ecam || host->ecam_size == 0)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!hs_common_pci_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    if(addr < host->ecam_base || (addr - host->ecam_base) >= host->ecam_size)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint64_t rel = addr - host->ecam_base;
    uint32_t bus = (uint32_t)host->ecam_start_bus + (uint32_t)(rel >> 20);
    if(bus >= (uint32_t)host->ecam_start_bus + host->ecam_bus_count || bus > 255u)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint8_t devfn = (uint8_t)((rel >> 12) & 0xffu);
    uint32_t reg = (uint32_t)(rel & 0xfffu);
    if((reg & (uint32_t)(width - 1u)) != 0)
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    hs_common_pci_error_t err = hs_common_pci_bus_config_read(&host->root_bus,
            (uint8_t)bus, devfn, reg, width, value);
    if(err != HS_COMMON_PCI_OK)
    {
        *value = 0xffffffffu;
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_host_ecam_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t data)
{
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!host->flags.ecam || host->ecam_size == 0)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!hs_common_pci_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    if(addr < host->ecam_base || (addr - host->ecam_base) >= host->ecam_size)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint64_t rel = addr - host->ecam_base;
    uint32_t bus = (uint32_t)host->ecam_start_bus + (uint32_t)(rel >> 20);
    if(bus >= (uint32_t)host->ecam_start_bus + host->ecam_bus_count || bus > 255u)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint8_t devfn = (uint8_t)((rel >> 12) & 0xffu);
    uint32_t reg = (uint32_t)(rel & 0xfffu);
    if((reg & (uint32_t)(width - 1u)) != 0)
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    return hs_common_pci_bus_config_write(&host->root_bus, (uint8_t)bus, devfn,
            reg, width, data);
}

hs_common_pci_error_t hs_common_pci_host_legacy_io_read(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = 0xffffffffu;
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!host->flags.legacy_cf8)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    uint32_t p = port;
    uint32_t addr_port = host->cfg_addr_port;
    uint32_t data_port = host->cfg_data_port;
    if(p >= addr_port && p < addr_port + 4u)
    {
        if(p != addr_port || width != 4u)
        {
            *value = 0;
            return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
        }
        hs_common_pci_host_access_lock(host);
        *value = host->cfg_addr;
        hs_common_pci_host_access_unlock(host);
        return HS_COMMON_PCI_OK;
    }
    if(p >= data_port && p < data_port + 4u)
    {
        if(!hs_common_pci_width_valid(width))
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        uint32_t off = p - data_port;
        if((off & (uint32_t)(width - 1u)) != 0)
        {
            return HS_COMMON_PCI_ERR_ALIGN;
        }
        if(off + width > 4u)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        hs_common_pci_host_access_lock(host);
        uint32_t cfg_addr = host->cfg_addr;
        hs_common_pci_host_access_unlock(host);
        if((cfg_addr & 0x80000000u) == 0)
        {
            return HS_COMMON_PCI_OK;
        }
        uint8_t bus = (uint8_t)((cfg_addr >> 16) & 0xffu);
        uint8_t dev = (uint8_t)((cfg_addr >> 11) & 0x1fu);
        uint8_t fn = (uint8_t)((cfg_addr >> 8) & 0x07u);
        uint8_t devfn = HS_COMMON_PCI_DEVFN(dev, fn);
        uint32_t reg = (cfg_addr & 0xfcu) + off;
        hs_common_pci_error_t err = hs_common_pci_bus_config_read(&host->root_bus,
                bus, devfn, reg, width, value);
        if(err != HS_COMMON_PCI_OK)
        {
            *value = 0xffffffffu;
        }
        return err;
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_host_legacy_io_write(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t data)
{
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!host->flags.legacy_cf8)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    uint32_t p = port;
    uint32_t addr_port = host->cfg_addr_port;
    uint32_t data_port = host->cfg_data_port;
    if(p >= addr_port && p < addr_port + 4u)
    {
        if(p != addr_port || width != 4u)
        {
            return HS_COMMON_PCI_ERR_NOT_SUPPORTED;
        }
        hs_common_pci_host_access_lock(host);
        host->cfg_addr = data & 0x80fffffcu;
        hs_common_pci_host_access_unlock(host);
        return HS_COMMON_PCI_OK;
    }
    if(p >= data_port && p < data_port + 4u)
    {
        if(!hs_common_pci_width_valid(width))
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        uint32_t off = p - data_port;
        if((off & (uint32_t)(width - 1u)) != 0)
        {
            return HS_COMMON_PCI_ERR_ALIGN;
        }
        if(off + width > 4u)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        hs_common_pci_host_access_lock(host);
        uint32_t cfg_addr = host->cfg_addr;
        hs_common_pci_host_access_unlock(host);
        if((cfg_addr & 0x80000000u) == 0)
        {
            return HS_COMMON_PCI_OK;
        }
        uint8_t bus = (uint8_t)((cfg_addr >> 16) & 0xffu);
        uint8_t dev = (uint8_t)((cfg_addr >> 11) & 0x1fu);
        uint8_t fn = (uint8_t)((cfg_addr >> 8) & 0x07u);
        uint8_t devfn = HS_COMMON_PCI_DEVFN(dev, fn);
        uint32_t reg = (cfg_addr & 0xfcu) + off;
        return hs_common_pci_bus_config_write(&host->root_bus, bus, devfn,
                reg, width, data);
    }
    return HS_COMMON_PCI_ERR_NOT_FOUND;
}

hs_common_pci_error_t hs_common_pci_host_mmio_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t *value)
{
    if(value == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    *value = ~0ull;
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    bool matched = false;
    for(uint8_t i = 0; i < HS_COMMON_PCI_HOST_WINDOWS_MAX; i++)
    {
        uint64_t base = host->windows[i].base;
        uint64_t size = host->windows[i].size;
        if(size != 0 && (uint64_t)width <= size &&
           addr >= base && (addr - base) <= size - (uint64_t)width)
        {
            matched = true;
            break;
        }
    }
    if(!matched)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    hs_common_pci_error_t err = hs_common_pci_bus_mmio_read(&host->root_bus,
            addr, width, value);
    if(err != HS_COMMON_PCI_OK)
    {
        *value = ~0ull;
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_host_mmio_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t data)
{
    if(host == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!host->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(!hs_common_pci_mmio_width_valid(width))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_access_aligned(addr, width))
    {
        return HS_COMMON_PCI_ERR_ALIGN;
    }
    bool matched = false;
    for(uint8_t i = 0; i < HS_COMMON_PCI_HOST_WINDOWS_MAX; i++)
    {
        uint64_t base = host->windows[i].base;
        uint64_t size = host->windows[i].size;
        if(size != 0 && (uint64_t)width <= size &&
           addr >= base && (addr - base) <= size - (uint64_t)width)
        {
            matched = true;
            break;
        }
    }
    if(!matched)
    {
        return HS_COMMON_PCI_ERR_NOT_FOUND;
    }
    return hs_common_pci_bus_mmio_write(&host->root_bus, addr, width, data);
}

