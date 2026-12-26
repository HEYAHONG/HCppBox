#ifndef __HS_VIRTIO_VSOCK_TEST_COMMON_H__
#define __HS_VIRTIO_VSOCK_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_VSOCK_TEST_DATA_ADDR 0x10000u
#define HS_VSOCK_TEST_RX_ADDR 0x14000u
#define HS_VSOCK_TEST_EVENT_ADDR 0x15000u
#define HS_VSOCK_TEST_CAP 4096u

typedef struct hs_vsock_test_comp
{
    uint64_t token;
    void *ctx;
    uint32_t op;
    uint32_t status;
    uint32_t consumed;
} hs_vsock_test_comp_t;

typedef struct hs_vsock_test_mock
{
    uint32_t req_calls;
    hs_common_virtio_vsock_connect_req_t last_req;
    uint64_t req_token;
    void *req_ctx;
    uint32_t *req_bid_ptr;
    uint32_t req_backend_id_value;
    uint32_t req_mode;
    uint32_t tx_calls;
    uint32_t tx_backend_id;
    uint64_t tx_token;
    void *tx_ctx;
    const uint8_t *tx_data_ptr;
    uint32_t tx_len;
    uint32_t tx_flags;
    uint8_t tx_captured[HS_VSOCK_TEST_CAP];
    uint32_t tx_captured_len;
    uint32_t tx_flags_log[16];
    uint32_t tx_flags_count;
    uint32_t tx_mode;
    uint32_t tx_partial_bytes;
    uint32_t cancel_calls;
    uint64_t last_cancel_token;
    void *last_cancel_ctx;
    hs_vsock_test_comp_t comps[16];
    uint32_t comp_count;
    uint32_t comp_index;
    uint32_t connected_calls;
    uint32_t last_connected_bid;
    uint32_t shutdown_calls;
    uint32_t last_shutdown_bid;
    uint32_t last_shutdown_flags;
    uint32_t peer_rst_calls;
    uint32_t last_peer_rst_bid;
    uint32_t credit_calls;
    uint32_t last_credit_bid;
    uint32_t last_credit_alloc;
    uint32_t last_credit_fwd;
    uint32_t closed_calls;
    uint32_t last_closed_bid;
    uint32_t rx_poll_calls;
    uint32_t rx_consume_calls;
    uint32_t rx_consume_total;
    int32_t rx_poll_result;
    uint8_t rx_data[16][HS_VSOCK_TEST_CAP];
    uint32_t rx_len[16];
    uint32_t rx_pos[16];
    uint32_t rx_flags[16];
    uint64_t time_now;
    uint32_t time_calls;
    uint32_t queue_reset_calls;
    uint32_t last_queue_reset;
    uint32_t stop_calls;
    uint32_t reset_calls;
} hs_vsock_test_mock_t;

static inline hs_common_virtio_vsock_res_t hs_vsock_mock_request_connect(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t token, void *ctx,
        uint32_t *backend_id)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->req_calls++;
    if(req != NULL) m->last_req = *req;
    m->req_token = token;
    m->req_ctx = ctx;
    m->req_bid_ptr = backend_id;
    if(m->req_mode == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED)
    {
        if(backend_id != NULL) *backend_id = m->req_backend_id_value;
    }
    return (hs_common_virtio_vsock_res_t)m->req_mode;
}

static inline hs_common_virtio_vsock_res_t hs_vsock_mock_tx_data(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
        uint64_t token, void *ctx, size_t *consumed)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->tx_calls++;
    m->tx_backend_id = backend_id;
    m->tx_len = (uint32_t)len;
    m->tx_flags = flags;
    m->tx_token = token;
    m->tx_ctx = ctx;
    m->tx_data_ptr = data;
    if(m->tx_flags_count < 16) m->tx_flags_log[m->tx_flags_count++] = flags;
    if(data != NULL && len > 0)
    {
        uint32_t copy = (uint32_t)len;
        if(m->tx_captured_len + copy <= sizeof(m->tx_captured))
        {
            memcpy(m->tx_captured + m->tx_captured_len, data, copy);
            m->tx_captured_len += copy;
        }
    }
    if(consumed != NULL)
    {
        if(m->tx_mode == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED)
        {
            *consumed = len;
        }
        else if(m->tx_mode == HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL)
        {
            size_t p = m->tx_partial_bytes < len ? m->tx_partial_bytes : len;
            *consumed = p;
        }
        else
        {
            *consumed = 0;
        }
    }
    return (hs_common_virtio_vsock_res_t)m->tx_mode;
}

static inline void hs_vsock_mock_cancel(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_cancel_token = token;
    m->last_cancel_ctx = ctx;
}

static inline bool hs_vsock_mock_poll_completion(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_completion_t *out)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    if(m->comp_index >= m->comp_count) return false;
    hs_vsock_test_comp_t *c = &m->comps[m->comp_index++];
    memset(out, 0, sizeof(*out));
    out->token = c->token;
    out->ctx = c->ctx;
    out->op = c->op;
    out->status = c->status;
    out->consumed = c->consumed;
    return true;
}

static inline void hs_vsock_mock_connected(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->connected_calls++;
    m->last_connected_bid = bid;
}

static inline void hs_vsock_mock_shutdown(hs_common_virtio_vsock_t *dev, uint32_t bid, uint32_t flags)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->shutdown_calls++;
    m->last_shutdown_bid = bid;
    m->last_shutdown_flags = flags;
}

static inline void hs_vsock_mock_peer_rst(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->peer_rst_calls++;
    m->last_peer_rst_bid = bid;
}

static inline void hs_vsock_mock_credit_changed(hs_common_virtio_vsock_t *dev, uint32_t bid,
        uint32_t alloc, uint32_t fwd)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->credit_calls++;
    m->last_credit_bid = bid;
    m->last_credit_alloc = alloc;
    m->last_credit_fwd = fwd;
}

static inline void hs_vsock_mock_closed(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->closed_calls++;
    m->last_closed_bid = bid;
}

static inline int hs_vsock_mock_rx_poll(hs_common_virtio_vsock_t *dev, uint32_t bid,
        const uint8_t **data, size_t *len, uint32_t *flags)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->rx_poll_calls++;
    if(m->rx_poll_result < 0) return (int)m->rx_poll_result;
    if(bid >= 16 || m->rx_pos[bid] >= m->rx_len[bid]) return 0;
    *data = m->rx_data[bid] + m->rx_pos[bid];
    *len = m->rx_len[bid] - m->rx_pos[bid];
    if(flags != NULL) *flags = m->rx_flags[bid];
    return 1;
}

static inline void hs_vsock_mock_rx_consume(hs_common_virtio_vsock_t *dev, uint32_t bid, size_t consumed)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->rx_consume_calls++;
    m->rx_consume_total += (uint32_t)consumed;
    if(bid < 16 && m->rx_pos[bid] + consumed <= m->rx_len[bid])
    {
        m->rx_pos[bid] += (uint32_t)consumed;
    }
}

static inline uint64_t hs_vsock_mock_time(hs_common_virtio_vsock_t *dev)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->time_calls++;
    return m->time_now;
}

static inline void hs_vsock_mock_queue_reset(hs_common_virtio_vsock_t *dev, uint16_t queue_index)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->queue_reset_calls++;
    m->last_queue_reset = queue_index;
}

static inline void hs_vsock_mock_stop(hs_common_virtio_vsock_t *dev)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->stop_calls++;
}

static inline void hs_vsock_mock_reset(hs_common_virtio_vsock_t *dev)
{
    hs_vsock_test_mock_t *m = (hs_vsock_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_vsock_test_backend_prepare(hs_vsock_test_mock_t *m,
        hs_common_virtio_vsock_backend_t *b, uint32_t features, uint32_t caps,
        uint64_t guest_cid, uint32_t buf_alloc)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->caps = caps;
    b->params.guest_cid = guest_cid;
    b->params.features = features;
    b->params.max_conns = 0;
    b->params.buf_alloc = buf_alloc;
    b->request_connect = hs_vsock_mock_request_connect;
    b->tx_data = hs_vsock_mock_tx_data;
    b->cancel = hs_vsock_mock_cancel;
    b->poll_completion = hs_vsock_mock_poll_completion;
    b->connected = hs_vsock_mock_connected;
    b->shutdown = hs_vsock_mock_shutdown;
    b->peer_rst = hs_vsock_mock_peer_rst;
    b->credit_changed = hs_vsock_mock_credit_changed;
    b->closed = hs_vsock_mock_closed;
    b->rx_poll = hs_vsock_mock_rx_poll;
    b->rx_consume = hs_vsock_mock_rx_consume;
    b->time_us = hs_vsock_mock_time;
    b->queue_reset = hs_vsock_mock_queue_reset;
    b->stop = hs_vsock_mock_stop;
    b->reset = hs_vsock_mock_reset;
    m->req_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    m->req_backend_id_value = 7;
    m->tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
}

static inline hs_common_virtio_error_t hs_vsock_test_init(hs_common_virtio_vsock_t *dev,
        hs_vt_env_t *env, hs_common_virtio_vsock_backend_t *backend, uint32_t version)
{
    hs_vt_env_init(env);
    hs_common_virtio_vsock_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_vsock_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_vsock_negotiate(hs_common_virtio_vsock_t *dev,
        std::initializer_list<uint32_t> bits)
{
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    return hs_vt_negotiate_modern(&dev->base, &guest);
}

static inline bool hs_vsock_setup_q(hs_common_virtio_vsock_t *dev, uint32_t qidx, uint32_t size)
{
    return hs_vt_q_setup_split(&dev->base, qidx, size) != NULL;
}

static inline void hs_vsock_publish(hs_common_virtio_vsock_t *dev, uint32_t qidx,
        uint32_t desc_idx, uint64_t addr, uint32_t len, bool write,
        uint16_t flags, uint16_t next)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    uint32_t size = (q != NULL && q->size > 0) ? q->size : 1u;
    hs_common_virtio_device_unlock(&dev->base);
    uint16_t cur = hs_virtio_test_mem_load_u16(mem, (uint64_t)hs_vt_q_base(qidx, 1) + 2u);
    hs_vt_split_desc(mem, hs_vt_q_base(qidx, 0), desc_idx, addr, len,
            (uint16_t)(flags | (write ? HS_COMMON_VIRTIO_DESC_F_WRITE : 0u)), next);
    hs_vt_split_publish(mem, hs_vt_q_base(qidx, 1), hs_vt_q_base(qidx, 2),
            cur % size, (uint16_t)desc_idx, (uint16_t)(cur + 1u));
}

static inline uint32_t hs_vsock_used_idx(hs_common_virtio_vsock_t *dev, uint32_t qidx)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    return hs_vt_split_used_idx(mem, hs_vt_q_base(qidx, 2));
}

static inline uint32_t hs_vsock_last_used_len(hs_common_virtio_vsock_t *dev, uint32_t qidx)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    uint32_t idx = hs_vsock_used_idx(dev, qidx);
    if(idx == 0) return 0;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    uint32_t size = (q != NULL && q->size > 0) ? q->size : 4u;
    hs_common_virtio_device_unlock(&dev->base);
    return hs_vt_split_used_len(mem, hs_vt_q_base(qidx, 2), (idx - 1u) % size);
}

static inline void hs_vsock_make_hdr(uint8_t hdr[44], uint64_t src_cid, uint64_t dst_cid,
        uint32_t src_port, uint32_t dst_port, uint32_t len, uint16_t type,
        uint16_t op, uint32_t flags, uint32_t buf_alloc, uint32_t fwd_cnt)
{
    memset(hdr, 0, 44);
    hs_common_virtio_encode_u64(hdr + 0, src_cid, false);
    hs_common_virtio_encode_u64(hdr + 8, dst_cid, false);
    hs_common_virtio_encode_u32(hdr + 16, src_port, false);
    hs_common_virtio_encode_u32(hdr + 20, dst_port, false);
    hs_common_virtio_encode_u32(hdr + 24, len, false);
    hs_common_virtio_encode_u16(hdr + 28, type, false);
    hs_common_virtio_encode_u16(hdr + 30, op, false);
    hs_common_virtio_encode_u32(hdr + 32, flags, false);
    hs_common_virtio_encode_u32(hdr + 36, buf_alloc, false);
    hs_common_virtio_encode_u32(hdr + 40, fwd_cnt, false);
}

static inline void hs_vsock_read_hdr(hs_virtio_test_mem_t *mem, uint64_t addr,
        uint64_t *src_cid, uint64_t *dst_cid, uint32_t *src_port, uint32_t *dst_port,
        uint32_t *len, uint16_t *type, uint16_t *op, uint32_t *flags,
        uint32_t *buf_alloc, uint32_t *fwd_cnt)
{
    uint8_t hdr[44];
    hs_virtio_test_mem_load_bytes(mem, addr, hdr, 44);
    if(src_cid) *src_cid = hs_common_virtio_decode_u64(hdr + 0, false);
    if(dst_cid) *dst_cid = hs_common_virtio_decode_u64(hdr + 8, false);
    if(src_port) *src_port = hs_common_virtio_decode_u32(hdr + 16, false);
    if(dst_port) *dst_port = hs_common_virtio_decode_u32(hdr + 20, false);
    if(len) *len = hs_common_virtio_decode_u32(hdr + 24, false);
    if(type) *type = hs_common_virtio_decode_u16(hdr + 28, false);
    if(op) *op = hs_common_virtio_decode_u16(hdr + 30, false);
    if(flags) *flags = hs_common_virtio_decode_u32(hdr + 32, false);
    if(buf_alloc) *buf_alloc = hs_common_virtio_decode_u32(hdr + 36, false);
    if(fwd_cnt) *fwd_cnt = hs_common_virtio_decode_u32(hdr + 40, false);
}

static inline void hs_vsock_publish_tx_packet(hs_common_virtio_vsock_t *dev,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port,
        uint32_t len, uint16_t type, uint16_t op, uint32_t flags,
        uint32_t buf_alloc, uint32_t fwd_cnt, const uint8_t *payload)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    uint8_t hdr[44];
    hs_vsock_make_hdr(hdr, src_cid, dst_cid, src_port, dst_port, len, type, op,
            flags, buf_alloc, fwd_cnt);
    hs_virtio_test_mem_store_bytes(mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    if(payload != NULL && len > 0)
    {
        hs_virtio_test_mem_store_bytes(mem, HS_VSOCK_TEST_DATA_ADDR + 44, payload, len);
    }
    hs_vsock_publish(dev, 1, 0, HS_VSOCK_TEST_DATA_ADDR, 44u + len, false, 0, 0);
    hs_vt_notify(&dev->base, 1);
}

static inline void hs_vsock_mock_add_comp(hs_vsock_test_mock_t *m, uint64_t token,
        void *ctx, uint32_t op, uint32_t status, uint32_t consumed)
{
    if(m->comp_count >= 16) return;
    hs_vsock_test_comp_t *c = &m->comps[m->comp_count++];
    c->token = token;
    c->ctx = ctx;
    c->op = op;
    c->status = status;
    c->consumed = consumed;
}

static inline void hs_vsock_mock_add_rx(hs_vsock_test_mock_t *m, uint32_t bid,
        const uint8_t *data, uint32_t len, uint32_t flags)
{
    if(bid >= 16) return;
    if(len > HS_VSOCK_TEST_CAP) len = HS_VSOCK_TEST_CAP;
    if(data != NULL && len > 0) memcpy(m->rx_data[bid], data, len);
    m->rx_len[bid] = len;
    m->rx_pos[bid] = 0;
    m->rx_flags[bid] = flags;
}


static inline bool hs_vsock_guest_connect(hs_common_virtio_vsock_t *dev,
        hs_vsock_test_mock_t *m, uint64_t remote_cid, uint32_t remote_port,
        uint32_t guest_port, uint16_t type, uint32_t backend_id)
{
    m->req_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    m->req_backend_id_value = backend_id;
    hs_vsock_publish_tx_packet(dev, dev->guest_cid, remote_cid, guest_port,
            remote_port, 0, type, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 65536, 0, NULL);
    hs_vsock_publish(dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&dev->base, 0);
    return hs_vt_loop(&dev->base) == HS_COMMON_VIRTIO_OK;
}

static inline void hs_vsock_publish_event_buf(hs_common_virtio_vsock_t *dev)
{
    hs_vsock_publish(dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&dev->base, 2);
}

static inline void hs_vsock_publish_rx_buf(hs_common_virtio_vsock_t *dev)
{
    hs_vsock_publish(dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&dev->base, 0);
}

#endif // __HS_VIRTIO_VSOCK_TEST_COMMON_H__
