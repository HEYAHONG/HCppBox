/***************************************************************
 * Name:      pci_edu.h
 * Purpose:   声明QEMU EDU设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_EDU_H__
#define __HS_COMMON_PCI_DEVICE_EDU_H__
#include "../../pci_endpoint.h"
#include "pci_edu_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_edu_config
{
    hs_common_pci_guest_mem_t mem;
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
    uint64_t dma_mask;
    uint32_t fact_steps;
} hs_common_pci_edu_config_t;

typedef struct hs_common_pci_edu
{
    hs_common_pci_endpoint_t ep;
    uint32_t addr4;
    uint32_t fact;
    uint32_t fact_acc;
    uint32_t fact_remaining;
    uint32_t status;
    uint32_t irq_status;
    struct
    {
        uint64_t src;
        uint64_t dst;
        uint64_t cnt;
        uint64_t cmd;
    } dma;
    uint8_t dma_buf[HS_COMMON_PCI_EDU_DMA_BUFFER_SIZE];
    uint64_t dma_mask;
    uint32_t fact_steps;
    struct
    {
        uint32_t initialized : 1;
        uint32_t reserved : 31;
    } flags;
} hs_common_pci_edu_t;

/**
 * \brief 获取EDU结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_edu_get_size(void);
/**
 * \brief 初始化EDU实例
 * \param edu EDU 实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_edu_init(hs_common_pci_edu_t *edu,
        const hs_common_pci_edu_config_t *cfg);
/**
 * \brief 释放并清零EDU实例
 * \param edu EDU 实例指针，可为空
 */
void hs_common_pci_edu_deinit(hs_common_pci_edu_t *edu);
/**
 * \brief 推进EDU内部状态并处理待完成事件
 * \param edu EDU 实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_edu_loop(hs_common_pci_edu_t *edu);
/**
 * \brief 获取EDU对应的底层设备指针
 * \param edu EDU 实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_edu_device_get(hs_common_pci_edu_t *edu);


/* Config setter/getter APIs */
/**
 * \brief 将EDU配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_edu_config_init(hs_common_pci_edu_config_t *cfg);
/**
 * \brief 设置EDU配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_edu_config_mem_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取EDU配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_edu_config_mem_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置EDU配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_edu_config_lock_set(hs_common_pci_edu_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取EDU配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_edu_config_lock_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置EDU配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_edu_config_msi_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取EDU配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_edu_config_msi_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置EDU配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_edu_config_intx_set(hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取EDU配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_edu_config_intx_get(const hs_common_pci_edu_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置EDU配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_edu_config_ids_set(hs_common_pci_edu_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取EDU配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_edu_config_ids_get(const hs_common_pci_edu_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置EDU配置中的 dma_mask 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param dma_mask DMA 地址掩码
 */
void hs_common_pci_edu_config_dma_mask_set(hs_common_pci_edu_config_t *cfg, uint64_t dma_mask);
/**
 * \brief 读取EDU配置中的 dma_mask 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_edu_config_dma_mask_get(const hs_common_pci_edu_config_t *cfg);
/**
 * \brief 设置EDU配置中的 fact_steps 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param fact_steps fact 计算步数
 */
void hs_common_pci_edu_config_fact_steps_set(hs_common_pci_edu_config_t *cfg, uint32_t fact_steps);
/**
 * \brief 读取EDU配置中的 fact_steps 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_edu_config_fact_steps_get(const hs_common_pci_edu_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_EDU_H__
