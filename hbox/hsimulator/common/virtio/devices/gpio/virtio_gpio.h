/***************************************************************
 * Name:      virtio_gpio.h
 * Purpose:   声明virtio-gpio设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_GPIO_H__
#define __HS_COMMON_VIRTIO_DEVICE_GPIO_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_GPIO_MAX_LINES
#define HS_COMMON_VIRTIO_GPIO_MAX_LINES 64u
#endif
#ifndef HS_COMMON_VIRTIO_GPIO_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_GPIO_REQUESTQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX 64u
#endif

#define HS_COMMON_VIRTIO_GPIO_F_IRQ 0u
#define HS_COMMON_VIRTIO_GPIO_OK 0x00u
#define HS_COMMON_VIRTIO_GPIO_ERR 0x01u
#define HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE 0u
#define HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT 1u
#define HS_COMMON_VIRTIO_GPIO_DIRECTION_IN 2u
#define HS_COMMON_VIRTIO_GPIO_IRQ_NONE 0u
#define HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING 1u
#define HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_FALLING 2u
#define HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_BOTH 3u
#define HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_HIGH 4u
#define HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_LOW 8u
#define HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID 0u
#define HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_VALID 1u
#define HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES 0x0001u
#define HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION 0x0002u
#define HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION 0x0003u
#define HS_COMMON_VIRTIO_GPIO_MSG_GET_VALUE 0x0004u
#define HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE 0x0005u
#define HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE 0x0006u

typedef struct hs_common_virtio_gpio_t hs_common_virtio_gpio_t;

typedef struct hs_common_virtio_gpio_backend
{
    void *usr;
    uint16_t ngpio;
    uint32_t irq_supported : 1;
    uint32_t reserved_flags : 31;
    const uint8_t *names;
    uint32_t names_size;
    bool (*get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level);
    bool (*set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level);
    bool (*set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t direction);
    bool (*set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t irq_type);
    void (*reset)(hs_common_virtio_gpio_t *dev);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_gpio_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_gpio_t *dev);
} hs_common_virtio_gpio_backend_t;

void hs_common_virtio_gpio_backend_set_irq_supported(
        hs_common_virtio_gpio_backend_t *backend, bool supported);
bool hs_common_virtio_gpio_backend_get_irq_supported(
        const hs_common_virtio_gpio_backend_t *backend);

typedef struct hs_common_virtio_gpio_line
{
    uint8_t direction;
    uint8_t output_value;
    uint8_t last_level;
    uint8_t irq_type;
    uint16_t eventq_slot;
    uint16_t reserved;
    uint32_t irq_masked : 1;
    uint32_t irq_latched : 1;
    uint32_t irq_enabled : 1;
    uint32_t pending_level_valid : 1;
    uint32_t pending_level : 1;
    uint32_t event_done : 1;
    uint32_t reserved_bits : 26;
} hs_common_virtio_gpio_line_t;

typedef struct hs_common_virtio_gpio_event_slot
{
    hs_common_virtio_chain_t chain;
    uint16_t gpio;
    uint16_t reserved;
    uint32_t seq;
    uint8_t status;
    uint32_t in_use : 1;
    uint32_t bound : 1;
    uint32_t done : 1;
    uint32_t reserved_bits : 29;
} hs_common_virtio_gpio_event_slot_t;

struct hs_common_virtio_gpio_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_gpio_backend_t *backend;
    hs_common_virtio_gpio_backend_t backend_copy;
    hs_common_virtio_gpio_line_t lines[HS_COMMON_VIRTIO_GPIO_MAX_LINES];
    hs_common_virtio_gpio_event_slot_t event_slots[HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX];
    uint32_t event_seq_next;
    uint32_t event_work_pending : 1;
    uint32_t reserved_flags : 31;
};

typedef struct hs_common_virtio_gpio_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_gpio_runtime_t;

size_t hs_common_virtio_gpio_get_size(void);
hs_common_virtio_error_t hs_common_virtio_gpio_init(hs_common_virtio_gpio_t *dev,
        const hs_common_virtio_gpio_backend_t *backend,
        const hs_common_virtio_gpio_runtime_t *runtime);
void hs_common_virtio_gpio_deinit(hs_common_virtio_gpio_t *dev);
hs_common_virtio_error_t hs_common_virtio_gpio_loop(hs_common_virtio_gpio_t *dev);
void hs_common_virtio_gpio_notify_level_locked(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level);
void hs_common_virtio_gpio_notify_level(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level);

void hs_common_virtio_gpio_runtime_init(hs_common_virtio_gpio_runtime_t *runtime);
void hs_common_virtio_gpio_runtime_set_io(hs_common_virtio_gpio_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_gpio_runtime_get_io(const hs_common_virtio_gpio_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_gpio_runtime_set_transport_version(hs_common_virtio_gpio_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_gpio_runtime_get_transport_version(const hs_common_virtio_gpio_runtime_t *runtime);

void hs_common_virtio_gpio_backend_init(hs_common_virtio_gpio_backend_t *backend);
void hs_common_virtio_gpio_backend_set_usr(hs_common_virtio_gpio_backend_t *backend,
        void *usr);
void *hs_common_virtio_gpio_backend_get_usr(
        const hs_common_virtio_gpio_backend_t *backend);
void hs_common_virtio_gpio_backend_set_config(hs_common_virtio_gpio_backend_t *backend,
        uint16_t ngpio, const uint8_t *names, uint32_t names_size);
void hs_common_virtio_gpio_backend_get_config(
        const hs_common_virtio_gpio_backend_t *backend, uint16_t *ngpio,
        const uint8_t **names, uint32_t *names_size);
void hs_common_virtio_gpio_backend_set_io_callbacks(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (*set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (*set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction));
void hs_common_virtio_gpio_backend_get_io_callbacks(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (**set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (**set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction));
void hs_common_virtio_gpio_backend_set_irq_callback(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type));
void hs_common_virtio_gpio_backend_get_irq_callback(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type));
void hs_common_virtio_gpio_backend_set_lifecycle(
        hs_common_virtio_gpio_backend_t *backend,
        void (*reset)(hs_common_virtio_gpio_t *dev),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_gpio_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_gpio_t *dev));
void hs_common_virtio_gpio_backend_get_lifecycle(
        const hs_common_virtio_gpio_backend_t *backend,
        void (**reset)(hs_common_virtio_gpio_t *dev),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_gpio_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_gpio_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_GPIO_H__
