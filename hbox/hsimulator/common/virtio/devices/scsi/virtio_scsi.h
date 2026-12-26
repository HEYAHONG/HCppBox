/***************************************************************
 * Name:      virtio_scsi.h
 * Purpose:   声明virtio-scsi设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
#define __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_SCSI_MAX_QUEUES
#define HS_COMMON_VIRTIO_SCSI_MAX_QUEUES 4u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_SCSI_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_REQ_SLOTS
#define HS_COMMON_VIRTIO_SCSI_REQ_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS
#define HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS
#define HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS
#define HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS 8u
#endif

#define HS_COMMON_VIRTIO_SCSI_NUM_FIXED_QUEUES 2u
#define HS_COMMON_VIRTIO_SCSI_ROLE_CONTROL 1u
#define HS_COMMON_VIRTIO_SCSI_ROLE_EVENT 2u
#define HS_COMMON_VIRTIO_SCSI_ROLE_REQUEST 3u

#define HS_COMMON_VIRTIO_SCSI_F_INOUT 0u
#define HS_COMMON_VIRTIO_SCSI_F_HOTPLUG 1u
#define HS_COMMON_VIRTIO_SCSI_F_CHANGE 2u
#define HS_COMMON_VIRTIO_SCSI_F_T10_PI 3u

#define HS_COMMON_VIRTIO_SCSI_S_OK 0u
#define HS_COMMON_VIRTIO_SCSI_S_OVERRUN 1u
#define HS_COMMON_VIRTIO_SCSI_S_ABORTED 2u
#define HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET 3u
#define HS_COMMON_VIRTIO_SCSI_S_RESET 4u
#define HS_COMMON_VIRTIO_SCSI_S_BUSY 5u
#define HS_COMMON_VIRTIO_SCSI_S_TRANSPORT_FAILURE 6u
#define HS_COMMON_VIRTIO_SCSI_S_TARGET_FAILURE 7u
#define HS_COMMON_VIRTIO_SCSI_S_NEXUS_FAILURE 8u
#define HS_COMMON_VIRTIO_SCSI_S_FAILURE 9u
#define HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED 10u
#define HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED 11u
#define HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN 12u

#define HS_COMMON_VIRTIO_SCSI_T_TMF 0u
#define HS_COMMON_VIRTIO_SCSI_T_AN_QUERY 1u
#define HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE 2u

#define HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK 0u
#define HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET 1u
#define HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_ACA 2u
#define HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_TASK_SET 3u
#define HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET 4u
#define HS_COMMON_VIRTIO_SCSI_TMF_LOGICAL_UNIT_RESET 5u
#define HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK 6u
#define HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET 7u

#define HS_COMMON_VIRTIO_SCSI_T_NO_EVENT 0u
#define HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET 1u
#define HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY 2u
#define HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE 3u
#define HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED 0x80000000u

#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD 0u
#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_RESCAN 1u
#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED 2u

#define HS_COMMON_VIRTIO_SCSI_AN_OPERATIONAL_CHANGE 0x02u
#define HS_COMMON_VIRTIO_SCSI_AN_POWER_MGMT 0x04u
#define HS_COMMON_VIRTIO_SCSI_AN_EXTERNAL_REQUEST 0x08u
#define HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE 0x10u
#define HS_COMMON_VIRTIO_SCSI_AN_MULTI_HOST 0x20u
#define HS_COMMON_VIRTIO_SCSI_AN_DEVICE_BUSY 0x40u

typedef struct hs_common_virtio_scsi_backend_config
{
    uint32_t num_queues;
    uint32_t seg_max;
    uint32_t max_sectors;
    uint32_t cmd_per_lun;
    uint16_t max_channel;
    uint16_t max_target;
    uint32_t max_lun;
    uint8_t supports_inout;
    uint8_t supports_hotplug;
    uint8_t supports_change;
    uint8_t supports_t10_pi;
} hs_common_virtio_scsi_backend_config_t;

typedef struct hs_common_virtio_scsi_lun_info
{
    uint8_t exists;
    uint8_t inquiry_type;
    uint8_t reserved[2];
} hs_common_virtio_scsi_lun_info_t;

typedef enum
{
    HS_COMMON_VIRTIO_SCSI_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING = 1,
    HS_COMMON_VIRTIO_SCSI_BACKEND_ERROR = 2
} hs_common_virtio_scsi_backend_status_t;

typedef struct hs_common_virtio_scsi_cmd_result
{
    uint32_t sense_len;
    uint32_t residual;
    uint16_t status_qualifier;
    uint8_t status;
    uint8_t response;
    uint32_t data_in_len;
} hs_common_virtio_scsi_cmd_result_t;

typedef struct hs_common_virtio_scsi_t hs_common_virtio_scsi_t;

typedef struct hs_common_virtio_scsi_req_view
{
    uint8_t lun[8];
    uint64_t id;
    uint8_t task_attr;
    uint8_t prio;
    uint8_t crn;
    uint32_t cdb_size;
    uint32_t sense_size;
    uint32_t pi_bytesout;
    uint32_t pi_bytesin;
    uint32_t dataout_len;
    uint32_t datain_len;
    uint32_t readable_len;
    uint32_t writable_len;
    uint32_t bidirectional;
    uint32_t legacy;
    uint32_t dataout_offset;
    uint32_t datain_offset;
} hs_common_virtio_scsi_req_view_t;

typedef struct hs_common_virtio_scsi_ctrl_view
{
    uint32_t type;
    uint32_t subtype;
    uint8_t lun[8];
    uint64_t id;
    uint32_t event_requested;
    uint32_t legacy;
} hs_common_virtio_scsi_ctrl_view_t;

typedef struct hs_common_virtio_scsi_backend
{
    void *usr;
    const hs_common_virtio_scsi_backend_config_t *config;
    hs_common_virtio_scsi_backend_status_t (*submit)(void *usr,
            hs_common_virtio_scsi_t *dev,
            const hs_common_virtio_scsi_req_view_t *req_view,
            uint64_t token, void *ctx);
    hs_common_virtio_scsi_backend_status_t (*tmf)(void *usr,
            hs_common_virtio_scsi_t *dev,
            const hs_common_virtio_scsi_ctrl_view_t *ctrl_view,
            uint64_t token, void *ctx, uint8_t *response);
    hs_common_virtio_scsi_backend_status_t (*an)(void *usr,
            hs_common_virtio_scsi_t *dev,
            const hs_common_virtio_scsi_ctrl_view_t *ctrl_view,
            uint64_t token, void *ctx, uint32_t *event_actual, uint8_t *response);
    bool (*lun_info)(void *usr, const uint8_t lun[8],
                     hs_common_virtio_scsi_lun_info_t *info);
    void (*cancel)(void *usr, hs_common_virtio_scsi_t *dev, uint64_t token, void *ctx);
    void (*reset)(void *usr, hs_common_virtio_scsi_t *dev);
    void (*poll)(void *usr, hs_common_virtio_scsi_t *dev);
    void (*deinit)(void *usr);
} hs_common_virtio_scsi_backend_t;

#define VIRTIO_SCSI_SLOT_IDLE 0u
#define VIRTIO_SCSI_SLOT_ACTIVE 1u

typedef struct hs_common_virtio_scsi_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t state;
    uint32_t queue_index;
    uint32_t pool_index;
    uint32_t order;
    uint32_t legacy;
    uint32_t is_ctrl;
    uint32_t ctrl_type;
    uint32_t ctrl_subtype;
    uint32_t event_requested;
    uint32_t event_actual;
    uint32_t ctrl_response;
    uint32_t cdb_size;
    uint32_t sense_size;
    uint32_t readable_len;
    uint32_t writable_len;
    uint32_t pi_bytesout;
    uint32_t pi_bytesin;
    uint32_t dataout_len;
    uint32_t datain_len;
    uint32_t dataout_offset;
    uint32_t datain_offset;
    uint32_t need;
    uint8_t lun[8];
    uint64_t id;
    uint8_t task_attr;
    uint8_t prio;
    uint8_t crn;
    uint32_t done;
    uint32_t has_result;
    uint32_t tmf_canceled;
    hs_common_virtio_scsi_cmd_result_t result;
} hs_common_virtio_scsi_slot_t;

typedef struct hs_common_virtio_scsi_event
{
    uint32_t event;
    uint8_t lun[8];
    uint32_t reason;
} hs_common_virtio_scsi_event_t;

typedef struct hs_common_virtio_scsi_subscription
{
    uint8_t lun[8];
    uint32_t mask;
    uint32_t valid;
} hs_common_virtio_scsi_subscription_t;

typedef struct hs_common_virtio_scsi_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_scsi_backend_t *backend;
    hs_common_virtio_scsi_backend_t backend_copy;
    hs_common_virtio_scsi_backend_config_t config;
    hs_common_virtio_scsi_slot_t ctrl_slots[HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS];
    hs_common_virtio_scsi_slot_t req_slots[HS_COMMON_VIRTIO_SCSI_MAX_QUEUES]
            [HS_COMMON_VIRTIO_SCSI_REQ_SLOTS];
    uint64_t next_token;
    uint32_t next_order;
    uint32_t sense_size;
    uint32_t cdb_size;
    hs_common_virtio_scsi_event_t pending_events[HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS];
    uint32_t pending_event_count;
    hs_common_virtio_scsi_subscription_t
            subscriptions[HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS];
    struct
    {
        uint32_t events_dropped : 1;
        uint32_t reserved_flags : 31;
    } flags;
} hs_common_virtio_scsi_t;

typedef struct hs_common_virtio_scsi_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_scsi_runtime_t;

size_t hs_common_virtio_scsi_get_size(void);
hs_common_virtio_error_t hs_common_virtio_scsi_init(hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_backend_t *backend,
        const hs_common_virtio_scsi_runtime_t *runtime);
void hs_common_virtio_scsi_deinit(hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t hs_common_virtio_scsi_loop(hs_common_virtio_scsi_t *dev);

bool hs_common_virtio_scsi_event_inject(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason);
bool hs_common_virtio_scsi_event_inject_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason);

bool hs_common_virtio_scsi_req_read_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_read_cdb_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len);
bool hs_common_virtio_scsi_req_read_dataout_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_datain_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_sense_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_pi_in_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_read(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_read_cdb(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len);
bool hs_common_virtio_scsi_req_read_dataout(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_datain(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_sense(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
bool hs_common_virtio_scsi_req_write_pi_in(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
void hs_common_virtio_scsi_req_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result);
void hs_common_virtio_scsi_ctrl_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual);
void hs_common_virtio_scsi_req_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result);
void hs_common_virtio_scsi_ctrl_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
