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

/**
 * \brief 设置 GPIO 后端是否支持中断能力。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param supported 能力支持标志（true 表示支持）
 */
void hs_common_virtio_gpio_backend_set_irq_supported(
        hs_common_virtio_gpio_backend_t *backend, bool supported);
/**
 * \brief 查询 GPIO 后端是否支持中断能力。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 支持 GPIO 中断能力时返回 true，否则返回 false。
 */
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

/**
 * \brief 获取GPIO 控制器结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_gpio_get_size(void);
/**
 * \brief 初始化GPIO 控制器实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_gpio_init(hs_common_virtio_gpio_t *dev,
        const hs_common_virtio_gpio_backend_t *backend,
        const hs_common_virtio_gpio_runtime_t *runtime);
/**
 * \brief 反初始化GPIO 控制器实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_gpio_deinit(hs_common_virtio_gpio_t *dev);
/**
 * \brief 驱动GPIO 控制器处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_gpio_loop(hs_common_virtio_gpio_t *dev);
/**
 * \brief 在持锁上下文中缓存 GPIO 输入电平变化（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param gpio GPIO 线号（从 0 开始）
 * \param level GPIO 输入电平（0 为低电平，非 0 为高电平）
 */
void hs_common_virtio_gpio_notify_level_locked(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level);
/**
 * \brief 缓存 GPIO 输入电平变化并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param gpio GPIO 线号（从 0 开始）
 * \param level GPIO 输入电平（0 为低电平，非 0 为高电平）
 */
void hs_common_virtio_gpio_notify_level(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level);

/**
 * \brief 初始化GPIO 控制器运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_gpio_runtime_init(hs_common_virtio_gpio_runtime_t *runtime);
/**
 * \brief 设置GPIO 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_gpio_runtime_set_io(hs_common_virtio_gpio_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取GPIO 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_gpio_runtime_get_io(const hs_common_virtio_gpio_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置GPIO 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_gpio_runtime_set_transport_version(hs_common_virtio_gpio_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取GPIO 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_gpio_runtime_get_transport_version(const hs_common_virtio_gpio_runtime_t *runtime);

/**
 * \brief 将GPIO 控制器后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_gpio_backend_init(hs_common_virtio_gpio_backend_t *backend);
/**
 * \brief 设置GPIO 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_gpio_backend_set_usr(hs_common_virtio_gpio_backend_t *backend,
        void *usr);
/**
 * \brief 读取GPIO 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_gpio_backend_get_usr(
        const hs_common_virtio_gpio_backend_t *backend);
/**
 * \brief 设置 GPIO 后端线数量与名称配置。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param ngpio GPIO 线数量
 * \param names GPIO 线名称表指针，可为 NULL（names_size 为 0 时允许）。
 * \param names_size 线名称表字节长度
 */
void hs_common_virtio_gpio_backend_set_config(hs_common_virtio_gpio_backend_t *backend,
        uint16_t ngpio, const uint8_t *names, uint32_t names_size);
/**
 * \brief 读取 GPIO 后端线数量与名称配置。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param ngpio 输出GPIO 线数量的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param names 输出 GPIO 线名称表指针的存储位置，可为 NULL。
 * \param names_size 输出线名称表字节长度的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_gpio_backend_get_config(
        const hs_common_virtio_gpio_backend_t *backend, uint16_t *ngpio,
        const uint8_t **names, uint32_t *names_size);
/**
 * \brief 设置 GPIO 后端值读写与方向设置回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param get_value GPIO 读值回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param set_value GPIO 写值回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param set_direction GPIO 方向设置回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_gpio_backend_set_io_callbacks(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (*set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (*set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction));
/**
 * \brief 读取 GPIO 后端值读写与方向设置回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param get_value 输出GPIO 读值回调函数指针的存储位置，可为 NULL。
 * \param set_value 输出GPIO 写值回调函数指针的存储位置，可为 NULL。
 * \param set_direction 输出GPIO 方向设置回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_gpio_backend_get_io_callbacks(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (**set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (**set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction));
/**
 * \brief 设置 GPIO 后端中断类型设置回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param set_irq_type GPIO 中断类型设置回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_gpio_backend_set_irq_callback(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type));
/**
 * \brief 读取 GPIO 后端中断类型设置回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param set_irq_type 输出GPIO 中断类型设置回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_gpio_backend_get_irq_callback(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type));
/**
 * \brief 设置GPIO 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param reset 后端复位回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_gpio_backend_set_lifecycle(
        hs_common_virtio_gpio_backend_t *backend,
        void (*reset)(hs_common_virtio_gpio_t *dev),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_gpio_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_gpio_t *dev));
/**
 * \brief 读取GPIO 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param reset 输出后端复位回调函数指针的存储位置，可为 NULL。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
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
