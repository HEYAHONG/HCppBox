/***************************************************************
 * Name:      virtio_blk_internal.h
 * Purpose:   声明virtio-blk内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BLK_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_BLK_INTERNAL_H__
#include "virtio_blk.h"

hs_common_virtio_error_t virtio_blk_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_blk_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_blk_features_commit_cb(void *usr, hs_common_virtio_device_t *base, bool legacy);
uint32_t virtio_blk_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_blk_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_blk_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);

void virtio_blk_slot_reset(hs_common_virtio_blk_slot_t *slot);
uint64_t virtio_blk_next_token_locked(hs_common_virtio_blk_t *dev);
hs_common_virtio_blk_slot_t *virtio_blk_find_slot_by_token_locked(
        hs_common_virtio_blk_t *dev, uint64_t token);
hs_common_virtio_error_t virtio_blk_handle_chain_locked(hs_common_virtio_blk_t *dev,
        uint32_t qidx, uint32_t pool_index, const hs_common_virtio_chain_t *chain);
hs_common_virtio_error_t virtio_blk_consume_queue_locked(hs_common_virtio_blk_t *dev,
        uint32_t qidx, uint32_t pool_index);
hs_common_virtio_error_t virtio_blk_complete_slot_locked(hs_common_virtio_blk_t *dev,
        hs_common_virtio_blk_slot_t *slot);
hs_common_virtio_error_t virtio_blk_process_done_slots_locked(hs_common_virtio_blk_t *dev,
        bool active);
hs_common_virtio_error_t virtio_blk_apply_pending_config_locked(hs_common_virtio_blk_t *dev);
hs_common_virtio_error_t virtio_blk_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_blk_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_blk_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_blk_loop_cb(void *usr, const hs_common_virtio_device_t *base);


hs_common_virtio_blk_slot_t *virtio_blk_alloc_slot(hs_common_virtio_blk_t *dev,
        uint32_t pool_index);
hs_common_virtio_blk_slot_t *virtio_blk_oldest_active_in_pool(
        hs_common_virtio_blk_t *dev, uint32_t pool_index);
hs_common_virtio_error_t virtio_blk_complete_chain_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write);
hs_common_virtio_error_t virtio_blk_zero_writable_locked(
        hs_common_virtio_blk_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t offset, uint32_t len);
hs_common_virtio_error_t virtio_blk_complete_status_direct_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t status, bool zero_pre);
hs_common_virtio_error_t virtio_blk_submit_slot_locked(
        hs_common_virtio_blk_t *dev, hs_common_virtio_blk_slot_t *slot,
        const hs_common_virtio_blk_req_view_t *view);
uint32_t virtio_blk_map_status(uint32_t status);
bool virtio_blk_neg_locked(hs_common_virtio_blk_t *dev, uint32_t bit);
bool virtio_blk_check_data_limits(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_chain_t *chain, bool is_write,
        uint64_t start, uint64_t len, uint32_t *status);
bool virtio_blk_range_valid(hs_common_virtio_blk_t *dev, uint64_t sector,
        uint64_t num_sectors);
void virtio_blk_zone_contrib(uint8_t state, int32_t *open, int32_t *active);
bool virtio_blk_zone_seq(const hs_common_virtio_blk_zone_t *z);
hs_common_virtio_error_t virtio_blk_handle_zone_report_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint64_t sector, uint64_t wlen,
        bool legacy);
hs_common_virtio_error_t virtio_blk_handle_zone_mgmt_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint32_t type, uint64_t sector,
        uint64_t wlen, bool legacy);
hs_common_virtio_error_t virtio_blk_handle_append_locked(
        hs_common_virtio_blk_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain, uint64_t sector, uint64_t rlen,
        uint64_t wlen, bool legacy);
const hs_common_virtio_blk_zone_t *virtio_blk_zone_find(hs_common_virtio_blk_t *dev,
        uint64_t sector, uint32_t *zone_idx);
hs_common_virtio_error_t virtio_blk_zone_check_sector(hs_common_virtio_blk_t *dev,
        uint64_t sector, uint32_t *zone_idx, uint32_t *status);
hs_common_virtio_error_t virtio_blk_zone_init_locked(hs_common_virtio_blk_t *dev);
uint32_t virtio_blk_zone_check_resources(hs_common_virtio_blk_t *dev,
        int32_t open_delta, int32_t active_delta);
void virtio_blk_zone_apply_slot_success(hs_common_virtio_blk_t *dev,
        hs_common_virtio_blk_slot_t *slot);

#endif // __HS_COMMON_VIRTIO_DEVICE_BLK_INTERNAL_H__
