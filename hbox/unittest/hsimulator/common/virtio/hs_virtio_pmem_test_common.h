#ifndef __HS_VIRTIO_PMEM_TEST_COMMON_H__
#define __HS_VIRTIO_PMEM_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_pmem_test_mock
{
    uint32_t flush_mode;
    uint32_t flush_calls;
    uint32_t cancel_calls;
    uint32_t deinit_calls;
    uint64_t last_token;
    void *last_ctx;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_pmem_test_mock_t;

enum
{
    HS_PMEM_MOCK_OK = 0,
    HS_PMEM_MOCK_ERROR = 1,
    HS_PMEM_MOCK_PENDING = 2,
};

static inline hs_common_virtio_pmem_backend_result_t hs_pmem_mock_flush(
        hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx)
{
    hs_pmem_test_mock_t *m = (hs_pmem_test_mock_t *)dev->backend_copy.usr;
    m->flush_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->flush_mode == HS_PMEM_MOCK_PENDING)
    {
        return HS_COMMON_VIRTIO_PMEM_BACKEND_PENDING;
    }
    if(m->flush_mode == HS_PMEM_MOCK_ERROR)
    {
        return HS_COMMON_VIRTIO_PMEM_BACKEND_ERROR;
    }
    return HS_COMMON_VIRTIO_PMEM_BACKEND_OK;
}

static inline void hs_pmem_mock_cancel(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx)
{
    hs_pmem_test_mock_t *m = (hs_pmem_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_pmem_mock_deinit(hs_common_virtio_pmem_t *dev)
{
    hs_pmem_test_mock_t *m = (hs_pmem_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_pmem_mock_suspend(hs_common_virtio_pmem_t *dev,
        bool suspend)
{
    hs_pmem_test_mock_t *m = (hs_pmem_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline hs_common_virtio_error_t hs_pmem_setup(
        hs_common_virtio_pmem_t *dev, hs_vt_env_t *env,
        hs_pmem_test_mock_t *mock, hs_common_virtio_pmem_backend_t *backend,
        uint32_t version, bool shmem, uint64_t start, uint64_t size)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_pmem_backend_init(backend);
    hs_common_virtio_pmem_backend_set_usr(backend, mock);
    hs_common_virtio_pmem_backend_set_region(backend, start, size);
    hs_common_virtio_pmem_backend_set_shmem_supported(backend, shmem);
    hs_common_virtio_pmem_backend_set_callbacks(backend, hs_pmem_mock_flush);
    hs_common_virtio_pmem_backend_set_lifecycle(backend,
            hs_pmem_mock_cancel, hs_pmem_mock_suspend, hs_pmem_mock_deinit);
    hs_common_virtio_pmem_runtime_t rt;
    hs_common_virtio_pmem_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_pmem_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_pmem_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_pmem_init(dev, backend, &rt);
}

static inline void hs_pmem_make_req(hs_virtio_test_mem_t *m, uint32_t desc_idx,
        uint32_t out_idx, uint32_t in_idx, uint16_t head, uint16_t slot,
        uint16_t new_idx, uint32_t type, uint32_t out_len, uint32_t in_len,
        uint64_t out_addr, uint64_t in_addr)
{
    hs_virtio_test_mem_store_u32(m, out_addr, type);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, out_idx, out_addr, out_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, in_idx);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, in_idx, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, head, new_idx);
    (void)desc_idx;
}

#endif // __HS_VIRTIO_PMEM_TEST_COMMON_H__
