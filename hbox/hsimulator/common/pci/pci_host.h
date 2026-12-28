/***************************************************************
 * Name:      pci_host.h
 * Purpose:   声明PCI主机桥/Root Complex接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_HOST_H__
#define __HS_COMMON_PCI_CORE_PCI_HOST_H__
#include "pci_bus.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT 0xcf8u
#define HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT 0xcfcu

typedef struct hs_common_pci_host_mmio_window
{
    uint64_t base;
    uint64_t size;
} hs_common_pci_host_mmio_window_t;

void hs_common_pci_host_mmio_window_init(hs_common_pci_host_mmio_window_t *window);
void hs_common_pci_host_mmio_window_set(hs_common_pci_host_mmio_window_t *window,
        uint64_t base, uint64_t size);
void hs_common_pci_host_mmio_window_get(const hs_common_pci_host_mmio_window_t *window,
        uint64_t *base, uint64_t *size);

typedef void (*hs_common_pci_host_irq_callback_t)(void *usr, uint8_t line, bool level);
typedef uint8_t (*hs_common_pci_host_irq_map_callback_t)(void *usr,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev, uint8_t pin_index);

typedef struct hs_common_pci_host_config
{
    hs_common_pci_lock_t lock;
    uint8_t root_bus_num;
    struct
    {
        uint32_t ecam : 1;
        uint32_t legacy_cf8 : 1;
        uint32_t reserved : 30;
    } flags;
    uint64_t ecam_base;
    uint64_t ecam_size;
    uint8_t ecam_start_bus;
    uint16_t ecam_bus_count;
    uint16_t cfg_addr_port;
    uint16_t cfg_data_port;
    hs_common_pci_host_mmio_window_t windows[HS_COMMON_PCI_HOST_WINDOWS_MAX];
    hs_common_pci_host_irq_callback_t irq;
    hs_common_pci_host_irq_map_callback_t irq_map;
    void *irq_usr;
} hs_common_pci_host_config_t;

typedef struct hs_common_pci_host
{
    hs_common_pci_lock_t lock;
    hs_common_pci_bus_t root_bus;
    hs_common_pci_host_mmio_window_t windows[HS_COMMON_PCI_HOST_WINDOWS_MAX];
    uint64_t ecam_base;
    uint64_t ecam_size;
    uint8_t ecam_start_bus;
    uint16_t ecam_bus_count;
    uint16_t cfg_addr_port;
    uint16_t cfg_data_port;
    uint32_t cfg_addr;
    hs_common_pci_host_irq_callback_t irq;
    hs_common_pci_host_irq_map_callback_t irq_map;
    void *irq_usr;
    uint8_t irq_levels;
    struct
    {
        hs_common_pci_device_t *dev;
        uint8_t line;
        uint8_t active;
    } intx_sources[HS_COMMON_PCI_HOST_INTX_SOURCES_MAX];
    struct
    {
        uint32_t initialized : 1;
        uint32_t ecam : 1;
        uint32_t legacy_cf8 : 1;
        uint32_t reset_in_progress : 1;
        uint32_t reserved : 28;
    } flags;
} hs_common_pci_host_t;

size_t hs_common_pci_host_get_size(void);
hs_common_pci_error_t hs_common_pci_host_init(hs_common_pci_host_t *host,
        const hs_common_pci_host_config_t *cfg);
void hs_common_pci_host_deinit(hs_common_pci_host_t *host);
hs_common_pci_bus_t *hs_common_pci_host_root_bus_get(hs_common_pci_host_t *host);
hs_common_pci_error_t hs_common_pci_host_ecam_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t *value);
hs_common_pci_error_t hs_common_pci_host_ecam_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t data);
hs_common_pci_error_t hs_common_pci_host_legacy_io_read(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t *value);
hs_common_pci_error_t hs_common_pci_host_legacy_io_write(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t data);
hs_common_pci_error_t hs_common_pci_host_mmio_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t *value);
hs_common_pci_error_t hs_common_pci_host_mmio_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t data);
hs_common_pci_error_t hs_common_pci_host_loop(hs_common_pci_host_t *host);
hs_common_pci_error_t hs_common_pci_host_reset(hs_common_pci_host_t *host);


/* Config setter/getter APIs */
void hs_common_pci_host_config_init(hs_common_pci_host_config_t *cfg);
void hs_common_pci_host_config_lock_set(hs_common_pci_host_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_host_config_lock_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_host_config_root_bus_set(hs_common_pci_host_config_t *cfg, uint8_t root_bus_num);
uint8_t hs_common_pci_host_config_root_bus_get(const hs_common_pci_host_config_t *cfg);
void hs_common_pci_host_config_ecam_set(hs_common_pci_host_config_t *cfg, bool enable, uint64_t base, uint64_t size, uint8_t start_bus, uint16_t bus_count);
void hs_common_pci_host_config_ecam_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint64_t *base, uint64_t *size, uint8_t *start_bus, uint16_t *bus_count);
void hs_common_pci_host_config_legacy_set(hs_common_pci_host_config_t *cfg, bool enable, uint16_t addr_port, uint16_t data_port);
void hs_common_pci_host_config_legacy_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint16_t *addr_port, uint16_t *data_port);
bool hs_common_pci_host_config_window_set(hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t base, uint64_t size);
bool hs_common_pci_host_config_window_get(const hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t *base, uint64_t *size);
void hs_common_pci_host_config_irq_set(hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t irq, hs_common_pci_host_irq_map_callback_t irq_map, void *usr);
void hs_common_pci_host_config_irq_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t *irq, hs_common_pci_host_irq_map_callback_t *irq_map, void **usr);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_HOST_H__
