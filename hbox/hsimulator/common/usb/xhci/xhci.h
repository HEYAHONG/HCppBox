/***************************************************************
 * Name:      xhci.h
 * Purpose:   声明XHCI MMIO控制器接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_XHCI_H__
#define __HS_COMMON_USB_XHCI_H__
#include "../usb_port.h"
#include "../usb_guest_mem.h"
#include "xhci_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_xhci hs_common_usb_xhci_t;

typedef struct hs_common_usb_xhci_ep
{
    uint64_t dequeue;
    uint16_t max_packet;
    uint16_t interval;
    uint8_t dci;
    uint8_t type;
    uint8_t state;
    uint8_t dcs;
    struct
    {
        uint32_t enabled : 1;
        uint32_t pending : 1;
        uint32_t reserved : 30;
    } flags;
} hs_common_usb_xhci_ep_t;

typedef struct hs_common_usb_xhci_slot
{
    uint64_t out_ctx;
    uint32_t pending_mask;
    uint8_t enabled;
    uint8_t state;
    uint8_t port;
    uint8_t reserved;
    hs_common_usb_xhci_ep_t ep[32];
} hs_common_usb_xhci_slot_t;

typedef struct hs_common_usb_xhci_config
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    uint32_t reserved;
} hs_common_usb_xhci_config_t;

struct hs_common_usb_xhci
{
    hs_common_usb_guest_mem_t mem;
    hs_common_usb_lock_t lock;
    hs_common_usb_irq_callback_t irq;
    void *irq_usr;
    uint32_t usbcmd;
    uint32_t usbsts;
    uint32_t pagesize;
    uint32_t dnctrl;
    uint32_t crcr_lo;
    uint32_t crcr_hi;
    uint64_t cmd_dequeue;
    uint8_t cmd_ccs;
    uint64_t dcbaap;
    uint32_t config;
    uint32_t mfindex;
    uint32_t iman;
    uint32_t imod;
    uint32_t erstsz;
    uint64_t erstba;
    uint64_t erdp;
    uint64_t er_base;
    uint32_t er_size;
    uint32_t er_enq_idx;
    uint32_t er_deq_idx;
    uint8_t er_cycle;
    uint32_t portsc[HS_COMMON_USB_XHCI_PORTS];
    hs_common_usb_port_t ports[HS_COMMON_USB_XHCI_PORTS];
    hs_common_usb_xhci_slot_t slots[HS_COMMON_USB_XHCI_MAX_SLOTS + 1u];
    uint32_t max_cmds_per_loop;
    uint32_t max_trbs_per_loop;
    uint32_t max_trbs_per_td;
    uint32_t uframes_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t irq_level : 1;
        uint32_t cmd_pending : 1;
        uint32_t guest_error : 1;
        uint32_t er_full : 1;
        uint32_t erstba_error : 1;
        uint32_t erstba_hce_owned : 1;
        uint32_t reserved : 25;
    } flags;
    uint8_t io_buf[4096];
};

/**
 * \brief 获取XHCI结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_xhci_get_size(void);
/**
 * \brief 初始化XHCI实例
 * \param xhci XHCI 实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_init(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_config_t *cfg);
/**
 * \brief 释放并清零XHCI实例
 * \param xhci XHCI 实例指针，可为空
 */
void hs_common_usb_xhci_deinit(hs_common_usb_xhci_t *xhci);
/**
 * \brief 复位XHCI实例
 * \param xhci XHCI 实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_reset(hs_common_usb_xhci_t *xhci);
/**
 * \brief 推进XHCI内部状态并处理待完成事件
 * \param xhci XHCI 实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_loop(hs_common_usb_xhci_t *xhci);
/**
 * \brief 挂载XHCI对象
 * \param xhci XHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_usb_attach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, hs_common_usb_device_t *dev);
/**
 * \brief 卸载XHCI对象
 * \param xhci XHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_usb_detach(hs_common_usb_xhci_t *xhci,
        uint8_t port_index);
/**
 * \brief 获取XHCI对应的底层设备指针
 * \param xhci XHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_xhci_port_device_get(hs_common_usb_xhci_t *xhci,
        uint8_t port_index);
/**
 * \brief 读取XHCI MMIO 寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_usb_xhci_mmio_read(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width);
/**
 * \brief 写入XHCI MMIO 寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 */
void hs_common_usb_xhci_mmio_write(hs_common_usb_xhci_t *xhci, uint64_t offset,
        uint8_t width, uint64_t data);


/* Config setter/getter APIs */
/**
 * \brief 将XHCI配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_usb_xhci_config_init(hs_common_usb_xhci_config_t *cfg);
/**
 * \brief 设置XHCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_xhci_config_mem_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_guest_mem_t *value);
/**
 * \brief 读取XHCI配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_xhci_config_mem_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_guest_mem_t *value);
/**
 * \brief 设置XHCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_xhci_config_lock_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取XHCI配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_xhci_config_lock_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_lock_t *value);
/**
 * \brief 设置XHCI配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_xhci_config_irq_set(hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr);
/**
 * \brief 读取XHCI配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_xhci_config_irq_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr);
/**
 * \brief 设置XHCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_cmds_per_loop 每次 loop 最大命令处理数
 * \param max_trbs_per_loop 每次 loop 最大 TRB 处理数
 * \param max_trbs_per_td 每个 TD 最大 TRB 数量
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_usb_xhci_config_loop_budget_set(hs_common_usb_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop);
/**
 * \brief 读取XHCI配置中的 loop_budget 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_cmds_per_loop 每次 loop 最大命令处理数
 * \param max_trbs_per_loop 每次 loop 最大 TRB 处理数
 * \param max_trbs_per_td 每个 TD 最大 TRB 数量
 * \param uframes_per_loop 每次 loop 推进的微帧数
 */
void hs_common_usb_xhci_config_loop_budget_get(const hs_common_usb_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_XHCI_H__
