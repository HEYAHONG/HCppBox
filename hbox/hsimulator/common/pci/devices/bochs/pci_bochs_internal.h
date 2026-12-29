/***************************************************************
 * Name:      pci_bochs_internal.h
 * Purpose:   声明Bochs Display内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
#include "pci_bochs_display.h"

/**
 * \brief 执行组件公开接口操作
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_bochs_defaults_locked(hs_common_pci_bochs_display_t *dev);
/**
 * \brief 更新组件状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_bochs_mode_update_locked(hs_common_pci_bochs_display_t *dev);
/**
 * \brief 读取组件相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param offset 寄存器/配置空间字节偏移
 * \return 返回对应数值或状态值
 */
uint16_t hs_common_pci_bochs_vbe_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset);
/**
 * \brief 写入组件相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param offset 寄存器/配置空间字节偏移
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bochs_vbe_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint16_t value);
/**
 * \brief 读取组件相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param offset 偏移量
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_bochs_qext_read_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset);
/**
 * \brief 写入组件相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param offset 寄存器/配置空间字节偏移
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bochs_qext_write_locked(hs_common_pci_bochs_display_t *dev,
        uint32_t offset, uint32_t value);

#endif // __HS_COMMON_PCI_DEVICE_BOCHS_INTERNAL_H__
