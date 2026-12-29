/***************************************************************
 * Name:      pci_bus.h
 * Purpose:   声明PCI总线接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_BUS_H__
#define __HS_COMMON_PCI_CORE_PCI_BUS_H__
#include "pci_types.h"
#include "pci_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_pci_host;
struct hs_common_pci_bridge;
typedef struct hs_common_pci_bus hs_common_pci_bus_t;

typedef struct hs_common_pci_bus_entry
{
    hs_common_pci_device_t *dev;
    uint8_t devfn;
} hs_common_pci_bus_entry_t;

typedef void (*hs_common_pci_bus_intx_callback_t)(void *usr,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev,
        uint8_t pin_index, bool level);

struct hs_common_pci_bus
{
    uint8_t bus_num;
    uint8_t subordinate_bus;
    struct hs_common_pci_host *host;
    struct hs_common_pci_bridge *parent_bridge;
    hs_common_pci_bus_t *children[HS_COMMON_PCI_BUS_CHILD_MAX];
    uint8_t child_count;
    hs_common_pci_bus_entry_t entries[HS_COMMON_PCI_BUS_DEV_MAX];
    uint8_t dev_count;
    hs_common_pci_bus_intx_callback_t intx;
    void *intx_usr;
    struct
    {
        uint32_t initialized : 1;
        uint32_t express : 1;
        uint32_t linked : 1;
        uint32_t reserved : 29;
    } flags;
};

/**
 * \brief 获取PCI 总线结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_bus_get_size(void);
/**
 * \brief 初始化PCI 总线实例
 * \param bus 总线实例指针，可为空
 * \param bus_num 总线号
 * \param host 主机桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_init(hs_common_pci_bus_t *bus,
        uint8_t bus_num, struct hs_common_pci_host *host);
/**
 * \brief 释放并清零PCI 总线实例
 * \param bus 总线实例指针，可为空
 */
void hs_common_pci_bus_deinit(hs_common_pci_bus_t *bus);
/**
 * \brief 添加PCI 总线对象
 * \param bus 总线实例指针，可为空
 * \param devfn 设备功能号
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_add_device(hs_common_pci_bus_t *bus,
        uint8_t devfn, hs_common_pci_device_t *dev);
/**
 * \brief 移除PCI 总线对象
 * \param bus 总线实例指针，可为空
 * \param devfn 设备功能号
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_remove_device(hs_common_pci_bus_t *bus,
        uint8_t devfn);
/**
 * \brief 查找PCI 总线中的设备实例
 * \param bus 总线实例指针，可为空
 * \param devfn 设备功能号
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_bus_find_device(hs_common_pci_bus_t *bus,
        uint8_t devfn);
/**
 * \brief 添加PCI 总线对象
 * \param bus 总线实例指针，可为空
 * \param child child 参数
 * \param bridge 桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_add_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child, struct hs_common_pci_bridge *bridge);
/**
 * \brief 移除PCI 总线对象
 * \param bus 总线实例指针，可为空
 * \param child child 参数
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_remove_child(hs_common_pci_bus_t *bus,
        hs_common_pci_bus_t *child);
/**
 * \brief 查找PCI 总线对象
 * \param bus 总线实例指针，可为空
 * \param bus_num 总线号
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_bus_t *hs_common_pci_bus_find(hs_common_pci_bus_t *bus, uint8_t bus_num);
/**
 * \brief 读取PCI 总线相关数据/寄存器
 * \param bus 总线实例指针，可为空
 * \param bus_num 总线号
 * \param devfn 设备功能号
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_config_read(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t *value);
/**
 * \brief 写入PCI 总线相关数据/寄存器
 * \param bus 总线实例指针，可为空
 * \param bus_num 总线号
 * \param devfn 设备功能号
 * \param offset 偏移量
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_config_write(hs_common_pci_bus_t *bus,
        uint8_t bus_num, uint8_t devfn, uint32_t offset, uint8_t width, uint32_t data);
/**
 * \brief 读取PCI 总线 MMIO 寄存器
 * \param bus 总线实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_mmio_read(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t *value);
/**
 * \brief 写入PCI 总线 MMIO 寄存器
 * \param bus 总线实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_mmio_write(hs_common_pci_bus_t *bus,
        uint64_t addr, uint8_t width, uint64_t data);
/**
 * \brief 推进PCI 总线内部状态并处理待完成事件
 * \param bus 总线实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_loop(hs_common_pci_bus_t *bus);
/**
 * \brief 复位PCI 总线实例
 * \param bus 总线实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bus_reset(hs_common_pci_bus_t *bus);
/**
 * \brief 向总线/主机桥通知设备 INTx 电平变化
 * \param bus 总线实例指针，可为空
 * \param dev 设备实例指针，可为空
 * \param pin_index 中断引脚索引（从0开始）
 * \param level 电平状态，true 表示高电平
 */
void hs_common_pci_bus_intx_notify(hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index, bool level);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_BUS_H__
