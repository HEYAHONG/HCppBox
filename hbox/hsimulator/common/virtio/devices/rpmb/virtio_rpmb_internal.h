/***************************************************************
 * Name:      virtio_rpmb_internal.h
 * Purpose:   声明virtio-rpmb内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_RPMB_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_RPMB_INTERNAL_H__
#include "virtio_rpmb.h"

#define VIRTIO_RPMB_SLOT_IDLE 0u
#define VIRTIO_RPMB_SLOT_ARMED 1u

#define VIRTIO_RPMB_FRAME_OFF_KEY_MAC 196u
#define VIRTIO_RPMB_FRAME_OFF_DATA 228u
#define VIRTIO_RPMB_FRAME_OFF_NONCE 484u
#define VIRTIO_RPMB_FRAME_OFF_WRITE_COUNTER 500u
#define VIRTIO_RPMB_FRAME_OFF_ADDRESS 504u
#define VIRTIO_RPMB_FRAME_OFF_BLOCK_COUNT 506u
#define VIRTIO_RPMB_FRAME_OFF_RESULT 508u
#define VIRTIO_RPMB_FRAME_OFF_REQ_RESP 510u
#define VIRTIO_RPMB_FRAME_MAC_LEN 284u

hs_common_virtio_error_t virtio_rpmb_get_features_cb(hs_common_virtio_device_t *dev,
        hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_rpmb_validate_features_cb(hs_common_virtio_device_t *dev,
        const hs_common_virtio_features_t *guest);
uint32_t virtio_rpmb_config_size_cb(hs_common_virtio_device_t *dev);
bool virtio_rpmb_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_rpmb_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);

hs_common_virtio_error_t virtio_rpmb_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_rpmb_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index);
void virtio_rpmb_reset_cb(hs_common_virtio_device_t *dev, bool legacy);
hs_common_virtio_error_t virtio_rpmb_loop_cb(hs_common_virtio_device_t *dev);

void virtio_rpmb_put_u16_be(uint8_t *p, uint16_t v);
void virtio_rpmb_put_u32_be(uint8_t *p, uint32_t v);
uint16_t virtio_rpmb_get_u16_be(const uint8_t *p);
uint32_t virtio_rpmb_get_u32_be(const uint8_t *p);
void virtio_rpmb_frame_init(uint8_t frame[512]);
hs_common_virtio_error_t virtio_rpmb_process_active_locked(hs_common_virtio_rpmb_t *dev);

void virtio_rpmb_key_cache_store(void *backend_usr, const uint8_t key[32]);
bool virtio_rpmb_key_cache_load(void *backend_usr, uint8_t key[32]);
void virtio_rpmb_key_cache_clear(void *backend_usr);

#endif // __HS_COMMON_VIRTIO_DEVICE_RPMB_INTERNAL_H__
