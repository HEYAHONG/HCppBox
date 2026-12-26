#ifndef __HS_VIRTIO_BLK_TEST_COMMON_H__
#define __HS_VIRTIO_BLK_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_BLK_TEST_CAPTURE_MAX 4096u
static uint32_t hs_blk_test_slot_seq[5];
static uint16_t hs_blk_test_avail_idx[5];

typedef struct hs_blk_test_mock
{
    hs_common_virtio_blk_backend_config_t cfg;
    hs_common_virtio_blk_backend_result_t result;
    uint32_t submit_mode; /* 0 direct result, 1 pending, 2 sync complete */
    uint32_t pending_token_valid;
    uint64_t pending_token;
    void *pending_ctx;
    uint32_t poll_ready;
    hs_common_virtio_blk_backend_result_t poll_result;
    uint64_t poll_append;
    uint64_t pending_append;
    uint32_t sync_complete_result;
    uint64_t sync_append;
    uint32_t auto_rw;
    uint8_t data_fill;
    uint8_t capture[HS_BLK_TEST_CAPTURE_MAX];
    uint32_t capture_len;
    uint32_t submit_calls;
    uint32_t cancel_calls;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint32_t set_cache_calls;
    uint32_t set_cache_fail;
    uint32_t last_cache_mode;
    uint32_t get_lifetime_calls;
    uint16_t lifetime_pre;
    uint16_t lifetime_a;
    uint16_t lifetime_b;
    uint32_t zone_type_mode;
    uint8_t zone_type_values[HS_COMMON_VIRTIO_BLK_MAX_ZONES];
    uint32_t zone_type_calls;
    uint64_t last_token;
    void *last_ctx;
    hs_common_virtio_blk_req_view_t last_view;
} hs_blk_test_mock_t;

static inline void hs_blk_mock_do_rw(hs_common_virtio_blk_t *dev, uint64_t token,
        const hs_common_virtio_blk_req_view_t *view, hs_blk_test_mock_t *m)
{
    if(!m->auto_rw)
    {
        return;
    }
    if(view->type == HS_COMMON_VIRTIO_BLK_T_OUT)
    {
        uint32_t len = view->data_len > HS_BLK_TEST_CAPTURE_MAX ?
                HS_BLK_TEST_CAPTURE_MAX : (uint32_t)view->data_len;
        m->capture_len = len;
        (void)hs_common_virtio_blk_req_read_locked(dev, token, 16,
                m->capture, len);
    }
    else if(view->type == HS_COMMON_VIRTIO_BLK_T_IN)
    {
        uint8_t buf[256];
        uint32_t off = 0;
        while(off < view->read_range_len)
        {
            uint32_t chunk = view->read_range_len - off;
            if(chunk > sizeof(buf)) chunk = sizeof(buf);
            for(uint32_t i = 0; i < chunk; i++)
                buf[i] = (uint8_t)(m->data_fill + off + i);
            (void)hs_common_virtio_blk_req_write_locked(dev, token,
                    view->read_range_offset + off, buf, chunk);
            off += chunk;
        }
    }
}

static inline hs_common_virtio_blk_backend_result_t hs_blk_mock_submit(
        hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_req_view_t *view, uint64_t token, void *ctx)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->submit_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_view = *view;
    if(m->submit_mode == 1)
    {
        m->pending_token_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_BLK_BACKEND_PENDING;
    }
    hs_blk_mock_do_rw(dev, token, view, m);
    if(m->submit_mode == 2)
    {
        uint64_t ap = m->sync_append;
        if(view->type == HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND && !m->sync_complete_result)
        {
            /* 默认 append_sector 使用 view->sector + ...? */
        }
        hs_common_virtio_blk_req_complete_locked(dev, token, ctx,
                (hs_common_virtio_blk_backend_result_t)m->sync_complete_result, ap);
        return HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    }
    return m->result;
}

static inline void hs_blk_mock_get_lifetime(hs_common_virtio_blk_t *dev,
        uint16_t *pre_eol_info, uint16_t *typ_a, uint16_t *typ_b)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->get_lifetime_calls++;
    *pre_eol_info = m->lifetime_pre;
    *typ_a = m->lifetime_a;
    *typ_b = m->lifetime_b;
}

static inline bool hs_blk_mock_set_cache_mode(hs_common_virtio_blk_t *dev,
        bool writeback)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->set_cache_calls++;
    if(m->set_cache_fail)
    {
        return false;
    }
    m->last_cache_mode = writeback ? 1u : 0u;
    return true;
}

static inline uint8_t hs_blk_mock_zone_type(hs_common_virtio_blk_t *dev,
        uint32_t zone_index)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->zone_type_calls++;
    if(m->zone_type_mode == 1 && zone_index < HS_COMMON_VIRTIO_BLK_MAX_ZONES)
    {
        return m->zone_type_values[zone_index];
    }
    if(m->cfg.zoned_model == HS_COMMON_VIRTIO_BLK_Z_HM)
        return HS_COMMON_VIRTIO_BLK_ZT_SWR;
    return HS_COMMON_VIRTIO_BLK_ZT_SWP;
}

static inline void hs_blk_mock_cancel(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->pending_token_valid = 0;
    (void)dev;
}

static inline void hs_blk_mock_poll(hs_common_virtio_blk_t *dev)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    if(m->pending_token_valid && m->poll_ready)
    {
        hs_blk_mock_do_rw(dev, m->pending_token, &m->last_view, m);
        hs_common_virtio_blk_req_view_t view = m->last_view;
        m->last_view = view;
        m->pending_token_valid = 0;
        hs_common_virtio_blk_req_complete_locked(dev, m->pending_token,
                m->pending_ctx, m->poll_result,
                m->poll_result == HS_COMMON_VIRTIO_BLK_BACKEND_OK ? m->poll_append : 0);
    }
}

static inline void hs_blk_mock_reset(hs_common_virtio_blk_t *dev)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
    (void)dev;
}

static inline void hs_blk_mock_deinit(hs_common_virtio_blk_t *dev)
{
    hs_blk_test_mock_t *m = (hs_blk_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline void hs_blk_default_config(hs_common_virtio_blk_backend_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->capacity_sectors = 0x100;
    cfg->size_max = 4096;
    cfg->seg_max = 32;
    cfg->geometry_valid = 1;
    cfg->geometry_cylinders = 16;
    cfg->geometry_heads = 2;
    cfg->geometry_sectors = 8;
    cfg->blk_size = 512;
    cfg->topology_valid = 1;
    cfg->physical_block_exp = 1;
    cfg->alignment_offset = 2;
    cfg->min_io_size = 4;
    cfg->opt_io_size = 8;
    cfg->read_only = 0;
    cfg->supports_flush = 1;
    cfg->supports_config_wce = 1;
    cfg->initial_writeback = 1;
    cfg->num_queues = 2;
    cfg->supports_discard = 1;
    cfg->max_discard_sectors = 8;
    cfg->max_discard_seg = 2;
    cfg->discard_sector_alignment = 1;
    cfg->supports_write_zeroes = 1;
    cfg->max_write_zeroes_sectors = 8;
    cfg->max_write_zeroes_seg = 2;
    cfg->write_zeroes_may_unmap = 1;
    cfg->supports_lifetime = 1;
    cfg->supports_secure_erase = 1;
    cfg->max_secure_erase_sectors = 8;
    cfg->max_secure_erase_seg = 2;
    cfg->secure_erase_sector_alignment = 1;
    cfg->zoned_model = HS_COMMON_VIRTIO_BLK_Z_NONE;
    cfg->supports_req_flags = 1;
    cfg->supports_req_flags_fua = 1;
    memcpy(cfg->id, "TESTDISK", 9);
}

static inline hs_common_virtio_error_t hs_blk_setup_internal(
        hs_common_virtio_blk_t *dev, hs_vt_env_t *env, hs_blk_test_mock_t *mock,
        hs_common_virtio_blk_backend_t *backend, uint32_t version,
        const hs_common_virtio_blk_backend_config_t *cfg, bool with_zone_type)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    if(cfg != NULL) mock->cfg = *cfg;
    else hs_blk_default_config(&mock->cfg);
    mock->result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    mock->poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    mock->lifetime_pre = 1; mock->lifetime_a = 5; mock->lifetime_b = 7;
    memset(backend, 0, sizeof(*backend));
    backend->usr = mock;
    backend->config = &mock->cfg;
    backend->submit = hs_blk_mock_submit;
    backend->get_lifetime = hs_blk_mock_get_lifetime;
    backend->set_cache_mode = hs_blk_mock_set_cache_mode;
    if(with_zone_type) backend->zone_type = hs_blk_mock_zone_type;
    backend->cancel = hs_blk_mock_cancel;
    backend->poll = hs_blk_mock_poll;
    backend->reset = hs_blk_mock_reset;
    backend->deinit = hs_blk_mock_deinit;
    for(uint32_t i = 0; i < 5; i++)
    {
        hs_blk_test_slot_seq[i] = 0;
        hs_blk_test_avail_idx[i] = 0;
    }
    hs_common_virtio_blk_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_blk_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_blk_setup(
        hs_common_virtio_blk_t *dev, hs_vt_env_t *env, hs_blk_test_mock_t *mock,
        hs_common_virtio_blk_backend_t *backend, uint32_t version,
        const hs_common_virtio_blk_backend_config_t *cfg)
{
    return hs_blk_setup_internal(dev, env, mock, backend, version, cfg, true);
}

static inline hs_common_virtio_error_t hs_blk_setup_no_zone_type(
        hs_common_virtio_blk_t *dev, hs_vt_env_t *env, hs_blk_test_mock_t *mock,
        hs_common_virtio_blk_backend_t *backend, uint32_t version,
        const hs_common_virtio_blk_backend_config_t *cfg)
{
    return hs_blk_setup_internal(dev, env, mock, backend, version, cfg, false);
}

static inline bool hs_blk_queues(hs_common_virtio_blk_t *dev, uint32_t count)
{
    for(uint32_t q = 0; q < count; q++)
        if(hs_vt_q_setup_split(&dev->base, q, 32) == NULL) return false;
    return true;
}

static inline void hs_blk_publish_at(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint32_t ring_slot, uint32_t desc_slot, uint16_t new_idx,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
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
    hs_vt_q_split_publish(m, qidx, ring_slot, head, new_idx);
}

static inline void hs_blk_test_reset_pub(uint32_t qidx)
{
    if(qidx < 5u)
    {
        hs_blk_test_slot_seq[qidx] = 0;
        hs_blk_test_avail_idx[qidx] = 0;
    }
}
static inline void hs_blk_test_reset_pub_all(void)
{
    for(uint32_t i = 0; i < 5u; i++)
    {
        hs_blk_test_slot_seq[i] = 0;
        hs_blk_test_avail_idx[i] = 0;
    }
}

static inline void hs_blk_publish_next(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    uint32_t desc_slot = hs_blk_test_slot_seq[qidx] % 16u;
    uint32_t ring_slot = (uint32_t)(hs_blk_test_avail_idx[qidx] % 32u);
    hs_blk_test_slot_seq[qidx]++;
    hs_blk_test_avail_idx[qidx]++;
    hs_blk_publish_at(m, qidx, ring_slot, desc_slot, hs_blk_test_avail_idx[qidx],
            out_addr, out_len, in_addr, in_len);
}

static inline void hs_blk_submit(hs_common_virtio_blk_t *dev, hs_vt_env_t *env,
        uint32_t qidx, uint64_t out_addr, uint32_t out_len, uint64_t in_addr,
        uint32_t in_len)
{
    hs_blk_publish_next(&env->mem, qidx, out_addr, out_len, in_addr, in_len);
    hs_vt_notify(&dev->base, qidx);
    (void)hs_vt_loop(&dev->base);
}

static inline void hs_blk_build_hdr(hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t type, uint32_t flags, uint64_t sector)
{
    uint8_t buf[16];
    hs_common_virtio_encode_u32(buf, type, false);
    hs_common_virtio_encode_u32(buf + 4, flags, false);
    hs_common_virtio_encode_u64(buf + 8, sector, false);
    hs_virtio_test_mem_store_bytes(m, addr, buf, 16);
}

static inline void hs_blk_build_segments(hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t type, uint32_t count, const uint64_t *sectors,
        const uint32_t *nums, const uint32_t *flags)
{
    hs_blk_build_hdr(m, addr, type, 0, 0);
    for(uint32_t i = 0; i < count; i++)
    {
        uint8_t seg[16];
        hs_common_virtio_encode_u64(seg, sectors != NULL ? sectors[i] : 0, false);
        hs_common_virtio_encode_u32(seg + 8, nums != NULL ? nums[i] : 0, false);
        hs_common_virtio_encode_u32(seg + 12, flags != NULL ? flags[i] : 0, false);
        hs_virtio_test_mem_store_bytes(m, addr + 16u + i * 16u, seg, 16);
    }
}

static inline uint8_t hs_blk_last_status(const hs_virtio_test_mem_t *m,
        uint64_t in_addr, uint32_t wlen)
{
    return m->buf[in_addr + wlen - 1u];
}

static inline uint64_t hs_blk_u64_cfg(hs_common_virtio_blk_t *dev, uint32_t off)
{
    uint8_t lo[4] = {0}, hi[4] = {0};
    (void)hs_common_virtio_device_config_read(&dev->base, off, lo, 4, false);
    (void)hs_common_virtio_device_config_read(&dev->base, off + 4, hi, 4, false);
    return (uint64_t)hs_common_virtio_decode_u32(lo, false) |
           ((uint64_t)hs_common_virtio_decode_u32(hi, false) << 32);
}
static inline uint32_t hs_blk_u32_cfg(hs_common_virtio_blk_t *dev, uint32_t off)
{
    uint8_t b[4] = {0};
    (void)hs_common_virtio_device_config_read(&dev->base, off, b, 4, false);
    return hs_common_virtio_decode_u32(b, false);
}


static inline hs_common_virtio_error_t hs_blk_negotiate_split_all(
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
