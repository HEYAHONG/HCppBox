/***************************************************************
 * Name:      pci_serial.h
 * Purpose:   声明PCI串口设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
#define __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
#include "pci_endpoint.h"
#include "../serial/8250/8250.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_serial_config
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
    hs_common_serial_8250_io_callback_t io;
    void *io_usr;
    size_t clk_freq;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_serial_config_t;

typedef struct hs_common_pci_serial
{
    hs_common_pci_endpoint_t ep;
    hs_common_serial_8250_t uart;
    hs_common_serial_8250_io_callback_t user_io;
    void *user_io_usr;
    size_t clk_freq;
    struct
    {
        uint32_t initialized : 1;
        uint32_t intx_active : 1;
        uint32_t msi_enable : 1;
        uint32_t reserved : 29;
    } flags;
} hs_common_pci_serial_t;

/**
 * \brief 获取PCI 串口结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_serial_get_size(void);
/**
 * \brief 初始化PCI 串口实例
 * \param serial 序列号字符串，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_serial_init(hs_common_pci_serial_t *serial,
        const hs_common_pci_serial_config_t *cfg);
/**
 * \brief 释放并清零PCI 串口实例
 * \param serial 序列号字符串，可为空
 */
void hs_common_pci_serial_deinit(hs_common_pci_serial_t *serial);
/**
 * \brief 推进PCI 串口内部状态并处理待完成事件
 * \param serial 序列号字符串，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_serial_loop(hs_common_pci_serial_t *serial);
/**
 * \brief 获取PCI 串口内部串口实例指针
 * \param serial 序列号字符串，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_serial_8250_t *hs_common_pci_serial_uart_get(hs_common_pci_serial_t *serial);


/* Config setter/getter APIs */
/**
 * \brief 将PCI 串口配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_serial_config_init(hs_common_pci_serial_config_t *cfg);
/**
 * \brief 设置PCI 串口配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_serial_config_mem_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取PCI 串口配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_serial_config_mem_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置PCI 串口配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_serial_config_lock_set(hs_common_pci_serial_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取PCI 串口配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_serial_config_lock_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置PCI 串口配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_msi_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取PCI 串口配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_msi_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 串口配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_intx_set(hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取PCI 串口配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_intx_get(const hs_common_pci_serial_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 串口配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_serial_config_ids_set(hs_common_pci_serial_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取PCI 串口配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_serial_config_ids_get(const hs_common_pci_serial_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置PCI 串口配置中的 io 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_io_set(hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t callback, void *usr);
/**
 * \brief 读取PCI 串口配置中的 io 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_serial_config_io_get(const hs_common_pci_serial_config_t *cfg, hs_common_serial_8250_io_callback_t *callback, void **usr);
/**
 * \brief 设置PCI 串口配置中的 clk_freq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param clk_freq 串口时钟频率（Hz）
 */
void hs_common_pci_serial_config_clk_freq_set(hs_common_pci_serial_config_t *cfg, size_t clk_freq);
/**
 * \brief 读取PCI 串口配置中的 clk_freq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_serial_config_clk_freq_get(const hs_common_pci_serial_config_t *cfg);
/**
 * \brief 设置PCI 串口配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_serial_config_msi_enable_set(hs_common_pci_serial_config_t *cfg, bool msi_enable);
/**
 * \brief 读取PCI 串口配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_serial_config_msi_enable_get(const hs_common_pci_serial_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_SERIAL_H__
