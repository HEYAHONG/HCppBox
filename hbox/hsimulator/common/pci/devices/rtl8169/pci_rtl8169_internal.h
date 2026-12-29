/***************************************************************
 * Name:      pci_rtl8169_internal.h
 * Purpose:   声明RTL8169内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
#include "pci_rtl8169.h"

/**
 * \brief 读取RTL8169相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param word_offset word_offset 偏移参数
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_rtl8169_reg_read32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset);
/**
 * \brief 写入RTL8169相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param word_offset word_offset 偏移参数
 * \param data 写入数据
 * \param byte_mask byte_mask 掩码参数
 */
void hs_common_pci_rtl8169_reg_write32_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t word_offset, uint32_t data, uint8_t byte_mask);
/**
 * \brief 更新RTL8169状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_irq_update_locked(hs_common_pci_rtl8169_t *dev);
/**
 * \brief 复位RTL8169实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_reset_locked(hs_common_pci_rtl8169_t *dev);

/**
 * \brief 复位RTL8169实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_phy_reset_locked(hs_common_pci_rtl8169_t *dev);
/**
 * \brief 读取RTL8169相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param reg 寄存器编号
 * \return 返回对应数值或状态值
 */
uint16_t hs_common_pci_rtl8169_phy_read_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg);
/**
 * \brief 写入RTL8169相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param reg 寄存器编号
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_rtl8169_phy_write_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t reg, uint16_t value);
/**
 * \brief 执行RTL8169公开接口操作
 * \param dev 设备实例指针，可为空
 * \param cmd 命令/命令结构
 */
void hs_common_pci_rtl8169_phy_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd);
/**
 * \brief 执行RTL8169公开接口操作
 * \param dev 设备实例指针，可为空
 * \param cmd 命令/命令结构
 */
void hs_common_pci_rtl8169_eriar_transaction_locked(hs_common_pci_rtl8169_t *dev,
        uint32_t cmd);
/**
 * \brief 复位RTL8169实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_eeprom_reset_locked(hs_common_pci_rtl8169_t *dev);
/**
 * \brief 写入RTL8169相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param pins pins 参数
 */
void hs_common_pci_rtl8169_eeprom_write_locked(hs_common_pci_rtl8169_t *dev,
        uint8_t pins);

/**
 * \brief 执行RTL8169公开接口操作
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_tx_poll_locked(hs_common_pci_rtl8169_t *dev);
/**
 * \brief 执行RTL8169公开接口操作
 * \param dev 设备实例指针，可为空
 * \param frame frame 参数
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_rx_inject_locked(
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len);

#endif // __HS_COMMON_PCI_DEVICE_RTL8169_INTERNAL_H__
