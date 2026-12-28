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

void hs_common_virtio_fs_backend_config_init(hs_common_virtio_fs_backend_config_t *config);
void hs_common_virtio_fs_backend_config_set_tag(
        hs_common_virtio_fs_backend_config_t *config, const uint8_t tag[36]);
void hs_common_virtio_fs_backend_config_get_tag(
        const hs_common_virtio_fs_backend_config_t *config, uint8_t tag[36]);
void hs_common_virtio_fs_backend_config_set_queues(
        hs_common_virtio_fs_backend_config_t *config, uint32_t num_request_queues);
uint32_t hs_common_virtio_fs_backend_config_get_queues(
        const hs_common_virtio_fs_backend_config_t *config);
void hs_common_virtio_fs_backend_config_set_notification(
        hs_common_virtio_fs_backend_config_t *config,
        uint8_t supports_notification, uint32_t notify_buf_size);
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

void hs_common_virtio_fs_req_view_init(hs_common_virtio_fs_req_view_t *view);
void hs_common_virtio_fs_req_view_set_request(hs_common_virtio_fs_req_view_t *view,
        uint32_t opcode, uint64_t unique, uint64_t nodeid,
        uint32_t uid, uint32_t gid, uint32_t pid, uint16_t total_extlen);
void hs_common_virtio_fs_req_view_get_request(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *opcode, uint64_t *unique, uint64_t *nodeid,
        uint32_t *uid, uint32_t *gid, uint32_t *pid, uint16_t *total_extlen);
void hs_common_virtio_fs_req_view_set_layout(hs_common_virtio_fs_req_view_t *view,
        uint32_t in_len, uint32_t datain_len,
        uint32_t writable_len, uint32_t payload_capacity);
void hs_common_virtio_fs_req_view_get_layout(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *in_len, uint32_t *datain_len,
        uint32_t *writable_len, uint32_t *payload_capacity);
void hs_common_virtio_fs_req_view_set_flags(hs_common_virtio_fs_req_view_t *view,
        uint32_t big_endian, uint32_t is_init,
        uint32_t from_hiprio, uint32_t legacy);
void hs_common_virtio_fs_req_view_get_flags(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *big_endian, uint32_t *is_init,
        uint32_t *from_hiprio, uint32_t *legacy);
void hs_common_virtio_fs_req_view_set_queue(hs_common_virtio_fs_req_view_t *view,
        uint32_t queue_index, uint32_t queue_role);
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

void hs_common_virtio_fs_backend_init(hs_common_virtio_fs_backend_t *backend);
void hs_common_virtio_fs_backend_set_usr(hs_common_virtio_fs_backend_t *backend, void *usr);
void *hs_common_virtio_fs_backend_get_usr(const hs_common_virtio_fs_backend_t *backend);
void hs_common_virtio_fs_backend_set_config(hs_common_virtio_fs_backend_t *backend,
        const hs_common_virtio_fs_backend_config_t *config);
const hs_common_virtio_fs_backend_config_t *hs_common_virtio_fs_backend_get_config(
        const hs_common_virtio_fs_backend_t *backend);
void hs_common_virtio_fs_backend_set_request_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_submit_callback_t submit);
void hs_common_virtio_fs_backend_get_request_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_submit_callback_t *submit);
void hs_common_virtio_fs_backend_set_session_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_session_reset_callback_t session_reset);
void hs_common_virtio_fs_backend_get_session_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_session_reset_callback_t *session_reset);
void hs_common_virtio_fs_backend_set_async_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_cancel_callback_t cancel,
        hs_common_virtio_fs_poll_callback_t poll);
void hs_common_virtio_fs_backend_get_async_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_cancel_callback_t *cancel,
        hs_common_virtio_fs_poll_callback_t *poll);
void hs_common_virtio_fs_backend_set_notify_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_notify_poll_callback_t notify_poll,
        hs_common_virtio_fs_notify_ack_callback_t notify_ack);
void hs_common_virtio_fs_backend_get_notify_callbacks(
        const hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_notify_poll_callback_t *notify_poll,
        hs_common_virtio_fs_notify_ack_callback_t *notify_ack);
void hs_common_virtio_fs_backend_set_lifecycle_callbacks(
        hs_common_virtio_fs_backend_t *backend,
        hs_common_virtio_fs_reset_callback_t reset,
        hs_common_virtio_fs_deinit_callback_t deinit);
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

void hs_common_virtio_fs_runtime_init(hs_common_virtio_fs_runtime_t *runtime);
void hs_common_virtio_fs_runtime_set_io(hs_common_virtio_fs_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_fs_runtime_get_io(const hs_common_virtio_fs_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_fs_runtime_set_transport_version(
        hs_common_virtio_fs_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_fs_runtime_get_transport_version(
        const hs_common_virtio_fs_runtime_t *runtime);

size_t hs_common_virtio_fs_get_size(void);
hs_common_virtio_error_t hs_common_virtio_fs_init(hs_common_virtio_fs_t *dev,
        const hs_common_virtio_fs_backend_t *backend,
        const hs_common_virtio_fs_runtime_t *runtime);
void hs_common_virtio_fs_deinit(hs_common_virtio_fs_t *dev);
hs_common_virtio_error_t hs_common_virtio_fs_loop(hs_common_virtio_fs_t *dev);

bool hs_common_virtio_fs_req_read_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_fs_req_read_datain_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_fs_req_write_payload_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
void hs_common_virtio_fs_req_complete_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply);
void hs_common_virtio_fs_notify_pending_locked(hs_common_virtio_fs_t *dev);
bool hs_common_virtio_fs_req_read(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_fs_req_read_datain(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_fs_req_write_payload(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
void hs_common_virtio_fs_req_complete(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply);
void hs_common_virtio_fs_notify_pending(hs_common_virtio_fs_t *dev);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_FS_H__
