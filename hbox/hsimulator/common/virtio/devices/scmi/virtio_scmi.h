/***************************************************************
 * Name:      virtio_scmi.h
 * Purpose:   声明virtio-scmi设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SCMI_H__
#define __HS_COMMON_VIRTIO_DEVICE_SCMI_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE
#define HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE 256u
#endif
#ifndef HS_COMMON_VIRTIO_SCMI_MAX_PENDING_NOTIFICATIONS
#define HS_COMMON_VIRTIO_SCMI_MAX_PENDING_NOTIFICATIONS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCMI_MAX_PENDING_DELAYED
#define HS_COMMON_VIRTIO_SCMI_MAX_PENDING_DELAYED 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS
#define HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS 4u
#endif
#ifndef HS_COMMON_VIRTIO_SCMI_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_SCMI_MAX_QUEUE_SIZE 1024u
#endif
#ifndef HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING
#define HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING 32u
#endif

#define HS_COMMON_VIRTIO_SCMI_OK 0
#define HS_COMMON_VIRTIO_SCMI_PENDING 0x7fffffff
#define HS_COMMON_VIRTIO_SCMI_ROLE_CMD 1u
#define HS_COMMON_VIRTIO_SCMI_ROLE_EVENT 2u

#define VIRTIO_SCMI_F_P2A_CHANNELS 0u
#define VIRTIO_SCMI_F_SHARED_MEMORY 1u

#define SCMI_SUCCESS 0
#define SCMI_ERR_SUPPORT (-1)
#define SCMI_ERR_PARAMS (-2)
#define SCMI_ERR_ACCESS (-3)
#define SCMI_ERR_ENTRY (-4)
#define SCMI_ERR_RANGE (-5)
#define SCMI_ERR_BUSY (-6)
#define SCMI_ERR_COMMS (-7)
#define SCMI_ERR_GENERIC (-8)
#define SCMI_ERR_HARDWARE (-9)
#define SCMI_ERR_PROTOCOL (-10)

#define VIRTIO_SCMI_SHMID_POWER 1u
#define VIRTIO_SCMI_SHMID_PERF 2u
#define VIRTIO_SCMI_SHMID_SENSOR 3u

typedef struct hs_common_virtio_scmi_shm_cfg
{
    uint32_t shmid, reserved;
    uint64_t base, size;
} hs_common_virtio_scmi_shm_cfg_t;

typedef struct hs_common_virtio_scmi_caps
{
    uint32_t p2a_channels : 1;
    uint32_t shared_memory : 1;
    uint32_t reserved : 30;
    uint32_t shm_count;
    hs_common_virtio_scmi_shm_cfg_t shm[HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS];
} hs_common_virtio_scmi_caps_t;

typedef struct hs_common_virtio_scmi_p2a_msg
{
    uint8_t kind, reserved[3];
    uint32_t hdr;
    const uint8_t *payload;
    uint32_t payload_len;
} hs_common_virtio_scmi_p2a_msg_t;

typedef struct hs_common_virtio_scmi_t hs_common_virtio_scmi_t;
typedef struct hs_common_virtio_scmi_backend
{
    void *usr;
    uint32_t cmdq_size, eventq_size;
    hs_common_virtio_scmi_caps_t caps;
    int (*get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps);
    int (*command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr,
                   const uint8_t *in_params, uint32_t in_len, bool p2a_enabled,
                   uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status,
                   uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len,
                   uint32_t *wants_delayed, uint32_t *wants_notification);
    int (*poll_completions)(hs_common_virtio_scmi_t *dev,
            void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_scmi_t *poll_ctx, uint32_t max);
    int (*poll_events)(hs_common_virtio_scmi_t *dev,
            void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m),
            hs_common_virtio_scmi_t *poll_ctx, uint32_t max);
    void (*cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_scmi_t *dev);
} hs_common_virtio_scmi_backend_t;

typedef struct hs_common_virtio_scmi_p2a_entry
{
    uint8_t kind;
    uint8_t reserved[3];
    uint32_t hdr;
    uint32_t payload_len;
    uint8_t payload[HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE];
} hs_common_virtio_scmi_p2a_entry_t;


typedef struct hs_common_virtio_scmi_cmd_slot
{
    hs_common_virtio_scmi_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t active : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t reserved_bits : 29;
    int completion_status;
    uint32_t req_hdr;
    uint32_t req_params_len;
    uint8_t req_params[HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE];
    uint32_t out_hdr;
    uint32_t out_hdr_valid;
    int32_t out_status;
    uint8_t out_payload[HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE];
    uint32_t out_len;
    uint32_t out_cap;
    uint32_t wants_delayed;
    uint32_t wants_notification;
} hs_common_virtio_scmi_cmd_slot_t;

struct hs_common_virtio_scmi_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_scmi_backend_t *backend;
    hs_common_virtio_scmi_caps_t caps;
    uint32_t cmdq_size, eventq_size;
    hs_common_virtio_scmi_cmd_slot_t cmd;
    hs_common_virtio_scmi_p2a_entry_t ring[HS_COMMON_VIRTIO_SCMI_TOTAL_PENDING];
    uint32_t ring_head, ring_count;
    uint32_t notif_count, delayed_count;
    uint64_t next_token;
};

typedef struct hs_common_virtio_scmi_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_scmi_runtime_t;

/** \brief 返回 SCMI 设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_scmi_get_size(void);
/** \brief 初始化 SCMI 设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的 SCMI 设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端配置错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_scmi_init(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_backend_t *backend,
        const hs_common_virtio_scmi_runtime_t *runtime);
/** \brief 反初始化 SCMI 设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_deinit(hs_common_virtio_scmi_t *dev);
/** \brief 轮询并推进 SCMI 命令、完成与 P2A 事件
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_scmi_loop(hs_common_virtio_scmi_t *dev);

/** \brief 向 SCMI P2A 事件环注入事件消息（自锁公共包装）
 *
 * \param dev SCMI 设备对象指针；不可为 NULL（为空时返回负 EINVAL）
 * \param msg 待注入的 P2A 消息指针，不可为 NULL
 *
 * \return 成功返回 0；参数/消息非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_scmi_event_push(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg);
/** \brief 向 SCMI P2A 事件环注入事件消息（调用者需持有设备锁）
 *
 * \param dev SCMI 设备对象指针，调用者需持锁；不可为 NULL（为空时返回负 EINVAL）
 * \param msg 待注入的 P2A 消息指针，不可为 NULL
 *
 * \return 成功返回 0；参数/消息非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_scmi_event_push_locked(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 SCMI 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_runtime_init(hs_common_virtio_scmi_runtime_t *runtime);
/** \brief 设置 SCMI 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_scmi_runtime_set_io(hs_common_virtio_scmi_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 SCMI 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_runtime_get_io(const hs_common_virtio_scmi_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 SCMI 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_scmi_runtime_set_transport_version(
        hs_common_virtio_scmi_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 SCMI 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_scmi_runtime_get_transport_version(
        const hs_common_virtio_scmi_runtime_t *runtime);

/** \brief 初始化 SCMI 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_backend_init(hs_common_virtio_scmi_backend_t *backend);
/** \brief 设置 SCMI 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_scmi_backend_set_usr(hs_common_virtio_scmi_backend_t *backend,
        void *usr);
void *hs_common_virtio_scmi_backend_get_usr(
        const hs_common_virtio_scmi_backend_t *backend);

/* 公开结构辅助函数 */
/** \brief 初始化 SCMI 共享内存配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_shm_cfg_init(hs_common_virtio_scmi_shm_cfg_t *obj);
/** \brief 初始化 SCMI 能力配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_caps_init(hs_common_virtio_scmi_caps_t *obj);
/** \brief 初始化 SCMI P2A 消息结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_p2a_msg_init(hs_common_virtio_scmi_p2a_msg_t *obj);
/** \brief 初始化 SCMI P2A 事件条目结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_scmi_p2a_entry_init(hs_common_virtio_scmi_p2a_entry_t *obj);
/** \brief 设置 SCMI 共享内存配置全部字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param shmid 输入共享内存区域编号
 * \param base 输入基地址
 * \param size 输入大小（字节）
 */
void hs_common_virtio_scmi_shm_cfg_set(hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t shmid, uint64_t base, uint64_t size);
/** \brief 获取 SCMI 共享内存配置全部字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param shmid 输出共享内存区域编号；可为 NULL（为空时忽略）
 * \param base 输出基地址；可为 NULL（为空时忽略）
 * \param size 输出大小（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_shm_cfg_get(const hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t *shmid, uint64_t *base, uint64_t *size);
/** \brief 设置 SCMI 能力配置的特性位字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param p2a_channels 输入是否支持 P2A 通道（布尔值）
 * \param shared_memory 输入是否支持共享内存（布尔值）
 */
void hs_common_virtio_scmi_caps_set_features(hs_common_virtio_scmi_caps_t *obj,
        bool p2a_channels, bool shared_memory);
/** \brief 获取 SCMI 能力配置的特性位字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param p2a_channels 输出是否支持 P2A 通道；可为 NULL（为空时忽略）
 * \param shared_memory 输出是否支持共享内存；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_caps_get_features(const hs_common_virtio_scmi_caps_t *obj,
        bool *p2a_channels, bool *shared_memory);
/** \brief 设置 SCMI 能力配置的shm字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param shm 输入共享内存配置数组指针；可为 NULL（按函数约定清零或不设置）
 * \param shm_count 输入共享内存区域数量
 */
void hs_common_virtio_scmi_caps_set_shm(hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t *shm, uint32_t shm_count);
/** \brief 获取 SCMI 能力配置的shm字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param shm 输出共享内存配置数组指针；可为 NULL（为空时忽略）
 * \param shm_count 输出共享内存区域数量；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_caps_get_shm(const hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t **shm, uint32_t *shm_count);
/** \brief 设置 SCMI P2A 消息的头部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param kind 输入消息类别
 * \param hdr 输入协议头部字段
 */
void hs_common_virtio_scmi_p2a_msg_set_header(hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t kind, uint32_t hdr);
/** \brief 获取 SCMI P2A 消息的头部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param kind 输出消息类别；可为 NULL（为空时忽略）
 * \param hdr 输出协议头部字段；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_p2a_msg_get_header(const hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t *kind, uint32_t *hdr);
/** \brief 设置 SCMI P2A 消息的负载数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param payload 输入负载数据指针；可为 NULL（按函数约定清零或不设置）
 * \param payload_len 输入负载长度（字节）
 */
void hs_common_virtio_scmi_p2a_msg_set_payload(hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t *payload, uint32_t payload_len);
/** \brief 获取 SCMI P2A 消息的负载数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param payload 输出负载数据指针；可为 NULL（为空时忽略）
 * \param payload_len 输出负载长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_p2a_msg_get_payload(const hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t **payload, uint32_t *payload_len);
/** \brief 设置 SCMI P2A 事件条目的头部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param kind 输入消息类别
 * \param hdr 输入协议头部字段
 * \param payload_len 输入负载长度（字节）
 */
void hs_common_virtio_scmi_p2a_entry_set_header(hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t kind, uint32_t hdr, uint32_t payload_len);
/** \brief 获取 SCMI P2A 事件条目的头部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param kind 输出消息类别；可为 NULL（为空时忽略）
 * \param hdr 输出协议头部字段；可为 NULL（为空时忽略）
 * \param payload_len 输出负载长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_p2a_entry_get_header(const hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t *kind, uint32_t *hdr, uint32_t *payload_len);
/** \brief 设置 SCMI P2A 事件条目的负载数据字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param payload 输入负载数据指针；可为 NULL（按函数约定清零或不设置）
 * \param payload_len 输入负载长度（字节）
 */
void hs_common_virtio_scmi_p2a_entry_set_payload(hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t *payload, uint32_t payload_len);
/** \brief 获取 SCMI P2A 事件条目的负载数据字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param payload 输出负载数据指针；可为 NULL（为空时忽略）
 * \param payload_len 输出负载长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_p2a_entry_get_payload(const hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t **payload, uint32_t *payload_len);

/** \brief 设置 SCMI 后端能力配置相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cmdq_size 输入命令队列大小
 * \param eventq_size 输入事件队列大小
 * \param caps 输入能力配置结构体指针；可为 NULL（按函数约定清零或不设置）
 * \param get_caps 输入后端回调函数指针（获取后端能力）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_scmi_backend_set_caps(hs_common_virtio_scmi_backend_t *backend,
        uint32_t cmdq_size, uint32_t eventq_size,
        const hs_common_virtio_scmi_caps_t *caps,
        int (*get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps));
/** \brief 获取 SCMI 后端能力配置相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cmdq_size 输出命令队列大小；可为 NULL（为空时忽略）
 * \param eventq_size 输出事件队列大小；可为 NULL（为空时忽略）
 * \param caps 输出能力配置结构体指针；可为 NULL（为空时忽略）
 * \param get_caps 输出后端回调函数指针（获取后端能力）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_backend_get_caps(const hs_common_virtio_scmi_backend_t *backend,
        uint32_t *cmdq_size, uint32_t *eventq_size,
        hs_common_virtio_scmi_caps_t *caps,
        int (**get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps));
/** \brief 设置 SCMI 后端命令与完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param command 输入后端回调函数指针（执行 SCMI 命令）；可为 NULL（表示未提供该回调）
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_scmi_backend_set_command_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (*poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
/** \brief 获取 SCMI 后端命令与完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param command 输出后端回调函数指针（执行 SCMI 命令）；可为 NULL（为空时忽略）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_backend_get_command_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (**poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
/** \brief 设置 SCMI 后端事件回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_events 输入后端回调函数指针（轮询异步事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_scmi_backend_set_event_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
/** \brief 获取 SCMI 后端事件回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_events 输出后端回调函数指针（轮询异步事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_backend_get_event_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
/** \brief 设置 SCMI 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_scmi_backend_set_lifecycle_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        void (*cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_scmi_t *dev));
/** \brief 获取 SCMI 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_scmi_backend_get_lifecycle_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        void (**cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_scmi_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SCMI_H__
