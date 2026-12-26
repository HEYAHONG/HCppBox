/***************************************************************
 * Name:      virtio_mem.h
 * Purpose:   声明virtio-mem设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_MEM_H__
#define __HS_COMMON_VIRTIO_DEVICE_MEM_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_MEM_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_MEM_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_MEM_MAX_BLOCKS
#define HS_COMMON_VIRTIO_MEM_MAX_BLOCKS 4096u
#endif
#define HS_COMMON_VIRTIO_MEM_ROLE_REQUEST 1u

#define HS_COMMON_VIRTIO_MEM_F_ACPI_PXM 0u
#define HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE 1u
#define HS_COMMON_VIRTIO_MEM_F_PERSISTENT_SUSPEND 2u

#define HS_COMMON_VIRTIO_MEM_REQ_PLUG 0u
#define HS_COMMON_VIRTIO_MEM_REQ_UNPLUG 1u
#define HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL 2u
#define HS_COMMON_VIRTIO_MEM_REQ_STATE 3u

#define HS_COMMON_VIRTIO_MEM_RESP_ACK 0u
#define HS_COMMON_VIRTIO_MEM_RESP_NACK 1u
#define HS_COMMON_VIRTIO_MEM_RESP_BUSY 2u
#define HS_COMMON_VIRTIO_MEM_RESP_ERROR 3u

#define HS_COMMON_VIRTIO_MEM_STATE_PLUGGED 0u
#define HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED 1u
#define HS_COMMON_VIRTIO_MEM_STATE_MIXED 2u

typedef struct hs_common_virtio_mem_backend_config
{
    uint64_t block_size;
    uint16_t node_id;
    uint8_t node_id_valid;
    uint64_t addr;
    uint64_t region_size;
    uint64_t usable_region_size;
    uint64_t requested_size;
    uint8_t unplugged_inaccessible;
    uint8_t require_unplugged_inaccessible;
    uint8_t supports_persistent_suspend;
} hs_common_virtio_mem_backend_config_t;

typedef enum
{
    HS_COMMON_VIRTIO_MEM_BACKEND_ACK = 0,
    HS_COMMON_VIRTIO_MEM_BACKEND_BUSY = 1,
    HS_COMMON_VIRTIO_MEM_BACKEND_ERROR = 2,
    HS_COMMON_VIRTIO_MEM_BACKEND_PENDING = 3
} hs_common_virtio_mem_backend_result_t;

typedef struct hs_common_virtio_mem_t hs_common_virtio_mem_t;

typedef struct hs_common_virtio_mem_backend
{
    void *usr;
    const hs_common_virtio_mem_backend_config_t *config;
    hs_common_virtio_mem_backend_result_t (*set_blocks)(
            void *usr, hs_common_virtio_mem_t *dev, uint64_t token, void *ctx,
            uint64_t addr, uint16_t nb_blocks, bool plug);
    hs_common_virtio_mem_backend_result_t (*unplug_all)(
            void *usr, hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
    void (*cancel)(void *usr, hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
    void (*poll)(void *usr, hs_common_virtio_mem_t *dev);
    void (*reset)(void *usr, hs_common_virtio_mem_t *dev);
    void (*suspend)(void *usr, hs_common_virtio_mem_t *dev);
    void (*resume)(void *usr, hs_common_virtio_mem_t *dev);
    void (*deinit)(void *usr);
} hs_common_virtio_mem_backend_t;

typedef struct hs_common_virtio_mem_req
{
    uint16_t type;
    uint16_t padding[3];
    union
    {
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } plug;
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } unplug;
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } state;
    } u;
} hs_common_virtio_mem_req_t;

typedef struct hs_common_virtio_mem_resp
{
    uint16_t type;
    uint16_t padding[3];
    union
    {
        struct
        {
            uint16_t state;
        } state;
    } u;
} hs_common_virtio_mem_resp_t;

typedef struct hs_common_virtio_mem_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t state;
    uint32_t req_type;
    uint64_t addr;
    uint16_t nb_blocks;
    uint64_t token;
    uint32_t generation;
    uint32_t result;
    uint32_t resp_type;
    uint16_t resp_state;
    uint32_t has_write : 1;
    uint32_t done : 1;
    uint32_t reserved_flags : 30;
    uint32_t used_len;
} hs_common_virtio_mem_req_ctx_t;

typedef struct hs_common_virtio_mem_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_mem_backend_t *backend;
    hs_common_virtio_mem_backend_t backend_copy;
    hs_common_virtio_mem_backend_config_t config;
    hs_common_virtio_mem_req_ctx_t active_ctx;
    uint64_t next_token;
    uint64_t block_size;
    uint16_t node_id;
    uint64_t addr;
    uint64_t region_size;
    uint64_t usable_region_size;
    uint64_t requested_size;
    uint64_t plugged_size;
    uint32_t plugged_count;
    uint32_t block_count;
    uint64_t pending_requested;
    uint8_t plugged_bitmap[(HS_COMMON_VIRTIO_MEM_MAX_BLOCKS + 7u) / 8u];
    struct
    {
        uint32_t queue_pending : 1;
        uint32_t req_done : 1;
        uint32_t backend_operational : 1;
        uint32_t pending_requested_valid : 1;
        uint32_t suspending : 1;
        uint32_t reserved_flags : 27;
    } flags;
} hs_common_virtio_mem_t;

typedef struct hs_common_virtio_mem_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_mem_runtime_t;

size_t hs_common_virtio_mem_get_size(void);
hs_common_virtio_error_t hs_common_virtio_mem_init(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_runtime_t *runtime);
void hs_common_virtio_mem_deinit(hs_common_virtio_mem_t *dev);
hs_common_virtio_error_t hs_common_virtio_mem_loop(hs_common_virtio_mem_t *dev);
hs_common_virtio_error_t hs_common_virtio_mem_set_requested_size(
        hs_common_virtio_mem_t *dev, uint64_t requested_size);
hs_common_virtio_error_t hs_common_virtio_mem_system_reset(hs_common_virtio_mem_t *dev);
void hs_common_virtio_mem_suspend(hs_common_virtio_mem_t *dev);
void hs_common_virtio_mem_resume(hs_common_virtio_mem_t *dev);
void hs_common_virtio_mem_req_complete_locked(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result);
void hs_common_virtio_mem_req_complete(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_MEM_H__
