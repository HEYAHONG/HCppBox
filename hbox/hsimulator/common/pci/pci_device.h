/***************************************************************
 * Name:      pci_device.h
 * Purpose:   声明PCI通用设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_DEVICE_H__
#define __HS_COMMON_PCI_CORE_PCI_DEVICE_H__
#include "pci_types.h"
#include "pci_guest_mem.h"
#include "pci_bar.h"
#include "pci_caps.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;
struct hs_common_pci_bus;

typedef struct hs_common_pci_device hs_common_pci_device_t;

typedef struct hs_common_pci_device_ops
{
    hs_common_pci_error_t (*init)(hs_common_pci_device_t *dev);
    void (*deinit)(hs_common_pci_device_t *dev);
    bool (*config_read)(hs_common_pci_device_t *dev, uint32_t offset,
            uint8_t width, uint32_t *value);
    void (*config_write)(hs_common_pci_device_t *dev, uint32_t offset,
            uint8_t width, uint32_t data);
    uint64_t (*bar_read)(hs_common_pci_device_t *dev, uint8_t bar,
            uint64_t offset, uint8_t width);
    void (*bar_write)(hs_common_pci_device_t *dev, uint8_t bar,
            uint64_t offset, uint8_t width, uint64_t data);
    bool (*bar_access_valid)(hs_common_pci_device_t *dev, uint8_t bar,
            uint64_t offset, uint8_t width);
    hs_common_pci_error_t (*reset)(hs_common_pci_device_t *dev, bool fundamental);
    hs_common_pci_error_t (*loop)(hs_common_pci_device_t *dev);
    void (*flush)(hs_common_pci_device_t *dev);
} hs_common_pci_device_ops_t;

void hs_common_pci_device_ops_init(hs_common_pci_device_ops_t *ops);
void hs_common_pci_device_ops_config_set(hs_common_pci_device_ops_t *ops,
        bool (*config_read_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t *value),
        void (*config_write_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t data));
void hs_common_pci_device_ops_config_get(const hs_common_pci_device_ops_t *ops,
        bool (**config_read_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t *value),
        void (**config_write_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t data));
void hs_common_pci_device_ops_bar_set(hs_common_pci_device_ops_t *ops,
        uint64_t (*bar_read_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width),
        void (*bar_write_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width, uint64_t data),
        bool (*bar_access_valid_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width));
void hs_common_pci_device_ops_bar_get(const hs_common_pci_device_ops_t *ops,
        uint64_t (**bar_read_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width),
        void (**bar_write_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width, uint64_t data),
        bool (**bar_access_valid_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width));
void hs_common_pci_device_ops_lifecycle_set(hs_common_pci_device_ops_t *ops,
        hs_common_pci_error_t (*init_cb)(hs_common_pci_device_t *dev),
        void (*deinit_cb)(hs_common_pci_device_t *dev),
        hs_common_pci_error_t (*reset_cb)(hs_common_pci_device_t *dev,
                bool fundamental),
        hs_common_pci_error_t (*loop_cb)(hs_common_pci_device_t *dev),
        void (*flush_cb)(hs_common_pci_device_t *dev));
void hs_common_pci_device_ops_lifecycle_get(const hs_common_pci_device_ops_t *ops,
        hs_common_pci_error_t (**init_cb)(hs_common_pci_device_t *dev),
        void (**deinit_cb)(hs_common_pci_device_t *dev),
        hs_common_pci_error_t (**reset_cb)(hs_common_pci_device_t *dev,
                bool fundamental),
        hs_common_pci_error_t (**loop_cb)(hs_common_pci_device_t *dev),
        void (**flush_cb)(hs_common_pci_device_t *dev));

typedef void (*hs_common_pci_intx_callback_t)(void *usr,
        hs_common_pci_device_t *dev, uint8_t pin, bool level);
typedef bool (*hs_common_pci_msi_send_callback_t)(void *usr,
        hs_common_pci_device_t *dev, uint64_t addr, uint32_t data);

typedef struct hs_common_pci_device_config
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
    uint8_t header_type;
    uint8_t interrupt_pin;
    uint32_t multifunction : 1;
    uint32_t reserved : 31;
} hs_common_pci_device_config_t;

struct hs_common_pci_device
{
    const hs_common_pci_device_ops_t *ops;
    void *usr;
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;

    struct hs_common_pci_bus *bus;
    uint8_t devfn;

    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t prog_if;
    uint8_t subclass;
    uint8_t class_code;
    uint8_t header_type;
    uint8_t interrupt_pin;
    uint32_t config_size;

    uint8_t config[HS_COMMON_PCI_CONFIG_SIZE_MAX];
    uint8_t wmask[HS_COMMON_PCI_CONFIG_SIZE_MAX];

    hs_common_pci_bar_t bars[HS_COMMON_PCI_BAR_MAX];
    hs_common_pci_bar_t rom_bar;

    struct
    {
        hs_common_pci_cap_t caps[HS_COMMON_PCI_CAP_MAX];
        hs_common_pci_ext_cap_t ext_caps[HS_COMMON_PCI_EXT_CAP_MAX];
        uint8_t caps_count;
        uint8_t ext_caps_count;
        uint8_t cap_head;
        uint8_t msi_offset;
        uint8_t msix_offset;
        uint8_t pcie_offset;
        uint8_t msi_vectors;
        uint8_t msi_maskable;
        uint8_t msi_enabled;
        uint32_t msi_pending;
    } caps;

    struct
    {
        uint32_t table[HS_COMMON_PCI_MSIX_MAX * 4u];
        uint32_t pba[(HS_COMMON_PCI_MSIX_MAX + 31u) / 32u];
        uint8_t entries;
        uint8_t table_bar;
        uint8_t pba_bar;
        uint32_t table_offset;
        uint32_t pba_offset;
        struct
        {
            uint32_t enabled : 1;
            uint32_t func_masked : 1;
            uint32_t reserved : 30;
        } flags;
    } msix;

    struct
    {
        uint32_t initialized : 1;
        uint32_t initializing : 1;
        uint32_t attached : 1;
        uint32_t header_type1 : 1;
        uint32_t config_4k : 1;
        uint32_t cap_list : 1;
        uint32_t intx_raw : 1;
        uint32_t intx_out : 1;
        uint32_t intx_notify_pending : 1;
        uint32_t reset_pending : 1;
        uint32_t rom_enabled : 1;
        uint32_t reserved : 21;
    } flags;
};

size_t hs_common_pci_device_get_size(void);
hs_common_pci_error_t hs_common_pci_device_init(hs_common_pci_device_t *dev,
        const hs_common_pci_device_config_t *cfg);
void hs_common_pci_device_deinit(hs_common_pci_device_t *dev);
void hs_common_pci_device_lock(hs_common_pci_device_t *dev);
void hs_common_pci_device_unlock(hs_common_pci_device_t *dev);
void hs_common_pci_device_unlock_and_flush(hs_common_pci_device_t *dev);
hs_common_pci_error_t hs_common_pci_device_reset(hs_common_pci_device_t *dev);
hs_common_pci_error_t hs_common_pci_device_loop(hs_common_pci_device_t *dev);
hs_common_pci_error_t hs_common_pci_device_loop_locked(hs_common_pci_device_t *dev);

hs_common_pci_error_t hs_common_pci_device_config_read(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t *value);
hs_common_pci_error_t hs_common_pci_device_config_read_locked(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t *value);
hs_common_pci_error_t hs_common_pci_device_config_write(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data);
hs_common_pci_error_t hs_common_pci_device_config_write_locked(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data);
hs_common_pci_error_t hs_common_pci_device_config_writable_set(
        hs_common_pci_device_t *dev, uint32_t offset, uint32_t len, bool writable);
void hs_common_pci_device_status_raise(hs_common_pci_device_t *dev, uint16_t bits);

hs_common_pci_error_t hs_common_pci_device_irq_set(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);
hs_common_pci_error_t hs_common_pci_device_irq_raise(hs_common_pci_device_t *dev,
        uint32_t vector);
hs_common_pci_error_t hs_common_pci_device_irq_lower(hs_common_pci_device_t *dev,
        uint32_t vector);
bool hs_common_pci_device_intx_level_get(const hs_common_pci_device_t *dev);


/* Config setter/getter APIs */
void hs_common_pci_device_config_init(hs_common_pci_device_config_t *cfg);
void hs_common_pci_device_config_ops_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_device_ops_t *ops, void *usr);
void hs_common_pci_device_config_ops_get(const hs_common_pci_device_config_t *cfg, const hs_common_pci_device_ops_t **ops, void **usr);
void hs_common_pci_device_config_mem_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_device_config_mem_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_device_config_lock_set(hs_common_pci_device_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_device_config_lock_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_device_config_msi_set(hs_common_pci_device_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_device_config_msi_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_device_config_intx_set(hs_common_pci_device_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_device_config_intx_get(const hs_common_pci_device_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_device_config_ids_set(hs_common_pci_device_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_device_config_ids_get(const hs_common_pci_device_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_device_config_class_set(hs_common_pci_device_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if);
void hs_common_pci_device_config_class_get(const hs_common_pci_device_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if);
void hs_common_pci_device_config_header_set(hs_common_pci_device_config_t *cfg, uint8_t header_type, uint8_t interrupt_pin);
void hs_common_pci_device_config_header_get(const hs_common_pci_device_config_t *cfg, uint8_t *header_type, uint8_t *interrupt_pin);
void hs_common_pci_device_config_multifunction_set(hs_common_pci_device_config_t *cfg, bool multifunction);
bool hs_common_pci_device_config_multifunction_get(const hs_common_pci_device_config_t *cfg);
void hs_common_pci_device_config_config_size_set(hs_common_pci_device_config_t *cfg, uint32_t config_size);
uint32_t hs_common_pci_device_config_config_size_get(const hs_common_pci_device_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_DEVICE_H__
