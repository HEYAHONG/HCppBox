/***************************************************************
 * Name:      virtio_queue.h
 * Purpose:   声明virtio队列结构与接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
#include "virtio_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_virtio_device;

typedef struct hs_common_virtio_queue
{
    struct hs_common_virtio_device *dev;
    uint32_t index;
    uint32_t size_max;
    uint32_t size;
    hs_common_virtio_queue_role_t role;

    uint64_t desc_addr, driver_addr, device_addr;
    uint16_t last_avail_idx;
    uint16_t used_idx;
    uint32_t next_avail_off;
    uint32_t avail_wrap;
    uint32_t next_used_off;
    uint32_t used_wrap;
    uint32_t inuse;
    uint32_t seq_next, seq_complete;

    uint16_t signalled_used;
    uint32_t notify_old, notify_new;
    uint32_t legacy_pfn, legacy_align;

    struct
    {
        uint32_t ready        : 1;
        uint32_t resetting    : 1;
        uint32_t broken       : 1;
        uint32_t legacy       : 1;
        uint32_t packed       : 1;
        uint32_t config_dirty : 1;
        uint32_t desc_set     : 1;
        uint32_t driver_set   : 1;
        uint32_t device_set   : 1;
        uint32_t signalled_used_valid : 1;
        uint32_t notify_pending : 1;
        uint32_t notify_wrap_toggled : 1;
    } flags;
} hs_common_virtio_queue_t;

typedef struct hs_common_virtio_queue_cursor
{
    uint32_t initialized : 1;
    uint32_t peeked;
    uint32_t inuse_add;
    uint32_t seq_base;
    uint16_t split_next_idx;
    uint32_t packed_off, packed_wrap;
} hs_common_virtio_queue_cursor_t;

size_t hs_common_virtio_queue_get_size(void);
hs_common_virtio_queue_t *hs_common_virtio_device_queue_get_locked(
        struct hs_common_virtio_device *dev, uint32_t index);

hs_common_virtio_error_t hs_common_virtio_queue_set_size_locked(hs_common_virtio_queue_t *q, uint32_t size);
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_set_device_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
hs_common_virtio_error_t hs_common_virtio_queue_set_device_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_set_device_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
hs_common_virtio_error_t hs_common_virtio_queue_enable_locked(hs_common_virtio_queue_t *q);
void hs_common_virtio_queue_disable_locked(hs_common_virtio_queue_t *q);
void hs_common_virtio_queue_reset_state_locked(hs_common_virtio_queue_t *q);
void hs_common_virtio_queue_reset_full_locked(hs_common_virtio_queue_t *q);
hs_common_virtio_error_t hs_common_virtio_queue_reset_with_hook_locked(
        struct hs_common_virtio_device *dev, hs_common_virtio_queue_t *q);
hs_common_virtio_error_t hs_common_virtio_queue_legacy_activate_locked(
        hs_common_virtio_queue_t *q, uint32_t pfn, uint32_t guest_page_size);
bool hs_common_virtio_queue_is_ready_locked(const hs_common_virtio_queue_t *q);
bool hs_common_virtio_queue_is_resetting_locked(const hs_common_virtio_queue_t *q);
bool hs_common_virtio_queue_is_empty_locked(hs_common_virtio_queue_t *q);

hs_common_virtio_error_t hs_common_virtio_queue_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count);
hs_common_virtio_error_t hs_common_virtio_queue_has_avail_locked(
        hs_common_virtio_queue_t *q, bool *has);

hs_common_virtio_error_t hs_common_virtio_queue_peek_begin_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
hs_common_virtio_error_t hs_common_virtio_queue_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain);
hs_common_virtio_error_t hs_common_virtio_queue_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
void hs_common_virtio_queue_peek_rollback_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);

hs_common_virtio_error_t hs_common_virtio_queue_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain);
hs_common_virtio_error_t hs_common_virtio_queue_complete_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *completion,
        bool *notified);
hs_common_virtio_error_t hs_common_virtio_queue_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified);
bool hs_common_virtio_queue_notify_used_locked(hs_common_virtio_queue_t *q);
hs_common_virtio_error_t hs_common_virtio_queue_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
