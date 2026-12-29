/***************************************************************
 * Name:      pci_internal.h
 * Purpose:   声明PCI/PCIe内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
#define __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
#include "pci_device.h"
#include "pci_bus.h"
#include "pci_bridge.h"
#include "pci_host.h"

/**
 * \brief 读取PCI BAR相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param slot slot 参数
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_bar_config_read_locked(hs_common_pci_device_t *dev, uint8_t slot);
/**
 * \brief 写入PCI BAR相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param slot slot 参数
 * \param data 写入数据
 */
void hs_common_pci_bar_config_write_locked(hs_common_pci_device_t *dev,
        uint8_t slot, uint32_t data);
/**
 * \brief 读取PCI BAR相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_bar_rom_config_read_locked(hs_common_pci_device_t *dev);
/**
 * \brief 写入PCI BAR相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param data 写入数据
 */
void hs_common_pci_bar_rom_config_write_locked(hs_common_pci_device_t *dev,
        uint32_t data);

/**
 * \brief 更新组件状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_irq_update_intx_locked(hs_common_pci_device_t *dev);
/**
 * \brief 设置组件相关参数
 * \param dev 设备实例指针，可为空
 * \param vector 中断向量号
 * \param level 电平状态，true 表示高电平
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_irq_set_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);

/**
 * \brief 执行PCI MSI公开接口操作
 * \param dev 设备实例指针，可为空
 * \param vector 中断向量号
 * \param level 电平状态，true 表示高电平
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_msi_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);
/**
 * \brief 刷新PCI MSI待处理状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_msi_flush_pending_locked(hs_common_pci_device_t *dev);
/**
 * \brief 复位PCI MSI实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_msi_reset_locked(hs_common_pci_device_t *dev);

/**
 * \brief 执行PCI MSI-X公开接口操作
 * \param dev 设备实例指针，可为空
 * \param vector 中断向量号
 * \param level 电平状态，true 表示高电平
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_msix_send_vector_locked(hs_common_pci_device_t *dev,
        uint32_t vector, bool level);
/**
 * \brief 刷新PCI MSI-X待处理状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_msix_flush_pending_locked(hs_common_pci_device_t *dev);
/**
 * \brief 复位PCI MSI-X实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_msix_reset_locked(hs_common_pci_device_t *dev);
/**
 * \brief 读取PCI MSI-X相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param bar BAR 索引
 * \param offset 寄存器/配置空间字节偏移
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \param err err 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_msix_bar_read_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t *value, hs_common_pci_error_t *err);
/**
 * \brief 写入PCI MSI-X相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param bar BAR 索引
 * \param offset 寄存器/配置空间字节偏移
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \param err err 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_msix_bar_write_locked(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data, hs_common_pci_error_t *err);

/**
 * \brief 执行PCI 主机桥公开接口操作
 * \param host 主机桥实例指针，可为空
 * \param bus 总线实例指针，可为空
 * \param dev 设备实例指针，可为空
 * \param pin_index 中断引脚索引（从0开始）
 * \param level 电平状态
 */
void hs_common_pci_host_intx_route(hs_common_pci_host_t *host,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev,
        uint8_t pin_index, bool level);
/**
 * \brief 执行PCI 总线公开接口操作
 * \param bus 总线实例指针，可为空
 * \param host 主机桥实例指针，可为空
 */
void hs_common_pci_bus_propagate_host(hs_common_pci_bus_t *bus,
        hs_common_pci_host_t *host);

#endif // __HS_COMMON_PCI_CORE_PCI_INTERNAL_H__
