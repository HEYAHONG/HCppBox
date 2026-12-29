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

/**
 * \brief 读取 legacy MMIO Version 1 寄存器；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset legacy MMIO 寄存器字节偏移
 * \return 返回 legacy 寄存器值；未知偏移返回0
 */
uint32_t hs_common_virtio_mmio_v1_read_locked(hs_common_virtio_mmio_t *mmio, uint32_t offset);
/**
 * \brief 写入 legacy MMIO Version 1 寄存器；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset legacy MMIO 寄存器字节偏移
 * \param data 写入的32位数据
 */
void hs_common_virtio_mmio_v1_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data);
/**
 * \brief 同步执行 Version 1 legacy 设备复位；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_v1_status_zero_locked(hs_common_virtio_mmio_t *mmio);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_V1_H__
