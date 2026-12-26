#ifndef __HS_VIRTIO_SCSI_TEST_COMMON_H__
#define __HS_VIRTIO_SCSI_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_SCSI_TEST_DATA_MAX 1024u
static uint32_t hs_scsi_test_slot_seq[5];
static uint16_t hs_scsi_test_avail_idx[5];

typedef struct hs_scsi_test_mock
{
    hs_common_virtio_scsi_backend_config_t cfg;
    uint8_t lun_exists;
    uint8_t lun_info_canonical_only;
    uint8_t inquiry_type;
    uint32_t submit_mode; /* 0 done, 1 pending, 2 error */
    hs_common_virtio_scsi_cmd_result_t result;
    uint32_t auto_data_in_len;
    uint32_t write_datain;
    uint8_t datain_fill;
    uint32_t write_sense;
    uint8_t sense_fill;
    uint32_t write_pi_in;
    uint8_t pi_fill;
    uint32_t read_dataout_capture;
    uint8_t dataout_capture[HS_SCSI_TEST_DATA_MAX];
    uint32_t pending_token_valid;
    uint64_t pending_token;
    void *pending_ctx;
    uint32_t poll_ready;
    hs_common_virtio_scsi_cmd_result_t poll_result;
    uint32_t submit_calls;
    uint32_t cancel_calls;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint64_t last_token;
    void *last_ctx;
    hs_common_virtio_scsi_req_view_t last_view;
    uint32_t tmf_mode; /* 0 ok,1 pending,2 error */
    uint32_t tmf_response_set;
    uint8_t tmf_response;
    uint32_t tmf_calls;
    hs_common_virtio_scsi_ctrl_view_t last_ctrl_view;
    uint32_t an_mode;
    uint32_t an_response_set;
    uint8_t an_response;
    uint32_t an_supported;
    uint32_t an_calls;
    uint32_t an_pending_token_valid;
    uint64_t an_pending_token;
    void *an_pending_ctx;
    uint32_t an_poll_ready;
    uint8_t an_poll_response;
    uint32_t an_poll_event_actual;
    uint8_t issuer_lun[8];
    uint32_t lun_info_calls;
} hs_scsi_test_mock_t;

static inline bool hs_scsi_mock_lun_info(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], hs_common_virtio_scsi_lun_info_t *info)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->lun_info_calls++;
    memcpy(m->issuer_lun, lun, 8);
    memset(info, 0, sizeof(*info));
    if(m->lun_info_canonical_only)
    {
        bool canonical = lun[0] == 1u && lun[2] == 0 && lun[3] == 0 &&
                lun[4] == 0 && lun[5] == 0 && lun[6] == 0 && lun[7] == 0;
        info->exists = (m->lun_exists && canonical) ? 1u : 0u;
    }
    else
    {
        info->exists = m->lun_exists;
    }
    info->inquiry_type = m->inquiry_type;
    return true;
}

static inline hs_common_virtio_scsi_backend_status_t hs_scsi_mock_submit(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_req_view_t *view, uint64_t token, void *ctx)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->submit_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_view = *view;
    if(m->submit_mode == 1)
    {
        m->pending_token_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING;
    }
    if(m->submit_mode == 2)
    {
        return HS_COMMON_VIRTIO_SCSI_BACKEND_ERROR;
    }
    hs_common_virtio_scsi_cmd_result_t result = m->result;
    if(m->write_sense && result.sense_len > 0)
    {
        uint8_t buf[128];
        uint32_t n = result.sense_len > 128 ? 128 : result.sense_len;
        memset(buf, m->sense_fill, sizeof(buf));
        (void)hs_common_virtio_scsi_req_write_sense_locked(dev, token, 0, buf, n);
    }
    if(m->write_pi_in && view->pi_bytesin > 0)
    {
        uint8_t buf[64];
        uint32_t n = view->pi_bytesin > 64 ? 64 : view->pi_bytesin;
        memset(buf, m->pi_fill, sizeof(buf));
        (void)hs_common_virtio_scsi_req_write_pi_in_locked(dev, token, 0, buf, n);
    }
    if(m->write_datain && result.data_in_len > 0)
    {
        uint8_t buf[256];
        uint32_t n = result.data_in_len > 256 ? 256 : result.data_in_len;
        for(uint32_t i = 0; i < n; i++) buf[i] = (uint8_t)(m->datain_fill + i);
        (void)hs_common_virtio_scsi_req_write_datain_locked(dev, token, 0, buf, n);
    }
    if(m->read_dataout_capture && view->dataout_len > 0)
    {
        uint32_t n = view->dataout_len > HS_SCSI_TEST_DATA_MAX ?
                HS_SCSI_TEST_DATA_MAX : view->dataout_len;
        (void)hs_common_virtio_scsi_req_read_dataout_locked(dev, token, 0,
                m->dataout_capture, n);
    }
    if(m->auto_data_in_len)
    {
        result.data_in_len = view->datain_len;
    }
    hs_common_virtio_scsi_req_complete_locked(dev, token, ctx, &result);
    return HS_COMMON_VIRTIO_SCSI_BACKEND_OK;
}

static inline hs_common_virtio_scsi_backend_status_t hs_scsi_mock_tmf(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_ctrl_view_t *view, uint64_t token, void *ctx,
        uint8_t *response)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->tmf_calls++;
    m->last_ctrl_view = *view;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->tmf_mode == 1)
    {
        m->pending_token_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        m->poll_ready = 0;
        return HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING;
    }
    if(m->tmf_mode == 2)
    {
        return HS_COMMON_VIRTIO_SCSI_BACKEND_ERROR;
    }
    if(m->tmf_response_set)
    {
        *response = m->tmf_response;
    }
    (void)dev;
    return HS_COMMON_VIRTIO_SCSI_BACKEND_OK;
}

static inline hs_common_virtio_scsi_backend_status_t hs_scsi_mock_an(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_ctrl_view_t *view, uint64_t token, void *ctx,
        uint32_t *event_actual, uint8_t *response)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->an_calls++;
    m->last_ctrl_view = *view;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->an_mode == 1)
    {
        m->an_pending_token_valid = 1;
        m->an_pending_token = token;
        m->an_pending_ctx = ctx;
        return HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING;
    }
    if(m->an_mode == 2)
    {
        return HS_COMMON_VIRTIO_SCSI_BACKEND_ERROR;
    }
    *event_actual = m->an_supported;
    if(m->an_response_set)
    {
        *response = m->an_response;
    }
    (void)dev;
    return HS_COMMON_VIRTIO_SCSI_BACKEND_OK;
}

static inline void hs_scsi_mock_cancel(hs_common_virtio_scsi_t *dev,
        uint64_t token, void *ctx)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->pending_token_valid = 0;
    (void)dev;
}

static inline void hs_scsi_mock_poll(hs_common_virtio_scsi_t *dev)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    if(m->pending_token_valid && m->poll_ready)
    {
        m->pending_token_valid = 0;
        hs_common_virtio_scsi_cmd_result_t result = m->poll_result;
        if(m->auto_data_in_len)
        {
            result.data_in_len = m->last_view.datain_len;
        }
        if(m->write_datain && result.data_in_len > 0)
        {
            uint8_t buf[256];
            uint32_t n = result.data_in_len > 256 ? 256 : result.data_in_len;
            for(uint32_t i = 0; i < n; i++) buf[i] = (uint8_t)(m->datain_fill + i);
            (void)hs_common_virtio_scsi_req_write_datain_locked(dev,
                    m->pending_token, 0, buf, n);
        }
        hs_common_virtio_scsi_req_complete_locked(dev, m->pending_token,
                m->pending_ctx, &result);
    }
    if(m->an_pending_token_valid && m->an_poll_ready)
    {
        m->an_pending_token_valid = 0;
        hs_common_virtio_scsi_ctrl_complete_locked(dev, m->an_pending_token,
                m->an_pending_ctx, m->an_poll_response, m->an_poll_event_actual);
    }
}

static inline void hs_scsi_mock_reset(hs_common_virtio_scsi_t *dev)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
    (void)dev;
}

static inline void hs_scsi_mock_deinit(hs_common_virtio_scsi_t *dev)
{
    hs_scsi_test_mock_t *m = (hs_scsi_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline void hs_scsi_default_config(hs_common_virtio_scsi_backend_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->num_queues = 2;
    cfg->seg_max = 32;
    cfg->max_sectors = 1024;
    cfg->cmd_per_lun = 1;
    cfg->max_channel = 0;
    cfg->max_target = 255;
    cfg->max_lun = 16383;
}

static inline hs_common_virtio_error_t hs_scsi_setup(
        hs_common_virtio_scsi_t *dev, hs_vt_env_t *env,
        hs_scsi_test_mock_t *mock, hs_common_virtio_scsi_backend_t *backend,
        uint32_t version, const hs_common_virtio_scsi_backend_config_t *cfg)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    if(cfg != NULL) mock->cfg = *cfg;
    else hs_scsi_default_config(&mock->cfg);
    mock->lun_exists = 1;
    memset(backend, 0, sizeof(*backend));
    backend->usr = mock;
    backend->config = &mock->cfg;
    backend->submit = hs_scsi_mock_submit;
    backend->tmf = hs_scsi_mock_tmf;
    backend->an = hs_scsi_mock_an;
    backend->lun_info = hs_scsi_mock_lun_info;
    backend->cancel = hs_scsi_mock_cancel;
    backend->reset = hs_scsi_mock_reset;
    backend->poll = hs_scsi_mock_poll;
    backend->deinit = hs_scsi_mock_deinit;
    for(uint32_t i = 0; i < 5; i++)
    {
        hs_scsi_test_slot_seq[i] = 0;
        hs_scsi_test_avail_idx[i] = 0;
    }
    hs_common_virtio_scsi_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_scsi_init(dev, backend, &rt);
}

static inline void hs_scsi_publish_at(hs_virtio_test_mem_t *m, uint32_t qidx,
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

static inline void hs_scsi_test_reset_pub(uint32_t qidx)
{
    if(qidx < 5u)
    {
        hs_scsi_test_slot_seq[qidx] = 0;
        hs_scsi_test_avail_idx[qidx] = 0;
    }
}
static inline void hs_scsi_test_reset_pub_all(void)
{
    for(uint32_t i = 0; i < 5u; i++)
    {
        hs_scsi_test_slot_seq[i] = 0;
        hs_scsi_test_avail_idx[i] = 0;
    }
}

static inline void hs_scsi_publish_next(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    uint32_t desc_slot = hs_scsi_test_slot_seq[qidx] % 8u;
    uint32_t ring_slot = (uint32_t)(hs_scsi_test_avail_idx[qidx] % 32u);
    hs_scsi_test_slot_seq[qidx]++;
    hs_scsi_test_avail_idx[qidx]++;
    hs_scsi_publish_at(m, qidx, ring_slot, desc_slot,
            hs_scsi_test_avail_idx[qidx],
            out_addr, out_len, in_addr, in_len);
}

static inline void hs_scsi_submit_req(hs_common_virtio_scsi_t *dev,
        hs_vt_env_t *env, uint32_t qidx, uint64_t out_addr, uint32_t out_len,
        uint64_t in_addr, uint32_t in_len)
{
    hs_scsi_publish_next(&env->mem, qidx, out_addr, out_len, in_addr, in_len);
    hs_vt_notify(&dev->base, qidx);
    (void)hs_vt_loop(&dev->base);
}

static inline uint32_t hs_scsi_make_req_header(hs_virtio_test_mem_t *m,
        uint64_t addr, uint8_t target, uint64_t id, uint32_t cdb_size,
        bool with_pi, uint32_t pi_out, uint32_t pi_in,
        uint32_t dataout_len, uint32_t datain_len)
{
    uint32_t hdr_len = 19u + cdb_size;
    uint32_t rlen = hdr_len + (with_pi ? 8u + pi_out : 0u) + dataout_len;
    uint8_t zero[128];
    memset(zero, 0, sizeof(zero));
    uint32_t total = rlen > (uint32_t)sizeof(zero) ? rlen : rlen;
    (void)total;
    uint8_t *buf = m->buf + addr;
    if(rlen > 0) memset(buf, 0, rlen);
    buf[0] = 1;
    buf[1] = target;
    hs_common_virtio_encode_u64(buf + 8, id, false);
    buf[16] = 0; buf[17] = 0; buf[18] = 0;
    if(with_pi)
    {
        hs_common_virtio_encode_u32(buf + hdr_len, pi_out, false);
        hs_common_virtio_encode_u32(buf + hdr_len + 4, pi_in, false);
    }
    (void)datain_len;
    return rlen;
}

static inline uint32_t hs_scsi_make_req(hs_virtio_test_mem_t *m, uint64_t addr,
        uint8_t target, uint64_t id, uint32_t cdb_size, bool with_pi,
        uint32_t pi_out, uint32_t pi_in, uint32_t dataout_len)
{
    return hs_scsi_make_req_header(m, addr, target, id, cdb_size, with_pi,
            pi_out, pi_in, dataout_len, 0);
}

static inline void hs_scsi_build_tmf(hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t subtype, uint8_t target, uint64_t id)
{
    uint8_t buf[24];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u32(buf, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_common_virtio_encode_u32(buf + 4, subtype, false);
    buf[8] = 1;
    buf[9] = target;
    hs_common_virtio_encode_u64(buf + 16, id, false);
    hs_virtio_test_mem_store_bytes(m, addr, buf, sizeof(buf));
}

static inline void hs_scsi_build_an(hs_virtio_test_mem_t *m, uint64_t addr,
        uint32_t type, uint8_t target, uint32_t requested)
{
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u32(buf, type, false);
    buf[4] = 1;
    buf[5] = target;
    hs_common_virtio_encode_u32(buf + 12, requested, false);
    hs_virtio_test_mem_store_bytes(m, addr, buf, sizeof(buf));
}

static inline void hs_scsi_parse_resp(const hs_virtio_test_mem_t *m,
        uint64_t addr, uint32_t *sense_len, uint32_t *residual,
        uint16_t *qualifier, uint8_t *status, uint8_t *response)
{
    const uint8_t *p = m->buf + addr;
    *sense_len = hs_common_virtio_decode_u32(p, false);
    *residual = hs_common_virtio_decode_u32(p + 4, false);
    *qualifier = hs_common_virtio_decode_u16(p + 8, false);
    *status = p[10];
    *response = p[11];
}


static inline hs_common_virtio_error_t hs_scsi_negotiate_split_all(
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
