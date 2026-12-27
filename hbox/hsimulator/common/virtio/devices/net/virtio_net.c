/***************************************************************
 * Name:      virtio_net.c
 * Purpose:   实现virtio-net设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_net_internal.h"
#include <string.h>

static bool hs_common_virtio_net_req_feature(const hs_common_virtio_net_params_t *p, uint32_t bit)
{
    return hs_common_virtio_feature_test(&p->requested_features, bit);
}

hs_common_virtio_error_t virtio_net_ops_init_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || self->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->backend_copy = *self->backend;
    self->backend = &self->backend_copy;
    self->params = self->backend_copy.params;
    hs_common_virtio_net_params_t *p = &self->params;
    if(p->max_virtqueue_pairs < 1u ||
       p->max_virtqueue_pairs > HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(p->mtu < 68u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!(p->speed <= 0x7fffffffu || p->speed == 0xffffffffu))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!(p->duplex == 0u || p->duplex == 1u || p->duplex == 0xffu))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(p->rss_max_key_size > HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE ||
       p->rss_max_indirection_table_length > HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t caps = self->backend_copy.caps[0];
    bool hash_cap = (caps & HS_COMMON_VIRTIO_NET_CAP_RX_HASH) != 0;
    if(hash_cap && (hs_common_virtio_net_req_feature(p, HS_COMMON_VIRTIO_NET_F_RSS) ||
                    hs_common_virtio_net_req_feature(p, HS_COMMON_VIRTIO_NET_F_HASH_REPORT)))
    {
        if(p->rss_max_key_size < HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if(hash_cap && hs_common_virtio_net_req_feature(p, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        if(p->rss_max_indirection_table_length <
           HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if(hs_common_virtio_net_req_feature(p, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT))
    {
        if(p->max_rss_contexts < 1u ||
           p->max_rss_contexts > HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    else if(p->max_rss_contexts > HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((2u * HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS + 1u) >
       HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memcpy(self->initial_mac, p->mac, 6);
    memcpy(self->mac, p->mac, 6);
    self->mtu = p->mtu;
    self->speed = p->speed;
    self->initial_speed = p->speed;
    self->duplex = p->duplex;
    self->initial_duplex = p->duplex;
    self->initial_link_up = p->link_up ? 1u : 0u;
    self->link_up = self->initial_link_up;
    self->announce = 0;
    self->standby = p->standby ? 1u : 0u;
    self->mq_mode = 0;
    self->active_tx_pairs = 1u;
    self->active_rx_pairs = 1u;
    self->enabled_tx_mask = 1u;
    self->enabled_rx_mask = 1u;
    self->next_token = 0;
    self->next_generation = 0;
    self->cvq_command_num = 0;
    self->cvq_ok_num = 0;
    self->last_rx_rr = 0;
    self->suspend_failed = 0;
    self->drain_for_suspend = 0;
    self->rx_poll_wanted = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_net_ops_deinit_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL)
    {
        return;
    }
    for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
    {
        hs_common_virtio_net_queue_state_t *qs = &self->qstate[qi];
        for(uint32_t off = 0; off < qs->tx_count; off++)
        {
            uint32_t idx = (qs->tx_head + off) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
            hs_common_virtio_net_tx_slot_t *s = &qs->tx_slots[idx];
            if(s->token != 0)
            {
                if(self->backend_copy.tx_cancel != NULL)
                {
                    self->backend_copy.tx_cancel(self, s->token, s);
                }
                s->token = 0;
            }
            s->state = VIRTIO_NET_SLOT_IDLE;
        }
        qs->tx_head = 0;
        qs->tx_tail = 0;
        qs->tx_count = 0;
        memset(qs->rx_pool, 0, sizeof(qs->rx_pool));
        qs->rx_head = 0;
        qs->rx_count = 0;
    }
    if(self->backend_copy.stop != NULL)
    {
        self->backend_copy.stop(self);
    }
}

size_t hs_common_virtio_net_get_size(void)
{
    return sizeof(hs_common_virtio_net_t);
}

hs_common_virtio_error_t hs_common_virtio_net_init(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_NET;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 28u;
    uint32_t pairs = backend->params.max_virtqueue_pairs;
    if(pairs < 1u || pairs > HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS)
    {
        pairs = HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS;
    }
    uint32_t qcount = 2u * pairs + 1u;
    if(qcount > HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    ops->queue_count_max = qcount;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_net_get_features_cb;
    ops->validate_features = virtio_net_validate_features_cb;
    ops->features_commit = virtio_net_features_commit_cb;
    ops->config_size_get = virtio_net_config_size_cb;
    ops->config_read = virtio_net_config_read_cb;
    ops->config_write = virtio_net_config_write_cb;
    ops->queue_size_max_get = virtio_net_queue_size_max_get_cb;
    ops->queue_role_get = virtio_net_queue_role_get_cb;
    ops->queue_notify = virtio_net_queue_notify_cb;
    ops->queue_reset = virtio_net_queue_reset_cb;
    ops->suspend_ready = virtio_net_suspend_ready_cb;
    ops->reset = virtio_net_reset_cb;
    ops->loop = virtio_net_loop_cb;
    ops->init = virtio_net_ops_init_cb;
    ops->deinit = virtio_net_ops_deinit_cb;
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

void hs_common_virtio_net_deinit(hs_common_virtio_net_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_net_loop(hs_common_virtio_net_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
