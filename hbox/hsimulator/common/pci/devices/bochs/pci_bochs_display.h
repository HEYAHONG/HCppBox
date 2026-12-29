/***************************************************************
 * Name:      pci_bochs_display.h
 * Purpose:   声明Bochs Display设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
#define __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
#include "../../pci_endpoint.h"
#include "pci_bochs_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_bochs_display_mode
{
    uint32_t width;
    uint32_t height;
    uint32_t bpp;
    uint32_t bytepp;
    uint32_t stride;
    uint32_t virt_width;
    uint32_t x_offset;
    uint32_t y_offset;
    uint64_t offset;
    uint64_t size;
    uint32_t valid : 1;
    uint32_t big_endian : 1;
    uint32_t reserved : 30;
} hs_common_pci_bochs_display_mode_t;

/**
 * \brief 初始化Bochs Display实例
 * \param mode 显示模式结构指针，可为空
 */
void hs_common_pci_bochs_display_mode_init(hs_common_pci_bochs_display_mode_t *mode);
/**
 * \brief 设置Bochs Display相关参数
 * \param mode 显示模式结构指针，可为空
 * \param width 访问宽度（字节）
 * \param height 高度
 * \param bpp 每像素位数
 * \param bytepp 每像素字节数
 * \param stride 行跨度
 */
void hs_common_pci_bochs_display_mode_geometry_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t width,
        uint32_t height, uint32_t bpp, uint32_t bytepp, uint32_t stride);
/**
 * \brief 读取Bochs Display相关状态/参数
 * \param mode 显示模式结构指针，可为空
 * \param width 访问宽度（字节）
 * \param height 高度
 * \param bpp 每像素位数
 * \param bytepp 每像素字节数
 * \param stride 行跨度
 */
void hs_common_pci_bochs_display_mode_geometry_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *width,
        uint32_t *height, uint32_t *bpp, uint32_t *bytepp, uint32_t *stride);
/**
 * \brief 设置Bochs Display相关参数
 * \param mode 显示模式结构指针，可为空
 * \param virt_width 虚拟宽度
 * \param x_offset X 偏移
 * \param y_offset Y 偏移
 */
void hs_common_pci_bochs_display_mode_virtual_set(
        hs_common_pci_bochs_display_mode_t *mode, uint32_t virt_width,
        uint32_t x_offset, uint32_t y_offset);
/**
 * \brief 读取Bochs Display相关状态/参数
 * \param mode 显示模式结构指针，可为空
 * \param virt_width 虚拟宽度
 * \param x_offset X 偏移
 * \param y_offset Y 偏移
 */
void hs_common_pci_bochs_display_mode_virtual_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint32_t *virt_width,
        uint32_t *x_offset, uint32_t *y_offset);
/**
 * \brief 设置Bochs Display相关参数
 * \param mode 显示模式结构指针，可为空
 * \param offset 偏移量
 * \param size 大小（字节）
 */
void hs_common_pci_bochs_display_mode_memory_set(
        hs_common_pci_bochs_display_mode_t *mode, uint64_t offset, uint64_t size);
/**
 * \brief 读取Bochs Display相关状态/参数
 * \param mode 显示模式结构指针，可为空
 * \param offset 寄存器/配置空间字节偏移
 * \param size 大小（字节）
 */
void hs_common_pci_bochs_display_mode_memory_get(
        const hs_common_pci_bochs_display_mode_t *mode, uint64_t *offset,
        uint64_t *size);
/**
 * \brief 设置Bochs Display相关参数
 * \param mode 显示模式结构指针，可为空
 * \param valid 是否有效
 * \param big_endian 是否大端格式
 */
void hs_common_pci_bochs_display_mode_flags_set(
        hs_common_pci_bochs_display_mode_t *mode, bool valid, bool big_endian);
/**
 * \brief 读取Bochs Display相关状态/参数
 * \param mode 显示模式结构指针，可为空
 * \param valid 是否有效
 * \param big_endian 是否大端格式
 */
void hs_common_pci_bochs_display_mode_flags_get(
        const hs_common_pci_bochs_display_mode_t *mode, bool *valid,
        bool *big_endian);

typedef struct hs_common_pci_bochs_display hs_common_pci_bochs_display_t;

typedef void (*hs_common_pci_bochs_display_update_callback_t)(void *usr,
        hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_mode_t *mode);

typedef struct hs_common_pci_bochs_display_config
{
    hs_common_pci_lock_t lock;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsystem_vendor_id;
    uint16_t subsystem_id;
    uint8_t revision;
    uint8_t *vram;
    size_t vram_size;
    hs_common_pci_bochs_display_update_callback_t update;
    void *update_usr;
} hs_common_pci_bochs_display_config_t;

struct hs_common_pci_bochs_display
{
    hs_common_pci_endpoint_t ep;
    uint8_t *vram;
    size_t vram_size;
    hs_common_pci_bochs_display_update_callback_t update;
    void *update_usr;
    uint16_t xres;
    uint16_t yres;
    uint16_t bpp;
    uint16_t enable;
    uint16_t bank;
    uint16_t virt_width;
    uint16_t virt_height;
    uint16_t x_offset;
    uint16_t y_offset;
    hs_common_pci_bochs_display_mode_t mode;
    struct
    {
        uint32_t initialized : 1;
        uint32_t big_endian : 1;
        uint32_t reserved : 30;
    } flags;
};

/**
 * \brief 获取Bochs Display结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_bochs_display_get_size(void);
/**
 * \brief 初始化Bochs Display实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bochs_display_init(
        hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_config_t *cfg);
/**
 * \brief 释放并清零Bochs Display实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_bochs_display_deinit(hs_common_pci_bochs_display_t *dev);
/**
 * \brief 推进Bochs Display内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bochs_display_loop(
        hs_common_pci_bochs_display_t *dev);
/**
 * \brief 获取Bochs Display对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_bochs_display_device_get(
        hs_common_pci_bochs_display_t *dev);
/**
 * \brief 获取Bochs Display当前显示模式
 * \param dev 设备实例指针，可为空
 * \param mode 显示模式结构指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bochs_display_mode_get(
        hs_common_pci_bochs_display_t *dev,
        hs_common_pci_bochs_display_mode_t *mode);
/**
 * \brief 读取Bochs Display相关状态/参数
 * \param dev 设备实例指针，可为空
 * \param vram VRAM 缓冲指针，可为空
 * \param size 大小（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_bochs_display_vram_get(
        hs_common_pci_bochs_display_t *dev,
        const uint8_t **vram, size_t *size);


/* Config setter/getter APIs */
/**
 * \brief 将Bochs Display配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_bochs_display_config_init(hs_common_pci_bochs_display_config_t *cfg);
/**
 * \brief 设置Bochs Display配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bochs_display_config_lock_set(hs_common_pci_bochs_display_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取Bochs Display配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_bochs_display_config_lock_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置Bochs Display配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_bochs_display_config_ids_set(hs_common_pci_bochs_display_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取Bochs Display配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_bochs_display_config_ids_get(const hs_common_pci_bochs_display_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置Bochs Display配置中的 vram 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vram VRAM 缓冲指针，可为空
 * \param vram_size VRAM 大小（字节）
 */
void hs_common_pci_bochs_display_config_vram_set(hs_common_pci_bochs_display_config_t *cfg, uint8_t *vram, size_t vram_size);
/**
 * \brief 读取Bochs Display配置中的 vram 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vram VRAM 缓冲指针，可为空
 * \param vram_size VRAM 大小（字节）
 */
void hs_common_pci_bochs_display_config_vram_get(const hs_common_pci_bochs_display_config_t *cfg, uint8_t **vram, size_t *vram_size);
/**
 * \brief 设置Bochs Display配置中的 update 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bochs_display_config_update_set(hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t callback, void *usr);
/**
 * \brief 读取Bochs Display配置中的 update 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_bochs_display_config_update_get(const hs_common_pci_bochs_display_config_t *cfg, hs_common_pci_bochs_display_update_callback_t *callback, void **usr);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_BOCHS_DISPLAY_H__
