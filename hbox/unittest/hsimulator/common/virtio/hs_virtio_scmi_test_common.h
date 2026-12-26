#ifndef __HS_VIRTIO_SCMI_TEST_COMMON_H__
#define __HS_VIRTIO_SCMI_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_SCMI_TEST_REQ 0x10000u
#define HS_SCMI_TEST_RESP 0x20000u
#define HS_SCMI_TEST_DATA 0x30000u

typedef struct hs_scmi_test_mock
{
    uint32_t pending_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    int cmd_ret;
    int32_t out_status_value;
    uint32_t out_hdr_value;
    uint32_t out_hdr_valid_value;
    uint32_t out_len_value;
    uint32_t wants_delayed_value;
    uint32_t wants_notification_value;
    uint32_t p2a_seen;
    uint32_t events_pending;
    hs_common_virtio_scmi_p2a_msg_t next_event;
    uint8_t event_payload[256];
    uint32_t calls_cmd;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll_completions;
    uint32_t calls_poll_events;
    uint64_t last_token;
    void *last_ctx;
    uint32_t last_in_hdr;
    uint32_t last_in_len;
    uint8_t last_in_params[256];
} hs_scmi_test_mock_t;

static inline int hs_scmi_mock_ret(hs_scmi_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_SCMI_PENDING;
    }
    return 0;
}

static inline void hs_scmi_test_defaults(hs_scmi_test_mock_t *m,
        hs_common_virtio_scmi_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->cmdq_size = 8;
    b->eventq_size = 8;
    b->caps.p2a_channels = 1;
    b->caps.shared_memory = 1;
    b->caps.shm_count = 1;
    b->caps.shm[0].shmid = VIRTIO_SCMI_SHMID_POWER;
    b->caps.shm[0].base = 0x80000;
    b->caps.shm[0].size = 0x1000;
}

static inline int hs_scmi_mock_command(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx,
        uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled,
        uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status,
        uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len,
        uint32_t *wants_delayed, uint32_t *wants_notification)
{
    hs_scmi_test_mock_t *m = (hs_scmi_test_mock_t *)dev->backend->usr;
    m->calls_cmd++;
    m->last_in_hdr = in_hdr;
    m->last_in_len = in_len;
    m->p2a_seen = p2a_enabled ? 1u : 0u;
    if(in_len > 0 && in_params != NULL && in_len <= sizeof(m->last_in_params))
    {
        memcpy(m->last_in_params, in_params, in_len);
    }
    *out_hdr = m->out_hdr_value;
    *out_hdr_valid = m->out_hdr_valid_value;
    *out_status = m->out_status_value;
    *wants_delayed = m->wants_delayed_value;
    *wants_notification = m->wants_notification_value;
    uint32_t len = m->out_len_value;
    for(uint32_t i = 0; i < len && i < out_cap; i++)
    {
        out_payload[i] = (uint8_t)(0x10 + i);
    }
    *out_len = len;
    if(m->cmd_ret != 0)
    {
        return m->cmd_ret;
    }
    return hs_scmi_mock_ret(m, token, ctx);
}

static inline int hs_scmi_mock_poll_completions(hs_common_virtio_scmi_t *dev,
        void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t, void *, int), hs_common_virtio_scmi_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_scmi_test_mock_t *m = (hs_scmi_test_mock_t *)dev->backend->usr;
    m->calls_poll_completions++;
    if(m->pending_valid && cb != NULL)
    {
        m->pending_valid = 0;
        cb(poll_ctx, m->pending_token, m->pending_ctx, m->completion_status);
        return 1;
    }
    return 0;
}

static inline int hs_scmi_mock_poll_events(hs_common_virtio_scmi_t *dev,
        void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *),
        hs_common_virtio_scmi_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_scmi_test_mock_t *m = (hs_scmi_test_mock_t *)dev->backend->usr;
    m->calls_poll_events++;
    if(m->events_pending && cb != NULL)
    {
        m->events_pending = 0;
        m->next_event.payload = m->event_payload;
        cb(poll_ctx, &m->next_event);
        return 1;
    }
    return 0;
}

static inline void hs_scmi_mock_cancel(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx)
{
    hs_scmi_test_mock_t *m = (hs_scmi_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_scmi_mock_reset(hs_common_virtio_scmi_t *dev)
{
    hs_scmi_test_mock_t *m = (hs_scmi_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_scmi_test_ctx
{
    hs_common_virtio_scmi_t dev;
    hs_common_virtio_scmi_runtime_t rt;
    hs_common_virtio_scmi_backend_t backend;
    hs_scmi_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t q[2];
    bool eventq_active;
} hs_scmi_test_ctx_t;

static inline void hs_scmi_test_prepare(hs_scmi_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_scmi_test_defaults(&c->mock, &c->backend);
    c->backend.command = hs_scmi_mock_command;
    c->backend.poll_completions = hs_scmi_mock_poll_completions;
    c->backend.poll_events = hs_scmi_mock_poll_events;
    c->backend.cancel = hs_scmi_mock_cancel;
    c->backend.reset = hs_scmi_mock_reset;
}

static inline bool hs_scmi_test_start(hs_scmi_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_scmi_test_prepare(c);
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    if(hs_common_virtio_scmi_init(&c->dev, &c->backend, &c->rt) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    if(hs_vt_negotiate_modern(&c->dev.base, &guest) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_m5_q_init(&c->q[0], &c->dev.base, &c->env, 0, 8);
    if(hs_common_virtio_device_feature_negotiated(&c->dev.base, VIRTIO_SCMI_F_P2A_CHANNELS))
    {
        hs_m5_q_init(&c->q[1], &c->dev.base, &c->env, 1, 8);
        c->eventq_active = true;
    }
    return true;
}

static inline uint32_t hs_scmi_make_hdr(uint32_t msg_id, uint32_t type,
        uint32_t protocol, uint32_t token, uint32_t reserved)
{
    return (msg_id & 0xffu) | ((type & 3u) << 8) | ((protocol & 0xffu) << 10) |
            ((token & 0x3ffu) << 18) | ((reserved & 0xfu) << 28);
}

static inline void hs_scmi_build_req(hs_scmi_test_ctx_t *c, uint32_t hdr,
        const uint8_t *params, uint32_t plen)
{
    uint8_t *p = c->env.mem.buf + HS_SCMI_TEST_REQ;
    memset(p, 0, 300);
    hs_m5_mem_wr32(&c->env, HS_SCMI_TEST_REQ, hdr);
    if(params != NULL && plen > 0)
    {
        memcpy(p + 4, params, plen);
    }
}

static inline uint16_t hs_scmi_test_submit(hs_scmi_test_ctx_t *c, uint32_t plen,
        uint32_t outcap, bool notify)
{
    hs_m5_publish_desc(&c->q[0], &c->env, HS_SCMI_TEST_REQ, 4u + plen,
            HS_SCMI_TEST_RESP, outcap);
    if(notify)
    {
        hs_vt_notify(&c->dev.base, 0);
    }
    return c->q[0].used_slot;
}

static inline uint32_t hs_scmi_test_dispatch(hs_scmi_test_ctx_t *c, uint32_t hdr,
        const uint8_t *params, uint32_t plen, uint32_t outcap)
{
    hs_scmi_build_req(c, hdr, params, plen);
    hs_scmi_test_submit(c, plen, outcap, true);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

static inline uint16_t hs_scmi_event_buffer(hs_scmi_test_ctx_t *c,
        uint64_t addr, uint32_t len)
{
    return hs_m5_publish_desc(&c->q[1], &c->env, 0, 0, addr, len);
}

#endif // __HS_VIRTIO_SCMI_TEST_COMMON_H__
