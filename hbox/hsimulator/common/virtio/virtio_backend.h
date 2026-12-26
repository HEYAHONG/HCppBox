/***************************************************************
 * Name:      virtio_backend.h
 * Purpose:   声明virtio设备后端公共辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
#include "virtio_guest_mem.h"
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_virtio_device;

hs_common_virtio_error_t hs_common_virtio_chain_read(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, void *buf, size_t len,
        size_t *actual_len);
hs_common_virtio_error_t hs_common_virtio_chain_write(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, const void *buf, size_t len,
        size_t *actual_len);

#ifndef HS_COMMON_VIRTIO_BACKEND_SLOTS
#define HS_COMMON_VIRTIO_BACKEND_SLOTS 16u
#endif

typedef struct hs_common_virtio_backend_slot
{
    hs_common_virtio_queue_t *queue;
    hs_common_virtio_completion_t completion;
    void *ctx;
    uint64_t token;
    int32_t next;
    uint32_t used_len;
    uint32_t in_use : 1;
    uint32_t done : 1;
    uint32_t success : 1;
    uint32_t has_write : 1;
} hs_common_virtio_backend_slot_t;

typedef struct hs_common_virtio_backend
{
    struct hs_common_virtio_device *dev;
    hs_common_virtio_backend_slot_t *slots;
    uint32_t slot_count;
    int32_t head[HS_COMMON_VIRTIO_QUEUE_MAX];
    int32_t tail[HS_COMMON_VIRTIO_QUEUE_MAX];
    uint64_t next_token;
    struct { uint32_t initialized : 1; } flags;
} hs_common_virtio_backend_t;

size_t hs_common_virtio_backend_get_size(void);
hs_common_virtio_error_t hs_common_virtio_backend_init(hs_common_virtio_backend_t *b,
        struct hs_common_virtio_device *dev, hs_common_virtio_backend_slot_t *slots,
        uint32_t slot_count);
void hs_common_virtio_backend_deinit(hs_common_virtio_backend_t *b);

hs_common_virtio_error_t hs_common_virtio_backend_enqueue_locked(hs_common_virtio_backend_t *b,
        hs_common_virtio_queue_t *queue, const hs_common_virtio_chain_t *chain, void *ctx,
        uint32_t *slot_index_out, uint64_t *token_out);
hs_common_virtio_error_t hs_common_virtio_backend_mark_done_locked(hs_common_virtio_backend_t *b,
        uint32_t slot_index, uint64_t token, uint32_t used_len, bool has_write, bool success);
hs_common_virtio_error_t hs_common_virtio_backend_loop_locked(hs_common_virtio_backend_t *b);
hs_common_virtio_error_t hs_common_virtio_backend_cancel_queue_locked(hs_common_virtio_backend_t *b,
        uint32_t queue_index);
hs_common_virtio_error_t hs_common_virtio_backend_cancel_all_locked(hs_common_virtio_backend_t *b);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
