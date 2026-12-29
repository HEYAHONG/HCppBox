/***************************************************************
 * Name:      pci_endpoint.h
 * Purpose:   声明PCI端点封装接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
#define __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
#include "pci_device.h"
#include "pci_pcie.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_endpoint_config
{
    const hs_common_pci_device_ops_t *ops;
    void *usr;
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint32_t config_size;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t prog_if;
    uint8_t subclass;
    uint8_t class_code;
    uint8_t interrupt_pin;
    uint32_t pcie : 1;
    uint32_t reserved : 31;
    const hs_common_pci_pcie_config_t *pcie_cfg;
} hs_common_pci_endpoint_config_t;

typedef struct hs_common_pci_endpoint
{
    hs_common_pci_device_t dev;
} hs_common_pci_endpoint_t;

/**
 * \brief 获取PCI 端点结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_endpoint_get_size(void);
/**
 * \brief 初始化PCI 端点实例
 * \param ep 端点实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_endpoint_init(hs_common_pci_endpoint_t *ep,
        const hs_common_pci_endpoint_config_t *cfg);
/**
 * \brief 释放并清零PCI 端点实例
 * \param ep 端点实例指针，可为空
 */
void hs_common_pci_endpoint_deinit(hs_common_pci_endpoint_t *ep);
/**
 * \brief 推进PCI 端点内部状态并处理待完成事件
 * \param ep 端点实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_endpoint_loop(hs_common_pci_endpoint_t *ep);
/**
 * \brief 获取PCI 端点对应的底层设备指针
 * \param ep 端点实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_endpoint_device_get(hs_common_pci_endpoint_t *ep);


/* Config setter/getter APIs */
/**
 * \brief 将PCI 端点配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_endpoint_config_init(hs_common_pci_endpoint_config_t *cfg);
/**
 * \brief 设置PCI 端点配置中的 ops 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param ops 设备操作表指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_ops_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t *ops, void *usr);
/**
 * \brief 读取PCI 端点配置中的 ops 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param ops 设备操作表指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_ops_get(const hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_device_ops_t **ops, void **usr);
/**
 * \brief 设置PCI 端点配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_endpoint_config_mem_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取PCI 端点配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_endpoint_config_mem_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置PCI 端点配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_endpoint_config_lock_set(hs_common_pci_endpoint_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取PCI 端点配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_endpoint_config_lock_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置PCI 端点配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_msi_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取PCI 端点配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_msi_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 端点配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_intx_set(hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取PCI 端点配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_endpoint_config_intx_get(const hs_common_pci_endpoint_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 端点配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_endpoint_config_ids_set(hs_common_pci_endpoint_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取PCI 端点配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_endpoint_config_ids_get(const hs_common_pci_endpoint_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置PCI 端点配置中的 class 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param class_code PCI 类代码
 * \param subclass PCI 子类代码
 * \param prog_if 编程接口号
 */
void hs_common_pci_endpoint_config_class_set(hs_common_pci_endpoint_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if);
/**
 * \brief 读取PCI 端点配置中的 class 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param class_code PCI 类代码
 * \param subclass PCI 子类代码
 * \param prog_if 编程接口号
 */
void hs_common_pci_endpoint_config_class_get(const hs_common_pci_endpoint_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if);
/**
 * \brief 设置PCI 端点配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param interrupt_pin 中断引脚号
 */
void hs_common_pci_endpoint_config_interrupt_set(hs_common_pci_endpoint_config_t *cfg, uint8_t interrupt_pin);
/**
 * \brief 读取PCI 端点配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_endpoint_config_interrupt_get(const hs_common_pci_endpoint_config_t *cfg);
/**
 * \brief 设置PCI 端点配置中的 size 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param config_size 配置空间大小（字节）
 */
void hs_common_pci_endpoint_config_config_size_set(hs_common_pci_endpoint_config_t *cfg, uint32_t config_size);
/**
 * \brief 读取PCI 端点配置中的 size 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_endpoint_config_config_size_get(const hs_common_pci_endpoint_config_t *cfg);
/**
 * \brief 设置PCI 端点配置中的 pcie 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param pcie 是否启用 PCIe 能力
 * \param pcie_cfg PCIe 能力配置结构指针，可为空
 */
void hs_common_pci_endpoint_config_pcie_set(hs_common_pci_endpoint_config_t *cfg, bool pcie, const hs_common_pci_pcie_config_t *pcie_cfg);
/**
 * \brief 读取PCI 端点配置中的 pcie 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param pcie 是否启用 PCIe 能力
 * \param pcie_cfg PCIe 能力配置结构指针，可为空
 */
void hs_common_pci_endpoint_config_pcie_get(const hs_common_pci_endpoint_config_t *cfg, bool *pcie, const hs_common_pci_pcie_config_t **pcie_cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_ENDPOINT_H__
