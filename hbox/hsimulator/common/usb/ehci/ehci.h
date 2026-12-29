/***************************************************************
 * Name:      ehci.h
 * Purpose:   声明EHCI MMIO控制器接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_EHCI_H__
#define __HS_COMMON_USB_EHCI_H__
#include "../usb_port.h"
#include "../usb_guest_mem.h"
#include "ehci_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_ehci hs_common_usb_ehci_t;

typedef struct hs_common_usb_ehci_config
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t max_qh_per_loop;
    uint32_t max_qtd_per_qh;
    uint32_t uframes_per_loop;
    uint32_t reserved;
} hs_common_usb_ehci_config_t;

struct hs_common_usb_ehci
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t usbcmd;
    uint32_t usbsts;
    uint32_t usbintr;
    uint32_t frindex;
    uint32_t ctrldssegment;
    uint32_t periodiclistbase;
    uint32_t asynclistaddr;
    uint32_t configflag;
    uint32_t portsc[HS_COMMON_USB_EHCI_PORTS];
    hs_common_usb_port_t ports[HS_COMMON_USB_EHCI_PORTS];
    uint32_t max_qh_per_loop;
    uint32_t max_qtd_per_qh;
    uint32_t uframes_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t irq_level : 1;
        uint32_t iaad_pending : 1;
        uint32_t guest_error : 1;
        uint32_t reserved : 28;
    } flags;
    uint8_t io_buf[4096];
};

/**
 * \brief 获取EHCI结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_ehci_get_size(void);
/**
 * \brief 初始化EHCI实例
 * \param ehci EHCI 实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_init(hs_common_usb_ehci_t *ehci,
        const hs_common_usb_ehci_config_t *cfg);
/**
 * \brief 释放并清零EHCI实例
 * \param ehci EHCI 实例指针，可为空
 */
void hs_common_usb_ehci_deinit(hs_common_usb_ehci_t *ehci);
/**
 * \brief 复位EHCI实例
 * \param ehci EHCI 实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_reset(hs_common_usb_ehci_t *ehci);
/**
 * \brief 推进EHCI内部状态并处理待完成事件
 * \param ehci EHCI 实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_loop(hs_common_usb_ehci_t *ehci);
/**
 * \brief 挂载EHCI对象
 * \param ehci EHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_usb_attach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index, hs_common_usb_device_t *dev);
/**
 * \brief 卸载EHCI对象
 * \param ehci EHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_ehci_usb_detach(hs_common_usb_ehci_t *ehci,
        uint8_t port_index);
/**
 * \brief 获取EHCI对应的底层设备指针
 * \param ehci EHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_ehci_port_device_get(hs_common_usb_ehci_t *ehci,
        uint8_t port_index);
/**
 * \brief 读取EHCI MMIO 寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_usb_ehci_mmio_read(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width);
/**
 * \brief 写入EHCI MMIO 寄存器
 * \param ehci EHCI 实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 */
void hs_common_usb_ehci_mmio_write(hs_common_usb_ehci_t *ehci, uint64_t offset,
        uint8_t width, uint64_t data);


/* Config setter/getter APIs */
/**
 * \brief 将EHCI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_usb_ehci_config_init(hs_common_usb_ehci_config_t *cfg);
/**
 * \brief 设置EHCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_ehci_config_mem_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_guest_mem_t *value);
/**
 * \brief 读取EHCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_ehci_config_mem_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_guest_mem_t *value);
/**
 * \brief 设置EHCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_ehci_config_lock_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取EHCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_ehci_config_lock_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_lock_t *value);
/**
 * \brief 设置EHCI配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_ehci_config_irq_set(hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr);
/**
 * \brief 读取EHCI配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_ehci_config_irq_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr);
/**
 * \brief 设置EHCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_qh_per_loop 每次 loop 最大 QH 处理数
 * \param max_qtd_per_qh 每个 QH 最大 qTD 处理数
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_usb_ehci_config_loop_budget_set(hs_common_usb_ehci_config_t *cfg, uint32_t max_qh_per_loop, uint32_t max_qtd_per_qh, uint32_t uframes_per_loop);
/**
 * \brief 读取EHCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_qh_per_loop 每次 loop 最大 QH 处理数
 * \param max_qtd_per_qh 每个 QH 最大 qTD 处理数
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_usb_ehci_config_loop_budget_get(const hs_common_usb_ehci_config_t *cfg, uint32_t *max_qh_per_loop, uint32_t *max_qtd_per_qh, uint32_t *uframes_per_loop);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_EHCI_H__
