/***************************************************************
 * Name:      pci_nvme_queue.c
 * Purpose:   实现NVMe队列、完成与中断管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_nvme_internal.h"
#include "../../pci_guest_mem.h"
#include "../../pci_util.h"
#include "../../pci_msix.h"
#include "../../pci_internal.h"
#include <string.h>

uint32_t hs_common_pci_nvme_irq_vectors_locked(const hs_common_pci_nvme_t *dev)
{
    if(dev == NULL)
    {
        return 1;
    }
    if(dev->flags.msix_enable && dev->msix_entries > 0 &&
       hs_common_pci_msix_enabled(&dev->ep.dev))
    {
        return dev->msix_entries;
    }
    return 1;
}

void hs_common_pci_nvme_queue_setup_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq, uint64_t base, uint16_t size, uint16_t cqid, uint16_t vector,
        bool ien)
{
    if(dev == NULL || qid > HS_COMMON_PCI_NVME_IO_QUEUES_MAX)
    {
        return;
    }
    hs_common_pci_nvme_queue_t *q = is_cq ? &dev->cq[qid] : &dev->sq[qid];
    memset(q, 0, sizeof(*q));
    q->base = base & ~0xfffull;
    q->size = size;
    q->head = 0;
    q->tail = 0;
    q->cqid = cqid;
    q->vector = vector;
    q->phase = is_cq ? 1u : 0u;
    q->ien = ien ? 1u : 0u;
    q->enabled = 1;
}

void hs_common_pci_nvme_queue_clear_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq)
{
    if(dev == NULL || qid > HS_COMMON_PCI_NVME_IO_QUEUES_MAX)
    {
        return;
    }
    memset(is_cq ? &dev->cq[qid] : &dev->sq[qid], 0,
           sizeof(hs_common_pci_nvme_queue_t));
}

bool hs_common_pci_nvme_cq_has_space(const hs_common_pci_nvme_queue_t *cq)
{
    if(cq == NULL || cq->size == 0)
    {
        return false;
    }
    return ((uint32_t)(cq->tail + 1u) % cq->size) != cq->head;
}

void hs_common_pci_nvme_irq_update_all_locked(hs_common_pci_nvme_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t pending = 0;
    for(uint32_t i = 0; i <= HS_COMMON_PCI_NVME_IO_QUEUES_MAX; i++)
    {
        const hs_common_pci_nvme_queue_t *cq = &dev->cq[i];
        if(cq->enabled && cq->ien && cq->tail != cq->head && cq->vector < 32u)
        {
            pending |= 1u << cq->vector;
        }
    }
    dev->vector_pending = pending;
    uint32_t vectors = hs_common_pci_nvme_irq_vectors_locked(dev);
    if(vectors > 32u)
    {
        vectors = 32u;
    }
    bool msix_on = (dev->flags.msix_enable != 0) &&
                   hs_common_pci_msix_enabled(&dev->ep.dev);
    if(msix_on)
    {
        for(uint32_t i = 0; i < 32u; i++)
        {
            bool desired = (i < vectors) &&
                           (((pending & ~dev->irq_mask) & (1u << i)) != 0);
            bool asserted = (dev->vector_asserted & (1u << i)) != 0;
            if(desired != asserted)
            {
                if(desired)
                {
                    dev->vector_asserted |= (1u << i);
                }
                else
                {
                    dev->vector_asserted &= ~(1u << i);
                }
                (void)hs_common_pci_irq_set_locked(&dev->ep.dev, i, desired);
            }
        }
    }
    else
    {
        bool desired = ((pending & ~dev->irq_mask) != 0);
        bool asserted = (dev->vector_asserted & 1u) != 0;
        if(desired != asserted)
        {
            if(desired)
            {
                dev->vector_asserted |= 1u;
            }
            else
            {
                dev->vector_asserted &= ~1u;
            }
            (void)hs_common_pci_irq_set_locked(&dev->ep.dev, 0, desired);
        }
        dev->vector_asserted &= 1u;
    }
}

static bool hs_common_pci_nvme_complete_locked(hs_common_pci_nvme_t *dev,
        uint8_t sqid, const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t new_sq_head, uint16_t status, uint32_t dw0)
{
    if(dev == NULL || sqid > HS_COMMON_PCI_NVME_IO_QUEUES_MAX)
    {
        return false;
    }
    hs_common_pci_nvme_queue_t *sq = &dev->sq[sqid];
    if(!sq->enabled)
    {
        return false;
    }
    hs_common_pci_nvme_queue_t *cq = &dev->cq[sq->cqid];
    if(!cq->enabled || !hs_common_pci_nvme_cq_has_space(cq))
    {
        return false;
    }
    uint16_t cid = hs_common_pci_load_le16(sqe + HS_COMMON_PCI_NVME_SQE_CID);
    uint8_t cqe[HS_COMMON_PCI_NVME_CQE_SIZE];
    memset(cqe, 0, sizeof(cqe));
    hs_common_pci_store_le32(cqe + HS_COMMON_PCI_NVME_CQE_DW0, dw0);
    hs_common_pci_store_le32(cqe + HS_COMMON_PCI_NVME_CQE_DW2,
            (uint32_t)new_sq_head | ((uint32_t)sqid << 16));
    uint32_t dw3 = (uint32_t)cid |
                   (cq->phase ? HS_COMMON_PCI_NVME_CQE_PHASE : 0u) |
                   (((uint32_t)status & 0x7fffu) << HS_COMMON_PCI_NVME_CQE_STATUS_SHIFT);
    hs_common_pci_store_le32(cqe + HS_COMMON_PCI_NVME_CQE_DW3, dw3);
    uint64_t cqe_addr = cq->base + (uint64_t)cq->tail * HS_COMMON_PCI_NVME_CQE_SIZE;
    if(hs_common_pci_guest_mem_write(&dev->ep.dev.mem, cqe_addr, cqe, sizeof(cqe)) !=
       HS_COMMON_PCI_OK)
    {
        dev->flags.cfs = 1;
        return false;
    }
    cq->tail = (uint16_t)(((uint32_t)cq->tail + 1u) % cq->size);
    if(cq->tail == 0)
    {
        cq->phase ^= 1u;
    }
    if(cq->ien)
    {
        hs_common_pci_nvme_irq_update_all_locked(dev);
    }
    return true;
}

void hs_common_pci_nvme_process_sq_locked(hs_common_pci_nvme_t *dev, uint8_t qid)
{
    if(dev == NULL || !dev->flags.rdy || dev->flags.shutdown || dev->flags.cfs ||
       qid > HS_COMMON_PCI_NVME_IO_QUEUES_MAX)
    {
        return;
    }
    hs_common_pci_nvme_queue_t *sq = &dev->sq[qid];
    if(!sq->enabled)
    {
        return;
    }
    while(sq->head != sq->tail)
    {
        hs_common_pci_nvme_queue_t *cq = &dev->cq[sq->cqid];
        if(!cq->enabled || !hs_common_pci_nvme_cq_has_space(cq))
        {
            break;
        }
        uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE];
        uint64_t sqe_addr = sq->base + (uint64_t)sq->head * HS_COMMON_PCI_NVME_SQE_SIZE;
        if(hs_common_pci_guest_mem_read(&dev->ep.dev.mem, sqe_addr, sqe, sizeof(sqe)) !=
           HS_COMMON_PCI_OK)
        {
            dev->flags.cfs = 1;
            break;
        }
        uint16_t new_head = (uint16_t)(((uint32_t)sq->head + 1u) % sq->size);
        uint16_t status = HS_COMMON_PCI_NVME_SC_SUCCESS;
        uint32_t dw0 = 0;
        if(qid == 0)
        {
            hs_common_pci_nvme_admin_cmd_locked(dev, sqe, &status, &dw0);
        }
        else
        {
            hs_common_pci_nvme_io_cmd_locked(dev, sqe, &status, &dw0);
        }
        if(!hs_common_pci_nvme_complete_locked(dev, qid, sqe, new_head, status, dw0))
        {
            break;
        }
        sq->head = new_head;
    }
}

void hs_common_pci_nvme_doorbell_write_locked(hs_common_pci_nvme_t *dev,
        uint32_t index, uint32_t value)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t qid = index >> 1;
    bool is_cq = (index & 1u) != 0;
    if(qid > dev->io_queues)
    {
        return;
    }
    uint32_t val = value & 0xffffu;
    if(!is_cq)
    {
        hs_common_pci_nvme_queue_t *sq = &dev->sq[qid];
        if(!sq->enabled || val >= sq->size)
        {
            return;
        }
        if(!dev->flags.rdy || dev->flags.shutdown)
        {
            return;
        }
        sq->tail = (uint16_t)val;
        hs_common_pci_nvme_process_sq_locked(dev, (uint8_t)qid);
    }
    else
    {
        hs_common_pci_nvme_queue_t *cq = &dev->cq[qid];
        if(!cq->enabled || val >= cq->size)
        {
            return;
        }
        cq->head = (uint16_t)val;
        for(uint32_t i = 0; i <= HS_COMMON_PCI_NVME_IO_QUEUES_MAX; i++)
        {
            hs_common_pci_nvme_queue_t *sq = &dev->sq[i];
            if(sq->enabled && sq->cqid == qid)
            {
                hs_common_pci_nvme_process_sq_locked(dev, (uint8_t)i);
            }
        }
        hs_common_pci_nvme_irq_update_all_locked(dev);
    }
}
