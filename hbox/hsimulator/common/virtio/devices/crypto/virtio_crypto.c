/***************************************************************
 * Name:      virtio_crypto.c
 * Purpose:   实现virtio-crypto设备包装、初始化与调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

uint64_t virtio_crypto_next_token_locked(hs_common_virtio_crypto_t *dev)
{
    do
    {
        dev->next_token++;
        if(dev->next_token == 0)
        {
            dev->next_token = 1;
        }
    } while(dev->next_token == 0);
    return dev->next_token;
}

void virtio_crypto_slot_release_locked(hs_common_virtio_crypto_slot_t *slot)
{
    if(slot == NULL)
    {
        return;
    }
    hs_common_virtio_crypto_t *dev = slot->dev;
    uint32_t qidx = slot->qidx;
    memset(slot, 0, sizeof(*slot));
    slot->dev = dev;
    slot->qidx = qidx;
}

static void virtio_crypto_cleanup_locked(hs_common_virtio_crypto_t *dev,
        bool cancel_backend)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t nslots = dev->max_dataqueues + 1u;
    if(nslots > HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u)
    {
        nslots = HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u;
    }
    for(uint32_t i = 0; i < nslots; i++)
    {
        hs_common_virtio_crypto_slot_t *slot = &dev->slots[i];
        if(slot->dev == dev && slot->token != 0 && dev->backend != NULL &&
           dev->backend->cancel != NULL)
        {
            dev->backend->cancel(dev->backend->usr, slot->token, slot);
        }
        slot->token = 0;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u; i++)
    {
        virtio_crypto_slot_release_locked(&dev->slots[i]);
        dev->slots[i].dev = dev;
        dev->slots[i].qidx = i;
    }
    if(cancel_backend && dev->backend != NULL && dev->backend->reset != NULL)
    {
        dev->backend->reset(dev->backend->usr);
    }
    virtio_crypto_sessions_clear_locked(dev);
    dev->data_active = 0;
    dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
    dev->hw_ready_pending_valid = 0;
    dev->hw_ready_pending = 0;
    memset(dev->data_in, 0, sizeof(dev->data_in));
    memset(dev->data_out, 0, sizeof(dev->data_out));
    memset(dev->ctrl_buf, 0, sizeof(dev->ctrl_buf));
}

hs_common_virtio_error_t virtio_crypto_ops_init_cb(void *usr)
{
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_crypto_backend_t *b = dev->backend;
    dev->caps = b->caps;
    if(b->get_caps != NULL)
    {
        hs_common_virtio_crypto_caps_t tmp = dev->caps;
        int ret = b->get_caps(b->usr, &tmp);
        if(ret < 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(ret == 0)
        {
            dev->caps = tmp;
        }
    }
    if(!virtio_crypto_validate_caps(dev))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->queue_size < 1u ||
       b->queue_size > HS_COMMON_VIRTIO_CRYPTO_MAX_QUEUE_SIZE ||
       b->queue_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->max_dataqueues = dev->caps.max_dataqueues;
    dev->queue_size = b->queue_size;
    dev->services_shown = dev->caps.services & 0x1fu;
    bool have_cipher = (dev->services_shown & (1u << VIRTIO_CRYPTO_SERVICE_CIPHER)) != 0;
    bool have_hash = (dev->services_shown & (1u << VIRTIO_CRYPTO_SERVICE_HASH)) != 0;
    bool have_mac = (dev->services_shown & (1u << VIRTIO_CRYPTO_SERVICE_MAC)) != 0;
    bool have_aead = (dev->services_shown & (1u << VIRTIO_CRYPTO_SERVICE_AEAD)) != 0;
    bool have_ak = (dev->services_shown & (1u << VIRTIO_CRYPTO_SERVICE_AKCIPHER)) != 0;
    dev->cipher_algo_l_shown = have_cipher ? dev->caps.cipher_algo_l : 0;
    dev->cipher_algo_h_shown = have_cipher ? dev->caps.cipher_algo_h : 0;
    dev->hash_algo_shown = have_hash ? dev->caps.hash_algo : 0;
    dev->mac_algo_l_shown = have_mac ? dev->caps.mac_algo_l : 0;
    dev->mac_algo_h_shown = have_mac ? dev->caps.mac_algo_h : 0;
    dev->aead_algo_shown = have_aead ? dev->caps.aead_algo : 0;
    dev->akcipher_algo_shown = have_ak ? dev->caps.akcipher_algo : 0;
    dev->max_cipher_key_len_shown = have_cipher ? dev->caps.max_cipher_key_len : 0;
    dev->max_auth_key_len_shown = have_mac ? dev->caps.max_auth_key_len : 0;
    dev->max_size = dev->caps.max_size;
    dev->hw_ready = dev->caps.hw_ready & 1u;
    dev->hw_ready_pending_valid = 0;
    dev->hw_ready_pending = 0;
    dev->data_active = 0;
    dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
    dev->next_token = 0;
    dev->next_session_id = 0;
    dev->rr_next = 0;
    memset(dev->sessions, 0, sizeof(dev->sessions));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u; i++)
    {
        memset(&dev->slots[i], 0, sizeof(dev->slots[i]));
        dev->slots[i].dev = dev;
        dev->slots[i].qidx = i;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_crypto_ops_deinit_cb(void *usr)
{
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_crypto_cleanup_locked(dev, true);
}

size_t hs_common_virtio_crypto_get_size(void)
{
    return sizeof(hs_common_virtio_crypto_t);
}

hs_common_virtio_error_t hs_common_virtio_crypto_init(hs_common_virtio_crypto_t *dev,
        const hs_common_virtio_crypto_backend_t *backend,
        const hs_common_virtio_crypto_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u; i++)
    {
        dev->slots[i].dev = dev;
        dev->slots[i].qidx = i;
    }
    dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    uint32_t nq = backend->caps.max_dataqueues;
    if(nq < 1u || nq > HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES)
    {
        nq = 1u;
    }
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_CRYPTO;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 56u;
    ops->queue_count_max = nq + 1u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_crypto_get_features_cb;
    ops->validate_features = virtio_crypto_validate_features_cb;
    ops->features_commit = virtio_crypto_features_commit_cb;
    ops->config_size_get = virtio_crypto_config_size_cb;
    ops->config_read = virtio_crypto_config_read_cb;
    ops->config_write = virtio_crypto_config_write_cb;
    ops->queue_size_max_get = virtio_crypto_queue_size_max_get_cb;
    ops->queue_role_get = virtio_crypto_queue_role_get_cb;
    ops->queue_notify = virtio_crypto_queue_notify_cb;
    ops->queue_reset = virtio_crypto_queue_reset_cb;
    ops->reset = virtio_crypto_reset_cb;
    ops->loop = virtio_crypto_loop_cb;
    ops->init = virtio_crypto_ops_init_cb;
    ops->deinit = virtio_crypto_ops_deinit_cb;
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = ops;
    cfg.usr = dev;
    cfg.mem = runtime->mem;
    cfg.lock = runtime->lock;
    cfg.irq = runtime->irq;
    cfg.irq_usr = runtime->irq_usr;
    cfg.transport_version = runtime->transport_version;
    hs_common_virtio_error_t err = hs_common_virtio_device_init(&dev->base, &cfg);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_mmio_init(&dev->mmio, &dev->base, runtime->transport_version);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_device_deinit(&dev->base);
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_crypto_deinit(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_crypto_loop(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_crypto_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_crypto_cleanup_locked(dev, true);
    uint32_t ready = dev->caps.hw_ready & 1u;
    if(dev->backend != NULL && dev->backend->is_ready != NULL)
    {
        uint32_t reported = ready;
        int ret = dev->backend->is_ready(dev->backend->usr, &reported);
        if(ret >= 0)
        {
            ready = reported & 1u;
        }
    }
    dev->hw_ready = ready;
    dev->rr_next = 0;
}

hs_common_virtio_error_t virtio_crypto_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    if(dev == NULL || queue_index > dev->max_dataqueues)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_crypto_slot_t *slot = &dev->slots[queue_index];
    if(slot->dev != dev)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == dev->max_dataqueues)
    {
        if(slot->in_use && slot->token != 0 && dev->backend != NULL &&
           dev->backend->cancel != NULL)
        {
            dev->backend->cancel(dev->backend->usr, slot->token, slot);
        }
        if(slot->in_use && slot->session_index_valid != 0)
        {
            hs_common_virtio_crypto_session_t *sess =
                    virtio_crypto_session_find_index_locked(dev, slot->session_index);
            if(sess != NULL && sess->state == 1u)
            {
                virtio_crypto_session_release_locked(dev, slot->session_index);
            }
        }
        slot->token = 0;
        virtio_crypto_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->data_active && dev->data_owner_qidx == queue_index)
    {
        if(slot->in_use && slot->token != 0 && dev->backend != NULL &&
           dev->backend->cancel != NULL)
        {
            dev->backend->cancel(dev->backend->usr, slot->token, slot);
        }
        slot->token = 0;
        virtio_crypto_slot_release_locked(slot);
        dev->data_active = 0;
        dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
    }
    else if(slot->in_use)
    {
        if(slot->token != 0 && dev->backend != NULL && dev->backend->cancel != NULL)
        {
            dev->backend->cancel(dev->backend->usr, slot->token, slot);
        }
        slot->token = 0;
        virtio_crypto_slot_release_locked(slot);
    }
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_crypto_completion_cb(void *poll_ctx, uint64_t token,
        void *req_ctx, int status)
{
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)poll_ctx;
    if(dev == NULL || token == 0)
    {
        return;
    }
    uint32_t nslots = dev->max_dataqueues + 1u;
    if(nslots > HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u)
    {
        nslots = HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u;
    }
    for(uint32_t i = 0; i < nslots; i++)
    {
        hs_common_virtio_crypto_slot_t *s = &dev->slots[i];
        if(s->dev == dev && s->in_use && s->pending && s->token == token &&
           req_ctx == (void *)s && !s->completion_ready)
        {
            s->completion_status = status;
            s->completion_ready = 1;
            break;
        }
    }
}

hs_common_virtio_error_t virtio_crypto_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    (void)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(&dev->base) &&
                  hs_common_virtio_device_config_update_allowed_locked(&dev->base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(&dev->base);
    if(active)
    {
        virtio_crypto_poll_ready_locked(dev);
    }
    uint32_t nslots = dev->max_dataqueues + 1u;
    if(nslots > HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u)
    {
        nslots = HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES + 1u;
    }
    bool any_pending = false;
    for(uint32_t i = 0; i < nslots; i++)
    {
        hs_common_virtio_crypto_slot_t *s = &dev->slots[i];
        if(s->dev != dev || !s->pending)
        {
            continue;
        }
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, i);
        if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
           !hs_common_virtio_queue_is_resetting_locked(q))
        {
            any_pending = true;
        }
    }
    if(any_pending && (active || drain) && dev->backend != NULL &&
       dev->backend->poll_completions != NULL)
    {
        (void)dev->backend->poll_completions(dev->backend->usr,
                virtio_crypto_completion_cb, dev, 8u);
    }
    for(uint32_t i = 0; i < nslots; i++)
    {
        hs_common_virtio_crypto_slot_t *s = &dev->slots[i];
        if(s->dev != dev || !s->in_use || !s->pending || !s->completion_ready)
        {
            continue;
        }
        s->pending = 0;
        int status = s->completion_status;
        s->completion_ready = 0;
        hs_common_virtio_error_t err;
        if(s->is_control)
        {
            err = virtio_crypto_ctrl_handle_completion_locked(dev, s, status);
        }
        else
        {
            err = virtio_crypto_data_handle_completion_locked(dev, s, status);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(active)
    {
        hs_common_virtio_error_t err = virtio_crypto_process_ctrlq_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t n = dev->max_dataqueues;
        for(uint32_t off = 0; off < n && !dev->data_active; off++)
        {
            uint32_t qidx = (dev->rr_next + off) % n;
            err = virtio_crypto_process_dataq_locked(dev, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_crypto_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_crypto_t *dev = (hs_common_virtio_crypto_t *)usr;
    if(dev == NULL || queue_index > dev->max_dataqueues)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == dev->max_dataqueues)
    {
        return virtio_crypto_process_ctrlq_locked(dev);
    }
    return virtio_crypto_process_dataq_locked(dev, queue_index);
}
