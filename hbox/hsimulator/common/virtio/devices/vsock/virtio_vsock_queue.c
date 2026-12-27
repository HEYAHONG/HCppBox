/***************************************************************
 * Name:      virtio_vsock_queue.c
 * Purpose:   实现virtio-vsock队列、协议数据路径与复位挂起
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_vsock_internal.h"
#include <string.h>

#define VIRTIO_VSOCK_LOOP_LIMIT 16u

static uint32_t hs_common_virtio_vsock_gen_bump(uint32_t gen)
{
    gen++;
    if(gen == 0)
    {
        gen = 1;
    }
    return gen;
}

static void hs_common_virtio_vsock_rx_remove_front(hs_common_virtio_vsock_t *dev, uint32_t count)
{
    if(count > dev->rx_count)
    {
        count = dev->rx_count;
    }
    for(uint32_t i = 0; i + count < dev->rx_count; i++)
    {
        dev->rx_pool[i] = dev->rx_pool[i + count];
    }
    dev->rx_count -= count;
    for(uint32_t i = dev->rx_count; i < HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE; i++)
    {
        memset(&dev->rx_pool[i], 0, sizeof(dev->rx_pool[i]));
    }
}

static void hs_common_virtio_vsock_event_remove_front(hs_common_virtio_vsock_t *dev, uint32_t count)
{
    if(count > dev->event_count)
    {
        count = dev->event_count;
    }
    for(uint32_t i = 0; i + count < dev->event_count; i++)
    {
        dev->event_pool[i] = dev->event_pool[i + count];
    }
    dev->event_count -= count;
    for(uint32_t i = dev->event_count; i < HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE; i++)
    {
        memset(&dev->event_pool[i], 0, sizeof(dev->event_pool[i]));
    }
}

void virtio_vsock_rx_prefetch_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return;
    }
    while(dev->rx_count < HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            break;
        }
        if(chain.writable_len < HS_COMMON_VIRTIO_VSOCK_HDR_SIZE)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            (void)hs_common_virtio_queue_complete_locked(q, &c, &notified);
            continue;
        }
        dev->rx_pool[dev->rx_count] = chain;
        dev->rx_count++;
    }
}

void virtio_vsock_event_prefetch_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return;
    }
    while(dev->event_count < HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            break;
        }
        if(chain.writable_len < 4u)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            (void)hs_common_virtio_queue_complete_locked(q, &c, &notified);
            continue;
        }
        dev->event_pool[dev->event_count] = chain;
        dev->event_count++;
    }
}

static hs_common_virtio_error_t hs_common_virtio_vsock_tx_malformed_complete_locked(
        hs_common_virtio_vsock_t *dev, hs_common_virtio_queue_t *q,
        const hs_common_virtio_chain_t *chain)
{
    (void)dev;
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

hs_common_virtio_error_t virtio_vsock_tx_prefetch_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(dev->tx_count < HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE)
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
        bool valid = false;
        if(chain.readable_len >= HS_COMMON_VIRTIO_VSOCK_HDR_SIZE)
        {
            uint8_t hdr[HS_COMMON_VIRTIO_VSOCK_HDR_SIZE];
            if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, hdr,
                    sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            uint32_t len = hs_common_virtio_decode_u32(hdr + 24, false);
            if((uint64_t)len + HS_COMMON_VIRTIO_VSOCK_HDR_SIZE <= chain.readable_len)
            {
                valid = true;
            }
        }
        if(!valid)
        {
            err = hs_common_virtio_vsock_tx_malformed_complete_locked(dev, q, &chain);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        hs_common_virtio_vsock_tx_slot_t *slot = &dev->tx_pool[dev->tx_tail];
        memset(slot, 0, sizeof(*slot));
        slot->chain = chain;
        slot->dev = dev;
        slot->state = VIRTIO_VSOCK_TX_SLOT_NEW;
        dev->tx_tail = (dev->tx_tail + 1u) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
        dev->tx_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_tx_complete_head_locked(
        hs_common_virtio_vsock_t *dev)
{
    if(dev->tx_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_vsock_tx_slot_t *slot = &dev->tx_pool[dev->tx_head];
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = 0;
    c.has_write = 0;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t gen = slot->generation;
    memset(slot, 0, sizeof(*slot));
    slot->generation = gen;
    slot->state = VIRTIO_VSOCK_TX_SLOT_IDLE;
    dev->tx_head = (dev->tx_head + 1u) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
    dev->tx_count--;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_cancel_conn_slots_locked(
        hs_common_virtio_vsock_t *dev, uint32_t conn_slot, uint32_t conn_gen)
{
    for(uint32_t off = 0; off < dev->tx_count; off++)
    {
        uint32_t idx = (dev->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
        hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[idx];
        if(s->conn_slot != conn_slot || s->conn_generation != conn_gen)
        {
            continue;
        }
        if((s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
            s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX) && s->token != 0)
        {
            if(dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev, s->token, s);
            }
        }
        s->token = 0;
        s->generation = 0;
        s->canceled = 1;
        s->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_vsock_push_rst_from_slot_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_tx_slot_t *slot)
{
    return virtio_vsock_ctrl_out_push_rst_snapshot_locked(dev,
            slot->dst_cid, slot->src_cid, slot->dst_port, slot->src_port,
            slot->type, 0);
}

static bool hs_common_virtio_vsock_conn_slot_valid_locked(hs_common_virtio_vsock_t *dev,
        uint32_t conn_slot, uint32_t conn_gen)
{
    return dev != NULL && conn_slot < dev->max_conns &&
           conn_slot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
           dev->conns[conn_slot].state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE &&
           dev->conns[conn_slot].generation == conn_gen;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_process_request_result_locked(
        hs_common_virtio_vsock_t *dev, hs_common_virtio_vsock_tx_slot_t *slot)
{
    if(!hs_common_virtio_vsock_conn_slot_valid_locked(dev, slot->conn_slot,
            slot->conn_generation))
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_vsock_conn_t *c = &dev->conns[slot->conn_slot];
    if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(slot->req_status == 0u)
    {
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        c->state = HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED;
        c->backend_id = slot->backend_id;
        c->connect_loop_count = 0;
        (void)virtio_vsock_ctrl_out_push_conn_locked(dev,
                (int32_t)slot->conn_slot, c, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE, 0);
        virtio_vsock_conn_notify_connected_locked(dev, c);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(!virtio_vsock_ctrl_out_can_push_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
    virtio_vsock_conn_release_locked(dev, slot->conn_slot, false);
    slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_vsock_rw_apply_accepted_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn, hs_common_virtio_vsock_tx_slot_t *slot,
        uint32_t consumed)
{
    (void)dev;
    if(consumed > slot->chunk_len)
    {
        consumed = slot->chunk_len;
    }
    if(consumed == 0)
    {
        return;
    }
    conn->dev_fwd_cnt += consumed;
    conn->credit_update_pending = 1;
    slot->payload_offset += consumed;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_process_rw_locked(
        hs_common_virtio_vsock_t *dev, hs_common_virtio_vsock_tx_slot_t *slot)
{
    if(!hs_common_virtio_vsock_conn_slot_valid_locked(dev, slot->conn_slot,
            slot->conn_generation))
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_vsock_conn_t *conn = &dev->conns[slot->conn_slot];
    if(conn->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(slot->payload_offset >= slot->len)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(slot->token == 0)
    {
        slot->token = virtio_vsock_next_token_locked(dev);
        slot->generation = hs_common_virtio_vsock_gen_bump(
                slot->generation ? slot->generation : dev->next_generation);
        dev->next_generation = slot->generation;
    }
    uint32_t remain = slot->len - slot->payload_offset;
    uint32_t chunk = remain > HS_COMMON_VIRTIO_VSOCK_TX_CHUNK ?
            HS_COMMON_VIRTIO_VSOCK_TX_CHUNK : remain;
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem,
            HS_COMMON_VIRTIO_VSOCK_HDR_SIZE + (uint64_t)slot->payload_offset,
            dev->tx_chunk, chunk, NULL) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    slot->chunk_len = chunk;
    slot->tx_consumed = 0;
    uint32_t flags = (conn->type == HS_COMMON_VIRTIO_VSOCK_TYPE_SEQPACKET &&
                      slot->payload_offset + chunk >= slot->len) ?
                     (slot->flags & 3u) : 0u;
    hs_common_virtio_vsock_res_t res = HS_COMMON_VIRTIO_VSOCK_RES_DROPPED;
    if(dev->backend_copy.tx_data != NULL)
    {
        res = dev->backend_copy.tx_data(dev, conn->backend_id,
                dev->tx_chunk, chunk, flags, slot->token, slot, &slot->tx_consumed);
    }
    if(res == HS_COMMON_VIRTIO_VSOCK_RES_PENDING)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_WAIT_TX;
        return HS_COMMON_VIRTIO_OK;
    }
    if(res == HS_COMMON_VIRTIO_VSOCK_RES_BLOCKED)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    if(res == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED)
    {
        uint32_t consumed = chunk;
        hs_common_virtio_vsock_rw_apply_accepted_locked(dev, conn, slot, consumed);
        slot->token = 0;
        slot->state = slot->payload_offset >= slot->len ?
                VIRTIO_VSOCK_TX_SLOT_COMPLETE : VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(res == HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL)
    {
        uint32_t consumed = (uint32_t)slot->tx_consumed;
        if(consumed == 0)
        {
            slot->state = VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        if(consumed > chunk)
        {
            consumed = chunk;
        }
        hs_common_virtio_vsock_rw_apply_accepted_locked(dev, conn, slot, consumed);
        slot->token = 0;
        slot->state = slot->payload_offset >= slot->len ?
                VIRTIO_VSOCK_TX_SLOT_COMPLETE : VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->token = 0;
    slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_tx_process_new_locked(
        hs_common_virtio_vsock_t *dev, hs_common_virtio_vsock_tx_slot_t *slot)
{
    uint8_t hdr[HS_COMMON_VIRTIO_VSOCK_HDR_SIZE];
    if(slot->chain.readable_len < HS_COMMON_VIRTIO_VSOCK_HDR_SIZE)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, hdr,
            sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint64_t src_cid = hs_common_virtio_decode_u64(hdr + 0, false);
    uint64_t dst_cid = hs_common_virtio_decode_u64(hdr + 8, false);
    uint32_t src_port = hs_common_virtio_decode_u32(hdr + 16, false);
    uint32_t dst_port = hs_common_virtio_decode_u32(hdr + 20, false);
    uint32_t len = hs_common_virtio_decode_u32(hdr + 24, false);
    uint16_t type = hs_common_virtio_decode_u16(hdr + 28, false);
    uint16_t op = hs_common_virtio_decode_u16(hdr + 30, false);
    uint32_t flags = hs_common_virtio_decode_u32(hdr + 32, false);
    uint32_t buf_alloc = hs_common_virtio_decode_u32(hdr + 36, false);
    uint32_t fwd_cnt = hs_common_virtio_decode_u32(hdr + 40, false);
    if(len > 0xffffffffu ||
       (uint64_t)len + HS_COMMON_VIRTIO_VSOCK_HDR_SIZE > slot->chain.readable_len)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->src_cid = src_cid;
    slot->dst_cid = dst_cid;
    slot->src_port = src_port;
    slot->dst_port = dst_port;
    slot->type = type;
    slot->op = op;
    slot->len = len;
    slot->flags = flags;
    slot->buf_alloc = buf_alloc;
    slot->fwd_cnt = fwd_cnt;
    bool type_stream = type == HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM;
    bool type_seq = type == HS_COMMON_VIRTIO_VSOCK_TYPE_SEQPACKET;
    bool type_ok = (type_stream && virtio_vsock_stream_enabled_locked(dev)) ||
                   (type_seq && virtio_vsock_seqpacket_enabled_locked(dev));
    if(!type_ok)
    {
        if(op == HS_COMMON_VIRTIO_VSOCK_OP_RST)
        {
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(src_cid != dev->guest_cid || (dst_cid >> 32) != 0)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == 0 || op > HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST)
    {
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op != HS_COMMON_VIRTIO_VSOCK_OP_RW && len != 0)
    {
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_REQUEST)
    {
        if(virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                type, NULL) != NULL || !virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            if(!virtio_vsock_ctrl_out_can_push_locked(dev))
            {
                return HS_COMMON_VIRTIO_ERR_FULL;
            }
            (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        uint32_t cslot = virtio_vsock_conn_alloc_locked(dev);
        if(cslot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
        {
            (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        hs_common_virtio_vsock_conn_t *c = &dev->conns[cslot];
        c->state = HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING;
        c->remote_cid = dst_cid;
        c->remote_port = dst_port;
        c->guest_port = src_port;
        c->type = type;
        c->guest_buf_alloc = buf_alloc;
        c->guest_fwd_cnt = fwd_cnt;
        slot->conn_slot = cslot;
        slot->conn_generation = c->generation;
        slot->backend_id = 0;
        slot->token = virtio_vsock_next_token_locked(dev);
        slot->generation = hs_common_virtio_vsock_gen_bump(dev->next_generation);
        dev->next_generation = slot->generation;
        hs_common_virtio_vsock_connect_req_t req;
        memset(&req, 0, sizeof(req));
        req.src_cid = src_cid;
        req.dst_cid = dst_cid;
        req.src_port = src_port;
        req.dst_port = dst_port;
        req.type = type;
        hs_common_virtio_vsock_res_t res = HS_COMMON_VIRTIO_VSOCK_RES_REJECTED;
        if(dev->backend_copy.request_connect != NULL)
        {
            res = dev->backend_copy.request_connect(dev, &req,
                    slot->token, slot, &slot->backend_id);
        }
        if(res == HS_COMMON_VIRTIO_VSOCK_RES_PENDING)
        {
            slot->state = VIRTIO_VSOCK_TX_SLOT_WAIT_REQ;
            return HS_COMMON_VIRTIO_OK;
        }
        if(res == HS_COMMON_VIRTIO_VSOCK_RES_BLOCKED)
        {
            virtio_vsock_conn_release_locked(dev, cslot, false);
            slot->token = 0;
            slot->generation = 0;
            slot->state = VIRTIO_VSOCK_TX_SLOT_NEW;
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        slot->req_status = res == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED ? 0u : 1u;
        slot->token = 0;
        slot->generation = 0;
        slot->state = VIRTIO_VSOCK_TX_SLOT_REQ_RESULT;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c != NULL && c->state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING)
        {
            c->guest_buf_alloc = buf_alloc;
            c->guest_fwd_cnt = fwd_cnt;
            c->state = HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED;
            c->connect_loop_count = 0;
            virtio_vsock_conn_notify_connected_locked(dev, c);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_RST)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c != NULL)
        {
            uint32_t cg = c->generation;
            if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING)
            {
                for(uint32_t off = 0; off < dev->tx_count; off++)
                {
                    uint32_t idx = (dev->tx_head + off) %
                            HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
                    hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[idx];
                    if(s != slot && s->conn_slot == (uint32_t)cslot &&
                       s->conn_generation == cg &&
                       (s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
                        s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX ||
                        s->state == VIRTIO_VSOCK_TX_SLOT_REQ_RESULT))
                    {
                        if(s->token != 0 && dev->backend_copy.cancel != NULL)
                        {
                            dev->backend_copy.cancel(dev,
                                    s->token, s);
                        }
                        s->token = 0;
                        s->generation = 0;
                        s->canceled = 1;
                        s->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
                    }
                }
                virtio_vsock_conn_notify_peer_rst_locked(dev, c);
                virtio_vsock_conn_release_locked(dev, (uint32_t)cslot, false);
            }
            else
            {
                (void)hs_common_virtio_vsock_cancel_conn_slots_locked(dev, (uint32_t)cslot, cg);
                virtio_vsock_conn_notify_peer_rst_locked(dev, c);
                virtio_vsock_conn_release_locked(dev, (uint32_t)cslot, false);
            }
        }
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c != NULL)
        {
            if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED ||
               c->state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING)
            {
                uint32_t fl = flags & 3u;
                c->guest_shutdown_flags |= fl;
                if(dev->backend_copy.shutdown != NULL)
                {
                    dev->backend_copy.shutdown(dev, c->backend_id, fl);
                }
                if(c->guest_shutdown_flags == 3u)
                {
                    virtio_vsock_conn_queue_rst_locked(dev, (uint32_t)cslot);
                }
                else if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
                {
                    c->state = HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING;
                    c->closing_start_us = dev->backend_copy.time_us != NULL ?
                            dev->backend_copy.time_us(dev) : 0;
                    c->closing_start_valid = 1;
                    c->closing_loop_count = 0;
                }
            }
            else if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING ||
                    c->state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING)
            {
                virtio_vsock_conn_queue_rst_locked(dev, (uint32_t)cslot);
            }
        }
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_RW)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c == NULL)
        {
            if(!virtio_vsock_ctrl_out_can_push_locked(dev))
            {
                return HS_COMMON_VIRTIO_ERR_FULL;
            }
            (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING ||
           c->state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED)
        {
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
        {
            if(!virtio_vsock_ctrl_out_can_push_locked(dev))
            {
                return HS_COMMON_VIRTIO_ERR_FULL;
            }
            (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        c->guest_buf_alloc = buf_alloc;
        c->guest_fwd_cnt = fwd_cnt;
        c->credit_waiting = 0;
        c->credit_request_pending = 0;
        virtio_vsock_conn_notify_credit_changed_locked(dev, c, buf_alloc, fwd_cnt);
        if(type == HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM)
        {
            uint32_t diff = (uint32_t)(c->guest_tx_cnt - c->dev_fwd_cnt);
            if(diff > c->dev_buf_alloc ||
               (uint64_t)diff + (uint64_t)len > (uint64_t)c->dev_buf_alloc)
            {
                virtio_vsock_conn_queue_rst_locked(dev, (uint32_t)cslot);
                slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
                return HS_COMMON_VIRTIO_OK;
            }
        }
        c->guest_tx_cnt += len;
        slot->conn_slot = (uint32_t)cslot;
        slot->conn_generation = c->generation;
        slot->payload_offset = 0;
        slot->chunk_len = 0;
        if(len == 0)
        {
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        slot->state = VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c != NULL && c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
        {
            c->guest_buf_alloc = buf_alloc;
            c->guest_fwd_cnt = fwd_cnt;
            c->credit_waiting = 0;
            c->credit_request_pending = 0;
            virtio_vsock_conn_notify_credit_changed_locked(dev, c, buf_alloc, fwd_cnt);
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    if(op == HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST)
    {
        int32_t cslot = -1;
        hs_common_virtio_vsock_conn_t *c =
                virtio_vsock_conn_find_tuple_locked(dev, dst_cid, dst_port, src_port,
                        type, &cslot);
        if(c != NULL && c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
        {
            c->credit_update_pending = 1;
            slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            return HS_COMMON_VIRTIO_OK;
        }
        if(!virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
        (void)hs_common_virtio_vsock_push_rst_from_slot_locked(dev, slot);
        slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_tx_kick_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t guard = 0;
    while(dev->tx_count > 0 && guard++ < 64u)
    {
        hs_common_virtio_vsock_tx_slot_t *slot = &dev->tx_pool[dev->tx_head];
        if(slot->canceled || slot->state == VIRTIO_VSOCK_TX_SLOT_COMPLETE ||
           slot->state == VIRTIO_VSOCK_TX_SLOT_IDLE)
        {
            slot->canceled = 0;
            hs_common_virtio_error_t err = hs_common_virtio_vsock_tx_complete_head_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(slot->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
           slot->state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX)
        {
            break;
        }
        hs_common_virtio_error_t err = HS_COMMON_VIRTIO_OK;
        if(slot->state == VIRTIO_VSOCK_TX_SLOT_REQ_RESULT)
        {
            err = hs_common_virtio_vsock_process_request_result_locked(dev, slot);
        }
        else if(slot->state == VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE)
        {
            err = hs_common_virtio_vsock_process_rw_locked(dev, slot);
        }
        else if(slot->state == VIRTIO_VSOCK_TX_SLOT_NEW)
        {
            err = hs_common_virtio_vsock_tx_process_new_locked(dev, slot);
        }
        else
        {
            break;
        }
        if(err == HS_COMMON_VIRTIO_ERR_FULL)
        {
            /* 控制队列/后端阻塞，暂停推进 */
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(slot->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
           slot->state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX ||
           slot->state == VIRTIO_VSOCK_TX_SLOT_NEW)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_poll_completions_locked(
        hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL || dev->backend_copy.poll_completion == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t guard = 0;
    while(guard++ < 64u)
    {
        hs_common_virtio_vsock_completion_t comp;
        memset(&comp, 0, sizeof(comp));
        if(!dev->backend_copy.poll_completion(dev, &comp))
        {
            break;
        }
        hs_common_virtio_vsock_tx_slot_t *slot = NULL;
        for(uint32_t off = 0; off < dev->tx_count; off++)
        {
            uint32_t idx = (dev->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
            hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[idx];
            if((s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
                s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX) &&
               s->token != 0 && s->token == comp.token && comp.ctx == (void *)s)
            {
                slot = s;
                break;
            }
        }
        if(slot == NULL)
        {
            continue;
        }
        if(slot->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ)
        {
            if(comp.op != 1u)
            {
                continue;
            }
            slot->req_status = comp.status == 0u ? 0u : 1u;
            slot->token = 0;
            slot->state = VIRTIO_VSOCK_TX_SLOT_REQ_RESULT;
        }
        else
        {
            if(comp.op != 2u)
            {
                continue;
            }
            slot->token = 0;
            if(!hs_common_virtio_vsock_conn_slot_valid_locked(dev, slot->conn_slot,
                    slot->conn_generation))
            {
                slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
                continue;
            }
            hs_common_virtio_vsock_conn_t *conn = &dev->conns[slot->conn_slot];
            if(conn->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
            {
                slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
                continue;
            }
            uint32_t status = comp.status;
            uint32_t consumed = comp.consumed;
            if(consumed > slot->chunk_len)
            {
                consumed = slot->chunk_len;
            }
            if(status == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED ||
               status == HS_COMMON_VIRTIO_VSOCK_RES_PARTIAL)
            {
                if(status == HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED && consumed == 0)
                {
                    consumed = slot->chunk_len;
                }
                if(consumed == 0)
                {
                    slot->state = VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
                    continue;
                }
                hs_common_virtio_vsock_rw_apply_accepted_locked(dev, conn, slot, consumed);
                slot->state = slot->payload_offset >= slot->len ?
                        VIRTIO_VSOCK_TX_SLOT_COMPLETE :
                        VIRTIO_VSOCK_TX_SLOT_RW_ACTIVE;
            }
            else
            {
                slot->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_vsock_peer_free(const hs_common_virtio_vsock_conn_t *c)
{
    uint32_t diff = (uint32_t)(c->dev_tx_cnt - c->guest_fwd_cnt);
    if(diff > c->guest_buf_alloc)
    {
        return 0;
    }
    return (uint32_t)(c->guest_buf_alloc - diff);
}

static hs_common_virtio_error_t hs_common_virtio_vsock_backend_close_locked(
        hs_common_virtio_vsock_t *dev, uint32_t cslot)
{
    hs_common_virtio_vsock_conn_t *c = &dev->conns[cslot];
    if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!c->closed_notified)
    {
        c->closed_notified = 1;
        if(dev->backend_copy.closed != NULL)
        {
            dev->backend_copy.closed(dev, c->backend_id);
        }
    }
    c->dev_shutdown_flags |= 3u;
    c->state = HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING;
    c->closing_start_us = dev->backend_copy.time_us != NULL ?
            dev->backend_copy.time_us(dev) : 0;
    c->closing_start_valid = 1;
    c->closing_loop_count = 0;
    if(c->guest_shutdown_flags == 3u)
    {
        virtio_vsock_conn_queue_rst_locked(dev, cslot);
        return HS_COMMON_VIRTIO_OK;
    }
    bool pushed = false;
    if(virtio_vsock_ctrl_out_can_push_locked(dev))
    {
        pushed = virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)cslot, c,
                HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN, c->dev_shutdown_flags & 3u);
    }
    c->shutdown_pending = pushed ? 0u : 1u;
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_vsock_host_data_eligible_locked(
        hs_common_virtio_vsock_t *dev)
{
    for(uint32_t cslot = 0; cslot < dev->max_conns &&
            cslot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; cslot++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[cslot];
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
        {
            continue;
        }
        if((c->guest_shutdown_flags & 1u) != 0)
        {
            continue;
        }
        if(c->type == HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM &&
           hs_common_virtio_vsock_peer_free(c) == 0)
        {
            continue;
        }
        return true;
    }
    return false;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_complete_rx_zero_locked(
        hs_common_virtio_vsock_t *dev, hs_common_virtio_queue_t *q)
{
    hs_common_virtio_chain_t *chain = &dev->rx_pool[0];
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = 0;
    c.has_write = 0;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_vsock_rx_remove_front(dev, 1);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_send_host_data_locked(
        hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL || dev->backend_copy.rx_poll == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t fair = 0;
    bool progress = true;
    while(progress && fair++ < VIRTIO_VSOCK_LOOP_LIMIT)
    {
        progress = false;
        if(dev->rx_count > 0 &&
           dev->rx_pool[0].writable_len <= HS_COMMON_VIRTIO_VSOCK_HDR_SIZE &&
           hs_common_virtio_vsock_host_data_eligible_locked(dev))
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_vsock_complete_rx_zero_locked(dev, q);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            progress = true;
            continue;
        }
        for(uint32_t cslot = 0; cslot < dev->max_conns &&
                cslot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; cslot++)
        {
            hs_common_virtio_vsock_conn_t *c = &dev->conns[cslot];
            if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
            {
                continue;
            }
            if((c->guest_shutdown_flags & 1u) != 0 || dev->rx_count == 0)
            {
                continue;
            }
            uint64_t slot_cap = dev->rx_pool[0].writable_len;
            if(slot_cap <= HS_COMMON_VIRTIO_VSOCK_HDR_SIZE)
            {
                continue;
            }
            uint32_t cap = (uint32_t)(slot_cap - HS_COMMON_VIRTIO_VSOCK_HDR_SIZE);
            uint32_t limit = cap;
            if(c->type == HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM)
            {
                uint32_t pf = hs_common_virtio_vsock_peer_free(c);
                if(pf == 0)
                {
                    if(!c->credit_waiting)
                    {
                        c->credit_waiting = 1;
                        c->credit_request_pending = 1;
                    }
                    continue;
                }
                limit = pf < limit ? pf : limit;
            }
            if(limit == 0)
            {
                continue;
            }
            const uint8_t *data = NULL;
            size_t len = 0;
            uint32_t bflags = 0;
            int r = dev->backend_copy.rx_poll(dev, c->backend_id,
                    &data, &len, &bflags);
            if(r == 0)
            {
                continue;
            }
            if(r < 0)
            {
                (void)hs_common_virtio_vsock_backend_close_locked(dev, cslot);
                continue;
            }
            if(data == NULL || len == 0)
            {
                if(dev->backend_copy.rx_consume != NULL)
                {
                    dev->backend_copy.rx_consume(dev, c->backend_id, 0);
                }
                continue;
            }
            uint32_t chunk = len < limit ? (uint32_t)len : limit;
            uint32_t send_flags = 0;
            if(c->type == HS_COMMON_VIRTIO_VSOCK_TYPE_SEQPACKET)
            {
                uint16_t pending = c->pending_rx_flags;
                if((size_t)chunk == len)
                {
                    send_flags = (uint32_t)((pending | (uint16_t)(bflags & 3u)) & 3u);
                    c->pending_rx_flags = 0;
                }
                else
                {
                    c->pending_rx_flags = (uint16_t)((pending | (uint16_t)(bflags & 3u)) & 3u);
                }
            }
            uint8_t hdr[HS_COMMON_VIRTIO_VSOCK_HDR_SIZE];
            memset(hdr, 0, sizeof(hdr));
            hs_common_virtio_encode_u64(hdr + 0, c->remote_cid, false);
            hs_common_virtio_encode_u64(hdr + 8, dev->guest_cid, false);
            hs_common_virtio_encode_u32(hdr + 16, c->remote_port, false);
            hs_common_virtio_encode_u32(hdr + 20, c->guest_port, false);
            hs_common_virtio_encode_u32(hdr + 24, chunk, false);
            hs_common_virtio_encode_u16(hdr + 28, c->type, false);
            hs_common_virtio_encode_u16(hdr + 30, HS_COMMON_VIRTIO_VSOCK_OP_RW, false);
            hs_common_virtio_encode_u32(hdr + 32, send_flags, false);
            hs_common_virtio_encode_u32(hdr + 36, c->dev_buf_alloc, false);
            hs_common_virtio_encode_u32(hdr + 40, c->dev_fwd_cnt, false);
            hs_common_virtio_chain_t *chain = &dev->rx_pool[0];
            if(hs_common_virtio_chain_write(chain, &dev->base.mem, 0, hdr,
                    sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK ||
               hs_common_virtio_chain_write(chain, &dev->base.mem,
                    HS_COMMON_VIRTIO_VSOCK_HDR_SIZE, data, chunk, NULL) !=
                    HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            hs_common_virtio_completion_t comp;
            memset(&comp, 0, sizeof(comp));
            comp.id = chain->id;
            comp.ndescs = chain->ndescs;
            comp.seq = chain->seq;
            comp.len = HS_COMMON_VIRTIO_VSOCK_HDR_SIZE + chunk;
            comp.has_write = 1;
            bool notified = false;
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_complete_locked(q, &comp, &notified);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            hs_common_virtio_vsock_rx_remove_front(dev, 1);
            c->dev_tx_cnt += chunk;
            if(dev->backend_copy.rx_consume != NULL)
            {
                dev->backend_copy.rx_consume(dev, c->backend_id, chunk);
            }
            progress = true;
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_send_event_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->transport_reset_pending || dev->event_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t *chain = &dev->event_pool[0];
    uint8_t idbuf[4];
    hs_common_virtio_encode_u32(idbuf, HS_COMMON_VIRTIO_VSOCK_EVENT_TRANSPORT_RESET,
            false);
    if(hs_common_virtio_chain_write(chain, &dev->base.mem, 0, idbuf, 4, NULL) !=
       HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = 4;
    c.has_write = 1;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_vsock_event_remove_front(dev, 1);
    dev->transport_reset_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_vsock_timeouts_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    bool has_time = dev->backend_copy.time_us != NULL;
    uint64_t now = has_time ? dev->backend_copy.time_us(dev) : 0;
    for(uint32_t i = 0; i < dev->max_conns &&
            i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING)
        {
            bool timeout = false;
            if(has_time)
            {
                timeout = now >= c->connect_start_us &&
                        (now - c->connect_start_us) >=
                                HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US;
            }
            else
            {
                c->connect_loop_count++;
                timeout = c->connect_loop_count >=
                        HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS;
            }
            if(timeout)
            {
                virtio_vsock_conn_queue_rst_locked(dev, i);
            }
        }
        else if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING)
        {
            bool timeout = false;
            if(has_time)
            {
                if(!c->closing_start_valid)
                {
                    c->closing_start_us = now;
                    c->closing_start_valid = 1;
                }
                timeout = now >= c->closing_start_us &&
                        (now - c->closing_start_us) >=
                                HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US;
            }
            else
            {
                c->closing_loop_count++;
                timeout = c->closing_loop_count >=
                        HS_COMMON_VIRTIO_VSOCK_NO_CLOCK_TIMEOUT_LOOPS;
            }
            if(timeout)
            {
                virtio_vsock_conn_queue_rst_locked(dev, i);
            }
        }
    }
}

static hs_common_virtio_error_t hs_common_virtio_vsock_enqueue_pending_ctrl_locked(
        hs_common_virtio_vsock_t *dev)
{
    for(uint32_t i = 0; i < dev->max_conns &&
            i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE ||
           !virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            continue;
        }
        if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED && c->rst_pending)
        {
            virtio_vsock_conn_queue_rst_locked(dev, i);
        }
        else if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING &&
                c->shutdown_pending)
        {
            if(virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)i, c,
                    HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN, c->dev_shutdown_flags & 3u))
            {
                c->shutdown_pending = 0;
            }
        }
        else if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED &&
                c->credit_update_pending)
        {
            if(virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)i, c,
                    HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_UPDATE, 0))
            {
                c->credit_update_pending = 0;
            }
        }
        else if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED &&
                c->credit_request_pending)
        {
            if(virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)i, c,
                    HS_COMMON_VIRTIO_VSOCK_OP_CREDIT_REQUEST, 0))
            {
                c->credit_request_pending = 0;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_vsock_drain_queue_locked(
        hs_common_virtio_vsock_t *dev, uint32_t qidx)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    if(qidx == 1u)
    {
        while(dev->tx_count > 0)
        {
            hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[dev->tx_head];
            uint32_t slot_state = s->state;
            uint32_t conn_slot = s->conn_slot;
            uint32_t conn_gen = s->conn_generation;
            bool release_req_conn = false;
            if((slot_state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
                slot_state == VIRTIO_VSOCK_TX_SLOT_WAIT_TX ||
                slot_state == VIRTIO_VSOCK_TX_SLOT_REQ_RESULT) &&
               conn_slot < dev->max_conns &&
               conn_slot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
               dev->conns[conn_slot].state ==
                       HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING &&
               dev->conns[conn_slot].generation == conn_gen)
            {
                release_req_conn = true;
            }
            if(s->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev, s->token, s);
            }
            if(s->token != 0 || s->generation != 0)
            {
                uint32_t ng = s->generation;
                ng++;
                if(ng == 0) ng = 1;
                s->generation = ng;
                dev->next_generation = ng;
            }
            s->token = 0;
            s->canceled = 1;
            if(release_req_conn)
            {
                virtio_vsock_conn_release_locked(dev, conn_slot, false);
            }
            if(q != NULL)
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = s->chain.id;
                c.ndescs = s->chain.ndescs;
                c.seq = s->chain.seq;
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
            uint32_t gen = s->generation;
            memset(s, 0, sizeof(*s));
            s->generation = gen;
            s->state = VIRTIO_VSOCK_TX_SLOT_IDLE;
            dev->tx_head = (dev->tx_head + 1u) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
            dev->tx_count--;
        }
        dev->tx_head = 0;
        dev->tx_tail = 0;
    }
    else if(qidx == 0u)
    {
        for(uint32_t i = 0; i < dev->rx_count; i++)
        {
            if(q != NULL)
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = dev->rx_pool[i].id;
                c.ndescs = dev->rx_pool[i].ndescs;
                c.seq = dev->rx_pool[i].seq;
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
        }
        memset(dev->rx_pool, 0, sizeof(dev->rx_pool));
        dev->rx_count = 0;
    }
    else if(qidx == 2u)
    {
        for(uint32_t i = 0; i < dev->event_count; i++)
        {
            if(q != NULL)
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = dev->event_pool[i].id;
                c.ndescs = dev->event_pool[i].ndescs;
                c.seq = dev->event_pool[i].seq;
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
        }
        memset(dev->event_pool, 0, sizeof(dev->event_pool));
        dev->event_count = 0;
    }
    return first_err;
}

hs_common_virtio_error_t virtio_vsock_drain_all_locked(hs_common_virtio_vsock_t *dev)
{
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    for(uint32_t qidx = 0; qidx < 3u; qidx++)
    {
        hs_common_virtio_error_t err = hs_common_virtio_vsock_drain_queue_locked(dev, qidx);
        if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
        {
            first_err = err;
        }
    }
    dev->drain_for_suspend = 0;
    return first_err;
}

hs_common_virtio_error_t virtio_vsock_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL || queue_index > 2u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        virtio_vsock_rx_prefetch_locked(self);
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1u)
    {
        hs_common_virtio_error_t err = virtio_vsock_tx_prefetch_locked(self);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return virtio_vsock_tx_kick_locked(self);
    }
    virtio_vsock_event_prefetch_locked(self);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL || queue_index > 2u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        memset(self->rx_pool, 0, sizeof(self->rx_pool));
        self->rx_count = 0;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
        {
            self->conns[i].pend_rx_event = 0;
            self->conns[i].rx_pending = 0;
        }
    }
    else if(queue_index == 1u)
    {
        for(uint32_t off = 0; off < self->tx_count; off++)
        {
            uint32_t idx = (self->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
            hs_common_virtio_vsock_tx_slot_t *s = &self->tx_pool[idx];
            if(s->token != 0 && self->backend_copy.cancel != NULL)
            {
                self->backend_copy.cancel(self, s->token, s);
            }
            if(s->token != 0 || s->generation != 0)
            {
                self->next_generation++;
                if(self->next_generation == 0) self->next_generation = 1;
            }
            s->token = 0;
            s->generation = 0;
            if((s->state == VIRTIO_VSOCK_TX_SLOT_WAIT_REQ ||
                s->state == VIRTIO_VSOCK_TX_SLOT_REQ_RESULT) &&
               s->conn_slot < self->max_conns &&
               s->conn_slot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
               self->conns[s->conn_slot].state ==
                       HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING &&
               self->conns[s->conn_slot].generation == s->conn_generation)
            {
                virtio_vsock_conn_release_locked(self, s->conn_slot, false);
            }
        }
        memset(self->tx_pool, 0, sizeof(self->tx_pool));
        self->tx_head = 0;
        self->tx_tail = 0;
        self->tx_count = 0;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
        {
            self->conns[i].pend_tx_writable_event = 0;
            self->conns[i].tx_writable = 0;
        }
    }
    else
    {
        memset(self->event_pool, 0, sizeof(self->event_pool));
        self->event_count = 0;
        self->transport_reset_pending = 0;
        self->pending_transport_reset_valid = 0;
    }
    for(uint32_t i = 0; i < self->max_conns &&
            i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        self->conns[i].connect_loop_count = 0;
        self->conns[i].closing_loop_count = 0;
    }
    if(self->backend_copy.queue_reset != NULL)
    {
        self->backend_copy.queue_reset(self, (uint16_t)queue_index);
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_vsock_reset_state_locked(hs_common_virtio_vsock_t *dev, bool full_reset)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t off = 0; off < dev->tx_count; off++)
    {
        uint32_t idx = (dev->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
        hs_common_virtio_vsock_tx_slot_t *s = &dev->tx_pool[idx];
        if(s->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev, s->token, s);
        }
        s->token = 0;
    }
    for(uint32_t i = 0; i < dev->max_conns &&
            i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
        {
            if(!c->peer_rst_notified && dev->backend_copy.peer_rst != NULL)
            {
                dev->backend_copy.peer_rst(dev, c->backend_id);
            }
        }
    }
    memset(dev->conns, 0, sizeof(dev->conns));
    memset(dev->ctrl_out, 0, sizeof(dev->ctrl_out));
    dev->ctrl_head = 0;
    dev->ctrl_count = 0;
    memset(dev->rx_pool, 0, sizeof(dev->rx_pool));
    dev->rx_count = 0;
    memset(dev->event_pool, 0, sizeof(dev->event_pool));
    dev->event_count = 0;
    memset(dev->tx_pool, 0, sizeof(dev->tx_pool));
    dev->tx_head = 0;
    dev->tx_tail = 0;
    dev->tx_count = 0;
    dev->transport_reset_pending = 0;
    dev->pending_cid_set_valid = 0;
    dev->pending_cid_set_value = 0;
    dev->pending_transport_reset_valid = 0;
    dev->pending_transport_reset_cid = 0;
    dev->drain_for_suspend = 0;
    dev->suspend_failed = 0;
    if(full_reset && dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev);
    }
}

void virtio_vsock_reset_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL)
    {
        return;
    }
    virtio_vsock_reset_state_locked(self, true);
}

hs_common_virtio_suspend_result_t virtio_vsock_suspend_ready_cb(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL || self->suspend_failed)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(suspend)
    {
        self->drain_for_suspend = 1;
        if(self->tx_count > 0 || self->rx_count > 0 || self->event_count > 0)
        {
            return HS_COMMON_VIRTIO_SUSPEND_PENDING;
        }
        return HS_COMMON_VIRTIO_SUSPEND_READY;
    }
    self->drain_for_suspend = 0;
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

hs_common_virtio_error_t virtio_vsock_loop_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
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
        return virtio_vsock_drain_all_locked(self);
    }
    hs_common_virtio_error_t err = virtio_vsock_pending_events_apply_locked(self);
    if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_STATE)
    {
        return err;
    }
    err = virtio_vsock_poll_completions_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_vsock_rx_prefetch_locked(self);
    virtio_vsock_event_prefetch_locked(self);
    err = virtio_vsock_tx_prefetch_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_vsock_tx_kick_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_vsock_timeouts_locked(self);
    (void)hs_common_virtio_vsock_enqueue_pending_ctrl_locked(self);
    hs_common_virtio_queue_t *qrx =
            hs_common_virtio_device_queue_get_locked(&self->base, 0u);
    if(qrx != NULL && hs_common_virtio_queue_is_ready_locked(qrx))
    {
        err = virtio_vsock_send_ctrl_out_locked(self, qrx);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    err = virtio_vsock_tx_kick_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    (void)hs_common_virtio_vsock_enqueue_pending_ctrl_locked(self);
    if(qrx != NULL && hs_common_virtio_queue_is_ready_locked(qrx))
    {
        err = virtio_vsock_send_ctrl_out_locked(self, qrx);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    err = virtio_vsock_send_event_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_vsock_send_host_data_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}
