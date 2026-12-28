/***************************************************************
 * Name:      virtio_pmem.h
 * Purpose:   声明virtio-pmem设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_PMEM_H__
#define __HS_COMMON_VIRTIO_DEVICE_PMEM_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_PMEM_REQ_VQ_SIZE_MAX
#define HS_COMMON_VIRTIO_PMEM_REQ_VQ_SIZE_MAX 64u
#endif
#define HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION 0u

typedef enum
{
    HS_COMMON_VIRTIO_PMEM_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_PMEM_BACKEND_ERROR = 1,
    HS_COMMON_VIRTIO_PMEM_BACKEND_PENDING = 2
} hs_common_virtio_pmem_backend_result_t;

typedef struct hs_common_virtio_pmem_t hs_common_virtio_pmem_t;

typedef struct hs_common_virtio_pmem_backend
{
    void *usr;
    uint64_t start;
    uint64_t size;
    uint32_t shmem_supported : 1;
    uint32_t reserved_flags : 31;
    hs_common_virtio_pmem_backend_result_t (*flush)(
            hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx);
    void (*cancel)(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_pmem_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_pmem_t *dev);
} hs_common_virtio_pmem_backend_t;

void hs_common_virtio_pmem_backend_set_shmem_supported(
        hs_common_virtio_pmem_backend_t *backend, bool supported);
bool hs_common_virtio_pmem_backend_get_shmem_supported(
        const hs_common_virtio_pmem_backend_t *backend);

typedef struct hs_common_virtio_pmem_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t ret;
    uint32_t has_write : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t reserved_bits : 29;
    uint32_t used_len;
} hs_common_virtio_pmem_req_ctx_t;

struct hs_common_virtio_pmem_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_pmem_backend_t *backend;
    hs_common_virtio_pmem_backend_t backend_copy;
    hs_common_virtio_pmem_req_ctx_t active_ctx;
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t shmem_negotiated : 1;
    uint32_t reserved_flags : 30;
};

typedef struct hs_common_virtio_pmem_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_pmem_runtime_t;

size_t hs_common_virtio_pmem_get_size(void);
hs_common_virtio_error_t hs_common_virtio_pmem_init(hs_common_virtio_pmem_t *dev,
        const hs_common_virtio_pmem_backend_t *backend,
        const hs_common_virtio_pmem_runtime_t *runtime);
void hs_common_virtio_pmem_deinit(hs_common_virtio_pmem_t *dev);
hs_common_virtio_error_t hs_common_virtio_pmem_loop(hs_common_virtio_pmem_t *dev);
void hs_common_virtio_pmem_flush_complete_locked(hs_common_virtio_pmem_t *dev,
        void *ctx, uint64_t token, bool ok);
void hs_common_virtio_pmem_flush_complete(hs_common_virtio_pmem_t *dev,
        void *ctx, uint64_t token, bool ok);

void hs_common_virtio_pmem_runtime_init(hs_common_virtio_pmem_runtime_t *runtime);
void hs_common_virtio_pmem_runtime_set_io(hs_common_virtio_pmem_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_pmem_runtime_get_io(const hs_common_virtio_pmem_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_pmem_runtime_set_transport_version(hs_common_virtio_pmem_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_pmem_runtime_get_transport_version(const hs_common_virtio_pmem_runtime_t *runtime);

void hs_common_virtio_pmem_backend_init(hs_common_virtio_pmem_backend_t *backend);
void hs_common_virtio_pmem_backend_set_usr(hs_common_virtio_pmem_backend_t *backend,
        void *usr);
void *hs_common_virtio_pmem_backend_get_usr(
        const hs_common_virtio_pmem_backend_t *backend);
void hs_common_virtio_pmem_backend_set_region(hs_common_virtio_pmem_backend_t *backend,
        uint64_t start, uint64_t size);
void hs_common_virtio_pmem_backend_get_region(
        const hs_common_virtio_pmem_backend_t *backend, uint64_t *start, uint64_t *size);
void hs_common_virtio_pmem_backend_set_callbacks(
        hs_common_virtio_pmem_backend_t *backend,
        hs_common_virtio_pmem_backend_result_t (*flush)(hs_common_virtio_pmem_t *dev,
                uint64_t token, void *ctx));
void hs_common_virtio_pmem_backend_get_callbacks(
        const hs_common_virtio_pmem_backend_t *backend,
        hs_common_virtio_pmem_backend_result_t (**flush)(hs_common_virtio_pmem_t *dev,
                uint64_t token, void *ctx));
void hs_common_virtio_pmem_backend_set_lifecycle(
        hs_common_virtio_pmem_backend_t *backend,
        void (*cancel)(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_pmem_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_pmem_t *dev));
void hs_common_virtio_pmem_backend_get_lifecycle(
        const hs_common_virtio_pmem_backend_t *backend,
        void (**cancel)(hs_common_virtio_pmem_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_pmem_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_pmem_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_PMEM_H__
