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

size_t hs_common_virtio_media_get_size(void);
hs_common_virtio_error_t hs_common_virtio_media_init(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_backend_t *backend,
        const hs_common_virtio_media_runtime_t *runtime);
void hs_common_virtio_media_deinit(hs_common_virtio_media_t *dev);
hs_common_virtio_error_t hs_common_virtio_media_loop(hs_common_virtio_media_t *dev);

int hs_common_virtio_media_event_push(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev);
int hs_common_virtio_media_event_push_locked(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev);
void hs_common_virtio_media_config_refresh(hs_common_virtio_media_t *dev);
void hs_common_virtio_media_config_refresh_locked(hs_common_virtio_media_t *dev);
hs_common_virtio_error_t hs_common_virtio_media_guest_read_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
hs_common_virtio_error_t hs_common_virtio_media_guest_write_locked(
        hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

/* 公开运行时/后端/协议结构辅助函数 */
void hs_common_virtio_media_runtime_init(hs_common_virtio_media_runtime_t *runtime);
void hs_common_virtio_media_runtime_set_io(hs_common_virtio_media_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_media_runtime_get_io(const hs_common_virtio_media_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_media_runtime_set_transport_version(
        hs_common_virtio_media_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_media_runtime_get_transport_version(
        const hs_common_virtio_media_runtime_t *runtime);

void hs_common_virtio_media_backend_init(hs_common_virtio_media_backend_t *backend);
void hs_common_virtio_media_backend_set_usr(hs_common_virtio_media_backend_t *backend,
        void *usr);
void *hs_common_virtio_media_backend_get_usr(
        const hs_common_virtio_media_backend_t *backend);
void hs_common_virtio_media_virtio_media_cmd_header_init(struct virtio_media_cmd_header *msg);
void hs_common_virtio_media_virtio_media_resp_header_init(struct virtio_media_resp_header *msg);
void hs_common_virtio_media_virtio_media_cmd_open_init(struct virtio_media_cmd_open *msg);
void hs_common_virtio_media_virtio_media_resp_open_init(struct virtio_media_resp_open *msg);
void hs_common_virtio_media_virtio_media_cmd_close_init(struct virtio_media_cmd_close *msg);
void hs_common_virtio_media_virtio_media_cmd_ioctl_init(struct virtio_media_cmd_ioctl *msg);
void hs_common_virtio_media_virtio_media_resp_ioctl_init(struct virtio_media_resp_ioctl *msg);
void hs_common_virtio_media_virtio_media_cmd_mmap_init(struct virtio_media_cmd_mmap *msg);
void hs_common_virtio_media_virtio_media_resp_mmap_init(struct virtio_media_resp_mmap *msg);
void hs_common_virtio_media_virtio_media_cmd_munmap_init(struct virtio_media_cmd_munmap *msg);
void hs_common_virtio_media_virtio_media_resp_munmap_init(struct virtio_media_resp_munmap *msg);
void hs_common_virtio_media_virtio_media_sg_entry_init(struct virtio_media_sg_entry *msg);
void hs_common_virtio_media_virtio_media_event_header_init(struct virtio_media_event_header *msg);
void hs_common_virtio_media_virtio_media_event_error_init(struct virtio_media_event_error *msg);
void hs_common_virtio_media_virtio_media_event_dqbuf_init(struct virtio_media_event_dqbuf *msg);
void hs_common_virtio_media_virtio_media_event_event_init(struct virtio_media_event_event *msg);

void hs_common_virtio_media_config_init(hs_common_virtio_media_config_t *cfg);
void hs_common_virtio_media_config_set_caps(hs_common_virtio_media_config_t *cfg,
        uint32_t device_caps, uint32_t device_type);
void hs_common_virtio_media_config_get_caps(const hs_common_virtio_media_config_t *cfg,
        uint32_t *device_caps, uint32_t *device_type);
void hs_common_virtio_media_config_set_card(hs_common_virtio_media_config_t *cfg,
        const uint8_t card[32]);
void hs_common_virtio_media_config_get_card(const hs_common_virtio_media_config_t *cfg,
        uint8_t card[32]);

void hs_common_virtio_media_event_rec_init(hs_common_virtio_media_event_rec_t *ev);
void hs_common_virtio_media_event_rec_set_header(hs_common_virtio_media_event_rec_t *ev,
        uint32_t kind, uint32_t session_id, uint32_t err_no);
void hs_common_virtio_media_event_rec_get_header(const hs_common_virtio_media_event_rec_t *ev,
        uint32_t *kind, uint32_t *session_id, uint32_t *err_no);
void hs_common_virtio_media_event_rec_set_payload(hs_common_virtio_media_event_rec_t *ev,
        const uint8_t *payload, uint32_t payload_len);
void hs_common_virtio_media_event_rec_get_payload(const hs_common_virtio_media_event_rec_t *ev,
        const uint8_t **payload, uint32_t *payload_len);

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

void hs_common_virtio_media_backend_set_session_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (*session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle));
void hs_common_virtio_media_backend_get_session_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**session_open)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint32_t session_id, uintptr_t *handle),
        int (**session_close)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t handle));

void hs_common_virtio_media_backend_set_ioctl_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len));
void hs_common_virtio_media_backend_get_ioctl_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**ioctl)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t session_id, uint32_t code,
                uint32_t dir, const uint8_t *in, uint32_t in_len,
                uint8_t *out, uint32_t out_cap, uint32_t *out_len));

void hs_common_virtio_media_backend_set_mmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len));
void hs_common_virtio_media_backend_get_mmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**mmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uintptr_t session_handle, uint32_t offset, uint32_t flags,
                uint64_t *driver_addr, uint64_t *len));

void hs_common_virtio_media_backend_set_munmap_callback(
        hs_common_virtio_media_backend_t *backend,
        int (*munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr));
void hs_common_virtio_media_backend_get_munmap_callback(
        const hs_common_virtio_media_backend_t *backend,
        int (**munmap)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
                uint64_t driver_addr));

void hs_common_virtio_media_backend_set_poll_completion_callbacks(
        hs_common_virtio_media_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));
void hs_common_virtio_media_backend_get_poll_completion_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_media_t *dev,
                void (*cb)(hs_common_virtio_media_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_media_t *poll_ctx, uint32_t max));

void hs_common_virtio_media_backend_set_lifecycle_callbacks(
        hs_common_virtio_media_backend_t *backend,
        void (*cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_media_t *dev));
void hs_common_virtio_media_backend_get_lifecycle_callbacks(
        const hs_common_virtio_media_backend_t *backend,
        void (**cancel)(hs_common_virtio_media_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_media_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_MEDIA_H__
