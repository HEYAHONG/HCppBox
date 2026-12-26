#ifndef __HS_VIRTIO_MEM_TEST_COMMON_H__
#define __HS_VIRTIO_MEM_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_mem_test_mock
{
    hs_common_virtio_mem_backend_config_t cfg;
    hs_common_virtio_mem_backend_result_t set_result;
    uint32_t unplug_all_result;
    hs_common_virtio_mem_backend_result_t pending_complete_result;
    uint32_t pending;
    uint32_t poll_ready;
    uint64_t pending_token;
    void *pending_ctx;
    uint32_t set_calls;
    uint32_t unplug_all_calls;
    uint32_t cancel_calls;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint32_t suspend_calls;
    uint32_t resume_calls;
    uint64_t last_addr;
    uint16_t last_nb;
    uint32_t last_plug;
    uint64_t last_token;
    uint64_t system_reset_token;
    void *system_reset_ctx;
} hs_mem_test_mock_t;

static inline hs_common_virtio_mem_backend_result_t hs_mem_mock_set_blocks(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint16_t nb_blocks, bool plug)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->set_calls++;
    m->last_addr = addr;
    m->last_nb = nb_blocks;
    m->last_plug = plug ? 1u : 0u;
    m->last_token = token;
    if(m->set_result == HS_COMMON_VIRTIO_MEM_BACKEND_PENDING)
    {
        m->pending = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
    }
    (void)dev;
    return m->set_result;
}

static inline hs_common_virtio_mem_backend_result_t hs_mem_mock_unplug_all(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->unplug_all_calls++;
    m->last_token = token;
    if(token == 0)
    {
        m->system_reset_token = token;
        m->system_reset_ctx = ctx;
        return (hs_common_virtio_mem_backend_result_t)m->unplug_all_result;
    }
    if(m->unplug_all_result == (uint32_t)HS_COMMON_VIRTIO_MEM_BACKEND_PENDING)
    {
        m->pending = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
    }
    (void)dev;
    return (hs_common_virtio_mem_backend_result_t)m->unplug_all_result;
}

static inline void hs_mem_mock_cancel(hs_common_virtio_mem_t *dev,
        uint64_t token, void *ctx)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_token = token;
    m->pending = 0;
    (void)dev;
    (void)ctx;
}

static inline void hs_mem_mock_poll(hs_common_virtio_mem_t *dev)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    if(m->pending && m->poll_ready)
    {
        m->pending = 0;
        hs_common_virtio_mem_req_complete_locked(dev, m->pending_token,
                m->pending_ctx, m->pending_complete_result);
    }
}

static inline void hs_mem_mock_reset(hs_common_virtio_mem_t *dev)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
    (void)dev;
}

static inline void hs_mem_mock_suspend(hs_common_virtio_mem_t *dev)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->suspend_calls++;
    (void)dev;
}

static inline void hs_mem_mock_resume(hs_common_virtio_mem_t *dev)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->resume_calls++;
    (void)dev;
}

static inline void hs_mem_mock_deinit(hs_common_virtio_mem_t *dev)
{
    hs_mem_test_mock_t *m = (hs_mem_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline void hs_mem_default_config(hs_common_virtio_mem_backend_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->block_size = 0x1000u;
    cfg->node_id = 5;
    cfg->node_id_valid = 1;
    cfg->addr = 0x100000u;
    cfg->region_size = 0x4000u;
    cfg->usable_region_size = 0x2000u;
    cfg->requested_size = 0x2000u;
    cfg->unplugged_inaccessible = 1;
    cfg->require_unplugged_inaccessible = 0;
    cfg->supports_persistent_suspend = 1;
}

static inline hs_common_virtio_error_t hs_mem_setup(
        hs_common_virtio_mem_t *dev, hs_vt_env_t *env, hs_mem_test_mock_t *mock,
        hs_common_virtio_mem_backend_t *backend, uint32_t version,
        const hs_common_virtio_mem_backend_config_t *cfg)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    if(cfg != NULL) mock->cfg = *cfg;
    else hs_mem_default_config(&mock->cfg);
    mock->set_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    mock->unplug_all_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    mock->pending_complete_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    memset(backend, 0, sizeof(*backend));
    backend->usr = mock;
    backend->config = &mock->cfg;
    backend->set_blocks = hs_mem_mock_set_blocks;
    backend->unplug_all = hs_mem_mock_unplug_all;
    backend->cancel = hs_mem_mock_cancel;
    backend->poll = hs_mem_mock_poll;
    backend->reset = hs_mem_mock_reset;
    backend->suspend = hs_mem_mock_suspend;
    backend->resume = hs_mem_mock_resume;
    backend->deinit = hs_mem_mock_deinit;
    hs_common_virtio_mem_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_mem_init(dev, backend, &rt);
}

static inline void hs_mem_req_store(hs_virtio_test_mem_t *m, uint64_t addr,
        uint16_t type, uint64_t data_addr, uint16_t nb)
{
    uint8_t buf[24];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u16(buf, type, false);
    hs_common_virtio_encode_u64(buf + 8, data_addr, false);
    hs_common_virtio_encode_u16(buf + 16, nb, false);
    hs_virtio_test_mem_store_bytes(m, addr, buf, sizeof(buf));
}

static inline void hs_mem_publish_req(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint32_t slot, uint64_t out_addr, uint32_t out_len, uint64_t in_addr,
        uint32_t in_len)
{
    uint64_t desc = hs_vt_q_base(qidx, 0);
    uint32_t d = slot * 2u;
    uint32_t di = d + 1u;
    hs_vt_split_desc(m, desc, d, out_addr, out_len,
            out_len > 0 ? HS_COMMON_VIRTIO_DESC_F_NEXT : 0, di);
    hs_vt_split_desc(m, desc, di, in_addr, in_len, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, qidx, slot, (uint16_t)d, (uint16_t)(slot + 1u));
}

static inline uint16_t hs_mem_resp_type(const hs_virtio_test_mem_t *m, uint64_t addr)
{
    return hs_common_virtio_decode_u16(m->buf + addr, false);
}

static inline uint16_t hs_mem_resp_state(const hs_virtio_test_mem_t *m, uint64_t addr)
{
    return hs_common_virtio_decode_u16(m->buf + addr + 8, false);
}

static inline uint32_t hs_mem_cfg_u32(hs_common_virtio_mem_t *dev, uint32_t off)
{
    uint8_t b[4] = {0,0,0,0};
    (void)hs_common_virtio_device_config_read(&dev->base, off, b, 4, false);
    return hs_common_virtio_decode_u32(b, false);
}

static inline uint64_t hs_mem_cfg_u64(hs_common_virtio_mem_t *dev, uint32_t off)
{
    uint8_t lo[4] = {0}, hi[4] = {0};
    (void)hs_common_virtio_device_config_read(&dev->base, off, lo, 4, false);
    (void)hs_common_virtio_device_config_read(&dev->base, off + 4, hi, 4, false);
    return (uint64_t)hs_common_virtio_decode_u32(lo, false) |
           ((uint64_t)hs_common_virtio_decode_u32(hi, false) << 32);
}


static inline hs_common_virtio_error_t hs_mem_negotiate_split_all(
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
