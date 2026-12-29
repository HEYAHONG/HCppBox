/***************************************************************
 * Name:      pci_ehci.h
 * Purpose:   声明EHCI PCI封装设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_EHCI_H__
#define __HS_COMMON_PCI_DEVICE_EHCI_H__
#include "../../pci_endpoint.h"
#include "../../../usb/ehci/ehci.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_ehci hs_common_pci_ehci_t;

typedef struct hs_common_pci_ehci_config
{
    hs_common_pci_guest_mem_t mem;
    hs_common_pci_lock_t lock;
    hs_common_usb_lock_t usb_lock;
    hs_common_pci_msi_send_callback_t msi_send;
    void *msi_usr;
    hs_common_pci_intx_callback_t intx;
    void *intx_usr;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t interrupt_pin;
    uint32_t max_qh_per_loop;
    uint32_t max_qtd_per_qh;
    uint32_t uframes_per_loop;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_ehci_config_t;

struct hs_common_pci_ehci
{
    hs_common_pci_endpoint_t ep;
    hs_common_usb_ehci_t ehci;
    hs_common_pci_guest_mem_t pci_mem;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t usb_irq_pending : 1;
        uint32_t usb_irq_level : 1;
        uint32_t reserved : 28;
    } flags;
};

/**
 * \brief 获取EHCI PCI结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_ehci_get_size(void);
/**
 * \brief 初始化EHCI PCI实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_ehci_init(hs_common_pci_ehci_t *dev,
        const hs_common_pci_ehci_config_t *cfg);
/**
 * \brief 释放并清零EHCI PCI实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_ehci_deinit(hs_common_pci_ehci_t *dev);
/**
 * \brief 推进EHCI PCI内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_ehci_loop(hs_common_pci_ehci_t *dev);
/**
 * \brief 获取EHCI PCI对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_ehci_device_get(hs_common_pci_ehci_t *dev);
/**
 * \brief 获取EHCI PCI内部控制器实例指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_ehci_t *hs_common_pci_ehci_controller_get(hs_common_pci_ehci_t *dev);
/**
 * \brief 挂载EHCI PCI对象
 * \param dev 设备实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param usbdev usbdev 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_pci_ehci_usb_attach(hs_common_pci_ehci_t *dev,
        uint8_t port_index, hs_common_usb_device_t *usbdev);
/**
 * \brief 卸载EHCI PCI对象
 * \param dev 设备实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_pci_ehci_usb_detach(hs_common_pci_ehci_t *dev,
        uint8_t port_index);


/* Config setter/getter APIs */
/**
 * \brief 将EHCI PCI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_ehci_config_init(hs_common_pci_ehci_config_t *cfg);
/**
 * \brief 设置EHCI PCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_mem_set(hs_common_pci_ehci_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取EHCI PCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_mem_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置EHCI PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_lock_set(hs_common_pci_ehci_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取EHCI PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_lock_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置EHCI PCI配置中的 usb_lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_usb_lock_set(hs_common_pci_ehci_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取EHCI PCI配置中的 usb_lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ehci_config_usb_lock_get(const hs_common_pci_ehci_config_t *cfg, hs_common_usb_lock_t *value);
/**
 * \brief 设置EHCI PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ehci_config_msi_set(hs_common_pci_ehci_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取EHCI PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ehci_config_msi_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置EHCI PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ehci_config_intx_set(hs_common_pci_ehci_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取EHCI PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ehci_config_intx_get(const hs_common_pci_ehci_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置EHCI PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_ehci_config_ids_set(hs_common_pci_ehci_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取EHCI PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_ehci_config_ids_get(const hs_common_pci_ehci_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置EHCI PCI配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param interrupt_pin 中断引脚号
 */
void hs_common_pci_ehci_config_interrupt_set(hs_common_pci_ehci_config_t *cfg, uint8_t interrupt_pin);
/**
 * \brief 读取EHCI PCI配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_ehci_config_interrupt_get(const hs_common_pci_ehci_config_t *cfg);
/**
 * \brief 设置EHCI PCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_qh_per_loop 每次 loop 最大 QH 处理数
 * \param max_qtd_per_qh 每个 QH 最大 qTD 处理数
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_pci_ehci_config_loop_budget_set(hs_common_pci_ehci_config_t *cfg, uint32_t max_qh_per_loop, uint32_t max_qtd_per_qh, uint32_t uframes_per_loop);
/**
 * \brief 读取EHCI PCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_qh_per_loop 每次 loop 最大 QH 处理数
 * \param max_qtd_per_qh 每个 QH 最大 qTD 处理数
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_pci_ehci_config_loop_budget_get(const hs_common_pci_ehci_config_t *cfg, uint32_t *max_qh_per_loop, uint32_t *max_qtd_per_qh, uint32_t *uframes_per_loop);
/**
 * \brief 设置EHCI PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_ehci_config_msi_enable_set(hs_common_pci_ehci_config_t *cfg, bool msi_enable);
/**
 * \brief 读取EHCI PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_ehci_config_msi_enable_get(const hs_common_pci_ehci_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_EHCI_H__
