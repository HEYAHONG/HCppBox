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


void hs_common_virtio_crypto_runtime_init(hs_common_virtio_crypto_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_crypto_runtime_set_io(hs_common_virtio_crypto_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL)
    {
        return;
    }
    if(mem != NULL)
    {
        runtime->mem = *mem;
    }
    else
    {
        hs_common_virtio_guest_mem_init(&runtime->mem);
    }
    if(lock != NULL)
    {
        runtime->lock = *lock;
    }
    else
    {
        hs_common_virtio_lock_init(&runtime->lock);
    }
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_crypto_runtime_get_io(const hs_common_virtio_crypto_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL)
        {
            *mem = runtime->mem;
        }
        else
        {
            hs_common_virtio_guest_mem_init(mem);
        }
    }
    if(lock != NULL)
    {
        if(runtime != NULL)
        {
            *lock = runtime->lock;
        }
        else
        {
            hs_common_virtio_lock_init(lock);
        }
    }
    if(irq != NULL)
    {
        *irq = runtime != NULL ? runtime->irq : NULL;
    }
    if(irq_usr != NULL)
    {
        *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
    }
}

void hs_common_virtio_crypto_runtime_set_transport_version(
        hs_common_virtio_crypto_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_crypto_runtime_get_transport_version(
        const hs_common_virtio_crypto_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_crypto_backend_init(hs_common_virtio_crypto_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_crypto_backend_set_usr(hs_common_virtio_crypto_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_crypto_backend_get_usr(
        const hs_common_virtio_crypto_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_crypto_virtio_crypto_ctrl_header_init(struct virtio_crypto_ctrl_header *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_op_header_init(struct virtio_crypto_op_header *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_inhdr_init(struct virtio_crypto_inhdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_create_session_input_init(struct virtio_crypto_create_session_input *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_destroy_session_input_init(struct virtio_crypto_destroy_session_input *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_cipher_session_flf_init(struct virtio_crypto_cipher_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_alg_chain_session_flf_init(struct virtio_crypto_alg_chain_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_sym_create_session_flf_init(struct virtio_crypto_sym_create_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_hash_create_session_flf_init(struct virtio_crypto_hash_create_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_mac_create_session_flf_init(struct virtio_crypto_mac_create_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_aead_create_session_flf_init(struct virtio_crypto_aead_create_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_akcipher_create_session_flf_init(struct virtio_crypto_akcipher_create_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_destroy_session_flf_init(struct virtio_crypto_destroy_session_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_rsa_session_para_init(struct virtio_crypto_rsa_session_para *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_ecdsa_session_para_init(struct virtio_crypto_ecdsa_session_para *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_init(struct virtio_crypto_hash_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_hash_data_flf_stateless_init(struct virtio_crypto_hash_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_init(struct virtio_crypto_mac_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_mac_data_flf_stateless_init(struct virtio_crypto_mac_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_init(struct virtio_crypto_cipher_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_init(struct virtio_crypto_alg_chain_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_init(struct virtio_crypto_sym_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_stateless_init(struct virtio_crypto_cipher_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_stateless_init(struct virtio_crypto_alg_chain_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_sym_data_flf_stateless_init(struct virtio_crypto_sym_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_init(struct virtio_crypto_aead_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_aead_data_flf_stateless_init(struct virtio_crypto_aead_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_init(struct virtio_crypto_akcipher_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_stateless_init(struct virtio_crypto_akcipher_data_flf_stateless *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_crypto_virtio_crypto_ipsec_data_flf_init(struct virtio_crypto_ipsec_data_flf *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}


void hs_common_virtio_crypto_caps_init(hs_common_virtio_crypto_caps_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_session_params_init(hs_common_virtio_crypto_session_params_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_hash_args_init(hs_common_virtio_crypto_hash_args_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_mac_args_init(hs_common_virtio_crypto_mac_args_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_cipher_args_init(hs_common_virtio_crypto_cipher_args_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_aead_args_init(hs_common_virtio_crypto_aead_args_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_akcipher_args_init(hs_common_virtio_crypto_akcipher_args_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_crypto_caps_set_services(hs_common_virtio_crypto_caps_t *obj, uint32_t services)
{
    if(obj == NULL) { return; }
    obj->services = services;
}
void hs_common_virtio_crypto_caps_get_services(const hs_common_virtio_crypto_caps_t *obj, uint32_t * services)
{
    if(services != NULL) { *services = obj != NULL ? obj->services : 0; }
}

void hs_common_virtio_crypto_caps_set_algorithms(hs_common_virtio_crypto_caps_t *obj, uint32_t cipher_algo_l, uint32_t cipher_algo_h, uint32_t hash_algo, uint32_t mac_algo_l, uint32_t mac_algo_h, uint32_t aead_algo, uint32_t akcipher_algo)
{
    if(obj == NULL) { return; }
    obj->cipher_algo_l = cipher_algo_l;
    obj->cipher_algo_h = cipher_algo_h;
    obj->hash_algo = hash_algo;
    obj->mac_algo_l = mac_algo_l;
    obj->mac_algo_h = mac_algo_h;
    obj->aead_algo = aead_algo;
    obj->akcipher_algo = akcipher_algo;
}
void hs_common_virtio_crypto_caps_get_algorithms(const hs_common_virtio_crypto_caps_t *obj, uint32_t * cipher_algo_l, uint32_t * cipher_algo_h, uint32_t * hash_algo, uint32_t * mac_algo_l, uint32_t * mac_algo_h, uint32_t * aead_algo, uint32_t * akcipher_algo)
{
    if(cipher_algo_l != NULL) { *cipher_algo_l = obj != NULL ? obj->cipher_algo_l : 0; }
    if(cipher_algo_h != NULL) { *cipher_algo_h = obj != NULL ? obj->cipher_algo_h : 0; }
    if(hash_algo != NULL) { *hash_algo = obj != NULL ? obj->hash_algo : 0; }
    if(mac_algo_l != NULL) { *mac_algo_l = obj != NULL ? obj->mac_algo_l : 0; }
    if(mac_algo_h != NULL) { *mac_algo_h = obj != NULL ? obj->mac_algo_h : 0; }
    if(aead_algo != NULL) { *aead_algo = obj != NULL ? obj->aead_algo : 0; }
    if(akcipher_algo != NULL) { *akcipher_algo = obj != NULL ? obj->akcipher_algo : 0; }
}

void hs_common_virtio_crypto_caps_set_limits(hs_common_virtio_crypto_caps_t *obj, uint32_t max_dataqueues, uint32_t max_cipher_key_len, uint32_t max_auth_key_len, uint64_t max_size)
{
    if(obj == NULL) { return; }
    obj->max_dataqueues = max_dataqueues;
    obj->max_cipher_key_len = max_cipher_key_len;
    obj->max_auth_key_len = max_auth_key_len;
    obj->max_size = max_size;
}
void hs_common_virtio_crypto_caps_get_limits(const hs_common_virtio_crypto_caps_t *obj, uint32_t * max_dataqueues, uint32_t * max_cipher_key_len, uint32_t * max_auth_key_len, uint64_t * max_size)
{
    if(max_dataqueues != NULL) { *max_dataqueues = obj != NULL ? obj->max_dataqueues : 0; }
    if(max_cipher_key_len != NULL) { *max_cipher_key_len = obj != NULL ? obj->max_cipher_key_len : 0; }
    if(max_auth_key_len != NULL) { *max_auth_key_len = obj != NULL ? obj->max_auth_key_len : 0; }
    if(max_size != NULL) { *max_size = obj != NULL ? obj->max_size : 0; }
}

void hs_common_virtio_crypto_caps_set_features(hs_common_virtio_crypto_caps_t *obj, bool revision_1, bool stateless_cipher, bool stateless_hash, bool stateless_mac, bool stateless_aead, bool stateless_akcipher, bool hw_ready)
{
    if(obj == NULL) { return; }
    obj->reserved = 0u;
    obj->revision_1 = revision_1 ? 1u : 0u;
    obj->stateless_cipher = stateless_cipher ? 1u : 0u;
    obj->stateless_hash = stateless_hash ? 1u : 0u;
    obj->stateless_mac = stateless_mac ? 1u : 0u;
    obj->stateless_aead = stateless_aead ? 1u : 0u;
    obj->stateless_akcipher = stateless_akcipher ? 1u : 0u;
    obj->hw_ready = hw_ready ? 1u : 0u;
}
void hs_common_virtio_crypto_caps_get_features(const hs_common_virtio_crypto_caps_t *obj, bool * revision_1, bool * stateless_cipher, bool * stateless_hash, bool * stateless_mac, bool * stateless_aead, bool * stateless_akcipher, bool * hw_ready)
{
    if(revision_1 != NULL) { *revision_1 = obj != NULL && obj->revision_1 != 0; }
    if(stateless_cipher != NULL) { *stateless_cipher = obj != NULL && obj->stateless_cipher != 0; }
    if(stateless_hash != NULL) { *stateless_hash = obj != NULL && obj->stateless_hash != 0; }
    if(stateless_mac != NULL) { *stateless_mac = obj != NULL && obj->stateless_mac != 0; }
    if(stateless_aead != NULL) { *stateless_aead = obj != NULL && obj->stateless_aead != 0; }
    if(stateless_akcipher != NULL) { *stateless_akcipher = obj != NULL && obj->stateless_akcipher != 0; }
    if(hw_ready != NULL) { *hw_ready = obj != NULL && obj->hw_ready != 0; }
}

void hs_common_virtio_crypto_session_params_set_service(hs_common_virtio_crypto_session_params_t *obj, uint32_t service, uint32_t algo, uint32_t op)
{
    if(obj == NULL) { return; }
    obj->service = service;
    obj->algo = algo;
    obj->op = op;
}
void hs_common_virtio_crypto_session_params_get_service(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * service, uint32_t * algo, uint32_t * op)
{
    if(service != NULL) { *service = obj != NULL ? obj->service : 0; }
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
    if(op != NULL) { *op = obj != NULL ? obj->op : 0; }
}

void hs_common_virtio_crypto_session_params_set_symmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode, uint32_t hash_algo, uint32_t hash_result_len, uint32_t cipher_key_len, uint32_t auth_key_len, uint32_t aad_len, uint32_t tag_len)
{
    if(obj == NULL) { return; }
    obj->sym_op_type = sym_op_type;
    obj->alg_chain_order = alg_chain_order;
    obj->hash_mode = hash_mode;
    obj->hash_algo = hash_algo;
    obj->hash_result_len = hash_result_len;
    obj->cipher_key_len = cipher_key_len;
    obj->auth_key_len = auth_key_len;
    obj->aad_len = aad_len;
    obj->tag_len = tag_len;
}
void hs_common_virtio_crypto_session_params_get_symmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode, uint32_t * hash_algo, uint32_t * hash_result_len, uint32_t * cipher_key_len, uint32_t * auth_key_len, uint32_t * aad_len, uint32_t * tag_len)
{
    if(sym_op_type != NULL) { *sym_op_type = obj != NULL ? obj->sym_op_type : 0; }
    if(alg_chain_order != NULL) { *alg_chain_order = obj != NULL ? obj->alg_chain_order : 0; }
    if(hash_mode != NULL) { *hash_mode = obj != NULL ? obj->hash_mode : 0; }
    if(hash_algo != NULL) { *hash_algo = obj != NULL ? obj->hash_algo : 0; }
    if(hash_result_len != NULL) { *hash_result_len = obj != NULL ? obj->hash_result_len : 0; }
    if(cipher_key_len != NULL) { *cipher_key_len = obj != NULL ? obj->cipher_key_len : 0; }
    if(auth_key_len != NULL) { *auth_key_len = obj != NULL ? obj->auth_key_len : 0; }
    if(aad_len != NULL) { *aad_len = obj != NULL ? obj->aad_len : 0; }
    if(tag_len != NULL) { *tag_len = obj != NULL ? obj->tag_len : 0; }
}

void hs_common_virtio_crypto_session_params_set_asymmetric(hs_common_virtio_crypto_session_params_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id, uint32_t key_type)
{
    if(obj == NULL) { return; }
    obj->rsa_padding_algo = rsa_padding_algo;
    obj->rsa_hash_algo = rsa_hash_algo;
    obj->ec_curve_id = ec_curve_id;
    obj->key_type = key_type;
}
void hs_common_virtio_crypto_session_params_get_asymmetric(const hs_common_virtio_crypto_session_params_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id, uint32_t * key_type)
{
    if(rsa_padding_algo != NULL) { *rsa_padding_algo = obj != NULL ? obj->rsa_padding_algo : 0; }
    if(rsa_hash_algo != NULL) { *rsa_hash_algo = obj != NULL ? obj->rsa_hash_algo : 0; }
    if(ec_curve_id != NULL) { *ec_curve_id = obj != NULL ? obj->ec_curve_id : 0; }
    if(key_type != NULL) { *key_type = obj != NULL ? obj->key_type : 0; }
}

void hs_common_virtio_crypto_hash_args_set_context(hs_common_virtio_crypto_hash_args_t *obj, uint64_t token, void * ctx)
{
    if(obj == NULL) { return; }
    obj->token = token;
    obj->ctx = ctx;
}
void hs_common_virtio_crypto_hash_args_get_context(const hs_common_virtio_crypto_hash_args_t *obj, uint64_t * token, void ** ctx)
{
    if(token != NULL) { *token = obj != NULL ? obj->token : 0; }
    if(ctx != NULL) { *ctx = obj != NULL ? obj->ctx : NULL; }
}

void hs_common_virtio_crypto_mac_args_set_context(hs_common_virtio_crypto_mac_args_t *obj, uint64_t token, void * ctx)
{
    if(obj == NULL) { return; }
    obj->token = token;
    obj->ctx = ctx;
}
void hs_common_virtio_crypto_mac_args_get_context(const hs_common_virtio_crypto_mac_args_t *obj, uint64_t * token, void ** ctx)
{
    if(token != NULL) { *token = obj != NULL ? obj->token : 0; }
    if(ctx != NULL) { *ctx = obj != NULL ? obj->ctx : NULL; }
}

void hs_common_virtio_crypto_cipher_args_set_context(hs_common_virtio_crypto_cipher_args_t *obj, uint64_t token, void * ctx)
{
    if(obj == NULL) { return; }
    obj->token = token;
    obj->ctx = ctx;
}
void hs_common_virtio_crypto_cipher_args_get_context(const hs_common_virtio_crypto_cipher_args_t *obj, uint64_t * token, void ** ctx)
{
    if(token != NULL) { *token = obj != NULL ? obj->token : 0; }
    if(ctx != NULL) { *ctx = obj != NULL ? obj->ctx : NULL; }
}

void hs_common_virtio_crypto_aead_args_set_context(hs_common_virtio_crypto_aead_args_t *obj, uint64_t token, void * ctx)
{
    if(obj == NULL) { return; }
    obj->token = token;
    obj->ctx = ctx;
}
void hs_common_virtio_crypto_aead_args_get_context(const hs_common_virtio_crypto_aead_args_t *obj, uint64_t * token, void ** ctx)
{
    if(token != NULL) { *token = obj != NULL ? obj->token : 0; }
    if(ctx != NULL) { *ctx = obj != NULL ? obj->ctx : NULL; }
}

void hs_common_virtio_crypto_akcipher_args_set_context(hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t token, void * ctx)
{
    if(obj == NULL) { return; }
    obj->token = token;
    obj->ctx = ctx;
}
void hs_common_virtio_crypto_akcipher_args_get_context(const hs_common_virtio_crypto_akcipher_args_t *obj, uint64_t * token, void ** ctx)
{
    if(token != NULL) { *token = obj != NULL ? obj->token : 0; }
    if(ctx != NULL) { *ctx = obj != NULL ? obj->ctx : NULL; }
}

void hs_common_virtio_crypto_hash_args_set_request(hs_common_virtio_crypto_hash_args_t *obj, uint32_t algo, const uint8_t * src, uint32_t src_len)
{
    if(obj == NULL) { return; }
    obj->algo = algo;
    obj->src = src;
    obj->src_len = src_len;
}
void hs_common_virtio_crypto_hash_args_get_request(const hs_common_virtio_crypto_hash_args_t *obj, uint32_t * algo, const uint8_t ** src, uint32_t * src_len)
{
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
    if(src != NULL) { *src = obj != NULL ? obj->src : NULL; }
    if(src_len != NULL) { *src_len = obj != NULL ? obj->src_len : 0; }
}

void hs_common_virtio_crypto_hash_args_set_output(hs_common_virtio_crypto_hash_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len)
{
    if(obj == NULL) { return; }
    obj->out = out;
    obj->out_cap = out_cap;
    obj->out_len = out_len;
}
void hs_common_virtio_crypto_hash_args_get_output(const hs_common_virtio_crypto_hash_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len)
{
    if(out != NULL) { *out = obj != NULL ? obj->out : NULL; }
    if(out_cap != NULL) { *out_cap = obj != NULL ? obj->out_cap : 0; }
    if(out_len != NULL) { *out_len = obj != NULL ? obj->out_len : 0; }
}

void hs_common_virtio_crypto_mac_args_set_algorithm(hs_common_virtio_crypto_mac_args_t *obj, uint32_t algo)
{
    if(obj == NULL) { return; }
    obj->algo = algo;
}
void hs_common_virtio_crypto_mac_args_get_algorithm(const hs_common_virtio_crypto_mac_args_t *obj, uint32_t * algo)
{
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
}

void hs_common_virtio_crypto_mac_args_set_auth_key(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len)
{
    if(obj == NULL) { return; }
    obj->auth_key = auth_key;
    obj->auth_key_len = auth_key_len;
}
void hs_common_virtio_crypto_mac_args_get_auth_key(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len)
{
    if(auth_key != NULL) { *auth_key = obj != NULL ? obj->auth_key : NULL; }
    if(auth_key_len != NULL) { *auth_key_len = obj != NULL ? obj->auth_key_len : 0; }
}

void hs_common_virtio_crypto_mac_args_set_input(hs_common_virtio_crypto_mac_args_t *obj, const uint8_t * src, uint32_t src_len)
{
    if(obj == NULL) { return; }
    obj->src = src;
    obj->src_len = src_len;
}
void hs_common_virtio_crypto_mac_args_get_input(const hs_common_virtio_crypto_mac_args_t *obj, const uint8_t ** src, uint32_t * src_len)
{
    if(src != NULL) { *src = obj != NULL ? obj->src : NULL; }
    if(src_len != NULL) { *src_len = obj != NULL ? obj->src_len : 0; }
}

void hs_common_virtio_crypto_mac_args_set_output(hs_common_virtio_crypto_mac_args_t *obj, uint8_t * out, uint32_t out_cap, uint32_t out_len)
{
    if(obj == NULL) { return; }
    obj->out = out;
    obj->out_cap = out_cap;
    obj->out_len = out_len;
}
void hs_common_virtio_crypto_mac_args_get_output(const hs_common_virtio_crypto_mac_args_t *obj, uint8_t ** out, uint32_t * out_cap, uint32_t * out_len)
{
    if(out != NULL) { *out = obj != NULL ? obj->out : NULL; }
    if(out_cap != NULL) { *out_cap = obj != NULL ? obj->out_cap : 0; }
    if(out_len != NULL) { *out_len = obj != NULL ? obj->out_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_algorithm(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t algo, uint32_t op, uint32_t sym_op_type, uint32_t alg_chain_order, uint32_t hash_mode)
{
    if(obj == NULL) { return; }
    obj->algo = algo;
    obj->op = op;
    obj->sym_op_type = sym_op_type;
    obj->alg_chain_order = alg_chain_order;
    obj->hash_mode = hash_mode;
}
void hs_common_virtio_crypto_cipher_args_get_algorithm(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * sym_op_type, uint32_t * alg_chain_order, uint32_t * hash_mode)
{
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
    if(op != NULL) { *op = obj != NULL ? obj->op : 0; }
    if(sym_op_type != NULL) { *sym_op_type = obj != NULL ? obj->sym_op_type : 0; }
    if(alg_chain_order != NULL) { *alg_chain_order = obj != NULL ? obj->alg_chain_order : 0; }
    if(hash_mode != NULL) { *hash_mode = obj != NULL ? obj->hash_mode : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_hash(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t hash_algo, uint32_t hash_result_len)
{
    if(obj == NULL) { return; }
    obj->hash_algo = hash_algo;
    obj->hash_result_len = hash_result_len;
}
void hs_common_virtio_crypto_cipher_args_get_hash(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * hash_algo, uint32_t * hash_result_len)
{
    if(hash_algo != NULL) { *hash_algo = obj != NULL ? obj->hash_algo : 0; }
    if(hash_result_len != NULL) { *hash_result_len = obj != NULL ? obj->hash_result_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_cipher_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * cipher_key, uint32_t cipher_key_len)
{
    if(obj == NULL) { return; }
    obj->cipher_key = cipher_key;
    obj->cipher_key_len = cipher_key_len;
}
void hs_common_virtio_crypto_cipher_args_get_cipher_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** cipher_key, uint32_t * cipher_key_len)
{
    if(cipher_key != NULL) { *cipher_key = obj != NULL ? obj->cipher_key : NULL; }
    if(cipher_key_len != NULL) { *cipher_key_len = obj != NULL ? obj->cipher_key_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_auth_key(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * auth_key, uint32_t auth_key_len)
{
    if(obj == NULL) { return; }
    obj->auth_key = auth_key;
    obj->auth_key_len = auth_key_len;
}
void hs_common_virtio_crypto_cipher_args_get_auth_key(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** auth_key, uint32_t * auth_key_len)
{
    if(auth_key != NULL) { *auth_key = obj != NULL ? obj->auth_key : NULL; }
    if(auth_key_len != NULL) { *auth_key_len = obj != NULL ? obj->auth_key_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_iv(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * iv, uint32_t iv_len)
{
    if(obj == NULL) { return; }
    obj->iv = iv;
    obj->iv_len = iv_len;
}
void hs_common_virtio_crypto_cipher_args_get_iv(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** iv, uint32_t * iv_len)
{
    if(iv != NULL) { *iv = obj != NULL ? obj->iv : NULL; }
    if(iv_len != NULL) { *iv_len = obj != NULL ? obj->iv_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_src(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * src, uint32_t src_len)
{
    if(obj == NULL) { return; }
    obj->src = src;
    obj->src_len = src_len;
}
void hs_common_virtio_crypto_cipher_args_get_src(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** src, uint32_t * src_len)
{
    if(src != NULL) { *src = obj != NULL ? obj->src : NULL; }
    if(src_len != NULL) { *src_len = obj != NULL ? obj->src_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_aad(hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t * aad, uint32_t aad_len)
{
    if(obj == NULL) { return; }
    obj->aad = aad;
    obj->aad_len = aad_len;
}
void hs_common_virtio_crypto_cipher_args_get_aad(const hs_common_virtio_crypto_cipher_args_t *obj, const uint8_t ** aad, uint32_t * aad_len)
{
    if(aad != NULL) { *aad = obj != NULL ? obj->aad : NULL; }
    if(aad_len != NULL) { *aad_len = obj != NULL ? obj->aad_len : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_offsets(hs_common_virtio_crypto_cipher_args_t *obj, uint32_t cipher_start_src_offset, uint32_t len_to_cipher, uint32_t hash_start_src_offset, uint32_t len_to_hash)
{
    if(obj == NULL) { return; }
    obj->cipher_start_src_offset = cipher_start_src_offset;
    obj->len_to_cipher = len_to_cipher;
    obj->hash_start_src_offset = hash_start_src_offset;
    obj->len_to_hash = len_to_hash;
}
void hs_common_virtio_crypto_cipher_args_get_offsets(const hs_common_virtio_crypto_cipher_args_t *obj, uint32_t * cipher_start_src_offset, uint32_t * len_to_cipher, uint32_t * hash_start_src_offset, uint32_t * len_to_hash)
{
    if(cipher_start_src_offset != NULL) { *cipher_start_src_offset = obj != NULL ? obj->cipher_start_src_offset : 0; }
    if(len_to_cipher != NULL) { *len_to_cipher = obj != NULL ? obj->len_to_cipher : 0; }
    if(hash_start_src_offset != NULL) { *hash_start_src_offset = obj != NULL ? obj->hash_start_src_offset : 0; }
    if(len_to_hash != NULL) { *len_to_hash = obj != NULL ? obj->len_to_hash : 0; }
}

void hs_common_virtio_crypto_cipher_args_set_output(hs_common_virtio_crypto_cipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len, uint8_t * hash_out, uint32_t hash_cap, uint32_t hash_len)
{
    if(obj == NULL) { return; }
    obj->dst = dst;
    obj->dst_cap = dst_cap;
    obj->dst_len = dst_len;
    obj->hash_out = hash_out;
    obj->hash_cap = hash_cap;
    obj->hash_len = hash_len;
}
void hs_common_virtio_crypto_cipher_args_get_output(const hs_common_virtio_crypto_cipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len, uint8_t ** hash_out, uint32_t * hash_cap, uint32_t * hash_len)
{
    if(dst != NULL) { *dst = obj != NULL ? obj->dst : NULL; }
    if(dst_cap != NULL) { *dst_cap = obj != NULL ? obj->dst_cap : 0; }
    if(dst_len != NULL) { *dst_len = obj != NULL ? obj->dst_len : 0; }
    if(hash_out != NULL) { *hash_out = obj != NULL ? obj->hash_out : NULL; }
    if(hash_cap != NULL) { *hash_cap = obj != NULL ? obj->hash_cap : 0; }
    if(hash_len != NULL) { *hash_len = obj != NULL ? obj->hash_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_algorithm(hs_common_virtio_crypto_aead_args_t *obj, uint32_t algo, uint32_t op, uint32_t tag_len)
{
    if(obj == NULL) { return; }
    obj->algo = algo;
    obj->op = op;
    obj->tag_len = tag_len;
}
void hs_common_virtio_crypto_aead_args_get_algorithm(const hs_common_virtio_crypto_aead_args_t *obj, uint32_t * algo, uint32_t * op, uint32_t * tag_len)
{
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
    if(op != NULL) { *op = obj != NULL ? obj->op : 0; }
    if(tag_len != NULL) { *tag_len = obj != NULL ? obj->tag_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_key(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * key, uint32_t key_len)
{
    if(obj == NULL) { return; }
    obj->key = key;
    obj->key_len = key_len;
}
void hs_common_virtio_crypto_aead_args_get_key(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** key, uint32_t * key_len)
{
    if(key != NULL) { *key = obj != NULL ? obj->key : NULL; }
    if(key_len != NULL) { *key_len = obj != NULL ? obj->key_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_iv(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * iv, uint32_t iv_len)
{
    if(obj == NULL) { return; }
    obj->iv = iv;
    obj->iv_len = iv_len;
}
void hs_common_virtio_crypto_aead_args_get_iv(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** iv, uint32_t * iv_len)
{
    if(iv != NULL) { *iv = obj != NULL ? obj->iv : NULL; }
    if(iv_len != NULL) { *iv_len = obj != NULL ? obj->iv_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_input(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * src, uint32_t src_len)
{
    if(obj == NULL) { return; }
    obj->src = src;
    obj->src_len = src_len;
}
void hs_common_virtio_crypto_aead_args_get_input(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** src, uint32_t * src_len)
{
    if(src != NULL) { *src = obj != NULL ? obj->src : NULL; }
    if(src_len != NULL) { *src_len = obj != NULL ? obj->src_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_aad(hs_common_virtio_crypto_aead_args_t *obj, const uint8_t * aad, uint32_t aad_len)
{
    if(obj == NULL) { return; }
    obj->aad = aad;
    obj->aad_len = aad_len;
}
void hs_common_virtio_crypto_aead_args_get_aad(const hs_common_virtio_crypto_aead_args_t *obj, const uint8_t ** aad, uint32_t * aad_len)
{
    if(aad != NULL) { *aad = obj != NULL ? obj->aad : NULL; }
    if(aad_len != NULL) { *aad_len = obj != NULL ? obj->aad_len : 0; }
}

void hs_common_virtio_crypto_aead_args_set_output(hs_common_virtio_crypto_aead_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len)
{
    if(obj == NULL) { return; }
    obj->dst = dst;
    obj->dst_cap = dst_cap;
    obj->dst_len = dst_len;
}
void hs_common_virtio_crypto_aead_args_get_output(const hs_common_virtio_crypto_aead_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len)
{
    if(dst != NULL) { *dst = obj != NULL ? obj->dst : NULL; }
    if(dst_cap != NULL) { *dst_cap = obj != NULL ? obj->dst_cap : 0; }
    if(dst_len != NULL) { *dst_len = obj != NULL ? obj->dst_len : 0; }
}

void hs_common_virtio_crypto_akcipher_args_set_algorithm(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t algo, uint32_t key_type, uint32_t opcode)
{
    if(obj == NULL) { return; }
    obj->algo = algo;
    obj->key_type = key_type;
    obj->opcode = opcode;
}
void hs_common_virtio_crypto_akcipher_args_get_algorithm(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * algo, uint32_t * key_type, uint32_t * opcode)
{
    if(algo != NULL) { *algo = obj != NULL ? obj->algo : 0; }
    if(key_type != NULL) { *key_type = obj != NULL ? obj->key_type : 0; }
    if(opcode != NULL) { *opcode = obj != NULL ? obj->opcode : 0; }
}

void hs_common_virtio_crypto_akcipher_args_set_key(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * key, uint32_t key_len)
{
    if(obj == NULL) { return; }
    obj->key = key;
    obj->key_len = key_len;
}
void hs_common_virtio_crypto_akcipher_args_get_key(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** key, uint32_t * key_len)
{
    if(key != NULL) { *key = obj != NULL ? obj->key : NULL; }
    if(key_len != NULL) { *key_len = obj != NULL ? obj->key_len : 0; }
}

void hs_common_virtio_crypto_akcipher_args_set_params(hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t rsa_padding_algo, uint32_t rsa_hash_algo, uint32_t ec_curve_id)
{
    if(obj == NULL) { return; }
    obj->rsa_padding_algo = rsa_padding_algo;
    obj->rsa_hash_algo = rsa_hash_algo;
    obj->ec_curve_id = ec_curve_id;
}
void hs_common_virtio_crypto_akcipher_args_get_params(const hs_common_virtio_crypto_akcipher_args_t *obj, uint32_t * rsa_padding_algo, uint32_t * rsa_hash_algo, uint32_t * ec_curve_id)
{
    if(rsa_padding_algo != NULL) { *rsa_padding_algo = obj != NULL ? obj->rsa_padding_algo : 0; }
    if(rsa_hash_algo != NULL) { *rsa_hash_algo = obj != NULL ? obj->rsa_hash_algo : 0; }
    if(ec_curve_id != NULL) { *ec_curve_id = obj != NULL ? obj->ec_curve_id : 0; }
}

void hs_common_virtio_crypto_akcipher_args_set_input(hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t * src, uint32_t src_len, uint32_t verify_data_len)
{
    if(obj == NULL) { return; }
    obj->src = src;
    obj->src_len = src_len;
    obj->verify_data_len = verify_data_len;
}
void hs_common_virtio_crypto_akcipher_args_get_input(const hs_common_virtio_crypto_akcipher_args_t *obj, const uint8_t ** src, uint32_t * src_len, uint32_t * verify_data_len)
{
    if(src != NULL) { *src = obj != NULL ? obj->src : NULL; }
    if(src_len != NULL) { *src_len = obj != NULL ? obj->src_len : 0; }
    if(verify_data_len != NULL) { *verify_data_len = obj != NULL ? obj->verify_data_len : 0; }
}

void hs_common_virtio_crypto_akcipher_args_set_output(hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t * dst, uint32_t dst_cap, uint32_t dst_len)
{
    if(obj == NULL) { return; }
    obj->dst = dst;
    obj->dst_cap = dst_cap;
    obj->dst_len = dst_len;
}
void hs_common_virtio_crypto_akcipher_args_get_output(const hs_common_virtio_crypto_akcipher_args_t *obj, uint8_t ** dst, uint32_t * dst_cap, uint32_t * dst_len)
{
    if(dst != NULL) { *dst = obj != NULL ? obj->dst : NULL; }
    if(dst_cap != NULL) { *dst_cap = obj != NULL ? obj->dst_cap : 0; }
    if(dst_len != NULL) { *dst_len = obj != NULL ? obj->dst_len : 0; }
}

void hs_common_virtio_crypto_backend_set_caps_ready(
        hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_caps_t *caps, uint32_t queue_size,
        int (*get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (*is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready))
{
    if(backend == NULL) { return; }
    if(caps != NULL) { backend->caps = *caps; } else { hs_common_virtio_crypto_caps_init(&backend->caps); }
    backend->queue_size = queue_size;
    backend->get_caps = get_caps;
    backend->is_ready = is_ready;
}
void hs_common_virtio_crypto_backend_get_caps_ready(
        const hs_common_virtio_crypto_backend_t *backend,
        hs_common_virtio_crypto_caps_t *caps, uint32_t *queue_size,
        int (**get_caps)(hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_caps_t *caps),
        int (**is_ready)(hs_common_virtio_crypto_t *dev, uint32_t *ready))
{
    if(caps != NULL) {
        if(backend != NULL) { *caps = backend->caps; } else { hs_common_virtio_crypto_caps_init(caps); }
    }
    if(queue_size != NULL) { *queue_size = backend != NULL ? backend->queue_size : 0u; }
    if(get_caps != NULL) { *get_caps = backend != NULL ? backend->get_caps : NULL; }
    if(is_ready != NULL) { *is_ready = backend != NULL ? backend->is_ready : NULL; }
}
void hs_common_virtio_crypto_backend_set_session_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        int (*session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (*session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle))
{
    if(backend == NULL) { return; }
    backend->session_create = session_create;
    backend->session_destroy = session_destroy;
}
void hs_common_virtio_crypto_backend_get_session_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**session_create)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, const hs_common_virtio_crypto_session_params_t *p, const uint8_t *key, uint32_t key_len, const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle),
        int (**session_destroy)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx, uintptr_t handle))
{
    if(session_create != NULL) { *session_create = backend != NULL ? backend->session_create : NULL; }
    if(session_destroy != NULL) { *session_destroy = backend != NULL ? backend->session_destroy : NULL; }
}
void hs_common_virtio_crypto_backend_set_hash_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args))
{
    if(backend == NULL) { return; }
    backend->hash = hash;
}
void hs_common_virtio_crypto_backend_get_hash_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**hash)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_hash_args_t *args))
{
    if(hash != NULL) { *hash = backend != NULL ? backend->hash : NULL; }
}
void hs_common_virtio_crypto_backend_set_mac_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args))
{
    if(backend == NULL) { return; }
    backend->mac = mac;
}
void hs_common_virtio_crypto_backend_get_mac_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**mac)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_mac_args_t *args))
{
    if(mac != NULL) { *mac = backend != NULL ? backend->mac : NULL; }
}
void hs_common_virtio_crypto_backend_set_cipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args))
{
    if(backend == NULL) { return; }
    backend->cipher = cipher;
}
void hs_common_virtio_crypto_backend_get_cipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**cipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_cipher_args_t *args))
{
    if(cipher != NULL) { *cipher = backend != NULL ? backend->cipher : NULL; }
}
void hs_common_virtio_crypto_backend_set_aead_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args))
{
    if(backend == NULL) { return; }
    backend->aead = aead;
}
void hs_common_virtio_crypto_backend_get_aead_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**aead)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_aead_args_t *args))
{
    if(aead != NULL) { *aead = backend != NULL ? backend->aead : NULL; }
}
void hs_common_virtio_crypto_backend_set_akcipher_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args))
{
    if(backend == NULL) { return; }
    backend->akcipher = akcipher;
}
void hs_common_virtio_crypto_backend_get_akcipher_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**akcipher)(hs_common_virtio_crypto_t *dev, uintptr_t session_handle, hs_common_virtio_crypto_akcipher_args_t *args))
{
    if(akcipher != NULL) { *akcipher = backend != NULL ? backend->akcipher : NULL; }
}
void hs_common_virtio_crypto_backend_set_ipsec_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len))
{
    if(backend == NULL) { return; }
    backend->ipsec = ipsec;
}
void hs_common_virtio_crypto_backend_get_ipsec_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**ipsec)(hs_common_virtio_crypto_t *dev, uintptr_t session_or_resource, const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *dst_len))
{
    if(ipsec != NULL) { *ipsec = backend != NULL ? backend->ipsec : NULL; }
}
void hs_common_virtio_crypto_backend_set_completion_callback(
        hs_common_virtio_crypto_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->poll_completions = poll_completions;
}
void hs_common_virtio_crypto_backend_get_completion_callback(
        const hs_common_virtio_crypto_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_crypto_t *dev, void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_crypto_t *poll_ctx, uint32_t max))
{
    if(poll_completions != NULL) { *poll_completions = backend != NULL ? backend->poll_completions : NULL; }
}
void hs_common_virtio_crypto_backend_set_lifecycle_callbacks(
        hs_common_virtio_crypto_backend_t *backend,
        void (*cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_crypto_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_crypto_backend_get_lifecycle_callbacks(
        const hs_common_virtio_crypto_backend_t *backend,
        void (**cancel)(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_crypto_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
