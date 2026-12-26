/***************************************************************
 * Name:      virtio_scmi_internal.h
 * Purpose:   声明virtio-scmi内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SCMI_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_SCMI_INTERNAL_H__
#include "virtio_scmi.h"

hs_common_virtio_error_t virtio_scmi_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_scmi_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest);
void virtio_scmi_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy);
uint32_t virtio_scmi_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index);
uint32_t virtio_scmi_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index);
bool virtio_scmi_get_shm_region_cb(hs_common_virtio_device_t *dev, 
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out);

hs_common_virtio_error_t virtio_scmi_ops_init_cb(hs_common_virtio_device_t *dev);
void virtio_scmi_ops_deinit_cb(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t virtio_scmi_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_scmi_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index);
void virtio_scmi_reset_cb(hs_common_virtio_device_t *dev, bool legacy);
hs_common_virtio_error_t virtio_scmi_loop_cb(hs_common_virtio_device_t *dev);

bool virtio_scmi_neg_locked(const hs_common_virtio_scmi_t *dev, uint32_t bit);
uint64_t virtio_scmi_next_token_locked(hs_common_virtio_scmi_t *dev);
void virtio_scmi_cmd_clear_locked(hs_common_virtio_scmi_t *dev);
void virtio_scmi_cmd_cancel_locked(hs_common_virtio_scmi_t *dev);
hs_common_virtio_error_t virtio_scmi_cmd_process_locked(hs_common_virtio_scmi_t *dev);
hs_common_virtio_error_t virtio_scmi_cmd_handle_completion_locked(
        hs_common_virtio_scmi_t *dev, int status);

void virtio_scmi_event_clear_locked(hs_common_virtio_scmi_t *dev);
bool virtio_scmi_eventq_valid_locked(hs_common_virtio_scmi_t *dev);
void virtio_scmi_events_poll_locked(hs_common_virtio_scmi_t *dev);
hs_common_virtio_error_t virtio_scmi_events_send_locked(hs_common_virtio_scmi_t *dev);
int virtio_scmi_event_push_internal_locked(hs_common_virtio_scmi_t *dev,
        const hs_common_virtio_scmi_p2a_msg_t *msg);

#endif // __HS_COMMON_VIRTIO_DEVICE_SCMI_INTERNAL_H__
