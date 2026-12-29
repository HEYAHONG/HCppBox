/***************************************************************
 * Name:      pci_pcie.h
 * Purpose:   声明PCIe Capability接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_PCIE_H__
#define __HS_COMMON_PCI_CORE_PCI_PCIE_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_device;

typedef enum
{
    HS_COMMON_PCI_PCIE_TYPE_ENDPOINT = 0,
    HS_COMMON_PCI_PCIE_TYPE_LEGACY_ENDPOINT = 1,
    HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT = 4,
    HS_COMMON_PCI_PCIE_TYPE_UPSTREAM_PORT = 5,
    HS_COMMON_PCI_PCIE_TYPE_DOWNSTREAM_PORT = 6,
    HS_COMMON_PCI_PCIE_TYPE_ROOT_COMPLEX_INTEGRATED = 9
} hs_common_pci_pcie_type_t;

typedef struct hs_common_pci_pcie_config
{
    uint8_t port_type;
    uint32_t slot_implemented : 1;
    uint32_t reserved : 31;
    uint32_t device_cap;
    uint16_t device_ctl;
    uint16_t device_ctl_wmask;
    uint32_t link_cap;
    uint16_t link_ctl;
    uint16_t link_ctl_wmask;
    uint16_t link_status;
    uint32_t slot_cap;
    uint16_t slot_ctl;
    uint16_t slot_ctl_wmask;
    uint16_t slot_status;
    uint16_t root_ctl;
    uint16_t root_ctl_wmask;
    uint16_t root_cap;
    uint32_t root_status;
    uint32_t device_cap2;
    uint16_t device_ctl2;
    uint16_t device_ctl2_wmask;
    uint16_t device_status2;
    uint32_t link_cap2;
    uint16_t link_ctl2;
    uint16_t link_ctl2_wmask;
    uint16_t link_status2;
} hs_common_pci_pcie_config_t;

/**
 * \brief 初始化PCIe 能力实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \param cap_offset cap_offset 偏移参数
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_pcie_init(struct hs_common_pci_device *dev,
        const hs_common_pci_pcie_config_t *cfg, uint8_t *cap_offset);


/* Config setter/getter APIs */
/**
 * \brief 将PCIe 能力配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_pcie_config_init(hs_common_pci_pcie_config_t *cfg);
/**
 * \brief 设置PCIe 能力配置中的 type 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param port_type 端口类型
 */
void hs_common_pci_pcie_config_type_set(hs_common_pci_pcie_config_t *cfg, uint8_t port_type);
/**
 * \brief 读取PCIe 能力配置中的 type 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_pcie_config_type_get(const hs_common_pci_pcie_config_t *cfg);
/**
 * \brief 设置PCIe 能力配置中的 slot_implemented 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param slot_implemented 是否实现插槽
 */
void hs_common_pci_pcie_config_slot_implemented_set(hs_common_pci_pcie_config_t *cfg, bool slot_implemented);
/**
 * \brief 读取PCIe 能力配置中的 slot_implemented 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_pcie_config_slot_implemented_get(const hs_common_pci_pcie_config_t *cfg);
/**
 * \brief 设置PCIe 能力配置中的 device 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param device_cap device_cap 参数
 * \param device_ctl device_ctl 参数
 * \param device_ctl_wmask device_ctl_wmask 参数
 */
void hs_common_pci_pcie_config_device_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap, uint16_t device_ctl, uint16_t device_ctl_wmask);
/**
 * \brief 读取PCIe 能力配置中的 device 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param device_cap 设备能力字1
 * \param device_ctl 设备控制字1
 * \param device_ctl_wmask 设备控制字1可写掩码
 */
void hs_common_pci_pcie_config_device_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap, uint16_t *device_ctl, uint16_t *device_ctl_wmask);
/**
 * \brief 设置PCIe 能力配置中的 device2 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param device_cap2 device_cap2 参数
 * \param device_ctl2 device_ctl2 参数
 * \param device_ctl2_wmask device_ctl2_wmask 参数
 * \param device_status2 device_status2 参数
 */
void hs_common_pci_pcie_config_device2_set(hs_common_pci_pcie_config_t *cfg, uint32_t device_cap2, uint16_t device_ctl2, uint16_t device_ctl2_wmask, uint16_t device_status2);
/**
 * \brief 读取PCIe 能力配置中的 device2 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param device_cap2 device_cap2 参数
 * \param device_ctl2 device_ctl2 参数
 * \param device_ctl2_wmask device_ctl2_wmask 参数
 * \param device_status2 device_status2 参数
 */
void hs_common_pci_pcie_config_device2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *device_cap2, uint16_t *device_ctl2, uint16_t *device_ctl2_wmask, uint16_t *device_status2);
/**
 * \brief 设置PCIe 能力配置中的 link 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param link_cap link_cap 参数
 * \param link_ctl link_ctl 参数
 * \param link_ctl_wmask link_ctl_wmask 参数
 * \param link_status link_status 参数
 */
void hs_common_pci_pcie_config_link_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap, uint16_t link_ctl, uint16_t link_ctl_wmask, uint16_t link_status);
/**
 * \brief 读取PCIe 能力配置中的 link 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param link_cap link_cap 参数
 * \param link_ctl link_ctl 参数
 * \param link_ctl_wmask link_ctl_wmask 参数
 * \param link_status link_status 参数
 */
void hs_common_pci_pcie_config_link_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap, uint16_t *link_ctl, uint16_t *link_ctl_wmask, uint16_t *link_status);
/**
 * \brief 设置PCIe 能力配置中的 link2 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param link_cap2 link_cap2 参数
 * \param link_ctl2 link_ctl2 参数
 * \param link_ctl2_wmask link_ctl2_wmask 参数
 * \param link_status2 link_status2 参数
 */
void hs_common_pci_pcie_config_link2_set(hs_common_pci_pcie_config_t *cfg, uint32_t link_cap2, uint16_t link_ctl2, uint16_t link_ctl2_wmask, uint16_t link_status2);
/**
 * \brief 读取PCIe 能力配置中的 link2 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param link_cap2 link_cap2 参数
 * \param link_ctl2 link_ctl2 参数
 * \param link_ctl2_wmask link_ctl2_wmask 参数
 * \param link_status2 link_status2 参数
 */
void hs_common_pci_pcie_config_link2_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *link_cap2, uint16_t *link_ctl2, uint16_t *link_ctl2_wmask, uint16_t *link_status2);
/**
 * \brief 设置PCIe 能力配置中的 slot 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param slot_cap slot_cap 参数
 * \param slot_ctl slot_ctl 参数
 * \param slot_ctl_wmask slot_ctl_wmask 参数
 * \param slot_status slot_status 参数
 */
void hs_common_pci_pcie_config_slot_set(hs_common_pci_pcie_config_t *cfg, uint32_t slot_cap, uint16_t slot_ctl, uint16_t slot_ctl_wmask, uint16_t slot_status);
/**
 * \brief 读取PCIe 能力配置中的 slot 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param slot_cap slot_cap 参数
 * \param slot_ctl slot_ctl 参数
 * \param slot_ctl_wmask slot_ctl_wmask 参数
 * \param slot_status slot_status 参数
 */
void hs_common_pci_pcie_config_slot_get(const hs_common_pci_pcie_config_t *cfg, uint32_t *slot_cap, uint16_t *slot_ctl, uint16_t *slot_ctl_wmask, uint16_t *slot_status);
/**
 * \brief 设置PCIe 能力配置中的 root 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param root_ctl root_ctl 参数
 * \param root_ctl_wmask root_ctl_wmask 参数
 * \param root_cap root_cap 参数
 * \param root_status root_status 参数
 */
void hs_common_pci_pcie_config_root_set(hs_common_pci_pcie_config_t *cfg, uint16_t root_ctl, uint16_t root_ctl_wmask, uint16_t root_cap, uint32_t root_status);
/**
 * \brief 读取PCIe 能力配置中的 root 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param root_ctl root_ctl 参数
 * \param root_ctl_wmask root_ctl_wmask 参数
 * \param root_cap root_cap 参数
 * \param root_status root_status 参数
 */
void hs_common_pci_pcie_config_root_get(const hs_common_pci_pcie_config_t *cfg, uint16_t *root_ctl, uint16_t *root_ctl_wmask, uint16_t *root_cap, uint32_t *root_status);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_PCIE_H__
