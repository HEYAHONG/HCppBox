#ifndef __HS_VIRTIO_MEDIA_TEST_COMMON_H__
#define __HS_VIRTIO_MEDIA_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_MEDIA_TEST_REQ 0x10000u
#define HS_MEDIA_TEST_RESP 0x20000u
#define HS_MEDIA_TEST_DATA 0x30000u

typedef struct hs_media_test_mock
{
    uint32_t pending_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    uint32_t calls_open;
    uint32_t calls_close;
    uint32_t calls_ioctl;
    uint32_t calls_mmap;
    uint32_t calls_munmap;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll_completions;
    uint32_t calls_poll_events;
    int ioctl_status;
    uint8_t ioctl_fill_byte;
    uint32_t ioctl_out_len_override;
    uint64_t mmap_addr_value;
    uint64_t mmap_len_value;
    int mmap_status;
    int munmap_status;
    uint32_t events_pending;
    hs_common_virtio_media_event_rec_t next_event;
    hs_common_virtio_media_config_t next_config;
    uint32_t next_config_enabled;
    uint32_t calls_get_config;
    uint8_t event_payload[608];
    uint64_t last_token;
    void *last_ctx;
    uintptr_t last_handle;
    uint32_t last_session;
    uint32_t last_code;
    uint32_t last_dir;
    uint32_t last_in_len;
    uint8_t last_in[256];
    uint32_t last_mmap_offset;
    uint32_t last_mmap_flags;
    uint64_t last_munmap_addr;
} hs_media_test_mock_t;

static inline int hs_media_mock_ret(hs_media_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_MEDIA_PENDING;
    }
    return 0;
}

static inline void hs_media_test_defaults(hs_media_test_mock_t *m,
        hs_common_virtio_media_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->queue_size = 8;
    b->shm0_base = 0x80000;
    b->shm0_size = 0x10000;
    b->config.device_caps = 0x04000001u;
    b->config.device_type = 0;
    memcpy(b->config.card, "virtio-media", 12);
    m->ioctl_fill_byte = 0xcc;
    m->ioctl_status = 0;
    m->mmap_addr_value = 0x1000;
    m->mmap_len_value = 0x1000;
    m->mmap_status = 0;
    m->munmap_status = 0;
}

static inline int hs_media_mock_session_open(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint32_t session_id, uintptr_t *handle)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_open++;
    m->last_session = session_id;
    *handle = 0x100u + session_id;
    m->last_handle = *handle;
    return hs_media_mock_ret(m, token, ctx);
}

static inline int hs_media_mock_session_close(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uintptr_t handle)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_close++;
    m->last_handle = handle;
    return hs_media_mock_ret(m, token, ctx);
}

static inline int hs_media_mock_ioctl(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uintptr_t session_handle, uint32_t session_id, uint32_t code, uint32_t dir,
        const uint8_t *in, uint32_t in_len, uint8_t *out, uint32_t out_cap,
        uint32_t *out_len)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_ioctl++;
    m->last_handle = session_handle;
    m->last_session = session_id;
    m->last_code = code;
    m->last_dir = dir;
    m->last_in_len = in_len;
    uint32_t copy = in_len < sizeof(m->last_in) ? in_len : (uint32_t)sizeof(m->last_in);
    if(copy > 0 && in != NULL)
    {
        memcpy(m->last_in, in, copy);
    }
    if(m->ioctl_status != 0)
    {
        *out_len = 0;
        return m->ioctl_status;
    }
    uint32_t ol = m->ioctl_out_len_override != 0 ?
            m->ioctl_out_len_override : out_cap;
    for(uint32_t i = 0; i < ol && i < out_cap; i++)
    {
        out[i] = m->ioctl_fill_byte;
    }
    *out_len = ol;
    return hs_media_mock_ret(m, token, ctx);
}

static inline int hs_media_mock_mmap(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uintptr_t session_handle, uint32_t offset, uint32_t flags,
        uint64_t *driver_addr, uint64_t *len)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_mmap++;
    m->last_handle = session_handle;
    m->last_mmap_offset = offset;
    m->last_mmap_flags = flags;
    if(m->mmap_status != 0)
    {
        return m->mmap_status;
    }
    *driver_addr = m->mmap_addr_value;
    *len = m->mmap_len_value;
    return hs_media_mock_ret(m, token, ctx);
}

static inline int hs_media_mock_munmap(hs_common_virtio_media_t *dev, uint64_t token, void *ctx,
        uint64_t driver_addr)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_munmap++;
    m->last_munmap_addr = driver_addr;
    if(m->munmap_status != 0)
    {
        return m->munmap_status;
    }
    return hs_media_mock_ret(m, token, ctx);
}

static inline int hs_media_mock_poll_completions(hs_common_virtio_media_t *dev,
        void (*cb)(hs_common_virtio_media_t *dev, uint64_t, void *, int), hs_common_virtio_media_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_poll_completions++;
    if(m->pending_valid && cb != NULL)
    {
        m->pending_valid = 0;
        cb(poll_ctx, m->pending_token, m->pending_ctx, m->completion_status);
        return 1;
    }
    return 0;
}

static inline int hs_media_mock_poll_events(hs_common_virtio_media_t *dev,
        void (*cb)(hs_common_virtio_media_t *dev, const hs_common_virtio_media_event_rec_t *),
        hs_common_virtio_media_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_poll_events++;
    if(m->events_pending && cb != NULL)
    {
        m->events_pending = 0;
        if(m->next_event.payload_len > 0 &&
           m->next_event.payload_len <= sizeof(m->event_payload))
        {
            m->next_event.payload = m->event_payload;
        }
        cb(poll_ctx, &m->next_event);
        return 1;
    }
    return 0;
}

static inline int hs_media_mock_get_config(hs_common_virtio_media_t *dev, hs_common_virtio_media_config_t *cfg)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_get_config++;
    if(m->next_config_enabled)
    {
        *cfg = m->next_config;
    }
    return 0;
}

static inline void hs_media_mock_cancel(hs_common_virtio_media_t *dev, uint64_t token, void *ctx)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_media_mock_reset(hs_common_virtio_media_t *dev)
{
    hs_media_test_mock_t *m = (hs_media_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_media_test_ctx
{
    hs_common_virtio_media_t dev;
    hs_common_virtio_media_runtime_t rt;
    hs_common_virtio_media_backend_t backend;
    hs_media_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t q[2];
} hs_media_test_ctx_t;

static inline void hs_media_test_prepare(hs_media_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_media_test_defaults(&c->mock, &c->backend);
    c->backend.session_open = hs_media_mock_session_open;
    c->backend.session_close = hs_media_mock_session_close;
    c->backend.ioctl = hs_media_mock_ioctl;
    c->backend.mmap = hs_media_mock_mmap;
    c->backend.munmap = hs_media_mock_munmap;
    c->backend.get_config = hs_media_mock_get_config;
    c->backend.poll_completions = hs_media_mock_poll_completions;
    c->backend.poll_events = hs_media_mock_poll_events;
    c->backend.cancel = hs_media_mock_cancel;
    c->backend.reset = hs_media_mock_reset;
}

static inline bool hs_media_test_start(hs_media_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_media_test_prepare(c);
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    if(hs_common_virtio_media_init(&c->dev, &c->backend, &c->rt) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    if(hs_vt_negotiate_modern(&c->dev.base, &guest) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_m5_q_init(&c->q[0], &c->dev.base, &c->env, 0, 8);
    hs_m5_q_init(&c->q[1], &c->dev.base, &c->env, 1, 8);
    return true;
}

static inline uint32_t hs_media_test_dispatch_cmd(hs_media_test_ctx_t *c,
        uint32_t cmd, uint32_t rlen, uint32_t wlen)
{
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 0, cmd);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 4, 0);
    hs_m5_publish_desc(&c->q[0], &c->env, HS_MEDIA_TEST_REQ, rlen,
            HS_MEDIA_TEST_RESP, wlen);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

static inline uint32_t hs_media_test_open(hs_media_test_ctx_t *c)
{
    uint32_t used = hs_media_test_dispatch_cmd(c, VIRTIO_MEDIA_CMD_OPEN, 8, 16);
    if(used != 16 ||
       hs_m5_mem_rd32(&c->env, HS_MEDIA_TEST_RESP) != 0)
    {
        return 0;
    }
    return hs_m5_mem_rd32(&c->env, HS_MEDIA_TEST_RESP + 8);
}

static inline uint32_t hs_media_test_close(hs_media_test_ctx_t *c, uint32_t session)
{
    memset(c->env.mem.buf + HS_MEDIA_TEST_REQ, 0, 16);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 0, VIRTIO_MEDIA_CMD_CLOSE);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 8, session);
    hs_m5_publish_desc(&c->q[0], &c->env, HS_MEDIA_TEST_REQ, 16,
            HS_MEDIA_TEST_RESP, 8);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

static inline uint32_t hs_media_test_ioctl(hs_media_test_ctx_t *c,
        uint32_t session, uint32_t code, const uint8_t *in, uint32_t in_len,
        uint32_t out_cap)
{
    memset(c->env.mem.buf + HS_MEDIA_TEST_REQ, 0, 16 + in_len);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 0, VIRTIO_MEDIA_CMD_IOCTL);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 8, session);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 12, code);
    if(in != NULL && in_len > 0)
    {
        memcpy(c->env.mem.buf + HS_MEDIA_TEST_REQ + 16, in, in_len);
    }
    hs_m5_publish_desc(&c->q[0], &c->env, HS_MEDIA_TEST_REQ, 16 + in_len,
            HS_MEDIA_TEST_RESP, 8 + out_cap);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

static inline uint32_t hs_media_test_mmap(hs_media_test_ctx_t *c, uint32_t session,
        uint32_t flags, uint32_t offset)
{
    memset(c->env.mem.buf + HS_MEDIA_TEST_REQ, 0, 20);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 0, VIRTIO_MEDIA_CMD_MMAP);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 8, session);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 12, flags);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 16, offset);
    hs_m5_publish_desc(&c->q[0], &c->env, HS_MEDIA_TEST_REQ, 20,
            HS_MEDIA_TEST_RESP, 24);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

static inline uint32_t hs_media_test_munmap(hs_media_test_ctx_t *c, uint64_t addr)
{
    memset(c->env.mem.buf + HS_MEDIA_TEST_REQ, 0, 16);
    hs_m5_mem_wr32(&c->env, HS_MEDIA_TEST_REQ + 0, VIRTIO_MEDIA_CMD_MUNMAP);
    hs_m5_mem_wr64(&c->env, HS_MEDIA_TEST_REQ + 8, addr);
    hs_m5_publish_desc(&c->q[0], &c->env, HS_MEDIA_TEST_REQ, 16,
            HS_MEDIA_TEST_RESP, 8);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_used_len(&c->q[0], &c->env);
}

#endif // __HS_VIRTIO_MEDIA_TEST_COMMON_H__
