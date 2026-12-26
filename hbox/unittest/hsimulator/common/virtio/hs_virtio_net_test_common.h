#ifndef __HS_VIRTIO_NET_TEST_COMMON_H__
#define __HS_VIRTIO_NET_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_NET_TEST_CAPS_ALL (0x1ffULL)
#define HS_NET_TEST_TX_HDR_ADDR 0x10000u
#define HS_NET_TEST_TX_PAYLOAD_ADDR 0x11000u
#define HS_NET_TEST_RX_PAYLOAD_ADDR 0x12000u
#define HS_NET_TEST_CTRL_DATA_ADDR 0x13000u
#define HS_NET_TEST_CTRL_RES_ADDR 0x14000u
#define HS_NET_TEST_MAX_PAYLOAD 2048u

typedef struct hs_net_test_comp
{
    uint64_t token;
    void *ctx;
    uint8_t status;
    uint32_t tx_bytes;
    uint32_t segments;
    uint64_t segments_bytes;
} hs_net_test_comp_t;

typedef struct hs_net_test_rx
{
    hs_common_virtio_net_rx_packet_t pkt;
    uint8_t payload[HS_NET_TEST_MAX_PAYLOAD];
} hs_net_test_rx_t;

typedef struct hs_net_test_mock
{
    uint32_t tx_calls;
    hs_common_virtio_net_tx_packet_t last_pkt;
    uint64_t last_token;
    void *last_ctx;
    uint8_t last_payload[HS_NET_TEST_MAX_PAYLOAD];
    uint32_t last_payload_len;
    int32_t tx_result;
    uint32_t tx_cancel_calls;
    uint64_t last_cancel_token;
    void *last_cancel_ctx;
    hs_net_test_comp_t comps[8];
    uint32_t comp_count;
    uint32_t comp_index;
    uint32_t rx_poll_calls;
    uint32_t rx_release_calls;
    int32_t rx_poll_result;
    hs_net_test_rx_t rx[16];
    uint32_t rx_count;
    uint32_t rx_index;
    uint64_t time_now;
    uint32_t time_calls;
    uint32_t offloads_calls;
    uint64_t last_offloads;
    uint32_t mq_calls;
    uint16_t last_tx_pairs;
    uint16_t last_rx_pairs;
    uint32_t rss_calls;
    uint16_t last_rss_table[128];
    uint16_t last_rss_len;
    uint16_t last_rss_unclassified;
    uint32_t hash_calls;
    uint32_t last_hash_types;
    uint8_t last_hash_key[40];
    uint32_t last_hash_key_len;
    uint32_t last_tunnel_types;
    uint32_t mac_calls;
    uint8_t last_mac[6];
    uint32_t stop_calls;
    uint32_t reset_calls;
    uint32_t read_ok_count;
    uint32_t read_fail_count;
} hs_net_test_mock_t;

static inline hs_common_virtio_net_tx_result_t hs_net_mock_tx(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->tx_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(pkt != NULL)
    {
        m->last_pkt = *pkt;
        m->last_payload_len = pkt->meta.payload_len;
        uint32_t len = pkt->meta.payload_len;
        if(len > HS_NET_TEST_MAX_PAYLOAD) len = HS_NET_TEST_MAX_PAYLOAD;
        if(pkt->read != NULL && len > 0)
        {
            if(pkt->read(pkt->read_ctx, token, 0, m->last_payload, len))
            {
                m->read_ok_count++;
            }
            else
            {
                m->read_fail_count++;
            }
        }
    }
    return (hs_common_virtio_net_tx_result_t)m->tx_result;
}

static inline bool hs_net_mock_tx_poll(hs_common_virtio_net_t *dev,
        hs_common_virtio_net_tx_completion_t *out)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    if(m->comp_index >= m->comp_count)
    {
        return false;
    }
    hs_net_test_comp_t *c = &m->comps[m->comp_index++];
    memset(out, 0, sizeof(*out));
    out->token = c->token;
    out->ctx = c->ctx;
    out->status = c->status;
    out->tx_bytes = c->tx_bytes;
    out->segments = c->segments;
    out->segments_bytes = c->segments_bytes;
    return true;
}

static inline void hs_net_mock_tx_cancel(hs_common_virtio_net_t *dev, uint64_t token, void *ctx)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->tx_cancel_calls++;
    m->last_cancel_token = token;
    m->last_cancel_ctx = ctx;
}

static inline int hs_net_mock_rx_poll(hs_common_virtio_net_t *dev,
        hs_common_virtio_net_rx_packet_t *pkt)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->rx_poll_calls++;
    if(m->rx_poll_result < 0)
    {
        return (int)m->rx_poll_result;
    }
    if(m->rx_index >= m->rx_count)
    {
        return 0;
    }
    uint32_t idx = m->rx_index++;
    *pkt = m->rx[idx].pkt;
    pkt->payload = m->rx[idx].payload;
    return 1;
}

static inline void hs_net_mock_rx_release(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rx_packet_t *pkt)
{
    (void)pkt;
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->rx_release_calls++;
}

static inline uint64_t hs_net_mock_time(hs_common_virtio_net_t *dev)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->time_calls++;
    return m->time_now;
}

static inline void hs_net_mock_offloads(hs_common_virtio_net_t *dev, uint64_t offloads)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->offloads_calls++;
    m->last_offloads = offloads;
}

static inline void hs_net_mock_mq(hs_common_virtio_net_t *dev, uint16_t tx, uint16_t rx)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->mq_calls++;
    m->last_tx_pairs = tx;
    m->last_rx_pairs = rx;
}

static inline void hs_net_mock_rss(hs_common_virtio_net_t *dev, const uint16_t *table,
        uint16_t len, uint16_t uc)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->rss_calls++;
    m->last_rss_len = len;
    m->last_rss_unclassified = uc;
    for(uint32_t i = 0; i < len && i < 128; i++)
    {
        m->last_rss_table[i] = table[i];
    }
}

static inline void hs_net_mock_hash(hs_common_virtio_net_t *dev, uint32_t types, const uint8_t *key,
        uint32_t key_len, uint32_t tunnel)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->hash_calls++;
    m->last_hash_types = types;
    m->last_hash_key_len = key_len;
    if(key != NULL && key_len <= sizeof(m->last_hash_key))
    {
        memcpy(m->last_hash_key, key, key_len);
    }
    m->last_tunnel_types = tunnel;
}

static inline void hs_net_mock_mac(hs_common_virtio_net_t *dev, const uint8_t mac[6])
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->mac_calls++;
    memcpy(m->last_mac, mac, 6);
}

static inline void hs_net_mock_stop(hs_common_virtio_net_t *dev)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->stop_calls++;
}

static inline void hs_net_mock_reset(hs_common_virtio_net_t *dev)
{
    hs_net_test_mock_t *m = (hs_net_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_net_test_mock_init(hs_net_test_mock_t *m)
{
    memset(m, 0, sizeof(*m));
    m->tx_result = HS_COMMON_VIRTIO_NET_TX_DONE;
}

static inline void hs_net_test_backend_prepare(hs_net_test_mock_t *m,
        hs_common_virtio_net_backend_t *b, uint64_t caps0, uint16_t pairs,
        std::initializer_list<uint32_t> req)
{
    hs_net_test_mock_init(m);
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->caps[0] = caps0;
    b->caps[1] = 0;
    b->params.mac[0] = 0x02;
    b->params.mac[1] = 0x00;
    b->params.mac[2] = 0x00;
    b->params.mac[3] = 0x00;
    b->params.mac[4] = 0x00;
    b->params.mac[5] = 0x01;
    b->params.max_virtqueue_pairs = pairs;
    b->params.mtu = 1500;
    b->params.speed = 10000;
    b->params.duplex = 1;
    b->params.rss_max_key_size = 40;
    b->params.rss_max_indirection_table_length = 128;
    b->params.supported_hash_types = 0x1ff;
    b->params.supported_tunnel_types = 0x1ff;
    b->params.max_rss_contexts = 4;
    b->params.link_up = 1;
    for(uint32_t bit : req)
    {
        hs_common_virtio_feature_set(&b->params.requested_features, bit);
    }
    b->tx = hs_net_mock_tx;
    b->tx_poll = hs_net_mock_tx_poll;
    b->tx_cancel = hs_net_mock_tx_cancel;
    b->rx_poll = hs_net_mock_rx_poll;
    b->rx_release = hs_net_mock_rx_release;
    b->time_us = hs_net_mock_time;
    b->guest_offloads_changed = hs_net_mock_offloads;
    b->mq_changed = hs_net_mock_mq;
    b->rss_changed = hs_net_mock_rss;
    b->hash_changed = hs_net_mock_hash;
    b->mac_changed = hs_net_mock_mac;
    b->stop = hs_net_mock_stop;
    b->reset = hs_net_mock_reset;
}

static inline hs_common_virtio_error_t hs_net_test_init(hs_common_virtio_net_t *dev,
        hs_vt_env_t *env, hs_common_virtio_net_backend_t *backend, uint32_t version)
{
    hs_vt_env_init(env);
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_net_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_net_negotiate(hs_common_virtio_net_t *dev,
        std::initializer_list<uint32_t> bits)
{
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    return hs_vt_negotiate_modern(&dev->base, &guest);
}

static inline void hs_net_add_rx(hs_net_test_mock_t *m, const uint8_t *payload,
        uint32_t len, uint8_t flags, uint8_t gso_type, uint16_t hdr_len,
        uint16_t gso_size, uint16_t csum_start, uint16_t csum_offset,
        uint32_t hash_value, uint16_t hash_report, bool rsc_valid, bool csum_bad)
{
    if(m->rx_count >= 16) return;
    hs_net_test_rx_t *r = &m->rx[m->rx_count++];
    memset(r, 0, sizeof(*r));
    if(payload != NULL && len <= sizeof(r->payload))
    {
        memcpy(r->payload, payload, len);
    }
    r->pkt.payload = r->payload;
    r->pkt.payload_len = len;
    r->pkt.flags = flags;
    r->pkt.gso_type = gso_type;
    r->pkt.hdr_len = hdr_len;
    r->pkt.gso_size = gso_size;
    r->pkt.csum_start = csum_start;
    r->pkt.csum_offset = csum_offset;
    r->pkt.hash_value = hash_value;
    r->pkt.hash_report = hash_report;
    r->pkt.rsc_valid = rsc_valid ? 1u : 0u;
    r->pkt.csum_bad = csum_bad ? 1u : 0u;
    r->pkt.queue_hint = 0xffff;
}

static inline void hs_net_mock_add_comp(hs_net_test_mock_t *m, uint64_t token,
        void *ctx, uint8_t status, uint32_t tx_bytes, uint32_t segments,
        uint64_t segments_bytes)
{
    if(m->comp_count >= 8) return;
    hs_net_test_comp_t *c = &m->comps[m->comp_count++];
    c->token = token;
    c->ctx = ctx;
    c->status = status;
    c->tx_bytes = tx_bytes;
    c->segments = segments;
    c->segments_bytes = segments_bytes;
}

static inline void hs_net_make_tx_hdr(uint8_t hdr[32], bool legacy, bool mrg,
        uint8_t flags, uint8_t gso, uint16_t hdr_len, uint16_t gso_size,
        uint16_t csum_start, uint16_t csum_offset, uint16_t outer_th,
        uint16_t inner_nh, uint16_t outer_nh)
{
    memset(hdr, 0, 32);
    bool native = legacy;
    hdr[0] = flags;
    hdr[1] = gso;
    hs_common_virtio_encode_u16(hdr + 2, hdr_len, native);
    hs_common_virtio_encode_u16(hdr + 4, gso_size, native);
    hs_common_virtio_encode_u16(hdr + 6, csum_start, native);
    hs_common_virtio_encode_u16(hdr + 8, csum_offset, native);
    if(!legacy || mrg)
    {
        hs_common_virtio_encode_u16(hdr + 10, 0, native);
    }
    if(!legacy)
    {
        hs_common_virtio_encode_u16(hdr + 20, outer_th, false);
        hs_common_virtio_encode_u16(hdr + 22, inner_nh, false);
        hs_common_virtio_encode_u16(hdr + 24, outer_nh, false);
    }
}

static inline uint32_t hs_net_tx_desc_base(uint32_t qidx)
{
    return (uint32_t)hs_vt_q_base(qidx, 0);
}

static inline uint32_t hs_net_tx_avail_base(uint32_t qidx)
{
    return (uint32_t)hs_vt_q_base(qidx, 1);
}

static inline uint32_t hs_net_tx_used_base(uint32_t qidx)
{
    return (uint32_t)hs_vt_q_base(qidx, 2);
}

static inline bool hs_net_publish_tx(hs_common_virtio_net_t *dev,
        hs_virtio_test_mem_t *mem, uint32_t qidx, const uint8_t *hdr,
        uint32_t hdr_len, const uint8_t *payload, uint32_t payload_len,
        uint32_t *used_len_out)
{
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL || q->size == 0)
    {
        hs_common_virtio_device_unlock(&dev->base);
        return false;
    }
    uint32_t size = q->size;
    uint16_t next_idx = (uint16_t)(q->last_avail_idx + 1u);
    uint32_t slot = q->last_avail_idx % size;
    uint32_t used_slot = q->used_idx % size;
    uint32_t desc_base = hs_net_tx_desc_base(qidx);
    uint32_t avail_base = hs_net_tx_avail_base(qidx);
    uint32_t used_base = hs_net_tx_used_base(qidx);
    uint16_t d = 0;
    hs_common_virtio_device_unlock(&dev->base);
    uint64_t hdr_addr = HS_NET_TEST_TX_HDR_ADDR;
    uint64_t pay_addr = HS_NET_TEST_TX_PAYLOAD_ADDR;
    hs_virtio_test_mem_store_bytes(mem, hdr_addr, hdr, hdr_len);
    if(payload_len > 0)
    {
        hs_virtio_test_mem_store_bytes(mem, pay_addr, payload, payload_len);
    }
    hs_vt_split_desc(mem, desc_base, d, hdr_addr, hdr_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, (uint16_t)(d + 1u));
    d++;
    if(payload_len > 0)
    {
        hs_vt_split_desc(mem, desc_base, d, pay_addr, payload_len, 0, 0);
    }
    else
    {
        /* 最后一个描述符去掉 NEXT */
        uint16_t fl = HS_COMMON_VIRTIO_DESC_F_NEXT;
        (void)fl;
    }
    hs_vt_split_publish(mem, avail_base, used_base, slot, 0, next_idx);
    hs_vt_notify(&dev->base, qidx);
    if(used_len_out != NULL)
    {
        *used_len_out = hs_vt_split_used_len(mem, used_base, used_slot);
    }
    return true;
}

static inline uint32_t hs_net_last_used_len(hs_common_virtio_net_t *dev,
        hs_virtio_test_mem_t *mem, uint32_t qidx)
{
    uint32_t used_base = hs_net_tx_used_base(qidx);
    uint32_t used_slot = 0;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q != NULL && q->size > 0)
    {
        used_slot = (q->used_idx + q->size - 1u) % q->size;
    }
    hs_common_virtio_device_unlock(&dev->base);
    return hs_vt_split_used_len(mem, used_base, used_slot);
}

static inline uint32_t hs_net_used_idx(hs_virtio_test_mem_t *mem, uint32_t qidx)
{
    return hs_vt_split_used_idx(mem, hs_net_tx_used_base(qidx));
}

static inline bool hs_net_ctrl_exchange(hs_common_virtio_net_t *dev,
        hs_virtio_test_mem_t *mem, uint32_t qidx, uint8_t cls, uint8_t cmd,
        const uint8_t *data, uint32_t data_len, uint32_t writable_len,
        uint8_t *ack_out, uint8_t *result_out, uint32_t *result_len_out,
        uint32_t *used_len_out)
{
    uint32_t desc_base = hs_net_tx_desc_base(qidx);
    uint32_t avail_base = hs_net_tx_avail_base(qidx);
    uint32_t used_base = hs_net_tx_used_base(qidx);
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL || q->size == 0)
    {
        hs_common_virtio_device_unlock(&dev->base);
        return false;
    }
    uint32_t size = q->size;
    uint16_t next_idx = (uint16_t)(q->last_avail_idx + 1u);
    uint32_t slot = q->last_avail_idx % size;
    uint32_t used_slot = q->used_idx % size;
    hs_common_virtio_device_unlock(&dev->base);
    uint8_t out[HS_NET_TEST_MAX_PAYLOAD + 8];
    out[0] = cls;
    out[1] = cmd;
    if(data_len > 0)
    {
        memcpy(out + 2, data, data_len);
    }
    uint64_t data_addr = HS_NET_TEST_CTRL_DATA_ADDR;
    uint64_t res_addr = HS_NET_TEST_CTRL_RES_ADDR;
    hs_virtio_test_mem_store_bytes(mem, data_addr, out, 2u + data_len);
    memset(hs_virtio_test_mem_buf + res_addr, 0, writable_len < 64u ? 64u : writable_len);
    hs_vt_split_desc(mem, desc_base, 0, data_addr, 2u + data_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(mem, desc_base, 1, res_addr, writable_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(mem, avail_base, used_base, slot, 0, next_idx);
    hs_vt_notify(&dev->base, qidx);
    uint32_t used_len = hs_vt_split_used_len(mem, used_base, used_slot);
    if(ack_out != NULL)
    {
        *ack_out = hs_virtio_test_mem_load_u8(mem, res_addr);
    }
    if(result_len_out != NULL)
    {
        *result_len_out = used_len > 1u ? used_len - 1u : 0u;
    }
    if(result_out != NULL)
    {
        uint32_t n = used_len > 1u ? used_len - 1u : 0u;
        if(n > HS_NET_TEST_MAX_PAYLOAD) n = HS_NET_TEST_MAX_PAYLOAD;
        hs_virtio_test_mem_load_bytes(mem, res_addr + 1u, result_out, n);
    }
    if(used_len_out != NULL)
    {
        *used_len_out = used_len;
    }
    return true;
}


static inline void hs_net_publish_rx(hs_vt_env_t *env, uint32_t qidx,
        uint32_t desc_idx, uint64_t addr, uint32_t len, uint16_t avail_slot,
        uint16_t new_idx)
{
    hs_vt_split_desc(&env->mem, (uint64_t)hs_vt_q_base(qidx, 0), desc_idx, addr, len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&env->mem, (uint64_t)hs_vt_q_base(qidx, 1),
            (uint64_t)hs_vt_q_base(qidx, 2), avail_slot, (uint16_t)desc_idx, new_idx);
}

static inline bool hs_net_setup_q(hs_common_virtio_net_t *dev, uint32_t qidx, uint32_t size)
{
    return hs_vt_q_setup_split(&dev->base, qidx, size) != NULL;
}

static inline hs_common_virtio_error_t hs_net_loop_dev(hs_common_virtio_net_t *dev)
{
    return hs_vt_loop(&dev->base);
}

static inline bool hs_net_host_has(hs_common_virtio_net_t *dev, uint32_t bit)
{
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&dev->base);
    return h != NULL && hs_common_virtio_feature_test(h, bit);
}

static inline bool hs_net_is_neg(hs_common_virtio_net_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated(&dev->base, bit);
}

static inline bool hs_net_partial_chain(hs_common_virtio_net_t *dev,
        hs_virtio_test_mem_t *mem, uint32_t qidx, const void *bytes, uint32_t len,
        uint32_t *used_len_out)
{
    hs_vt_env_t env_tmp;
    memset(&env_tmp, 0, sizeof(env_tmp));
    env_tmp.mem = *mem;
    (void)env_tmp;
    return hs_net_publish_tx(dev, mem, qidx, (const uint8_t *)bytes, len,
            NULL, 0, used_len_out);
}

#endif // __HS_VIRTIO_NET_TEST_COMMON_H__
