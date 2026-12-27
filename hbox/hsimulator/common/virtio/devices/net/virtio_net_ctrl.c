/***************************************************************
 * Name:      virtio_net_ctrl.c
 * Purpose:   实现virtio-net控制队列命令
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_net_internal.h"
#include <string.h>

static bool hs_common_virtio_net_ctrl_feature_locked(hs_common_virtio_net_t *dev, uint32_t bit)
{
    return virtio_net_neg_locked(dev, bit);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_read_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_chain_t *chain, uint64_t off, void *buf, size_t len)
{
    if(off > chain->readable_len || (uint64_t)len > chain->readable_len - off)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    return hs_common_virtio_chain_read(chain, &dev->base.mem, off, buf, len, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_write_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_chain_t *chain, uint64_t off, const void *buf, size_t len)
{
    if(off > chain->writable_len || (uint64_t)len > chain->writable_len - off)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    return hs_common_virtio_chain_write(chain, &dev->base.mem, off, buf, len, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_complete_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        bool ok, uint8_t ack, const uint8_t *result, uint32_t result_len)
{
    if(chain->writable_len < 1u)
    {
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain->id;
        c.ndescs = chain->ndescs;
        c.seq = chain->seq;
        c.len = 0;
        c.has_write = 0;
        bool notified = false;
        return hs_common_virtio_queue_complete_locked(q, &c, &notified);
    }
    if(ok)
    {
        dev->cvq_ok_num++;
    }
    if(result_len > 0 && result != NULL)
    {
        if((uint64_t)result_len + 1u > chain->writable_len)
        {
            result_len = (uint32_t)(chain->writable_len - 1u);
        }
        if(result_len > 0)
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_net_ctrl_write_locked(dev, chain, 1, result, result_len);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    uint8_t a = ack;
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_write_locked(dev, chain, 0, &a, 1);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = 1u + result_len;
    c.has_write = 1;
    bool notified = false;
    return hs_common_virtio_queue_complete_locked(q, &c, &notified);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_ack_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        bool ok, const uint8_t *result, uint32_t result_len)
{
    return hs_common_virtio_net_ctrl_complete_locked(dev, q, chain, ok,
            ok ? (uint8_t)HS_COMMON_VIRTIO_NET_OK : (uint8_t)HS_COMMON_VIRTIO_NET_ERR,
            result, result_len);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_parse_rss_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_chain_t *chain, uint64_t base_off, uint32_t data_len,
        hs_common_virtio_net_rss_config_t *out)
{
    if(out == NULL || data_len < 8u)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    uint8_t hdr[8];
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, base_off,
            hdr, sizeof(hdr));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(out, 0, sizeof(*out));
    out->hash_types = hs_common_virtio_decode_u32(hdr, false);
    out->indirection_mask = hs_common_virtio_decode_u16(hdr + 4, false);
    out->unclassified = hs_common_virtio_decode_u16(hdr + 6, false);
    uint32_t len = (uint32_t)out->indirection_mask + 1u;
    if(len == 0 || !hs_common_virtio_is_power_of_two(len) ||
       out->indirection_mask >= dev->params.rss_max_indirection_table_length ||
       len > HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(data_len < 8u + 2u * len + 3u)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    uint16_t max_tx_vq = 0;
    uint8_t key_len = 0;
    uint8_t mx[3];
    err = hs_common_virtio_net_ctrl_read_locked(dev, chain, base_off + 8u + 2u * len, mx, 3);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    max_tx_vq = hs_common_virtio_decode_u16(mx, false);
    key_len = mx[2];
    uint32_t total = 8u + 2u * len + 3u + key_len;
    if(total != data_len)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(max_tx_vq < 1u || max_tx_vq > dev->params.max_virtqueue_pairs)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(key_len > dev->params.rss_max_key_size ||
       key_len > HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if((out->hash_types & ~dev->params.supported_hash_types) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if(out->hash_types != 0 && key_len == 0)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    if((out->unclassified & 0x8000u) != 0 ||
       out->unclassified >= dev->params.max_virtqueue_pairs)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    out->table_len = (uint16_t)len;
    for(uint32_t i = 0; i < len; i++)
    {
        uint8_t tb[2];
        err = hs_common_virtio_net_ctrl_read_locked(dev, chain,
                base_off + 8u + 2u * (uint64_t)i, tb, 2);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint16_t v = hs_common_virtio_decode_u16(tb, false);
        if((v & 0x8000u) != 0 || v >= dev->params.max_virtqueue_pairs)
        {
            return HS_COMMON_VIRTIO_ERR_RANGE;
        }
        out->table[i] = v;
    }
    if(key_len > 0)
    {
        err = hs_common_virtio_net_ctrl_read_locked(dev, chain, base_off + 8u + 2u * len + 3u,
                out->key, key_len);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    out->max_tx_vq = max_tx_vq;
    out->key_len = key_len;
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_net_ctrl_any_rss_ctx(const hs_common_virtio_net_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS; i++)
    {
        if(dev->rss_contexts[i].used)
        {
            return true;
        }
    }
    return false;
}

static void hs_common_virtio_net_ctrl_apply_rss_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rss_config_t *cfg)
{
    dev->rss_cfg = *cfg;
    dev->mq_mode = 2u;
    dev->active_tx_pairs = cfg->max_tx_vq;
    dev->enabled_tx_mask = cfg->max_tx_vq >= 32u ? 0xffffffffu :
            ((1u << cfg->max_tx_vq) - 1u);
    uint32_t rx_mask = 0;
    uint32_t max_rqid = 0;
    for(uint32_t i = 0; i < cfg->table_len; i++)
    {
        uint32_t id = cfg->table[i];
        if(id < 32u)
        {
            rx_mask |= (1u << id);
        }
        if(id + 1u > max_rqid)
        {
            max_rqid = id + 1u;
        }
    }
    uint32_t uc = cfg->unclassified;
    if(uc < 32u)
    {
        rx_mask |= (1u << uc);
    }
    if(uc + 1u > max_rqid)
    {
        max_rqid = uc + 1u;
    }
    dev->enabled_rx_mask = rx_mask;
    dev->active_rx_pairs = max_rqid;
    dev->hash_types = cfg->hash_types;
    dev->hash_key_len = cfg->key_len;
    memcpy(dev->hash_key, cfg->key, cfg->key_len);
}

static void hs_common_virtio_net_ctrl_notify_hash_locked(hs_common_virtio_net_t *dev)
{
    if(dev->backend_copy.hash_changed != NULL)
    {
        dev->backend_copy.hash_changed(dev, dev->hash_types,
                dev->hash_key, dev->hash_key_len, dev->tunnel_types);
    }
}

static bool hs_common_virtio_net_ctrl_stat_feature_negotiated_locked(hs_common_virtio_net_t *dev,
        uint32_t type)
{
    switch(type)
    {
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC:
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC:
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ:
        return true;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM:
        return hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM);
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM:
        return hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CSUM);
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO:
        return hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UFO) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO4) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO6);
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO:
        return hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO6) ||
               hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_USO);
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED:
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED:
        return hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX);
    default:
        return false;
    }
}

static uint64_t hs_common_virtio_net_ctrl_stats_supported_mask_locked(hs_common_virtio_net_t *dev)
{
    uint64_t m = 0;
    m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC);
    m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC);
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UFO) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO4) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO6))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED);
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_CSUM))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO6) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_HOST_USO))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_CTRL_VQ))
    {
        m |= (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ);
    }
    return m;
}

static void hs_common_virtio_net_ctrl_put_u64(uint8_t *dst, uint64_t v)
{
    hs_common_virtio_encode_u64(dst, v, false);
}

static uint32_t hs_common_virtio_net_ctrl_stat_size(uint32_t type)
{
    switch(type)
    {
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC: return 56u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM: return 40u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO: return 40u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED: return 24u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC: return 56u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM: return 24u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO: return 56u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED: return 24u;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ: return 24u;
    default: return 0;
    }
}

static uint32_t hs_common_virtio_net_ctrl_build_stat(hs_common_virtio_net_t *dev,
        uint32_t type, uint16_t vq_index, uint8_t *out, uint32_t out_cap)
{
    uint32_t size = hs_common_virtio_net_ctrl_stat_size(type);
    if(size == 0 || size > out_cap)
    {
        return 0;
    }
    memset(out, 0, size);
    out[0] = (uint8_t)type;
    hs_common_virtio_encode_u16(out + 4, vq_index, false);
    hs_common_virtio_encode_u16(out + 6, (uint16_t)size, false);
    uint8_t *p = out + 8;
    if(vq_index >= HS_COMMON_VIRTIO_NET_MAX_QUEUES && type !=
       HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ)
    {
        return 0;
    }
    const hs_common_virtio_net_queue_state_t *qs = &dev->qstate[vq_index < HS_COMMON_VIRTIO_NET_MAX_QUEUES ? vq_index : 0];
    switch(type)
    {
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->rx_notifications);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->rx_packets);
        hs_common_virtio_net_ctrl_put_u64(p + 16, qs->rx_bytes);
        hs_common_virtio_net_ctrl_put_u64(p + 24, qs->rx_interrupts);
        hs_common_virtio_net_ctrl_put_u64(p + 32, qs->rx_drops);
        hs_common_virtio_net_ctrl_put_u64(p + 40, qs->rx_drop_overruns);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->rx_csum_valid);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->rx_needs_csum);
        hs_common_virtio_net_ctrl_put_u64(p + 16, qs->rx_csum_none);
        hs_common_virtio_net_ctrl_put_u64(p + 24, qs->rx_csum_bad);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->rx_gso_packets);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->rx_gso_bytes);
        hs_common_virtio_net_ctrl_put_u64(p + 16, qs->rx_gso_packets_coalesced);
        hs_common_virtio_net_ctrl_put_u64(p + 24, qs->rx_gso_bytes_coalesced);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->rx_packets_allowance_exceeded);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->rx_bytes_allowance_exceeded);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->tx_notifications);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->tx_packets);
        hs_common_virtio_net_ctrl_put_u64(p + 16, qs->tx_bytes);
        hs_common_virtio_net_ctrl_put_u64(p + 24, qs->tx_interrupts);
        hs_common_virtio_net_ctrl_put_u64(p + 32, qs->tx_drops);
        hs_common_virtio_net_ctrl_put_u64(p + 40, qs->tx_drop_malformed);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->tx_csum_none);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->tx_needs_csum);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->tx_gso_packets);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->tx_gso_bytes);
        hs_common_virtio_net_ctrl_put_u64(p + 16, qs->tx_gso_segments);
        hs_common_virtio_net_ctrl_put_u64(p + 24, qs->tx_gso_segments_bytes);
        hs_common_virtio_net_ctrl_put_u64(p + 32, qs->tx_gso_packets_noseg);
        hs_common_virtio_net_ctrl_put_u64(p + 40, qs->tx_gso_bytes_noseg);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED:
        hs_common_virtio_net_ctrl_put_u64(p + 0, qs->tx_packets_allowance_exceeded);
        hs_common_virtio_net_ctrl_put_u64(p + 8, qs->tx_bytes_allowance_exceeded);
        break;
    case HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ:
        hs_common_virtio_net_ctrl_put_u64(p + 0, dev->cvq_command_num);
        hs_common_virtio_net_ctrl_put_u64(p + 8, dev->cvq_ok_num);
        break;
    default:
        return 0;
    }
    return size;
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_stats_get_locked(
        hs_common_virtio_net_t *dev, hs_common_virtio_queue_t *q,
        const hs_common_virtio_chain_t *chain, uint32_t data_len)
{
    if(data_len == 0 || (data_len % 16u) != 0)
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    uint32_t ctrl_idx = 2u * nq;
    uint64_t supported = hs_common_virtio_net_ctrl_stats_supported_mask_locked(dev);
    uint32_t count = data_len / 16u;
    /* 整体校验 */
    for(uint32_t i = 0; i < count; i++)
    {
        uint8_t el[16];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain,
                2u + (uint64_t)i * 16u, el, sizeof(el));
        if(err != HS_COMMON_VIRTIO_OK)
        {
            if(err == HS_COMMON_VIRTIO_ERR_IO)
            {
                return err;
            }
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint16_t vq = hs_common_virtio_decode_u16(el, false);
        uint64_t bits = hs_common_virtio_decode_u64(el + 8, false);
        bool is_cvq = (vq == ctrl_idx);
        bool is_rx = (!is_cvq && vq < 2u * nq && (vq & 1u) == 0);
        bool is_tx = (!is_cvq && vq < 2u * nq && (vq & 1u) != 0);
        if(!is_cvq && !is_rx && !is_tx)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        if((bits & ~supported) != 0)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint64_t cat_mask = 0;
        if(is_cvq)
        {
            cat_mask = (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ);
        }
        else if(is_rx)
        {
            cat_mask = (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED);
        }
        else
        {
            cat_mask = (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO) |
                       (1ULL << HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED);
        }
        if((bits & ~cat_mask) != 0)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        for(uint32_t t = 0; t < 64u; t++)
        {
            if((bits & (1ULL << t)) == 0)
            {
                continue;
            }
            if(!hs_common_virtio_net_ctrl_stat_feature_negotiated_locked(dev, t))
            {
                return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
            }
        }
    }
    /* 校验成功，ok_num 包含当前命令 */
    dev->cvq_ok_num++;
    uint32_t result_len = 0;
    uint64_t cap64 = chain->writable_len > 1u ? chain->writable_len - 1u : 0;
    bool stop = false;
    for(uint32_t i = 0; i < count && !stop; i++)
    {
        uint8_t el[16];
        if(hs_common_virtio_net_ctrl_read_locked(dev, chain, 2u + (uint64_t)i * 16u, el,
                sizeof(el)) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint16_t vq = hs_common_virtio_decode_u16(el, false);
        uint64_t bits = hs_common_virtio_decode_u64(el + 8, false);
        const uint32_t order[] = {
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED,
            HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ
        };
        for(size_t k = 0; k < sizeof(order) / sizeof(order[0]); k++)
        {
            uint32_t t = order[k];
            if((bits & (1ULL << t)) == 0)
            {
                continue;
            }
            uint8_t rec[64];
            uint32_t sz = hs_common_virtio_net_ctrl_build_stat(dev, t, vq, rec, sizeof(rec));
            if(sz == 0)
            {
                stop = true;
                break;
            }
            if((uint64_t)result_len + sz > cap64)
            {
                stop = true;
                break;
            }
            hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_write_locked(dev, chain,
                    1u + result_len, rec, sz);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            result_len += sz;
        }
    }
    uint8_t ack = (uint8_t)HS_COMMON_VIRTIO_NET_OK;
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_write_locked(dev, chain, 0, &ack, 1);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = 1u + result_len;
    c.has_write = 1;
    bool notified = false;
    return hs_common_virtio_queue_complete_locked(q, &c, &notified);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_rx_mode_locked(
        hs_common_virtio_net_t *dev, hs_common_virtio_queue_t *q,
        const hs_common_virtio_chain_t *chain, uint8_t cmd, uint32_t data_len)
{
    bool extra = cmd >= HS_COMMON_VIRTIO_NET_CTRL_RX_NOMULTI;
    bool req_ok;
    if(extra)
    {
        req_ok = hs_common_virtio_net_ctrl_feature_locked(dev,
                HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA);
    }
    else
    {
        req_ok = hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_RX);
    }
    if(!req_ok || cmd > HS_COMMON_VIRTIO_NET_CTRL_RX_NOBCAST || data_len != 1u)
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    uint8_t data = 0;
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, &data, 1);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t on = data != 0 ? 1u : 0u;
    switch(cmd)
    {
    case HS_COMMON_VIRTIO_NET_CTRL_RX_PROMISC: dev->rx_mode_promisc = on; break;
    case HS_COMMON_VIRTIO_NET_CTRL_RX_ALLMULTI: dev->rx_mode_allmulti = on; break;
    case HS_COMMON_VIRTIO_NET_CTRL_RX_ALLUNI: dev->rx_mode_alluni = on; break;
    case HS_COMMON_VIRTIO_NET_CTRL_RX_NOMULTI: dev->rx_mode_nomulti = on; break;
    case HS_COMMON_VIRTIO_NET_CTRL_RX_NOUNI: dev->rx_mode_nouni = on; break;
    case HS_COMMON_VIRTIO_NET_CTRL_RX_NOBCAST: dev->rx_mode_nobcast = on; break;
    default: break;
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_mac_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        uint8_t cmd, uint32_t data_len)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_MAC_TABLE_SET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_RX) ||
           data_len < 8u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b4[4];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b4, 4);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t u = hs_common_virtio_decode_u32(b4, legacy_native);
        uint64_t off_m = 2u + 4u + 6ull * u;
        if(off_m + 4u > chain->readable_len)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        err = hs_common_virtio_net_ctrl_read_locked(dev, chain, off_m, b4, 4);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t m = hs_common_virtio_decode_u32(b4, legacy_native);
        uint64_t total = 8ull + 6ull * ((uint64_t)u + (uint64_t)m);
        if(total != data_len)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t uni[HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE][6];
        uint8_t mul[HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE][6];
        memset(uni, 0, sizeof(uni));
        memset(mul, 0, sizeof(mul));
        uint32_t un = u > HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE ?
                HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE : u;
        uint32_t mn = m > HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE ?
                HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE : m;
        for(uint32_t i = 0; i < un; i++)
        {
            err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2u + 4u + 6ull * i, uni[i], 6);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        uint64_t mul_off = 2u + 4u + 6ull * u + 4u;
        for(uint32_t i = 0; i < mn; i++)
        {
            err = hs_common_virtio_net_ctrl_read_locked(dev, chain, mul_off + 6ull * i, mul[i], 6);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        memcpy(dev->unicast_table, uni, sizeof(uni));
        memcpy(dev->multicast_table, mul, sizeof(mul));
        dev->unicast_count = un;
        dev->multicast_count = mn;
        dev->u_overflow = u > HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE ? 1u : 0u;
        dev->m_overflow = m > HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE ? 1u : 0u;
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_MAC_ADDR_SET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR) ||
           data_len != 6u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t mac[6];
        hs_common_virtio_error_t err =
                hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, mac, sizeof(mac));
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        virtio_net_update_mac_locked(dev, mac, true);
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_vlan_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        uint8_t cmd, uint32_t data_len)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_VLAN) ||
       data_len != 2u ||
       (cmd != HS_COMMON_VIRTIO_NET_CTRL_VLAN_ADD &&
        cmd != HS_COMMON_VIRTIO_NET_CTRL_VLAN_DEL))
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    uint8_t b[2];
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 2);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t vid = hs_common_virtio_decode_u16(b, legacy_native);
    if(vid > 4095u)
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    uint32_t word = vid >> 5;
    uint32_t bit = 1u << (vid & 31u);
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_VLAN_ADD)
    {
        dev->vlan_bitmap[word] |= bit;
    }
    else
    {
        dev->vlan_bitmap[word] &= ~bit;
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_mq_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        uint8_t cmd, uint32_t data_len)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_MQ_VQ_PAIRS_SET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_MQ) ||
           data_len != 2u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[2];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 2);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint16_t n = hs_common_virtio_decode_u16(b, legacy_native);
        if(n < HS_COMMON_VIRTIO_NET_CTRL_MQ_VQ_PAIRS_MIN ||
           n > dev->params.max_virtqueue_pairs)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT) &&
           hs_common_virtio_net_ctrl_any_rss_ctx(dev))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        dev->mq_mode = 1u;
        dev->active_tx_pairs = n;
        dev->active_rx_pairs = n;
        uint32_t mask = n >= 32u ? 0xffffffffu : ((1u << n) - 1u);
        dev->enabled_tx_mask = mask;
        dev->enabled_rx_mask = mask;
        if(dev->backend_copy.mq_changed != NULL)
        {
            dev->backend_copy.mq_changed(dev, n, n);
        }
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_MQ_RSS_CONFIG)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        hs_common_virtio_net_rss_config_t cfg;
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_parse_rss_locked(dev, chain,
                2u, data_len, &cfg);
        if(err == HS_COMMON_VIRTIO_ERR_IO)
        {
            return err;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        hs_common_virtio_net_ctrl_apply_rss_locked(dev, &cfg);
        if(dev->backend_copy.rss_changed != NULL)
        {
            dev->backend_copy.rss_changed(dev, dev->rss_cfg.table,
                    dev->rss_cfg.table_len, dev->rss_cfg.unclassified);
        }
        hs_common_virtio_net_ctrl_notify_hash_locked(dev);
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_MQ_HASH_CONFIG)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_HASH_REPORT))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        if(data_len < 13u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[13];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 13);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t ht = hs_common_virtio_decode_u32(b, false);
        uint8_t kl = b[12];
        if(13u + kl != data_len || kl > dev->params.rss_max_key_size ||
           kl > HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE ||
           (ht & ~dev->params.supported_hash_types) != 0 ||
           (ht != 0 && kl == 0))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE];
        memset(key, 0, sizeof(key));
        if(kl > 0)
        {
            err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2 + 13, key, kl);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        dev->hash_types = ht;
        dev->hash_key_len = kl;
        memcpy(dev->hash_key, key, kl);
        hs_common_virtio_net_ctrl_notify_hash_locked(dev);
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_offloads_locked(
        hs_common_virtio_net_t *dev, hs_common_virtio_queue_t *q,
        const hs_common_virtio_chain_t *chain, uint8_t cmd, uint32_t data_len)
{
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(!hs_common_virtio_net_ctrl_feature_locked(dev,
            HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS) ||
       cmd != HS_COMMON_VIRTIO_NET_CTRL_GUEST_OFFLOADS_SET || data_len != 8u)
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    uint8_t b[8];
    hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 8);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint64_t val = hs_common_virtio_decode_u64(b, legacy_native);
    uint64_t allowed = 0;
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM))
        allowed |= (1ULL << 1);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4))
        allowed |= (1ULL << 7);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6))
        allowed |= (1ULL << 8);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_ECN))
        allowed |= (1ULL << 9);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UFO))
        allowed |= (1ULL << 10);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO4))
        allowed |= (1ULL << 54);
    if(hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO6))
        allowed |= (1ULL << 55);
    if(hs_common_virtio_net_ctrl_feature_locked(dev,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO))
        allowed |= (1ULL << 46);
    if(hs_common_virtio_net_ctrl_feature_locked(dev,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM))
        allowed |= (1ULL << 47);
    if((val & ~allowed) != 0)
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    dev->guest_offloads = val;
    if(dev->backend_copy.guest_offloads_changed != NULL)
    {
        dev->backend_copy.guest_offloads_changed(dev, val);
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
}

static bool hs_common_virtio_net_ctrl_vq_is_tx_locked(hs_common_virtio_net_t *dev, uint32_t qidx,
        uint32_t *pair_out)
{
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    uint32_t ctrl = 2u * nq;
    if(qidx == ctrl || qidx >= 2u * nq)
    {
        return false;
    }
    uint32_t pair = qidx / 2u;
    uint32_t mask = (qidx & 1u) ? dev->enabled_tx_mask : dev->enabled_rx_mask;
    if(mask == 0)
    {
        mask = 1u;
    }
    if((mask & (1u << pair)) == 0)
    {
        return false;
    }
    *pair_out = pair;
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_coal_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        uint8_t cmd, uint32_t data_len)
{
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_TX_SET ||
       cmd == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_RX_SET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_NOTF_COAL) ||
           data_len != 8u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[8];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 8);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t mp = hs_common_virtio_decode_u32(b, false);
        uint32_t mu = hs_common_virtio_decode_u32(b + 4, false);
        bool is_tx = (cmd == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_TX_SET);
        if(is_tx)
        {
            dev->tx_def_packets = mp;
            dev->tx_def_usecs = mu;
        }
        else
        {
            dev->rx_def_packets = mp;
            dev->rx_def_usecs = mu;
        }
        uint32_t nq = virtio_net_effective_nq_locked(dev);
        for(uint32_t p = 0; p < nq; p++)
        {
            uint32_t mask = is_tx ? dev->enabled_tx_mask : dev->enabled_rx_mask;
            if(mask == 0) mask = 1u;
            if((mask & (1u << p)) == 0)
            {
                continue;
            }
            uint32_t qidx = 2u * p + (is_tx ? 1u : 0u);
            hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
            qs->coal_max_packets = mp;
            qs->coal_max_usecs = mu;
            qs->coal_check = 1;
        }
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_VQ_SET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL) ||
           data_len != 12u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[12];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 12);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t vq = hs_common_virtio_decode_u16(b, false);
        uint32_t pair = 0;
        if(!hs_common_virtio_net_ctrl_vq_is_tx_locked(dev, vq, &pair))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        (void)pair;
        uint32_t mp = hs_common_virtio_decode_u32(b + 4, false);
        uint32_t mu = hs_common_virtio_decode_u32(b + 8, false);
        hs_common_virtio_net_queue_state_t *qs = &dev->qstate[vq];
        qs->coal_max_packets = mp;
        qs->coal_max_usecs = mu;
        qs->coal_check = 1;
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_VQ_GET)
    {
        if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL) ||
           data_len < 4u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        if(chain->writable_len < 9u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[4];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 4);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t vq = hs_common_virtio_decode_u16(b, false);
        uint32_t pair = 0;
        if(!hs_common_virtio_net_ctrl_vq_is_tx_locked(dev, vq, &pair))
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        (void)pair;
        uint8_t res[8];
        hs_common_virtio_encode_u32(res, dev->qstate[vq].coal_max_packets, false);
        hs_common_virtio_encode_u32(res + 4, dev->qstate[vq].coal_max_usecs, false);
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, res, sizeof(res));
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
}

static hs_common_virtio_error_t hs_common_virtio_net_ctrl_rss_ctx_locked(
        hs_common_virtio_net_t *dev, hs_common_virtio_queue_t *q,
        const hs_common_virtio_chain_t *chain, uint8_t cmd, uint32_t data_len)
{
    if(!hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT) ||
       !hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_CAP_GET)
    {
        if(data_len != 0 || chain->writable_len < 3u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t res[2];
        hs_common_virtio_encode_u16(res, dev->params.max_rss_contexts, false);
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, res, sizeof(res));
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_ADD ||
       cmd == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_MOD)
    {
        if(data_len < 8u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[2];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 2);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint16_t id = hs_common_virtio_decode_u16(b, false);
        if(id < 1u || id > dev->params.max_rss_contexts ||
           dev->params.max_rss_contexts == 0)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        hs_common_virtio_net_rss_config_t cfg;
        err = hs_common_virtio_net_ctrl_parse_rss_locked(dev, chain, 2u + 8u, data_len - 8u, &cfg);
        if(err == HS_COMMON_VIRTIO_ERR_IO)
        {
            return err;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        int32_t existing = -1;
        int32_t free_slot = -1;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS; i++)
        {
            if(dev->rss_contexts[i].used)
            {
                if(dev->rss_contexts[i].id == id)
                {
                    existing = (int32_t)i;
                }
            }
            else if(free_slot < 0)
            {
                free_slot = (int32_t)i;
            }
        }
        int32_t use_slot = -1;
        if(cmd == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_ADD)
        {
            if(existing >= 0 || free_slot < 0)
            {
                return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
            }
            use_slot = free_slot;
        }
        else
        {
            if(existing < 0)
            {
                return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
            }
            use_slot = existing;
        }
        dev->rss_contexts[use_slot].used = 1;
        dev->rss_contexts[use_slot].id = id;
        dev->rss_contexts[use_slot].cfg = cfg;
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
    }
    if(cmd == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_DEL)
    {
        if(data_len != 2u)
        {
            return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
        }
        uint8_t b[2];
        hs_common_virtio_error_t err = hs_common_virtio_net_ctrl_read_locked(dev, chain, 2, b, 2);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint16_t id = hs_common_virtio_decode_u16(b, false);
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS; i++)
        {
            if(dev->rss_contexts[i].used && dev->rss_contexts[i].id == id)
            {
                dev->rss_contexts[i].used = 0;
                dev->rss_contexts[i].id = 0;
                return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, true, NULL, 0);
            }
        }
        return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
    }
    return hs_common_virtio_net_ctrl_ack_locked(dev, q, chain, false, NULL, 0);
}

hs_common_virtio_error_t virtio_net_ctrl_process_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, uint32_t limit)
{
    if(dev == NULL || q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    for(uint32_t processed = 0; processed < limit; processed++)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->cvq_command_num++;
        if(chain.writable_len < 1u)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(chain.readable_len < 2u)
        {
            err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint64_t data_len64 = chain.readable_len - 2u;
        if(data_len64 > 0xffffffffu)
        {
            err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdr[2];
        err = hs_common_virtio_net_ctrl_read_locked(dev, &chain, 0, hdr, 2);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint8_t cls = hdr[0];
        uint8_t cmd = hdr[1];
        uint32_t data_len = (uint32_t)data_len64;
        bool ctrl_vq = hs_common_virtio_net_ctrl_feature_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_VQ);
        if(!ctrl_vq)
        {
            err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_RX)
        {
            err = hs_common_virtio_net_ctrl_rx_mode_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_MAC)
        {
            err = hs_common_virtio_net_ctrl_mac_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_VLAN)
        {
            err = hs_common_virtio_net_ctrl_vlan_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_ANNOUNCE)
        {
            if(!hs_common_virtio_net_ctrl_feature_locked(dev,
                    HS_COMMON_VIRTIO_NET_F_GUEST_ANNOUNCE) ||
               cmd != HS_COMMON_VIRTIO_NET_CTRL_ANNOUNCE_ACK || data_len != 0)
            {
                err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            }
            else
            {
                if(dev->announce)
                {
                    dev->announce = 0;
                    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base) &&
                       hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
                       HS_COMMON_VIRTIO_OK)
                    {
                        dev->announce = 1;
                        dev->pending_announce_valid = 1;
                    }
                    else if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
                    {
                        dev->announce = 1;
                        dev->pending_announce_valid = 1;
                    }
                }
                err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, true, NULL, 0);
            }
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_MQ)
        {
            err = hs_common_virtio_net_ctrl_mq_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_GUEST_OFFLOADS)
        {
            err = hs_common_virtio_net_ctrl_offloads_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL)
        {
            err = hs_common_virtio_net_ctrl_coal_locked(dev, q, &chain, cmd, data_len);
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_HASH_TUNNEL)
        {
            if(!hs_common_virtio_net_ctrl_feature_locked(dev,
                    HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL) ||
               cmd != HS_COMMON_VIRTIO_NET_CTRL_HASH_TUNNEL_SET || data_len != 4u)
            {
                err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            }
            else
            {
                uint8_t b[4];
                err = hs_common_virtio_net_ctrl_read_locked(dev, &chain, 2, b, 4);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                uint32_t val = hs_common_virtio_decode_u32(b, legacy_native);
                if((val & ~dev->params.supported_tunnel_types) != 0)
                {
                    err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
                }
                else
                {
                    dev->tunnel_types = val;
                    hs_common_virtio_net_ctrl_notify_hash_locked(dev);
                    err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, true, NULL, 0);
                }
            }
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_STATS)
        {
            if(!hs_common_virtio_net_ctrl_feature_locked(dev,
                    HS_COMMON_VIRTIO_NET_F_DEVICE_STATS))
            {
                err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            }
            else if(cmd == HS_COMMON_VIRTIO_NET_CTRL_STATS_QUERY)
            {
                if(data_len != 0 || chain.writable_len < 9u)
                {
                    err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
                }
                else
                {
                    uint8_t res[8];
                    hs_common_virtio_encode_u64(res,
                            hs_common_virtio_net_ctrl_stats_supported_mask_locked(dev), false);
                    err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, true, res, 8);
                }
            }
            else if(cmd == HS_COMMON_VIRTIO_NET_CTRL_STATS_GET)
            {
                err = hs_common_virtio_net_ctrl_stats_get_locked(dev, q, &chain, data_len);
            }
            else
            {
                err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
            }
        }
        else if(cls == HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT)
        {
            err = hs_common_virtio_net_ctrl_rss_ctx_locked(dev, q, &chain, cmd, data_len);
        }
        else
        {
            err = hs_common_virtio_net_ctrl_ack_locked(dev, q, &chain, false, NULL, 0);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
