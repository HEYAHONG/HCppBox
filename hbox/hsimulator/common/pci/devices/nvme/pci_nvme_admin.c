/***************************************************************
 * Name:      pci_nvme_admin.c
 * Purpose:   实现NVMe Admin命令
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_nvme_internal.h"
#include "../../pci_util.h"
#include <string.h>

static void hs_common_pci_nvme_admin_copy_str(uint8_t *dst, const char *src, size_t max)
{
    memset(dst, 0, max);
    if(src != NULL)
    {
        size_t n = strlen(src);
        if(n > max)
        {
            n = max;
        }
        memcpy(dst, src, n);
    }
}

static bool hs_common_pci_nvme_admin_write_data_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE], uint32_t len)
{
    uint64_t prp1 = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP1);
    uint64_t prp2 = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP2);
    hs_common_pci_nvme_prp_iter_t iter;
    if(hs_common_pci_nvme_prp_init(&iter, prp1, prp2, len) != HS_COMMON_PCI_OK)
    {
        return false;
    }
    return hs_common_pci_nvme_prp_write(dev, &iter, dev->data_buf, len) == HS_COMMON_PCI_OK;
}

static void hs_common_pci_nvme_admin_identify_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t cns = sqe[HS_COMMON_PCI_NVME_SQE_CDW10] & 0xffu;
    uint32_t nsid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_NSID);
    memset(dev->data_buf, 0, sizeof(dev->data_buf));
    if(cns == HS_COMMON_PCI_NVME_CNS_CONTROLLER)
    {
        hs_common_pci_store_le16(dev->data_buf + 0x000, dev->ep.dev.vendor_id);
        uint16_t ssvid = dev->ep.dev.subsystem_vendor_id;
        if(ssvid == 0)
        {
            ssvid = dev->ep.dev.vendor_id;
        }
        hs_common_pci_store_le16(dev->data_buf + 0x002, ssvid);
        hs_common_pci_nvme_admin_copy_str(dev->data_buf + 0x004, dev->serial, 20);
        hs_common_pci_nvme_admin_copy_str(dev->data_buf + 0x018, dev->model, 40);
        hs_common_pci_nvme_admin_copy_str(dev->data_buf + 0x040, dev->firmware, 8);
        dev->data_buf[0x04d] = HS_COMMON_PCI_NVME_MDTS;
        hs_common_pci_store_le16(dev->data_buf + 0x04e, 1);
        hs_common_pci_store_le32(dev->data_buf + 0x050, HS_COMMON_PCI_NVME_VERSION);
        dev->data_buf[0x200] = 0x66;
        dev->data_buf[0x201] = 0x44;
        hs_common_pci_store_le16(dev->data_buf + 0x202, 0);
        hs_common_pci_store_le32(dev->data_buf + 0x204, 1);
        hs_common_pci_store_le16(dev->data_buf + 0x208, 0);
        hs_common_pci_store_le16(dev->data_buf + 0x20a, 0);
        dev->data_buf[0x20c] = 0;
        dev->data_buf[0x20d] = 1;
        hs_common_pci_store_le16(dev->data_buf + 0x20e, 0);
        hs_common_pci_store_le16(dev->data_buf + 0x210, 0);
        dev->data_buf[0x212] = 0;
        hs_common_pci_store_le16(dev->data_buf + 0x214, 0);
        hs_common_pci_store_le16(dev->data_buf + 0x216, 0);
        hs_common_pci_store_le32(dev->data_buf + 0x218, 0);
        hs_common_pci_nvme_admin_copy_str(dev->data_buf + 0x300, dev->nqn, 256);
    }
    else if(cns == HS_COMMON_PCI_NVME_CNS_NAMESPACE)
    {
        if(nsid != 1)
        {
            *status = HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE;
            return;
        }
        uint64_t blocks = dev->backend.block_count;
        hs_common_pci_store_le64(dev->data_buf + 0x000, blocks);
        hs_common_pci_store_le64(dev->data_buf + 0x008, blocks);
        hs_common_pci_store_le64(dev->data_buf + 0x010, blocks);
        dev->data_buf[0x018] = 0;
        dev->data_buf[0x019] = 0;
        dev->data_buf[0x01a] = 0;
        dev->data_buf[0x01b] = 0;
        dev->data_buf[0x01c] = 0;
        dev->data_buf[0x01d] = 0;
        dev->data_buf[0x01e] = 0;
        dev->data_buf[0x01f] = 0;
        dev->data_buf[0x020] = 0;
        dev->data_buf[0x021] = 0;
        hs_common_pci_store_le16(dev->data_buf + 0x080, 0);
        dev->data_buf[0x082] = 9;
        dev->data_buf[0x083] = 0;
    }
    else if(cns == HS_COMMON_PCI_NVME_CNS_NSID_LIST)
    {
        if(nsid != 0 && nsid != 0xffffffffu)
        {
            *status = HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE;
            return;
        }
        hs_common_pci_store_le32(dev->data_buf, 1);
    }
    else
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    if(!hs_common_pci_nvme_admin_write_data_locked(dev, sqe, HS_COMMON_PCI_NVME_PAGE_SIZE))
    {
        *status = HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR;
        return;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

static void hs_common_pci_nvme_admin_create_cq_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t cdw10 = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10);
    uint32_t cdw11 = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW11);
    uint32_t qid = cdw10 & 0xffffu;
    uint32_t qsize = (cdw10 >> 16) & 0xffffu;
    uint32_t entries = qsize + 1u;
    bool pc = (cdw11 & 1u) != 0;
    bool ien = ((cdw11 >> 1) & 1u) != 0;
    uint32_t iv = (cdw11 >> 16) & 0xffffu;
    uint64_t base = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP1) & ~0xfffull;
    if(qid == 0 || qid > dev->io_queues)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    if(entries < HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MIN ||
       entries > HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MAX)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_SIZE;
        return;
    }
    if(!pc)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    if(iv >= hs_common_pci_nvme_irq_vectors_locked(dev))
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_IRQ_VECTOR;
        return;
    }
    if(dev->cq[qid].enabled)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    if(base == 0)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    hs_common_pci_nvme_queue_setup_locked(dev, (uint8_t)qid, true, base,
            (uint16_t)entries, 0, (uint16_t)iv, ien);
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

static void hs_common_pci_nvme_admin_create_sq_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t cdw10 = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10);
    uint32_t cdw11 = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW11);
    uint32_t qid = cdw10 & 0xffffu;
    uint32_t qsize = (cdw10 >> 16) & 0xffffu;
    uint32_t entries = qsize + 1u;
    bool pc = (cdw11 & 1u) != 0;
    uint32_t cqid = (cdw11 >> 16) & 0xffffu;
    uint64_t base = hs_common_pci_load_le64(sqe + HS_COMMON_PCI_NVME_SQE_PRP1) & ~0xfffull;
    if(qid == 0 || qid > dev->io_queues)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    if(entries < HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MIN ||
       entries > HS_COMMON_PCI_NVME_QUEUE_ENTRIES_MAX)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_SIZE;
        return;
    }
    if(!pc)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    if(cqid == 0 || cqid > dev->io_queues || !dev->cq[cqid].enabled)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_CQ;
        return;
    }
    if(dev->sq[qid].enabled)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    if(base == 0)
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    hs_common_pci_nvme_queue_setup_locked(dev, (uint8_t)qid, false, base,
            (uint16_t)entries, (uint16_t)cqid, 0, false);
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

static void hs_common_pci_nvme_admin_delete_sq_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t qid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10) & 0xffffu;
    if(qid == 0 || qid > dev->io_queues || !dev->sq[qid].enabled)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)qid, false);
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

static void hs_common_pci_nvme_admin_delete_cq_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t qid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10) & 0xffffu;
    if(qid == 0 || qid > dev->io_queues || !dev->cq[qid].enabled)
    {
        *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE;
        return;
    }
    for(uint32_t i = 1; i <= dev->io_queues; i++)
    {
        if(dev->sq[i].enabled && dev->sq[i].cqid == qid)
        {
            *status = HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_DELETION;
            return;
        }
    }
    hs_common_pci_nvme_queue_clear_locked(dev, (uint8_t)qid, true);
    hs_common_pci_nvme_irq_update_all_locked(dev);
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
}

static void hs_common_pci_nvme_admin_get_features_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t fid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10) & 0xffu;
    if(fid == HS_COMMON_PCI_NVME_FEAT_VOLATILE_WC)
    {
        *dw0 = dev->vwc_enable & 1u;
    }
    else if(fid == HS_COMMON_PCI_NVME_FEAT_NUM_QUEUES)
    {
        uint32_t max_io = (dev->io_queues > 0) ? (uint32_t)(dev->io_queues - 1u) : 0u;
        *dw0 = max_io | (max_io << 16);
    }
    else if(fid == HS_COMMON_PCI_NVME_FEAT_IRQ_COALESCE)
    {
        *dw0 = 0;
    }
    else
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
}

static void hs_common_pci_nvme_admin_set_features_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    uint32_t fid = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW10) & 0xffu;
    uint32_t val = hs_common_pci_load_le32(sqe + HS_COMMON_PCI_NVME_SQE_CDW11);
    if(fid == HS_COMMON_PCI_NVME_FEAT_VOLATILE_WC)
    {
        dev->vwc_enable = val & 1u;
        *dw0 = 0;
    }
    else if(fid == HS_COMMON_PCI_NVME_FEAT_NUM_QUEUES)
    {
        uint32_t max_io = (dev->io_queues > 0) ? (uint32_t)(dev->io_queues - 1u) : 0u;
        uint32_t nsqr = val & 0xffffu;
        uint32_t ncqr = (val >> 16) & 0xffffu;
        if(nsqr > max_io)
        {
            nsqr = max_io;
        }
        if(ncqr > max_io)
        {
            ncqr = max_io;
        }
        *dw0 = nsqr | (ncqr << 16);
    }
    else if(fid == HS_COMMON_PCI_NVME_FEAT_IRQ_COALESCE)
    {
        *dw0 = 0;
    }
    else
    {
        *status = HS_COMMON_PCI_NVME_SC_INVALID_FIELD;
        return;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
}

void hs_common_pci_nvme_admin_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0)
{
    if(dev == NULL || sqe == NULL || status == NULL || dw0 == NULL)
    {
        return;
    }
    *status = HS_COMMON_PCI_NVME_SC_SUCCESS;
    *dw0 = 0;
    switch(sqe[0])
    {
    case HS_COMMON_PCI_NVME_ADM_IDENTIFY:
        hs_common_pci_nvme_admin_identify_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ:
        hs_common_pci_nvme_admin_create_cq_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ:
        hs_common_pci_nvme_admin_create_sq_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_DELETE_IO_SQ:
        hs_common_pci_nvme_admin_delete_sq_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_DELETE_IO_CQ:
        hs_common_pci_nvme_admin_delete_cq_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_GET_FEATURES:
        hs_common_pci_nvme_admin_get_features_locked(dev, sqe, status, dw0);
        break;
    case HS_COMMON_PCI_NVME_ADM_SET_FEATURES:
        hs_common_pci_nvme_admin_set_features_locked(dev, sqe, status, dw0);
        break;
    default:
        *status = HS_COMMON_PCI_NVME_SC_INVALID_OPCODE;
        break;
    }
}
