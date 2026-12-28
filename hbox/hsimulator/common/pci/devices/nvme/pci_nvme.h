/***************************************************************
 * Name:      pci_nvme.h
 * Purpose:   声明NVMe PCIe控制器设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_NVME_H__
#define __HS_COMMON_PCI_DEVICE_NVME_H__
#include "../../pci_endpoint.h"
#include "pci_nvme_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_nvme hs_common_pci_nvme_t;

typedef struct hs_common_pci_nvme_backend
{
    void *usr;
    uint64_t block_count;
    bool (*read)(void *usr, hs_common_pci_nvme_t *dev,
            uint64_t lba, uint8_t *buf, uint32_t lba_count);
    bool (*write)(void *usr, hs_common_pci_nvme_t *dev,
            uint64_t lba, const uint8_t *buf, uint32_t lba_count);
    bool (*flush)(void *usr, hs_common_pci_nvme_t *dev);
} hs_common_pci_nvme_backend_t;

void hs_common_pci_nvme_backend_init(hs_common_pci_nvme_backend_t *backend);
void hs_common_pci_nvme_backend_callbacks_set(hs_common_pci_nvme_backend_t *backend,
        bool (*read_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, uint8_t *buf, uint32_t lba_count),
        bool (*write_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, const uint8_t *buf, uint32_t lba_count),
        bool (*flush_cb)(void *usr, hs_common_pci_nvme_t *dev),
        void *usr);
void hs_common_pci_nvme_backend_callbacks_get(const hs_common_pci_nvme_backend_t *backend,
        bool (**read_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, uint8_t *buf, uint32_t lba_count),
        bool (**write_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, const uint8_t *buf, uint32_t lba_count),
        bool (**flush_cb)(void *usr, hs_common_pci_nvme_t *dev),
        void **usr);
void hs_common_pci_nvme_backend_block_count_set(hs_common_pci_nvme_backend_t *backend,
        uint64_t block_count);
uint64_t hs_common_pci_nvme_backend_block_count_get(const hs_common_pci_nvme_backend_t *backend);

typedef struct hs_common_pci_nvme_config
{
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    const hs_common_pci_nvme_backend_t *backend;
    uint8_t io_queues;
    const char *serial;
    const char *model;
    const char *firmware;
    const char *nqn;
    uint32_t msi_enable : 1;
    uint32_t msix_enable : 1;
    uint8_t msix_entries;
    uint32_t reserved : 30;
    const hs_common_pci_pcie_config_t *pcie_cfg;
} hs_common_pci_nvme_config_t;

typedef struct hs_common_pci_nvme_queue
{
    uint64_t base;
    uint16_t size;
    uint16_t head;
    uint16_t tail;
    uint16_t cqid;
    uint16_t vector;
    uint8_t phase;
    uint32_t enabled : 1;
    uint32_t ien : 1;
    uint32_t reserved : 30;
} hs_common_pci_nvme_queue_t;

struct hs_common_pci_nvme
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_nvme_backend_t backend;
    hs_common_pci_nvme_queue_t sq[1 + HS_COMMON_PCI_NVME_IO_QUEUES_MAX];
    hs_common_pci_nvme_queue_t cq[1 + HS_COMMON_PCI_NVME_IO_QUEUES_MAX];
    uint8_t io_queues;
    uint8_t msix_entries;
    char serial[20];
    char model[40];
    char firmware[8];
    char nqn[256];
    uint32_t cc;
    uint32_t irq_mask;
    uint32_t vector_pending;
    uint32_t vector_asserted;
    uint32_t aqa;
    uint64_t asq;
    uint64_t acq;
    uint32_t vwc_enable;
    uint8_t data_buf[HS_COMMON_PCI_NVME_PAGE_SIZE];
    uint8_t shst;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t msix_enable : 1;
        uint32_t rdy : 1;
        uint32_t cfs : 1;
        uint32_t shutdown : 1;
        uint32_t reserved : 26;
    } flags;
};

size_t hs_common_pci_nvme_get_size(void);
hs_common_pci_error_t hs_common_pci_nvme_init(hs_common_pci_nvme_t *dev,
        const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_deinit(hs_common_pci_nvme_t *dev);
hs_common_pci_error_t hs_common_pci_nvme_loop(hs_common_pci_nvme_t *dev);
hs_common_pci_device_t *hs_common_pci_nvme_device_get(hs_common_pci_nvme_t *dev);


/* Config setter/getter APIs */
void hs_common_pci_nvme_config_init(hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_mem_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_nvme_config_mem_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_nvme_config_lock_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_nvme_config_lock_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_nvme_config_msi_set(hs_common_pci_nvme_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_nvme_config_msi_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_nvme_config_intx_set(hs_common_pci_nvme_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_nvme_config_intx_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_nvme_config_ids_set(hs_common_pci_nvme_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_nvme_config_ids_get(const hs_common_pci_nvme_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_nvme_config_backend_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_nvme_backend_t *value);
const hs_common_pci_nvme_backend_t *hs_common_pci_nvme_config_backend_get(const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_io_queues_set(hs_common_pci_nvme_config_t *cfg, uint8_t io_queues);
uint8_t hs_common_pci_nvme_config_io_queues_get(const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_strings_set(hs_common_pci_nvme_config_t *cfg, const char *serial, const char *model, const char *firmware, const char *nqn);
void hs_common_pci_nvme_config_strings_get(const hs_common_pci_nvme_config_t *cfg, const char **serial, const char **model, const char **firmware, const char **nqn);
void hs_common_pci_nvme_config_msi_enable_set(hs_common_pci_nvme_config_t *cfg, bool msi_enable);
bool hs_common_pci_nvme_config_msi_enable_get(const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_msix_enable_set(hs_common_pci_nvme_config_t *cfg, bool msix_enable);
bool hs_common_pci_nvme_config_msix_enable_get(const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_msix_entries_set(hs_common_pci_nvme_config_t *cfg, uint8_t msix_entries);
uint8_t hs_common_pci_nvme_config_msix_entries_get(const hs_common_pci_nvme_config_t *cfg);
void hs_common_pci_nvme_config_pcie_cfg_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_pcie_config_t *value);
const hs_common_pci_pcie_config_t *hs_common_pci_nvme_config_pcie_cfg_get(const hs_common_pci_nvme_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_NVME_H__
