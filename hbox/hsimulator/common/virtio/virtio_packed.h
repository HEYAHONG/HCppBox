/***************************************************************
 * Name:      virtio_packed.h
 * Purpose:   声明virtio packed ring接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

hs_common_virtio_error_t hs_common_virtio_packed_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain);
hs_common_virtio_error_t hs_common_virtio_packed_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain);
hs_common_virtio_error_t hs_common_virtio_packed_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
hs_common_virtio_error_t hs_common_virtio_packed_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count);
hs_common_virtio_error_t hs_common_virtio_packed_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified);
bool hs_common_virtio_packed_notify_used_locked(hs_common_virtio_queue_t *q);
hs_common_virtio_error_t hs_common_virtio_packed_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify);
hs_common_virtio_error_t hs_common_virtio_packed_enable_init_locked(
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
