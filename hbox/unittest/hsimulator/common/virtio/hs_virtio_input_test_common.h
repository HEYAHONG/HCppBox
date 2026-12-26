#ifndef __HS_VIRTIO_INPUT_TEST_COMMON_H__
#define __HS_VIRTIO_INPUT_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_INPUT_TEST_EVENTQ_ADDR 0x18000u
#define HS_INPUT_TEST_STATUSQ_ADDR 0x1c000u
#define HS_INPUT_TEST_BUF_SIZE 4096u

typedef struct hs_input_test_mock
{
    uint32_t status_calls;
    hs_common_virtio_input_event_t last_status;
    uint32_t status_log_count;
    hs_common_virtio_input_event_t status_log[32];
    uint32_t active_calls;
    bool last_active;
    uint32_t active_true_count;
    uint32_t active_false_count;
    uint32_t dropped_calls;
    uint32_t dropped_total;
    uint32_t last_dropped;
    uint32_t queue_reset_calls;
    uint32_t last_queue_reset;
    uint32_t stop_calls;
    uint32_t reset_calls;
    hs_virtio_test_lock_t *lock;
    uint32_t lock_bad_status;
    uint32_t lock_bad_active;
    uint32_t lock_bad_dropped;
    uint32_t lock_bad_queue_reset;
} hs_input_test_mock_t;

static inline void hs_input_test_lock_note(hs_input_test_mock_t *m, uint32_t *bad)
{
    if(m->lock != NULL && m->lock->depth != 1u)
    {
        (*bad)++;
    }
}

static inline void hs_input_mock_status(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_event_t *ev)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->status_calls++;
    hs_input_test_lock_note(m, &m->lock_bad_status);
    if(ev != NULL)
    {
        m->last_status = *ev;
        if(m->status_log_count < 32u)
        {
            m->status_log[m->status_log_count++] = *ev;
        }
    }
}

static inline void hs_input_mock_active(hs_common_virtio_input_t *dev, bool active)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->active_calls++;
    m->last_active = active;
    hs_input_test_lock_note(m, &m->lock_bad_active);
    if(active) m->active_true_count++;
    else m->active_false_count++;
}

static inline void hs_input_mock_dropped(hs_common_virtio_input_t *dev, uint32_t count)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->dropped_calls++;
    m->last_dropped = count;
    m->dropped_total += count;
    hs_input_test_lock_note(m, &m->lock_bad_dropped);
}

static inline void hs_input_mock_queue_reset(hs_common_virtio_input_t *dev, uint16_t q)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->queue_reset_calls++;
    m->last_queue_reset = q;
    hs_input_test_lock_note(m, &m->lock_bad_queue_reset);
}

static inline void hs_input_mock_stop(hs_common_virtio_input_t *dev)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->stop_calls++;
}

static inline void hs_input_mock_reset(hs_common_virtio_input_t *dev)
{
    hs_input_test_mock_t *m = (hs_input_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_input_test_prepare(hs_input_test_mock_t *m,
        hs_common_virtio_input_backend_t *b,
        const hs_common_virtio_input_cfg_entry_t *entries, uint32_t count)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->params.entries = entries;
    b->params.entry_count = count;
    b->status = hs_input_mock_status;
    b->active = hs_input_mock_active;
    b->events_dropped = hs_input_mock_dropped;
    b->queue_reset = hs_input_mock_queue_reset;
    b->stop = hs_input_mock_stop;
    b->reset = hs_input_mock_reset;
}

static inline void hs_input_cfg_entry_init(hs_common_virtio_input_cfg_entry_t *e,
        uint8_t select, uint8_t subsel, uint8_t size)
{
    memset(e, 0, sizeof(*e));
    e->select = select;
    e->subsel = subsel;
    e->size = size;
}

static inline hs_common_virtio_error_t hs_input_test_init(
        hs_common_virtio_input_t *dev, hs_vt_env_t *env,
        hs_common_virtio_input_backend_t *backend, uint32_t version)
{
    hs_vt_env_init(env);
    hs_common_virtio_input_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_input_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_input_negotiate(
        hs_common_virtio_input_t *dev, std::initializer_list<uint32_t> bits)
{
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    return hs_vt_negotiate_modern(&dev->base, &guest);
}

static inline bool hs_input_setup_q(hs_common_virtio_input_t *dev,
        uint32_t qidx, uint32_t size)
{
    return hs_vt_q_setup_split(&dev->base, qidx, size) != NULL;
}

static inline void hs_input_publish(hs_common_virtio_input_t *dev,
        uint32_t qidx, uint32_t desc_idx, uint64_t addr, uint32_t len,
        bool write, uint16_t flags, uint16_t next)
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

static inline uint32_t hs_input_used_idx(hs_common_virtio_input_t *dev, uint32_t qidx)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    return hs_vt_split_used_idx(mem, hs_vt_q_base(qidx, 2));
}

static inline uint32_t hs_input_last_used_len(hs_common_virtio_input_t *dev, uint32_t qidx)
{
    hs_virtio_test_mem_t *mem = (hs_virtio_test_mem_t *)dev->base.mem.usr;
    uint32_t idx = hs_input_used_idx(dev, qidx);
    if(idx == 0) return 0;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    uint32_t size = (q != NULL && q->size > 0) ? q->size : 4u;
    hs_common_virtio_device_unlock(&dev->base);
    return hs_vt_split_used_len(mem, hs_vt_q_base(qidx, 2), (idx - 1u) % size);
}

static inline void hs_input_store_event(hs_virtio_test_mem_t *mem, uint64_t addr,
        uint16_t type, uint16_t code, uint32_t value)
{
    uint8_t b[8];
    hs_common_virtio_encode_u16(b + 0, type, false);
    hs_common_virtio_encode_u16(b + 2, code, false);
    hs_common_virtio_encode_u32(b + 4, value, false);
    hs_virtio_test_mem_store_bytes(mem, addr, b, 8);
}

static inline void hs_input_load_event(hs_virtio_test_mem_t *mem, uint64_t addr,
        hs_common_virtio_input_event_t *ev)
{
    uint8_t b[8];
    hs_virtio_test_mem_load_bytes(mem, addr, b, 8);
    ev->type = hs_common_virtio_decode_u16(b + 0, false);
    ev->code = hs_common_virtio_decode_u16(b + 2, false);
    ev->value = hs_common_virtio_decode_u32(b + 4, false);
}

#endif // __HS_VIRTIO_INPUT_TEST_COMMON_H__
