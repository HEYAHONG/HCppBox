/***************************************************************
 * Name:      pci_xhci.h
 * Purpose:   声明XHCI PCI封装设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_XHCI_H__
#define __HS_COMMON_PCI_DEVICE_XHCI_H__
#include "../../pci_endpoint.h"
#include "../../../usb/xhci/xhci.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_xhci hs_common_pci_xhci_t;

typedef struct hs_common_pci_xhci_config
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
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    uint32_t msi_enable : 1;
    uint32_t msix_enable : 1;
    uint32_t reserved : 30;
} hs_common_pci_xhci_config_t;

struct hs_common_pci_xhci
{
    hs_common_pci_endpoint_t ep;
    hs_common_usb_xhci_t xhci;
    hs_common_pci_guest_mem_t pci_mem;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t msix_enable : 1;
        uint32_t usb_irq_pending : 1;
        uint32_t usb_irq_level : 1;
        uint32_t reserved : 27;
    } flags;
};

/**
 * \brief 获取XHCI PCI结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_xhci_get_size(void);
/**
 * \brief 初始化XHCI PCI实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_xhci_init(hs_common_pci_xhci_t *dev,
        const hs_common_pci_xhci_config_t *cfg);
/**
 * \brief 释放并清零XHCI PCI实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_xhci_deinit(hs_common_pci_xhci_t *dev);
/**
 * \brief 推进XHCI PCI内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_xhci_loop(hs_common_pci_xhci_t *dev);
/**
 * \brief 获取XHCI PCI对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_xhci_device_get(hs_common_pci_xhci_t *dev);
/**
 * \brief 获取XHCI PCI内部控制器实例指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_xhci_t *hs_common_pci_xhci_controller_get(hs_common_pci_xhci_t *dev);
/**
 * \brief 挂载XHCI PCI对象
 * \param dev 设备实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param usbdev usbdev 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_pci_xhci_usb_attach(hs_common_pci_xhci_t *dev,
        uint8_t port_index, hs_common_usb_device_t *usbdev);
/**
 * \brief 卸载XHCI PCI对象
 * \param dev 设备实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_pci_xhci_usb_detach(hs_common_pci_xhci_t *dev,
        uint8_t port_index);


/* Config setter/getter APIs */
/**
 * \brief 将XHCI PCI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_xhci_config_init(hs_common_pci_xhci_config_t *cfg);
/**
 * \brief 设置XHCI PCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_mem_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取XHCI PCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_mem_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置XHCI PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取XHCI PCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置XHCI PCI配置中的 usb_lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_usb_lock_set(hs_common_pci_xhci_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取XHCI PCI配置中的 usb_lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_xhci_config_usb_lock_get(const hs_common_pci_xhci_config_t *cfg, hs_common_usb_lock_t *value);
/**
 * \brief 设置XHCI PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_xhci_config_msi_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取XHCI PCI配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_xhci_config_msi_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置XHCI PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_xhci_config_intx_set(hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取XHCI PCI配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_xhci_config_intx_get(const hs_common_pci_xhci_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置XHCI PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_xhci_config_ids_set(hs_common_pci_xhci_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取XHCI PCI配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_xhci_config_ids_get(const hs_common_pci_xhci_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置XHCI PCI配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param interrupt_pin 中断引脚号
 */
void hs_common_pci_xhci_config_interrupt_set(hs_common_pci_xhci_config_t *cfg, uint8_t interrupt_pin);
/**
 * \brief 读取XHCI PCI配置中的 interrupt 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_xhci_config_interrupt_get(const hs_common_pci_xhci_config_t *cfg);
/**
 * \brief 设置XHCI PCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_cmds_per_loop 每次 loop 最大命令处理数
 * \param max_trbs_per_loop 每次 loop 最大 TRB 处理数
 * \param max_trbs_per_td 每个 TD 最大 TRB 数量
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_pci_xhci_config_loop_budget_set(hs_common_pci_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop);
/**
 * \brief 读取XHCI PCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_cmds_per_loop 每次 loop 最大命令处理数
 * \param max_trbs_per_loop 每次 loop 最大 TRB 处理数
 * \param max_trbs_per_td 每个 TD 最大 TRB 数量
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_pci_xhci_config_loop_budget_get(const hs_common_pci_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop);
/**
 * \brief 设置XHCI PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_xhci_config_msi_enable_set(hs_common_pci_xhci_config_t *cfg, bool msi_enable);
/**
 * \brief 读取XHCI PCI配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_xhci_config_msi_enable_get(const hs_common_pci_xhci_config_t *cfg);
/**
 * \brief 设置XHCI PCI配置中的 msix_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msix_enable 是否使能 MSI-X
 */
void hs_common_pci_xhci_config_msix_enable_set(hs_common_pci_xhci_config_t *cfg, bool msix_enable);
/**
 * \brief 读取XHCI PCI配置中的 msix_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_xhci_config_msix_enable_get(const hs_common_pci_xhci_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_XHCI_H__
