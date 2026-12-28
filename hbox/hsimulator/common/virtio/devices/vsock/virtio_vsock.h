/***************************************************************
 * Name:      virtio_vsock.h
 * Purpose:   声明virtio-vsock设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_VSOCK_H__
#define __HS_COMMON_VIRTIO_DEVICE_VSOCK_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_VSOCK_MAX_CONNS
#define HS_COMMON_VIRTIO_VSOCK_MAX_CONNS 16u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE
#define HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE 8u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE
#define HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT
#define HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT 16u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_TX_CHUNK
#define HS_COMMON_VIRTIO_VSOCK_TX_CHUNK 1024u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC
#define HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC 65536u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US
#define HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US 5000000u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US
#define HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US 5000000u
#endif
#ifndef HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS
#define HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS 8u
#endif

#define HS_COMMON_VIRTIO_VSOCK_ROLE_RX 1u
#define HS_COMMON_VIRTIO_VSOCK_ROLE_TX 2u
#define HS_COMMON_VIRTIO_VSOCK_ROLE_EVENT 3u

#define HS_COMMON_VIRTIO_VSOCK_F_STREAM 0u
#define HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET 1u
#define HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM 2u

#define HS_COMMON_VIRTIO_VSOCK_CAP_STREAM (1u << 0)
#define HS_COMMON_VIRTIO_VSOCK_CAP_SEQPACKET (1u << 1)

#define HS_COMMON_VIRTIO_VSOCK_OP_INVALID 0u
#define HS_COMMON_VIRTIO_VSOCK_OP_REQUEST 1u
#define HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE 2u
#define HS_COMMON_VIRTIO_VSOCK_OP_RST 3u
#define HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN 4u
#define HS_COMMON_VIRTIO_VSOCK_OP_RW 5u
#define HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE 6u
#define HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST 7u
#define HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM 1u
#define HS_COMMON_VIRTIO_VSOCK_TYPE_SEQPACKET 2u
#define HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_F_RECEIVE 0u
#define HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_F_SEND 1u
#define HS_COMMON_VIRTIO_VSOCK_SEQ_EOM (1u << 0)
#define HS_COMMON_VIRTIO_VSOCK_SEQ_EOR (1u << 1)
#define HS_COMMON_VIRTIO_VSOCK_EVENT_TRANSPORT_RESET 0u

#define HS_COMMON_VIRTIO_VSOCK_HDR_SIZE 44u

typedef enum
{
    HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED = 0,
    HS_COMMON_VIRTIO_VSOCK_RES_REJECTED = 1,
    HS_COMMON_VIRTIO_VSOCK_RES_PENDING = 2,
    HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL = 3,
    HS_COMMON_VIRTIO_VSOCK_RES_BLOCKED = 4,
    HS_COMMON_VIRTIO_VSOCK_RES_DROPPED = 5
} hs_common_virtio_vsock_res_t;

typedef struct hs_common_virtio_vsock_t hs_common_virtio_vsock_t;

typedef struct hs_common_virtio_vsock_params
{
    uint64_t guest_cid;
    uint32_t features;
    uint32_t max_conns;
    uint32_t buf_alloc;
} hs_common_virtio_vsock_params_t;

typedef struct hs_common_virtio_vsock_connect_req
{
    uint64_t src_cid, dst_cid;
    uint32_t src_port, dst_port;
    uint16_t type;
    uint32_t reserved;
} hs_common_virtio_vsock_connect_req_t;

typedef struct hs_common_virtio_vsock_completion
{
    uint64_t token;
    void *ctx;
    uint32_t op;
    uint32_t status;
    uint32_t consumed;
    uint32_t reserved;
} hs_common_virtio_vsock_completion_t;

typedef struct hs_common_virtio_vsock_backend
{
    void *usr;
    uint32_t caps;
    hs_common_virtio_vsock_params_t params;
    hs_common_virtio_vsock_res_t (*request_connect)(hs_common_virtio_vsock_t *dev,
            const hs_common_virtio_vsock_connect_req_t *req,
            uint64_t token, void *ctx, uint32_t *backend_id);
    hs_common_virtio_vsock_res_t (*tx_data)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
            const uint8_t *data, size_t len, uint32_t flags,
            uint64_t token, void *ctx, size_t *consumed);
    void (*cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx);
    bool (*poll_completion)(hs_common_virtio_vsock_t *dev, hs_common_virtio_vsock_completion_t *out);
    void (*connected)(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
    void (*shutdown)(hs_common_virtio_vsock_t *dev, uint32_t backend_id, uint32_t flags_mask);
    void (*peer_rst)(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
    void (*credit_changed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
            uint32_t peer_buf_alloc, uint32_t peer_fwd_cnt);
    void (*closed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
    int (*rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id, const uint8_t **data,
            size_t *len, uint32_t *flags);
    void (*rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id, size_t consumed);
    uint64_t (*time_us)(hs_common_virtio_vsock_t *dev);
    void (*queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index);
    void (*stop)(hs_common_virtio_vsock_t *dev);
    void (*reset)(hs_common_virtio_vsock_t *dev);
} hs_common_virtio_vsock_backend_t;

#define HS_COMMON_VIRTIO_VSOCK_CONN_FREE 0u
#define HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING 1u
#define HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED 2u
#define HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING 3u
#define HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED 4u
#define HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING 5u

typedef struct hs_common_virtio_vsock_conn
{
    uint32_t state;
    uint64_t remote_cid;
    uint32_t remote_port;
    uint32_t guest_port;
    uint16_t type;
    uint16_t pending_rx_flags;
    uint32_t generation;
    uint32_t backend_id;
    uint32_t dev_buf_alloc, dev_fwd_cnt;
    uint32_t guest_buf_alloc, guest_fwd_cnt;
    uint32_t dev_tx_cnt, guest_tx_cnt;
    uint32_t guest_shutdown_flags, dev_shutdown_flags;
    uint64_t connect_start_us, closing_start_us;
    uint32_t connect_loop_count, closing_loop_count;
    uint32_t credit_update_pending : 1;
    uint32_t credit_request_pending : 1;
    uint32_t credit_waiting : 1;
    uint32_t rx_pending : 1;
    uint32_t tx_writable : 1;
    uint32_t peer_rst_notified : 1;
    uint32_t closed_notified : 1;
    uint32_t connected_notified : 1;
    uint32_t rst_pending : 1;
    uint32_t shutdown_pending : 1;
    uint32_t pend_rx_event : 1;
    uint32_t pend_tx_writable_event : 1;
    uint32_t pend_shutdown_valid : 1;
    uint32_t pend_reset_valid : 1;
    uint32_t pend_credit_update : 1;
    uint32_t canceled : 1;
    uint32_t closing_start_valid : 1;
    uint32_t reserved_flags : 15;
    uint32_t pend_shutdown_flags;
} hs_common_virtio_vsock_conn_t;

typedef struct hs_common_virtio_vsock_ctrl_out
{
    uint64_t src_cid, dst_cid;
    uint32_t src_port, dst_port;
    uint16_t len;
    uint16_t type;
    uint16_t op;
    uint32_t flags;
    int32_t conn_slot;
    uint32_t conn_generation;
    uint32_t use_conn : 1;
    uint32_t fill_credit : 1;
    uint32_t release_on_send : 1;
    uint32_t reserved_bits : 29;
} hs_common_virtio_vsock_ctrl_out_t;

#define VIRTIO_VSOCK_TX_SLOT_IDLE 0u
#define VIRTIO_VSOCK_TX_SLOT_NEW 1u
#define VIRTIO_VSOCK_TX_SLOT_WAIT_REQ 2u
#define VIRTIO_VSOCK_TX_SLOT_REQ_RESULT 3u
#define VIRTIO_VSOCK_TX_SLOT_WAIT_TX 4u
#define VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE 5u
#define VIRTIO_VSOCK_TX_SLOT_COMPLETE 6u

typedef struct hs_common_virtio_vsock_tx_slot
{
    hs_common_virtio_chain_t chain;
    hs_common_virtio_vsock_t *dev;
    uint32_t state;
    uint64_t token;
    uint32_t generation;
    uint16_t type, op;
    uint32_t len;
    uint32_t flags;
    uint64_t src_cid, dst_cid;
    uint32_t src_port, dst_port;
    uint32_t buf_alloc, fwd_cnt;
    uint32_t payload_offset;
    uint32_t chunk_len;
    uint32_t conn_slot;
    uint32_t conn_generation;
    uint32_t backend_id;
    size_t tx_consumed;
    uint32_t req_status;
    uint32_t canceled : 1;
    uint32_t reserved_bits : 31;
} hs_common_virtio_vsock_tx_slot_t;

struct hs_common_virtio_vsock_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_vsock_backend_t *backend;
    hs_common_virtio_vsock_backend_t backend_copy;
    hs_common_virtio_vsock_params_t params;
    uint64_t guest_cid;
    uint32_t buf_alloc;
    uint32_t max_conns;
    hs_common_virtio_vsock_conn_t conns[HS_COMMON_VIRTIO_VSOCK_MAX_CONNS];
    hs_common_virtio_vsock_ctrl_out_t ctrl_out[HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT];
    uint32_t ctrl_head, ctrl_count;
    hs_common_virtio_chain_t rx_pool[HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE];
    uint32_t rx_count;
    hs_common_virtio_chain_t event_pool[HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE];
    uint32_t event_count;
    hs_common_virtio_vsock_tx_slot_t tx_pool[HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE];
    uint32_t tx_head, tx_tail, tx_count;
    uint8_t tx_chunk[HS_COMMON_VIRTIO_VSOCK_TX_CHUNK];
    uint64_t next_token;
    uint32_t next_generation;
    uint32_t next_backend_id;
    uint32_t transport_reset_pending : 1;
    uint32_t pending_cid_set_valid : 1;
    uint32_t pending_transport_reset_valid : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t suspend_failed : 1;
    uint32_t reserved_runtime : 27;
    uint64_t pending_cid_set_value;
    uint64_t pending_transport_reset_cid;
};

typedef struct hs_common_virtio_vsock_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_vsock_runtime_t;


void hs_common_virtio_vsock_params_init(hs_common_virtio_vsock_params_t *params);
void hs_common_virtio_vsock_params_set_cid(hs_common_virtio_vsock_params_t *params,
        uint64_t guest_cid);
uint64_t hs_common_virtio_vsock_params_get_cid(
        const hs_common_virtio_vsock_params_t *params);
void hs_common_virtio_vsock_params_set_features(hs_common_virtio_vsock_params_t *params,
        uint32_t features);
uint32_t hs_common_virtio_vsock_params_get_features(
        const hs_common_virtio_vsock_params_t *params);
void hs_common_virtio_vsock_params_set_limits(hs_common_virtio_vsock_params_t *params,
        uint32_t max_conns, uint32_t buf_alloc);
void hs_common_virtio_vsock_params_get_limits(const hs_common_virtio_vsock_params_t *params,
        uint32_t *max_conns, uint32_t *buf_alloc);

void hs_common_virtio_vsock_connect_req_init(hs_common_virtio_vsock_connect_req_t *req);
void hs_common_virtio_vsock_connect_req_set_source(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t src_cid, uint32_t src_port);
void hs_common_virtio_vsock_connect_req_get_source(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *src_cid, uint32_t *src_port);
void hs_common_virtio_vsock_connect_req_set_destination(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t dst_cid, uint32_t dst_port);
void hs_common_virtio_vsock_connect_req_get_destination(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *dst_cid, uint32_t *dst_port);
void hs_common_virtio_vsock_connect_req_set_type(hs_common_virtio_vsock_connect_req_t *req,
        uint16_t type);
uint16_t hs_common_virtio_vsock_connect_req_get_type(
        const hs_common_virtio_vsock_connect_req_t *req);

void hs_common_virtio_vsock_completion_init(hs_common_virtio_vsock_completion_t *completion);
void hs_common_virtio_vsock_completion_set_token(
        hs_common_virtio_vsock_completion_t *completion, uint64_t token, void *ctx);
void hs_common_virtio_vsock_completion_get_token(
        const hs_common_virtio_vsock_completion_t *completion, uint64_t *token, void **ctx);
void hs_common_virtio_vsock_completion_set_result(
        hs_common_virtio_vsock_completion_t *completion, uint32_t op, uint32_t status,
        uint32_t consumed);
void hs_common_virtio_vsock_completion_get_result(
        const hs_common_virtio_vsock_completion_t *completion, uint32_t *op, uint32_t *status,
        uint32_t *consumed);

void hs_common_virtio_vsock_backend_init(hs_common_virtio_vsock_backend_t *backend);
void hs_common_virtio_vsock_backend_set_usr(hs_common_virtio_vsock_backend_t *backend,
        void *usr);
void *hs_common_virtio_vsock_backend_get_usr(const hs_common_virtio_vsock_backend_t *backend);
void hs_common_virtio_vsock_backend_set_caps(hs_common_virtio_vsock_backend_t *backend,
        uint32_t caps);
uint32_t hs_common_virtio_vsock_backend_get_caps(
        const hs_common_virtio_vsock_backend_t *backend);
void hs_common_virtio_vsock_backend_set_params(hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_params_t *params);
void hs_common_virtio_vsock_backend_get_params(const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_params_t *params);
void hs_common_virtio_vsock_backend_set_connection_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (*request_connect)(hs_common_virtio_vsock_t *dev,
                const hs_common_virtio_vsock_connect_req_t *req,
                uint64_t token, void *ctx, uint32_t *backend_id),
        void (*connected)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (*shutdown)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t flags_mask),
        void (*peer_rst)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (*credit_changed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t peer_buf_alloc, uint32_t peer_fwd_cnt),
        void (*closed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id));
void hs_common_virtio_vsock_backend_get_connection_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (**request_connect)(hs_common_virtio_vsock_t *dev,
                const hs_common_virtio_vsock_connect_req_t *req,
                uint64_t token, void *ctx, uint32_t *backend_id),
        void (**connected)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (**shutdown)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t flags_mask),
        void (**peer_rst)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (**credit_changed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t peer_buf_alloc, uint32_t peer_fwd_cnt),
        void (**closed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id));
void hs_common_virtio_vsock_backend_set_tx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (*tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (*cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_vsock_backend_get_tx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (**tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (**cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_vsock_backend_set_rx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (*rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed));
void hs_common_virtio_vsock_backend_get_rx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (**rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed));
void hs_common_virtio_vsock_backend_set_completion_callback(
        hs_common_virtio_vsock_backend_t *backend,
        bool (*poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out));
void hs_common_virtio_vsock_backend_get_completion_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        bool (**poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out));
void hs_common_virtio_vsock_backend_set_time_callback(
        hs_common_virtio_vsock_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_vsock_t *dev));
void hs_common_virtio_vsock_backend_get_time_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_vsock_t *dev));
void hs_common_virtio_vsock_backend_set_lifecycle_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (*stop)(hs_common_virtio_vsock_t *dev),
        void (*reset)(hs_common_virtio_vsock_t *dev));
void hs_common_virtio_vsock_backend_get_lifecycle_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (**stop)(hs_common_virtio_vsock_t *dev),
        void (**reset)(hs_common_virtio_vsock_t *dev));

void hs_common_virtio_vsock_ctrl_out_init(hs_common_virtio_vsock_ctrl_out_t *ctrl);
void hs_common_virtio_vsock_ctrl_out_set_address(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port);
void hs_common_virtio_vsock_ctrl_out_get_address(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t *src_cid, uint64_t *dst_cid, uint32_t *src_port, uint32_t *dst_port);
void hs_common_virtio_vsock_ctrl_out_set_packet(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t len, uint16_t type, uint16_t op, uint32_t flags);
void hs_common_virtio_vsock_ctrl_out_get_packet(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t *len, uint16_t *type, uint16_t *op, uint32_t *flags);
void hs_common_virtio_vsock_ctrl_out_set_conn(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t conn_slot, uint32_t conn_generation);
void hs_common_virtio_vsock_ctrl_out_get_conn(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t *conn_slot, uint32_t *conn_generation);
void hs_common_virtio_vsock_ctrl_out_set_flags(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool use_conn, bool fill_credit, bool release_on_send);
void hs_common_virtio_vsock_ctrl_out_get_flags(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool *use_conn, bool *fill_credit, bool *release_on_send);

void hs_common_virtio_vsock_runtime_init(hs_common_virtio_vsock_runtime_t *runtime);
void hs_common_virtio_vsock_runtime_set_io(hs_common_virtio_vsock_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_vsock_runtime_set_transport_version(
        hs_common_virtio_vsock_runtime_t *runtime, uint32_t version);
void hs_common_virtio_vsock_runtime_get_io(const hs_common_virtio_vsock_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
uint32_t hs_common_virtio_vsock_runtime_get_transport_version(
        const hs_common_virtio_vsock_runtime_t *runtime);

size_t hs_common_virtio_vsock_get_size(void);
hs_common_virtio_error_t hs_common_virtio_vsock_init(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_runtime_t *runtime);
void hs_common_virtio_vsock_deinit(hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t hs_common_virtio_vsock_loop(hs_common_virtio_vsock_t *dev);

bool hs_common_virtio_vsock_host_connect(hs_common_virtio_vsock_t *dev,
        uint64_t remote_cid, uint32_t remote_port, uint32_t guest_port,
        uint16_t type, uint32_t *backend_id);
void hs_common_virtio_vsock_rx_event(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
void hs_common_virtio_vsock_tx_writable(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
bool hs_common_virtio_vsock_shutdown_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id, uint32_t flags_mask);
bool hs_common_virtio_vsock_reset_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id);
void hs_common_virtio_vsock_credit_update_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id);
bool hs_common_virtio_vsock_transport_reset_event(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid);
bool hs_common_virtio_vsock_cid_set(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_VSOCK_H__
