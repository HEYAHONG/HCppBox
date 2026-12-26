#ifndef __HS_VIRTIO_FS_TEST_COMMON_H__
#define __HS_VIRTIO_FS_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_FS_TEST_NOTIFY_QUEUE 8u
#define HS_FS_TEST_PAYLOAD_MAX 256u
static uint32_t hs_fs_test_slot_seq[5];
static uint16_t hs_fs_test_avail_idx[5];

typedef struct hs_fs_test_notify_msg
{
    uint32_t code;
    uint32_t len;
    uint8_t payload[HS_FS_TEST_PAYLOAD_MAX];
} hs_fs_test_notify_msg_t;

typedef struct hs_fs_test_mock
{
    hs_common_virtio_fs_backend_config_t cfg;
    uint32_t submit_mode; /* 0 done, 1 pending, 2 error */
    int32_t sync_error;
    uint32_t sync_payload_len;
    uint8_t sync_payload[HS_FS_TEST_PAYLOAD_MAX];
    uint32_t sync_write_payload;
    uint32_t sync_no_reply;
    uint32_t pending_token_valid;
    uint64_t pending_token;
    void *pending_ctx;
    uint32_t pending_count;
    uint64_t pending_multi_token[32];
    void *pending_multi_ctx[32];
    uint32_t poll_ready;
    int32_t pending_error;
    uint32_t pending_payload_len;
    uint32_t pending_no_reply;
    uint32_t poll_write_payload;
    uint8_t pending_payload[HS_FS_TEST_PAYLOAD_MAX];
    uint32_t submit_calls;
    uint32_t history_count;
    uint32_t history_opcode[64];
    uint32_t cancel_calls;
    uint32_t session_reset_calls;
    uint32_t last_session_is_init;
    uint32_t last_session_big_endian;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint64_t last_token;
    void *last_ctx;
    hs_common_virtio_fs_req_view_t last_view;
    hs_fs_test_notify_msg_t notify_msgs[HS_FS_TEST_NOTIFY_QUEUE];
    uint32_t notify_head;
    uint32_t notify_tail;
    uint32_t notify_count;
    uint32_t notify_poll_calls;
    uint32_t notify_ack_calls;
    uint32_t notify_last_ack;
} hs_fs_test_mock_t;

static inline void hs_fs_test_clear_notify(hs_fs_test_mock_t *m)
{
    m->notify_head = 0;
    m->notify_tail = 0;
    m->notify_count = 0;
}

static inline void hs_fs_test_push_notify(hs_fs_test_mock_t *m, uint32_t code,
        const void *payload, uint32_t len)
{
    if(m->notify_count >= HS_FS_TEST_NOTIFY_QUEUE) return;
    hs_fs_test_notify_msg_t *msg = &m->notify_msgs[m->notify_tail];
    memset(msg, 0, sizeof(*msg));
    msg->code = code;
    msg->len = len > HS_FS_TEST_PAYLOAD_MAX ? HS_FS_TEST_PAYLOAD_MAX : len;
    if(payload != NULL && msg->len > 0) memcpy(msg->payload, payload, msg->len);
    m->notify_tail = (m->notify_tail + 1u) % HS_FS_TEST_NOTIFY_QUEUE;
    m->notify_count++;
}

static inline hs_common_virtio_fs_backend_status_t hs_fs_mock_submit(
        hs_common_virtio_fs_t *dev,
        const hs_common_virtio_fs_req_view_t *view, uint64_t token, void *ctx)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->submit_calls++;
    if(m->history_count < 64u)
    {
        m->history_opcode[m->history_count++] = view->opcode;
    }
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_view = *view;
    if(m->submit_mode == 1)
    {
        m->pending_token_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_FS_BACKEND_PENDING;
    }
    if(m->submit_mode == 3)
    {
        if(m->pending_count < 32u)
        {
            m->pending_multi_token[m->pending_count] = token;
            m->pending_multi_ctx[m->pending_count] = ctx;
            m->pending_count++;
        }
        m->pending_token_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_FS_BACKEND_PENDING;
    }
    if(m->submit_mode == 2)
    {
        return HS_COMMON_VIRTIO_FS_BACKEND_ERROR;
    }
    if(m->sync_write_payload && m->sync_payload_len > 0)
    {
        (void)hs_common_virtio_fs_req_write_payload_locked(dev, token, 0,
                m->sync_payload, m->sync_payload_len);
    }
    hs_common_virtio_fs_req_complete_locked(dev, token, ctx, m->sync_error,
            m->sync_payload_len, m->sync_no_reply != 0);
    return HS_COMMON_VIRTIO_FS_BACKEND_DONE;
}

static inline void hs_fs_mock_session_reset(hs_common_virtio_fs_t *dev,
        bool is_init, bool big_endian)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->session_reset_calls++;
    m->last_session_is_init = is_init ? 1u : 0u;
    m->last_session_big_endian = big_endian ? 1u : 0u;
    (void)dev;
}

static inline void hs_fs_mock_cancel(hs_common_virtio_fs_t *dev,
        uint64_t token, void *ctx)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->pending_token_valid = 0;
    (void)dev;
}

static inline bool hs_fs_mock_notify_poll(hs_common_virtio_fs_t *dev,
        uint32_t *code, const uint8_t **payload, uint32_t *payload_len)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->notify_poll_calls++;
    if(m->notify_count == 0)
    {
        return false;
    }
    hs_fs_test_notify_msg_t *msg = &m->notify_msgs[m->notify_head];
    *code = msg->code;
    *payload = msg->payload;
    *payload_len = msg->len;
    (void)dev;
    return true;
}

static inline void hs_fs_mock_notify_ack(hs_common_virtio_fs_t *dev,
        bool delivered)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->notify_ack_calls++;
    m->notify_last_ack = delivered ? 1u : 0u;
    if(m->notify_count > 0)
    {
        m->notify_head = (m->notify_head + 1u) % HS_FS_TEST_NOTIFY_QUEUE;
        m->notify_count--;
    }
    (void)dev;
}

static inline void hs_fs_mock_poll(hs_common_virtio_fs_t *dev)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    if(m->pending_token_valid && m->poll_ready)
    {
        if(m->submit_mode == 3)
        {
            uint32_t count = m->pending_count;
            m->pending_count = 0;
            m->pending_token_valid = 0;
            for(uint32_t i = 0; i < count; i++)
            {
                hs_common_virtio_fs_req_complete_locked(dev,
                        m->pending_multi_token[i], m->pending_multi_ctx[i],
                        m->pending_error, m->pending_payload_len,
                        m->pending_no_reply != 0);
            }
            return;
        }
        if(m->poll_write_payload && m->pending_payload_len > 0)
        {
            (void)hs_common_virtio_fs_req_write_payload_locked(dev,
                    m->pending_token, 0, m->pending_payload,
                    m->pending_payload_len);
        }
        m->pending_token_valid = 0;
        hs_common_virtio_fs_req_complete_locked(dev, m->pending_token,
                m->pending_ctx, m->pending_error, m->pending_payload_len,
                m->pending_no_reply != 0);
    }
}

static inline void hs_fs_mock_reset(hs_common_virtio_fs_t *dev)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
    hs_fs_test_clear_notify(m);
    (void)dev;
}

static inline void hs_fs_mock_deinit(hs_common_virtio_fs_t *dev)
{
    hs_fs_test_mock_t *m = (hs_fs_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline void hs_fs_default_config(hs_common_virtio_fs_backend_config_t *cfg,
        uint32_t num_queues, bool notify, uint32_t notify_buf_size)
{
    memset(cfg, 0, sizeof(*cfg));
    memcpy(cfg->tag, "virtiofs-test", 13);
    cfg->num_request_queues = num_queues;
    cfg->supports_notification = notify ? 1u : 0u;
    cfg->notify_buf_size = notify_buf_size;
}

static inline hs_common_virtio_error_t hs_fs_setup(
        hs_common_virtio_fs_t *dev, hs_vt_env_t *env, hs_fs_test_mock_t *mock,
        hs_common_virtio_fs_backend_t *backend, uint32_t version,
        const hs_common_virtio_fs_backend_config_t *cfg)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    if(cfg != NULL) mock->cfg = *cfg;
    else hs_fs_default_config(&mock->cfg, 2, true, 64);
    memset(backend, 0, sizeof(*backend));
    backend->usr = mock;
    backend->config = &mock->cfg;
    backend->submit = hs_fs_mock_submit;
    backend->session_reset = hs_fs_mock_session_reset;
    backend->cancel = hs_fs_mock_cancel;
    backend->notify_poll = hs_fs_mock_notify_poll;
    backend->notify_ack = hs_fs_mock_notify_ack;
    backend->poll = hs_fs_mock_poll;
    backend->reset = hs_fs_mock_reset;
    backend->deinit = hs_fs_mock_deinit;
    for(uint32_t i = 0; i < 5; i++)
    {
        hs_fs_test_slot_seq[i] = 0;
        hs_fs_test_avail_idx[i] = 0;
    }
    hs_common_virtio_fs_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_fs_init(dev, backend, &rt);
}

static inline void hs_fs_put_u32(uint8_t *p, uint32_t v, uint32_t big_endian)
{
    if(big_endian)
    {
        p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
        p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
    }
    else
    {
        p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
        p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
    }
}

static inline void hs_fs_put_u64(uint8_t *p, uint64_t v, uint32_t big_endian)
{
    if(big_endian)
    {
        hs_fs_put_u32(p, (uint32_t)(v >> 32), 1);
        hs_fs_put_u32(p + 4, (uint32_t)v, 1);
    }
    else
    {
        hs_fs_put_u32(p, (uint32_t)v, 0);
        hs_fs_put_u32(p + 4, (uint32_t)(v >> 32), 0);
    }
}

static inline uint32_t hs_fs_get_u32(const uint8_t *p, uint32_t big_endian)
{
    if(big_endian)
        return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
               ((uint32_t)p[2] << 8) | p[3];
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint64_t hs_fs_get_u64(const uint8_t *p, uint32_t big_endian)
{
    if(big_endian)
    {
        uint64_t hi = hs_fs_get_u32(p, 1);
        uint64_t lo = hs_fs_get_u32(p + 4, 1);
        return (hi << 32) | lo;
    }
    uint64_t lo = hs_fs_get_u32(p, 0);
    uint64_t hi = hs_fs_get_u32(p + 4, 0);
    return (hi << 32) | lo;
}

static inline void hs_fs_build_header(hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t big_endian, uint32_t opcode, uint64_t unique, uint32_t total_len)
{
    uint8_t hdr[40];
    memset(hdr, 0, sizeof(hdr));
    hs_fs_put_u32(hdr + 0, total_len, big_endian);
    hs_fs_put_u32(hdr + 4, opcode, big_endian);
    hs_fs_put_u64(hdr + 8, unique, big_endian);
    hs_fs_put_u64(hdr + 16, 7, big_endian);
    hs_fs_put_u32(hdr + 24, 1000, big_endian);
    hs_fs_put_u32(hdr + 28, 1000, big_endian);
    hs_fs_put_u32(hdr + 32, 123, big_endian);
    hs_virtio_test_mem_store_bytes(m, addr, hdr, sizeof(hdr));
}

static inline void hs_fs_publish_at(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint32_t slot, uint32_t desc_slot, uint16_t new_idx, uint64_t out_addr,
        uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    uint64_t desc = hs_vt_q_base(qidx, 0);
    uint32_t d = desc_slot * 2u;
    uint32_t di = d + 1u;
    uint16_t head = (uint16_t)d;
    if(out_len > 0 && in_len > 0)
    {
        hs_vt_split_desc(m, desc, d, out_addr, out_len,
                HS_COMMON_VIRTIO_DESC_F_NEXT, di);
        hs_vt_split_desc(m, desc, di, in_addr, in_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    else if(out_len > 0)
    {
        hs_vt_split_desc(m, desc, d, out_addr, out_len, 0, 0);
    }
    else if(in_len > 0)
    {
        hs_vt_split_desc(m, desc, d, in_addr, in_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    hs_vt_q_split_publish(m, qidx, slot, head, new_idx);
}

static inline void hs_fs_test_reset_pub(uint32_t qidx)
{
    if(qidx < 5u)
    {
        hs_fs_test_slot_seq[qidx] = 0;
        hs_fs_test_avail_idx[qidx] = 0;
    }
}
static inline void hs_fs_test_reset_pub_all(void)
{
    for(uint32_t i = 0; i < 5u; i++)
    {
        hs_fs_test_slot_seq[i] = 0;
        hs_fs_test_avail_idx[i] = 0;
    }
}

static inline void hs_fs_publish_next(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    uint32_t slot = hs_fs_test_slot_seq[qidx] % 8u;
    uint32_t desc_slot = hs_fs_test_slot_seq[qidx] % 8u;
    hs_fs_test_slot_seq[qidx]++;
    hs_fs_test_avail_idx[qidx]++;
    hs_fs_publish_at(m, qidx, slot, desc_slot, hs_fs_test_avail_idx[qidx],
            out_addr, out_len, in_addr, in_len);
}

static inline void hs_fs_submit(hs_common_virtio_fs_t *dev, hs_vt_env_t *env,
        uint32_t qidx, uint64_t out_addr, uint32_t out_len, uint64_t in_addr,
        uint32_t in_len)
{
    hs_fs_publish_next(&env->mem, qidx, out_addr, out_len, in_addr, in_len);
    hs_vt_notify(&dev->base, qidx);
    (void)hs_vt_loop(&dev->base);
}

static inline void hs_fs_parse_out(const hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t big_endian, uint32_t *len, int32_t *error, uint64_t *unique)
{
    const uint8_t *p = m->buf + addr;
    *len = hs_fs_get_u32(p, big_endian);
    *error = (int32_t)hs_fs_get_u32(p + 4, big_endian);
    *unique = hs_fs_get_u64(p + 8, big_endian);
}

static inline void hs_fs_send_init(hs_common_virtio_fs_t *dev, hs_vt_env_t *env,
        uint32_t qidx, uint32_t big_endian)
{
    hs_fs_build_header(&env->mem, 0x34000, big_endian,
            HS_COMMON_VIRTIO_FS_FUSE_INIT, 0x1111, 40);
    hs_fs_submit(dev, env, qidx, 0x34000, 40, 0x35000, 16);
}


static inline hs_common_virtio_error_t hs_fs_negotiate_split_all(
        hs_common_virtio_device_t *dev)
{
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(dev);
    hs_common_virtio_features_t guest;
    if(hf != NULL) guest = *hf;
    else hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_clear(&guest, HS_COMMON_VIRTIO_F_RING_PACKED);
    return hs_vt_negotiate_modern(dev, &guest);
}

#endif
