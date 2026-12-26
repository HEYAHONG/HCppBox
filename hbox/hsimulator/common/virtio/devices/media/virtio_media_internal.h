/***************************************************************
 * Name:      virtio_media_internal.h
 * Purpose:   声明virtio-media内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_MEDIA_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_MEDIA_INTERNAL_H__
#include "virtio_media.h"

#define VIRTIO_MEDIA_SESSION_FREE 0u
#define VIRTIO_MEDIA_SESSION_ACTIVE 1u
#define VIRTIO_MEDIA_SESSION_ERRORED 2u

hs_common_virtio_error_t virtio_media_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_media_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_media_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy);
uint32_t virtio_media_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_media_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_media_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_media_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_media_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
bool virtio_media_get_shm_region_cb(void *usr, const hs_common_virtio_device_t *base,
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out);

hs_common_virtio_error_t virtio_media_ops_init_cb(void *usr);
void virtio_media_ops_deinit_cb(void *usr);
hs_common_virtio_error_t virtio_media_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_media_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_media_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_media_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);

uint64_t virtio_media_next_token_locked(hs_common_virtio_media_t *dev);
void virtio_media_config_normalize_card(uint8_t card[32]);
void virtio_media_config_snapshot_locked(hs_common_virtio_media_t *dev);
void virtio_media_config_apply_pending_locked(hs_common_virtio_media_t *dev);

hs_common_virtio_media_session_t *virtio_media_session_find_locked(
        hs_common_virtio_media_t *dev, uint32_t session_id);
int virtio_media_session_alloc_locked(hs_common_virtio_media_t *dev);
uint32_t virtio_media_session_alloc_id_locked(hs_common_virtio_media_t *dev);
void virtio_media_session_clear_locked(hs_common_virtio_media_session_t *s);

void virtio_media_cmd_clear_locked(hs_common_virtio_media_t *dev);
void virtio_media_cmd_cancel_locked(hs_common_virtio_media_t *dev);
hs_common_virtio_error_t virtio_media_cmd_process_locked(hs_common_virtio_media_t *dev);
hs_common_virtio_error_t virtio_media_cmd_handle_completion_locked(
        hs_common_virtio_media_t *dev, int status);

bool virtio_media_ioctl_lookup(uint32_t code, uint8_t *dir, uint32_t *main_size);
void virtio_media_ioctl_apply_pointer_rules_locked(hs_common_virtio_media_t *dev);

void virtio_media_event_clear_locked(hs_common_virtio_media_t *dev);
bool virtio_media_eventq_valid_locked(hs_common_virtio_media_t *dev);
void virtio_media_events_poll_locked(hs_common_virtio_media_t *dev);
hs_common_virtio_error_t virtio_media_events_send_locked(hs_common_virtio_media_t *dev);
int virtio_media_event_push_internal_locked(hs_common_virtio_media_t *dev,
        const hs_common_virtio_media_event_rec_t *ev);

#endif // __HS_COMMON_VIRTIO_DEVICE_MEDIA_INTERNAL_H__
