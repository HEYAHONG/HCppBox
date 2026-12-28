/***************************************************************
 * Name:      pci_config_api_dev1.c
 * Purpose:   实现EDU/Bochs/RTL8169配置访问器
 **************************************************************/
#include "devices/edu/pci_edu.h"
#include "devices/bochs/pci_bochs_display.h"
#include "devices/rtl8169/pci_rtl8169.h"
#include <string.h>

/* pci_edu */
void hs_common_pci_edu_config_init(hs_common_pci_edu_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_edu_config_mem_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_edu_config_mem_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_edu_config_lock_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_edu_config_lock_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_edu_config_msi_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_edu_config_msi_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_edu_config_intx_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_edu_config_intx_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_edu_config_ids_set(hs_common_pci_edu_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_edu_config_ids_get(const hs_common_pci_edu_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_edu_config_dma_mask_set(hs_common_pci_edu_config_t *cfg, uint64_t dma_mask)
{
    if(cfg == NULL) return;
    cfg->dma_mask = dma_mask;
}

uint64_t hs_common_pci_edu_config_dma_mask_get(const hs_common_pci_edu_config_t *cfg)
{
    return cfg != NULL ? cfg->dma_mask : 0;
}

void hs_common_pci_edu_config_fact_steps_set(hs_common_pci_edu_config_t *cfg, uint32_t fact_steps)
{
    if(cfg == NULL) return;
    cfg->fact_steps = fact_steps;
}

uint32_t hs_common_pci_edu_config_fact_steps_get(const hs_common_pci_edu_config_t *cfg)
{
    return cfg != NULL ? cfg->fact_steps : 0;
}

/* pci_bochs_display */
void hs_common_pci_bochs_display_config_init(hs_common_pci_bochs_display_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_bochs_display_config_lock_set(hs_common_pci_bochs_display_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_bochs_display_config_lock_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_bochs_display_config_ids_set(hs_common_pci_bochs_display_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_bochs_display_config_ids_get(const hs_common_pci_bochs_display_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_bochs_display_config_vram_set(hs_common_pci_bochs_display_config_t *cfg, uint8_t *vram, size_t vram_size)
{
    if(cfg == NULL) return;
    cfg->vram = vram;
    cfg->vram_size = vram_size;
}

void hs_common_pci_bochs_display_config_vram_get(const hs_common_pci_bochs_display_config_t *cfg, uint8_t **vram, size_t *vram_size)
{
    if(cfg == NULL) return;
    if(vram != NULL) *vram = cfg->vram;
    if(vram_size != NULL) *vram_size = cfg->vram_size;
}

void hs_common_pci_bochs_display_config_update_set(hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->update = callback;
    cfg->update_usr = usr;
}

void hs_common_pci_bochs_display_config_update_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->update;
    if(usr != NULL) *usr = cfg->update_usr;
}

/* pci_bochs_display_mode */
void hs_common_pci_bochs_display_mode_init(hs_common_pci_bochs_display_mode_t *mode)
{
    if(mode == NULL) return;
    memset(mode, 0, sizeof(*mode));
}

void hs_common_pci_bochs_display_mode_geometry_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t width,
        uint32_t height, uint32_t bpp, uint32_t bytepp, uint32_t stride)
{
    if(mode == NULL) return;
    mode->width = width;
    mode->height = height;
    mode->bpp = bpp;
    mode->bytepp = bytepp;
    mode->stride = stride;
}

void hs_common_pci_bochs_display_mode_geometry_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *width,
        uint32_t *height, uint32_t *bpp, uint32_t *bytepp, uint32_t *stride)
{
    if(mode == NULL) return;
    if(width != NULL) *width = mode->width;
    if(height != NULL) *height = mode->height;
    if(bpp != NULL) *bpp = mode->bpp;
    if(bytepp != NULL) *bytepp = mode->bytepp;
    if(stride != NULL) *stride = mode->stride;
}

void hs_common_pci_bochs_display_mode_virtual_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t virt_width,
        uint32_t x_offset, uint32_t y_offset)
{
    if(mode == NULL) return;
    mode->virt_width = virt_width;
    mode->x_offset = x_offset;
    mode->y_offset = y_offset;
}

void hs_common_pci_bochs_display_mode_virtual_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *virt_width,
        uint32_t *x_offset, uint32_t *y_offset)
{
    if(mode == NULL) return;
    if(virt_width != NULL) *virt_width = mode->virt_width;
    if(x_offset != NULL) *x_offset = mode->x_offset;
    if(y_offset != NULL) *y_offset = mode->y_offset;
}

void hs_common_pci_bochs_display_mode_memory_set(
        hs_common_pci_bochs_display_mode_t *mode, uint64_t offset, uint64_t size)
{
    if(mode == NULL) return;
    mode->offset = offset;
    mode->size = size;
}

void hs_common_pci_bochs_display_mode_memory_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint64_t *offset,
        uint64_t *size)
{
    if(mode == NULL) return;
    if(offset != NULL) *offset = mode->offset;
    if(size != NULL) *size = mode->size;
}

void hs_common_pci_bochs_display_mode_flags_set(
        hs_common_pci_bochs_display_mode_t *mode, bool valid, bool big_endian)
{
    if(mode == NULL) return;
    mode->valid = valid ? 1u : 0u;
    mode->big_endian = big_endian ? 1u : 0u;
}

void hs_common_pci_bochs_display_mode_flags_get(
        const hs_common_pci_bochs_display_mode_t *mode, bool *valid,
        bool *big_endian)
{
    if(mode == NULL) return;
    if(valid != NULL) *valid = mode->valid != 0;
    if(big_endian != NULL) *big_endian = mode->big_endian != 0;
}

/* pci_rtl8169 */
void hs_common_pci_rtl8169_config_init(hs_common_pci_rtl8169_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_rtl8169_config_mem_set(hs_common_pci_rtl8169_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_rtl8169_config_mem_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_rtl8169_config_lock_set(hs_common_pci_rtl8169_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_rtl8169_config_lock_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_rtl8169_config_msi_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_rtl8169_config_msi_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_rtl8169_config_intx_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_rtl8169_config_intx_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_rtl8169_config_ids_set(hs_common_pci_rtl8169_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_rtl8169_config_ids_get(const hs_common_pci_rtl8169_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_rtl8169_config_mac_set(hs_common_pci_rtl8169_config_t *cfg, const uint8_t mac[6])
{
    if(cfg == NULL || mac == NULL) return;
    memcpy(cfg->mac, mac, 6);
}

void hs_common_pci_rtl8169_config_mac_get(const hs_common_pci_rtl8169_config_t *cfg, uint8_t mac[6])
{
    if(cfg == NULL || mac == NULL) return;
    memcpy(mac, cfg->mac, 6);
}

void hs_common_pci_rtl8169_config_tx_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_rtl8169_tx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->tx = callback;
    cfg->tx_usr = usr;
}

void hs_common_pci_rtl8169_config_tx_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_rtl8169_tx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->tx;
    if(usr != NULL) *usr = cfg->tx_usr;
}

void hs_common_pci_rtl8169_config_msi_enable_set(hs_common_pci_rtl8169_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_rtl8169_config_msi_enable_get(const hs_common_pci_rtl8169_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

void hs_common_pci_rtl8169_config_link_down_set(hs_common_pci_rtl8169_config_t *cfg, bool link_down)
{
    if(cfg == NULL) return;
    cfg->link_down = link_down ? 1u : 0u;
}

bool hs_common_pci_rtl8169_config_link_down_get(const hs_common_pci_rtl8169_config_t *cfg)
{
    return cfg != NULL && cfg->link_down != 0;
}

