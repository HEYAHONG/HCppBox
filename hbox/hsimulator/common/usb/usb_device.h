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

void hs_common_usb_device_ops_init(hs_common_usb_device_ops_t *ops);
void hs_common_usb_device_ops_control_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (*control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual));
void hs_common_usb_device_ops_control_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (**control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual));
void hs_common_usb_device_ops_endpoint_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (*endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual));
void hs_common_usb_device_ops_endpoint_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (**endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual));
void hs_common_usb_device_ops_lifecycle_set(hs_common_usb_device_ops_t *ops,
        void (*reset_cb)(hs_common_usb_device_t *dev),
        hs_common_usb_error_t (*loop_cb)(hs_common_usb_device_t *dev));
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

bool hs_common_usb_setup_parse(const uint8_t setup[8], hs_common_usb_setup_t *out);
void hs_common_usb_setup_pack(const hs_common_usb_setup_t *setup, uint8_t out[8]);

size_t hs_common_usb_device_get_size(void);
hs_common_usb_error_t hs_common_usb_device_init(hs_common_usb_device_t *dev,
        const hs_common_usb_device_config_t *cfg);
void hs_common_usb_device_deinit(hs_common_usb_device_t *dev);
hs_common_usb_error_t hs_common_usb_device_reset(hs_common_usb_device_t *dev);
hs_common_usb_error_t hs_common_usb_device_loop(hs_common_usb_device_t *dev);
void hs_common_usb_device_lock(hs_common_usb_device_t *dev);
void hs_common_usb_device_unlock(hs_common_usb_device_t *dev);

uint8_t hs_common_usb_device_address_get(hs_common_usb_device_t *dev);
uint8_t hs_common_usb_device_configuration_get(hs_common_usb_device_t *dev);
bool hs_common_usb_device_remote_wakeup_get(hs_common_usb_device_t *dev);
bool hs_common_usb_device_endpoint_halt_get(hs_common_usb_device_t *dev, uint8_t ep_addr);
bool hs_common_usb_device_initialized(const hs_common_usb_device_t *dev);

hs_common_usb_error_t hs_common_usb_device_control(hs_common_usb_device_t *dev,
        const uint8_t setup[8], uint8_t *data, size_t capacity, size_t *actual);
hs_common_usb_error_t hs_common_usb_device_endpoint_in(hs_common_usb_device_t *dev,
        uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual);
hs_common_usb_error_t hs_common_usb_device_endpoint_out(hs_common_usb_device_t *dev,
        uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual);
void hs_common_usb_device_reset_locked(hs_common_usb_device_t *dev);

/* 内部：在设备锁内处理 GET_DESCRIPTOR */
hs_common_usb_error_t hs_common_usb_device_get_descriptor_locked(
        hs_common_usb_device_t *dev, const hs_common_usb_setup_t *setup,
        uint8_t *data, size_t *actual);


/* Config setter/getter APIs */
void hs_common_usb_device_config_init(hs_common_usb_device_config_t *cfg);
void hs_common_usb_device_config_ops_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t *ops, void *usr);
void hs_common_usb_device_config_ops_get(const hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t **ops, void **usr);
void hs_common_usb_device_config_lock_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_lock_t *value);
void hs_common_usb_device_config_lock_get(const hs_common_usb_device_config_t *cfg, hs_common_usb_lock_t *value);
void hs_common_usb_device_config_speed_set(hs_common_usb_device_config_t *cfg, uint8_t speed);
uint8_t hs_common_usb_device_config_speed_get(const hs_common_usb_device_config_t *cfg);
#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_USB_CORE_USB_DEVICE_H__
