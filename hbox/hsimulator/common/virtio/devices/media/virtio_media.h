/***************************************************************
 * Name:      virtio_media.h
 * Purpose:   声明virtio-media设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_MEDIA_H__
#define __HS_COMMON_VIRTIO_DEVICE_MEDIA_H__
#include "../../virtio.h"
#include "media_v4l2_layout.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS
#define HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS 16u
#endif
#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS
#define HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS 64u
#endif
#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES
#define HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES 65536u
#endif
#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS
#define HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS 32u
#endif
#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_MEDIA_MAX_QUEUE_SIZE 1024u
#endif
#ifndef HS_COMMON_VIRTIO_MEDIA_MAX_EVENT_BYTES
#define HS_COMMON_VIRTIO_MEDIA_MAX_EVENT_BYTES 608u
#endif

#define HS_COMMON_VIRTIO_MEDIA_OK 0
#define HS_COMMON_VIRTIO_MEDIA_PENDING 0x7fffffff
#define HS_COMMON_VIRTIO_MEDIA_ROLE_COMMAND 1u
#define HS_COMMON_VIRTIO_MEDIA_ROLE_EVENT 2u

#define HS_COMMON_VIRTIO_MEDIA_EIO 5u
#define HS_COMMON_VIRTIO_MEDIA_E2BIG 7u
#define HS_COMMON_VIRTIO_MEDIA_EBADF 9u
#define HS_COMMON_VIRTIO_MEDIA_ENOMEM 12u
#define HS_COMMON_VIRTIO_MEDIA_ENODEV 19u
#define HS_COMMON_VIRTIO_MEDIA_EINVAL 22u
#define HS_COMMON_VIRTIO_MEDIA_ENOTTY 25u
#define HS_COMMON_VIRTIO_MEDIA_ENOSPC 28u
#define HS_COMMON_VIRTIO_MEDIA_ENOTSUP 95u

#define VIRTIO_MEDIA_CMD_OPEN 1u
#define VIRTIO_MEDIA_CMD_CLOSE 2u
#define VIRTIO_MEDIA_CMD_IOCTL 3u
#define VIRTIO_MEDIA_CMD_MMAP 4u
#define VIRTIO_MEDIA_CMD_MUNMAP 5u
#define VIRTIO_MEDIA_MMAP_FLAG_RW (1u << 0)

#define VIRTIO_MEDIA_EVT_ERROR 0u
#define VIRTIO_MEDIA_EVT_DQBUF 1u
#define VIRTIO_MEDIA_EVT_EVENT 2u
#define VIRTIO_MEDIA_EVT_CONFIG_CHANGED 100u
#define VIRTIO_MEDIA_MAX_PLANES 8u

struct virtio_media_cmd_header { uint32_t cmd; uint32_t reserved; };
struct virtio_media_resp_header { uint32_t status; uint32_t reserved; };
struct virtio_media_cmd_open { struct virtio_media_cmd_header hdr; };
struct virtio_media_resp_open
{
    struct virtio_media_resp_header hdr;
    uint32_t session_id;
    uint32_t reserved;
};
struct virtio_media_cmd_close
{
    struct virtio_media_cmd_header hdr;
    uint32_t session_id;
    uint32_t reserved;
};
struct virtio_media_cmd_ioctl
{
    struct virtio_media_cmd_header hdr;
    uint32_t session_id;
    uint32_t code;
};
struct virtio_media_resp_ioctl { struct virtio_media_resp_header hdr; };
struct virtio_media_cmd_mmap
{
    struct virtio_media_cmd_header hdr;
    uint32_t session_id;
    uint32_t flags;
    uint32_t offset;
};
struct virtio_media_resp_mmap
{
    struct virtio_media_resp_header hdr;
    uint64_t driver_addr;
    uint64_t len;
};
struct virtio_media_cmd_munmap
{
    struct virtio_media_cmd_header hdr;
    uint64_t driver_addr;
};
struct virtio_media_resp_munmap { struct virtio_media_resp_header hdr; };
struct virtio_media_sg_entry { uint64_t start; uint32_t len; uint32_t reserved; };
struct virtio_media_event_header { uint32_t event; uint32_t session_id; };
#ifdef errno
#pragma push_macro("errno")
#undef errno
#define HS_MEDIA_ERRNO_MACRO_SAVED 1
#endif
struct virtio_media_event_error
{
    struct virtio_media_event_header hdr;
    uint32_t errno;
    uint32_t reserved;
};
struct virtio_media_event_dqbuf
{
    struct virtio_media_event_header hdr;
    uint8_t buffer_planes[600];
};
struct virtio_media_event_event
{
    struct virtio_media_event_header hdr;
    uint8_t event[136];
};

typedef struct hs_common_virtio_media_config
{
    uint32_t device_caps, device_type;
    uint8_t card[32];
} hs_common_virtio_media_config_t;

typedef struct hs_common_virtio_media_event_rec
{
    uint32_t kind;
    uint32_t session_id;
    uint32_t errno;
    uint32_t reserved;
    const uint8_t *payload;
    uint32_t payload_len;
} hs_common_virtio_media_event_rec_t;
#ifdef HS_MEDIA_ERRNO_MACRO_SAVED
#pragma pop_macro("errno")
#undef HS_MEDIA_ERRNO_MACRO_SAVED
#endif

typedef struct hs_common_virtio_media_t hs_common_virtio_media_t;
typedef struct hs_common_virtio_media_backend
{
    void *usr;
    uint32_t queue_size;
    uint64_t shm0_base, shm0_size;
    hs_common_virtio_media_config_t config;
    int (*get_config)(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg);
    int (*get_shm_region)(hs_common_virtio_media_t *dev, uint32_t shmid, uint64_t *base, uint64_t *length);
    int (*session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx, uint32_t session_id,
                        uintptr_t *handle);
    int (*session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx, uintptr_t handle);
    int (*ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx, uintptr_t session_handle,
                 uint32_t session_id, uint32_t code, uint32_t dir,
                 const uint8_t *in, uint32_t in_len,
                 uint8_t *out, uint32_t out_cap, uint32_t *out_len);
    int (*mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx, uintptr_t session_handle,
                uint32_t offset, uint32_t flags, uint64_t *driver_addr, uint64_t *len);
    int (*munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx, uint64_t driver_addr);
    int (*poll_completions)(hs_common_virtio_media_t *dev,
            void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_media_t *poll_ctx, uint32_t max);
    int (*poll_events)(hs_common_virtio_media_t *dev,
            void (*cb)(hs_common_virtio_media_t *dev, const hs_common_virtio_media_event_rec_t *ev),
            hs_common_virtio_media_t *poll_ctx, uint32_t max);
    void (*cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_media_t *dev);
} hs_common_virtio_media_backend_t;


typedef struct hs_common_virtio_media_session
{
    uint32_t state; /* 0 free,1 active,2 errored */
    uint32_t session_id;
    uintptr_t handle;
    uint32_t err_errno;
} hs_common_virtio_media_session_t;

typedef struct hs_common_virtio_media_mapping
{
    uint32_t used;
    uint64_t driver_addr;
    uint64_t len;
} hs_common_virtio_media_mapping_t;

typedef struct hs_common_virtio_media_event_entry
{
    uint32_t size;
    uint8_t data[HS_COMMON_VIRTIO_MEDIA_MAX_EVENT_BYTES];
} hs_common_virtio_media_event_entry_t;

typedef struct hs_common_virtio_media_cmd_slot
{
    hs_common_virtio_media_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t active : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t reserved_bits : 29;
    int completion_status;
    uint32_t opcode;
    uint32_t session_id;
    uint32_t session_index;
    uint32_t session_index_valid;
    uintptr_t handle;
    uint32_t code;
    uint32_t dir;
    uint32_t main_size;
    uint32_t ioctl_in_len;
    uint32_t ioctl_out_cap;
    uint32_t ioctl_out_len;
    uint32_t ioctl_writable_payload;
    uint32_t mmap_offset;
    uint32_t mmap_flags;
    uint64_t mmap_driver_addr;
    uint64_t mmap_len;
    uint64_t munmap_addr;
    uint8_t ioctl_in[HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES];
    uint8_t ioctl_out[HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES];
} hs_common_virtio_media_cmd_slot_t;

struct hs_common_virtio_media_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_media_backend_t *backend;
    uint32_t queue_size;
    uint64_t shm0_base, shm0_size;
    hs_common_virtio_media_config_t config;
    hs_common_virtio_media_config_t pending_config;
    uint32_t pending_config_valid : 1;
    uint32_t reserved_flags : 31;
    hs_common_virtio_media_session_t sessions[HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS];
    hs_common_virtio_media_mapping_t mappings[HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS];
    hs_common_virtio_media_cmd_slot_t cmd;
    hs_common_virtio_media_event_entry_t events[HS_COMMON_VIRTIO_MEDIA_MAX_PENDING_EVENTS];
    uint32_t events_head, events_count;
    uint64_t next_token;
};

typedef struct hs_common_virtio_media_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_media_runtime_t;

/** \brief 返回媒体设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_media_get_size(void);
/** \brief 初始化媒体设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的媒体设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端配置错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_media_init(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_backend_t *backend,
        const hs_common_virtio_media_runtime_t *runtime);
/** \brief 反初始化媒体设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_media_deinit(hs_common_virtio_media_t *dev);
/** \brief 轮询并推进媒体命令、完成与事件处理
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_media_loop(hs_common_virtio_media_t *dev);

/** \brief 向媒体事件环注入事件（自锁公共包装）
 *
 * \param dev 媒体设备对象指针；不可为 NULL（为空时返回正 EINVAL）
 * \param ev 待注入的事件记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/事件非法返回正 EINVAL；事件环已满返回正 ENOSPC
 */
int hs_common_virtio_media_event_push(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev);
/** \brief 向媒体事件环注入事件（调用者需持有设备锁）
 *
 * \param dev 媒体设备对象指针，调用者需持锁；不可为 NULL（为空时返回正 EINVAL）
 * \param ev 待注入的事件记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/事件非法返回正 EINVAL；事件环已满返回正 ENOSPC
 */
int hs_common_virtio_media_event_push_locked(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev);
/** \brief 从后端刷新媒体设备配置（自锁公共包装）
 *
 * \param dev 媒体设备对象指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_config_refresh(hs_common_virtio_media_t *dev);
/** \brief 从后端刷新媒体设备配置（调用者需持有设备锁）
 *
 * \param dev 媒体设备对象指针，调用者需持锁；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_config_refresh_locked(hs_common_virtio_media_t *dev);
/** \brief 从 guest 内存读取数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev 媒体设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输出数据缓冲区指针，不可为 NULL
 * \param len 读取长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_media_guest_read_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
/** \brief 向 guest 内存写入数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev 媒体设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输入数据缓冲区指针，不可为 NULL
 * \param len 写入长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_media_guest_write_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 媒体（media） 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_media_runtime_init(hs_common_virtio_media_runtime_t *runtime);
/** \brief 设置 媒体（media） 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_media_runtime_set_io(hs_common_virtio_media_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 媒体（media） 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_runtime_get_io(const hs_common_virtio_media_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 媒体（media） 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_media_runtime_set_transport_version(
        hs_common_virtio_media_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 媒体（media） 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_media_runtime_get_transport_version(
        const hs_common_virtio_media_runtime_t *runtime);

/** \brief 初始化 媒体（media） 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_media_backend_init(hs_common_virtio_media_backend_t *backend);
/** \brief 设置 媒体（media） 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_media_backend_set_usr(hs_common_virtio_media_backend_t *backend,
        void *usr);
void *hs_common_virtio_media_backend_get_usr(
        const hs_common_virtio_media_backend_t *backend);
/** \brief 清零并初始化 virtio_media_cmd_header 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_header_init(struct virtio_media_cmd_header *msg);
/** \brief 清零并初始化 virtio_media_resp_header 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_resp_header_init(struct virtio_media_resp_header *msg);
/** \brief 清零并初始化 virtio_media_cmd_open 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_open_init(struct virtio_media_cmd_open *msg);
/** \brief 清零并初始化 virtio_media_resp_open 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_resp_open_init(struct virtio_media_resp_open *msg);
/** \brief 清零并初始化 virtio_media_cmd_close 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_close_init(struct virtio_media_cmd_close *msg);
/** \brief 清零并初始化 virtio_media_cmd_ioctl 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_ioctl_init(struct virtio_media_cmd_ioctl *msg);
/** \brief 清零并初始化 virtio_media_resp_ioctl 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_resp_ioctl_init(struct virtio_media_resp_ioctl *msg);
/** \brief 清零并初始化 virtio_media_cmd_mmap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_mmap_init(struct virtio_media_cmd_mmap *msg);
/** \brief 清零并初始化 virtio_media_resp_mmap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_resp_mmap_init(struct virtio_media_resp_mmap *msg);
/** \brief 清零并初始化 virtio_media_cmd_munmap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_cmd_munmap_init(struct virtio_media_cmd_munmap *msg);
/** \brief 清零并初始化 virtio_media_resp_munmap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_resp_munmap_init(struct virtio_media_resp_munmap *msg);
/** \brief 清零并初始化 virtio_media_sg_entry 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_sg_entry_init(struct virtio_media_sg_entry *msg);
/** \brief 清零并初始化 virtio_media_event_header 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_event_header_init(struct virtio_media_event_header *msg);
/** \brief 清零并初始化 virtio_media_event_error 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_event_error_init(struct virtio_media_event_error *msg);
/** \brief 清零并初始化 virtio_media_event_dqbuf 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_event_dqbuf_init(struct virtio_media_event_dqbuf *msg);
/** \brief 清零并初始化 virtio_media_event_event 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_media_virtio_media_event_event_init(struct virtio_media_event_event *msg);

/** \brief 初始化 媒体（media） 配置结构体（清零默认值）
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_media_config_init(hs_common_virtio_media_config_t *cfg);
/** \brief 设置 媒体（media） 配置的能力配置字段
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param device_caps 输入设备能力位掩码
 * \param device_type 输入设备类型编号
 */
void hs_common_virtio_media_config_set_caps(hs_common_virtio_media_config_t *cfg,
        uint32_t device_caps, uint32_t device_type);
/** \brief 获取 媒体（media） 配置的能力配置字段
 *
 * \param cfg 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param device_caps 输出设备能力位掩码；可为 NULL（为空时忽略）
 * \param device_type 输出设备类型编号；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_config_get_caps(const hs_common_virtio_media_config_t *cfg,
        uint32_t *device_caps, uint32_t *device_type);
/** \brief 设置 媒体（media） 配置的设备名称字段
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param card 输入32 字节设备名称数组（数组）；可为 NULL（按函数约定清零或不设置）
 */
void hs_common_virtio_media_config_set_card(hs_common_virtio_media_config_t *cfg,
        const uint8_t card[32]);
/** \brief 获取 媒体（media） 配置的设备名称字段
 *
 * \param cfg 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param card 输出32 字节设备名称数组；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_config_get_card(const hs_common_virtio_media_config_t *cfg,
        uint8_t card[32]);

/** \brief 初始化 媒体（media） 事件记录结构体（清零默认值）
 *
 * \param ev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_media_event_rec_init(hs_common_virtio_media_event_rec_t *ev);
/** \brief 设置 媒体（media） 事件记录的头部字段字段
 *
 * \param ev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param kind 输入消息类别
 * \param session_id 输入会话编号
 * \param err_no 输入错误码（正 errno 数值）
 */
void hs_common_virtio_media_event_rec_set_header(hs_common_virtio_media_event_rec_t *ev,
        uint32_t kind, uint32_t session_id, uint32_t err_no);
/** \brief 获取 媒体（media） 事件记录的头部字段字段
 *
 * \param ev 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param kind 输出消息类别；可为 NULL（为空时忽略）
 * \param session_id 输出会话编号；可为 NULL（为空时忽略）
 * \param err_no 输出错误码（正 errno 数值）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_event_rec_get_header(const hs_common_virtio_media_event_rec_t *ev,
        uint32_t *kind, uint32_t *session_id, uint32_t *err_no);
/** \brief 设置 媒体（media） 事件记录的负载数据字段
 *
 * \param ev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param payload 输入负载数据指针；可为 NULL（按函数约定清零或不设置）
 * \param payload_len 输入负载长度（字节）
 */
void hs_common_virtio_media_event_rec_set_payload(hs_common_virtio_media_event_rec_t *ev,
        const uint8_t *payload, uint32_t payload_len);
/** \brief 获取 媒体（media） 事件记录的负载数据字段
 *
 * \param ev 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param payload 输出负载数据指针；可为 NULL（为空时忽略）
 * \param payload_len 输出负载长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_event_rec_get_payload(const hs_common_virtio_media_event_rec_t *ev,
        const uint8_t **payload, uint32_t *payload_len);

/** \brief 设置 媒体（media） 后端配置、共享内存与事件回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param queue_size 输入队列大小
 * \param shm0_base 输入主机可见共享内存基地址
 * \param shm0_size 输入主机可见共享内存大小（字节）
 * \param config 输入配置结构体指针；可为 NULL（按函数约定清零或不设置）
 * \param get_config 输入后端回调函数指针（获取媒体设备配置）；可为 NULL（表示未提供该回调）
 * \param get_shm_region 输入后端回调函数指针（获取主机可见共享内存区域）；可为 NULL（表示未提供该回调）
 * \param poll_events 输入后端回调函数指针（轮询异步事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_config_event(
        hs_common_virtio_media_backend_t *backend,
        uint32_t queue_size, uint64_t shm0_base, uint64_t shm0_size,
        const hs_common_virtio_media_config_t *config,
        int (*get_config)(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg),
        int (*get_shm_region)(hs_common_virtio_media_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (*poll_events)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev,
                        const hs_common_virtio_media_event_rec_t *ev),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));
/** \brief 获取 媒体（media） 后端配置、共享内存与事件回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param queue_size 输出队列大小；可为 NULL（为空时忽略）
 * \param shm0_base 输出主机可见共享内存基地址；可为 NULL（为空时忽略）
 * \param shm0_size 输出主机可见共享内存大小（字节）；可为 NULL（为空时忽略）
 * \param config 输出配置结构体指针；可为 NULL（为空时忽略）
 * \param get_config 输出后端回调函数指针（获取媒体设备配置）；可为 NULL（为空时忽略）
 * \param get_shm_region 输出后端回调函数指针（获取主机可见共享内存区域）；可为 NULL（为空时忽略）
 * \param poll_events 输出后端回调函数指针（轮询异步事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_config_event(
        const hs_common_virtio_media_backend_t *backend,
        uint32_t *queue_size, uint64_t *shm0_base, uint64_t *shm0_size,
        hs_common_virtio_media_config_t *config,
        int (**get_config)(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg),
        int (**get_shm_region)(hs_common_virtio_media_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (**poll_events)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev,
                        const hs_common_virtio_media_event_rec_t *ev),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));

/** \brief 设置 媒体（media） 后端会话创建/销毁回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param session_open 输入后端回调函数指针（打开媒体会话）；可为 NULL（表示未提供该回调）
 * \param session_close 输入后端回调函数指针（关闭媒体会话）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_session_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (*session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle));
/** \brief 获取 媒体（media） 后端会话创建/销毁回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param session_open 输出后端回调函数指针（打开媒体会话）；可为 NULL（为空时忽略）
 * \param session_close 输出后端回调函数指针（关闭媒体会话）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_session_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (**session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle));

/** \brief 设置 媒体（media） 后端ioctl 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param ioctl 输入后端回调函数指针（执行 V4L2 ioctl）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_ioctl_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len));
/** \brief 获取 媒体（media） 后端ioctl 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param ioctl 输出后端回调函数指针（执行 V4L2 ioctl）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_ioctl_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len));

/** \brief 设置 媒体（media） 后端mmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param mmap 输入后端回调函数指针（建立内存映射）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_mmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len));
/** \brief 获取 媒体（media） 后端mmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param mmap 输出后端回调函数指针（建立内存映射）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_mmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len));

/** \brief 设置 媒体（media） 后端munmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param munmap 输入后端回调函数指针（解除内存映射）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_munmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr));
/** \brief 获取 媒体（media） 后端munmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param munmap 输出后端回调函数指针（解除内存映射）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_munmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr));

/** \brief 设置 媒体（media） 后端完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_poll_completion_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));
/** \brief 获取 媒体（media） 后端完成轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_poll_completion_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));

/** \brief 设置 媒体（media） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_media_backend_set_lifecycle_callbacks(
        hs_common_virtio_media_backend_t *backend,
        void (*cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_media_t *dev));
/** \brief 获取 媒体（media） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_media_backend_get_lifecycle_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        void (**cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_media_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_MEDIA_H__
