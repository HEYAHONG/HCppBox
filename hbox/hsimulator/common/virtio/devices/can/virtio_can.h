/***************************************************************
 * Name:      virtio_can.h
 * Purpose:   声明virtio-can设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CAN_H__
#define __HS_COMMON_VIRTIO_DEVICE_CAN_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX 16u
#endif

#define HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC 0u
#define HS_COMMON_VIRTIO_CAN_F_CAN_FD 1u
#define HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES 2u
#define HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK 3u

#define HS_COMMON_VIRTIO_CAN_S_CTRL_BUSOFF 0x0001u
#define HS_COMMON_VIRTIO_CAN_RESULT_OK 0u
#define HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK 1u
#define HS_COMMON_VIRTIO_CAN_FLAGS_RTR 0x2000u
#define HS_COMMON_VIRTIO_CAN_FLAGS_FD 0x4000u
#define HS_COMMON_VIRTIO_CAN_FLAGS_EXTENDED 0x8000u
#define HS_COMMON_VIRTIO_CAN_MSG_TX 0x0001u
#define HS_COMMON_VIRTIO_CAN_MSG_RX 0x0101u
#define HS_COMMON_VIRTIO_CAN_CTRL_START 0x0201u
#define HS_COMMON_VIRTIO_CAN_CTRL_STOP 0x0202u

typedef enum
{
    HS_COMMON_VIRTIO_CAN_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_CAN_BACKEND_NOT_OK = 1,
    HS_COMMON_VIRTIO_CAN_BACKEND_PENDING = 2
} hs_common_virtio_can_backend_result_t;

typedef struct hs_common_virtio_can_frame
{
    uint16_t length;
    uint8_t reserved_classic_dlc;
    uint8_t padding;
    uint16_t reserved_xl_priority;
    uint32_t flags;
    uint32_t can_id;
} hs_common_virtio_can_frame_t;

typedef struct hs_common_virtio_can_t hs_common_virtio_can_t;

typedef struct hs_common_virtio_can_backend
{
    void *usr;
    uint32_t supports_classic : 1;
    uint32_t supports_fd : 1;
    uint32_t supports_rtr_frames : 1;
    uint32_t supports_late_tx_ack : 1;
    uint32_t reserved_flags : 28;
    hs_common_virtio_can_backend_result_t (*start)(hs_common_virtio_can_t *dev,
            uint64_t token, void *ctx);
    hs_common_virtio_can_backend_result_t (*stop)(hs_common_virtio_can_t *dev,
            uint64_t token, void *ctx);
    hs_common_virtio_can_backend_result_t (*transmit)(
            hs_common_virtio_can_t *dev, uint64_t token, void *ctx,
            const hs_common_virtio_can_frame_t *frame, const uint8_t *sdu);
    bool (*receive)(hs_common_virtio_can_t *dev, void *ctx,
            hs_common_virtio_can_frame_t *frame,
            uint8_t *data, size_t max_len, size_t *len);
    void (*cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_can_t *dev, bool suspend);
    void (*reset)(hs_common_virtio_can_t *dev);
    void (*deinit)(hs_common_virtio_can_t *dev);
} hs_common_virtio_can_backend_t;

/**
 * \brief 设置 CAN 后端是否支持经典 CAN 帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param supported 能力支持标志（true 表示支持）
 */
void hs_common_virtio_can_backend_set_supports_classic(
        hs_common_virtio_can_backend_t *backend, bool supported);
/**
 * \brief 设置 CAN 后端是否支持 CAN FD 帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param supported 能力支持标志（true 表示支持）
 */
void hs_common_virtio_can_backend_set_supports_fd(
        hs_common_virtio_can_backend_t *backend, bool supported);
/**
 * \brief 设置 CAN 后端是否支持 RTR 远程请求帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param supported 能力支持标志（true 表示支持）
 */
void hs_common_virtio_can_backend_set_supports_rtr(
        hs_common_virtio_can_backend_t *backend, bool supported);
/**
 * \brief 设置 CAN 后端是否支持迟到发送确认（LATE_TX_ACK）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param supported 能力支持标志（true 表示支持）
 */
void hs_common_virtio_can_backend_set_supports_late_tx_ack(
        hs_common_virtio_can_backend_t *backend, bool supported);
/**
 * \brief 查询 CAN 后端是否支持经典 CAN 帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 支持对应 CAN 能力时返回 true，否则返回 false。
 */
bool hs_common_virtio_can_backend_get_supports_classic(
        const hs_common_virtio_can_backend_t *backend);
/**
 * \brief 查询 CAN 后端是否支持 CAN FD 帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 支持对应 CAN 能力时返回 true，否则返回 false。
 */
bool hs_common_virtio_can_backend_get_supports_fd(
        const hs_common_virtio_can_backend_t *backend);
/**
 * \brief 查询 CAN 后端是否支持 RTR 远程请求帧。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 支持对应 CAN 能力时返回 true，否则返回 false。
 */
bool hs_common_virtio_can_backend_get_supports_rtr(
        const hs_common_virtio_can_backend_t *backend);
/**
 * \brief 查询 CAN 后端是否支持迟到发送确认（LATE_TX_ACK）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 支持对应 CAN 能力时返回 true，否则返回 false。
 */
bool hs_common_virtio_can_backend_get_supports_late_tx_ack(
        const hs_common_virtio_can_backend_t *backend);

#define HS_COMMON_VIRTIO_CAN_SLOT_IDLE 0u
#define HS_COMMON_VIRTIO_CAN_SLOT_QUEUED 1u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED 2u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK 3u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL 4u
#define HS_COMMON_VIRTIO_CAN_SLOT_DONE 5u

typedef struct hs_common_virtio_can_tx_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint8_t result;
    hs_common_virtio_can_frame_t frame;
    uint8_t sdu[64];
    uint32_t cancelled : 1;
    uint32_t reject_at_submit : 1;
    uint32_t done : 1;
    uint32_t reserved_bits : 29;
} hs_common_virtio_can_tx_slot_t;

typedef struct hs_common_virtio_can_rx_slot
{
    hs_common_virtio_chain_t chain;
} hs_common_virtio_can_rx_slot_t;

typedef struct hs_common_virtio_can_control_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint16_t msg_type;
    uint8_t result;
    uint32_t done : 1;
    uint32_t forced : 1;
    uint32_t reserved_bits : 30;
} hs_common_virtio_can_control_slot_t;

#define HS_COMMON_VIRTIO_CAN_STATE_STOPPED 0u
#define HS_COMMON_VIRTIO_CAN_STATE_STARTING 1u
#define HS_COMMON_VIRTIO_CAN_STATE_STARTED 2u
#define HS_COMMON_VIRTIO_CAN_STATE_STOPPING 3u

struct hs_common_virtio_can_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_can_backend_t *backend;
    hs_common_virtio_can_backend_t backend_copy;
    hs_common_virtio_can_tx_slot_t tx_slots[HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX];
    uint32_t tx_head, tx_tail, tx_count;
    hs_common_virtio_can_rx_slot_t rx_slots[HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX];
    uint32_t rx_head, rx_tail, rx_count;
    hs_common_virtio_can_control_slot_t control_slots[HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX];
    uint32_t control_head, control_tail, control_count;
    hs_common_virtio_can_frame_t rx_pending;
    uint8_t rx_pending_data[64];
    uint16_t rx_pending_len;
    uint64_t next_token;
    uint32_t priv_generation;
    uint8_t state;
    uint32_t status_busoff : 1;
    uint32_t busoff_pending : 1;
    uint32_t pending_status_busoff_set : 1;
    uint32_t pending_status_busoff_clear : 1;
    uint32_t tx_wait : 1;
    uint32_t ctrl_wait : 1;
    uint32_t rx_pending_valid : 1;
    uint32_t reserved_bits : 25;
};

typedef struct hs_common_virtio_can_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_can_runtime_t;

/**
 * \brief 获取CAN 控制器结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_can_get_size(void);
/**
 * \brief 初始化CAN 控制器实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_can_init(hs_common_virtio_can_t *dev,
        const hs_common_virtio_can_backend_t *backend,
        const hs_common_virtio_can_runtime_t *runtime);
/**
 * \brief 反初始化CAN 控制器实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_can_deinit(hs_common_virtio_can_t *dev);
/**
 * \brief 驱动CAN 控制器处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_can_loop(hs_common_virtio_can_t *dev);
/**
 * \brief 在持锁上下文中完成后端 CAN 控制命令请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result CAN 完成后端结果（HS_COMMON_VIRTIO_CAN_RESULT_OK 或 NOT_OK）。
 */
void hs_common_virtio_can_control_complete_locked(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
/**
 * \brief 完成后端 CAN 控制命令请求并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result CAN 完成后端结果（HS_COMMON_VIRTIO_CAN_RESULT_OK 或 NOT_OK）。
 */
void hs_common_virtio_can_control_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
/**
 * \brief 在持锁上下文中完成后端 CAN 发送请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result CAN 完成后端结果（HS_COMMON_VIRTIO_CAN_RESULT_OK 或 NOT_OK）。
 */
void hs_common_virtio_can_tx_complete_locked(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
/**
 * \brief 完成后端 CAN 发送请求并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result CAN 完成后端结果（HS_COMMON_VIRTIO_CAN_RESULT_OK 或 NOT_OK）。
 */
void hs_common_virtio_can_tx_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
/**
 * \brief 在持锁上下文中通知 CAN 总线关闭事件（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 */
void hs_common_virtio_can_notify_busoff_locked(hs_common_virtio_can_t *dev);
/**
 * \brief 通知 CAN 总线关闭事件并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_can_notify_busoff(hs_common_virtio_can_t *dev);

/**
 * \brief 初始化CAN 控制器运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_can_runtime_init(hs_common_virtio_can_runtime_t *runtime);
/**
 * \brief 设置CAN 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_can_runtime_set_io(hs_common_virtio_can_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取CAN 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_can_runtime_get_io(const hs_common_virtio_can_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置CAN 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_can_runtime_set_transport_version(hs_common_virtio_can_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取CAN 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_can_runtime_get_transport_version(const hs_common_virtio_can_runtime_t *runtime);

/**
 * \brief 初始化 CAN 帧结构体为零值。
 *
 * \param frame CAN 帧结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_can_frame_init(hs_common_virtio_can_frame_t *frame);
/**
 * \brief 设置 CAN 帧标识符。
 *
 * \param frame CAN 帧结构体指针；NULL 时直接返回。
 * \param can_id CAN 标识符（标准/扩展帧 ID）
 */
void hs_common_virtio_can_frame_set_identifier(hs_common_virtio_can_frame_t *frame,
        uint32_t can_id);
/**
 * \brief 读取 CAN 帧标识符。
 *
 * \param frame CAN 帧结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return CAN 帧对应字段值；frame 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_can_frame_get_identifier(
        const hs_common_virtio_can_frame_t *frame);
/**
 * \brief 设置 CAN 帧标志位（RTR/FD/EXTENDED 等）。
 *
 * \param frame CAN 帧结构体指针；NULL 时直接返回。
 * \param flags CAN 帧标志位（HS_COMMON_VIRTIO_CAN_FLAGS_*）
 */
void hs_common_virtio_can_frame_set_flags(hs_common_virtio_can_frame_t *frame,
        uint32_t flags);
/**
 * \brief 读取 CAN 帧标志位（RTR/FD/EXTENDED 等）。
 *
 * \param frame CAN 帧结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return CAN 帧对应字段值；frame 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_can_frame_get_flags(
        const hs_common_virtio_can_frame_t *frame);
/**
 * \brief 设置 CAN 帧数据长度与经典帧 DLC 保留字段。
 *
 * \param frame CAN 帧结构体指针；NULL 时直接返回。
 * \param length CAN 数据长度（单位：字节）
 * \param reserved_classic_dlc 经典 CAN 帧 DLC 保留字段
 */
void hs_common_virtio_can_frame_set_length(hs_common_virtio_can_frame_t *frame,
        uint16_t length, uint8_t reserved_classic_dlc);
/**
 * \brief 读取 CAN 帧数据长度与经典帧 DLC 保留字段。
 *
 * \param frame CAN 帧结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param length 输出CAN 数据长度（单位：字节）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param reserved_classic_dlc 输出经典 CAN 帧 DLC 保留字段的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_can_frame_get_length(const hs_common_virtio_can_frame_t *frame,
        uint16_t *length, uint8_t *reserved_classic_dlc);
/**
 * \brief 设置 CAN 帧保留字段（padding 与 XL 优先级保留值）。
 *
 * \param frame CAN 帧结构体指针；NULL 时直接返回。
 * \param padding CAN 帧 padding 保留字段
 * \param reserved_xl_priority CAN XL 优先级保留字段
 */
void hs_common_virtio_can_frame_set_reserved(hs_common_virtio_can_frame_t *frame,
        uint8_t padding, uint16_t reserved_xl_priority);
/**
 * \brief 读取 CAN 帧保留字段（padding 与 XL 优先级保留值）。
 *
 * \param frame CAN 帧结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param padding 输出CAN 帧 padding 保留字段的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param reserved_xl_priority 输出CAN XL 优先级保留字段的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_can_frame_get_reserved(const hs_common_virtio_can_frame_t *frame,
        uint8_t *padding, uint16_t *reserved_xl_priority);

/**
 * \brief 将CAN 控制器后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_can_backend_init(hs_common_virtio_can_backend_t *backend);
/**
 * \brief 设置CAN 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_can_backend_set_usr(hs_common_virtio_can_backend_t *backend,
        void *usr);
/**
 * \brief 读取CAN 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_can_backend_get_usr(const hs_common_virtio_can_backend_t *backend);
/**
 * \brief 设置 CAN 后端能力标志组（classic/fd/rtr/late_tx_ack）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param classic 是否支持经典 CAN
 * \param fd 是否支持 CAN FD
 * \param rtr_frames 是否支持 RTR 远程请求帧
 * \param late_tx_ack 是否支持迟到发送确认（LATE_TX_ACK）
 */
void hs_common_virtio_can_backend_set_capabilities(hs_common_virtio_can_backend_t *backend,
        bool classic, bool fd, bool rtr_frames, bool late_tx_ack);
/**
 * \brief 读取 CAN 后端能力标志组（classic/fd/rtr/late_tx_ack）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param classic 输出是否支持经典 CAN的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param fd 输出是否支持 CAN FD的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param rtr_frames 输出是否支持 RTR 远程请求帧的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param late_tx_ack 输出是否支持迟到发送确认（LATE_TX_ACK）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_can_backend_get_capabilities(
        const hs_common_virtio_can_backend_t *backend, bool *classic, bool *fd,
        bool *rtr_frames, bool *late_tx_ack);
/**
 * \brief 设置 CAN 后端控制与收发回调组（start/stop/transmit/receive）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param start CAN 控制器启动回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param stop CAN 控制器停止回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param transmit CAN 帧发送回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param receive CAN 帧接收回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_can_backend_set_io_callbacks(
        hs_common_virtio_can_backend_t *backend,
        hs_common_virtio_can_backend_result_t (*start)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (*stop)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (*transmit)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx, const hs_common_virtio_can_frame_t *frame,
                const uint8_t *sdu),
        bool (*receive)(hs_common_virtio_can_t *dev, void *ctx,
                hs_common_virtio_can_frame_t *frame, uint8_t *data, size_t max_len,
                size_t *len));
/**
 * \brief 读取 CAN 后端控制与收发回调组（start/stop/transmit/receive）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param start 输出CAN 控制器启动回调函数指针的存储位置，可为 NULL。
 * \param stop 输出CAN 控制器停止回调函数指针的存储位置，可为 NULL。
 * \param transmit 输出CAN 帧发送回调函数指针的存储位置，可为 NULL。
 * \param receive 输出CAN 帧接收回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_can_backend_get_io_callbacks(
        const hs_common_virtio_can_backend_t *backend,
        hs_common_virtio_can_backend_result_t (**start)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (**stop)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (**transmit)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx, const hs_common_virtio_can_frame_t *frame,
                const uint8_t *sdu),
        bool (**receive)(hs_common_virtio_can_t *dev, void *ctx,
                hs_common_virtio_can_frame_t *frame, uint8_t *data, size_t max_len,
                size_t *len));
/**
 * \brief 设置CAN 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param reset 后端复位回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_can_backend_set_lifecycle(
        hs_common_virtio_can_backend_t *backend,
        void (*cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_can_t *dev,
                bool suspend),
        void (*reset)(hs_common_virtio_can_t *dev),
        void (*deinit)(hs_common_virtio_can_t *dev));
/**
 * \brief 读取CAN 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param reset 输出后端复位回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_can_backend_get_lifecycle(
        const hs_common_virtio_can_backend_t *backend,
        void (**cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_can_t *dev,
                bool suspend),
        void (**reset)(hs_common_virtio_can_t *dev),
        void (**deinit)(hs_common_virtio_can_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CAN_H__
