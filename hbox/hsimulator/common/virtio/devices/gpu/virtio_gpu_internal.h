/***************************************************************
 * Name:      virtio_gpu_internal.h
 * Purpose:   声明virtio-gpu内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_GPU_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_GPU_INTERNAL_H__
#include "virtio_gpu.h"

#define VIRTIO_GPU_OP_NONE 0u
#define VIRTIO_GPU_OP_EDID 1u
#define VIRTIO_GPU_OP_CREATE_2D 2u
#define VIRTIO_GPU_OP_UNREF 3u
#define VIRTIO_GPU_OP_ATTACH 4u
#define VIRTIO_GPU_OP_DETACH 5u
#define VIRTIO_GPU_OP_SET_SCANOUT 6u
#define VIRTIO_GPU_OP_SET_SCANOUT_BLOB 7u
#define VIRTIO_GPU_OP_FLUSH 8u
#define VIRTIO_GPU_OP_CAPSET_INFO 9u
#define VIRTIO_GPU_OP_UUID 10u
#define VIRTIO_GPU_OP_CREATE_BLOB 11u
#define VIRTIO_GPU_OP_MAP_BLOB 12u
#define VIRTIO_GPU_OP_UNMAP_BLOB 13u
#define VIRTIO_GPU_OP_CTX_CREATE 14u
#define VIRTIO_GPU_OP_CTX_DESTROY 15u
#define VIRTIO_GPU_OP_CTX_ATTACH 16u
#define VIRTIO_GPU_OP_CTX_DETACH 17u
#define VIRTIO_GPU_OP_CREATE_3D 18u
#define VIRTIO_GPU_OP_TRANSFER_3D 19u
#define VIRTIO_GPU_OP_SUBMIT_3D 20u
#define VIRTIO_GPU_OP_CURSOR_UPDATE 21u
#define VIRTIO_GPU_OP_CURSOR_MOVE 22u

uint64_t virtio_gpu_next_token_locked(hs_common_virtio_gpu_t *dev);

static inline uint64_t virtio_gpu_prepare_op_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t op)
{
    slot->token = virtio_gpu_next_token_locked(dev);
    slot->op = op;
    slot->pending = 0;
    slot->completion_ready = 0;
    return slot->token;
}

hs_common_virtio_error_t virtio_gpu_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_gpu_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_gpu_features_commit_cb(void *usr, hs_common_virtio_device_t *base, bool legacy);
uint32_t virtio_gpu_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_gpu_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_gpu_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_gpu_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_gpu_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
bool virtio_gpu_get_shm_region_cb(void *usr, const hs_common_virtio_device_t *base,
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out);

hs_common_virtio_error_t virtio_gpu_ops_init_cb(void *usr);
void virtio_gpu_ops_deinit_cb(void *usr);
hs_common_virtio_error_t virtio_gpu_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_gpu_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_gpu_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_gpu_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);

bool virtio_gpu_neg_locked(const hs_common_virtio_gpu_t *dev, uint32_t bit);
bool virtio_gpu_offered_locked(const hs_common_virtio_gpu_t *dev, uint32_t bit);
uint64_t virtio_gpu_next_token_locked(hs_common_virtio_gpu_t *dev);
void virtio_gpu_slot_release_locked(hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_complete_slot_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t used_len, bool has_write);
hs_common_virtio_error_t virtio_gpu_respond_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t resp_type, const uint8_t *payload,
        uint32_t payload_len);
hs_common_virtio_error_t virtio_gpu_respond_error_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t resp_type);
int virtio_gpu_map_backend_error(int status);
hs_common_virtio_error_t virtio_gpu_process_queue_locked(hs_common_virtio_gpu_t *dev,
        uint32_t qidx);
hs_common_virtio_error_t virtio_gpu_handle_completion_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, int status);
hs_common_virtio_error_t virtio_gpu_blob_handle_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_blob_cmd_create_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_blob_cmd_set_scanout_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_blob_cmd_map_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_blob_cmd_unmap_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
hs_common_virtio_error_t virtio_gpu_blob_unref_start_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot);
bool virtio_gpu_shm_exists(const hs_common_virtio_gpu_t *dev);
bool virtio_gpu_shm_get(const hs_common_virtio_gpu_t *dev, uint64_t *base, uint64_t *length);
hs_common_virtio_gpu_resource_t *virtio_gpu_resource_find_locked(
        hs_common_virtio_gpu_t *dev, uint32_t resource_id);
hs_common_virtio_gpu_context_t *virtio_gpu_context_find_locked(
        hs_common_virtio_gpu_t *dev, uint32_t ctx_id);
hs_common_virtio_gpu_context_t *virtio_gpu_context_alloc_locked(
        hs_common_virtio_gpu_t *dev);
hs_common_virtio_gpu_resource_t *virtio_gpu_resource_alloc_locked(
        hs_common_virtio_gpu_t *dev);
void virtio_gpu_resource_clear_locked(hs_common_virtio_gpu_resource_t *res);
bool virtio_gpu_format_valid(uint32_t format);
void virtio_gpu_apply_deferred_event_locked(hs_common_virtio_gpu_t *dev);
void virtio_gpu_poll_events_locked(hs_common_virtio_gpu_t *dev);

#endif // __HS_COMMON_VIRTIO_DEVICE_GPU_INTERNAL_H__
