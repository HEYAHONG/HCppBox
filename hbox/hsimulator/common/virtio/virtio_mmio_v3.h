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

/**
 * \brief 按 Version 3 语义启动同步或异步设备复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_v3_status_zero_locked(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 按 Version 3 语义启动异步队列复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param q 待复位的队列实例指针，不可为空
 */
void hs_common_virtio_mmio_v3_queue_reset_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q);
/**
 * \brief 在 loop 中处理 Version 3 待完成复位与队列复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \note 需在 mmio_loop 持锁上下文中调用，完成设备复位或队列复位并清 pending。
 */
void hs_common_virtio_mmio_v3_process_pending_locked(hs_common_virtio_mmio_t *mmio);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V3_H__
