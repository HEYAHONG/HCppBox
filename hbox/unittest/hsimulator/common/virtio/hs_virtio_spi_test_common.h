#ifndef __HS_VIRTIO_SPI_TEST_COMMON_H__
#define __HS_VIRTIO_SPI_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_spi_test_mock
{
    uint32_t mode;
    uint32_t transfer_calls;
    uint32_t cancel_calls;
    uint32_t deinit_calls;
    uint32_t write_calls;
    uint32_t read_calls;
    uint32_t rx_write_limit;
    uint64_t last_token;
    hs_common_virtio_spi_req_ctx_t *last_ctx;
    uint32_t last_generation;
    hs_common_virtio_spi_transfer_head_cfg_t last_head;
    const hs_common_virtio_spi_buf_t *last_tx;
    const hs_common_virtio_spi_buf_t *last_rx;
    uint8_t last_tx_data[128];
    uint32_t last_tx_len;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_spi_test_mock_t;

enum
{
    HS_SPI_MOCK_OK = 0,
    HS_SPI_MOCK_TRANS_ERR = 1,
    HS_SPI_MOCK_PENDING = 2,
};

static inline hs_common_virtio_spi_backend_result_t hs_spi_mock_transfer(
        hs_common_virtio_spi_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_spi_transfer_head_cfg_t *head,
        const hs_common_virtio_spi_buf_t *tx,
        const hs_common_virtio_spi_buf_t *rx)
{
    hs_spi_test_mock_t *m = (hs_spi_test_mock_t *)dev->backend_copy.usr;
    hs_common_virtio_spi_req_ctx_t *req = (hs_common_virtio_spi_req_ctx_t *)ctx;
    m->transfer_calls++;
    m->last_token = token;
    m->last_ctx = req;
    m->last_tx = tx;
    m->last_rx = rx;
    m->last_head = *head;
    m->last_generation = req->generation;
    m->last_tx_len = 0;
    if(tx != NULL && tx->len > 0 && tx->read != NULL)
    {
        size_t n = tx->len;
        if(n > sizeof(m->last_tx_data)) n = sizeof(m->last_tx_data);
        if(tx->read(req, token, m->last_generation, 0, m->last_tx_data, n))
        {
            m->last_tx_len = (uint32_t)n;
            m->read_calls++;
        }
    }
    if(m->mode == HS_SPI_MOCK_PENDING)
    {
        return HS_COMMON_VIRTIO_SPI_BACKEND_PENDING;
    }
    if(m->mode == HS_SPI_MOCK_TRANS_ERR)
    {
        return HS_COMMON_VIRTIO_SPI_BACKEND_TRANS_ERR;
    }
    if(rx != NULL && rx->len > 0 && rx->write != NULL)
    {
        uint8_t data[128];
        size_t n = rx->len;
        if(n > sizeof(data)) n = sizeof(data);
        for(size_t i = 0; i < n; i++)
        {
            data[i] = (uint8_t)(0x80u + i);
        }
        if(m->rx_write_limit > 0 && m->rx_write_limit < n)
        {
            n = m->rx_write_limit;
        }
        if(n > 0 && rx->write(req, token, m->last_generation, 0, data, n))
        {
            m->write_calls++;
        }
    }
    return HS_COMMON_VIRTIO_SPI_BACKEND_OK;
}

static inline void hs_spi_mock_cancel(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx)
{
    hs_spi_test_mock_t *m = (hs_spi_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_spi_mock_deinit(hs_common_virtio_spi_t *dev)
{
    hs_spi_test_mock_t *m = (hs_spi_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_spi_mock_suspend(hs_common_virtio_spi_t *dev,
        bool suspend)
{
    hs_spi_test_mock_t *m = (hs_spi_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline hs_common_virtio_spi_config_t hs_spi_default_config(void)
{
    hs_common_virtio_spi_config_t c;
    memset(&c, 0, sizeof(c));
    c.cs_max_number = 2;
    c.cs_change_supported = 1;
    c.tx_nbits_supported = 0x07;
    c.rx_nbits_supported = 0x07;
    c.bits_per_word_mask = 0x80008080u;
    c.mode_func_supported = 0x7fu;
    c.max_freq_hz = 1000000u;
    c.max_word_delay_ns = 1000u;
    c.max_cs_setup_ns = 1000u;
    c.max_cs_hold_ns = 1000u;
    c.max_cs_inactive_ns = 1000u;
    return c;
}

static inline hs_common_virtio_error_t hs_spi_setup(
        hs_common_virtio_spi_t *dev, hs_vt_env_t *env,
        hs_spi_test_mock_t *mock, hs_common_virtio_spi_backend_t *backend,
        uint32_t version, const hs_common_virtio_spi_config_t *cfg)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_spi_backend_init(backend);
    hs_common_virtio_spi_backend_set_usr(backend, mock);
    hs_common_virtio_spi_config_t spi_cfg = cfg != NULL ? *cfg :
            hs_spi_default_config();
    hs_common_virtio_spi_backend_set_config(backend, &spi_cfg);
    hs_common_virtio_spi_backend_set_callbacks(backend, hs_spi_mock_transfer);
    hs_common_virtio_spi_backend_set_lifecycle(backend,
            hs_spi_mock_cancel, hs_spi_mock_suspend, hs_spi_mock_deinit);
    hs_common_virtio_spi_runtime_t rt;
    hs_common_virtio_spi_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_spi_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_spi_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_spi_init(dev, backend, &rt);
}

static inline void hs_spi_set_head(hs_virtio_test_mem_t *m, uint64_t addr,
        uint8_t cs, uint8_t bpw, uint8_t cs_change, uint8_t tx_nbits,
        uint8_t rx_nbits, uint32_t mode, uint32_t freq,
        uint32_t word_delay, uint32_t cs_setup, uint32_t cs_delay_hold,
        uint32_t cs_inactive)
{
    uint8_t hdr[32];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = cs;
    hdr[1] = bpw;
    hdr[2] = cs_change;
    hdr[3] = tx_nbits;
    hdr[4] = rx_nbits;
    hs_common_virtio_encode_u32(hdr + 8, mode, false);
    hs_common_virtio_encode_u32(hdr + 12, freq, false);
    hs_common_virtio_encode_u32(hdr + 16, word_delay, false);
    hs_common_virtio_encode_u32(hdr + 20, cs_setup, false);
    hs_common_virtio_encode_u32(hdr + 24, cs_delay_hold, false);
    hs_common_virtio_encode_u32(hdr + 28, cs_inactive, false);
    hs_virtio_test_mem_store_bytes(m, addr, hdr, sizeof(hdr));
}

static inline void hs_spi_make_chain(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, uint64_t hdr_addr, uint64_t tx_addr, uint32_t tx_len,
        uint64_t rx_addr, uint32_t rx_len, uint64_t result_addr)
{
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 0, hdr_addr, 32,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, tx_addr, tx_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 2, rx_addr, rx_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 3, result_addr, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, 0, new_idx);
}

#endif // __HS_VIRTIO_SPI_TEST_COMMON_H__
