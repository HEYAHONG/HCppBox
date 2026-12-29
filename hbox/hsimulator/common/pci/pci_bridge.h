/***************************************************************
 * Name:      pci_bridge.h
 * Purpose:   声明PCI桥/PCIe端口接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
#define __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
#include "pci_endpoint.h"
#include "pci_bus.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HS_COMMON_PCI_BRIDGE_TYPE_PCI = 0,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT = 1,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM = 2,
    HS_COMMON_PCI_BRIDGE_TYPE_PCIE_DOWNSTREAM = 3
} hs_common_pci_bridge_type_t;

typedef struct hs_common_pci_bridge_config
{
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    hs_common_pci_bridge_type_t type;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t secondary_bus;
    uint8_t subordinate_bus;
    uint32_t config_size;
    hs_common_pci_pcie_config_t pcie_cfg;
} hs_common_pci_bridge_config_t;

typedef struct hs_common_pci_bridge
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_bus_t child_bus;
    hs_common_pci_bus_t *parent_bus;
    uint8_t devfn;
    hs_common_pci_bridge_type_t type;
    uint64_t mem_base;
    uint64_t mem_limit;
    uint64_t pref_base;
    uint64_t pref_limit;
    uint16_t io_base;
    uint16_t io_limit;
    struct
    {
        uint32_t initialized : 1;
        uint32_t child_linked : 1;
        uint32_t attached : 1;
        uint32_t secondary_reset_active : 1;
        uint32_t secondary_reset_pending : 1;
        uint32_t pcie : 1;
        uint32_t reserved : 26;
    } flags;
} hs_common_pci_bridge_t;

/**
 * \brief 获取PCI 桥结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_bridge_get_size(void);
/**
 * \brief 初始化PCI 桥实例
 * \param bridge 桥实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bridge_init(hs_common_pci_bridge_t *bridge,
        const hs_common_pci_bridge_config_t *cfg);
/**
 * \brief 释放并清零PCI 桥实例
 * \param bridge 桥实例指针，可为空
 */
void hs_common_pci_bridge_deinit(hs_common_pci_bridge_t *bridge);
/**
 * \brief 推进PCI 桥内部状态并处理待完成事件
 * \param bridge 桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bridge_loop(hs_common_pci_bridge_t *bridge);
/**
 * \brief 挂载PCI 桥对象
 * \param bridge 桥实例指针，可为空
 * \param parent_bus parent_bus 参数
 * \param devfn 设备功能号
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bridge_attach(hs_common_pci_bridge_t *bridge,
        hs_common_pci_bus_t *parent_bus, uint8_t devfn);
/**
 * \brief 卸载PCI 桥对象
 * \param bridge 桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bridge_detach(hs_common_pci_bridge_t *bridge);
/**
 * \brief 获取PCI 桥子总线指针
 * \param bridge 桥实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_bus_t *hs_common_pci_bridge_child_bus_get(hs_common_pci_bridge_t *bridge);


/* Config setter/getter APIs */
/**
 * \brief 将PCI 桥配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_bridge_config_init(hs_common_pci_bridge_config_t *cfg);
/**
 * \brief 设置PCI 桥配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_mem_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取PCI 桥配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_mem_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置PCI 桥配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_lock_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取PCI 桥配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_lock_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置PCI 桥配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bridge_config_msi_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取PCI 桥配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bridge_config_msi_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 桥配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bridge_config_intx_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取PCI 桥配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bridge_config_intx_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 桥配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_bridge_config_ids_set(hs_common_pci_bridge_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取PCI 桥配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_bridge_config_ids_get(const hs_common_pci_bridge_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置PCI 桥配置中的 bus 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param type 类型值
 * \param secondary_bus secondary_bus 参数
 * \param subordinate_bus subordinate_bus 参数
 */
void hs_common_pci_bridge_config_bus_set(hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t type, uint8_t secondary_bus, uint8_t subordinate_bus);
/**
 * \brief 读取PCI 桥配置中的 bus 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param type 类型值
 * \param secondary_bus 二级总线号
 * \param subordinate_bus 下属总线号
 */
void hs_common_pci_bridge_config_bus_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_bridge_type_t *type, uint8_t *secondary_bus, uint8_t *subordinate_bus);
/**
 * \brief 设置PCI 桥配置中的 size 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param config_size 配置空间大小（字节）
 */
void hs_common_pci_bridge_config_config_size_set(hs_common_pci_bridge_config_t *cfg, uint32_t config_size);
/**
 * \brief 读取PCI 桥配置中的 size 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_bridge_config_config_size_get(const hs_common_pci_bridge_config_t *cfg);
/**
 * \brief 设置PCI 桥配置中的 pcie_cfg 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_pcie_cfg_set(hs_common_pci_bridge_config_t *cfg, const hs_common_pci_pcie_config_t *value);
/**
 * \brief 读取PCI 桥配置中的 pcie_cfg 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bridge_config_pcie_cfg_get(const hs_common_pci_bridge_config_t *cfg, hs_common_pci_pcie_config_t *value);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BRIDGE_H__
