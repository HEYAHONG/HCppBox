/***************************************************************
 * Name:      xhci_internal.h
 * Purpose:   声明XHCI内部跨文件接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_XHCI_INTERNAL_H__
#define __HS_COMMON_USB_XHCI_INTERNAL_H__
#include "xhci.h"

typedef struct hs_common_usb_xhci_trb
{
    uint64_t parameter;
    uint32_t status;
    uint32_t control;
} hs_common_usb_xhci_trb_t;

/**
 * \brief 更新XHCI状态
 * \param xhci XHCI 实例指针，可为空
 */
void hs_common_usb_xhci_update_irq_locked(hs_common_usb_xhci_t *xhci);
/**
 * \brief 复位XHCI实例
 * \param xhci XHCI 实例指针，可为空
 */
void hs_common_usb_xhci_reset_locked(hs_common_usb_xhci_t *xhci);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 */
void hs_common_usb_xhci_hce_locked(hs_common_usb_xhci_t *xhci);
/**
 * \brief 执行XHCI公开接口操作
 * \param a a 参数
 * \param b b 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_xhci_lock_same(const hs_common_usb_lock_t *a,
        const hs_common_usb_lock_t *b);
/**
 * \brief 写入XHCI相关数据/寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param port_index 端口索引（从0开始）
 * \param data 写入数据
 */
void hs_common_usb_xhci_port_write_locked(hs_common_usb_xhci_t *xhci,
        uint8_t port_index, uint32_t data);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param port_id 端口编号
 */
void hs_common_usb_xhci_port_event_locked(hs_common_usb_xhci_t *xhci, uint8_t port_id);

/**
 * \brief 读取XHCI相关数据/寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param trb trb 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_trb_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 写入XHCI相关数据/寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param trb trb 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_trb_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param dequeue dequeue 参数
 * \param ccs ccs 参数
 * \param trb_addr trb_addr 地址参数
 * \param trb trb 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_xhci_ring_next_locked(hs_common_usb_xhci_t *xhci,
        uint64_t *dequeue, uint8_t *ccs, uint64_t *trb_addr,
        hs_common_usb_xhci_trb_t *trb);

/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param parameter parameter 参数
 * \param status 状态值
 * \param type 类型值
 * \param slot_id slot_id 标识参数
 * \param ep_id ep_id 标识参数
 * \param flags 标志位
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_xhci_event_post_locked(hs_common_usb_xhci_t *xhci,
        uint64_t parameter, uint32_t status, uint8_t type, uint8_t slot_id,
        uint8_t ep_id, uint32_t flags);
/**
 * \brief 访问XHCI配置空间/配置项
 * \param xhci XHCI 实例指针，可为空
 */
void hs_common_usb_xhci_event_configure_locked(hs_common_usb_xhci_t *xhci);

/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param budget budget 参数
 */
void hs_common_usb_xhci_process_commands_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param slot_id slot_id 标识参数
 * \param dci dci 参数
 * \param trb_budget trb_budget 参数
 */
void hs_common_usb_xhci_process_ep_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, uint8_t dci, uint32_t *trb_budget);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param budget budget 参数
 */
void hs_common_usb_xhci_process_pending_locked(hs_common_usb_xhci_t *xhci,
        uint32_t budget);
/**
 * \brief 更新XHCI状态
 * \param xhci XHCI 实例指针，可为空
 * \param slot slot 参数
 * \param dci dci 参数
 * \param state 状态值
 */
void hs_common_usb_xhci_ep_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci, uint8_t state);
typedef struct hs_common_usb_xhci_td_item
{
    hs_common_usb_xhci_trb_t trb;
    uint64_t addr;
} hs_common_usb_xhci_td_item_t;

#define HS_COMMON_USB_XHCI_TD_OK 1
#define HS_COMMON_USB_XHCI_TD_NAK 0
#define HS_COMMON_USB_XHCI_TD_STOP -1


/**
 * \brief 执行XHCI公开接口操作
 * \param trb trb 参数
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_usb_xhci_td_type(const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 执行XHCI公开接口操作
 * \param trb trb 参数
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_usb_xhci_td_len(const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param slot slot 参数
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_usb_device_t *hs_common_usb_xhci_td_device_locked(
        hs_common_usb_xhci_t *xhci, hs_common_usb_xhci_slot_t *slot);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param trb_addr trb_addr 地址参数
 * \param cc cc 参数
 * \param length 请求数据长度
 * \param slot_id slot_id 标识参数
 * \param dci dci 参数
 */
void hs_common_usb_xhci_td_post_event(hs_common_usb_xhci_t *xhci,
        uint64_t trb_addr, uint8_t cc, uint32_t length, uint8_t slot_id, uint8_t dci);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param slot slot 参数
 * \param slot_id slot_id 标识参数
 * \param dci dci 参数
 * \param dq dq 参数
 * \param ccs ccs 参数
 * \param cc cc 参数
 * \param param param 参数
 * \param hce hce 参数
 */
void hs_common_usb_xhci_td_halt_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        uint64_t dq, uint8_t ccs, uint8_t cc, uint64_t param, bool hce);
/**
 * \brief 执行XHCI公开接口操作
 * \param items items 参数
 * \param count 数量/输出指针
 * \param short_packet short_packet 参数
 * \param chosen chosen 参数
 * \param has_ioc has_ioc 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_xhci_td_event_needed(const hs_common_usb_xhci_td_item_t *items,
        uint32_t count, bool short_packet, uint32_t *chosen, bool *has_ioc);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param slot slot 参数
 * \param slot_id slot_id 标识参数
 * \param dci dci 参数
 * \param items items 参数
 * \param count 数量/输出指针
 * \param dq dq 参数
 * \param ccs ccs 参数
 * \return 返回对应数值或状态值
 */
int hs_common_usb_xhci_td_control_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t slot_id, uint8_t dci,
        hs_common_usb_xhci_td_item_t *items, uint32_t count,
        uint64_t dq, uint8_t ccs);

/**
 * \brief 读取XHCI相关数据/寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param dw dw 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_xhci_ctx_read_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, uint32_t dw[8]);
/**
 * \brief 写入XHCI相关数据/寄存器
 * \param xhci XHCI 实例指针，可为空
 * \param addr 地址（字节单位）
 * \param dw dw 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_xhci_ctx_write_locked(hs_common_usb_xhci_t *xhci,
        uint64_t addr, const uint32_t dw[8]);
/**
 * \brief 更新XHCI状态
 * \param xhci XHCI 实例指针，可为空
 * \param slot_id slot_id 标识参数
 */
void hs_common_usb_xhci_slot_ctx_update_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param slot_id slot_id 标识参数
 * \param slot_out slot_out 参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_slot_check_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id, hs_common_usb_xhci_slot_t **slot_out);
/**
 * \brief 禁用XHCI相关功能
 * \param xhci XHCI 实例指针，可为空
 * \param slot slot 参数
 * \param dci dci 参数
 */
void hs_common_usb_xhci_ep_disable_locked(hs_common_usb_xhci_t *xhci,
        hs_common_usb_xhci_slot_t *slot, uint8_t dci);
/**
 * \brief 使能XHCI相关功能
 * \param xhci XHCI 实例指针，可为空
 * \param event_slot event_slot 参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_enable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t *event_slot);
/**
 * \brief 禁用XHCI相关功能
 * \param xhci XHCI 实例指针，可为空
 * \param slot_id slot_id 标识参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_disable_slot_locked(hs_common_usb_xhci_t *xhci,
        uint8_t slot_id);
/**
 * \brief 添加XHCI对象
 * \param xhci XHCI 实例指针，可为空
 * \param trb trb 参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_address_device_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 访问XHCI配置空间/配置项
 * \param xhci XHCI 实例指针，可为空
 * \param trb trb 参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_configure_endpoint_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 执行XHCI公开接口操作
 * \param xhci XHCI 实例指针，可为空
 * \param trb trb 参数
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_xhci_evaluate_context_locked(hs_common_usb_xhci_t *xhci,
        const hs_common_usb_xhci_trb_t *trb);
/**
 * \brief 执行XHCI公开接口操作
 * \param cap cap 参数
 */
void hs_common_usb_xhci_cap_fill(uint8_t cap[0x30]);

#endif // __HS_COMMON_USB_XHCI_INTERNAL_H__
