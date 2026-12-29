/***************************************************************
 * Name:      pci_rtl8169.h
 * Purpose:   声明RTL8169/RTL8168网卡设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_RTL8169_H__
#define __HS_COMMON_PCI_DEVICE_RTL8169_H__
#include "../../pci_endpoint.h"
#include "pci_rtl8169_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_rtl8169 hs_common_pci_rtl8169_t;

typedef bool (*hs_common_pci_rtl8169_tx_callback_t)(void *usr,
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len);

typedef struct hs_common_pci_rtl8169_config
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
    uint8_t mac[6];
    hs_common_pci_rtl8169_tx_callback_t tx;
    void *tx_usr;
    uint32_t msi_enable : 1;
    uint32_t link_down : 1;
    uint32_t reserved : 30;
} hs_common_pci_rtl8169_config_t;

typedef struct hs_common_pci_rtl8169_ring
{
    uint32_t addr_lo;
    uint32_t addr_hi;
    uint16_t index;
    uint16_t reserved;
} hs_common_pci_rtl8169_ring_t;

struct hs_common_pci_rtl8169
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_rtl8169_tx_callback_t tx;
    void *tx_usr;
    uint8_t mac[6];
    uint8_t mar[8];
    hs_common_pci_rtl8169_ring_t tx_ring;
    hs_common_pci_rtl8169_ring_t rx_ring;
    uint8_t cr;
    uint16_t imr;
    uint16_t isr;
    uint16_t rcr;
    uint16_t rms;
    uint16_t mtps;
    uint16_t cpcr;
    uint32_t phyar;
    uint32_t phydr;
    uint16_t phy_regs[32];
    struct
    {
        uint32_t pins;
        uint32_t addr;
        uint32_t word;
        uint32_t cbit;
        uint32_t read : 1;
        uint32_t reserved : 31;
    } eeprom;
    uint8_t tx_buf[HS_COMMON_PCI_RTL8169_FRAME_MAX];
    uint32_t tx_len;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t link_up : 1;
        uint32_t irq_level : 1;
        uint32_t reserved : 28;
    } flags;
};

/**
 * \brief 获取RTL8169结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_rtl8169_get_size(void);
/**
 * \brief 初始化RTL8169实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_init(
        hs_common_pci_rtl8169_t *dev,
        const hs_common_pci_rtl8169_config_t *cfg);
/**
 * \brief 释放并清零RTL8169实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_rtl8169_deinit(hs_common_pci_rtl8169_t *dev);
/**
 * \brief 推进RTL8169内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_loop(
        hs_common_pci_rtl8169_t *dev);
/**
 * \brief 获取RTL8169对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_rtl8169_device_get(
        hs_common_pci_rtl8169_t *dev);
/**
 * \brief 向 RTL8169 注入接收以太网帧
 * \param dev 设备实例指针，可为空
 * \param frame frame 参数
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_rx_inject(
        hs_common_pci_rtl8169_t *dev, const uint8_t *frame, size_t len);
/**
 * \brief 设置RTL8169相关参数
 * \param dev 设备实例指针，可为空
 * \param up up 参数
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_link_set(
        hs_common_pci_rtl8169_t *dev, bool up);
/**
 * \brief 读取RTL8169相关状态/参数
 * \param dev 设备实例指针，可为空
 * \param mac MAC 地址数组
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_rtl8169_mac_get(
        const hs_common_pci_rtl8169_t *dev, uint8_t mac[6]);


/* Config setter/getter APIs */
/**
 * \brief 将RTL8169配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_rtl8169_config_init(hs_common_pci_rtl8169_config_t *cfg);
/**
 * \brief 设置RTL8169配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_rtl8169_config_mem_set(hs_common_pci_rtl8169_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取RTL8169配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_rtl8169_config_mem_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置RTL8169配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_rtl8169_config_lock_set(hs_common_pci_rtl8169_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取RTL8169配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_rtl8169_config_lock_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置RTL8169配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_msi_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取RTL8169配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_msi_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置RTL8169配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_intx_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取RTL8169配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_intx_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置RTL8169配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_rtl8169_config_ids_set(hs_common_pci_rtl8169_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取RTL8169配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_rtl8169_config_ids_get(const hs_common_pci_rtl8169_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置RTL8169配置中的 mac 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param mac MAC 地址数组
 */
void hs_common_pci_rtl8169_config_mac_set(hs_common_pci_rtl8169_config_t *cfg, const uint8_t mac[6]);
/**
 * \brief 读取RTL8169配置中的 mac 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param mac MAC 地址数组
 */
void hs_common_pci_rtl8169_config_mac_get(const hs_common_pci_rtl8169_config_t *cfg, uint8_t mac[6]);
/**
 * \brief 设置RTL8169配置中的 tx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_tx_set(hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_rtl8169_tx_callback_t callback, void *usr);
/**
 * \brief 读取RTL8169配置中的 tx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_rtl8169_config_tx_get(const hs_common_pci_rtl8169_config_t *cfg, hs_common_pci_rtl8169_tx_callback_t *callback, void **usr);
/**
 * \brief 设置RTL8169配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_rtl8169_config_msi_enable_set(hs_common_pci_rtl8169_config_t *cfg, bool msi_enable);
/**
 * \brief 读取RTL8169配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_rtl8169_config_msi_enable_get(const hs_common_pci_rtl8169_config_t *cfg);
/**
 * \brief 设置RTL8169配置中的 link_down 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param link_down 是否处于链路断开状态
 */
void hs_common_pci_rtl8169_config_link_down_set(hs_common_pci_rtl8169_config_t *cfg, bool link_down);
/**
 * \brief 读取RTL8169配置中的 link_down 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_rtl8169_config_link_down_get(const hs_common_pci_rtl8169_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_RTL8169_H__
