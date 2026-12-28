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

size_t hs_common_virtio_scmi_get_size(void);
hs_common_virtio_error_t hs_common_virtio_scmi_init(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_backend_t *backend,
        const hs_common_virtio_scmi_runtime_t *runtime);
void hs_common_virtio_scmi_deinit(hs_common_virtio_scmi_t *dev);
hs_common_virtio_error_t hs_common_virtio_scmi_loop(hs_common_virtio_scmi_t *dev);

int hs_common_virtio_scmi_event_push(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg);
int hs_common_virtio_scmi_event_push_locked(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg);

/* 公开运行时/后端/协议结构辅助函数 */
void hs_common_virtio_scmi_runtime_init(hs_common_virtio_scmi_runtime_t *runtime);
void hs_common_virtio_scmi_runtime_set_io(hs_common_virtio_scmi_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_scmi_runtime_get_io(const hs_common_virtio_scmi_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_scmi_runtime_set_transport_version(
        hs_common_virtio_scmi_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_scmi_runtime_get_transport_version(
        const hs_common_virtio_scmi_runtime_t *runtime);

void hs_common_virtio_scmi_backend_init(hs_common_virtio_scmi_backend_t *backend);
void hs_common_virtio_scmi_backend_set_usr(hs_common_virtio_scmi_backend_t *backend,
        void *usr);
void *hs_common_virtio_scmi_backend_get_usr(
        const hs_common_virtio_scmi_backend_t *backend);

/* 公开结构辅助函数 */
void hs_common_virtio_scmi_shm_cfg_init(hs_common_virtio_scmi_shm_cfg_t *obj);
void hs_common_virtio_scmi_caps_init(hs_common_virtio_scmi_caps_t *obj);
void hs_common_virtio_scmi_p2a_msg_init(hs_common_virtio_scmi_p2a_msg_t *obj);
void hs_common_virtio_scmi_p2a_entry_init(hs_common_virtio_scmi_p2a_entry_t *obj);
void hs_common_virtio_scmi_shm_cfg_set(hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t shmid, uint64_t base, uint64_t size);
void hs_common_virtio_scmi_shm_cfg_get(const hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t *shmid, uint64_t *base, uint64_t *size);
void hs_common_virtio_scmi_caps_set_features(hs_common_virtio_scmi_caps_t *obj,
        bool p2a_channels, bool shared_memory);
void hs_common_virtio_scmi_caps_get_features(const hs_common_virtio_scmi_caps_t *obj,
        bool *p2a_channels, bool *shared_memory);
void hs_common_virtio_scmi_caps_set_shm(hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t *shm, uint32_t shm_count);
void hs_common_virtio_scmi_caps_get_shm(const hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t **shm, uint32_t *shm_count);
void hs_common_virtio_scmi_p2a_msg_set_header(hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t kind, uint32_t hdr);
void hs_common_virtio_scmi_p2a_msg_get_header(const hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t *kind, uint32_t *hdr);
void hs_common_virtio_scmi_p2a_msg_set_payload(hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t *payload, uint32_t payload_len);
void hs_common_virtio_scmi_p2a_msg_get_payload(const hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t **payload, uint32_t *payload_len);
void hs_common_virtio_scmi_p2a_entry_set_header(hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t kind, uint32_t hdr, uint32_t payload_len);
void hs_common_virtio_scmi_p2a_entry_get_header(const hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t *kind, uint32_t *hdr, uint32_t *payload_len);
void hs_common_virtio_scmi_p2a_entry_set_payload(hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t *payload, uint32_t payload_len);
void hs_common_virtio_scmi_p2a_entry_get_payload(const hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t **payload, uint32_t *payload_len);

void hs_common_virtio_scmi_backend_set_caps(hs_common_virtio_scmi_backend_t *backend,
        uint32_t cmdq_size, uint32_t eventq_size,
        const hs_common_virtio_scmi_caps_t *caps,
        int (*get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps));
void hs_common_virtio_scmi_backend_get_caps(const hs_common_virtio_scmi_backend_t *backend,
        uint32_t *cmdq_size, uint32_t *eventq_size,
        hs_common_virtio_scmi_caps_t *caps,
        int (**get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps));
void hs_common_virtio_scmi_backend_set_command_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (*poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
void hs_common_virtio_scmi_backend_get_command_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (**poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
void hs_common_virtio_scmi_backend_set_event_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
void hs_common_virtio_scmi_backend_get_event_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max));
void hs_common_virtio_scmi_backend_set_lifecycle_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        void (*cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_scmi_t *dev));
void hs_common_virtio_scmi_backend_get_lifecycle_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        void (**cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_scmi_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SCMI_H__
