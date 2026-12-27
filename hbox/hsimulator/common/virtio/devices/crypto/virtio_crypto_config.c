/***************************************************************
 * Name:      virtio_crypto_config.c
 * Purpose:   实现virtio-crypto配置空间、特性与就绪状态
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-11-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

#define VIRTIO_CRYPTO_CONFIG_SIZE 56u

bool virtio_crypto_neg_locked(const hs_common_virtio_crypto_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

static bool hs_common_virtio_crypto_feature_offered(const hs_common_virtio_crypto_t *dev,
        uint32_t bit)
{
    switch(bit)
    {
    case HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1:
        return dev->caps.revision_1 != 0;
    case HS_COMMON_VIRTIO_CRYPTO_F_CIPHER_STATELESS_MODE:
        return virtio_crypto_stateless_offered(dev, VIRTIO_CRYPTO_SERVICE_CIPHER);
    case HS_COMMON_VIRTIO_CRYPTO_F_HASH_STATELESS_MODE:
        return virtio_crypto_stateless_offered(dev, VIRTIO_CRYPTO_SERVICE_HASH);
    case HS_COMMON_VIRTIO_CRYPTO_F_MAC_STATELESS_MODE:
        return virtio_crypto_stateless_offered(dev, VIRTIO_CRYPTO_SERVICE_MAC);
    case HS_COMMON_VIRTIO_CRYPTO_F_AEAD_STATELESS_MODE:
        return virtio_crypto_stateless_offered(dev, VIRTIO_CRYPTO_SERVICE_AEAD);
    case HS_COMMON_VIRTIO_CRYPTO_F_AKCIPHER_STATELESS_MODE:
        return virtio_crypto_stateless_offered(dev, VIRTIO_CRYPTO_SERVICE_AKCIPHER);
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_crypto_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    for(uint32_t bit = 0; bit < 6u; bit++)
    {
        if(hs_common_virtio_crypto_feature_offered(d, bit))
        {
            hs_common_virtio_feature_set(out, bit);
        }
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_crypto_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    for(uint32_t bit = HS_COMMON_VIRTIO_CRYPTO_F_CIPHER_STATELESS_MODE;
        bit <= HS_COMMON_VIRTIO_CRYPTO_F_AKCIPHER_STATELESS_MODE; bit++)
    {
        if(!hs_common_virtio_feature_test(guest, bit))
        {
            continue;
        }
        if(!hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1))
        {
            return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
        }
        if(!hs_common_virtio_crypto_feature_offered(d, bit))
        {
            return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_crypto_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    (void)legacy;
    if(d != NULL && dev != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}

uint32_t virtio_crypto_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return VIRTIO_CRYPTO_CONFIG_SIZE;
}

bool virtio_crypto_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_CRYPTO_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_CRYPTO_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    hs_common_virtio_encode_u32(image + 0, d->hw_ready & 1u, legacy_native);
    hs_common_virtio_encode_u32(image + 4, d->max_dataqueues, legacy_native);
    hs_common_virtio_encode_u32(image + 8, d->services_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 12, d->cipher_algo_l_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 16, d->cipher_algo_h_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 20, d->hash_algo_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 24, d->mac_algo_l_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 28, d->mac_algo_h_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 32, d->aead_algo_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 36, d->max_cipher_key_len_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 40, d->max_auth_key_len_shown, legacy_native);
    hs_common_virtio_encode_u32(image + 44, d->akcipher_algo_shown, legacy_native);
    hs_common_virtio_encode_u64(image + 48, d->max_size, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_crypto_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_CRYPTO_CONFIG_SIZE)
    {
        return false;
    }
    return true;
}

uint32_t virtio_crypto_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL || index > d->max_dataqueues)
    {
        return 0;
    }
    return d->queue_size;
}

uint32_t virtio_crypto_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_crypto_t *d = (hs_common_virtio_crypto_t *)dev;
    if(d == NULL)
    {
        return 0;
    }
    if(index < d->max_dataqueues)
    {
        return 1u + index;
    }
    if(index == d->max_dataqueues)
    {
        return 0x100u;
    }
    return 0;
}

void virtio_crypto_update_hw_ready_locked(hs_common_virtio_crypto_t *dev,
        uint32_t desired)
{
    if(dev == NULL)
    {
        return;
    }
    desired &= 1u;
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->hw_ready_pending = desired;
        dev->hw_ready_pending_valid = 1;
        return;
    }
    if(desired == (dev->hw_ready & 1u))
    {
        dev->hw_ready_pending_valid = 0;
        dev->hw_ready_pending = desired;
        return;
    }
    uint32_t old = dev->hw_ready;
    dev->hw_ready = desired;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
       HS_COMMON_VIRTIO_OK)
    {
        dev->hw_ready = old;
        dev->hw_ready_pending = desired;
        dev->hw_ready_pending_valid = 1;
    }
    else
    {
        dev->hw_ready_pending_valid = 0;
        dev->hw_ready_pending = desired;
    }
}

void hs_common_virtio_crypto_set_hw_ready_locked(hs_common_virtio_crypto_t *dev,
        bool ready)
{
    virtio_crypto_update_hw_ready_locked(dev, ready ? 1u : 0u);
}

void hs_common_virtio_crypto_set_hw_ready(hs_common_virtio_crypto_t *dev, bool ready)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_crypto_set_hw_ready_locked(dev, ready);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_crypto_hw_ready_set_locked(hs_common_virtio_crypto_t *dev,
        bool ready)
{
    hs_common_virtio_crypto_set_hw_ready_locked(dev, ready);
}

void hs_common_virtio_crypto_hw_ready_set(hs_common_virtio_crypto_t *dev, bool ready)
{
    hs_common_virtio_crypto_set_hw_ready(dev, ready);
}

void virtio_crypto_poll_ready_locked(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if(dev->hw_ready_pending_valid)
    {
        uint32_t desired = dev->hw_ready_pending;
        virtio_crypto_update_hw_ready_locked(dev, desired);
    }
    if(dev->backend != NULL && dev->backend->is_ready != NULL)
    {
        uint32_t ready = dev->hw_ready;
        int ret = dev->backend->is_ready(dev, &ready);
        if(ret >= 0)
        {
            virtio_crypto_update_hw_ready_locked(dev, ready & 1u);
        }
    }
}
