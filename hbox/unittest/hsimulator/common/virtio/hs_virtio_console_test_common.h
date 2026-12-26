#ifndef __HS_VIRTIO_CONSOLE_TEST_COMMON_H__
#define __HS_VIRTIO_CONSOLE_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_CONSOLE_TEST_DATA_ADDR 0x10000u
#define HS_CONSOLE_TEST_RX_ADDR 0x11000u
#define HS_CONSOLE_TEST_CTRL_RX_ADDR 0x12000u
#define HS_CONSOLE_TEST_CAP 4096u

typedef struct hs_console_test_mock
{
    hs_common_virtio_console_port_cfg_t port_cfgs[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS];
    uint8_t port_names[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS][HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint32_t emerg_calls;
    uint8_t last_emerg;
    uint32_t tx_calls;
    uint32_t last_tx_port;
    uint64_t last_token;
    void *last_ctx;
    uint32_t tx_return_mode;
    uint32_t tx_partial_bytes;
    uint32_t tx_accept_total;
    uint32_t tx_cancel_calls;
    uint64_t last_cancel_token;
    void *last_cancel_ctx;
    uint8_t tx_captured[HS_CONSOLE_TEST_CAP];
    uint32_t tx_captured_len;
    uint8_t rx_data[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS][HS_CONSOLE_TEST_CAP];
    uint32_t rx_len[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS];
    uint32_t rx_pos[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS];
    uint32_t rx_poll_calls;
    uint32_t rx_consume_calls;
    uint32_t rx_consume_total;
    int32_t rx_poll_result;
    uint32_t port_open_calls;
    uint32_t last_open_port;
    uint32_t last_open_value;
    uint32_t port_ready_calls;
    uint32_t last_ready_port;
    uint32_t port_removed_calls;
    uint32_t last_removed_port;
    uint32_t queue_reset_calls;
    uint32_t last_queue_reset;
    uint32_t reset_calls;
    uint32_t stop_calls;
    uint32_t data_tx_calls;
} hs_console_test_mock_t;

static inline void hs_console_mock_emerg(hs_common_virtio_console_t *dev, uint8_t ch)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->emerg_calls++;
    m->last_emerg = ch;
}

static inline size_t hs_console_mock_port_tx(hs_common_virtio_console_t *dev, uint32_t port_id,
        const uint8_t *data, size_t len, uint64_t token, void *ctx)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->tx_calls++;
    m->last_tx_port = port_id;
    m->last_token = token;
    m->last_ctx = ctx;
    size_t accepted = len;
    if(m->tx_return_mode == 1)
    {
        accepted = 0;
    }
    else if(m->tx_return_mode == 2)
    {
        accepted = m->tx_partial_bytes < len ? m->tx_partial_bytes : len;
    }
    if(data != NULL && accepted > 0)
    {
        uint32_t copy = (uint32_t)accepted;
        if(m->tx_captured_len + copy <= sizeof(m->tx_captured))
        {
            memcpy(m->tx_captured + m->tx_captured_len, data, copy);
            m->tx_captured_len += copy;
        }
        m->tx_accept_total += copy;
    }
    return accepted;
}

static inline void hs_console_mock_tx_cancel(hs_common_virtio_console_t *dev, uint64_t token, void *ctx)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->tx_cancel_calls++;
    m->last_cancel_token = token;
    m->last_cancel_ctx = ctx;
}

static inline int hs_console_mock_rx_poll(hs_common_virtio_console_t *dev, uint32_t port_id,
        const uint8_t **data, size_t *len)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->rx_poll_calls++;
    if(m->rx_poll_result < 0)
    {
        return (int)m->rx_poll_result;
    }
    if(port_id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS ||
       m->rx_pos[port_id] >= m->rx_len[port_id])
    {
        return 0;
    }
    *data = m->rx_data[port_id] + m->rx_pos[port_id];
    *len = m->rx_len[port_id] - m->rx_pos[port_id];
    return 1;
}

static inline void hs_console_mock_rx_consume(hs_common_virtio_console_t *dev, uint32_t port_id,
        size_t consumed)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->rx_consume_calls++;
    m->rx_consume_total += (uint32_t)consumed;
    if(port_id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        if(m->rx_pos[port_id] + consumed <= m->rx_len[port_id])
        {
            m->rx_pos[port_id] += (uint32_t)consumed;
        }
    }
}

static inline void hs_console_mock_port_open(hs_common_virtio_console_t *dev, uint32_t port_id, bool open)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->port_open_calls++;
    m->last_open_port = port_id;
    m->last_open_value = open ? 1u : 0u;
}

static inline void hs_console_mock_port_ready(hs_common_virtio_console_t *dev, uint32_t port_id)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->port_ready_calls++;
    m->last_ready_port = port_id;
}

static inline void hs_console_mock_port_removed(hs_common_virtio_console_t *dev, uint32_t port_id)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->port_removed_calls++;
    m->last_removed_port = port_id;
}

static inline void hs_console_mock_queue_reset(hs_common_virtio_console_t *dev, uint16_t queue_index)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->queue_reset_calls++;
    m->last_queue_reset = queue_index;
}

static inline void hs_console_mock_reset(hs_common_virtio_console_t *dev)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_console_mock_stop(hs_common_virtio_console_t *dev)
{
    hs_console_test_mock_t *m = (hs_console_test_mock_t *)dev->backend_copy.usr;
    m->stop_calls++;
}

static inline void hs_console_test_backend_prepare(hs_console_test_mock_t *m,
        hs_common_virtio_console_backend_t *b, uint16_t features, uint32_t max_ports,
        uint16_t cols, uint16_t rows)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->params.features = features;
    b->params.cols = cols;
    b->params.rows = rows;
    b->params.max_nr_ports = max_ports;
    b->params.cols_rows_valid = (features & (1u << HS_COMMON_VIRTIO_CONSOLE_F_SIZE)) ? 1u : 0u;
    b->params.ports = m->port_cfgs;
    memset(m->port_cfgs, 0, sizeof(m->port_cfgs));
    const char *n0 = "ttyS0";
    memcpy(m->port_names[0], n0, 5);
    m->port_cfgs[0].name = (const char *)m->port_names[0];
    m->port_cfgs[0].name_len = 5;
    m->port_cfgs[0].exists = 1;
    m->port_cfgs[0].is_console = 1;
    m->port_cfgs[0].cols = cols;
    m->port_cfgs[0].rows = rows;
    b->emerg_write = hs_console_mock_emerg;
    b->port_tx = hs_console_mock_port_tx;
    b->port_tx_cancel = hs_console_mock_tx_cancel;
    b->rx_poll = hs_console_mock_rx_poll;
    b->rx_consume = hs_console_mock_rx_consume;
    b->port_open = hs_console_mock_port_open;
    b->port_ready = hs_console_mock_port_ready;
    b->port_removed = hs_console_mock_port_removed;
    b->queue_reset = hs_console_mock_queue_reset;
    b->reset = hs_console_mock_reset;
    b->stop = hs_console_mock_stop;
}

static inline void hs_console_test_config_port(hs_console_test_mock_t *m,
        uint32_t id, bool exists, bool is_console, bool host_open,
        const char *name, uint8_t name_len)
{
    if(id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS) return;
    memset(m->port_names[id], 0, sizeof(m->port_names[id]));
    if(name != NULL && name_len <= HS_COMMON_VIRTIO_CONSOLE_MAX_NAME)
    {
        memcpy(m->port_names[id], name, name_len);
    }
    m->port_cfgs[id].name = name != NULL ? (const char *)m->port_names[id] : NULL;
    m->port_cfgs[id].name_len = name_len;
    m->port_cfgs[id].exists = exists ? 1u : 0u;
    m->port_cfgs[id].is_console = is_console ? 1u : 0u;
    m->port_cfgs[id].host_open = host_open ? 1u : 0u;
}

static inline hs_common_virtio_error_t hs_console_test_init(
        hs_common_virtio_console_t *dev, hs_vt_env_t *env,
        hs_common_virtio_console_backend_t *backend, uint32_t version)
{
    hs_vt_env_init(env);
    hs_common_virtio_console_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_console_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_console_negotiate(
        hs_common_virtio_console_t *dev, std::initializer_list<uint32_t> bits)
{
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    return hs_vt_negotiate_modern(&dev->base, &guest);
}

static inline bool hs_console_setup_q(hs_common_virtio_console_t *dev,
        uint32_t qidx, uint32_t size)
{
    return hs_vt_q_setup_split(&dev->base, qidx, size) != NULL;
}

static inline uint32_t hs_console_q_slot_next(hs_common_virtio_console_t *dev,
        uint32_t qidx, uint32_t *slot, uint32_t *next_idx, uint32_t *used_slot)
{
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    uint32_t size = 0;
    if(q != NULL && q->size > 0)
    {
        size = q->size;
        *slot = q->last_avail_idx % size;
        *next_idx = (uint32_t)q->last_avail_idx + 1u;
        *used_slot = q->used_idx % size;
    }
    hs_common_virtio_device_unlock(&dev->base);
    return size;
}

static inline void hs_console_publish(hs_console_test_mock_t *m,
        hs_common_virtio_console_t *dev, uint32_t qidx, uint32_t desc_idx,
        uint64_t addr, uint32_t len, bool write, uint16_t flags, uint16_t next)
{
    (void)m;
    uint64_t desc_base = hs_vt_q_base(qidx, 0);
    uint64_t avail_base = hs_vt_q_base(qidx, 1);
    uint64_t used_base = hs_vt_q_base(qidx, 2);
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    uint32_t size = (q != NULL && q->size > 0) ? q->size : 1u;
    hs_common_virtio_device_unlock(&dev->base);
    uint16_t cur = hs_virtio_test_mem_load_u16(mem, avail_base + 2u);
    uint32_t slot = (uint32_t)cur % size;
    uint32_t next_idx = (uint32_t)cur + 1u;
    hs_vt_split_desc(mem, desc_base, desc_idx, addr, len,
            (uint16_t)(flags | (write ? HS_COMMON_VIRTIO_DESC_F_WRITE : 0u)), next);
    hs_vt_split_publish(mem, avail_base, used_base, slot,
            (uint16_t)desc_idx, (uint16_t)next_idx);
}

static inline uint32_t hs_console_used_idx(hs_common_virtio_console_t *dev,
        uint32_t qidx)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    return hs_vt_split_used_idx(mem, hs_vt_q_base(qidx, 2));
}

static inline uint32_t hs_console_last_used_len(hs_common_virtio_console_t *dev,
        uint32_t qidx)
{
    uint32_t used = hs_console_used_idx(dev, qidx);
    if(used == 0) return 0;
    uint32_t slot = (used - 1u) % 4u;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q != NULL && q->size > 0)
    {
        slot = (used - 1u) % q->size;
    }
    hs_common_virtio_device_unlock(&dev->base);
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    return hs_vt_split_used_len(mem, hs_vt_q_base(qidx, 2), slot);
}

static inline void hs_console_add_rx(hs_console_test_mock_t *m, uint32_t port,
        const uint8_t *data, uint32_t len)
{
    if(port >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS) return;
    if(len > HS_CONSOLE_TEST_CAP) len = HS_CONSOLE_TEST_CAP;
    if(len > 0 && data != NULL) memcpy(m->rx_data[port], data, len);
    m->rx_len[port] = len;
    m->rx_pos[port] = 0;
}

static inline uint32_t hs_console_ctrl_tx(hs_common_virtio_console_t *dev,
        hs_virtio_test_mem_t *mem, uint32_t qidx, uint32_t id, uint32_t event,
        uint32_t value, bool legacy)
{
    uint64_t addr = HS_CONSOLE_TEST_DATA_ADDR;
    uint8_t hdr[8];
    hs_common_virtio_encode_u32(hdr, id, legacy);
    hs_common_virtio_encode_u16(hdr + 4, (uint16_t)event, legacy);
    hs_common_virtio_encode_u16(hdr + 6, (uint16_t)value, legacy);
    hs_virtio_test_mem_store_bytes(mem, addr, hdr, 8);
    uint32_t slot = 0, next_idx = 0, used_slot = 0;
    hs_console_q_slot_next(dev, qidx, &slot, &next_idx, &used_slot);
    hs_vt_split_desc(mem, hs_vt_q_base(qidx, 0), 0, addr, 8, 0, 0);
    hs_vt_split_publish(mem, hs_vt_q_base(qidx, 1), hs_vt_q_base(qidx, 2),
            slot, 0, (uint16_t)next_idx);
    hs_vt_notify(&dev->base, qidx);
    return hs_vt_split_used_len(mem, hs_vt_q_base(qidx, 2), used_slot);
}

static inline uint32_t hs_console_ctrl_rx_read(hs_common_virtio_console_t *dev,
        uint32_t qidx, uint64_t addr, uint32_t *id, uint32_t *event,
        uint32_t *value, uint8_t *payload, uint32_t payload_cap, bool legacy)
{
    uint32_t used = hs_console_used_idx(dev, qidx);
    if(used == 0) return 0;
    uint32_t slot = (used - 1u) % 4u;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q != NULL && q->size > 0) slot = (used - 1u) % q->size;
    hs_common_virtio_device_unlock(&dev->base);
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    uint32_t len = hs_vt_split_used_len(mem, hs_vt_q_base(qidx, 2), slot);
    if(len < 8u) return len;
    uint8_t hdr[8];
    hs_virtio_test_mem_load_bytes(mem, addr, hdr, 8);
    *id = hs_common_virtio_decode_u32(hdr, legacy);
    *event = hs_common_virtio_decode_u16(hdr + 4, legacy);
    *value = hs_common_virtio_decode_u16(hdr + 6, legacy);
    if(payload != NULL && len > 8u)
    {
        uint32_t n = len - 8u;
        if(n > payload_cap) n = payload_cap;
        hs_virtio_test_mem_load_bytes(mem, addr + 8u, payload, n);
    }
    return len;
}


static inline uint32_t hs_console_ctrl_recv(hs_common_virtio_console_t *dev,
        uint32_t cap, uint32_t *id, uint32_t *event, uint32_t *value,
        uint8_t *payload, uint32_t *plen, bool legacy)
{
    uint64_t addr = HS_CONSOLE_TEST_CTRL_RX_ADDR;
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    memset(mem->buf + addr, 0, cap < 256u ? 256u : cap);
    hs_console_publish(NULL, dev, 2, 0, addr, cap, true, 0, 0);
    hs_vt_notify(&dev->base, 2);
    if(hs_vt_loop(&dev->base) != HS_COMMON_VIRTIO_OK) return 0;
    uint32_t len = hs_console_ctrl_rx_read(dev, 2, addr, id, event, value,
            payload, 128, legacy);
    if(plen != NULL) *plen = len > 8u ? len - 8u : 0u;
    return len;
}

#endif // __HS_VIRTIO_CONSOLE_TEST_COMMON_H__
