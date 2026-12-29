/***************************************************************
 * Name:      pci_bar.h
 * Purpose:   声明PCI BAR接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BAR_H__
#define __HS_COMMON_PCI_CORE_PCI_BAR_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_bar
{
    uint64_t size;
    uint64_t addr;
    struct
    {
        uint32_t present : 1;
        uint32_t is_io : 1;
        uint32_t is_64 : 1;
        uint32_t prefetch : 1;
        uint32_t upper : 1;
        uint32_t probe : 1;
        uint32_t reserved : 26;
    } flags;
} hs_common_pci_bar_t;

/**
 * \brief 添加PCI BAR对象
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \param size 大小（字节）
 * \param flags 标志位
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bar_add(struct hs_common_pci_device *dev,
        uint8_t index, uint64_t size, uint32_t flags);
/**
 * \brief 移除PCI BAR对象
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bar_remove(struct hs_common_pci_device *dev,
        uint8_t index);
/**
 * \brief 添加PCI BAR对象
 * \param dev 设备实例指针，可为空
 * \param size 大小（字节）
 * \param flags 标志位
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bar_rom_add(struct hs_common_pci_device *dev,
        uint64_t size, uint32_t flags);
/**
 * \brief 移除PCI BAR对象
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bar_rom_remove(struct hs_common_pci_device *dev);
/**
 * \brief 添加PCI BAR对象
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_bar_addr_get(struct hs_common_pci_device *dev, uint8_t index);
/**
 * \brief 读取PCI BAR相关状态/参数
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_bar_size_get(struct hs_common_pci_device *dev, uint8_t index);
/**
 * \brief 查询指定 BAR 是否已注册存在
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_bar_present(struct hs_common_pci_device *dev, uint8_t index);
/**
 * \brief 使能PCI BAR相关功能
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_bar_rom_enabled(struct hs_common_pci_device *dev);

/**
 * \brief 读取PCI 设备相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param bar BAR 索引
 * \param offset 寄存器/配置空间字节偏移
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_device_bar_read(struct hs_common_pci_device *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t *value);
/**
 * \brief 写入PCI 设备相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param bar BAR 索引
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_device_bar_write(struct hs_common_pci_device *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BAR_H__
