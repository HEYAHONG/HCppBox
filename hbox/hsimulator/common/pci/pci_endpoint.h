/***************************************************************
 * Name:      pci_endpoint.h
 * Purpose:   声明PCI端点封装接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
#define __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
#include "pci_device.h"
#include "pci_pcie.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_endpoint_config
{
    const hs_common_pci_device_ops_t *ops;
    void *usr;
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint32_t config_size;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t prog_if;
    uint8_t subclass;
    uint8_t class_code;
    uint8_t interrupt_pin;
    uint32_t pcie : 1;
    uint32_t reserved : 31;
    const hs_common_pci_pcie_config_t *pcie_cfg;
} hs_common_pci_endpoint_config_t;

typedef struct hs_common_pci_endpoint
{
    hs_common_pci_device_t dev;
} hs_common_pci_endpoint_t;

size_t hs_common_pci_endpoint_get_size(void);
hs_common_pci_error_t hs_common_pci_endpoint_init(hs_common_pci_endpoint_t *ep,
        const hs_common_pci_endpoint_config_t *cfg);
void hs_common_pci_endpoint_deinit(hs_common_pci_endpoint_t *ep);
hs_common_pci_error_t hs_common_pci_endpoint_loop(hs_common_pci_endpoint_t *ep);
hs_common_pci_device_t *hs_common_pci_endpoint_device_get(hs_common_pci_endpoint_t *ep);


/* Config setter/getter APIs */
void hs_common_pci_endpoint_config_init(hs_common_pci_endpoint_config_t *cfg);
void hs_common_pci_endpoint_config_ops_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t *ops, void *usr);
void hs_common_pci_endpoint_config_ops_get(const hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t **ops, void **usr);
void hs_common_pci_endpoint_config_mem_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_endpoint_config_mem_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_endpoint_config_lock_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_endpoint_config_lock_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_endpoint_config_msi_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_endpoint_config_msi_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_endpoint_config_intx_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_endpoint_config_intx_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_endpoint_config_ids_set(hs_common_pci_endpoint_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_endpoint_config_ids_get(const hs_common_pci_endpoint_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_endpoint_config_class_set(hs_common_pci_endpoint_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if);
void hs_common_pci_endpoint_config_class_get(const hs_common_pci_endpoint_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if);
void hs_common_pci_endpoint_config_interrupt_set(hs_common_pci_endpoint_config_t *cfg, uint8_t interrupt_pin);
uint8_t hs_common_pci_endpoint_config_interrupt_get(const hs_common_pci_endpoint_config_t *cfg);
void hs_common_pci_endpoint_config_config_size_set(hs_common_pci_endpoint_config_t *cfg, uint32_t config_size);
uint32_t hs_common_pci_endpoint_config_config_size_get(const hs_common_pci_endpoint_config_t *cfg);
void hs_common_pci_endpoint_config_pcie_set(hs_common_pci_endpoint_config_t *cfg, bool pcie, const hs_common_pci_pcie_config_t *pcie_cfg);
void hs_common_pci_endpoint_config_pcie_get(const hs_common_pci_endpoint_config_t *cfg, bool *pcie, const hs_common_pci_pcie_config_t **pcie_cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
