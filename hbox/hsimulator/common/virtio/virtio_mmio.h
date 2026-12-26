/***************************************************************
 * Name:      virtio_mmio.h
 * Purpose:   声明virtio MMIO传输接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
#include "virtio_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HS_COMMON_VIRTIO_MMIO_CONFIG_BASE 0x100u
#define HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE 0xffffffffu

typedef struct hs_common_virtio_mmio
{
    hs_common_virtio_device_t *dev;
    uint32_t version;
    uint32_t device_features_sel;
    uint32_t driver_features_sel;
    uint32_t queue_sel;
    uint32_t host_features_sel;
    uint32_t guest_features_sel;
    uint32_t shm_sel;
    uint32_t guest_page_size;
    struct
    {
        uint32_t initialized : 1;
        uint32_t reset_pending : 1;
        uint32_t legacy : 1;
    } flags;
} hs_common_virtio_mmio_t;

size_t hs_common_virtio_mmio_get_size(void);
hs_common_virtio_error_t hs_common_virtio_mmio_init(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_device_t *dev, uint32_t version);
void hs_common_virtio_mmio_deinit(hs_common_virtio_mmio_t *mmio);
uint32_t hs_common_virtio_mmio_bus_read(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width);
void hs_common_virtio_mmio_bus_write(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width, uint32_t data);
hs_common_virtio_error_t hs_common_virtio_mmio_loop(hs_common_virtio_mmio_t *mmio);

/* 内部跨文件接口 */
uint32_t hs_common_virtio_mmio_regs_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset);
void hs_common_virtio_mmio_regs_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data);
uint32_t hs_common_virtio_mmio_config_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width);
void hs_common_virtio_mmio_config_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width, uint32_t data);
uint32_t hs_common_virtio_mmio_shm_reg_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset);
void hs_common_virtio_mmio_shm_sel_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t data);
bool hs_common_virtio_mmio_shm_region_get_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t shmid, uint64_t *base, uint64_t *length);
void hs_common_virtio_mmio_reset_state_locked(hs_common_virtio_mmio_t *mmio);
void hs_common_virtio_mmio_reset_sync_locked(hs_common_virtio_mmio_t *mmio);
void hs_common_virtio_mmio_reset_status_zero_locked(hs_common_virtio_mmio_t *mmio);
void hs_common_virtio_mmio_queue_reset_write_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
