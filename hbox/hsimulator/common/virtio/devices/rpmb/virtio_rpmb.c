/***************************************************************
 * Name:      virtio_rpmb.c
 * Purpose:   实现virtio-rpmb设备包装
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rpmb_internal.h"
#include <string.h>

#define VIRTIO_RPMB_KEY_CACHE_SLOTS 8u

typedef struct
{
    void *usr;
    uint8_t key[32];
    uint32_t valid;
} virtio_rpmb_key_cache_entry_t;

static virtio_rpmb_key_cache_entry_t
        virtio_rpmb_key_cache[VIRTIO_RPMB_KEY_CACHE_SLOTS];

static virtio_rpmb_key_cache_entry_t *hs_common_virtio_rpmb_key_cache_find(void *backend_usr)
{
    if(backend_usr == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < VIRTIO_RPMB_KEY_CACHE_SLOTS; i++)
    {
        if(virtio_rpmb_key_cache[i].valid != 0 &&
           virtio_rpmb_key_cache[i].usr == backend_usr)
        {
            return &virtio_rpmb_key_cache[i];
        }
    }
    return NULL;
}

void virtio_rpmb_key_cache_store(void *backend_usr, const uint8_t key[32])
{
    if(backend_usr == NULL || key == NULL)
    {
        return;
    }
    virtio_rpmb_key_cache_entry_t *e = hs_common_virtio_rpmb_key_cache_find(backend_usr);
    if(e == NULL)
    {
        for(uint32_t i = 0; i < VIRTIO_RPMB_KEY_CACHE_SLOTS; i++)
        {
            if(virtio_rpmb_key_cache[i].valid == 0)
            {
                e = &virtio_rpmb_key_cache[i];
                break;
            }
        }
    }
    if(e == NULL)
    {
        /* 固定静态缓存耗尽时复用槽 0；正常单后端场景不会发生。 */
        e = &virtio_rpmb_key_cache[0];
    }
    memset(e, 0, sizeof(*e));
    e->usr = backend_usr;
    memcpy(e->key, key, 32);
    e->valid = 1;
}

bool virtio_rpmb_key_cache_load(void *backend_usr, uint8_t key[32])
{
    if(key == NULL)
    {
        return false;
    }
    virtio_rpmb_key_cache_entry_t *e = hs_common_virtio_rpmb_key_cache_find(backend_usr);
    if(e == NULL)
    {
        return false;
    }
    memcpy(key, e->key, 32);
    return true;
}

void virtio_rpmb_key_cache_clear(void *backend_usr)
{
    virtio_rpmb_key_cache_entry_t *e = hs_common_virtio_rpmb_key_cache_find(backend_usr);
    if(e != NULL)
    {
        memset(e, 0, sizeof(*e));
    }
}

static uint32_t hs_common_virtio_rpmb_queue_size_max_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    (void)base;
    return index == 0 ? HS_COMMON_VIRTIO_RPMB_QUEUE_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_rpmb_queue_role_get_cb(hs_common_virtio_device_t *base,
        uint32_t index)
{
    (void)base;
    return index == 0 ? HS_COMMON_VIRTIO_RPMB_ROLE_REQUEST : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_ops_init_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL || dev->backend == NULL || dev->backend->config == NULL ||
       dev->backend->key_present == NULL || dev->backend->key_program == NULL ||
       dev->backend->counter_get == NULL || dev->backend->counter_commit == NULL ||
       dev->backend->data_read_block == NULL || dev->backend->data_write_block == NULL ||
       dev->backend->mac_begin == NULL || dev->backend->mac_update == NULL ||
       dev->backend->mac_final == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->backend->config->capacity > 0x80u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *dev->backend;
    dev->backend = &dev->backend_copy;
    dev->config = *dev->backend_copy.config;
    dev->active = 0;
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_RPMB_SLOT_IDLE;
    memset(dev->resp_frame, 0, sizeof(dev->resp_frame));
    memset(dev->data_buf, 0, sizeof(dev->data_buf));
    memset(dev->mac_buf, 0, sizeof(dev->mac_buf));
    memset(dev->auth_key, 0, sizeof(dev->auth_key));
    dev->auth_key_valid = 0;
    if(dev->backend_copy.key_present(dev))
    {
        if(virtio_rpmb_key_cache_load(dev->backend_copy.usr, dev->auth_key))
        {
            dev->auth_key_valid = 1;
        }
    }
    else
    {
        virtio_rpmb_key_cache_clear(dev->backend_copy.usr);
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_rpmb_ops_deinit_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL)
    {
        return;
    }
    dev->active = 0;
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    if(dev->backend_copy.deinit != NULL)
    {
        dev->backend_copy.deinit(dev);
    }
}

size_t hs_common_virtio_rpmb_get_size(void)
{
    return sizeof(hs_common_virtio_rpmb_t);
}

hs_common_virtio_error_t hs_common_virtio_rpmb_init(hs_common_virtio_rpmb_t *dev,
        const hs_common_virtio_rpmb_backend_t *backend,
        const hs_common_virtio_rpmb_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_RPMB;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 3;
    ops->queue_count_max = 1;
    ops->get_features = virtio_rpmb_get_features_cb;
    ops->validate_features = virtio_rpmb_validate_features_cb;
    ops->config_size_get = virtio_rpmb_config_size_cb;
    ops->config_read = virtio_rpmb_config_read_cb;
    ops->config_write = virtio_rpmb_config_write_cb;
    ops->queue_size_max_get = hs_common_virtio_rpmb_queue_size_max_get_cb;
    ops->queue_role_get = hs_common_virtio_rpmb_queue_role_get_cb;
    ops->queue_notify = virtio_rpmb_queue_notify_cb;
    ops->queue_reset = virtio_rpmb_queue_reset_cb;
    ops->reset = virtio_rpmb_reset_cb;
    ops->loop = virtio_rpmb_loop_cb;
    ops->init = hs_common_virtio_rpmb_ops_init_cb;
    ops->deinit = hs_common_virtio_rpmb_ops_deinit_cb;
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

void hs_common_virtio_rpmb_deinit(hs_common_virtio_rpmb_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_rpmb_loop(hs_common_virtio_rpmb_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
