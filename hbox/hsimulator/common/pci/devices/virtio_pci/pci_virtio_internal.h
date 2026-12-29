/***************************************************************
 * Name:      pci_virtio_internal.h
 * Purpose:   声明virtio-pci内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
#include "pci_virtio.h"

/**
 * \brief 执行Virtio PCI公开接口操作
 * \param device_id 设备 ID
 * \param class_code PCI 类代码
 * \param subclass PCI 子类代码
 * \param prog_if 编程接口号
 */
void hs_common_pci_virtio_default_class(uint8_t device_id, uint8_t *class_code,
        uint8_t *subclass, uint8_t *prog_if);
/**
 * \brief 添加Virtio PCI对象
 * \param dev 设备实例指针，可为空
 * \param cfg_type cfg_type 参数
 * \param offset 偏移量
 * \param length 请求数据长度
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_virtio_add_vendor_cap(
        hs_common_pci_device_t *dev, uint8_t cfg_type, uint32_t offset,
        uint32_t length);
/**
 * \brief 读取Virtio PCI相关数据/寄存器
 * \param pdev PCI 设备实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_virtio_common_read_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width);
/**
 * \brief 写入Virtio PCI相关数据/寄存器
 * \param pdev PCI 设备实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 */
void hs_common_pci_virtio_common_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data);
/**
 * \brief 读取Virtio PCI相关数据/寄存器
 * \param pdev PCI 设备实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_virtio_config_read_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width);
/**
 * \brief 写入Virtio PCI相关数据/寄存器
 * \param pdev PCI 设备实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 */
void hs_common_pci_virtio_config_write_locked(hs_common_pci_virtio_t *pdev,
        uint32_t offset, uint8_t width, uint64_t data);

#endif // __HS_COMMON_PCI_DEVICE_VIRTIO_INTERNAL_H__
