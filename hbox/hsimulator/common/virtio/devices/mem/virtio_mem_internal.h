/***************************************************************
 * Name:      virtio_mem_internal.h
 * Purpose:   声明virtio-mem内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_MEM_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_MEM_INTERNAL_H__
#include "virtio_mem.h"

#define VIRTIO_MEM_STATE_IDLE 0u
#define VIRTIO_MEM_STATE_WAIT 1u

hs_common_virtio_error_t virtio_mem_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_mem_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_mem_features_commit_cb(void *usr, hs_common_virtio_device_t *base, bool legacy);
uint32_t virtio_mem_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_mem_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_mem_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);

hs_common_virtio_error_t virtio_mem_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_mem_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_mem_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_mem_loop_cb(void *usr, const hs_common_virtio_device_t *base);

hs_common_virtio_error_t virtio_mem_apply_pending_config_locked(hs_common_virtio_mem_t *dev);

#endif // __HS_COMMON_VIRTIO_DEVICE_MEM_INTERNAL_H__
