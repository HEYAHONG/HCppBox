/***************************************************************
 * Name:      virtio_mmio_v2.h
 * Purpose:   声明virtio MMIO Version 2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V2_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V2_H__
#include "virtio_mmio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/**
 * \brief 同步执行 Version 2 设备复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_v2_status_zero_locked(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 同步执行 Version 2 队列复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param q 待复位的队列实例指针，不可为空
 */
void hs_common_virtio_mmio_v2_queue_reset_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V2_H__
