/***************************************************************
 * Name:      virtio_scsi_internal.h
 * Purpose:   声明virtio-scsi内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SCSI_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_SCSI_INTERNAL_H__
#include "virtio_scsi.h"

hs_common_virtio_error_t virtio_scsi_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_scsi_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
uint32_t virtio_scsi_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_scsi_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_scsi_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);

hs_common_virtio_error_t virtio_scsi_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_scsi_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_scsi_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_scsi_loop_cb(void *usr, const hs_common_virtio_device_t *base);

void virtio_scsi_slot_reset(hs_common_virtio_scsi_slot_t *slot);
uint64_t virtio_scsi_next_token_locked(hs_common_virtio_scsi_t *dev);
hs_common_virtio_scsi_slot_t *virtio_scsi_alloc_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t virtio_scsi_complete_req_chain_locked(
        hs_common_virtio_scsi_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write);
hs_common_virtio_scsi_slot_t *virtio_scsi_find_req_slot_locked(
        hs_common_virtio_scsi_t *dev, uint64_t token);
hs_common_virtio_scsi_slot_t *virtio_scsi_find_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev, uint64_t token);
hs_common_virtio_error_t virtio_scsi_complete_req_slot_locked(
        hs_common_virtio_scsi_t *dev, hs_common_virtio_scsi_slot_t *slot);
hs_common_virtio_error_t virtio_scsi_complete_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev, hs_common_virtio_scsi_slot_t *slot);

hs_common_virtio_error_t virtio_scsi_process_req_locked(hs_common_virtio_scsi_t *dev,
        uint32_t qidx, uint32_t pool_index);
hs_common_virtio_error_t virtio_scsi_process_ctrl_locked(hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t virtio_scsi_process_done_slots_locked(hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t virtio_scsi_event_deliver_pending_locked(hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t virtio_scsi_event_deliver_missed_locked(hs_common_virtio_scsi_t *dev);
hs_common_virtio_error_t virtio_scsi_push_event_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason, bool *delivered);
bool virtio_scsi_subscription_allows_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint32_t reason);
void virtio_scsi_record_subscription_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint32_t mask);
void virtio_scsi_clear_pending_events_locked(hs_common_virtio_scsi_t *dev);
void virtio_scsi_cancel_req_slots_qidx_locked(hs_common_virtio_scsi_t *dev,
        uint32_t qidx, uint32_t pool_index);
void virtio_scsi_cancel_ctrl_slots_locked(hs_common_virtio_scsi_t *dev);
void virtio_scsi_cancel_all_req_slots_locked(hs_common_virtio_scsi_t *dev);
bool virtio_scsi_validate_lun_for_ctrl_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint8_t *response);
bool virtio_scsi_validate_lun_for_req_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8]);

#endif // __HS_COMMON_VIRTIO_DEVICE_SCSI_INTERNAL_H__
