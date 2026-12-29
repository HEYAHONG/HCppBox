/***************************************************************
 * Name:      pci_ac97.h
 * Purpose:   声明AC97 PCI音频控制器设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_AC97_H__
#define __HS_COMMON_PCI_DEVICE_AC97_H__
#include "../../pci_endpoint.h"
#include "pci_ac97_regs.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_ac97 hs_common_pci_ac97_t;

typedef struct hs_common_pci_ac97_backend
{
    void *usr;
    bool (*pcm_out)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
            const uint8_t *buf, size_t len, uint32_t rate);
    bool (*pcm_in)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
            uint8_t *buf, size_t len, uint32_t rate);
} hs_common_pci_ac97_backend_t;

/**
 * \brief 初始化AC97实例
 * \param backend 后端结构指针，可为空
 */
void hs_common_pci_ac97_backend_init(hs_common_pci_ac97_backend_t *backend);
/**
 * \brief 设置AC97相关参数
 * \param backend 后端结构指针，可为空
 * \param pcm_out_cb pcm_out_cb 回调函数指针，可为空
 * \param pcm_in_cb pcm_in_cb 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_backend_callbacks_set(hs_common_pci_ac97_backend_t *backend,
        bool (*pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (*pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void *usr);
/**
 * \brief 读取AC97相关状态/参数
 * \param backend 后端结构指针，可为空
 * \param bool (**pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel, const uint8_t *buf, size_t len, uint32_t rate) bool (**pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel, const uint8_t *buf, size_t len, uint32_t rate) 参数
 * \param bool (**pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel, uint8_t *buf, size_t len, uint32_t rate) bool (**pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel, uint8_t *buf, size_t len, uint32_t rate) 参数
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_backend_callbacks_get(const hs_common_pci_ac97_backend_t *backend,
        bool (**pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (**pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void **usr);

typedef struct hs_common_pci_ac97_config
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
    const hs_common_pci_ac97_backend_t *backend;
    uint32_t max_bdl_per_loop;
    uint32_t msi_enable : 1;
    uint32_t reserved : 31;
} hs_common_pci_ac97_config_t;

typedef struct hs_common_pci_ac97_channel
{
    uint32_t bdbar;
    uint8_t civ;
    uint8_t lvi;
    uint16_t sr;
    uint16_t picb;
    uint8_t piv;
    uint8_t cr;
} hs_common_pci_ac97_channel_t;

struct hs_common_pci_ac97
{
    hs_common_pci_endpoint_t ep;
    hs_common_pci_ac97_backend_t backend;
    uint16_t mixer[HS_COMMON_PCI_AC97_MIX_REG_MAX];
    hs_common_pci_ac97_channel_t ch[HS_COMMON_PCI_AC97_CH_MAX];
    uint32_t glob_cnt;
    uint32_t glob_sta;
    uint32_t cas;
    uint8_t dma_buf[HS_COMMON_PCI_AC97_BUF_SIZE];
    uint32_t max_bdl_per_loop;
    struct
    {
        uint32_t initialized : 1;
        uint32_t msi_enable : 1;
        uint32_t irq_level : 1;
        uint32_t reserved : 29;
    } flags;
};

/**
 * \brief 获取AC97结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_pci_ac97_get_size(void);
/**
 * \brief 初始化AC97实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_ac97_init(hs_common_pci_ac97_t *dev,
        const hs_common_pci_ac97_config_t *cfg);
/**
 * \brief 释放并清零AC97实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_ac97_deinit(hs_common_pci_ac97_t *dev);
/**
 * \brief 推进AC97内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_ac97_loop(hs_common_pci_ac97_t *dev);
/**
 * \brief 获取AC97对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
hs_common_pci_device_t *hs_common_pci_ac97_device_get(hs_common_pci_ac97_t *dev);


/* Config setter/getter APIs */
/**
 * \brief 将AC97配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_pci_ac97_config_init(hs_common_pci_ac97_config_t *cfg);
/**
 * \brief 设置AC97配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ac97_config_mem_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_guest_mem_t *value);
/**
 * \brief 读取AC97配置中的 mem 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ac97_config_mem_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_guest_mem_t *value);
/**
 * \brief 设置AC97配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ac97_config_lock_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_lock_t *value);
/**
 * \brief 读取AC97配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ac97_config_lock_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_lock_t *value);
/**
 * \brief 设置AC97配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_config_msi_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr);
/**
 * \brief 读取AC97配置中的 msi 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_config_msi_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr);
/**
 * \brief 设置AC97配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_config_intx_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr);
/**
 * \brief 读取AC97配置中的 intx 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param callback 回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_ac97_config_intx_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr);
/**
 * \brief 设置AC97配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_ac97_config_ids_set(hs_common_pci_ac97_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision);
/**
 * \brief 读取AC97配置中的 ids 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param vendor_id 厂商 ID
 * \param device_id 设备 ID
 * \param subsystem_vendor_id 子系统厂商 ID
 * \param subsystem_id 子系统 ID
 * \param revision 修订号
 */
void hs_common_pci_ac97_config_ids_get(const hs_common_pci_ac97_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision);
/**
 * \brief 设置AC97配置中的 backend 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_ac97_config_backend_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_ac97_backend_t *value);
/**
 * \brief 读取AC97配置中的 backend 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应对象指针，失败或不可用时返回 NULL
 */
const hs_common_pci_ac97_backend_t *hs_common_pci_ac97_config_backend_get(const hs_common_pci_ac97_config_t *cfg);
/**
 * \brief 设置AC97配置中的 max_bdl_per_loop 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param max_bdl_per_loop 每次 loop 最大 BDL 处理数
 */
void hs_common_pci_ac97_config_max_bdl_per_loop_set(hs_common_pci_ac97_config_t *cfg, uint32_t max_bdl_per_loop);
/**
 * \brief 读取AC97配置中的 max_bdl_per_loop 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_ac97_config_max_bdl_per_loop_get(const hs_common_pci_ac97_config_t *cfg);
/**
 * \brief 设置AC97配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param msi_enable 是否使能 MSI
 */
void hs_common_pci_ac97_config_msi_enable_set(hs_common_pci_ac97_config_t *cfg, bool msi_enable);
/**
 * \brief 读取AC97配置中的 msi_enable 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_ac97_config_msi_enable_get(const hs_common_pci_ac97_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_DEVICE_AC97_H__
