/***************************************************************
 * Name:      virtio_mmio_v1.h
 * Purpose:   声明virtio MMIO Version 1 legacy接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V1_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V1_H__
#include "virtio_mmio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

uint32_t hs_common_virtio_mmio_v1_read_locked(hs_common_virtio_mmio_t *mmio, uint32_t offset);
void hs_common_virtio_mmio_v1_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data);
void hs_common_virtio_mmio_v1_status_zero_locked(hs_common_virtio_mmio_t *mmio);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V1_H__
