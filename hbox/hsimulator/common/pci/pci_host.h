/***************************************************************
 * Name:      pci_host.h
 * Purpose:   声明PCI主机桥/Root Complex接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_HOST_H__
#define __HS_COMMON_PCI_CORE_PCI_HOST_H__
#include "pci_bus.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT 0xcf8u
#define HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT 0xcfcu

typedef struct hs_common_pci_host_mmio_window
{
    uint64_t base;
    uint64_t size;
} hs_common_pci_host_mmio_window_t;

/**
 * \brief 初始化PCI 主机桥实例
 * \param window MMIO 窗口结构指针，可为空
 */
void hs_common_pci_host_mmio_window_init(hs_common_pci_host_mmio_window_t *window);
/**
 * \brief 设置PCI 主机桥相关参数
 * \param window MMIO 窗口结构指针，可为空
 * \param base 基址（字节）
 * \param size 大小（字节）
 */
void hs_common_pci_host_mmio_window_set(hs_common_pci_host_mmio_window_t *window,
        uint64_t base, uint64_t size);
/**
 * \brief 读取PCI 主机桥相关状态/参数
 * \param window MMIO 窗口结构指针，可为空
 * \param base 基址（字节）
 * \param size 大小（字节）
 */
void hs_common_pci_host_mmio_window_get(const hs_common_pci_host_mmio_window_t *window,
        uint64_t *base, uint64_t *size);

typedef void (*hs_common_pci_host_irq_callback_t)(void *usr, uint8_t line, bool level);
typedef uint8_t (*hs_common_pci_host_irq_map_callback_t)(void *usr,
        hs_common_pci_bus_t *bus, hs_common_pci_device_t *dev, uint8_t pin_index);

typedef struct hs_common_pci_host_config
{
    hs_common_pci_lock_t lock;
    uint8_t root_bus_num;
    struct
    {
        uint32_t ecam : 1;
        uint32_t legacy_cf8 : 1;
        uint32_t reserved : 30;
    } flags;
    uint64_t ecam_base;
    uint64_t ecam_size;
    uint8_t ecam_start_bus;
    uint16_t ecam_bus_count;
    uint16_t cfg_addr_port;
    uint16_t cfg_data_port;
    hs_common_pci_host_mmio_window_t windows[HS_COMMON_PCI_HOST_WINDOWS_MAX];
    hs_common_pci_host_irq_callback_t irq;
    hs_common_pci_host_irq_map_callback_t irq_map;
    void *irq_usr;
} hs_common_pci_host_config_t;

typedef struct hs_common_pci_host
{
    hs_common_pci_lock_t lock;
    hs_common_pci_bus_t root_bus;
    hs_common_pci_host_mmio_window_t windows[HS_COMMON_PCI_HOST_WINDOWS_MAX];
    uint64_t ecam_base;
    uint64_t ecam_size;
    uint8_t ecam_start_bus;
    uint16_t ecam_bus_count;
    uint16_t cfg_addr_port;
    uint16_t cfg_data_port;
    uint32_t cfg_addr;
    hs_common_pci_host_irq_callback_t irq;
    hs_common_pci_host_irq_map_callback_t irq_map;
    void *irq_usr;
    uint8_t irq_levels;
    struct
    {
        hs_common_pci_device_t *dev;
        uint8_t line;
        uint8_t active;
    } intx_sources[HS_COMMON_PCI_HOST_INTX_SOURCES_MAX];
    struct
    {
        uint32_t initialized : 1;
        uint32_t ecam : 1;
        uint32_t legacy_cf8 : 1;
        uint32_t reset_in_progress : 1;
        uint32_t reserved : 28;
    } flags;
} hs_common_pci_host_t;

/**
 * \brief 获取PCI 主机桥结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_host_get_size(void);
/**
 * \brief 初始化PCI 主机桥实例
 * \param host 主机桥实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_init(hs_common_pci_host_t *host,
        const hs_common_pci_host_config_t *cfg);
/**
 * \brief 释放并清零PCI 主机桥实例
 * \param host 主机桥实例指针，可为空
 */
void hs_common_pci_host_deinit(hs_common_pci_host_t *host);
/**
 * \brief 获取PCI 主机桥根总线指针
 * \param host 主机桥实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_bus_t *hs_common_pci_host_root_bus_get(hs_common_pci_host_t *host);
/**
 * \brief 读取PCI 主机桥相关数据/寄存器
 * \param host 主机桥实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_ecam_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t *value);
/**
 * \brief 写入PCI 主机桥相关数据/寄存器
 * \param host 主机桥实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_ecam_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint32_t data);
/**
 * \brief 读取PCI 主机桥相关数据/寄存器
 * \param host 主机桥实例指针，可为空
 * \param port 端口实例指针，可为空
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_legacy_io_read(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t *value);
/**
 * \brief 写入PCI 主机桥相关数据/寄存器
 * \param host 主机桥实例指针，可为空
 * \param port 端口实例指针，可为空
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_legacy_io_write(hs_common_pci_host_t *host,
        uint16_t port, uint8_t width, uint32_t data);
/**
 * \brief 读取PCI 主机桥 MMIO 寄存器
 * \param host 主机桥实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param value 值或输出指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_mmio_read(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t *value);
/**
 * \brief 写入PCI 主机桥 MMIO 寄存器
 * \param host 主机桥实例指针，可为空
 * \param addr 地址（字节单位）
 * \param width 访问宽度（字节）
 * \param data 写入数据
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_mmio_write(hs_common_pci_host_t *host,
        uint64_t addr, uint8_t width, uint64_t data);
/**
 * \brief 推进PCI 主机桥内部状态并处理待完成事件
 * \param host 主机桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_loop(hs_common_pci_host_t *host);
/**
 * \brief 复位PCI 主机桥实例
 * \param host 主机桥实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_host_reset(hs_common_pci_host_t *host);


/* Config setter/getter APIs */
/**
 * \brief 将PCI 主机桥配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_host_config_init(hs_common_pci_host_config_t *cfg);
/**
 * \brief 设置PCI 主机桥配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_host_config_lock_set(hs_common_pci_host_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取PCI 主机桥配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_host_config_lock_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置PCI 主机桥配置中的 root_bus 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param root_bus_num 根总线号
 */
void hs_common_pci_host_config_root_bus_set(hs_common_pci_host_config_t *cfg, uint8_t root_bus_num);
/**
 * \brief 读取PCI 主机桥配置中的 root_bus 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_pci_host_config_root_bus_get(const hs_common_pci_host_config_t *cfg);
/**
 * \brief 设置PCI 主机桥配置中的 ecam 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param enable 是否使能
 * \param base 基址
 * \param size 大小（字节）
 * \param start_bus 起始总线号
 * \param bus_count 总线数量
 */
void hs_common_pci_host_config_ecam_set(hs_common_pci_host_config_t *cfg, bool enable, uint64_t base, uint64_t size, uint8_t start_bus, uint16_t bus_count);
/**
 * \brief 读取PCI 主机桥配置中的 ecam 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param enable 是否使能
 * \param base 基址
 * \param size 大小（字节）
 * \param start_bus 起始总线号
 * \param bus_count 总线数量
 */
void hs_common_pci_host_config_ecam_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint64_t *base, uint64_t *size, uint8_t *start_bus, uint16_t *bus_count);
/**
 * \brief 设置PCI 主机桥配置中的 legacy 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param enable 是否使能
 * \param addr_port 配置地址端口
 * \param data_port 配置数据端口
 */
void hs_common_pci_host_config_legacy_set(hs_common_pci_host_config_t *cfg, bool enable, uint16_t addr_port, uint16_t data_port);
/**
 * \brief 读取PCI 主机桥配置中的 legacy 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param enable 是否使能
 * \param addr_port 配置地址端口
 * \param data_port 配置数据端口
 */
void hs_common_pci_host_config_legacy_get(const hs_common_pci_host_config_t *cfg, bool *enable, uint16_t *addr_port, uint16_t *data_port);
/**
 * \brief 设置PCI 主机桥配置中的 window 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param index 索引
 * \param base 基址
 * \param size 大小（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_host_config_window_set(hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t base, uint64_t size);
/**
 * \brief 读取PCI 主机桥配置中的 window 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param index 索引
 * \param base 基址
 * \param size 大小（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_host_config_window_get(const hs_common_pci_host_config_t *cfg, uint8_t index, uint64_t *base, uint64_t *size);
/**
 * \brief 设置PCI 主机桥配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param irq 中断号/回调
 * \param irq_map 中断映射回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_host_config_irq_set(hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t irq, hs_common_pci_host_irq_map_callback_t irq_map, void *usr);
/**
 * \brief 读取PCI 主机桥配置中的 irq 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param irq 中断回调函数指针，可为空
 * \param irq_map 中断映射回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_host_config_irq_get(const hs_common_pci_host_config_t *cfg, hs_common_pci_host_irq_callback_t *irq, hs_common_pci_host_irq_map_callback_t *irq_map, void **usr);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_HOST_H__
