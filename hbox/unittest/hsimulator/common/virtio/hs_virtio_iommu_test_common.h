#ifndef __HS_VIRTIO_IOMMU_TEST_COMMON_H__
#define __HS_VIRTIO_IOMMU_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_IOMMU_TEST_REQ 0x10000u
#define HS_IOMMU_TEST_RESP 0x20000u

typedef struct hs_iommu_test_mock
{
    uint32_t pending_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    int fail_status;
    int endpoint_exists_mode;
    uint32_t calls_attach;
    uint32_t calls_detach;
    uint32_t calls_map;
    uint32_t calls_unmap;
    uint32_t calls_probe;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll;
    uint32_t calls_poll_faults;
    uint32_t endpoint_exists_calls;
    uint32_t probe_prop_count;
    hs_common_virtio_iommu_probe_prop_t probe_props[8];
    uint64_t last_token;
    void *last_ctx;
    uint32_t last_domain;
    uint32_t last_endpoint;
    uint64_t last_start, last_end, last_phys;
    uint32_t last_flags;
    uint64_t unmap_start, unmap_end;
    uint32_t unmap_calls_for_range;
} hs_iommu_test_mock_t;

static inline int hs_iommu_mock_ret(hs_iommu_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_IOMMU_PENDING;
    }
    return m->fail_status;
}

static inline void hs_iommu_test_defaults(hs_iommu_test_mock_t *m,
        hs_common_virtio_iommu_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->requestq_size = 8;
    b->eventq_size = 8;
    b->caps.page_size_mask = (1ULL << 12) | (1ULL << 21) | (1ULL << 63);
    b->caps.input_range_valid = 1;
    b->caps.domain_range_valid = 1;
    b->caps.map_unmap = 1;
    b->caps.bypass = 0;
    b->caps.probe = 1;
    b->caps.mmio = 1;
    b->caps.bypass_config = 1;
    b->caps.input_start = 0;
    b->caps.input_end = 0xffffffffffffffffULL;
    b->caps.domain_start = 0;
    b->caps.domain_end = 0xffffffffu;
    b->caps.probe_size = 64;
    b->caps.initial_bypass = 0;
    m->endpoint_exists_mode = 1;
}

static inline int hs_iommu_mock_endpoint_exists(hs_common_virtio_iommu_t *dev, uint32_t endpoint)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    (void)endpoint;
    m->endpoint_exists_calls++;
    if(m->endpoint_exists_mode == 2)
    {
        return -1;
    }
    return m->endpoint_exists_mode;
}

static inline int hs_iommu_mock_attach(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
        uint32_t endpoint, uint32_t domain, uint32_t flags)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_attach++;
    m->last_endpoint = endpoint;
    m->last_domain = domain;
    m->last_flags = flags;
    return hs_iommu_mock_ret(m, token, ctx);
}

static inline int hs_iommu_mock_detach(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
        uint32_t endpoint, uint32_t domain)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_detach++;
    m->last_endpoint = endpoint;
    m->last_domain = domain;
    return hs_iommu_mock_ret(m, token, ctx);
}

static inline int hs_iommu_mock_map(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
        uint32_t domain, uint64_t virt_start, uint64_t virt_end,
        uint64_t phys_start, uint32_t flags)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_map++;
    m->last_domain = domain;
    m->last_start = virt_start;
    m->last_end = virt_end;
    m->last_phys = phys_start;
    m->last_flags = flags;
    return hs_iommu_mock_ret(m, token, ctx);
}

static inline int hs_iommu_mock_unmap(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
        uint32_t domain, uint64_t virt_start, uint64_t virt_end)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_unmap++;
    m->last_domain = domain;
    m->unmap_start = virt_start;
    m->unmap_end = virt_end;
    m->unmap_calls_for_range++;
    return hs_iommu_mock_ret(m, token, ctx);
}

static inline int hs_iommu_mock_probe(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
        uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
        uint32_t max_props, uint32_t *count)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_probe++;
    m->last_endpoint = endpoint;
    uint32_t n = m->probe_prop_count;
    if(n > max_props)
    {
        n = max_props;
    }
    for(uint32_t i = 0; i < n; i++)
    {
        props[i] = m->probe_props[i];
    }
    *count = n;
    return hs_iommu_mock_ret(m, token, ctx);
}

static inline int hs_iommu_mock_poll_completions(hs_common_virtio_iommu_t *dev,
        void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t, void *, int), hs_common_virtio_iommu_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_poll++;
    if(m->pending_valid && cb != NULL)
    {
        m->pending_valid = 0;
        cb(poll_ctx, m->pending_token, m->pending_ctx, m->completion_status);
        return 1;
    }
    return 0;
}

static inline int hs_iommu_mock_poll_faults(hs_common_virtio_iommu_t *dev,
        void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *),
        hs_common_virtio_iommu_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_poll_faults++;
    (void)cb;
    (void)poll_ctx;
    return 0;
}

static inline void hs_iommu_mock_cancel(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_iommu_mock_reset(hs_common_virtio_iommu_t *dev)
{
    hs_iommu_test_mock_t *m = (hs_iommu_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_iommu_test_ctx
{
    hs_common_virtio_iommu_t dev;
    hs_common_virtio_iommu_runtime_t rt;
    hs_common_virtio_iommu_backend_t backend;
    hs_iommu_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t q[2];
} hs_iommu_test_ctx_t;

static inline void hs_iommu_test_prepare(hs_iommu_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_iommu_test_defaults(&c->mock, &c->backend);
    c->backend.endpoint_exists = hs_iommu_mock_endpoint_exists;
    c->backend.attach = hs_iommu_mock_attach;
    c->backend.detach = hs_iommu_mock_detach;
    c->backend.map = hs_iommu_mock_map;
    c->backend.unmap = hs_iommu_mock_unmap;
    c->backend.probe = hs_iommu_mock_probe;
    c->backend.poll_completions = hs_iommu_mock_poll_completions;
    c->backend.poll_faults = hs_iommu_mock_poll_faults;
    c->backend.cancel = hs_iommu_mock_cancel;
    c->backend.reset = hs_iommu_mock_reset;
}

static inline bool hs_iommu_test_start(hs_iommu_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    if(hs_common_virtio_iommu_init(&c->dev, &c->backend, &c->rt) != HS_COMMON_VIRTIO_OK)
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

static inline void hs_iommu_build_attach(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint32_t endpoint, uint32_t flags, uint32_t reserved)
{
    uint8_t *p = c->env.mem.buf + HS_IOMMU_TEST_REQ;
    memset(p, 0, 128);
    p[0] = VIRTIO_IOMMU_T_ATTACH;
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 4, domain);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 8, endpoint);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 12, flags);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 16, reserved);
}

static inline void hs_iommu_build_detach(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint32_t endpoint)
{
    uint8_t *p = c->env.mem.buf + HS_IOMMU_TEST_REQ;
    memset(p, 0, 128);
    p[0] = VIRTIO_IOMMU_T_DETACH;
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 4, domain);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 8, endpoint);
}

static inline void hs_iommu_build_map(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint64_t vs, uint64_t ve, uint64_t phys, uint32_t flags)
{
    uint8_t *p = c->env.mem.buf + HS_IOMMU_TEST_REQ;
    memset(p, 0, 128);
    p[0] = VIRTIO_IOMMU_T_MAP;
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 4, domain);
    hs_m5_mem_wr64(&c->env, HS_IOMMU_TEST_REQ + 8, vs);
    hs_m5_mem_wr64(&c->env, HS_IOMMU_TEST_REQ + 16, ve);
    hs_m5_mem_wr64(&c->env, HS_IOMMU_TEST_REQ + 24, phys);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 32, flags);
}

static inline void hs_iommu_build_unmap(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint64_t vs, uint64_t ve, uint32_t reserved)
{
    uint8_t *p = c->env.mem.buf + HS_IOMMU_TEST_REQ;
    memset(p, 0, 128);
    p[0] = VIRTIO_IOMMU_T_UNMAP;
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 4, domain);
    hs_m5_mem_wr64(&c->env, HS_IOMMU_TEST_REQ + 8, vs);
    hs_m5_mem_wr64(&c->env, HS_IOMMU_TEST_REQ + 16, ve);
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 24, reserved);
}

static inline void hs_iommu_build_probe(hs_iommu_test_ctx_t *c, uint32_t endpoint)
{
    uint8_t *p = c->env.mem.buf + HS_IOMMU_TEST_REQ;
    memset(p, 0, 128);
    p[0] = VIRTIO_IOMMU_T_PROBE;
    hs_m5_mem_wr32(&c->env, HS_IOMMU_TEST_REQ + 4, endpoint);
}

static inline uint16_t hs_iommu_submit(hs_iommu_test_ctx_t *c, uint32_t rlen,
        uint32_t wlen, bool notify)
{
    hs_m5_publish_desc(&c->q[0], &c->env, HS_IOMMU_TEST_REQ, rlen,
            HS_IOMMU_TEST_RESP, wlen);
    if(notify)
    {
        hs_vt_notify(&c->dev.base, 0);
    }
    return c->q[0].used_slot;
}

static inline uint32_t hs_iommu_tail_dispatch(hs_iommu_test_ctx_t *c,
        uint32_t rlen)
{
    hs_iommu_submit(c, rlen, 4, true);
    hs_vt_loop(&c->dev.base);
    return hs_m5_mem_rd8(&c->env, HS_IOMMU_TEST_RESP);
}

static inline uint32_t hs_iommu_attach(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint32_t endpoint, uint32_t flags)
{
    hs_iommu_build_attach(c, domain, endpoint, flags, 0);
    return hs_iommu_tail_dispatch(c, 20);
}

static inline uint32_t hs_iommu_map(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint64_t vs, uint64_t ve, uint64_t phys, uint32_t flags)
{
    hs_iommu_build_map(c, domain, vs, ve, phys, flags);
    return hs_iommu_tail_dispatch(c, 36);
}

static inline uint32_t hs_iommu_unmap(hs_iommu_test_ctx_t *c, uint32_t domain,
        uint64_t vs, uint64_t ve)
{
    hs_iommu_build_unmap(c, domain, vs, ve, 0);
    return hs_iommu_tail_dispatch(c, 28);
}

static inline uint32_t hs_iommu_probe_dispatch(hs_iommu_test_ctx_t *c,
        uint32_t endpoint)
{
    hs_iommu_build_probe(c, endpoint);
    uint32_t wlen = c->dev.caps.probe_size + 4u;
    hs_iommu_submit(c, 72, wlen, true);
    hs_vt_loop(&c->dev.base);
    return hs_m5_mem_rd8(&c->env, HS_IOMMU_TEST_RESP + c->dev.caps.probe_size);
}

#endif // __HS_VIRTIO_IOMMU_TEST_COMMON_H__
