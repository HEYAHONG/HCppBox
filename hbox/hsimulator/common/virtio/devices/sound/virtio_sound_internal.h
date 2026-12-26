/***************************************************************
 * Name:      virtio_sound_internal.h
 * Purpose:   声明virtio-sound内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SOUND_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_SOUND_INTERNAL_H__
#include "virtio_sound.h"

#define VIRTIO_SOUND_STATE_UNINIT 0u
#define VIRTIO_SOUND_STATE_PARAMS_SET 1u
#define VIRTIO_SOUND_STATE_PREPARED 2u
#define VIRTIO_SOUND_STATE_STARTED 3u
#define VIRTIO_SOUND_STATE_STOPPED 4u
#define VIRTIO_SOUND_STATE_RELEASED 5u

hs_common_virtio_error_t virtio_sound_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_sound_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_sound_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy);
uint32_t virtio_sound_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_sound_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_sound_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_sound_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_sound_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);

hs_common_virtio_error_t virtio_sound_ops_init_cb(void *usr);
void virtio_sound_ops_deinit_cb(void *usr);
hs_common_virtio_error_t virtio_sound_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_sound_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_sound_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_sound_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);

bool virtio_sound_feature_offered(const hs_common_virtio_sound_t *dev, uint32_t bit);
bool virtio_sound_neg_locked(const hs_common_virtio_sound_t *dev, uint32_t bit);
uint64_t virtio_sound_next_token_locked(hs_common_virtio_sound_t *dev);

hs_common_virtio_error_t virtio_sound_ctrl_process_locked(hs_common_virtio_sound_t *dev);
hs_common_virtio_error_t virtio_sound_ctrl_handle_completion_locked(
        hs_common_virtio_sound_t *dev, int status);
void virtio_sound_ctrl_clear_locked(hs_common_virtio_sound_t *dev);
void virtio_sound_ctrl_cancel_locked(hs_common_virtio_sound_t *dev);
hs_common_virtio_error_t virtio_sound_ctrl_respond_status_locked(
        hs_common_virtio_sound_t *dev, uint32_t status);

hs_common_virtio_error_t virtio_sound_pcm_process_tx_locked(hs_common_virtio_sound_t *dev);
hs_common_virtio_error_t virtio_sound_pcm_process_rx_locked(hs_common_virtio_sound_t *dev);
void virtio_sound_pcm_clear_slots_locked(hs_common_virtio_sound_t *dev, bool tx, bool rx);
hs_common_virtio_error_t virtio_sound_pcm_reset_stream_locked(
        hs_common_virtio_sound_t *dev, uint32_t stream_id);
hs_common_virtio_error_t virtio_sound_pcm_drain_stream_io_locked(
        hs_common_virtio_sound_t *dev, uint32_t stream_id);
void virtio_sound_pcm_reset_all_streams_locked(hs_common_virtio_sound_t *dev);
bool virtio_sound_io_token_valid_locked(const hs_common_virtio_sound_t *dev,
        uint64_t token, void *ctx);

hs_common_virtio_error_t virtio_sound_event_try_send_locked(hs_common_virtio_sound_t *dev);
bool virtio_sound_eventq_valid_buffer_locked(hs_common_virtio_sound_t *dev);
void virtio_sound_events_poll_locked(hs_common_virtio_sound_t *dev);
void virtio_sound_events_clear_locked(hs_common_virtio_sound_t *dev);
void virtio_sound_apply_pending_jacks_locked(hs_common_virtio_sound_t *dev);
int virtio_sound_event_push_internal_locked(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev);

#endif // __HS_COMMON_VIRTIO_DEVICE_SOUND_INTERNAL_H__
