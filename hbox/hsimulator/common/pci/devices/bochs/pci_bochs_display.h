/***************************************************************
 * Name:      pci_bochs_display.h
 * Purpose:   声明Bochs Display设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
#define __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
#include "../../pci_endpoint.h"
#include "pci_bochs_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_bochs_display_mode
{
    uint32_t width;
    uint32_t height;
    uint32_t bpp;
    uint32_t bytepp;
    uint32_t stride;
    uint32_t virt_width;
    uint32_t x_offset;
    uint32_t y_offset;
    uint64_t offset;
    uint64_t size;
    uint32_t valid : 1;
    uint32_t big_endian : 1;
    uint32_t reserved : 30;
} hs_common_pci_bochs_display_mode_t;

void hs_common_pci_bochs_display_mode_init(hs_common_pci_bochs_display_mode_t *mode);
void hs_common_pci_bochs_display_mode_geometry_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t width,
        uint32_t height, uint32_t bpp, uint32_t bytepp, uint32_t stride);
void hs_common_pci_bochs_display_mode_geometry_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *width,
        uint32_t *height, uint32_t *bpp, uint32_t *bytepp, uint32_t *stride);
void hs_common_pci_bochs_display_mode_virtual_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t virt_width,
        uint32_t x_offset, uint32_t y_offset);
void hs_common_pci_bochs_display_mode_virtual_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *virt_width,
        uint32_t *x_offset, uint32_t *y_offset);
void hs_common_pci_bochs_display_mode_memory_set(
        hs_common_pci_bochs_display_mode_t *mode, uint64_t offset, uint64_t size);
void hs_common_pci_bochs_display_mode_memory_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint64_t *offset,
        uint64_t *size);
void hs_common_pci_bochs_display_mode_flags_set(
        hs_common_pci_bochs_display_mode_t *mode, bool valid, bool big_endian);
void hs_common_pci_bochs_display_mode_flags_get(
        const hs_common_pci_bochs_display_mode_t *mode, bool *valid,
        bool *big_endian);

typedef struct hs_common_pci_bochs_display hs_common_pci_bochs_display_t;

typedef void (*hs_common_pci_bochs_display_update_callback_t)(void *usr,
        hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_mode_t *mode);

typedef struct hs_common_pci_bochs_display_config
{
    hs_common_pci_lock_t lock;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t *vram;
    size_t vram_size;
    hs_common_pci_bochs_display_update_callback_t update;
    void *update_usr;
} hs_common_pci_bochs_display_config_t;

struct hs_common_pci_bochs_display
{
    hs_common_pci_endpoint_t ep;
    uint8_t *vram;
    size_t vram_size;
    hs_common_pci_bochs_display_update_callback_t update;
    void *update_usr;
    uint16_t xres;
    uint16_t yres;
    uint16_t bpp;
    uint16_t enable;
    uint16_t bank;
    uint16_t virt_width;
    uint16_t virt_height;
    uint16_t x_offset;
    uint16_t y_offset;
    hs_common_pci_bochs_display_mode_t mode;
    struct
    {
        uint32_t initialized : 1;
        uint32_t big_endian : 1;
        uint32_t reserved : 30;
    } flags;
};

size_t hs_common_pci_bochs_display_get_size(void);
hs_common_pci_error_t hs_common_pci_bochs_display_init(
        hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_config_t *cfg);
void hs_common_pci_bochs_display_deinit(hs_common_pci_bochs_display_t *dev);
hs_common_pci_error_t hs_common_pci_bochs_display_loop(
        hs_common_pci_bochs_display_t *dev);
hs_common_pci_device_t *hs_common_pci_bochs_display_device_get(
        hs_common_pci_bochs_display_t *dev);
hs_common_pci_error_t hs_common_pci_bochs_display_mode_get(
        hs_common_pci_bochs_display_t *dev,
        hs_common_pci_bochs_display_mode_t *mode);
hs_common_pci_error_t hs_common_pci_bochs_display_vram_get(
        hs_common_pci_bochs_display_t *dev,
        const uint8_t **vram, size_t *size);


/* Config setter/getter APIs */
void hs_common_pci_bochs_display_config_init(hs_common_pci_bochs_display_config_t *cfg);
void hs_common_pci_bochs_display_config_lock_set(hs_common_pci_bochs_display_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_bochs_display_config_lock_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_bochs_display_config_ids_set(hs_common_pci_bochs_display_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_bochs_display_config_ids_get(const hs_common_pci_bochs_display_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_bochs_display_config_vram_set(hs_common_pci_bochs_display_config_t *cfg, uint8_t *vram, size_t vram_size);
void hs_common_pci_bochs_display_config_vram_get(const hs_common_pci_bochs_display_config_t *cfg, uint8_t **vram, size_t *vram_size);
void hs_common_pci_bochs_display_config_update_set(hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t callback, void *usr);
void hs_common_pci_bochs_display_config_update_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t *callback, void **usr);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
