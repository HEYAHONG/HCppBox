/***************************************************************
 * Name:      virtio_entropy.h
 * Purpose:   声明virtio-entropy设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
#define __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_ENTROPY_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_ENTROPY_REQUESTQ_SIZE_MAX 8u
#endif
#ifndef HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE
#define HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE 256u
#endif
#ifndef HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS
#define HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS 64u
#endif

typedef enum
{
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_PENDING = 1,
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_ERROR = 2
} hs_common_virtio_entropy_backend_result_t;

typedef struct hs_common_virtio_entropy_t hs_common_virtio_entropy_t;

typedef struct hs_common_virtio_entropy_backend
{
    void *usr;
    hs_common_virtio_entropy_backend_result_t (*fill)(
            hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx, uint8_t *buf,
            size_t max_len, size_t *produced);
    void (*cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_entropy_t *dev,
            bool suspend);
    void (*deinit)(hs_common_virtio_entropy_t *dev);
} hs_common_virtio_entropy_backend_t;

typedef struct hs_common_virtio_entropy_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t slot_index;
    uint64_t token;
    uint32_t generation;
    uint64_t in_total;
    uint64_t written;
    uint32_t async_len;
    uint32_t state;
    uint32_t used_len;
    uint32_t has_write : 1;
    uint32_t async_pending : 1;
    uint32_t async_ready : 1;
    uint32_t done : 1;
    uint32_t zero_len : 1;
    uint32_t reserved : 27;
    uint8_t chunk[HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE];
} hs_common_virtio_entropy_req_ctx_t;

struct hs_common_virtio_entropy_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_entropy_backend_t *backend;
    hs_common_virtio_entropy_backend_t backend_copy;
    hs_common_virtio_backend_t helper;
    hs_common_virtio_backend_slot_t slots[HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS];
    hs_common_virtio_entropy_req_ctx_t ctx[HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS];
    uint32_t priv_generation;
    uint32_t queue_notify_pending : 1;
    uint32_t reserved_flags : 31;
};

typedef struct hs_common_virtio_entropy_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_entropy_runtime_t;

size_t hs_common_virtio_entropy_get_size(void);
hs_common_virtio_error_t hs_common_virtio_entropy_init(
        hs_common_virtio_entropy_t *dev,
        const hs_common_virtio_entropy_backend_t *backend,
        const hs_common_virtio_entropy_runtime_t *runtime);
void hs_common_virtio_entropy_deinit(hs_common_virtio_entropy_t *dev);
hs_common_virtio_error_t hs_common_virtio_entropy_loop(hs_common_virtio_entropy_t *dev);
void hs_common_virtio_entropy_complete_locked(hs_common_virtio_entropy_t *dev, void *ctx,
        uint64_t token, const uint8_t *data, size_t len);
void hs_common_virtio_entropy_complete(hs_common_virtio_entropy_t *dev, void *ctx,
        uint64_t token, const uint8_t *data, size_t len);

void hs_common_virtio_entropy_runtime_init(hs_common_virtio_entropy_runtime_t *runtime);
void hs_common_virtio_entropy_runtime_set_io(hs_common_virtio_entropy_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_entropy_runtime_get_io(const hs_common_virtio_entropy_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_entropy_runtime_set_transport_version(hs_common_virtio_entropy_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_entropy_runtime_get_transport_version(const hs_common_virtio_entropy_runtime_t *runtime);

void hs_common_virtio_entropy_backend_init(hs_common_virtio_entropy_backend_t *backend);
void hs_common_virtio_entropy_backend_set_usr(hs_common_virtio_entropy_backend_t *backend,
        void *usr);
void *hs_common_virtio_entropy_backend_get_usr(
        const hs_common_virtio_entropy_backend_t *backend);
void hs_common_virtio_entropy_backend_set_callbacks(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (*fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (*cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_entropy_backend_get_callbacks(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (**fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (**cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_entropy_backend_set_lifecycle(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_entropy_t *dev));
void hs_common_virtio_entropy_backend_get_lifecycle(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_entropy_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
