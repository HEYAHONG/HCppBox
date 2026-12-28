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

/* public struct helpers */
void hs_common_virtio_net_tx_meta_init(hs_common_virtio_net_tx_meta_t *meta)
{
    if(meta == NULL) return;
    memset(meta, 0, sizeof(*meta));
}

void hs_common_virtio_net_tx_meta_set_flags_gso(hs_common_virtio_net_tx_meta_t *meta,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size)
{
    if(meta == NULL) return;
    meta->flags = flags;
    meta->gso_type = gso_type;
    meta->hdr_len = hdr_len;
    meta->gso_size = gso_size;
}

void hs_common_virtio_net_tx_meta_get_flags_gso(const hs_common_virtio_net_tx_meta_t *meta,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size)
{
    if(flags != NULL) *flags = meta != NULL ? meta->flags : 0;
    if(gso_type != NULL) *gso_type = meta != NULL ? meta->gso_type : 0;
    if(hdr_len != NULL) *hdr_len = meta != NULL ? meta->hdr_len : 0;
    if(gso_size != NULL) *gso_size = meta != NULL ? meta->gso_size : 0;
}

void hs_common_virtio_net_tx_meta_set_csum(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t csum_start, uint16_t csum_offset)
{
    if(meta == NULL) return;
    meta->csum_start = csum_start;
    meta->csum_offset = csum_offset;
}

void hs_common_virtio_net_tx_meta_get_csum(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *csum_start, uint16_t *csum_offset)
{
    if(csum_start != NULL) *csum_start = meta != NULL ? meta->csum_start : 0;
    if(csum_offset != NULL) *csum_offset = meta != NULL ? meta->csum_offset : 0;
}

void hs_common_virtio_net_tx_meta_set_tunnel(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset)
{
    if(meta == NULL) return;
    meta->outer_th_offset = outer_th_offset;
    meta->inner_nh_offset = inner_nh_offset;
    meta->outer_nh_offset = outer_nh_offset;
}

void hs_common_virtio_net_tx_meta_get_tunnel(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset)
{
    if(outer_th_offset != NULL) *outer_th_offset = meta != NULL ? meta->outer_th_offset : 0;
    if(inner_nh_offset != NULL) *inner_nh_offset = meta != NULL ? meta->inner_nh_offset : 0;
    if(outer_nh_offset != NULL) *outer_nh_offset = meta != NULL ? meta->outer_nh_offset : 0;
}

void hs_common_virtio_net_tx_meta_set_payload_len(hs_common_virtio_net_tx_meta_t *meta,
        uint32_t payload_len)
{
    if(meta == NULL) return;
    meta->payload_len = payload_len;
}

uint32_t hs_common_virtio_net_tx_meta_get_payload_len(
        const hs_common_virtio_net_tx_meta_t *meta)
{
    return meta != NULL ? meta->payload_len : 0;
}

void hs_common_virtio_net_tx_packet_init(hs_common_virtio_net_tx_packet_t *pkt)
{
    if(pkt == NULL) return;
    memset(pkt, 0, sizeof(*pkt));
    hs_common_virtio_net_tx_meta_init(&pkt->meta);
}

void hs_common_virtio_net_tx_packet_set_queue(hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t queue_index, uint32_t slot)
{
    if(pkt == NULL) return;
    pkt->queue_index = queue_index;
    pkt->slot = slot;
}

void hs_common_virtio_net_tx_packet_get_queue(const hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t *queue_index, uint32_t *slot)
{
    if(queue_index != NULL) *queue_index = pkt != NULL ? pkt->queue_index : 0;
    if(slot != NULL) *slot = pkt != NULL ? pkt->slot : 0;
}

void hs_common_virtio_net_tx_packet_set_meta(hs_common_virtio_net_tx_packet_t *pkt,
        const hs_common_virtio_net_tx_meta_t *meta)
{
    if(pkt == NULL) return;
    if(meta != NULL) pkt->meta = *meta;
    else hs_common_virtio_net_tx_meta_init(&pkt->meta);
}

void hs_common_virtio_net_tx_packet_get_meta(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_meta_t *meta)
{
    if(meta == NULL) return;
    if(pkt != NULL) *meta = pkt->meta;
    else hs_common_virtio_net_tx_meta_init(meta);
}

void hs_common_virtio_net_tx_packet_set_reader(hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn read, hs_common_virtio_net_tx_slot_t *read_ctx)
{
    if(pkt == NULL) return;
    pkt->read = read;
    pkt->read_ctx = read_ctx;
}

void hs_common_virtio_net_tx_packet_get_reader(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn *read, hs_common_virtio_net_tx_slot_t **read_ctx)
{
    if(read != NULL) *read = pkt != NULL ? pkt->read : NULL;
    if(read_ctx != NULL) *read_ctx = pkt != NULL ? pkt->read_ctx : NULL;
}

void hs_common_virtio_net_tx_completion_init(
        hs_common_virtio_net_tx_completion_t *completion)
{
    if(completion == NULL) return;
    memset(completion, 0, sizeof(*completion));
}

void hs_common_virtio_net_tx_completion_set_token(
        hs_common_virtio_net_tx_completion_t *completion, uint64_t token, void *ctx)
{
    if(completion == NULL) return;
    completion->token = token;
    completion->ctx = ctx;
}

void hs_common_virtio_net_tx_completion_get_token(
        const hs_common_virtio_net_tx_completion_t *completion, uint64_t *token, void **ctx)
{
    if(token != NULL) *token = completion != NULL ? completion->token : 0;
    if(ctx != NULL) *ctx = completion != NULL ? completion->ctx : NULL;
}

void hs_common_virtio_net_tx_completion_set_result(
        hs_common_virtio_net_tx_completion_t *completion, uint8_t status,
        uint32_t tx_bytes, uint32_t segments, uint64_t segments_bytes)
{
    if(completion == NULL) return;
    completion->status = status;
    memset(completion->pad, 0, sizeof(completion->pad));
    completion->tx_bytes = tx_bytes;
    completion->segments = segments;
    completion->segments_bytes = segments_bytes;
}

void hs_common_virtio_net_tx_completion_get_result(
        const hs_common_virtio_net_tx_completion_t *completion, uint8_t *status,
        uint32_t *tx_bytes, uint32_t *segments, uint64_t *segments_bytes)
{
    if(status != NULL) *status = completion != NULL ? completion->status : 0;
    if(tx_bytes != NULL) *tx_bytes = completion != NULL ? completion->tx_bytes : 0;
    if(segments != NULL) *segments = completion != NULL ? completion->segments : 0;
    if(segments_bytes != NULL) *segments_bytes =
            completion != NULL ? completion->segments_bytes : 0;
}

void hs_common_virtio_net_rx_packet_init(hs_common_virtio_net_rx_packet_t *pkt)
{
    if(pkt == NULL) return;
    memset(pkt, 0, sizeof(*pkt));
}

void hs_common_virtio_net_rx_packet_set_queue_hint(
        hs_common_virtio_net_rx_packet_t *pkt, uint16_t queue_hint)
{
    if(pkt == NULL) return;
    pkt->queue_hint = queue_hint;
}

uint16_t hs_common_virtio_net_rx_packet_get_queue_hint(
        const hs_common_virtio_net_rx_packet_t *pkt)
{
    return pkt != NULL ? pkt->queue_hint : 0;
}

void hs_common_virtio_net_rx_packet_set_flags_gso(hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size,
        bool gso_ecn)
{
    if(pkt == NULL) return;
    pkt->flags = flags;
    pkt->gso_type = gso_type;
    pkt->hdr_len = hdr_len;
    pkt->gso_size = gso_size;
    pkt->gso_ecn = gso_ecn ? 1u : 0u;
}

void hs_common_virtio_net_rx_packet_get_flags_gso(const hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size,
        bool *gso_ecn)
{
    if(flags != NULL) *flags = pkt != NULL ? pkt->flags : 0;
    if(gso_type != NULL) *gso_type = pkt != NULL ? pkt->gso_type : 0;
    if(hdr_len != NULL) *hdr_len = pkt != NULL ? pkt->hdr_len : 0;
    if(gso_size != NULL) *gso_size = pkt != NULL ? pkt->gso_size : 0;
    if(gso_ecn != NULL) *gso_ecn = pkt != NULL ? (pkt->gso_ecn != 0) : false;
}

void hs_common_virtio_net_rx_packet_set_csum(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t csum_start, uint16_t csum_offset, bool csum_bad)
{
    if(pkt == NULL) return;
    pkt->csum_start = csum_start;
    pkt->csum_offset = csum_offset;
    pkt->csum_bad = csum_bad ? 1u : 0u;
}

void hs_common_virtio_net_rx_packet_get_csum(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *csum_start, uint16_t *csum_offset, bool *csum_bad)
{
    if(csum_start != NULL) *csum_start = pkt != NULL ? pkt->csum_start : 0;
    if(csum_offset != NULL) *csum_offset = pkt != NULL ? pkt->csum_offset : 0;
    if(csum_bad != NULL) *csum_bad = pkt != NULL ? (pkt->csum_bad != 0) : false;
}

void hs_common_virtio_net_rx_packet_set_tunnel(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset)
{
    if(pkt == NULL) return;
    pkt->outer_th_offset = outer_th_offset;
    pkt->inner_nh_offset = inner_nh_offset;
    pkt->outer_nh_offset = outer_nh_offset;
}

void hs_common_virtio_net_rx_packet_get_tunnel(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset)
{
    if(outer_th_offset != NULL) *outer_th_offset = pkt != NULL ? pkt->outer_th_offset : 0;
    if(inner_nh_offset != NULL) *inner_nh_offset = pkt != NULL ? pkt->inner_nh_offset : 0;
    if(outer_nh_offset != NULL) *outer_nh_offset = pkt != NULL ? pkt->outer_nh_offset : 0;
}

void hs_common_virtio_net_rx_packet_set_hash(hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t hash_value, uint16_t hash_report)
{
    if(pkt == NULL) return;
    pkt->hash_value = hash_value;
    pkt->hash_report = hash_report;
}

void hs_common_virtio_net_rx_packet_get_hash(const hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t *hash_value, uint16_t *hash_report)
{
    if(hash_value != NULL) *hash_value = pkt != NULL ? pkt->hash_value : 0;
    if(hash_report != NULL) *hash_report = pkt != NULL ? pkt->hash_report : 0;
}

void hs_common_virtio_net_rx_packet_set_rsc(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t rsc_segments, uint16_t rsc_dup_acks, bool rsc_valid)
{
    if(pkt == NULL) return;
    pkt->rsc_segments = rsc_segments;
    pkt->rsc_dup_acks = rsc_dup_acks;
    pkt->rsc_valid = rsc_valid ? 1u : 0u;
}

void hs_common_virtio_net_rx_packet_get_rsc(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *rsc_segments, uint16_t *rsc_dup_acks, bool *rsc_valid)
{
    if(rsc_segments != NULL) *rsc_segments = pkt != NULL ? pkt->rsc_segments : 0;
    if(rsc_dup_acks != NULL) *rsc_dup_acks = pkt != NULL ? pkt->rsc_dup_acks : 0;
    if(rsc_valid != NULL) *rsc_valid = pkt != NULL ? (pkt->rsc_valid != 0) : false;
}

void hs_common_virtio_net_rx_packet_set_payload(hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t *payload, uint32_t payload_len)
{
    if(pkt == NULL) return;
    pkt->payload = (payload != NULL && payload_len > 0) ? payload : NULL;
    pkt->payload_len = (payload != NULL && payload_len > 0) ? payload_len : 0;
}

void hs_common_virtio_net_rx_packet_get_payload(const hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t **payload, uint32_t *payload_len)
{
    if(payload != NULL) *payload = pkt != NULL ? pkt->payload : NULL;
    if(payload_len != NULL) *payload_len = pkt != NULL ? pkt->payload_len : 0;
}

void hs_common_virtio_net_params_init(hs_common_virtio_net_params_t *params)
{
    if(params == NULL) return;
    memset(params, 0, sizeof(*params));
    params->mac[0] = 0x02u;
    params->mac[5] = 0x01u;
    params->max_virtqueue_pairs = 1;
    params->mtu = 1500;
    params->speed = 10000;
    params->duplex = 1;
    params->rss_max_key_size = HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE;
    params->rss_max_indirection_table_length = HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN;
    params->supported_hash_types = 0x1ffu;
    params->supported_tunnel_types = 0x1ffu;
    params->max_rss_contexts = HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS;
    params->link_up = 1;
    params->standby = 0;
}

void hs_common_virtio_net_params_set_mac(hs_common_virtio_net_params_t *params,
        const uint8_t mac[6])
{
    if(params == NULL) return;
    if(mac != NULL) memcpy(params->mac, mac, 6);
    else memset(params->mac, 0, 6);
}

void hs_common_virtio_net_params_get_mac(const hs_common_virtio_net_params_t *params,
        uint8_t mac[6])
{
    if(mac == NULL) return;
    if(params != NULL) memcpy(mac, params->mac, 6);
    else memset(mac, 0, 6);
}

void hs_common_virtio_net_params_set_link(hs_common_virtio_net_params_t *params,
        uint16_t max_virtqueue_pairs, uint16_t mtu, uint32_t speed, uint8_t duplex,
        bool link_up, bool standby)
{
    if(params == NULL) return;
    params->max_virtqueue_pairs = max_virtqueue_pairs;
    params->mtu = mtu;
    params->speed = speed;
    params->duplex = duplex;
    params->link_up = link_up ? 1u : 0u;
    params->standby = standby ? 1u : 0u;
}

void hs_common_virtio_net_params_get_link(const hs_common_virtio_net_params_t *params,
        uint16_t *max_virtqueue_pairs, uint16_t *mtu, uint32_t *speed, uint8_t *duplex,
        bool *link_up, bool *standby)
{
    if(max_virtqueue_pairs != NULL) *max_virtqueue_pairs =
            params != NULL ? params->max_virtqueue_pairs : 0;
    if(mtu != NULL) *mtu = params != NULL ? params->mtu : 0;
    if(speed != NULL) *speed = params != NULL ? params->speed : 0;
    if(duplex != NULL) *duplex = params != NULL ? params->duplex : 0;
    if(link_up != NULL) *link_up = params != NULL ? (params->link_up != 0) : false;
    if(standby != NULL) *standby = params != NULL ? (params->standby != 0) : false;
}

void hs_common_virtio_net_params_set_rss(hs_common_virtio_net_params_t *params,
        uint8_t rss_max_key_size, uint16_t rss_max_indirection_table_length,
        uint32_t supported_hash_types, uint32_t supported_tunnel_types,
        uint16_t max_rss_contexts)
{
    if(params == NULL) return;
    params->rss_max_key_size = rss_max_key_size;
    params->rss_max_indirection_table_length = rss_max_indirection_table_length;
    params->supported_hash_types = supported_hash_types;
    params->supported_tunnel_types = supported_tunnel_types;
    params->max_rss_contexts = max_rss_contexts;
}

void hs_common_virtio_net_params_get_rss(const hs_common_virtio_net_params_t *params,
        uint8_t *rss_max_key_size, uint16_t *rss_max_indirection_table_length,
        uint32_t *supported_hash_types, uint32_t *supported_tunnel_types,
        uint16_t *max_rss_contexts)
{
    if(rss_max_key_size != NULL) *rss_max_key_size =
            params != NULL ? params->rss_max_key_size : 0;
    if(rss_max_indirection_table_length != NULL) *rss_max_indirection_table_length =
            params != NULL ? params->rss_max_indirection_table_length : 0;
    if(supported_hash_types != NULL) *supported_hash_types =
            params != NULL ? params->supported_hash_types : 0;
    if(supported_tunnel_types != NULL) *supported_tunnel_types =
            params != NULL ? params->supported_tunnel_types : 0;
    if(max_rss_contexts != NULL) *max_rss_contexts =
            params != NULL ? params->max_rss_contexts : 0;
}

void hs_common_virtio_net_params_set_features(hs_common_virtio_net_params_t *params,
        const hs_common_virtio_features_t *requested_features)
{
    if(params == NULL) return;
    if(requested_features != NULL) params->requested_features = *requested_features;
    else hs_common_virtio_features_init(&params->requested_features);
}

void hs_common_virtio_net_params_get_features(const hs_common_virtio_net_params_t *params,
        hs_common_virtio_features_t *requested_features)
{
    if(requested_features == NULL) return;
    if(params != NULL) *requested_features = params->requested_features;
    else hs_common_virtio_features_init(requested_features);
}

void hs_common_virtio_net_rss_config_init(hs_common_virtio_net_rss_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_virtio_net_rss_config_set_hash(hs_common_virtio_net_rss_config_t *cfg,
        uint32_t hash_types, uint16_t indirection_mask, uint16_t unclassified)
{
    if(cfg == NULL) return;
    cfg->hash_types = hash_types;
    cfg->indirection_mask = indirection_mask;
    cfg->unclassified = unclassified;
}

void hs_common_virtio_net_rss_config_get_hash(const hs_common_virtio_net_rss_config_t *cfg,
        uint32_t *hash_types, uint16_t *indirection_mask, uint16_t *unclassified)
{
    if(hash_types != NULL) *hash_types = cfg != NULL ? cfg->hash_types : 0;
    if(indirection_mask != NULL) *indirection_mask = cfg != NULL ? cfg->indirection_mask : 0;
    if(unclassified != NULL) *unclassified = cfg != NULL ? cfg->unclassified : 0;
}

void hs_common_virtio_net_rss_config_set_table(hs_common_virtio_net_rss_config_t *cfg,
        const uint16_t *table, uint16_t table_len)
{
    if(cfg == NULL) return;
    memset(cfg->table, 0, sizeof(cfg->table));
    if(table == NULL || table_len == 0)
    {
        cfg->table_len = 0;
        return;
    }
    if(table_len > HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN)
        table_len = HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN;
    for(uint16_t i = 0; i < table_len; i++) cfg->table[i] = table[i];
    cfg->table_len = table_len;
}

void hs_common_virtio_net_rss_config_get_table(const hs_common_virtio_net_rss_config_t *cfg,
        uint16_t table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN], uint16_t *table_len)
{
    uint16_t n = cfg != NULL ? cfg->table_len : 0;
    if(n > HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN)
        n = HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN;
    if(table != NULL)
    {
        memset(table, 0, sizeof(uint16_t) * HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN);
        if(cfg != NULL)
            for(uint16_t i = 0; i < n; i++) table[i] = cfg->table[i];
    }
    if(table_len != NULL) *table_len = n;
}

void hs_common_virtio_net_rss_config_set_key(hs_common_virtio_net_rss_config_t *cfg,
        const uint8_t *key, uint8_t key_len)
{
    if(cfg == NULL) return;
    memset(cfg->key, 0, sizeof(cfg->key));
    if(key == NULL || key_len == 0)
    {
        cfg->key_len = 0;
        return;
    }
    if(key_len > HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE)
        key_len = HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE;
    memcpy(cfg->key, key, key_len);
    cfg->key_len = key_len;
}

void hs_common_virtio_net_rss_config_get_key(const hs_common_virtio_net_rss_config_t *cfg,
        uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE], uint8_t *key_len)
{
    uint8_t n = cfg != NULL ? cfg->key_len : 0;
    if(n > HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE)
        n = HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE;
    if(key != NULL)
    {
        memset(key, 0, HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE);
        if(cfg != NULL) memcpy(key, cfg->key, n);
    }
    if(key_len != NULL) *key_len = n;
}

void hs_common_virtio_net_rss_config_set_max_tx_vq(hs_common_virtio_net_rss_config_t *cfg,
        uint16_t max_tx_vq)
{
    if(cfg == NULL) return;
    cfg->max_tx_vq = max_tx_vq;
}

uint16_t hs_common_virtio_net_rss_config_get_max_tx_vq(
        const hs_common_virtio_net_rss_config_t *cfg)
{
    return cfg != NULL ? cfg->max_tx_vq : 0;
}

void hs_common_virtio_net_rss_context_init(hs_common_virtio_net_rss_context_t *ctx)
{
    if(ctx == NULL) return;
    memset(ctx, 0, sizeof(*ctx));
    hs_common_virtio_net_rss_config_init(&ctx->cfg);
}

void hs_common_virtio_net_rss_context_set_used(hs_common_virtio_net_rss_context_t *ctx,
        bool used)
{
    if(ctx == NULL) return;
    ctx->used = used ? 1u : 0u;
}

bool hs_common_virtio_net_rss_context_get_used(const hs_common_virtio_net_rss_context_t *ctx)
{
    return ctx != NULL ? (ctx->used != 0) : false;
}

void hs_common_virtio_net_rss_context_set_id(hs_common_virtio_net_rss_context_t *ctx,
        uint16_t id)
{
    if(ctx == NULL) return;
    ctx->id = id;
}

uint16_t hs_common_virtio_net_rss_context_get_id(
        const hs_common_virtio_net_rss_context_t *ctx)
{
    return ctx != NULL ? ctx->id : 0;
}

void hs_common_virtio_net_rss_context_set_config(hs_common_virtio_net_rss_context_t *ctx,
        const hs_common_virtio_net_rss_config_t *cfg)
{
    if(ctx == NULL) return;
    if(cfg != NULL) ctx->cfg = *cfg;
    else hs_common_virtio_net_rss_config_init(&ctx->cfg);
}

void hs_common_virtio_net_rss_context_get_config(const hs_common_virtio_net_rss_context_t *ctx,
        hs_common_virtio_net_rss_config_t *cfg)
{
    if(cfg == NULL) return;
    if(ctx != NULL) *cfg = ctx->cfg;
    else hs_common_virtio_net_rss_config_init(cfg);
}

void hs_common_virtio_net_backend_init(hs_common_virtio_net_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
    hs_common_virtio_net_params_init(&backend->params);
}

void hs_common_virtio_net_backend_set_usr(hs_common_virtio_net_backend_t *backend, void *usr)
{
    if(backend == NULL) return;
    backend->usr = usr;
}

void *hs_common_virtio_net_backend_get_usr(const hs_common_virtio_net_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_net_backend_set_caps(hs_common_virtio_net_backend_t *backend,
        uint64_t caps0, uint64_t caps1)
{
    if(backend == NULL) return;
    backend->caps[0] = caps0;
    backend->caps[1] = caps1;
}

void hs_common_virtio_net_backend_get_caps(const hs_common_virtio_net_backend_t *backend,
        uint64_t *caps0, uint64_t *caps1)
{
    if(caps0 != NULL) *caps0 = backend != NULL ? backend->caps[0] : 0;
    if(caps1 != NULL) *caps1 = backend != NULL ? backend->caps[1] : 0;
}

void hs_common_virtio_net_backend_set_params(hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_params_t *params)
{
    if(backend == NULL) return;
    if(params != NULL) backend->params = *params;
    else hs_common_virtio_net_params_init(&backend->params);
}

void hs_common_virtio_net_backend_get_params(const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_params_t *params)
{
    if(params == NULL) return;
    if(backend != NULL) *params = backend->params;
    else hs_common_virtio_net_params_init(params);
}

void hs_common_virtio_net_backend_set_tx_callbacks(hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (*tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (*tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (*tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx))
{
    if(backend == NULL) return;
    backend->tx = tx;
    backend->tx_poll = tx_poll;
    backend->tx_cancel = tx_cancel;
}

void hs_common_virtio_net_backend_get_tx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (**tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (**tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (**tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx))
{
    if(tx != NULL) *tx = backend != NULL ? backend->tx : NULL;
    if(tx_poll != NULL) *tx_poll = backend != NULL ? backend->tx_poll : NULL;
    if(tx_cancel != NULL) *tx_cancel = backend != NULL ? backend->tx_cancel : NULL;
}

void hs_common_virtio_net_backend_set_rx_callbacks(hs_common_virtio_net_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_net_t *dev, hs_common_virtio_net_rx_packet_t *pkt),
        void (*rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt))
{
    if(backend == NULL) return;
    backend->rx_poll = rx_poll;
    backend->rx_release = rx_release;
}

void hs_common_virtio_net_backend_get_rx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_rx_packet_t *pkt),
        void (**rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt))
{
    if(rx_poll != NULL) *rx_poll = backend != NULL ? backend->rx_poll : NULL;
    if(rx_release != NULL) *rx_release = backend != NULL ? backend->rx_release : NULL;
}

void hs_common_virtio_net_backend_set_control_callbacks(
        hs_common_virtio_net_backend_t *backend,
        void (*guest_offloads_changed)(hs_common_virtio_net_t *dev, uint64_t offloads),
        void (*mq_changed)(hs_common_virtio_net_t *dev, uint16_t enabled_tx_pairs,
                uint16_t enabled_rx_pairs),
        void (*rss_changed)(hs_common_virtio_net_t *dev, const uint16_t *table,
                uint16_t table_len, uint16_t unclassified),
        void (*hash_changed)(hs_common_virtio_net_t *dev, uint32_t hash_types,
                const uint8_t *key, uint32_t key_len, uint32_t tunnel_types),
        void (*mac_changed)(hs_common_virtio_net_t *dev, const uint8_t mac[6]))
{
    if(backend == NULL) return;
    backend->guest_offloads_changed = guest_offloads_changed;
    backend->mq_changed = mq_changed;
    backend->rss_changed = rss_changed;
    backend->hash_changed = hash_changed;
    backend->mac_changed = mac_changed;
}

void hs_common_virtio_net_backend_get_control_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        void (**guest_offloads_changed)(hs_common_virtio_net_t *dev, uint64_t offloads),
        void (**mq_changed)(hs_common_virtio_net_t *dev, uint16_t enabled_tx_pairs,
                uint16_t enabled_rx_pairs),
        void (**rss_changed)(hs_common_virtio_net_t *dev, const uint16_t *table,
                uint16_t table_len, uint16_t unclassified),
        void (**hash_changed)(hs_common_virtio_net_t *dev, uint32_t hash_types,
                const uint8_t *key, uint32_t key_len, uint32_t tunnel_types),
        void (**mac_changed)(hs_common_virtio_net_t *dev, const uint8_t mac[6]))
{
    if(guest_offloads_changed != NULL) *guest_offloads_changed =
            backend != NULL ? backend->guest_offloads_changed : NULL;
    if(mq_changed != NULL) *mq_changed = backend != NULL ? backend->mq_changed : NULL;
    if(rss_changed != NULL) *rss_changed = backend != NULL ? backend->rss_changed : NULL;
    if(hash_changed != NULL) *hash_changed = backend != NULL ? backend->hash_changed : NULL;
    if(mac_changed != NULL) *mac_changed = backend != NULL ? backend->mac_changed : NULL;
}

void hs_common_virtio_net_backend_set_time_callback(hs_common_virtio_net_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_net_t *dev))
{
    if(backend == NULL) return;
    backend->time_us = time_us;
}

void hs_common_virtio_net_backend_get_time_callback(
        const hs_common_virtio_net_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_net_t *dev))
{
    if(time_us != NULL) *time_us = backend != NULL ? backend->time_us : NULL;
}

void hs_common_virtio_net_backend_set_lifecycle_callbacks(
        hs_common_virtio_net_backend_t *backend,
        void (*stop)(hs_common_virtio_net_t *dev),
        void (*reset)(hs_common_virtio_net_t *dev))
{
    if(backend == NULL) return;
    backend->stop = stop;
    backend->reset = reset;
}

void hs_common_virtio_net_backend_get_lifecycle_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        void (**stop)(hs_common_virtio_net_t *dev),
        void (**reset)(hs_common_virtio_net_t *dev))
{
    if(stop != NULL) *stop = backend != NULL ? backend->stop : NULL;
    if(reset != NULL) *reset = backend != NULL ? backend->reset : NULL;
}

void hs_common_virtio_net_runtime_init(hs_common_virtio_net_runtime_t *runtime)
{
    if(runtime == NULL) return;
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_net_runtime_set_io(hs_common_virtio_net_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL) return;
    if(mem != NULL) runtime->mem = *mem;
    else hs_common_virtio_guest_mem_init(&runtime->mem);
    if(lock != NULL) runtime->lock = *lock;
    else hs_common_virtio_lock_init(&runtime->lock);
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_net_runtime_set_transport_version(
        hs_common_virtio_net_runtime_t *runtime, uint32_t version)
{
    if(runtime == NULL) return;
    runtime->transport_version = version;
}

void hs_common_virtio_net_runtime_get_io(const hs_common_virtio_net_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL) *mem = runtime->mem;
        else hs_common_virtio_guest_mem_init(mem);
    }
    if(lock != NULL)
    {
        if(runtime != NULL) *lock = runtime->lock;
        else hs_common_virtio_lock_init(lock);
    }
    if(irq != NULL) *irq = runtime != NULL ? runtime->irq : NULL;
    if(irq_usr != NULL) *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
}

uint32_t hs_common_virtio_net_runtime_get_transport_version(
        const hs_common_virtio_net_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0;
}
