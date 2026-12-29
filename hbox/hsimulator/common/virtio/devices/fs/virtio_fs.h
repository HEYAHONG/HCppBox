/***************************************************************
 * Name:      virtio_fs.h
 * Purpose:   声明virtio-fs设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_FS_H__
#define __HS_COMMON_VIRTIO_DEVICE_FS_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES
#define HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES 8u
#endif
#ifndef HS_COMMON_VIRTIO_FS_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_FS_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_FS_REQ_SLOTS
#define HS_COMMON_VIRTIO_FS_REQ_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS
#define HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS 8u
#endif

#define HS_COMMON_VIRTIO_FS_F_NOTIFICATION 0u
#define HS_COMMON_VIRTIO_FS_ROLE_HIPRIO 1u
#define HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION 2u
#define HS_COMMON_VIRTIO_FS_ROLE_REQUEST 3u

#define HS_COMMON_VIRTIO_FS_FUSE_LOOKUP 1u
#define HS_COMMON_VIRTIO_FS_FUSE_FORGET 2u
#define HS_COMMON_VIRTIO_FS_FUSE_GETATTR 3u
#define HS_COMMON_VIRTIO_FS_FUSE_SETATTR 4u
#define HS_COMMON_VIRTIO_FS_FUSE_READLINK 5u
#define HS_COMMON_VIRTIO_FS_FUSE_SYMLINK 6u
#define HS_COMMON_VIRTIO_FS_FUSE_MKNOD 8u
#define HS_COMMON_VIRTIO_FS_FUSE_MKDIR 9u
#define HS_COMMON_VIRTIO_FS_FUSE_UNLINK 10u
#define HS_COMMON_VIRTIO_FS_FUSE_RMDIR 11u
#define HS_COMMON_VIRTIO_FS_FUSE_RENAME 12u
#define HS_COMMON_VIRTIO_FS_FUSE_LINK 13u
#define HS_COMMON_VIRTIO_FS_FUSE_OPEN 14u
#define HS_COMMON_VIRTIO_FS_FUSE_READ 15u
#define HS_COMMON_VIRTIO_FS_FUSE_WRITE 16u
#define HS_COMMON_VIRTIO_FS_FUSE_STATFS 17u
#define HS_COMMON_VIRTIO_FS_FUSE_RELEASE 18u
#define HS_COMMON_VIRTIO_FS_FUSE_FSYNC 20u
#define HS_COMMON_VIRTIO_FS_FUSE_SETXATTR 21u
#define HS_COMMON_VIRTIO_FS_FUSE_GETXATTR 22u
#define HS_COMMON_VIRTIO_FS_FUSE_LISTXATTR 23u
#define HS_COMMON_VIRTIO_FS_FUSE_REMOVEXATTR 24u
#define HS_COMMON_VIRTIO_FS_FUSE_FLUSH 25u
#define HS_COMMON_VIRTIO_FS_FUSE_INIT 26u
#define HS_COMMON_VIRTIO_FS_FUSE_OPENDIR 27u
#define HS_COMMON_VIRTIO_FS_FUSE_READDIR 28u
#define HS_COMMON_VIRTIO_FS_FUSE_RELEASEDIR 29u
#define HS_COMMON_VIRTIO_FS_FUSE_FSYNCDIR 30u
#define HS_COMMON_VIRTIO_FS_FUSE_GETLK 31u
#define HS_COMMON_VIRTIO_FS_FUSE_SETLK 32u
#define HS_COMMON_VIRTIO_FS_FUSE_SETLKW 33u
#define HS_COMMON_VIRTIO_FS_FUSE_ACCESS 34u
#define HS_COMMON_VIRTIO_FS_FUSE_CREATE 35u
#define HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT 36u
#define HS_COMMON_VIRTIO_FS_FUSE_BMAP 37u
#define HS_COMMON_VIRTIO_FS_FUSE_DESTROY 38u
#define HS_COMMON_VIRTIO_FS_FUSE_IOCTL 39u
#define HS_COMMON_VIRTIO_FS_FUSE_POLL 40u
#define HS_COMMON_VIRTIO_FS_FUSE_NOTIFY_REPLY 41u
#define HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET 42u
#define HS_COMMON_VIRTIO_FS_FUSE_FALLOCATE 43u
#define HS_COMMON_VIRTIO_FS_FUSE_READDIRPLUS 44u
#define HS_COMMON_VIRTIO_FS_FUSE_RENAME2 45u
#define HS_COMMON_VIRTIO_FS_FUSE_LSEEK 46u
#define HS_COMMON_VIRTIO_FS_FUSE_COPY_FILE_RANGE 47u
#define HS_COMMON_VIRTIO_FS_FUSE_SETUPMAPPING 48u
#define HS_COMMON_VIRTIO_FS_FUSE_REMOVEMAPPING 49u
#define HS_COMMON_VIRTIO_FS_FUSE_SYNCFS 50u
#define HS_COMMON_VIRTIO_FS_FUSE_TMPFILE 51u
#define HS_COMMON_VIRTIO_FS_FUSE_STATX 52u
#define HS_COMMON_VIRTIO_FS_FUSE_COPY_FILE_RANGE_64 53u

#define HS_COMMON_VIRTIO_FS_NOTIFY_POLL 1u
#define HS_COMMON_VIRTIO_FS_NOTIFY_INVAL_INODE 2u
#define HS_COMMON_VIRTIO_FS_NOTIFY_INVAL_ENTRY 3u
#define HS_COMMON_VIRTIO_FS_NOTIFY_STORE 4u
#define HS_COMMON_VIRTIO_FS_NOTIFY_RETRIEVE 5u
#define HS_COMMON_VIRTIO_FS_NOTIFY_DELETE 6u
#define HS_COMMON_VIRTIO_FS_NOTIFY_LOCK 7u

typedef struct hs_common_virtio_fs_backend_config
{
    uint8_t tag[36];
    uint32_t num_request_queues;
    uint8_t supports_notification;
    uint32_t notify_buf_size;
} hs_common_virtio_fs_backend_config_t;

/** \brief 初始化 fs 后端配置结构体并设置默认值
 *
 * \param config 后端配置结构体指针；为空时无操作
 */
void hs_common_virtio_fs_backend_config_init(hs_common_virtio_fs_backend_config_t *config);
/** \brief 设置 fs 后端配置的文件系统标签
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param tag 文件系统标签字节数组（36 字节；set 为输入且可为空表示清零，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_backend_config_set_tag(
        hs_common_virtio_fs_backend_config_t *config, const uint8_t tag[36]);
/** \brief 获取 fs 后端配置的文件系统标签
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param tag 文件系统标签字节数组（36 字节；set 为输入且可为空表示清零，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_backend_config_get_tag(
        const hs_common_virtio_fs_backend_config_t *config, uint8_t tag[36]);
/** \brief 设置 fs 后端配置的请求队列数量
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param num_request_queues 请求队列数量
 */
void hs_common_virtio_fs_backend_config_set_queues(
        hs_common_virtio_fs_backend_config_t *config, uint32_t num_request_queues);
/** \brief 获取 fs 后端配置的请求队列数量
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \return 返回当前配置字段值；config 为空时返回 0
 */
uint32_t hs_common_virtio_fs_backend_config_get_queues(
        const hs_common_virtio_fs_backend_config_t *config);
/** \brief 设置 fs 后端配置的通知队列配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_notification 是否支持通知队列（0/1；set 为输入，get 为输出指针，可为空）
 * \param notify_buf_size 通知缓冲区大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_backend_config_set_notification(
        hs_common_virtio_fs_backend_config_t *config,
        uint8_t supports_notification, uint32_t notify_buf_size);
/** \brief 获取 fs 后端配置的通知队列配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_notification 是否支持通知队列（0/1；set 为输入，get 为输出指针，可为空）
 * \param notify_buf_size 通知缓冲区大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_backend_config_get_notification(
        const hs_common_virtio_fs_backend_config_t *config,
        uint8_t *supports_notification, uint32_t *notify_buf_size);

typedef enum
{
    HS_COMMON_VIRTIO_FS_BACKEND_DONE = 0,
    HS_COMMON_VIRTIO_FS_BACKEND_PENDING = 1,
    HS_COMMON_VIRTIO_FS_BACKEND_ERROR = 2
} hs_common_virtio_fs_backend_status_t;

typedef struct hs_common_virtio_fs_t hs_common_virtio_fs_t;

typedef struct hs_common_virtio_fs_req_view
{
    uint32_t opcode;
    uint64_t unique;
    uint64_t nodeid;
    uint32_t uid;
    uint32_t gid;
    uint32_t pid;
    uint16_t total_extlen;
    uint32_t in_len;
    uint32_t datain_len;
    uint32_t writable_len;
    uint32_t payload_capacity;
    uint32_t big_endian;
    uint32_t is_init;
    uint32_t from_hiprio;
    uint32_t legacy;
    uint32_t queue_index;
    uint32_t queue_role;
} hs_common_virtio_fs_req_view_t;

/** \brief 初始化 fs 请求视图结构体
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_fs_req_view_init(hs_common_virtio_fs_req_view_t *view);
/** \brief 设置 fs 请求视图的请求字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param opcode FUSE 操作码（HS_COMMON_VIRTIO_FS_FUSE_*；set 为输入，get 为输出指针，可为空）
 * \param unique FUSE 请求唯一标识（set 为输入，get 为输出指针，可为空）
 * \param nodeid FUSE 节点 ID（set 为输入，get 为输出指针，可为空）
 * \param uid 用户 ID（set 为输入，get 为输出指针，可为空）
 * \param gid 用户组 ID（set 为输入，get 为输出指针，可为空）
 * \param pid 进程 ID（set 为输入，get 为输出指针，可为空）
 * \param total_extlen FUSE 扩展数据总长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_set_request(hs_common_virtio_fs_req_view_t *view,
        uint32_t opcode, uint64_t unique, uint64_t nodeid,
        uint32_t uid, uint32_t gid, uint32_t pid, uint16_t total_extlen);
/** \brief 获取 fs 请求视图的请求字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param opcode FUSE 操作码（HS_COMMON_VIRTIO_FS_FUSE_*；set 为输入，get 为输出指针，可为空）
 * \param unique FUSE 请求唯一标识（set 为输入，get 为输出指针，可为空）
 * \param nodeid FUSE 节点 ID（set 为输入，get 为输出指针，可为空）
 * \param uid 用户 ID（set 为输入，get 为输出指针，可为空）
 * \param gid 用户组 ID（set 为输入，get 为输出指针，可为空）
 * \param pid 进程 ID（set 为输入，get 为输出指针，可为空）
 * \param total_extlen FUSE 扩展数据总长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_get_request(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *opcode, uint64_t *unique, uint64_t *nodeid,
        uint32_t *uid, uint32_t *gid, uint32_t *pid, uint16_t *total_extlen);
/** \brief 设置 fs 请求视图的布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param in_len 输入数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 * \param writable_len 可写数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param payload_capacity 载荷缓冲区容量（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_set_layout(hs_common_virtio_fs_req_view_t *view,
        uint32_t in_len, uint32_t datain_len,
        uint32_t writable_len, uint32_t payload_capacity);
/** \brief 获取 fs 请求视图的布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param in_len 输入数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 * \param writable_len 可写数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param payload_capacity 载荷缓冲区容量（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_get_layout(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *in_len, uint32_t *datain_len,
        uint32_t *writable_len, uint32_t *payload_capacity);
/** \brief 设置 fs 请求视图的标志字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param big_endian 是否大端字节序（0/1；set 为输入，get 为输出指针，可为空）
 * \param is_init 是否为 INIT 请求（0/1；set 为输入，get 为输出指针，可为空）
 * \param from_hiprio 是否来自高优先级队列（0/1；set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_set_flags(hs_common_virtio_fs_req_view_t *view,
        uint32_t big_endian, uint32_t is_init,
        uint32_t from_hiprio, uint32_t legacy);
/** \brief 获取 fs 请求视图的标志字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param big_endian 是否大端字节序（0/1；set 为输入，get 为输出指针，可为空）
 * \param is_init 是否为 INIT 请求（0/1；set 为输入，get 为输出指针，可为空）
 * \param from_hiprio 是否来自高优先级队列（0/1；set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_get_flags(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *big_endian, uint32_t *is_init,
        uint32_t *from_hiprio, uint32_t *legacy);
/** \brief 设置 fs 请求视图的队列字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param queue_index 队列索引（set 为输入，get 为输出指针，可为空）
 * \param queue_role 队列角色（HS_COMMON_VIRTIO_FS_ROLE_*；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_set_queue(hs_common_virtio_fs_req_view_t *view,
        uint32_t queue_index, uint32_t queue_role);
/** \brief 获取 fs 请求视图的队列字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param queue_index 队列索引（set 为输入，get 为输出指针，可为空）
 * \param queue_role 队列角色（HS_COMMON_VIRTIO_FS_ROLE_*；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_fs_req_view_get_queue(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *queue_index, uint32_t *queue_role);

typedef hs_common_virtio_fs_backend_status_t (*hs_common_virtio_fs_submit_callback_t)(
        hs_common_virtio_fs_t *dev,
        const hs_common_virtio_fs_req_view_t *req_view,
        uint64_t token, void *ctx);
typedef void (*hs_common_virtio_fs_session_reset_callback_t)(
        hs_common_virtio_fs_t *dev, bool is_init, bool big_endian);
typedef void (*hs_common_virtio_fs_cancel_callback_t)(
        hs_common_virtio_fs_t *dev, uint64_t token, void *ctx);
typedef bool (*hs_common_virtio_fs_notify_poll_callback_t)(
        hs_common_virtio_fs_t *dev,
        uint32_t *code, const uint8_t **payload, uint32_t *payload_len);
typedef void (*hs_common_virtio_fs_notify_ack_callback_t)(
        hs_common_virtio_fs_t *dev, bool delivered);
typedef void (*hs_common_virtio_fs_poll_callback_t)(hs_common_virtio_fs_t *dev);
typedef void (*hs_common_virtio_fs_reset_callback_t)(hs_common_virtio_fs_t *dev);
typedef void (*hs_common_virtio_fs_deinit_callback_t)(hs_common_virtio_fs_t *dev);

typedef struct hs_common_virtio_fs_backend
{
    void *usr;
    const hs_common_virtio_fs_backend_config_t *config;
    hs_common_virtio_fs_submit_callback_t submit;
    hs_common_virtio_fs_session_reset_callback_t session_reset;
    hs_common_virtio_fs_cancel_callback_t cancel;
    hs_common_virtio_fs_notify_poll_callback_t notify_poll;
    hs_common_virtio_fs_notify_ack_callback_t notify_ack;
    hs_common_virtio_fs_poll_callback_t poll;
    hs_common_virtio_fs_reset_callback_t reset;
    hs_common_virtio_fs_deinit_callback_t deinit;
} hs_common_virtio_fs_backend_t;

/** \brief 初始化 fs 后端结构体
 *
 * \param backend 后端结构体指针；为空时安全返回
 */
void hs_common_virtio_fs_backend_init(hs_common_virtio_fs_backend_t *backend);
/** \brief 设置 fs 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param usr 后端用户参数指针（可为空）
 */
void hs_common_virtio_fs_backend_set_usr(hs_common_virtio_fs_backend_t *backend, void *usr);
/** \brief 获取 fs 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端用户参数；backend 为空时返回 NULL
 */
void *hs_common_virtio_fs_backend_get_usr(const hs_common_virtio_fs_backend_t *backend);
/** \brief 设置 fs 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param config 后端配置结构体指针（可为空，表示不关联配置）
 */
void hs_common_virtio_fs_backend_set_config(hs_common_virtio_fs_backend_t *backend,
        const hs_common_virtio_fs_backend_config_t *config);
/** \brief 获取 fs 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端配置指针；backend 为空时返回 NULL
 */
const hs_common_virtio_fs_backend_config_t *hs_common_virtio_fs_backend_get_config(
        const hs_common_virtio_fs_backend_t *backend);
/** \brief 设置 fs 后端的请求提交回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数，可为空表示不提供
 */
void hs_common_virtio_fs_backend_set_request_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_submit_callback_t submit);
/** \brief 获取 fs 后端的请求提交回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数输出指针，可为空
 */
void hs_common_virtio_fs_backend_get_request_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_submit_callback_t *submit);
/** \brief 设置 fs 后端的会话复位回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param session_reset 会话复位回调函数，可为空表示不提供
 */
void hs_common_virtio_fs_backend_set_session_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_session_reset_callback_t session_reset);
/** \brief 获取 fs 后端的会话复位回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param session_reset 会话复位回调函数输出指针，可为空
 */
void hs_common_virtio_fs_backend_get_session_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_session_reset_callback_t *session_reset);
/** \brief 设置 fs 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数，可为空表示不提供
 * \param poll 异步完成轮询回调函数，可为空表示不提供
 */
void hs_common_virtio_fs_backend_set_async_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_cancel_callback_t cancel,
        hs_common_virtio_fs_poll_callback_t poll);
/** \brief 获取 fs 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数输出指针，可为空
 * \param poll 异步完成轮询回调函数输出指针，可为空
 */
void hs_common_virtio_fs_backend_get_async_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_cancel_callback_t *cancel,
        hs_common_virtio_fs_poll_callback_t *poll);
/** \brief 设置 fs 后端的通知轮询与确认回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param notify_poll 通知轮询回调函数，可为空表示不提供
 * \param notify_ack 通知确认回调函数，可为空表示不提供
 */
void hs_common_virtio_fs_backend_set_notify_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_notify_poll_callback_t notify_poll,
        hs_common_virtio_fs_notify_ack_callback_t notify_ack);
/** \brief 获取 fs 后端的通知轮询与确认回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param notify_poll 通知轮询回调函数输出指针，可为空
 * \param notify_ack 通知确认回调函数输出指针，可为空
 */
void hs_common_virtio_fs_backend_get_notify_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_notify_poll_callback_t *notify_poll,
        hs_common_virtio_fs_notify_ack_callback_t *notify_ack);
/** \brief 设置 fs 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数，可为空表示不提供
 * \param deinit 设备反初始化回调函数，可为空表示不提供
 */
void hs_common_virtio_fs_backend_set_lifecycle_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_reset_callback_t reset,
        hs_common_virtio_fs_deinit_callback_t deinit);
/** \brief 获取 fs 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数输出指针，可为空
 * \param deinit 设备反初始化回调函数输出指针，可为空
 */
void hs_common_virtio_fs_backend_get_lifecycle_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_reset_callback_t *reset,
        hs_common_virtio_fs_deinit_callback_t *deinit);


#define VIRTIO_FS_SLOT_IDLE 0u
#define VIRTIO_FS_SLOT_ACTIVE 1u

typedef struct hs_common_virtio_fs_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t state;
    uint32_t queue_index;
    uint32_t queue_role;
    uint32_t order;
    uint32_t big_endian;
    uint32_t opcode;
    uint64_t unique;
    uint32_t writable_len;
    uint32_t payload_capacity;
    uint32_t no_reply;
    uint32_t is_init;
    uint32_t from_hiprio;
    uint32_t done;
    int32_t error;
    uint32_t payload_len;
    uint32_t used_len;
    uint32_t has_write;
} hs_common_virtio_fs_slot_t;

struct hs_common_virtio_fs_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_fs_backend_t *backend;
    hs_common_virtio_fs_backend_t backend_copy;
    hs_common_virtio_fs_backend_config_t config;
    hs_common_virtio_fs_slot_t hiprio_slots[HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS];
    hs_common_virtio_fs_slot_t req_slots[HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES]
            [HS_COMMON_VIRTIO_FS_REQ_SLOTS];
    uint64_t next_token;
    uint32_t next_order;
    struct
    {
        uint32_t session_valid : 1;
        uint32_t session_big_endian : 1;
        uint32_t notify_pending : 1;
        uint32_t notify_supported : 1;
        uint32_t reserved_flags : 28;
    } flags;
};

typedef struct hs_common_virtio_fs_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_fs_runtime_t;

/** \brief 初始化 fs 运行时参数结构体并设置默认传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 */
void hs_common_virtio_fs_runtime_init(hs_common_virtio_fs_runtime_t *runtime);
/** \brief 设置 fs 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_fs_runtime_set_io(hs_common_virtio_fs_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 fs 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_fs_runtime_get_io(const hs_common_virtio_fs_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 fs 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param transport_version MMIO 传输版本（如 HS_COMMON_VIRTIO_MMIO_VERSION_3）
 */
void hs_common_virtio_fs_runtime_set_transport_version(
        hs_common_virtio_fs_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 fs 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \return 返回当前 MMIO 传输版本；runtime 为空时返回 0
 */
uint32_t hs_common_virtio_fs_runtime_get_transport_version(
        const hs_common_virtio_fs_runtime_t *runtime);

/** \brief 获取 fs 设备结构体所需字节数
 *
 * \return 返回 fs 设备结构体所需的字节数
 */
size_t hs_common_virtio_fs_get_size(void);
/** \brief 初始化 fs 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param backend 后端结构体指针，不可为空（提供配置与回调）
 * \param runtime 运行时结构体指针，不可为空（提供 I/O、锁与中断配置）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法或初始化失败返回相应错误码
 */
hs_common_virtio_error_t hs_common_virtio_fs_init(hs_common_virtio_fs_t *dev,
        const hs_common_virtio_fs_backend_t *backend,
        const hs_common_virtio_fs_runtime_t *runtime);
/** \brief 反初始化 fs 设备并释放资源
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_fs_deinit(hs_common_virtio_fs_t *dev);
/** \brief 执行一次 fs 设备轮询循环
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG
 */
hs_common_virtio_error_t hs_common_virtio_fs_loop(hs_common_virtio_fs_t *dev);

/** \brief 在持锁状态下从 fs 请求可读区读取数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_read_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 在持锁状态下从 fs 请求数据输入区读取数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_read_datain_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 在持锁状态下向 fs 请求响应载荷区写入数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_write_payload_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 在持锁状态下完成 fs 请求
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param error FUSE 错误码（0 表示成功）
 * \param payload_len 响应载荷长度（字节）
 * \param no_reply 是否无需回复（true 表示仅完成不写回响应）
 */
void hs_common_virtio_fs_req_complete_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply);
/** \brief 在持锁状态下标记 fs 通知待发送
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_fs_notify_pending_locked(hs_common_virtio_fs_t *dev);
/** \brief 从 fs 请求可读区读取数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_read(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 从 fs 请求数据输入区读取数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_read_datain(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 向 fs 请求响应载荷区写入数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_fs_req_write_payload(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 完成 fs 请求（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param error FUSE 错误码（0 表示成功）
 * \param payload_len 响应载荷长度（字节）
 * \param no_reply 是否无需回复（true 表示仅完成不写回响应）
 */
void hs_common_virtio_fs_req_complete(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply);
/** \brief 标记 fs 通知待发送（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_fs_notify_pending(hs_common_virtio_fs_t *dev);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_FS_H__
