/***************************************************************
 * Name:      pci_ac97.h
 * Purpose:   声明AC97 PCI音频控制器设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_AC97_H__
#define __HS_COMMON_PCI_DEVICE_AC97_H__
#include "../../pci_endpoint.h"
#include "pci_ac97_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_ac97 hs_common_pci_ac97_t;

typedef struct hs_common_pci_ac97_backend
{
    void *usr;
    bool (*pcm_out)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
            const uint8_t *buf, size_t len, uint32_t rate);
    bool (*pcm_in)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
            uint8_t *buf, size_t len, uint32_t rate);
} hs_common_pci_ac97_backend_t;

void hs_common_pci_ac97_backend_init(hs_common_pci_ac97_backend_t *backend);
void hs_common_pci_ac97_backend_callbacks_set(hs_common_pci_ac97_backend_t *backend,
        bool (*pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (*pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void *usr);
void hs_common_pci_ac97_backend_callbacks_get(const hs_common_pci_ac97_backend_t *backend,
        bool (**pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (**pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void **usr);

typedef struct hs_common_pci_ac97_config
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
    const hs_common_pci_ac97_backend_t *backend;
    uint32_t max_bdl_per_loop;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_ac97_config_t;

typedef struct hs_common_pci_ac97_channel
{
    uint32_t bdbar;
    uint8_t civ;
    uint8_t lvi;
    uint16_t sr;
    uint16_t picb;
    uint8_t piv;
    uint8_t cr;
} hs_common_pci_ac97_channel_t;

struct hs_common_pci_ac97
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_ac97_backend_t backend;
    uint16_t mixer[HS_COMMON_PCI_AC97_MIX_REG_MAX];
    hs_common_pci_ac97_channel_t ch[HS_COMMON_PCI_AC97_CH_MAX];
    uint32_t glob_cnt;
    uint32_t glob_sta;
    uint32_t cas;
    uint8_t dma_buf[HS_COMMON_PCI_AC97_BUF_SIZE];
    uint32_t max_bdl_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t irq_level : 1;
        uint32_t reserved : 29;
    } flags;
};

size_t hs_common_pci_ac97_get_size(void);
hs_common_pci_error_t hs_common_pci_ac97_init(hs_common_pci_ac97_t *dev,
        const hs_common_pci_ac97_config_t *cfg);
void hs_common_pci_ac97_deinit(hs_common_pci_ac97_t *dev);
hs_common_pci_error_t hs_common_pci_ac97_loop(hs_common_pci_ac97_t *dev);
hs_common_pci_device_t *hs_common_pci_ac97_device_get(hs_common_pci_ac97_t *dev);


/* Config setter/getter APIs */
void hs_common_pci_ac97_config_init(hs_common_pci_ac97_config_t *cfg);
void hs_common_pci_ac97_config_mem_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_guest_mem_t *value);
void hs_common_pci_ac97_config_mem_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_guest_mem_t *value);
void hs_common_pci_ac97_config_lock_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_lock_t *value);
void hs_common_pci_ac97_config_lock_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_lock_t *value);
void hs_common_pci_ac97_config_msi_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
void hs_common_pci_ac97_config_msi_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
void hs_common_pci_ac97_config_intx_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
void hs_common_pci_ac97_config_intx_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
void hs_common_pci_ac97_config_ids_set(hs_common_pci_ac97_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
void hs_common_pci_ac97_config_ids_get(const hs_common_pci_ac97_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
void hs_common_pci_ac97_config_backend_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_ac97_backend_t *value);
const hs_common_pci_ac97_backend_t *hs_common_pci_ac97_config_backend_get(const hs_common_pci_ac97_config_t *cfg);
void hs_common_pci_ac97_config_max_bdl_per_loop_set(hs_common_pci_ac97_config_t *cfg, uint32_t max_bdl_per_loop);
uint32_t hs_common_pci_ac97_config_max_bdl_per_loop_get(const hs_common_pci_ac97_config_t *cfg);
void hs_common_pci_ac97_config_msi_enable_set(hs_common_pci_ac97_config_t *cfg, bool msi_enable);
bool hs_common_pci_ac97_config_msi_enable_get(const hs_common_pci_ac97_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_AC97_H__
