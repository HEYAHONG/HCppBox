/***************************************************************
 * Name:      pci_edu.h
 * Purpose:   声明QEMU EDU设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_EDU_H__
#define __HS_COMMON_PCI_DEVICE_EDU_H__
#include "../../pci_endpoint.h"
#include "pci_edu_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_edu_config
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
    uint64_t dma_mask;
    uint32_t fact_steps;
} hs_common_pci_edu_config_t;

typedef struct hs_common_pci_edu
{
    hs_common_pci_endpoint_t ep;
    uint32_t addr4;
    uint32_t fact;
    uint32_t fact_acc;
    uint32_t fact_remaining;
    uint32_t status;
    uint32_t irq_status;
    struct
    {
        uint64_t src;
        uint64_t dst;
        uint64_t cnt;
        uint64_t cmd;
    } dma;
    uint8_t dma_buf[HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE];
    uint64_t dma_mask;
    uint32_t fact_steps;
    struct
    {
        uint32_t initialized : 1;
        uint32_t reserved : 31;
    } flags;
} hs_common_pci_edu_t;

size_t hs_common_pci_edu_get_size(void);
hs_common_pci_error_t hs_common_pci_edu_init(hs_common_pci_edu_t *edu,
        const hs_common_pci_edu_config_t *cfg);
void hs_common_pci_edu_deinit(hs_common_pci_edu_t *edu);
hs_common_pci_error_t hs_common_pci_edu_loop(hs_common_pci_edu_t *edu);
hs_common_pci_device_t *hs_common_pci_edu_device_get(hs_common_pci_edu_t *edu);


/* Config setter/getter APIs */
void hs_common_pci_edu_config_init(hs_common_pci_edu_config_t *cfg);
void hs_common_pci_edu_config_mem_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_edu_config_mem_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_edu_config_lock_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_edu_config_lock_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_edu_config_msi_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_edu_config_msi_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_edu_config_intx_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_edu_config_intx_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_edu_config_ids_set(hs_common_pci_edu_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_edu_config_ids_get(const hs_common_pci_edu_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_edu_config_dma_mask_set(hs_common_pci_edu_config_t *cfg, uint64_t dma_mask);
uint64_t hs_common_pci_edu_config_dma_mask_get(const hs_common_pci_edu_config_t *cfg);
void hs_common_pci_edu_config_fact_steps_set(hs_common_pci_edu_config_t *cfg, uint32_t fact_steps);
uint32_t hs_common_pci_edu_config_fact_steps_get(const hs_common_pci_edu_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_EDU_H__
