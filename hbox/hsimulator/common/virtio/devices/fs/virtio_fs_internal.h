/***************************************************************
 * Name:      virtio_fs_internal.h
 * Purpose:   声明virtio-fs内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_FS_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_FS_INTERNAL_H__
#include "virtio_fs.h"

hs_common_virtio_error_t virtio_fs_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_fs_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
uint32_t virtio_fs_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_fs_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_fs_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);
uint32_t virtio_fs_queue_role_for_index(hs_common_virtio_fs_t *dev, uint32_t index);
hs_common_virtio_error_t virtio_fs_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_fs_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_fs_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_fs_loop_cb(void *usr, const hs_common_virtio_device_t *base);

uint32_t virtio_fs_encode_u32_big(uint8_t *buf, uint32_t v, uint32_t big_endian);
uint32_t virtio_fs_decode_u32_big(const uint8_t *buf, uint32_t big_endian);
uint64_t virtio_fs_decode_u64_big(const uint8_t *buf, uint32_t big_endian);
uint16_t virtio_fs_decode_u16_big(const uint8_t *buf, uint32_t big_endian);
void virtio_fs_encode_u32_endian(uint8_t *buf, uint32_t v, uint32_t big_endian);
void virtio_fs_encode_u16_endian(uint8_t *buf, uint16_t v, uint32_t big_endian);
void virtio_fs_encode_u64_endian(uint8_t *buf, uint64_t v, uint32_t big_endian);

hs_common_virtio_error_t virtio_fs_complete_chain_locked(hs_common_virtio_fs_t *dev,
        uint32_t queue_index, const hs_common_virtio_chain_t *chain,
        uint32_t used_len, bool has_write);
hs_common_virtio_error_t virtio_fs_complete_slot_locked(hs_common_virtio_fs_t *dev,
        hs_common_virtio_fs_slot_t *slot);
hs_common_virtio_error_t virtio_fs_process_done_slots_locked(hs_common_virtio_fs_t *dev);
hs_common_virtio_error_t virtio_fs_consume_queue_step_locked(
        hs_common_virtio_fs_t *dev, uint32_t queue_index, bool *processed);
hs_common_virtio_error_t virtio_fs_deliver_notifications_locked(hs_common_virtio_fs_t *dev,
        bool force);
void virtio_fs_cancel_queue_slots_locked(hs_common_virtio_fs_t *dev, uint32_t queue_index);
void virtio_fs_cancel_all_slots_locked(hs_common_virtio_fs_t *dev);
void virtio_fs_slot_reset(hs_common_virtio_fs_slot_t *slot);

#endif // __HS_COMMON_VIRTIO_DEVICE_FS_INTERNAL_H__
