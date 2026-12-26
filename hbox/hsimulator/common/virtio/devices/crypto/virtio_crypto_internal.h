/***************************************************************
 * Name:      virtio_crypto_internal.h
 * Purpose:   声明virtio-crypto内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CRYPTO_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_CRYPTO_INTERNAL_H__
#include "virtio_crypto.h"

#define VIRTIO_CRYPTO_OP_NONE 0u
#define VIRTIO_CRYPTO_OP_CTRL_CREATE 1u
#define VIRTIO_CRYPTO_OP_CTRL_DESTROY 2u
#define VIRTIO_CRYPTO_OP_DATA_HASH 3u
#define VIRTIO_CRYPTO_OP_DATA_MAC 4u
#define VIRTIO_CRYPTO_OP_DATA_CIPHER 5u
#define VIRTIO_CRYPTO_OP_DATA_AEAD 6u
#define VIRTIO_CRYPTO_OP_DATA_AKCIPHER 7u

#define VIRTIO_CRYPTO_NO_DATA_OWNER 0xffffffffu

hs_common_virtio_error_t virtio_crypto_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_crypto_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_crypto_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy);
uint32_t virtio_crypto_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_crypto_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_crypto_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_crypto_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_crypto_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);

hs_common_virtio_error_t virtio_crypto_ops_init_cb(void *usr);
void virtio_crypto_ops_deinit_cb(void *usr);
hs_common_virtio_error_t virtio_crypto_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_crypto_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_crypto_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_crypto_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);

bool virtio_crypto_neg_locked(const hs_common_virtio_crypto_t *dev, uint32_t bit);
bool virtio_crypto_service_offered(const hs_common_virtio_crypto_t *dev, uint32_t service);
bool virtio_crypto_stateless_offered(const hs_common_virtio_crypto_t *dev, uint32_t service);
bool virtio_crypto_validate_caps(const hs_common_virtio_crypto_t *dev);
bool virtio_crypto_cipher_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo);
bool virtio_crypto_hash_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo);
bool virtio_crypto_mac_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo);
bool virtio_crypto_aead_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo);
bool virtio_crypto_akcipher_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo);
uint32_t virtio_crypto_map_status(const hs_common_virtio_crypto_t *dev,
        uint32_t service, uint32_t opcode, int status);
void virtio_crypto_poll_ready_locked(hs_common_virtio_crypto_t *dev);
void virtio_crypto_update_hw_ready_locked(hs_common_virtio_crypto_t *dev,
        uint32_t desired);

uint64_t virtio_crypto_next_token_locked(hs_common_virtio_crypto_t *dev);
void virtio_crypto_slot_release_locked(hs_common_virtio_crypto_slot_t *slot);
hs_common_virtio_crypto_session_t *virtio_crypto_session_find_active_locked(
        hs_common_virtio_crypto_t *dev, uint64_t session_id);
hs_common_virtio_crypto_session_t *virtio_crypto_session_find_index_locked(
        hs_common_virtio_crypto_t *dev, uint32_t index);
int virtio_crypto_session_alloc_locked(hs_common_virtio_crypto_t *dev);
uint64_t virtio_crypto_session_alloc_id_locked(hs_common_virtio_crypto_t *dev);
void virtio_crypto_session_release_locked(hs_common_virtio_crypto_t *dev,
        uint32_t index);
void virtio_crypto_sessions_clear_locked(hs_common_virtio_crypto_t *dev);

hs_common_virtio_error_t virtio_crypto_ctrl_respond_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        bool is_create, uint64_t session_id, uint32_t status);
hs_common_virtio_error_t virtio_crypto_ctrl_handle_completion_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot, int status);
hs_common_virtio_error_t virtio_crypto_process_ctrlq_locked(
        hs_common_virtio_crypto_t *dev);
hs_common_virtio_error_t virtio_crypto_ctrl_create_session_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        uint32_t opcode, uint32_t flf_len, const uint8_t *flf, uint32_t flf_avail);
hs_common_virtio_error_t virtio_crypto_ctrl_destroy_session_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        uint32_t opcode, uint32_t flf_len, const uint8_t *flf);

hs_common_virtio_error_t virtio_crypto_data_handle_completion_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot, int status);
hs_common_virtio_error_t virtio_crypto_process_dataq_locked(
        hs_common_virtio_crypto_t *dev, uint32_t qidx);

#endif // __HS_COMMON_VIRTIO_DEVICE_CRYPTO_INTERNAL_H__
