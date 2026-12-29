/***************************************************************
 * Name:      usb_device.h
 * Purpose:   声明USB设备核心接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_USB_CORE_USB_DEVICE_H__
#define __HS_COMMON_USB_CORE_USB_DEVICE_H__
#include "usb_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_usb_device hs_common_usb_device_t;

typedef struct hs_common_usb_device_ops
{
    hs_common_usb_error_t (*descriptor_get)(hs_common_usb_device_t *dev,
            uint8_t type, uint8_t index, const uint8_t **data, size_t *len);
    hs_common_usb_error_t (*control)(hs_common_usb_device_t *dev,
            const hs_common_usb_setup_t *setup, uint8_t *data,
            size_t capacity, size_t *actual);
    hs_common_usb_error_t (*endpoint_in)(hs_common_usb_device_t *dev,
            uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual);
    hs_common_usb_error_t (*endpoint_out)(hs_common_usb_device_t *dev,
            uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual);
    void (*reset)(hs_common_usb_device_t *dev);
    hs_common_usb_error_t (*loop)(hs_common_usb_device_t *dev);
} hs_common_usb_device_ops_t;

/**
 * \brief 初始化USB 设备实例
 * \param ops 设备操作表指针，可为空
 */
void hs_common_usb_device_ops_init(hs_common_usb_device_ops_t *ops);
/**
 * \brief 设置USB 设备相关参数
 * \param ops 设备操作表指针，可为空
 * \param descriptor_get_cb 描述符获取回调函数指针，可为空
 * \param control_cb 控制请求回调函数指针，可为空
 */
void hs_common_usb_device_ops_control_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (*control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual));
/**
 * \brief 读取USB 设备相关状态/参数
 * \param ops 设备操作表指针，可为空
 * \param hs_common_usb_error_t (**descriptor_get_cb)(hs_common_usb_device_t *dev, uint8_t type, uint8_t index, const uint8_t **data, size_t *len) hs_common_usb_error_t (**descriptor_get_cb)(hs_common_usb_device_t *dev, uint8_t type, uint8_t index, const uint8_t **data, size_t *len) 参数
 * \param hs_common_usb_error_t (**control_cb)(hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup, uint8_t *data, size_t capacity, size_t *actual) hs_common_usb_error_t (**control_cb)(hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup, uint8_t *data, size_t capacity, size_t *actual) 参数
 */
void hs_common_usb_device_ops_control_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (**control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual));
/**
 * \brief 设置USB 设备相关参数
 * \param ops 设备操作表指针，可为空
 * \param endpoint_in_cb 端点 IN 回调函数指针，可为空
 * \param endpoint_out_cb 端点 OUT 回调函数指针，可为空
 */
void hs_common_usb_device_ops_endpoint_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (*endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual));
/**
 * \brief 读取USB 设备相关状态/参数
 * \param ops 设备操作表指针，可为空
 * \param hs_common_usb_error_t (**endpoint_in_cb)(hs_common_usb_device_t *dev, uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual) hs_common_usb_error_t (**endpoint_in_cb)(hs_common_usb_device_t *dev, uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual) 参数
 * \param hs_common_usb_error_t (**endpoint_out_cb)(hs_common_usb_device_t *dev, uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual) hs_common_usb_error_t (**endpoint_out_cb)(hs_common_usb_device_t *dev, uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual) 参数
 */
void hs_common_usb_device_ops_endpoint_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (**endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual));
/**
 * \brief 设置USB 设备相关参数
 * \param ops 设备操作表指针，可为空
 * \param reset_cb 复位回调函数指针，可为空
 * \param loop_cb 循环回调函数指针，可为空
 */
void hs_common_usb_device_ops_lifecycle_set(hs_common_usb_device_ops_t *ops,
        void (*reset_cb)(hs_common_usb_device_t *dev),
        hs_common_usb_error_t (*loop_cb)(hs_common_usb_device_t *dev));
/**
 * \brief 读取USB 设备相关状态/参数
 * \param ops 设备操作表指针，可为空
 * \param void (**reset_cb)(hs_common_usb_device_t *dev) void (**reset_cb)(hs_common_usb_device_t *dev) 参数
 * \param hs_common_usb_error_t (**loop_cb)(hs_common_usb_device_t *dev) hs_common_usb_error_t (**loop_cb)(hs_common_usb_device_t *dev) 参数
 */
void hs_common_usb_device_ops_lifecycle_get(const hs_common_usb_device_ops_t *ops,
        void (**reset_cb)(hs_common_usb_device_t *dev),
        hs_common_usb_error_t (**loop_cb)(hs_common_usb_device_t *dev));

typedef struct hs_common_usb_device_config
{
    const hs_common_usb_device_ops_t *ops;
    void *usr;
    hs_common_usb_lock_t lock;
    uint8_t speed;
    uint32_t reserved;
} hs_common_usb_device_config_t;

struct hs_common_usb_device
{
    const hs_common_usb_device_ops_t *ops;
    void *usr;
    hs_common_usb_lock_t lock;
    uint8_t speed;
    uint8_t address;
    uint8_t configuration;
    uint16_t ep_halt_in;
    uint16_t ep_halt_out;
    struct
    {
        uint32_t initialized : 1;
        uint32_t suspended : 1;
        uint32_t remote_wakeup : 1;
        uint32_t reserved : 29;
    } flags;
};

/**
 * \brief 设置组件相关参数
 * \param setup USB 控制请求结构指针，可为空
 * \param out out 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_setup_parse(const uint8_t setup[8], hs_common_usb_setup_t *out);
/**
 * \brief 设置组件相关参数
 * \param setup USB 控制请求结构指针，可为空
 * \param out out 参数
 */
void hs_common_usb_setup_pack(const hs_common_usb_setup_t *setup, uint8_t out[8]);

/**
 * \brief 获取USB 设备结构体占用的字节大小
 * \return 返回对应结构或数据的大小（字节）
 */
size_t hs_common_usb_device_get_size(void);
/**
 * \brief 初始化USB 设备实例
 * \param dev 设备实例指针，可为空
 * \param cfg 配置结构体指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_init(hs_common_usb_device_t *dev,
        const hs_common_usb_device_config_t *cfg);
/**
 * \brief 释放并清零USB 设备实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_device_deinit(hs_common_usb_device_t *dev);
/**
 * \brief 复位USB 设备实例
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_reset(hs_common_usb_device_t *dev);
/**
 * \brief 推进USB 设备内部状态并处理待完成事件
 * \param dev 设备实例指针，可为空
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_loop(hs_common_usb_device_t *dev);
/**
 * \brief 获取 USB 设备锁
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_device_lock(hs_common_usb_device_t *dev);
/**
 * \brief 释放 USB 设备锁
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_device_unlock(hs_common_usb_device_t *dev);

/**
 * \brief 添加USB 设备对象
 * \param dev 设备实例指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_device_address_get(hs_common_usb_device_t *dev);
/**
 * \brief 读取USB 设备相关状态/参数
 * \param dev 设备实例指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_device_configuration_get(hs_common_usb_device_t *dev);
/**
 * \brief 读取USB 设备相关状态/参数
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_device_remote_wakeup_get(hs_common_usb_device_t *dev);
/**
 * \brief 读取USB 设备相关状态/参数
 * \param dev 设备实例指针，可为空
 * \param ep_addr ep_addr 地址参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_device_endpoint_halt_get(hs_common_usb_device_t *dev, uint8_t ep_addr);
/**
 * \brief 初始化USB 设备实例
 * \param dev 设备实例指针，可为空
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_usb_device_initialized(const hs_common_usb_device_t *dev);

/**
 * \brief 处理一次 USB 控制请求
 * \param dev 设备实例指针，可为空
 * \param setup USB 控制请求结构指针，可为空
 * \param data 写入数据
 * \param capacity 容量（字节）
 * \param actual actual 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_control(hs_common_usb_device_t *dev,
        const uint8_t setup[8], uint8_t *data, size_t capacity, size_t *actual);
/**
 * \brief 从 USB 设备端点执行 IN 传输
 * \param dev 设备实例指针，可为空
 * \param ep_addr ep_addr 地址参数
 * \param buf 数据缓冲区指针
 * \param max_len 缓冲区最大长度（字节）
 * \param actual actual 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_endpoint_in(hs_common_usb_device_t *dev,
        uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual);
/**
 * \brief 向 USB 设备端点执行 OUT 传输
 * \param dev 设备实例指针，可为空
 * \param ep_addr ep_addr 地址参数
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \param actual actual 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_endpoint_out(hs_common_usb_device_t *dev,
        uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual);
/**
 * \brief 复位USB 设备实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_usb_device_reset_locked(hs_common_usb_device_t *dev);

/* 内部：在设备锁内处理 GET_DESCRIPTOR */
/**
 * \brief 获取USB 设备对应的底层设备指针
 * \param dev 设备实例指针，可为空
 * \param setup USB 控制请求结构指针，可为空
 * \param data 写入数据
 * \param actual actual 参数
 * \return 成功返回 HS_COMMON_USB_OK，失败返回对应错误码
 */
hs_common_usb_error_t hs_common_usb_device_get_descriptor_locked(
        hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup,
        uint8_t *data, size_t *actual);


/* Config setter/getter APIs */
/**
 * \brief 将USB 设备配置结构体初始化为默认值
 * \param cfg 配置结构体指针，可为空
 */
void hs_common_usb_device_config_init(hs_common_usb_device_config_t *cfg);
/**
 * \brief 设置USB 设备配置中的 ops 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param ops 设备操作表指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_device_config_ops_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t *ops, void *usr);
/**
 * \brief 读取USB 设备配置中的 ops 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param ops 设备操作表指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_usb_device_config_ops_get(const hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t **ops, void **usr);
/**
 * \brief 设置USB 设备配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_device_config_lock_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_lock_t *value);
/**
 * \brief 读取USB 设备配置中的 lock 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param value 值或输出指针，可为空
 */
void hs_common_usb_device_config_lock_get(const hs_common_usb_device_config_t *cfg, hs_common_usb_lock_t *value);
/**
 * \brief 设置USB 设备配置中的 speed 相关参数
 * \param cfg 配置结构体指针，可为空
 * \param speed USB 速度
 */
void hs_common_usb_device_config_speed_set(hs_common_usb_device_config_t *cfg, uint8_t speed);
/**
 * \brief 读取USB 设备配置中的 speed 相关参数
 * \param cfg 配置结构体指针，可为空
 * \return 返回对应数值或状态值
 */
uint8_t hs_common_usb_device_config_speed_get(const hs_common_usb_device_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_DEVICE_H__
