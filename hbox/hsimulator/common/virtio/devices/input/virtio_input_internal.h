/***************************************************************
 * Name:      virtio_input_internal.h
 * Purpose:   声明virtio-input内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_INPUT_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_INPUT_INTERNAL_H__
#include "virtio_input.h"

hs_common_virtio_error_t virtio_input_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_input_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
uint32_t virtio_input_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_input_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_input_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_input_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_input_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
bool virtio_input_event_push_locked(hs_common_virtio_input_t *dev,
        uint16_t type, uint16_t code, uint32_t value);
hs_common_virtio_error_t virtio_input_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_input_queue_reset_cb(void *usr, uint32_t queue_index);
hs_common_virtio_suspend_result_t virtio_input_suspend_ready_cb(void *usr,
        const hs_common_virtio_device_t *base, bool suspend);
void virtio_input_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_input_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);
hs_common_virtio_error_t virtio_input_ops_init_cb(void *usr);
void virtio_input_ops_deinit_cb(void *usr);

#endif // __HS_COMMON_VIRTIO_DEVICE_INPUT_INTERNAL_H__
