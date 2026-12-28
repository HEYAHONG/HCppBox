#ifndef __HS_VIRTIO_ENTROPY_TEST_COMMON_H__
#define __HS_VIRTIO_ENTROPY_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_entropy_test_mock
{
    hs_common_virtio_entropy_t *dev;
    uint32_t mode;
    uint8_t fill_byte;
    uint32_t produced_limit;
    uint32_t pending_at_call;
    uint32_t fill_calls;
    uint32_t cancel_calls;
    uint32_t deinit_calls;
    uint64_t last_token;
    void *last_ctx;
    size_t last_max;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_entropy_test_mock_t;

enum
{
    HS_ENTROPY_MOCK_OK = 0,
    HS_ENTROPY_MOCK_PENDING = 1,
    HS_ENTROPY_MOCK_ERROR = 2,
    HS_ENTROPY_MOCK_ZERO = 3,
    HS_ENTROPY_MOCK_OVERSIZE = 4,
};

static inline hs_common_virtio_entropy_backend_result_t hs_entropy_mock_fill(
        hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
        size_t *produced)
{
    hs_entropy_test_mock_t *m = (hs_entropy_test_mock_t *)dev->backend_copy.usr;
    m->fill_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_max = max_len;
    if(m->mode == HS_ENTROPY_MOCK_PENDING ||
       (m->pending_at_call > 0 && m->fill_calls >= m->pending_at_call))
    {
        if(produced != NULL) *produced = 0;
        return HS_COMMON_VIRTIO_ENTROPY_BACKEND_PENDING;
    }
    if(m->mode == HS_ENTROPY_MOCK_ERROR)
    {
        if(produced != NULL) *produced = 0;
        return HS_COMMON_VIRTIO_ENTROPY_BACKEND_ERROR;
    }
    if(m->mode == HS_ENTROPY_MOCK_ZERO)
    {
        if(produced != NULL) *produced = 0;
        return HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK;
    }
    if(m->mode == HS_ENTROPY_MOCK_OVERSIZE)
    {
        if(produced != NULL) *produced = max_len + 1;
        return HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK;
    }
    size_t n = max_len;
    if(m->produced_limit > 0 && m->produced_limit < n)
    {
        n = m->produced_limit;
    }
    for(size_t i = 0; i < n; i++)
    {
        buf[i] = (uint8_t)(m->fill_byte + i);
    }
    if(produced != NULL) *produced = n;
    return HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK;
}

static inline void hs_entropy_mock_cancel(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx)
{
    hs_entropy_test_mock_t *m = (hs_entropy_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_entropy_mock_deinit(hs_common_virtio_entropy_t *dev)
{
    hs_entropy_test_mock_t *m = (hs_entropy_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_entropy_mock_suspend(
        hs_common_virtio_entropy_t *dev, bool suspend)
{
    hs_entropy_test_mock_t *m = (hs_entropy_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline hs_common_virtio_error_t hs_entropy_setup(
        hs_common_virtio_entropy_t *dev, hs_vt_env_t *env,
        hs_entropy_test_mock_t *mock, hs_common_virtio_entropy_backend_t *backend,
        uint32_t version)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->dev = dev;
    mock->fill_byte = 0x5a;
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_entropy_backend_init(backend);
    hs_common_virtio_entropy_backend_set_usr(backend, mock);
    hs_common_virtio_entropy_backend_set_callbacks(backend,
            hs_entropy_mock_fill, hs_entropy_mock_cancel);
    hs_common_virtio_entropy_backend_set_lifecycle(backend,
            hs_entropy_mock_suspend, hs_entropy_mock_deinit);
    hs_common_virtio_entropy_runtime_t rt;
    hs_common_virtio_entropy_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_entropy_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_entropy_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_entropy_init(dev, backend, &rt);
}

static inline void hs_entropy_add_request(hs_virtio_test_mem_t *m, uint64_t desc_base,
        uint64_t avail_base, uint64_t used_base, uint32_t desc_idx, uint64_t data_addr,
        uint32_t data_len, uint16_t head, uint16_t slot, uint16_t new_idx)
{
    uint16_t flags = HS_COMMON_VIRTIO_DESC_F_WRITE;
    if(data_len == 0 && head == 0xffffu)
    {
        flags = 0;
    }
    hs_vt_split_desc(m, desc_base, desc_idx, data_addr, data_len, flags, 0);
    hs_vt_split_publish(m, avail_base, used_base, slot, head, new_idx);
}

#endif // __HS_VIRTIO_ENTROPY_TEST_COMMON_H__
