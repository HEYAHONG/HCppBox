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

void hs_common_virtio_mem_backend_config_init(hs_common_virtio_mem_backend_config_t *config);
void hs_common_virtio_mem_backend_config_set_block(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t block_size, uint16_t node_id, uint8_t node_id_valid);
void hs_common_virtio_mem_backend_config_get_block(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *block_size, uint16_t *node_id, uint8_t *node_id_valid);
void hs_common_virtio_mem_backend_config_set_region(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t addr, uint64_t region_size,
        uint64_t usable_region_size, uint64_t requested_size);
void hs_common_virtio_mem_backend_config_get_region(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *addr, uint64_t *region_size,
        uint64_t *usable_region_size, uint64_t *requested_size);
void hs_common_virtio_mem_backend_config_set_features(
        hs_common_virtio_mem_backend_config_t *config,
        uint8_t unplugged_inaccessible, uint8_t require_unplugged_inaccessible,
        uint8_t supports_persistent_suspend);
void hs_common_virtio_mem_backend_config_get_features(
        const hs_common_virtio_mem_backend_config_t *config,
        uint8_t *unplugged_inaccessible, uint8_t *require_unplugged_inaccessible,
        uint8_t *supports_persistent_suspend);

typedef enum
{
    HS_COMMON_VIRTIO_MEM_BACKEND_ACK = 0,
    HS_COMMON_VIRTIO_MEM_BACKEND_BUSY = 1,
    HS_COMMON_VIRTIO_MEM_BACKEND_ERROR = 2,
    HS_COMMON_VIRTIO_MEM_BACKEND_PENDING = 3
} hs_common_virtio_mem_backend_result_t;

typedef struct hs_common_virtio_mem_t hs_common_virtio_mem_t;

typedef hs_common_virtio_mem_backend_result_t (*hs_common_virtio_mem_set_blocks_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint16_t nb_blocks, bool plug);
typedef hs_common_virtio_mem_backend_result_t (*hs_common_virtio_mem_unplug_all_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_mem_cancel_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_mem_poll_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_reset_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_suspend_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_resume_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_deinit_callback_t)(hs_common_virtio_mem_t *dev);

typedef struct hs_common_virtio_mem_backend
{
    void *usr;
    const hs_common_virtio_mem_backend_config_t *config;
    hs_common_virtio_mem_set_blocks_callback_t set_blocks;
    hs_common_virtio_mem_unplug_all_callback_t unplug_all;
    hs_common_virtio_mem_cancel_callback_t cancel;
    hs_common_virtio_mem_poll_callback_t poll;
    hs_common_virtio_mem_reset_callback_t reset;
    hs_common_virtio_mem_suspend_callback_t suspend;
    hs_common_virtio_mem_resume_callback_t resume;
    hs_common_virtio_mem_deinit_callback_t deinit;
} hs_common_virtio_mem_backend_t;

void hs_common_virtio_mem_backend_init(hs_common_virtio_mem_backend_t *backend);
void hs_common_virtio_mem_backend_set_usr(hs_common_virtio_mem_backend_t *backend, void *usr);
void *hs_common_virtio_mem_backend_get_usr(const hs_common_virtio_mem_backend_t *backend);
void hs_common_virtio_mem_backend_set_config(hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_backend_config_t *config);
const hs_common_virtio_mem_backend_config_t *hs_common_virtio_mem_backend_get_config(
        const hs_common_virtio_mem_backend_t *backend);
void hs_common_virtio_mem_backend_set_memory_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t unplug_all);
void hs_common_virtio_mem_backend_get_memory_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t *set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t *unplug_all);
void hs_common_virtio_mem_backend_set_async_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t cancel,
        hs_common_virtio_mem_poll_callback_t poll);
void hs_common_virtio_mem_backend_get_async_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t *cancel,
        hs_common_virtio_mem_poll_callback_t *poll);
void hs_common_virtio_mem_backend_set_power_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t suspend,
        hs_common_virtio_mem_resume_callback_t resume);
void hs_common_virtio_mem_backend_get_power_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t *suspend,
        hs_common_virtio_mem_resume_callback_t *resume);
void hs_common_virtio_mem_backend_set_lifecycle_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t reset,
        hs_common_virtio_mem_deinit_callback_t deinit);
void hs_common_virtio_mem_backend_get_lifecycle_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t *reset,
        hs_common_virtio_mem_deinit_callback_t *deinit);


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

void hs_common_virtio_mem_req_init(hs_common_virtio_mem_req_t *req);
void hs_common_virtio_mem_req_set(hs_common_virtio_mem_req_t *req,
        uint16_t type, uint64_t addr, uint16_t nb_blocks);
void hs_common_virtio_mem_req_get(const hs_common_virtio_mem_req_t *req,
        uint16_t *type, uint64_t *addr, uint16_t *nb_blocks);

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

void hs_common_virtio_mem_resp_init(hs_common_virtio_mem_resp_t *resp);
void hs_common_virtio_mem_resp_set(hs_common_virtio_mem_resp_t *resp,
        uint16_t type, uint16_t state);
void hs_common_virtio_mem_resp_get(const hs_common_virtio_mem_resp_t *resp,
        uint16_t *type, uint16_t *state);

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

void hs_common_virtio_mem_req_ctx_init(hs_common_virtio_mem_req_ctx_t *ctx);
void hs_common_virtio_mem_req_ctx_set_chain(hs_common_virtio_mem_req_ctx_t *ctx,
        const hs_common_virtio_chain_t *chain);
void hs_common_virtio_mem_req_ctx_get_chain(const hs_common_virtio_mem_req_ctx_t *ctx,
        hs_common_virtio_chain_t *chain);
void hs_common_virtio_mem_req_ctx_set_request(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t req_type, uint64_t addr, uint16_t nb_blocks,
        uint64_t token, uint32_t generation);
void hs_common_virtio_mem_req_ctx_get_request(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *req_type, uint64_t *addr, uint16_t *nb_blocks,
        uint64_t *token, uint32_t *generation);
void hs_common_virtio_mem_req_ctx_set_result(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t state, uint32_t result, uint32_t resp_type,
        uint16_t resp_state, bool has_write, bool done, uint32_t used_len);
void hs_common_virtio_mem_req_ctx_get_result(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *state, uint32_t *result, uint32_t *resp_type,
        uint16_t *resp_state, bool *has_write, bool *done, uint32_t *used_len);

struct hs_common_virtio_mem_t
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
};

typedef struct hs_common_virtio_mem_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_mem_runtime_t;

void hs_common_virtio_mem_runtime_init(hs_common_virtio_mem_runtime_t *runtime);
void hs_common_virtio_mem_runtime_set_io(hs_common_virtio_mem_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_mem_runtime_get_io(const hs_common_virtio_mem_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_mem_runtime_set_transport_version(
        hs_common_virtio_mem_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_mem_runtime_get_transport_version(
        const hs_common_virtio_mem_runtime_t *runtime);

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
