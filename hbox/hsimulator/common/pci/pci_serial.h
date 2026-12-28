/***************************************************************
 * Name:      pci_serial.h
 * Purpose:   声明PCI串口设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
#define __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
#include "pci_endpoint.h"
#include "../serial/8250/8250.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_serial_config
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
    hs_common_serial_8250_io_callback_t io;
    void *io_usr;
    size_t clk_freq;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_serial_config_t;

typedef struct hs_common_pci_serial
{
    hs_common_pci_endpoint_t ep;
    hs_common_serial_8250_t uart;
    hs_common_serial_8250_io_callback_t user_io;
    void *user_io_usr;
    size_t clk_freq;
    struct
    {
        uint32_t initialized : 1;
        uint32_t intx_active : 1;
        uint32_t msi_enable : 1;
        uint32_t reserved : 29;
    } flags;
} hs_common_pci_serial_t;

size_t hs_common_pci_serial_get_size(void);
hs_common_pci_error_t hs_common_pci_serial_init(hs_common_pci_serial_t *serial,
        const hs_common_pci_serial_config_t *cfg);
void hs_common_pci_serial_deinit(hs_common_pci_serial_t *serial);
hs_common_pci_error_t hs_common_pci_serial_loop(hs_common_pci_serial_t *serial);
hs_common_serial_8250_t *hs_common_pci_serial_uart_get(hs_common_pci_serial_t *serial);


/* Config setter/getter APIs */
void hs_common_pci_serial_config_init(hs_common_pci_serial_config_t *cfg);
void hs_common_pci_serial_config_mem_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_serial_config_mem_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_serial_config_lock_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_serial_config_lock_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_serial_config_msi_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_serial_config_msi_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_serial_config_intx_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_serial_config_intx_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_serial_config_ids_set(hs_common_pci_serial_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_serial_config_ids_get(const hs_common_pci_serial_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_serial_config_io_set(hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t callback, void *usr);
void hs_common_pci_serial_config_io_get(const hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t *callback, void **usr);
void hs_common_pci_serial_config_clk_freq_set(hs_common_pci_serial_config_t *cfg, size_t clk_freq);
size_t hs_common_pci_serial_config_clk_freq_get(const hs_common_pci_serial_config_t *cfg);
void hs_common_pci_serial_config_msi_enable_set(hs_common_pci_serial_config_t *cfg, bool msi_enable);
bool hs_common_pci_serial_config_msi_enable_get(const hs_common_pci_serial_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
