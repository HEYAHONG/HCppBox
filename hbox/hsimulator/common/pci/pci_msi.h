/***************************************************************
 * Name:      pci_msi.h
 * Purpose:   声明PCI MSI接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_MSI_H__
#define __HS_COMMON_PCI_CORE_PCI_MSI_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef struct hs_common_pci_msi_config
{
    uint8_t vector_count;
    uint32_t maskable : 1;
    uint32_t reserved : 31;
} hs_common_pci_msi_config_t;

/**
 * \brief 初始化PCI MSI实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \param cap_offset cap_offset 偏移参数
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_msi_init(struct hs_common_pci_device *dev,
        const hs_common_pci_msi_config_t *cfg, uint8_t *cap_offset);
/**
 * \brief 使能PCI MSI相关功能
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_msi_enabled(const struct hs_common_pci_device *dev);


/* Config setter/getter APIs */
/**
 * \brief 将PCI MSI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_msi_config_init(hs_common_pci_msi_config_t *cfg);
/**
 * \brief 设置PCI MSI配置中的 params 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vector_count MSI 向量数量
 * \param maskable 是否支持可屏蔽 MSI
 */
void hs_common_pci_msi_config_params_set(hs_common_pci_msi_config_t *cfg, uint8_t vector_count, bool maskable);
/**
 * \brief 读取PCI MSI配置中的 params 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vector_count MSI 向量数量
 * \param maskable 是否支持可屏蔽 MSI
 */
void hs_common_pci_msi_config_params_get(const hs_common_pci_msi_config_t *cfg, uint8_t *vector_count, bool *maskable);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_MSI_H__
