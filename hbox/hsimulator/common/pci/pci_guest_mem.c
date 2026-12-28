/***************************************************************
 * Name:      pci_guest_mem.c
 * Purpose:   实现PCI guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_guest_mem.h"
#include "pci_util.h"

hs_common_pci_error_t hs_common_pci_guest_mem_read(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, void *buf, size_t len)
{
    if(len == 0)
    {
        return HS_COMMON_PCI_OK;
    }
    if(m == NULL || buf == NULL || m->read == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_range_valid(addr, (uint64_t)len))
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!m->read((hs_common_pci_guest_mem_t *)m, addr, (uint8_t *)buf, len))
    {
        return HS_COMMON_PCI_ERR_IO;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_guest_mem_write(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, const void *buf, size_t len)
{
    if(len == 0)
    {
        return HS_COMMON_PCI_OK;
    }
    if(m == NULL || buf == NULL || m->write == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!hs_common_pci_range_valid(addr, (uint64_t)len))
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(!m->write((hs_common_pci_guest_mem_t *)m, addr, (const uint8_t *)buf, len))
    {
        return HS_COMMON_PCI_ERR_IO;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_guest_mem_read_u16(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint16_t *val)
{
    uint8_t buf[2];
    if(val == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_error_t err = hs_common_pci_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err == HS_COMMON_PCI_OK)
    {
        *val = hs_common_pci_load_le16(buf);
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_guest_mem_read_u32(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint32_t *val)
{
    uint8_t buf[4];
    if(val == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_error_t err = hs_common_pci_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err == HS_COMMON_PCI_OK)
    {
        *val = hs_common_pci_load_le32(buf);
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_guest_mem_read_u64(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint64_t *val)
{
    uint8_t buf[8];
    if(val == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_error_t err = hs_common_pci_guest_mem_read(m, addr, buf, sizeof(buf));
    if(err == HS_COMMON_PCI_OK)
    {
        *val = hs_common_pci_load_le64(buf);
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_guest_mem_write_u16(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint16_t val)
{
    uint8_t buf[2];
    hs_common_pci_store_le16(buf, val);
    return hs_common_pci_guest_mem_write(m, addr, buf, sizeof(buf));
}

hs_common_pci_error_t hs_common_pci_guest_mem_write_u32(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint32_t val)
{
    uint8_t buf[4];
    hs_common_pci_store_le32(buf, val);
    return hs_common_pci_guest_mem_write(m, addr, buf, sizeof(buf));
}

hs_common_pci_error_t hs_common_pci_guest_mem_write_u64(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint64_t val)
{
    uint8_t buf[8];
    hs_common_pci_store_le64(buf, val);
    return hs_common_pci_guest_mem_write(m, addr, buf, sizeof(buf));
}
