/***************************************************************
 * Name:      pci_nvme_io.c
 * Purpose:   实现NVMe IO命令(Read/Write/Flush)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_nvme_internal.h"
#include "../../pci_util.h"
#include <string.h>

static void hs_common_pci_nvme_io_rw_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE], bool is_write,
        uint16_t *status, uint32_t *dw0)
{
    uint32_t nsid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_NSID);
    if(nsid != 1)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE;
        return;
    }
    uint64_t slba = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_CDW10);
    uint32_t nlb = hs_common_pci_load_le16(sqe + HS_COMMON_PCI_NVME_SQE_CDW12) & 0xffffu;
    uint64_t blocks = (uint64_t)nlb + 1u;
    uint64_t total_blocks = dev->backend.block_count;
    if(slba >= total_blocks || blocks > total_blocks - slba)
    {
        *status = HS_COMMON_PCI_NVME_SC_LBA_RANGE;
        return;
    }
    uint64_t bytes64 = blocks * HS_COMMON_PCI_NVME_LBA_SIZE;
    if(bytes64 > HS_COMMON_PCI_NVME_MAX_TRANSFER_BYTES)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    uint32_t bytes = (uint32_t)bytes64;
    uint64_t prp1 = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP1);
    uint64_t prp2 = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP2);
    hs_common_pci_nvme_prp_iter_t iter;
    if(hs_common_pci_nvme_prp_init(&iter, prp1, prp2, bytes) != HS_COMMON_PCI_OK)
    {
        *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
        return;
    }
    uint64_t done = 0;
    while(done < blocks)
    {
        uint64_t chunk = blocks - done;
        if(chunk > 8u)
        {
            chunk = 8u;
        }
        uint32_t chunk_bytes = (uint32_t)chunk * HS_COMMON_PCI_NVME_LBA_SIZE;
        if(is_write)
        {
            if(hs_common_pci_nvme_prp_read(dev, &iter, dev->data_buf, chunk_bytes) !=
               HS_COMMON_PCI_OK)
            {
                *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
                return;
            }
            if(!dev->backend.write(dev->backend.usr, dev, slba + done,
                    dev->data_buf, (uint32_t)chunk))
            {
                *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
                return;
            }
        }
        else
        {
            if(!dev->backend.read(dev->backend.usr, dev, slba + done,
                    dev->data_buf, (uint32_t)chunk))
            {
                *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
                return;
            }
            if(hs_common_pci_nvme_prp_write(dev, &iter, dev->data_buf, chunk_bytes) !=
               HS_COMMON_PCI_OK)
            {
                *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
                return;
            }
        }
        done += chunk;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

void hs_common_pci_nvme_io_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    if(dev == NULL || sqe == NULL || status == NULL || dw0 == NULL)
    {
        return;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
    uint8_t opcode = sqe[0];
    if(opcode == HS_COMMON_PCI_NVME_IO_FLUSH)
    {
        uint32_t nsid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_NSID);
        if(nsid != 1)
        {
            *status = HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE;
            return;
        }
        if(dev->backend.flush != NULL &&
           !dev->backend.flush(dev->backend.usr, dev))
        {
            *status = HS_COMMON_PCI_NVME_SC_INTERNAL_ERROR;
            return;
        }
        *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
        *dw0 = 0;
    }
    else if(opcode == HS_COMMON_PCI_NVME_IO_WRITE)
    {
        hs_common_pci_nvme_io_rw_locked(dev, sqe, true, status, dw0);
    }
    else if(opcode == HS_COMMON_PCI_NVME_IO_READ)
    {
        hs_common_pci_nvme_io_rw_locked(dev, sqe, false, status, dw0);
    }
    else
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_OPCODE;
    }
}
