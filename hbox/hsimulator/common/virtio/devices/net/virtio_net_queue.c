/***************************************************************
 * Name:      virtio_net_queue.c
 * Purpose:   实现virtio-net队列调度、收发、复位与挂起
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_net_internal.h"
#include <string.h>

#define VIRTIO_NET_LOOP_LIMIT 16u
#define VIRTIO_NET_MSG_LIMIT 32u

static uint32_t hs_common_virtio_net_tx_slot_index(const hs_common_virtio_net_tx_slot_t *slot)
{
    return (uint32_t)(slot - &slot->dev->qstate[slot->queue_index].tx_slots[0]);
}

uint32_t virtio_net_hdr_len_locked(const hs_common_virtio_net_t *dev)
{
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(legacy)
    {
        return 10u + (virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF) ? 2u : 0u);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER))
    {
        return 32u;
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO) ||
       virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO))
    {
        return 24u;
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HASH_REPORT))
    {
        return 20u;
    }
    return 12u;
}

uint32_t virtio_net_effective_pairs_locked(const hs_common_virtio_net_t *dev)
{
    uint32_t pairs = dev->params.max_virtqueue_pairs;
    if(pairs < 1u || pairs > HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS)
    {
        pairs = 1u;
    }
    return pairs;
}

uint32_t virtio_net_effective_nq_locked(const hs_common_virtio_net_t *dev)
{
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MQ) ||
       virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        return virtio_net_effective_pairs_locked(dev);
    }
    return 1u;
}

uint32_t virtio_net_ctrl_index_locked(const hs_common_virtio_net_t *dev)
{
    return 2u * virtio_net_effective_nq_locked(dev);
}

uint32_t virtio_net_queue_role_locked(const hs_common_virtio_net_t *dev, uint32_t index)
{
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    if(index < 2u * nq)
    {
        return (index & 1u) == 0u ? HS_COMMON_VIRTIO_NET_ROLE_RX
                                  : HS_COMMON_VIRTIO_NET_ROLE_TX;
    }
    if(index == 2u * nq && virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_VQ))
    {
        return HS_COMMON_VIRTIO_NET_ROLE_CTRL;
    }
    return 0u;
}

uint32_t virtio_net_queue_size_locked(const hs_common_virtio_net_t *dev, uint32_t index)
{
    uint32_t role = virtio_net_queue_role_locked(dev, index);
    if(role == HS_COMMON_VIRTIO_NET_ROLE_RX || role == HS_COMMON_VIRTIO_NET_ROLE_TX)
    {
        return HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
    }
    if(role == HS_COMMON_VIRTIO_NET_ROLE_CTRL)
    {
        return HS_COMMON_VIRTIO_NET_CTRL_QUEUE_SIZE;
    }
    return 0u;
}

uint32_t virtio_net_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || index >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        return 0u;
    }
    return virtio_net_queue_size_locked(self, index);
}

uint32_t virtio_net_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || index >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        return 0u;
    }
    return virtio_net_queue_role_locked(self, index);
}

static uint64_t hs_common_virtio_net_next_token_locked(hs_common_virtio_net_t *dev)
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

static bool hs_common_virtio_net_tx_read_slot_locked(hs_common_virtio_net_tx_slot_t *slot,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len)
{
    if(slot == NULL || slot->dev == NULL || token == 0 || token != slot->token ||
       slot->state == VIRTIO_NET_SLOT_IDLE || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)off + (uint64_t)len > (uint64_t)slot->payload_len)
    {
        return false;
    }
    if(len == 0)
    {
        return true;
    }
    return hs_common_virtio_chain_read(&slot->chain, &slot->dev->base.mem,
            (uint64_t)slot->header_len + off, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_net_tx_read_accessor(hs_common_virtio_net_tx_slot_t *slot,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len)
{
    return hs_common_virtio_net_tx_read_slot_locked(slot, token, off, buf, len);
}

static hs_common_virtio_net_tx_slot_t *hs_common_virtio_net_find_tx_slot_locked(
        hs_common_virtio_net_t *dev, uint64_t token)
{
    if(dev == NULL || token == 0)
    {
        return NULL;
    }
    for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
    {
        hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qi];
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE; i++)
        {
            hs_common_virtio_net_tx_slot_t *s = &qs->tx_slots[i];
            if(s->state != VIRTIO_NET_SLOT_IDLE && s->token == token)
            {
                return s;
            }
        }
    }
    return NULL;
}

bool hs_common_virtio_net_tx_read_locked(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len)
{
    hs_common_virtio_net_tx_slot_t *slot = hs_common_virtio_net_find_tx_slot_locked(dev, token);
    return hs_common_virtio_net_tx_read_slot_locked(slot, token, off, buf, len);
}

bool hs_common_virtio_net_tx_read(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_net_tx_read_locked(dev, token, off, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

static hs_common_virtio_error_t hs_common_virtio_net_tx_parse_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_net_tx_slot_t *slot)
{
    const hs_common_virtio_chain_t *chain = &slot->chain;
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    if(chain->readable_len < hdr_len)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint64_t pkt_len64 = chain->readable_len - hdr_len;
    if(pkt_len64 == 0 || pkt_len64 > 0xffffffffu)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t hdr[VIRTIO_NET_MSG_LIMIT];
    memset(hdr, 0, sizeof(hdr));
    if(hs_common_virtio_chain_read(chain, &dev->base.mem, 0, hdr, hdr_len, NULL) !=
       HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t payload_len = (uint32_t)pkt_len64;
    uint8_t flags = hdr[0];
    uint8_t gso_type = hdr[1];
    uint16_t hdr_len_field = hs_common_virtio_decode_u16(hdr + 2, legacy);
    uint16_t gso_size = hs_common_virtio_decode_u16(hdr + 4, legacy);
    uint16_t csum_start = hs_common_virtio_decode_u16(hdr + 6, legacy);
    uint16_t csum_offset = hs_common_virtio_decode_u16(hdr + 8, legacy);
    uint16_t outer_th = (hdr_len >= 24u) ?
            hs_common_virtio_decode_u16(hdr + 20, false) : 0;
    uint16_t inner_nh = (hdr_len >= 24u) ?
            hs_common_virtio_decode_u16(hdr + 22, false) : 0;
    uint16_t outer_nh = (hdr_len >= 32u) ?
            hs_common_virtio_decode_u16(hdr + 24, false) : 0;

    /* 标志与特性校验 */
    uint8_t known_flags = HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM |
            HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID |
            HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO |
            HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM;
    if(!virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_CSUM) &&
       (flags & known_flags) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO) != 0 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_RSC_EXT))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_CSUM))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t base_gso = (uint8_t)(gso_type & 0x1fu);
    if(base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_NONE &&
       base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4 &&
       base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_UDP &&
       base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV6 &&
       base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_UDP_L4)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO4))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV6 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_TSO6))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_UDP &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_UFO))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_UDP_L4 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_USO))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((gso_type & HS_COMMON_VIRTIO_NET_HDR_GSO_ECN) != 0 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_ECN))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((gso_type & 0x60u) == 0x60u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool has_tunnel = (gso_type & 0x20u) || (gso_type & 0x40u);
    if(has_tunnel)
    {
        if(!virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO) ||
           (flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) == 0 ||
           (flags & HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID) != 0 ||
           base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_NONE ||
           base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_UDP)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if((uint32_t)outer_th + 6u > payload_len || (uint32_t)inner_nh >= payload_len)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM) != 0)
    {
        if(!virtio_net_neg_locked(dev,
                HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM) || !has_tunnel)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if(base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_NONE)
    {
        if((flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) == 0 || gso_size == 0 ||
           hdr_len_field > payload_len)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN) &&
           hdr_len_field == 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    else if(hdr_len_field != 0 && hdr_len_field > payload_len)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0)
    {
        if((uint32_t)csum_start + (uint32_t)csum_offset + 2u > payload_len)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER) &&
       outer_nh != 0 && (uint32_t)outer_nh >= payload_len)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MTU) &&
       base_gso == HS_COMMON_VIRTIO_NET_HDR_GSO_NONE &&
       payload_len > (uint32_t)dev->mtu + 14u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    slot->header_len = hdr_len;
    slot->payload_len = payload_len;
    slot->meta.flags = flags;
    slot->meta.gso_type = gso_type;
    slot->meta.hdr_len = hdr_len_field;
    slot->meta.gso_size = gso_size;
    slot->meta.csum_start = csum_start;
    slot->meta.csum_offset = csum_offset;
    slot->meta.outer_th_offset = has_tunnel ? outer_th : 0;
    slot->meta.inner_nh_offset = has_tunnel ? inner_nh : 0;
    slot->meta.outer_nh_offset =
            virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER) ?
            outer_nh : 0;
    slot->meta.payload_len = payload_len;
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_net_coal_active(const hs_common_virtio_net_queue_state_t *qs)
{
    return qs->coal_max_packets != 0 || qs->coal_max_usecs != 0;
}

static hs_common_virtio_error_t hs_common_virtio_net_tx_finish_head_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    if(qs->tx_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_net_tx_slot_t *slot = &qs->tx_slots[qs->tx_head];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = 0;
    c.has_write = 0;
    bool notified = false;
    hs_common_virtio_error_t err;
    if(hs_common_virtio_net_coal_active(qs))
    {
        err = hs_common_virtio_queue_complete_batch_locked(q, &c, 1, true, &notified);
    }
    else
    {
        err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(slot->completion_status == 0)
    {
        uint32_t bytes = slot->completion_tx_bytes != 0 ? slot->completion_tx_bytes
                                                       : slot->payload_len;
        qs->tx_packets++;
        qs->tx_bytes += bytes;
        if((slot->meta.flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0)
        {
            qs->tx_needs_csum++;
        }
        else
        {
            qs->tx_csum_none++;
        }
        uint8_t base_gso = (uint8_t)(slot->meta.gso_type & 0x1fu);
        if(base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_NONE)
        {
            qs->tx_gso_packets++;
            qs->tx_gso_bytes += slot->payload_len;
            if(slot->completion_segments == 0)
            {
                qs->tx_gso_packets_noseg++;
                qs->tx_gso_bytes_noseg += slot->payload_len;
            }
            else
            {
                qs->tx_gso_segments += slot->completion_segments;
                qs->tx_gso_segments_bytes += slot->completion_segments_bytes;
            }
        }
        if(hs_common_virtio_net_coal_active(qs))
        {
            if(qs->pending_pkts == 0)
            {
                if(dev->backend_copy.time_us != NULL)
                {
                    qs->first_pkt_us =
                            dev->backend_copy.time_us(dev);
                    qs->first_pkt_valid = 1;
                }
                else
                {
                    qs->first_pkt_us = 0;
                    qs->first_pkt_valid = 0;
                }
            }
            qs->pending_pkts++;
        }
        else if(notified)
        {
            qs->tx_interrupts++;
        }
    }
    else
    {
        qs->tx_drops++;
        if(slot->completion_status == 2)
        {
            qs->tx_drop_malformed++;
        }
    }
    slot->state = VIRTIO_NET_SLOT_IDLE;
    slot->token = 0;
    slot->done = 0;
    memset(&slot->chain, 0, sizeof(slot->chain));
    qs->tx_head = (qs->tx_head + 1u) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
    qs->tx_count--;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_tx_prefetch_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(qs->tx_count < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE)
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
        hs_common_virtio_net_tx_slot_t *slot = &qs->tx_slots[qs->tx_tail];
        memset(slot, 0, sizeof(*slot));
        slot->chain = chain;
        slot->dev = dev;
        slot->queue_index = qidx;
        slot->state = VIRTIO_NET_SLOT_HELD;
        qs->tx_tail = (qs->tx_tail + 1u) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        qs->tx_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_tx_kick_locked(hs_common_virtio_net_t *dev, uint32_t qidx)
{
    if(qidx >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    uint32_t guard = 0;
    while(qs->tx_count > 0 && guard++ < VIRTIO_NET_LOOP_LIMIT * 2u)
    {
        hs_common_virtio_net_tx_slot_t *slot = &qs->tx_slots[qs->tx_head];
        if(slot->state == VIRTIO_NET_SLOT_PENDING)
        {
            break;
        }
        if(slot->state == VIRTIO_NET_SLOT_DONE)
        {
            hs_common_virtio_error_t err = hs_common_virtio_net_tx_finish_head_locked(dev, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(slot->state == VIRTIO_NET_SLOT_HELD)
        {
            hs_common_virtio_error_t perr = hs_common_virtio_net_tx_parse_locked(dev, slot);
            if(perr != HS_COMMON_VIRTIO_OK)
            {
                if(perr == HS_COMMON_VIRTIO_ERR_IO)
                {
                    return perr;
                }
                slot->completion_status = 2;
                slot->state = VIRTIO_NET_SLOT_DONE;
                continue;
            }
            slot->token = hs_common_virtio_net_next_token_locked(dev);
            dev->next_generation++;
            if(dev->next_generation == 0)
            {
                dev->next_generation = 1;
            }
            slot->generation = dev->next_generation;
        }
        if(slot->state != VIRTIO_NET_SLOT_HELD &&
           slot->state != VIRTIO_NET_SLOT_BLOCKED)
        {
            break;
        }
        hs_common_virtio_net_tx_packet_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        pkt.queue_index = (uint16_t)qidx;
        pkt.slot = (uint32_t)(qidx * HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE +
                               hs_common_virtio_net_tx_slot_index(slot));
        pkt.meta = slot->meta;
        pkt.read = hs_common_virtio_net_tx_read_accessor;
        pkt.read_ctx = slot;
        hs_common_virtio_net_tx_result_t res = HS_COMMON_VIRTIO_NET_TX_DROPPED;
        if(dev->backend_copy.tx != NULL)
        {
            res = dev->backend_copy.tx(dev, &pkt,
                    slot->token, slot);
        }
        if(res == HS_COMMON_VIRTIO_NET_TX_PENDING)
        {
            slot->state = VIRTIO_NET_SLOT_PENDING;
            break;
        }
        if(res == HS_COMMON_VIRTIO_NET_TX_BLOCKED)
        {
            slot->state = VIRTIO_NET_SLOT_BLOCKED;
            break;
        }
        if(res == HS_COMMON_VIRTIO_NET_TX_DONE)
        {
            slot->completion_status = 0;
            slot->completion_tx_bytes = 0;
            slot->completion_segments = 0;
            slot->completion_segments_bytes = 0;
        }
        else
        {
            slot->completion_status = 1;
        }
        slot->state = VIRTIO_NET_SLOT_DONE;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_tx_poll_locked(hs_common_virtio_net_t *dev)
{
    if(dev == NULL || dev->backend_copy.tx_poll == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t guard = 0;
    while(guard++ < VIRTIO_NET_LOOP_LIMIT * 2u)
    {
        hs_common_virtio_net_tx_completion_t comp;
        memset(&comp, 0, sizeof(comp));
        if(!dev->backend_copy.tx_poll(dev, &comp))
        {
            break;
        }
        for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
        {
            hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qi];
            for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE; i++)
            {
                hs_common_virtio_net_tx_slot_t *s = &qs->tx_slots[i];
                if(s->state != VIRTIO_NET_SLOT_PENDING || s->token == 0 ||
                   s->token != comp.token || comp.ctx != (void *)s)
                {
                    continue;
                }
                s->state = VIRTIO_NET_SLOT_DONE;
                s->completion_status = comp.status == 0 ? 0u : 1u;
                s->completion_tx_bytes = comp.tx_bytes;
                s->completion_segments = comp.segments;
                s->completion_segments_bytes = comp.segments_bytes;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_tx_reset_queue_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    for(uint32_t off = 0; off < qs->tx_count; off++)
    {
        uint32_t idx = (qs->tx_head + off) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        hs_common_virtio_net_tx_slot_t *s = &qs->tx_slots[idx];
        if(s->token != 0)
        {
            if(dev->backend_copy.tx_cancel != NULL)
            {
                dev->backend_copy.tx_cancel(dev, s->token, s);
            }
            s->token = 0;
        }
        s->generation = 0;
        s->state = VIRTIO_NET_SLOT_IDLE;
        s->done = 0;
        memset(&s->chain, 0, sizeof(s->chain));
    }
    qs->tx_head = 0;
    qs->tx_tail = 0;
    qs->tx_count = 0;
    qs->coal_max_packets = dev->tx_def_packets;
    qs->coal_max_usecs = dev->tx_def_usecs;
    qs->pending_pkts = 0;
    qs->first_pkt_us = 0;
    qs->first_pkt_valid = 0;
    qs->coal_check = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_net_rx_clear_queue_locked(hs_common_virtio_net_t *dev, uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    memset(qs->rx_pool, 0, sizeof(qs->rx_pool));
    qs->rx_head = 0;
    qs->rx_count = 0;
}


static bool hs_common_virtio_net_mac_equal(const uint8_t a[6], const uint8_t b[6])
{
    return memcmp(a, b, 6) == 0;
}

static bool hs_common_virtio_net_mac_in_table(
        uint8_t table[HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE][6],
        uint32_t count, const uint8_t mac[6])
{
    for(uint32_t i = 0; i < count; i++)
    {
        if(hs_common_virtio_net_mac_equal(table[i], mac))
        {
            return true;
        }
    }
    return false;
}

static void hs_common_virtio_net_rx_drop_locked(hs_common_virtio_net_t *dev, uint32_t qidx,
        bool overrun)
{
    if(qidx >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        qidx = 0;
    }
    dev->qstate[qidx].rx_drops++;
    if(overrun)
    {
        dev->qstate[qidx].rx_drop_overruns++;
    }
}

static bool hs_common_virtio_net_rx_metadata_valid_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rx_packet_t *pkt, uint32_t *drop_qidx,
        bool *csum_bad)
{
    (void)drop_qidx;
    bool guest_csum = virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM);
    uint8_t base = (uint8_t)(pkt->gso_type & 0x1fu);
    bool tunnel = (pkt->gso_type & 0x60u) != 0;
    uint8_t flags = pkt->flags;
    if((pkt->gso_type & 0x60u) == 0x60u)
    {
        return false;
    }
    if(!guest_csum && (flags & 0x0fu) != 0)
    {
        return false;
    }
    if(base != 0 && base != 1 && base != 3 && base != 4 && base != 5)
    {
        return false;
    }
    if(base == 1 && !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4))
    {
        return false;
    }
    if(base == 4 && !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6))
    {
        return false;
    }
    if(base == 3 && !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UFO))
    {
        return false;
    }
    if(base == 5 &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO4) &&
       !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO6))
    {
        return false;
    }
    bool ecn = (pkt->gso_type & 0x80u) != 0 || pkt->gso_ecn;
    if(ecn && !virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_ECN))
    {
        return false;
    }
    if(tunnel)
    {
        if(!virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO) ||
           (flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) == 0 ||
           (flags & HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID) != 0 ||
           base == 0 || base == 3)
        {
            return false;
        }
        if((uint32_t)pkt->outer_th_offset + 6u > pkt->payload_len ||
           (uint32_t)pkt->inner_nh_offset >= pkt->payload_len)
        {
            return false;
        }
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM) != 0 &&
       (!virtio_net_neg_locked(dev,
                HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM) || !tunnel))
    {
        return false;
    }
    if(base != 0)
    {
        if((flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) == 0 || pkt->gso_size == 0)
        {
            return false;
        }
        if(pkt->hdr_len > pkt->payload_len)
        {
            return false;
        }
        if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN) &&
           pkt->hdr_len == 0)
        {
            return false;
        }
    }
    else if(pkt->hdr_len != 0 && pkt->hdr_len > pkt->payload_len)
    {
        return false;
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0 &&
       (uint32_t)pkt->csum_start + (uint32_t)pkt->csum_offset + 2u > pkt->payload_len)
    {
        return false;
    }
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO) != 0 || pkt->rsc_valid)
    {
        if(!virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_RSC_EXT) ||
           base == HS_COMMON_VIRTIO_NET_HDR_GSO_NONE)
        {
            return false;
        }
        if((flags & HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO) != 0 && !pkt->rsc_valid)
        {
            return false;
        }
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER) &&
       pkt->outer_nh_offset != 0 && pkt->outer_nh_offset >= pkt->payload_len)
    {
        return false;
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MTU) && base == 0 &&
       pkt->payload_len > (uint32_t)dev->mtu + 14u)
    {
        return false;
    }
    if(pkt->csum_bad)
    {
        *csum_bad = true;
        return false;
    }
    return true;
}

static bool hs_common_virtio_net_rx_filter_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rx_packet_t *pkt)
{
    if(pkt->payload == NULL || pkt->payload_len < 14u)
    {
        return false;
    }
    const uint8_t *p = pkt->payload;
    uint8_t dst[6];
    memcpy(dst, p, 6);
    bool broadcast = true;
    bool multicast = (dst[0] & 1u) != 0;
    for(uint32_t i = 0; i < 6; i++)
    {
        if(dst[i] != 0xffu)
        {
            broadcast = false;
        }
    }
    bool accept = false;
    if(dev->rx_mode_promisc)
    {
        accept = true;
    }
    else if(broadcast)
    {
        accept = !dev->rx_mode_nobcast;
    }
    else if(multicast)
    {
        if(dev->rx_mode_nomulti)
        {
            accept = false;
        }
        else if(dev->rx_mode_allmulti || dev->m_overflow ||
                hs_common_virtio_net_mac_in_table(dev->multicast_table, dev->multicast_count, dst))
        {
            accept = true;
        }
    }
    else
    {
        if(dev->rx_mode_nouni)
        {
            accept = false;
        }
        else if(dev->rx_mode_alluni || dev->u_overflow)
        {
            accept = true;
        }
        else if(hs_common_virtio_net_mac_equal(dst, dev->mac) ||
                hs_common_virtio_net_mac_in_table(dev->unicast_table, dev->unicast_count, dst))
        {
            accept = true;
        }
    }
    if(!accept)
    {
        return false;
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_CTRL_VLAN))
    {
        if(p[12] == 0x81u && p[13] == 0x00u)
        {
            if(pkt->payload_len < 18u)
            {
                return false;
            }
            uint16_t vid = (uint16_t)((((uint16_t)p[14]) << 8) | p[15]);
            vid &= 0x0fffu;
            if((dev->vlan_bitmap[vid >> 5] & (1u << (vid & 31u))) == 0)
            {
                return false;
            }
        }
    }
    return true;
}

static bool hs_common_virtio_net_rx_steer_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rx_packet_t *pkt, uint32_t *target_qidx)
{
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    if(dev->mq_mode == 2u && virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        uint16_t rqid = dev->rss_cfg.unclassified;
        uint16_t report = pkt->hash_report;
        bool use_hash = false;
        if(report >= 1u && report <= 9u &&
           (dev->rss_cfg.hash_types & (1u << (report - 1u))) != 0 &&
           dev->rss_cfg.table_len > 0)
        {
            uint32_t idx = pkt->hash_value & dev->rss_cfg.indirection_mask;
            if(idx < dev->rss_cfg.table_len)
            {
                rqid = dev->rss_cfg.table[idx];
                use_hash = true;
            }
        }
        (void)use_hash;
        if(rqid >= nq)
        {
            return false;
        }
        uint32_t qidx = 2u * rqid;
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
        if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
           hs_common_virtio_queue_is_resetting_locked(q))
        {
            return false;
        }
        *target_qidx = qidx;
        return true;
    }
    uint32_t mask = dev->enabled_rx_mask;
    if(mask == 0 || nq == 0)
    {
        mask = 1u;
    }
    if(nq < 32u)
    {
        mask &= ((1u << nq) - 1u);
    }
    if(mask == 0)
    {
        return false;
    }
    uint32_t chosen = nq;
    if(pkt->queue_hint != 0xffffu && pkt->queue_hint < nq &&
       (mask & (1u << pkt->queue_hint)) != 0)
    {
        uint32_t qidx = 2u * pkt->queue_hint;
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
        if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
           !hs_common_virtio_queue_is_resetting_locked(q))
        {
            chosen = pkt->queue_hint;
        }
    }
    if(chosen == nq)
    {
        for(uint32_t i = 0; i < nq; i++)
        {
            uint32_t pair = (dev->last_rx_rr + i) % nq;
            if((mask & (1u << pair)) == 0)
            {
                continue;
            }
            uint32_t qidx = 2u * pair;
            hs_common_virtio_queue_t *q =
                    hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
            if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
               hs_common_virtio_queue_is_resetting_locked(q))
            {
                continue;
            }
            chosen = pair;
            dev->last_rx_rr = (pair + 1u) % nq;
            break;
        }
    }
    if(chosen >= nq)
    {
        return false;
    }
    *target_qidx = 2u * chosen;
    return true;
}

static void hs_common_virtio_net_build_rx_hdr_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_rx_packet_t *pkt, uint32_t hdr_len,
        uint32_t num_buffers, uint8_t image[VIRTIO_NET_MSG_LIMIT])
{
    memset(image, 0, VIRTIO_NET_MSG_LIMIT);
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint8_t flags = pkt->flags;
    uint8_t gso_type = pkt->gso_type;
    if(pkt->rsc_valid && virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_RSC_EXT))
    {
        flags |= HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO;
    }
    if(pkt->gso_ecn && virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_ECN))
    {
        gso_type |= HS_COMMON_VIRTIO_NET_HDR_GSO_ECN;
    }
    image[0] = flags;
    image[1] = gso_type;
    if((flags & HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO) != 0 && pkt->rsc_valid)
    {
        hs_common_virtio_encode_u16(image + 2, pkt->hdr_len, legacy);
        hs_common_virtio_encode_u16(image + 4, pkt->gso_size, legacy);
        hs_common_virtio_encode_u16(image + 6, pkt->rsc_segments, legacy);
        hs_common_virtio_encode_u16(image + 8, pkt->rsc_dup_acks, legacy);
    }
    else
    {
        hs_common_virtio_encode_u16(image + 2, pkt->hdr_len, legacy);
        hs_common_virtio_encode_u16(image + 4, pkt->gso_size, legacy);
        hs_common_virtio_encode_u16(image + 6, pkt->csum_start, legacy);
        hs_common_virtio_encode_u16(image + 8, pkt->csum_offset, legacy);
    }
    bool modern_mrg = !legacy;
    bool legacy_mrg = legacy &&
            virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF);
    if(modern_mrg || legacy_mrg)
    {
        hs_common_virtio_encode_u16(image + 10, (uint16_t)num_buffers, legacy);
    }
    if(hdr_len >= 20u && virtio_net_neg_locked(dev,
            HS_COMMON_VIRTIO_NET_F_HASH_REPORT))
    {
        uint32_t hv = 0;
        uint16_t hr = 0;
        if(pkt->hash_report >= 1u && pkt->hash_report <= 9u &&
           (dev->hash_types & (1u << (pkt->hash_report - 1u))) != 0)
        {
            hv = pkt->hash_value;
            hr = pkt->hash_report;
        }
        hs_common_virtio_encode_u32(image + 12, hv, false);
        hs_common_virtio_encode_u16(image + 16, hr, false);
        hs_common_virtio_encode_u16(image + 18, 0, false);
    }
    bool rx_tunnel = (pkt->gso_type & 0x60u) != 0 &&
            virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO);
    if(hdr_len >= 24u)
    {
        hs_common_virtio_encode_u16(image + 20,
                rx_tunnel ? pkt->outer_th_offset : 0, false);
        hs_common_virtio_encode_u16(image + 22,
                rx_tunnel ? pkt->inner_nh_offset : 0, false);
    }
    if(hdr_len >= 32u)
    {
        hs_common_virtio_encode_u16(image + 24,
                virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER) ?
                        pkt->outer_nh_offset : 0, false);
        memset(image + 26, 0, 6);
    }
}

static bool hs_common_virtio_net_rx_fill_chain_locked(hs_common_virtio_net_t *dev,
        const hs_common_virtio_chain_t *chain, uint64_t offset, const uint8_t *data,
        uint32_t len)
{
    if(len == 0)
    {
        return true;
    }
    return hs_common_virtio_chain_write(chain, &dev->base.mem, offset, data, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_deliver_locked(hs_common_virtio_net_t *dev,
        uint32_t qidx, const hs_common_virtio_chain_t *chains, uint32_t n,
        const hs_common_virtio_net_rx_packet_t *pkt, bool from_pool)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    uint8_t hdr[VIRTIO_NET_MSG_LIMIT];
    hs_common_virtio_net_build_rx_hdr_locked(dev, pkt, hdr_len, n, hdr);
    if(!hs_common_virtio_net_rx_fill_chain_locked(dev, &chains[0], 0, hdr, hdr_len))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t payload_pos = 0;
    hs_common_virtio_completion_t items[HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE];
    memset(items, 0, sizeof(items));
    for(uint32_t i = 0; i < n; i++)
    {
        uint32_t written = 0;
        uint64_t write_off = 0;
        if(i == 0)
        {
            written = hdr_len;
            write_off = hdr_len;
        }
        uint64_t cap_left = chains[i].writable_len > write_off ?
                chains[i].writable_len - write_off : 0;
        uint32_t take = 0;
        if(payload_pos < pkt->payload_len)
        {
            uint32_t remain = pkt->payload_len - payload_pos;
            take = (uint64_t)remain < cap_left ? remain : (uint32_t)cap_left;
            if(take > 0)
            {
                if(!hs_common_virtio_net_rx_fill_chain_locked(dev, &chains[i],
                        write_off, pkt->payload + payload_pos, take))
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                payload_pos += take;
                written += take;
            }
        }
        items[i].id = chains[i].id;
        items[i].ndescs = chains[i].ndescs;
        items[i].seq = chains[i].seq;
        items[i].len = written;
        items[i].has_write = written > 0 ? 1u : 0u;
    }
    if(payload_pos != pkt->payload_len)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    bool defer = hs_common_virtio_net_coal_active(qs);
    bool notified = false;
    hs_common_virtio_error_t err = hs_common_virtio_queue_complete_batch_locked(
            q, items, n, defer, &notified);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(from_pool)
    {
        qs->rx_head = (qs->rx_head + n) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        qs->rx_count -= n;
    }
    qs->rx_packets++;
    qs->rx_bytes += pkt->payload_len;
    if(pkt->csum_bad)
    {
        qs->rx_csum_bad++;
    }
    else if((pkt->flags & HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID) != 0)
    {
        qs->rx_csum_valid++;
    }
    else if((pkt->flags & HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM) != 0)
    {
        qs->rx_needs_csum++;
    }
    else
    {
        qs->rx_csum_none++;
    }
    uint8_t base_gso = (uint8_t)(pkt->gso_type & 0x1fu);
    if(base_gso != HS_COMMON_VIRTIO_NET_HDR_GSO_NONE)
    {
        qs->rx_gso_packets++;
        qs->rx_gso_bytes += pkt->payload_len;
        if(pkt->rsc_valid)
        {
            qs->rx_gso_packets_coalesced++;
            qs->rx_gso_bytes_coalesced += pkt->payload_len;
        }
    }
    if(defer)
    {
        if(qs->pending_pkts == 0)
        {
            if(dev->backend_copy.time_us != NULL)
            {
                qs->first_pkt_us = dev->backend_copy.time_us(dev);
                qs->first_pkt_valid = 1;
            }
            else
            {
                qs->first_pkt_us = 0;
                qs->first_pkt_valid = 0;
            }
        }
        qs->pending_pkts++;
    }
    else if(notified)
    {
        qs->rx_interrupts++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_gather_pool_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx, uint64_t need,
        hs_common_virtio_chain_t *out, uint32_t *out_n)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    if(qs->rx_count == 0)
    {
        return HS_COMMON_VIRTIO_ERR_EMPTY;
    }
    uint64_t capped = 0;
    uint32_t n = 0;
    bool mrg = virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF);
    while(n < qs->rx_count && n < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE)
    {
        uint32_t idx = (qs->rx_head + n) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        const hs_common_virtio_chain_t *ch = &qs->rx_pool[idx];
        if(ch->writable_len < hdr_len)
        {
            return HS_COMMON_VIRTIO_ERR_RANGE;
        }
        out[n] = *ch;
        capped += ch->writable_len;
        n++;
        if(!mrg || capped >= need)
        {
            break;
        }
    }
    if(capped < need)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    *out_n = n;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_gather_peek_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx, uint64_t need,
        hs_common_virtio_chain_t *out, uint32_t *out_n,
        hs_common_virtio_queue_cursor_t *cursor)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    bool mrg = virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF);
    uint64_t capped = 0;
    uint32_t n = 0;
    hs_common_virtio_error_t err = hs_common_virtio_queue_peek_begin_locked(q, cursor);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    for(;;)
    {
        hs_common_virtio_chain_t ch;
        err = hs_common_virtio_queue_peek_next_locked(q, cursor, &ch);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY)
        {
            break;
        }
        if(err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            return err;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, cursor);
            return err;
        }
        if(n >= HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE || ch.writable_len < hdr_len)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, cursor);
            return HS_COMMON_VIRTIO_ERR_RANGE;
        }
        out[n] = ch;
        capped += ch.writable_len;
        n++;
        if(!mrg)
        {
            break;
        }
        if(capped >= need)
        {
            break;
        }
    }
    if(capped < need)
    {
        hs_common_virtio_queue_peek_rollback_locked(q, cursor);
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    *out_n = n;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_prefetch_locked(
        hs_common_virtio_net_t *dev, uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    while(qs->rx_count < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE)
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
        if(chain.writable_len < hdr_len)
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
        uint32_t idx = (qs->rx_head + qs->rx_count) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        qs->rx_pool[idx] = chain;
        qs->rx_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_has_usable_locked(
        hs_common_virtio_net_t *dev, bool *has)
{
    *has = false;
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
    for(uint32_t p = 0; p < nq; p++)
    {
        uint32_t qidx = 2u * p;
        if(qidx >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
        {
            break;
        }
        hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
        if(qs->rx_count > 0)
        {
            *has = true;
            return HS_COMMON_VIRTIO_OK;
        }
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
        if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
           hs_common_virtio_queue_is_resetting_locked(q))
        {
            continue;
        }
        bool h = false;
        hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(q, &h);
        if(err == HS_COMMON_VIRTIO_OK && h)
        {
            hs_common_virtio_queue_cursor_t cursor;
            err = hs_common_virtio_queue_peek_begin_locked(q, &cursor);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                hs_common_virtio_chain_t ch;
                err = hs_common_virtio_queue_peek_next_locked(q, &cursor, &ch);
                hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
                if(err == HS_COMMON_VIRTIO_OK && ch.writable_len >= hdr_len)
                {
                    *has = true;
                    return HS_COMMON_VIRTIO_OK;
                }
            }
            else if(err != HS_COMMON_VIRTIO_ERR_EMPTY &&
                    err != HS_COMMON_VIRTIO_ERR_STATE)
            {
                return err;
            }
        }
        else if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_EMPTY &&
                err != HS_COMMON_VIRTIO_ERR_STATE)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_net_rx_process_inner_locked(
        hs_common_virtio_net_t *dev, bool *no_prefetch)
{
    *no_prefetch = false;
    uint32_t fair = 0;
    for(;;)
    {
        if(fair++ >= VIRTIO_NET_LOOP_LIMIT)
        {
            break;
        }
        bool has = false;
        hs_common_virtio_error_t err = hs_common_virtio_net_rx_has_usable_locked(dev, &has);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(!has || dev->backend_copy.rx_poll == NULL)
        {
            break;
        }
        hs_common_virtio_net_rx_packet_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        int r = dev->backend_copy.rx_poll(dev, &pkt);
        if(r == 0)
        {
            break;
        }
        if(r < 0)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        bool csum_bad = false;
        if(pkt.payload == NULL || pkt.payload_len < 14u)
        {
            hs_common_virtio_net_rx_drop_locked(dev, 0, false);
            if(dev->backend_copy.rx_release != NULL)
            {
                dev->backend_copy.rx_release(dev, &pkt);
            }
            continue;
        }
        if(!hs_common_virtio_net_rx_metadata_valid_locked(dev, &pkt, NULL, &csum_bad))
        {
            uint32_t qd = 0;
            (void)hs_common_virtio_net_rx_steer_locked(dev, &pkt, &qd);
            hs_common_virtio_net_rx_drop_locked(dev, qd, false);
            if(csum_bad)
            {
                dev->qstate[qd].rx_csum_bad++;
            }
            if(dev->backend_copy.rx_release != NULL)
            {
                dev->backend_copy.rx_release(dev, &pkt);
            }
            continue;
        }
        if(!hs_common_virtio_net_rx_filter_locked(dev, &pkt))
        {
            uint32_t qd = 0;
            (void)hs_common_virtio_net_rx_steer_locked(dev, &pkt, &qd);
            hs_common_virtio_net_rx_drop_locked(dev, qd, false);
            if(dev->backend_copy.rx_release != NULL)
            {
                dev->backend_copy.rx_release(dev, &pkt);
            }
            continue;
        }
        uint32_t qidx = 0;
        if(!hs_common_virtio_net_rx_steer_locked(dev, &pkt, &qidx))
        {
            hs_common_virtio_net_rx_drop_locked(dev, 0, false);
            if(dev->backend_copy.rx_release != NULL)
            {
                dev->backend_copy.rx_release(dev, &pkt);
            }
            continue;
        }
        uint32_t hdr_len = virtio_net_hdr_len_locked(dev);
        uint64_t need = (uint64_t)hdr_len + (uint64_t)pkt.payload_len;
        hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
        hs_common_virtio_chain_t picked[HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE];
        uint32_t picked_n = 0;
        bool from_pool = false;
        bool gathered = false;
        if(qs->rx_count > 0)
        {
            from_pool = true;
            err = hs_common_virtio_net_rx_gather_pool_locked(dev, qidx, need,
                    picked, &picked_n);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                gathered = true;
            }
        }
        else
        {
            hs_common_virtio_queue_cursor_t cursor;
            memset(&cursor, 0, sizeof(cursor));
            err = hs_common_virtio_net_rx_gather_peek_locked(dev, qidx, need, picked, &picked_n,
                    &cursor);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                hs_common_virtio_queue_t *q =
                        hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
                if(q == NULL)
                {
                    err = HS_COMMON_VIRTIO_ERR_QUEUE;
                }
                else
                {
                    err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
                    if(err == HS_COMMON_VIRTIO_OK)
                    {
                        gathered = true;
                    }
                }
            }
        }
        if(!gathered)
        {
            if(err != HS_COMMON_VIRTIO_ERR_EMPTY && err != HS_COMMON_VIRTIO_ERR_RANGE &&
               err != HS_COMMON_VIRTIO_ERR_STATE)
            {
                if(dev->backend_copy.rx_release != NULL)
                {
                    dev->backend_copy.rx_release(dev, &pkt);
                }
                return err;
            }
            hs_common_virtio_net_rx_drop_locked(dev, qidx, true);
            *no_prefetch = true;
            if(dev->backend_copy.rx_release != NULL)
            {
                dev->backend_copy.rx_release(dev, &pkt);
            }
            continue;
        }
        err = hs_common_virtio_net_rx_deliver_locked(dev, qidx, picked, picked_n, &pkt, from_pool);
        if(dev->backend_copy.rx_release != NULL)
        {
            dev->backend_copy.rx_release(dev, &pkt);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_rx_process_locked(hs_common_virtio_net_t *dev)
{
    bool no_prefetch = false;
    hs_common_virtio_error_t err = hs_common_virtio_net_rx_process_inner_locked(dev, &no_prefetch);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(no_prefetch)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t nq = virtio_net_effective_nq_locked(dev);
    for(uint32_t p = 0; p < nq; p++)
    {
        err = hs_common_virtio_net_rx_prefetch_locked(dev, 2u * p);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_coal_process_locked(hs_common_virtio_net_t *dev)
{
    uint64_t now = dev->backend_copy.time_us != NULL ?
            dev->backend_copy.time_us(dev) : 0;
    for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
    {
        hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qi];
        if(!hs_common_virtio_net_coal_active(qs))
        {
            continue;
        }
        if(qs->pending_pkts == 0 && !qs->coal_check)
        {
            continue;
        }
        bool satisfied = false;
        if(qs->coal_max_usecs == 0 || qs->coal_max_packets == 0)
        {
            satisfied = qs->pending_pkts > 0;
        }
        else if(qs->pending_pkts >= qs->coal_max_packets)
        {
            satisfied = true;
        }
        else if(dev->backend_copy.time_us != NULL && qs->first_pkt_valid &&
                now >= qs->first_pkt_us &&
                now - qs->first_pkt_us >= qs->coal_max_usecs)
        {
            satisfied = true;
        }
        if(!satisfied)
        {
            qs->coal_check = 0;
            continue;
        }
        hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qi);
        bool notified = false;
        if(q != NULL)
        {
            notified = hs_common_virtio_queue_notify_used_locked(q);
        }
        if(notified)
        {
            uint32_t role = virtio_net_queue_role_locked(dev, qi);
            if(role == HS_COMMON_VIRTIO_NET_ROLE_RX)
            {
                qs->rx_interrupts++;
            }
            else if(role == HS_COMMON_VIRTIO_NET_ROLE_TX)
            {
                qs->tx_interrupts++;
            }
        }
        qs->pending_pkts = 0;
        qs->first_pkt_us = 0;
        qs->first_pkt_valid = 0;
        qs->coal_check = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_drain_queue_locked(hs_common_virtio_net_t *dev,
        uint32_t qidx)
{
    hs_common_virtio_net_queue_state_t *qs = &dev->qstate[qidx];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    while(qs->tx_count > 0)
    {
        hs_common_virtio_net_tx_slot_t *slot = &qs->tx_slots[qs->tx_head];
        if(slot->token != 0 && dev->backend_copy.tx_cancel != NULL)
        {
            dev->backend_copy.tx_cancel(dev, slot->token, slot);
        }
        slot->token = 0;
        slot->generation = 0;
        slot->state = VIRTIO_NET_SLOT_IDLE;
        slot->done = 0;
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = slot->chain.id;
        c.ndescs = slot->chain.ndescs;
        c.seq = slot->chain.seq;
        c.len = 0;
        c.has_write = 0;
        bool notified = false;
        if(q != NULL)
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_complete_locked(q, &c, &notified);
            if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
            {
                first_err = err;
            }
        }
        memset(&slot->chain, 0, sizeof(slot->chain));
        qs->tx_head = (qs->tx_head + 1u) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        qs->tx_count--;
    }
    qs->tx_head = 0;
    qs->tx_tail = 0;
    while(qs->rx_count > 0)
    {
        hs_common_virtio_chain_t *ch = &qs->rx_pool[qs->rx_head];
        if(q != NULL)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = ch->id;
            c.ndescs = ch->ndescs;
            c.seq = ch->seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_complete_locked(q, &c, &notified);
            if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
            {
                first_err = err;
            }
        }
        qs->rx_head = (qs->rx_head + 1u) % HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE;
        qs->rx_count--;
    }
    memset(qs->rx_pool, 0, sizeof(qs->rx_pool));
    qs->rx_head = 0;
    return first_err;
}

hs_common_virtio_error_t virtio_net_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || queue_index >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t role = virtio_net_queue_role_locked(self, queue_index);
    if(role == HS_COMMON_VIRTIO_NET_ROLE_RX)
    {
        self->qstate[queue_index].rx_notifications++;
        hs_common_virtio_error_t err = virtio_net_rx_process_locked(self);
        return err;
    }
    if(role == HS_COMMON_VIRTIO_NET_ROLE_TX)
    {
        uint32_t pair = queue_index / 2u;
        uint32_t enabled = self->enabled_tx_mask;
        if(enabled == 0)
        {
            enabled = 1;
        }
        if((enabled & (1u << pair)) == 0)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        self->qstate[queue_index].tx_notifications++;
        hs_common_virtio_error_t err = hs_common_virtio_net_tx_prefetch_locked(self, queue_index);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = virtio_net_tx_kick_locked(self, queue_index);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(role == HS_COMMON_VIRTIO_NET_ROLE_CTRL)
    {
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&self->base, queue_index);
        if(q == NULL)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        return virtio_net_ctrl_process_locked(self, q, VIRTIO_NET_LOOP_LIMIT);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_net_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || queue_index >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t role = virtio_net_queue_role_locked(self, queue_index);
    if(role == 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(role == HS_COMMON_VIRTIO_NET_ROLE_TX)
    {
        return virtio_net_tx_reset_queue_locked(self, queue_index);
    }
    if(role == HS_COMMON_VIRTIO_NET_ROLE_RX)
    {
        hs_common_virtio_net_rx_clear_queue_locked(self, queue_index);
        self->qstate[queue_index].coal_max_packets = self->rx_def_packets;
        self->qstate[queue_index].coal_max_usecs = self->rx_def_usecs;
        self->qstate[queue_index].pending_pkts = 0;
        self->qstate[queue_index].first_pkt_us = 0;
        self->qstate[queue_index].first_pkt_valid = 0;
        self->qstate[queue_index].coal_check = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_suspend_result_t virtio_net_suspend_ready_cb(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(self->suspend_failed)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(suspend)
    {
        self->drain_for_suspend = 1;
        for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
        {
            hs_common_virtio_net_queue_state_t *qs = &self->qstate[qi];
            if(qs->tx_count > 0 || qs->rx_count > 0)
            {
                return HS_COMMON_VIRTIO_SUSPEND_PENDING;
            }
        }
        return HS_COMMON_VIRTIO_SUSPEND_READY;
    }
    self->drain_for_suspend = 0;
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

void virtio_net_reset_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev;
    (void)legacy;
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
            s->generation = 0;
        }
        memset(qs, 0, sizeof(*qs));
    }
    memset(self->unicast_table, 0, sizeof(self->unicast_table));
    memset(self->multicast_table, 0, sizeof(self->multicast_table));
    self->unicast_count = 0;
    self->multicast_count = 0;
    memset(self->vlan_bitmap, 0, sizeof(self->vlan_bitmap));
    memset(&self->rss_cfg, 0, sizeof(self->rss_cfg));
    memset(self->rss_contexts, 0, sizeof(self->rss_contexts));
    memset(self->hash_key, 0, sizeof(self->hash_key));
    self->hash_key_len = 0;
    memcpy(self->mac, self->initial_mac, 6);
    self->link_up = self->initial_link_up;
    self->announce = 0;
    self->speed = self->initial_speed;
    self->duplex = self->initial_duplex;
    self->mac_shadow_mask = 0;
    memset(self->mac_shadow, 0, sizeof(self->mac_shadow));
    self->pending_link_valid = 0;
    self->pending_link_up = 0;
    self->pending_announce_valid = 0;
    self->pending_mac_valid = 0;
    self->pending_speed_valid = 0;
    memset(self->pending_mac, 0, sizeof(self->pending_mac));
    self->pending_speed = 0;
    self->pending_duplex = 0;
    self->mq_mode = 0;
    self->active_tx_pairs = 1;
    self->active_rx_pairs = 1;
    self->enabled_tx_mask = 1;
    self->enabled_rx_mask = 1;
    self->hash_types = 0;
    self->tunnel_types = 0;
    self->guest_offloads = 0;
    self->tx_def_packets = 0;
    self->tx_def_usecs = 0;
    self->rx_def_packets = 0;
    self->rx_def_usecs = 0;
    self->rx_mode_promisc = 0;
    self->rx_mode_allmulti = 0;
    self->rx_mode_alluni = 0;
    self->rx_mode_nomulti = 0;
    self->rx_mode_nouni = 0;
    self->rx_mode_nobcast = 0;
    self->u_overflow = 0;
    self->m_overflow = 0;
    self->cvq_command_num = 0;
    self->cvq_ok_num = 0;
    self->last_rx_rr = 0;
    self->suspend_failed = 0;
    self->drain_for_suspend = 0;
    self->rx_poll_wanted = 0;
    if(self->backend_copy.reset != NULL)
    {
        self->backend_copy.reset(self);
    }
}

hs_common_virtio_error_t virtio_net_loop_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    bool drain = hs_common_virtio_device_suspend_pending_locked(dev);
    if(!active && !drain)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(drain)
    {
        hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
        for(uint32_t qi = 0; qi < HS_COMMON_VIRTIO_NET_MAX_QUEUES; qi++)
        {
            hs_common_virtio_net_queue_state_t *qs = &self->qstate[qi];
            if(qs->tx_count > 0 || qs->rx_count > 0)
            {
                hs_common_virtio_error_t err = virtio_net_drain_queue_locked(self, qi);
                if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
            }
        }
        self->drain_for_suspend = 0;
        return first_err;
    }
    hs_common_virtio_error_t err = virtio_net_pending_events_apply_locked(self);
    if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_STATE)
    {
        return err;
    }
    err = virtio_net_tx_poll_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t nq = virtio_net_effective_nq_locked(self);
    for(uint32_t p = 0; p < nq; p++)
    {
        uint32_t qidx = 2u * p + 1u;
        uint32_t enabled = self->enabled_tx_mask != 0 ? self->enabled_tx_mask : 1u;
        if((enabled & (1u << p)) == 0)
        {
            continue;
        }
        if(qidx >= HS_COMMON_VIRTIO_NET_MAX_QUEUES)
        {
            break;
        }
        hs_common_virtio_net_queue_state_t *qs = &self->qstate[qidx];
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&self->base, qidx);
        if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
           qs->tx_count > 0)
        {
            err = virtio_net_tx_kick_locked(self, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
           qs->tx_count == 0)
        {
            err = hs_common_virtio_net_tx_prefetch_locked(self, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            if(qs->tx_count > 0)
            {
                err = virtio_net_tx_kick_locked(self, qidx);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
            }
        }
        else if(q != NULL && hs_common_virtio_queue_is_ready_locked(q) &&
                qs->tx_count < HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE)
        {
            err = hs_common_virtio_net_tx_prefetch_locked(self, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            err = virtio_net_tx_kick_locked(self, qidx);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    err = virtio_net_rx_process_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_net_coal_process_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    self->rx_poll_wanted = 0;
    return HS_COMMON_VIRTIO_OK;
}

