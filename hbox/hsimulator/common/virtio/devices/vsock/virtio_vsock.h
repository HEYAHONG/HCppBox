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


/** \brief 初始化virtio-vsock后端参数为默认值（guest_cid=3、默认连接数与缓冲容量）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_params_init(hs_common_virtio_vsock_params_t *params);
/** \brief 设置virtio-vsock参数中的客户机CID
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param guest_cid 客户机CID，需为合法非保留CID（由init校验）
 */
void hs_common_virtio_vsock_params_set_cid(hs_common_virtio_vsock_params_t *params,
        uint64_t guest_cid);
/** \brief 读取virtio-vsock参数中的客户机CID
 *
 * \param params 输入参数指针，可为NULL
 * \return 客户机CID；params为NULL时返回0
 */
uint64_t hs_common_virtio_vsock_params_get_cid(
        const hs_common_virtio_vsock_params_t *params);
/** \brief 设置virtio-vsock参数中请求的特性位图
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param features 请求特性位图（HS_COMMON_VIRTIO_VSOCK_F_*）
 */
void hs_common_virtio_vsock_params_set_features(hs_common_virtio_vsock_params_t *params,
        uint32_t features);
/** \brief 读取virtio-vsock参数中请求的特性位图
 *
 * \param params 输入参数指针，可为NULL
 * \return 请求特性位图；params为NULL时返回0
 */
uint32_t hs_common_virtio_vsock_params_get_features(
        const hs_common_virtio_vsock_params_t *params);
/** \brief 设置virtio-vsock参数中的连接数上限与流控缓冲容量
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param max_conns 最大连接数，0表示使用默认值
 * \param buf_alloc 流控接收缓冲容量（字节），0表示使用默认值
 */
void hs_common_virtio_vsock_params_set_limits(hs_common_virtio_vsock_params_t *params,
        uint32_t max_conns, uint32_t buf_alloc);
/** \brief 读取virtio-vsock参数中的连接数上限与流控缓冲容量
 *
 * \param params 输入参数指针，可为NULL；为NULL时读取结果为0
 * \param max_conns 输出最大连接数指针，可为NULL
 * \param buf_alloc 输出流控接收缓冲容量（字节）指针，可为NULL
 */
void hs_common_virtio_vsock_params_get_limits(const hs_common_virtio_vsock_params_t *params,
        uint32_t *max_conns, uint32_t *buf_alloc);

/** \brief 初始化virtio-vsock连接请求为全零
 *
 * \param req 连接请求指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_connect_req_init(hs_common_virtio_vsock_connect_req_t *req);
/** \brief 设置连接请求中的源地址
 *
 * \param req 连接请求指针，可为NULL；为NULL时不做任何操作
 * \param src_cid 源客户机CID
 * \param src_port 源端口号
 */
void hs_common_virtio_vsock_connect_req_set_source(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t src_cid, uint32_t src_port);
/** \brief 读取连接请求中的源地址
 *
 * \param req 输入连接请求指针，可为NULL；为NULL时读取结果为0
 * \param src_cid 输出源客户机CID指针，可为NULL
 * \param src_port 输出源端口号指针，可为NULL
 */
void hs_common_virtio_vsock_connect_req_get_source(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *src_cid, uint32_t *src_port);
/** \brief 设置连接请求中的目标地址
 *
 * \param req 连接请求指针，可为NULL；为NULL时不做任何操作
 * \param dst_cid 目标客户机CID
 * \param dst_port 目标端口号
 */
void hs_common_virtio_vsock_connect_req_set_destination(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t dst_cid, uint32_t dst_port);
/** \brief 读取连接请求中的目标地址
 *
 * \param req 输入连接请求指针，可为NULL；为NULL时读取结果为0
 * \param dst_cid 输出目标客户机CID指针，可为NULL
 * \param dst_port 输出目标端口号指针，可为NULL
 */
void hs_common_virtio_vsock_connect_req_get_destination(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *dst_cid, uint32_t *dst_port);
/** \brief 设置连接请求中的连接类型
 *
 * \param req 连接请求指针，可为NULL；为NULL时不做任何操作
 * \param type 连接类型（HS_COMMON_VIRTIO_VSOCK_TYPE_*）
 */
void hs_common_virtio_vsock_connect_req_set_type(hs_common_virtio_vsock_connect_req_t *req,
        uint16_t type);
/** \brief 读取连接请求中的连接类型
 *
 * \param req 输入连接请求指针，可为NULL
 * \return 连接类型；req为NULL时返回0
 */
uint16_t hs_common_virtio_vsock_connect_req_get_type(
        const hs_common_virtio_vsock_connect_req_t *req);

/** \brief 初始化virtio-vsock异步完成项为全零
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_completion_init(hs_common_virtio_vsock_completion_t *completion);
/** \brief 设置virtio-vsock异步完成项的事务令牌与上下文
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 * \param token 异步事务令牌，与请求时下发的token按值匹配
 * \param ctx 后端私有上下文指针，随完成项原样回传，可为NULL
 */
void hs_common_virtio_vsock_completion_set_token(
        hs_common_virtio_vsock_completion_t *completion, uint64_t token, void *ctx);
/** \brief 读取virtio-vsock异步完成项的事务令牌与上下文
 *
 * \param completion 输入完成项指针，可为NULL；为NULL时读取结果为0/NULL
 * \param token 输出事务令牌指针，可为NULL
 * \param ctx 输出上下文指针指针，可为NULL
 */
void hs_common_virtio_vsock_completion_get_token(
        const hs_common_virtio_vsock_completion_t *completion, uint64_t *token, void **ctx);
/** \brief 设置virtio-vsock异步完成项的操作结果
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 * \param op 完成操作类型（1=request_connect，2=tx_data）
 * \param status 完成状态（HS_COMMON_VIRTIO_VSOCK_RES_*）
 * \param consumed tx_data已接受字节数（request_connect为0）
 */
void hs_common_virtio_vsock_completion_set_result(
        hs_common_virtio_vsock_completion_t *completion, uint32_t op, uint32_t status,
        uint32_t consumed);
/** \brief 读取virtio-vsock异步完成项的操作结果
 *
 * \param completion 输入完成项指针，可为NULL；为NULL时读取结果为0
 * \param op 输出完成操作类型指针，可为NULL
 * \param status 输出完成状态指针，可为NULL
 * \param consumed 输出已接受字节数指针，可为NULL
 */
void hs_common_virtio_vsock_completion_get_result(
        const hs_common_virtio_vsock_completion_t *completion, uint32_t *op, uint32_t *status,
        uint32_t *consumed);

/** \brief 初始化virtio-vsock后端结构为默认值（清零、默认参数、回调为NULL）
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_backend_init(hs_common_virtio_vsock_backend_t *backend);
/** \brief 设置virtio-vsock后端用户私有指针
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param usr 用户私有指针，可为NULL
 */
void hs_common_virtio_vsock_backend_set_usr(hs_common_virtio_vsock_backend_t *backend,
        void *usr);
/** \brief 读取virtio-vsock后端用户私有指针
 *
 * \param backend 后端指针，可为NULL
 * \return 用户私有指针；backend为NULL时返回NULL
 */
void *hs_common_virtio_vsock_backend_get_usr(const hs_common_virtio_vsock_backend_t *backend);
/** \brief 设置virtio-vsock后端能力位图
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param caps 能力位图（HS_COMMON_VIRTIO_VSOCK_CAP_*）
 */
void hs_common_virtio_vsock_backend_set_caps(hs_common_virtio_vsock_backend_t *backend,
        uint32_t caps);
/** \brief 读取virtio-vsock后端能力位图
 *
 * \param backend 后端指针，可为NULL
 * \return 能力位图；backend为NULL时返回0
 */
uint32_t hs_common_virtio_vsock_backend_get_caps(
        const hs_common_virtio_vsock_backend_t *backend);
/** \brief 设置virtio-vsock后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param params 参数指针，可为NULL（重置为默认参数）
 */
void hs_common_virtio_vsock_backend_set_params(hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_params_t *params);
/** \brief 读取virtio-vsock后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时输出默认参数
 * \param params 输出参数指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_params(const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_params_t *params);
/** \brief 设置virtio-vsock后端连接事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param request_connect 连接请求回调指针，可为NULL；返回结果码，PENDING时以token/ctx等待完成，backend_id输出后端连接ID
 * \param connected 连接建立回调指针，可为NULL；backend_id为后端连接ID
 * \param shutdown 对端关闭事件回调指针，可为NULL；flags_mask为关闭方向掩码
 * \param peer_rst 对端复位事件回调指针，可为NULL；backend_id为后端连接ID
 * \param credit_changed 对端信用更新回调指针，可为NULL；包含对端buffer分配与已转发计数
 * \param closed 连接关闭回调指针，可为NULL；backend_id为后端连接ID
 */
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
/** \brief 读取virtio-vsock后端连接事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param request_connect 输出连接请求回调指针的指针，可为NULL
 * \param connected 输出连接建立回调指针的指针，可为NULL
 * \param shutdown 输出关闭事件回调指针的指针，可为NULL
 * \param peer_rst 输出对端复位回调指针的指针，可为NULL
 * \param credit_changed 输出信用更新回调指针的指针，可为NULL
 * \param closed 输出连接关闭回调指针的指针，可为NULL
 */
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
/** \brief 设置virtio-vsock后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param tx_data 发送数据回调指针，可为NULL；data/len为数据及字节数，flags为边界标志，token/ctx用于异步完成与取消，consumed输出已接受字节数
 * \param cancel 取消回调指针，可为NULL；按token/ctx取消未完成事务
 */
void hs_common_virtio_vsock_backend_set_tx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (*tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (*cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx));
/** \brief 读取virtio-vsock后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param tx_data 输出发送数据回调指针的指针，可为NULL
 * \param cancel 输出取消回调指针的指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_tx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (**tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (**cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx));
/** \brief 设置virtio-vsock后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param rx_poll 接收轮询回调指针，可为NULL；返回1有数据/0无数据/负数对端关闭，data/len/flags为输出
 * \param rx_consume 接收消费确认回调指针，可为NULL；consumed为已消费字节数
 */
void hs_common_virtio_vsock_backend_set_rx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (*rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed));
/** \brief 读取virtio-vsock后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param rx_poll 输出接收轮询回调指针的指针，可为NULL
 * \param rx_consume 输出接收消费回调指针的指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_rx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (**rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed));
/** \brief 设置virtio-vsock后端异步完成轮询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param poll_completion 完成轮询回调指针，可为NULL；返回true表示取出一个完成项并写入out，false表示无更多完成项
 */
void hs_common_virtio_vsock_backend_set_completion_callback(
        hs_common_virtio_vsock_backend_t *backend,
        bool (*poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out));
/** \brief 读取virtio-vsock后端异步完成轮询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时输出NULL
 * \param poll_completion 输出完成轮询回调指针的指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_completion_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        bool (**poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out));
/** \brief 设置virtio-vsock后端时间查询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param time_us 当前时间（微秒）回调指针，可为NULL
 */
void hs_common_virtio_vsock_backend_set_time_callback(
        hs_common_virtio_vsock_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_vsock_t *dev));
/** \brief 读取virtio-vsock后端时间查询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时输出NULL
 * \param time_us 输出时间回调指针的指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_time_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_vsock_t *dev));
/** \brief 设置virtio-vsock后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param queue_reset 队列复位回调指针，可为NULL；queue_index为队列索引
 * \param stop 停止回调指针，可为NULL；在deinit时调用
 * \param reset 设备复位回调指针，可为NULL；在复位或传输复位时调用
 */
void hs_common_virtio_vsock_backend_set_lifecycle_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (*stop)(hs_common_virtio_vsock_t *dev),
        void (*reset)(hs_common_virtio_vsock_t *dev));
/** \brief 读取virtio-vsock后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param queue_reset 输出队列复位回调指针的指针，可为NULL
 * \param stop 输出停止回调指针的指针，可为NULL
 * \param reset 输出设备复位回调指针的指针，可为NULL
 */
void hs_common_virtio_vsock_backend_get_lifecycle_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (**stop)(hs_common_virtio_vsock_t *dev),
        void (**reset)(hs_common_virtio_vsock_t *dev));

/** \brief 初始化virtio-vsock控制出站项（清零字段并将conn_slot置为-1）
 *
 * \param ctrl 控制出站项指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_ctrl_out_init(hs_common_virtio_vsock_ctrl_out_t *ctrl);
/** \brief 设置控制出站项的源/目标地址
 *
 * \param ctrl 控制出站项指针，可为NULL；为NULL时不做任何操作
 * \param src_cid 源客户机CID
 * \param dst_cid 目标客户机CID
 * \param src_port 源端口号
 * \param dst_port 目标端口号
 */
void hs_common_virtio_vsock_ctrl_out_set_address(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port);
/** \brief 读取控制出站项的源/目标地址
 *
 * \param ctrl 输入控制出站项指针，可为NULL；为NULL时读取结果为0
 * \param src_cid 输出源客户机CID指针，可为NULL
 * \param dst_cid 输出目标客户机CID指针，可为NULL
 * \param src_port 输出源端口号指针，可为NULL
 * \param dst_port 输出目标端口号指针，可为NULL
 */
void hs_common_virtio_vsock_ctrl_out_get_address(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t *src_cid, uint64_t *dst_cid, uint32_t *src_port, uint32_t *dst_port);
/** \brief 设置控制出站项的报文头部参数
 *
 * \param ctrl 控制出站项指针，可为NULL；为NULL时不做任何操作
 * \param len 报文长度（字节）
 * \param type 连接类型（HS_COMMON_VIRTIO_VSOCK_TYPE_*）
 * \param op 操作码（HS_COMMON_VIRTIO_VSOCK_OP_*）
 * \param flags 报文标志位
 */
void hs_common_virtio_vsock_ctrl_out_set_packet(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t len, uint16_t type, uint16_t op, uint32_t flags);
/** \brief 读取控制出站项的报文头部参数
 *
 * \param ctrl 输入控制出站项指针，可为NULL；为NULL时读取结果为0
 * \param len 输出报文长度（字节）指针，可为NULL
 * \param type 输出连接类型指针，可为NULL
 * \param op 输出操作码指针，可为NULL
 * \param flags 输出报文标志位指针，可为NULL
 */
void hs_common_virtio_vsock_ctrl_out_get_packet(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t *len, uint16_t *type, uint16_t *op, uint32_t *flags);
/** \brief 设置控制出站项关联的连接槽与代际号
 *
 * \param ctrl 控制出站项指针，可为NULL；为NULL时不做任何操作
 * \param conn_slot 连接槽索引，-1表示无关联连接
 * \param conn_generation 连接代际号
 */
void hs_common_virtio_vsock_ctrl_out_set_conn(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t conn_slot, uint32_t conn_generation);
/** \brief 读取控制出站项关联的连接槽与代际号
 *
 * \param ctrl 输入控制出站项指针，可为NULL；为NULL时读取结果为0
 * \param conn_slot 输出连接槽索引指针，可为NULL
 * \param conn_generation 输出连接代际号指针，可为NULL
 */
void hs_common_virtio_vsock_ctrl_out_get_conn(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t *conn_slot, uint32_t *conn_generation);
/** \brief 设置控制出站项的行为标志
 *
 * \param ctrl 控制出站项指针，可为NULL；为NULL时不做任何操作
 * \param use_conn 是否关联连接
 * \param fill_credit 发送时是否填充当前设备信用
 * \param release_on_send 发送成功后是否释放所关联连接
 */
void hs_common_virtio_vsock_ctrl_out_set_flags(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool use_conn, bool fill_credit, bool release_on_send);
/** \brief 读取控制出站项的行为标志
 *
 * \param ctrl 输入控制出站项指针，可为NULL；为NULL时读取结果为false
 * \param use_conn 输出是否关联连接指针，可为NULL
 * \param fill_credit 输出是否填充信用指针，可为NULL
 * \param release_on_send 输出是否发送后释放连接指针，可为NULL
 */
void hs_common_virtio_vsock_ctrl_out_get_flags(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool *use_conn, bool *fill_credit, bool *release_on_send);

/** \brief 初始化virtio-vsock运行时配置（清零并设置默认传输版本V3）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_runtime_init(hs_common_virtio_vsock_runtime_t *runtime);
/** \brief 设置virtio-vsock运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param mem 客户机内存访问配置指针，可为NULL（置空配置）
 * \param lock 锁回调配置指针，可为NULL（置空配置）
 * \param irq 中断回调，可为NULL
 * \param irq_usr 中断回调用户指针，可为NULL
 */
void hs_common_virtio_vsock_runtime_set_io(hs_common_virtio_vsock_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 设置virtio-vsock运行时传输版本（与I/O配置独立）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param version 传输版本（HS_COMMON_VIRTIO_MMIO_VERSION_x）
 */
void hs_common_virtio_vsock_runtime_set_transport_version(
        hs_common_virtio_vsock_runtime_t *runtime, uint32_t version);
/** \brief 读取virtio-vsock运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时输出空配置
 * \param mem 输出客户机内存访问配置指针，可为NULL
 * \param lock 输出锁回调配置指针，可为NULL
 * \param irq 输出中断回调指针，可为NULL
 * \param irq_usr 输出中断回调用户指针的指针，可为NULL
 */
void hs_common_virtio_vsock_runtime_get_io(const hs_common_virtio_vsock_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 读取virtio-vsock运行时传输版本
 *
 * \param runtime 运行时配置指针，可为NULL
 * \return 传输版本；runtime为NULL时返回0
 */
uint32_t hs_common_virtio_vsock_runtime_get_transport_version(
        const hs_common_virtio_vsock_runtime_t *runtime);

/** \brief 获取virtio-vsock设备结构大小
 *
 * \return virtio-vsock设备结构字节大小
 */
size_t hs_common_virtio_vsock_get_size(void);
/** \brief 初始化virtio-vsock设备
 *
 * \param dev 设备指针，不可为NULL；需由调用方提供足够存储空间
 * \param backend 后端配置指针，不可为NULL；设备内部复制其内容
 * \param runtime 运行时配置指针，不可为NULL；设备内部复制其内容
 * \return HS_COMMON_VIRTIO_OK表示成功；参数、CID、特性/能力或连接数等不合法时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_vsock_init(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_runtime_t *runtime);
/** \brief 反初始化virtio-vsock设备
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_vsock_deinit(hs_common_virtio_vsock_t *dev);
/** \brief 执行一次virtio-vsock设备循环处理
 *
 * \param dev 设备指针，不可为NULL
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或内部处理错误时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_vsock_loop(hs_common_virtio_vsock_t *dev);

/** \brief 发起主机到客户机的vsock连接请求
 *
 * \param dev 设备指针，可为NULL
 * \param remote_cid 主机侧目标CID（需高位为0且在2..0xFFFFFFFE范围内）
 * \param remote_port 主机侧目标端口号
 * \param guest_port 客户机侧源端口号
 * \param type 连接类型（HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM/SEQPACKET）
 * \param backend_id 输出分配的后端连接ID指针，可为NULL
 * \return 连接请求成功入队并分配连接槽时返回true；参数/类型/重复连接/资源不足或状态不允许时返回false
 */
bool hs_common_virtio_vsock_host_connect(hs_common_virtio_vsock_t *dev,
        uint64_t remote_cid, uint32_t remote_port, uint32_t guest_port,
        uint16_t type, uint32_t *backend_id);
/** \brief 通知指定连接后端有主机接收数据待轮询
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 * \param backend_id 后端连接ID
 */
void hs_common_virtio_vsock_rx_event(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
/** \brief 通知指定连接发送端可写
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 * \param backend_id 后端连接ID
 */
void hs_common_virtio_vsock_tx_writable(hs_common_virtio_vsock_t *dev, uint32_t backend_id);
/** \brief 报告指定连接的对端关闭事件
 *
 * \param dev 设备指针，可为NULL
 * \param backend_id 后端连接ID
 * \param flags_mask 关闭方向掩码（bit0=接收方向，bit1=发送方向）
 * \return 连接存在且处于可关闭状态并接受/缓存事件时返回true，否则返回false
 */
bool hs_common_virtio_vsock_shutdown_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id, uint32_t flags_mask);
/** \brief 报告指定连接的对端复位事件
 *
 * \param dev 设备指针，可为NULL
 * \param backend_id 后端连接ID
 * \return 连接存在且非FREE并接受/缓存复位事件时返回true，否则返回false
 */
bool hs_common_virtio_vsock_reset_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id);
/** \brief 通知指定连接有信用更新需要通知客户机
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 * \param backend_id 后端连接ID
 */
void hs_common_virtio_vsock_credit_update_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id);
/** \brief 处理传输复位事件：更新客户机CID、清理连接并缓存传输复位通知
 *
 * \param dev 设备指针，可为NULL
 * \param new_guest_cid 新的客户机CID（必须为合法非保留CID）
 * \return CID合法且事件被接受/缓存时返回true；参数非法或dev为NULL时返回false
 */
bool hs_common_virtio_vsock_transport_reset_event(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid);
/** \brief 更新设备客户机CID（仅更新配置并递增配置代际，不清理连接）
 *
 * \param dev 设备指针，可为NULL
 * \param new_guest_cid 新的客户机CID（必须为合法非保留CID）
 * \return CID合法且更新/缓存成功时返回true；参数非法或dev为NULL时返回false
 */
bool hs_common_virtio_vsock_cid_set(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_VSOCK_H__
