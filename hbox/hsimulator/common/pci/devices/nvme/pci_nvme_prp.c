/***************************************************************
 * Name:      pci_nvme_prp.c
 * Purpose:   实现NVMe PRP迭代器与guest数据流读写
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_nvme_internal.h"
#include "../../pci_guest_mem.h"
#include "../../pci_util.h"
#include <string.h>

hs_common_pci_error_t hs_common_pci_nvme_prp_init(
        hs_common_pci_nvme_prp_iter_t *iter, uint64_t prp1, uint64_t prp2,
        uint32_t total_len)
{
    if(iter == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(iter, 0, sizeof(*iter));
    iter->prp1 = prp1;
    iter->prp2 = prp2;
    if(total_len == 0)
    {
        iter->state = 3;
        return HS_COMMON_PCI_OK;
    }
    if(prp1 == 0)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    uint32_t page_off = (uint32_t)(prp1 & 0xfffu);
    uint32_t first = HS_COMMON_PCI_NVME_PAGE_SIZE - page_off;
    if(first > total_len)
    {
        first = total_len;
    }
    iter->current_addr = prp1;
    iter->current_len = first;
    iter->remaining = total_len - first;
    iter->page_index = 1;
    iter->pages_used = 1;
    iter->state = (iter->remaining == 0) ? 3u : 0u;
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_nvme_prp_read_list_entry(
        hs_common_pci_nvme_t *dev, hs_common_pci_nvme_prp_iter_t *iter,
        uint64_t *entry)
{
    if(iter->list_offset > HS_COMMON_PCI_NVME_PAGE_SIZE - 8u)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    uint8_t buf[8];
    hs_common_pci_error_t err = hs_common_pci_guest_mem_read(&dev->ep.dev.mem,
            iter->list_page + iter->list_offset, buf, sizeof(buf));
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    *entry = hs_common_pci_load_le64(buf);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_nvme_prp_next_segment(
        hs_common_pci_nvme_t *dev, hs_common_pci_nvme_prp_iter_t *iter)
{
    if(iter->remaining == 0)
    {
        iter->state = 3;
        return HS_COMMON_PCI_OK;
    }
    if(iter->pages_used >= HS_COMMON_PCI_NVME_PRP_MAX_PAGES)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    if(iter->page_index == 1)
    {
        if(iter->remaining <= HS_COMMON_PCI_NVME_PAGE_SIZE)
        {
            uint64_t page = iter->prp2 & ~0xfffull;
            if(page == 0)
            {
                return HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            iter->current_addr = page;
            iter->current_len = iter->remaining;
            iter->remaining = 0;
            iter->page_index++;
            iter->pages_used++;
            iter->state = 3;
            return HS_COMMON_PCI_OK;
        }
        uint64_t list = iter->prp2 & ~0xfffull;
        if(list == 0)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        iter->list_page = list;
        iter->list_offset = 0;
        iter->state = 2;
    }
    for(uint32_t guard = 0; guard < 16u; guard++)
    {
        if(iter->list_offset == HS_COMMON_PCI_NVME_PAGE_SIZE - 8u &&
           iter->remaining > HS_COMMON_PCI_NVME_PAGE_SIZE)
        {
            uint64_t next_list = 0;
            hs_common_pci_error_t err = hs_common_pci_nvme_prp_read_list_entry(dev, iter,
                    &next_list);
            if(err != HS_COMMON_PCI_OK)
            {
                return err;
            }
            next_list &= ~0xfffull;
            if(next_list == 0)
            {
                return HS_COMMON_PCI_ERR_INVALID_ARG;
            }
            iter->list_page = next_list;
            iter->list_offset = 0;
        }
        uint64_t entry = 0;
        hs_common_pci_error_t err = hs_common_pci_nvme_prp_read_list_entry(dev, iter, &entry);
        if(err != HS_COMMON_PCI_OK)
        {
            return err;
        }
        iter->list_offset += 8u;
        uint64_t page = entry & ~0xfffull;
        if(page == 0)
        {
            return HS_COMMON_PCI_ERR_INVALID_ARG;
        }
        iter->current_addr = page;
        iter->current_len = (iter->remaining > HS_COMMON_PCI_NVME_PAGE_SIZE) ?
                            HS_COMMON_PCI_NVME_PAGE_SIZE : iter->remaining;
        iter->remaining -= iter->current_len;
        iter->pages_used++;
        iter->page_index++;
        if(iter->remaining == 0)
        {
            iter->state = 3;
        }
        return HS_COMMON_PCI_OK;
    }
    return HS_COMMON_PCI_ERR_RANGE;
}

hs_common_pci_error_t hs_common_pci_nvme_prp_write(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, const uint8_t *buf, uint32_t len)
{
    if(dev == NULL || iter == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    while(len > 0)
    {
        if(iter->current_len == 0)
        {
            if(iter->remaining == 0)
            {
                return HS_COMMON_PCI_ERR_RANGE;
            }
            hs_common_pci_error_t err = hs_common_pci_nvme_prp_next_segment(dev, iter);
            if(err != HS_COMMON_PCI_OK)
            {
                return err;
            }
        }
        uint32_t chunk = (len < iter->current_len) ? len : iter->current_len;
        hs_common_pci_error_t err = hs_common_pci_guest_mem_write(&dev->ep.dev.mem,
                iter->current_addr, buf, chunk);
        if(err != HS_COMMON_PCI_OK)
        {
            return err;
        }
        iter->current_addr += chunk;
        iter->current_len -= chunk;
        buf += chunk;
        len -= chunk;
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_nvme_prp_read(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, uint8_t *buf, uint32_t len)
{
    if(dev == NULL || iter == NULL || (buf == NULL && len != 0))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    while(len > 0)
    {
        if(iter->current_len == 0)
        {
            if(iter->remaining == 0)
            {
                return HS_COMMON_PCI_ERR_RANGE;
            }
            hs_common_pci_error_t err = hs_common_pci_nvme_prp_next_segment(dev, iter);
            if(err != HS_COMMON_PCI_OK)
            {
                return err;
            }
        }
        uint32_t chunk = (len < iter->current_len) ? len : iter->current_len;
        hs_common_pci_error_t err = hs_common_pci_guest_mem_read(&dev->ep.dev.mem,
                iter->current_addr, buf, chunk);
        if(err != HS_COMMON_PCI_OK)
        {
            return err;
        }
        iter->current_addr += chunk;
        iter->current_len -= chunk;
        buf += chunk;
        len -= chunk;
    }
    return HS_COMMON_PCI_OK;
}
