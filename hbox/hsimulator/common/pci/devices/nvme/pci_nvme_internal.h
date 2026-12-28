/***************************************************************
 * Name:      pci_nvme_internal.h
 * Purpose:   声明NVMe内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
#include "pci_nvme.h"

typedef struct hs_common_pci_nvme_prp_iter
{
    uint64_t prp1;
    uint64_t prp2;
    uint64_t current_addr;
    uint32_t current_len;
    uint32_t remaining;
    uint32_t page_index;
    uint32_t pages_used;
    uint64_t list_page;
    uint32_t list_offset;
    uint32_t state;
} hs_common_pci_nvme_prp_iter_t;

hs_common_pci_error_t hs_common_pci_nvme_prp_init(
        hs_common_pci_nvme_prp_iter_t *iter, uint64_t prp1, uint64_t prp2,
        uint32_t total_len);
hs_common_pci_error_t hs_common_pci_nvme_prp_write(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, const uint8_t *buf, uint32_t len);
hs_common_pci_error_t hs_common_pci_nvme_prp_read(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, uint8_t *buf, uint32_t len);

uint32_t hs_common_pci_nvme_irq_vectors_locked(const hs_common_pci_nvme_t *dev);
void hs_common_pci_nvme_queue_setup_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq, uint64_t base, uint16_t size, uint16_t cqid, uint16_t vector,
        bool ien);
void hs_common_pci_nvme_queue_clear_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq);
bool hs_common_pci_nvme_cq_has_space(const hs_common_pci_nvme_queue_t *cq);
void hs_common_pci_nvme_irq_update_all_locked(hs_common_pci_nvme_t *dev);
void hs_common_pci_nvme_process_sq_locked(hs_common_pci_nvme_t *dev, uint8_t qid);
void hs_common_pci_nvme_doorbell_write_locked(hs_common_pci_nvme_t *dev,
        uint32_t index, uint32_t value);
void hs_common_pci_nvme_controller_reset_locked(hs_common_pci_nvme_t *dev);

void hs_common_pci_nvme_admin_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0);
void hs_common_pci_nvme_io_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0);

#endif // __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
