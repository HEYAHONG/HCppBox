#ifndef __HS_VIRTIO_I2C_TEST_COMMON_H__
#define __HS_VIRTIO_I2C_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_i2c_test_mock
{
    uint32_t mode;
    uint32_t xfer_calls;
    uint32_t cancel_calls;
    uint32_t deinit_calls;
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t write_limit;
    uint32_t write_fail_off;
    uint64_t last_token;
    hs_common_virtio_i2c_req_ctx_t *last_ctx;
    uint32_t last_generation;
    uint16_t last_addr;
    uint32_t last_flags;
    uint32_t last_is_read;
    uint8_t last_tx[64];
    uint32_t last_tx_len;
    const hs_common_virtio_i2c_buf_t *last_buf;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_i2c_test_mock_t;

enum
{
    HS_I2C_MOCK_OK = 0,
    HS_I2C_MOCK_ERR = 1,
    HS_I2C_MOCK_PENDING = 2,
};

static inline hs_common_virtio_i2c_backend_result_t hs_i2c_mock_xfer(
        hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
        bool is_read, const hs_common_virtio_i2c_buf_t *buf)
{
    hs_i2c_test_mock_t *m = (hs_i2c_test_mock_t *)dev->backend_copy.usr;
    hs_common_virtio_i2c_req_ctx_t *req = (hs_common_virtio_i2c_req_ctx_t *)ctx;
    m->xfer_calls++;
    m->last_token = token;
    m->last_ctx = req;
    m->last_addr = addr;
    m->last_flags = flags;
    m->last_is_read = is_read ? 1u : 0u;
    m->last_buf = buf;
    m->last_tx_len = 0;
    m->last_generation = req->generation;
    if(m->mode == HS_I2C_MOCK_PENDING)
    {
        return HS_COMMON_VIRTIO_I2C_BACKEND_PENDING;
    }
    if(m->mode == HS_I2C_MOCK_ERR)
    {
        return HS_COMMON_VIRTIO_I2C_BACKEND_ERR;
    }
    if(is_read)
    {
        uint8_t data[64];
        for(uint32_t i = 0; i < sizeof(data); i++)
        {
            data[i] = (uint8_t)(0x40u + i);
        }
        size_t n = buf->len;
        if(m->write_limit > 0 && m->write_limit < n)
        {
            n = m->write_limit;
        }
        if(n > 0 && buf->write != NULL)
        {
            if(buf->write(req, token, m->last_generation, 0, data, n))
            {
                m->write_calls++;
            }
        }
    }
    else if(m->last_buf != NULL)
    {
        size_t n = buf->len;
        if(n > sizeof(m->last_tx))
        {
            n = sizeof(m->last_tx);
        }
        if(buf->read != NULL && buf->read(req, token, m->last_generation, 0,
                m->last_tx, n))
        {
            m->last_tx_len = (uint32_t)n;
            m->read_calls++;
        }
    }
    return HS_COMMON_VIRTIO_I2C_BACKEND_OK;
}

static inline void hs_i2c_mock_cancel(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx)
{
    hs_i2c_test_mock_t *m = (hs_i2c_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_i2c_mock_deinit(hs_common_virtio_i2c_t *dev)
{
    hs_i2c_test_mock_t *m = (hs_i2c_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_i2c_mock_suspend(hs_common_virtio_i2c_t *dev,
        bool suspend)
{
    hs_i2c_test_mock_t *m = (hs_i2c_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline hs_common_virtio_error_t hs_i2c_setup(
        hs_common_virtio_i2c_t *dev, hs_vt_env_t *env,
        hs_i2c_test_mock_t *mock, hs_common_virtio_i2c_backend_t *backend,
        uint32_t version)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_i2c_backend_init(backend);
    hs_common_virtio_i2c_backend_set_usr(backend, mock);
    hs_common_virtio_i2c_backend_set_callbacks(backend, hs_i2c_mock_xfer);
    hs_common_virtio_i2c_backend_set_lifecycle(backend,
            hs_i2c_mock_cancel, hs_i2c_mock_suspend, hs_i2c_mock_deinit);
    hs_common_virtio_i2c_runtime_t rt;
    hs_common_virtio_i2c_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_i2c_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_i2c_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_i2c_init(dev, backend, &rt);
}

static inline void hs_i2c_make_write_req(hs_virtio_test_mem_t *m, uint16_t head,
        uint16_t slot, uint16_t new_idx, uint16_t addr, uint32_t flags,
        uint32_t tx_len, uint64_t hdr_addr, uint64_t tx_addr, uint64_t status_addr)
{
    uint8_t hdr[8];
    memset(hdr, 0, sizeof(hdr));
    hs_common_virtio_encode_u16(hdr, addr, false);
    hs_common_virtio_encode_u32(hdr + 4, flags, false);
    hs_virtio_test_mem_store_bytes(m, hdr_addr, hdr, sizeof(hdr));
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 0, hdr_addr, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, tx_addr, tx_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 2, status_addr, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, head, new_idx);
}

static inline void hs_i2c_make_read_req(hs_virtio_test_mem_t *m, uint16_t head,
        uint16_t slot, uint16_t new_idx, uint16_t addr, uint32_t flags,
        uint32_t in_len, uint64_t hdr_addr, uint64_t rx_addr, uint64_t status_addr)
{
    uint8_t hdr[8];
    memset(hdr, 0, sizeof(hdr));
    hs_common_virtio_encode_u16(hdr, addr, false);
    hs_common_virtio_encode_u32(hdr + 4, flags, false);
    hs_virtio_test_mem_store_bytes(m, hdr_addr, hdr, sizeof(hdr));
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 0, hdr_addr, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    if(in_len > 1)
    {
        hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, rx_addr, in_len - 1,
                HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
        hs_vt_split_desc(m, HS_VT_Q0_DESC, 2, status_addr, 1,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    else
    {
        hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, status_addr, 1,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    hs_vt_q_split_publish(m, 0, slot, head, new_idx);
}

#endif // __HS_VIRTIO_I2C_TEST_COMMON_H__
