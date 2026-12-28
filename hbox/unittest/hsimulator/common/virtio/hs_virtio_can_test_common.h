#ifndef __HS_VIRTIO_CAN_TEST_COMMON_H__
#define __HS_VIRTIO_CAN_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_can_test_mock
{
    uint32_t start_result;
    uint32_t stop_result;
    uint32_t tx_result;
    uint32_t start_calls;
    uint32_t stop_calls;
    uint32_t tx_calls;
    uint32_t rx_calls;
    uint32_t cancel_calls;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint64_t last_start_token;
    void *last_start_ctx;
    uint64_t last_stop_token;
    void *last_stop_ctx;
    uint64_t last_tx_token;
    void *last_tx_ctx;
    hs_common_virtio_can_frame_t last_frame;
    uint8_t last_sdu[64];
    hs_common_virtio_can_frame_t rx_frames[4];
    uint8_t rx_datas[4][64];
    uint32_t rx_lens[4];
    uint32_t rx_count;
    uint32_t rx_index;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_can_test_mock_t;

enum
{
    HS_CAN_MOCK_OK = 0,
    HS_CAN_MOCK_NOT_OK = 1,
    HS_CAN_MOCK_PENDING = 2,
};

static inline hs_common_virtio_can_backend_result_t hs_can_mock_map(uint32_t mode)
{
    if(mode == HS_CAN_MOCK_PENDING) return HS_COMMON_VIRTIO_CAN_BACKEND_PENDING;
    if(mode == HS_CAN_MOCK_NOT_OK) return HS_COMMON_VIRTIO_CAN_BACKEND_NOT_OK;
    return HS_COMMON_VIRTIO_CAN_BACKEND_OK;
}

static inline hs_common_virtio_can_backend_result_t hs_can_mock_start(
        hs_common_virtio_can_t *dev, uint64_t token, void *ctx)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->start_calls++;
    m->last_start_token = token;
    m->last_start_ctx = ctx;
    return hs_can_mock_map(m->start_result);
}

static inline hs_common_virtio_can_backend_result_t hs_can_mock_stop(
        hs_common_virtio_can_t *dev, uint64_t token, void *ctx)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->stop_calls++;
    m->last_stop_token = token;
    m->last_stop_ctx = ctx;
    return hs_can_mock_map(m->stop_result);
}

static inline hs_common_virtio_can_backend_result_t hs_can_mock_transmit(
        hs_common_virtio_can_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_can_frame_t *frame, const uint8_t *sdu)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->tx_calls++;
    m->last_tx_token = token;
    m->last_tx_ctx = ctx;
    m->last_frame = *frame;
    if(sdu != NULL && frame->length <= sizeof(m->last_sdu))
    {
        memcpy(m->last_sdu, sdu, frame->length);
    }
    return hs_can_mock_map(m->tx_result);
}

static inline bool hs_can_mock_receive(hs_common_virtio_can_t *dev, void *ctx,
        hs_common_virtio_can_frame_t *frame, uint8_t *data, size_t max_len,
        size_t *len)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    (void)ctx;
    m->rx_calls++;
    if(m->rx_index >= m->rx_count)
    {
        return false;
    }
    uint32_t idx = m->rx_index++;
    *frame = m->rx_frames[idx];
    uint32_t n = m->rx_lens[idx];
    if(n > max_len) n = (uint32_t)max_len;
    if(n > 0) memcpy(data, m->rx_datas[idx], n);
    if(len != NULL) *len = n;
    return true;
}

static inline void hs_can_mock_cancel(hs_common_virtio_can_t *dev, uint64_t token, void *ctx)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_can_mock_reset(hs_common_virtio_can_t *dev)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_can_mock_deinit(hs_common_virtio_can_t *dev)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_can_mock_suspend(hs_common_virtio_can_t *dev,
        bool suspend)
{
    hs_can_test_mock_t *m = (hs_can_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline hs_common_virtio_error_t hs_can_setup(
        hs_common_virtio_can_t *dev, hs_vt_env_t *env,
        hs_can_test_mock_t *mock, hs_common_virtio_can_backend_t *backend,
        uint32_t version, bool classic, bool fd, bool rtr, bool late_ack)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_can_backend_init(backend);
    hs_common_virtio_can_backend_set_usr(backend, mock);
    hs_common_virtio_can_backend_set_capabilities(backend, classic, fd, rtr,
            late_ack);
    hs_common_virtio_can_backend_set_io_callbacks(backend,
            hs_can_mock_start, hs_can_mock_stop, hs_can_mock_transmit,
            hs_can_mock_receive);
    hs_common_virtio_can_backend_set_lifecycle(backend,
            hs_can_mock_cancel, hs_can_mock_suspend, hs_can_mock_reset,
            hs_can_mock_deinit);
    hs_common_virtio_can_runtime_t rt;
    hs_common_virtio_can_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_can_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_can_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_can_init(dev, backend, &rt);
}

static inline void hs_can_store_tx_head(hs_virtio_test_mem_t *m, uint64_t addr,
        uint16_t length, uint8_t dlc, uint32_t flags, uint32_t can_id)
{
    uint8_t hdr[16];
    memset(hdr, 0, sizeof(hdr));
    hs_common_virtio_encode_u16(hdr, HS_COMMON_VIRTIO_CAN_MSG_TX, false);
    hs_common_virtio_encode_u16(hdr + 2, length, false);
    hdr[4] = dlc;
    hs_common_virtio_encode_u32(hdr + 8, flags, false);
    hs_common_virtio_encode_u32(hdr + 12, can_id, false);
    hs_virtio_test_mem_store_bytes(m, addr, hdr, sizeof(hdr));
}

static inline void hs_can_make_tx_chain(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, uint64_t hdr_addr, uint32_t sdu_len,
        uint64_t sdu_addr, uint64_t in_addr, uint32_t in_len)
{
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 0, hdr_addr, 16,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, sdu_addr, sdu_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 2, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, 0, new_idx);
}

static inline void hs_can_make_rx_buf(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, uint64_t addr, uint32_t len)
{
    hs_vt_split_desc(m, HS_VT_Q1_DESC, 0, addr, len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 1, slot, 0, new_idx);
}

static inline void hs_can_make_ctrl_chain(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, uint16_t msg_type, uint64_t out_addr, uint64_t in_addr,
        uint32_t out_len, uint32_t in_len)
{
    uint8_t b[2];
    hs_common_virtio_encode_u16(b, msg_type, false);
    hs_virtio_test_mem_store_bytes(m, out_addr, b, 2);
    hs_vt_split_desc(m, HS_VT_Q2_DESC, 0, out_addr, out_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, HS_VT_Q2_DESC, 1, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 2, slot, 0, new_idx);
}

#endif // __HS_VIRTIO_CAN_TEST_COMMON_H__
