/***************************************************************
 * Name:      virtio_mmio_v3.h
 * Purpose:   声明virtio MMIO Version 3接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V3_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V3_H__
#include "virtio_mmio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

void hs_common_virtio_mmio_v3_status_zero_locked(hs_common_virtio_mmio_t *mmio);
void hs_common_virtio_mmio_v3_queue_reset_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q);
void hs_common_virtio_mmio_v3_process_pending_locked(hs_common_virtio_mmio_t *mmio);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V3_H__
