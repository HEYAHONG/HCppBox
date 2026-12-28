/***************************************************************
 * Name:      virtio_i2c.h
 * Purpose:   声明virtio-i2c设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_I2C_H__
#define __HS_COMMON_VIRTIO_DEVICE_I2C_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_I2C_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_I2C_REQUESTQ_SIZE_MAX 64u
#endif

#define HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST 0u
#define HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT (1u << 0)
#define HS_COMMON_VIRTIO_I2C_FLAGS_M_RD (1u << 1)
#define HS_COMMON_VIRTIO_I2C_MSG_OK 0u
#define HS_COMMON_VIRTIO_I2C_MSG_ERR 1u

typedef enum
{
    HS_COMMON_VIRTIO_I2C_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_I2C_BACKEND_ERR = 1,
    HS_COMMON_VIRTIO_I2C_BACKEND_PENDING = 2
} hs_common_virtio_i2c_backend_result_t;

typedef struct hs_common_virtio_i2c_t hs_common_virtio_i2c_t;
typedef struct hs_common_virtio_i2c_req_ctx hs_common_virtio_i2c_req_ctx_t;

typedef struct hs_common_virtio_i2c_buf
{
    hs_common_virtio_i2c_req_ctx_t *ctx;
    size_t len;
    bool (*read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                 uint32_t generation, size_t off, uint8_t *data, size_t len);
    bool (*write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                  uint32_t generation, size_t off, const uint8_t *data, size_t len);
} hs_common_virtio_i2c_buf_t;

typedef struct hs_common_virtio_i2c_backend
{
    void *usr;
    hs_common_virtio_i2c_backend_result_t (*xfer)(
            hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx, uint16_t addr,
            uint32_t flags, bool is_read, const hs_common_virtio_i2c_buf_t *buf);
    void (*cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_i2c_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_i2c_t *dev);
} hs_common_virtio_i2c_backend_t;

struct hs_common_virtio_i2c_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint16_t addr;
    uint16_t flags;
    uint32_t buf_len;
    uint32_t in_len;
    uint32_t buf_out_offset;
    uint32_t status_off;
    uint32_t state;
    uint8_t status;
    uint32_t is_read : 1;
    uint32_t fail_next : 1;
    uint32_t skip_backend : 1;
    uint32_t has_write : 1;
    uint32_t used_is_in_len : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t reserved_bits : 25;
    uint32_t used_len;
    uint32_t rx_written;
    hs_common_virtio_i2c_t *owner;
};

struct hs_common_virtio_i2c_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_i2c_backend_t *backend;
    hs_common_virtio_i2c_backend_t backend_copy;
    hs_common_virtio_i2c_req_ctx_t active_ctx;
    hs_common_virtio_i2c_buf_t active_buf;
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t group_failed : 1;
    uint32_t reserved_flags : 30;
};

typedef struct hs_common_virtio_i2c_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_i2c_runtime_t;

size_t hs_common_virtio_i2c_get_size(void);
hs_common_virtio_error_t hs_common_virtio_i2c_init(hs_common_virtio_i2c_t *dev,
        const hs_common_virtio_i2c_backend_t *backend,
        const hs_common_virtio_i2c_runtime_t *runtime);
void hs_common_virtio_i2c_deinit(hs_common_virtio_i2c_t *dev);
hs_common_virtio_error_t hs_common_virtio_i2c_loop(hs_common_virtio_i2c_t *dev);
void hs_common_virtio_i2c_complete_locked(hs_common_virtio_i2c_t *dev, void *ctx,
        uint64_t token, uint8_t status);
void hs_common_virtio_i2c_complete(hs_common_virtio_i2c_t *dev, void *ctx,
        uint64_t token, uint8_t status);

void hs_common_virtio_i2c_runtime_init(hs_common_virtio_i2c_runtime_t *runtime);
void hs_common_virtio_i2c_runtime_set_io(hs_common_virtio_i2c_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_i2c_runtime_get_io(const hs_common_virtio_i2c_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_i2c_runtime_set_transport_version(hs_common_virtio_i2c_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_i2c_runtime_get_transport_version(const hs_common_virtio_i2c_runtime_t *runtime);

void hs_common_virtio_i2c_buf_init(hs_common_virtio_i2c_buf_t *buf);
void hs_common_virtio_i2c_buf_set_accessor(hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t *ctx, size_t len,
        bool (*read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (*write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
void hs_common_virtio_i2c_buf_get_accessor(const hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t **ctx, size_t *len,
        bool (**read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (**write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
void hs_common_virtio_i2c_backend_init(hs_common_virtio_i2c_backend_t *backend);
void hs_common_virtio_i2c_backend_set_usr(hs_common_virtio_i2c_backend_t *backend,
        void *usr);
void *hs_common_virtio_i2c_backend_get_usr(const hs_common_virtio_i2c_backend_t *backend);
void hs_common_virtio_i2c_backend_set_callbacks(
        hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (*xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf));
void hs_common_virtio_i2c_backend_get_callbacks(
        const hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (**xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf));
void hs_common_virtio_i2c_backend_set_lifecycle(
        hs_common_virtio_i2c_backend_t *backend,
        void (*cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_i2c_t *dev));
void hs_common_virtio_i2c_backend_get_lifecycle(
        const hs_common_virtio_i2c_backend_t *backend,
        void (**cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_i2c_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_I2C_H__
