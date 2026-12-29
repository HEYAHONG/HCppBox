/***************************************************************
 * Name:      pci_msix.h
 * Purpose:   声明PCI MSI-X接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_MSIX_H__
#define __HS_COMMON_PCI_CORE_PCI_MSIX_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_msix_config
{
    uint8_t entries;
    uint8_t table_bar;
    uint32_t table_offset;
    uint8_t pba_bar;
    uint32_t pba_offset;
} hs_common_pci_msix_config_t;

/**
 * \brief 初始化PCI MSI-X实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_msix_init(struct hs_common_pci_device *dev,
        const hs_common_pci_msix_config_t *cfg);
/**
 * \brief 使能PCI MSI-X相关功能
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_msix_enabled(const struct hs_common_pci_device *dev);
/**
 * \brief 读取PCI MSI-X相关状态/参数
 * \param dev 设备实例指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_msix_entries_get(const struct hs_common_pci_device *dev);


/* Config setter/getter APIs */
/**
 * \brief 将PCI MSI-X配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_msix_config_init(hs_common_pci_msix_config_t *cfg);
/**
 * \brief 设置PCI MSI-X配置中的 table 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param entries 表项数量
 * \param table_bar MSI-X 表 BAR 索引
 * \param table_offset MSI-X 表偏移
 */
void hs_common_pci_msix_config_table_set(hs_common_pci_msix_config_t *cfg, uint8_t entries, uint8_t table_bar, uint32_t table_offset);
/**
 * \brief 读取PCI MSI-X配置中的 table 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param entries 表项数量
 * \param table_bar MSI-X 表 BAR 索引
 * \param table_offset MSI-X 表偏移
 */
void hs_common_pci_msix_config_table_get(const hs_common_pci_msix_config_t *cfg, uint8_t *entries, uint8_t *table_bar, uint32_t *table_offset);
/**
 * \brief 设置PCI MSI-X配置中的 pba 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param pba_bar MSI-X PBA BAR 索引
 * \param pba_offset MSI-X PBA 偏移
 */
void hs_common_pci_msix_config_pba_set(hs_common_pci_msix_config_t *cfg, uint8_t pba_bar, uint32_t pba_offset);
/**
 * \brief 读取PCI MSI-X配置中的 pba 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param pba_bar MSI-X PBA BAR 索引
 * \param pba_offset MSI-X PBA 偏移
 */
void hs_common_pci_msix_config_pba_get(const hs_common_pci_msix_config_t *cfg, uint8_t *pba_bar, uint32_t *pba_offset);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_MSIX_H__
