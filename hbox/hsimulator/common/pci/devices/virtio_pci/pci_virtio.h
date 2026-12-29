/***************************************************************
 * Name:      pci_virtio.h
 * Purpose:   声明virtio-pci设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_VIRTIO_H__
#define __HS_COMMON_PCI_DEVICE_VIRTIO_H__
#include "../../pci_endpoint.h"
#include "../../../virtio/virtio_mmio.h"
#include "pci_virtio_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_virtio hs_common_pci_virtio_t;

typedef struct hs_common_pci_virtio_config
{
    hs_common_virtio_device_t *vdev;
    hs_common_pci_lock_t lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t prog_if;
    uint8_t subclass;
    uint8_t class_code;
    uint32_t transport_version;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_virtio_config_t;

/*
 * 说明：
 * - PCI 设备锁 cfg->lock 与 virtio 设备锁 vdev->lock 必须为独立锁（或留空），
 *   不能传入同一组 lock/unlock/usr，否则初始化返回 HS_COMMON_PCI_ERR_INVALID_ARG。
 * - vdev 的 irq 回调会被本传输接管并在 deinit 时恢复；IRQ pending 标志采用单线程
 *   延迟 flush 模型，并发访问需要在外部串行化。
 */
struct hs_common_pci_virtio
{
    hs_common_pci_endpoint_t ep;
    hs_common_virtio_device_t *vdev;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_irq_callback_t old_irq;
    void *old_irq_usr;
    uint32_t config_size;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t virtio_irq_pending : 1;
        uint32_t virtio_irq_level : 1;
        uint32_t reserved : 28;
    } flags;
};

/**
 * \brief 获取Virtio PCI结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_virtio_get_size(void);
/**
 * \brief 初始化Virtio PCI实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_virtio_init(hs_common_pci_virtio_t *dev,
        const hs_common_pci_virtio_config_t *cfg);
/**
 * \brief 释放并清零Virtio PCI实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_virtio_deinit(hs_common_pci_virtio_t *dev);
/**
 * \brief 推进Virtio PCI内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_virtio_loop(hs_common_pci_virtio_t *dev);
/**
 * \brief 获取Virtio PCI对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_virtio_device_get(hs_common_pci_virtio_t *dev);


/* Config setter/getter APIs */
/**
 * \brief 将Virtio PCI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_virtio_config_init(hs_common_pci_virtio_config_t *cfg);
/**
 * \brief 设置Virtio PCI配置中的 vdev 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_virtio_config_vdev_set(hs_common_pci_virtio_config_t *cfg, hs_common_virtio_device_t *value);
/**
 * \brief 读取Virtio PCI配置中的 vdev 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_virtio_device_t *hs_common_pci_virtio_config_vdev_get(const hs_common_pci_virtio_config_t *cfg);
/**
 * \brief 设置Virtio PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_virtio_config_lock_set(hs_common_pci_virtio_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取Virtio PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_virtio_config_lock_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置Virtio PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_virtio_config_msi_set(hs_common_pci_virtio_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取Virtio PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_virtio_config_msi_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置Virtio PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_virtio_config_intx_set(hs_common_pci_virtio_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取Virtio PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_virtio_config_intx_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置Virtio PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_virtio_config_ids_set(hs_common_pci_virtio_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取Virtio PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_virtio_config_ids_get(const hs_common_pci_virtio_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置Virtio PCI配置中的 class 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param class_code PCI 类代码
 * \param subclass PCI 子类代码
 * \param prog_if 编程接口号
 */
void hs_common_pci_virtio_config_class_set(hs_common_pci_virtio_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if);
/**
 * \brief 读取Virtio PCI配置中的 class 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param class_code PCI 类代码
 * \param subclass PCI 子类代码
 * \param prog_if 编程接口号
 */
void hs_common_pci_virtio_config_class_get(const hs_common_pci_virtio_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if);
/**
 * \brief 设置Virtio PCI配置中的 transport_version 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param transport_version virtio 传输版本
 */
void hs_common_pci_virtio_config_transport_version_set(hs_common_pci_virtio_config_t *cfg, uint32_t transport_version);
/**
 * \brief 读取Virtio PCI配置中的 transport_version 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_virtio_config_transport_version_get(const hs_common_pci_virtio_config_t *cfg);
/**
 * \brief 设置Virtio PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_virtio_config_msi_enable_set(hs_common_pci_virtio_config_t *cfg, bool msi_enable);
/**
 * \brief 读取Virtio PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_virtio_config_msi_enable_get(const hs_common_pci_virtio_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_VIRTIO_H__
