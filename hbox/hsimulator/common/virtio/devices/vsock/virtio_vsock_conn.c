/***************************************************************
 * Name:      virtio_vsock_conn.c
 * Purpose:   实现virtio-vsock连接、控制出站队列与事件API
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_vsock_internal.h"
#include <string.h>

static uint32_t virtio_vsock_conn_gen_bump(uint32_t gen)
{
    gen++;
    if(gen == 0)
    {
        gen = 1;
    }
    return gen;
}

hs_common_virtio_vsock_conn_t *virtio_vsock_conn_find_tuple_locked(
        hs_common_virtio_vsock_t *dev, uint64_t remote_cid, uint32_t remote_port,
        uint32_t guest_port, uint16_t type, int32_t *slot_out)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_conns && i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE &&
           c->remote_cid == remote_cid && c->remote_port == remote_port &&
           c->guest_port == guest_port && c->type == type)
        {
            if(slot_out != NULL) *slot_out = (int32_t)i;
            return c;
        }
    }
    return NULL;
}

hs_common_virtio_vsock_conn_t *virtio_vsock_conn_find_backend_locked(
        hs_common_virtio_vsock_t *dev, uint32_t backend_id, int32_t *slot_out)
{
    if(dev == NULL)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < dev->max_conns && i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE &&
           c->backend_id == backend_id)
        {
            if(slot_out != NULL) *slot_out = (int32_t)i;
            return c;
        }
    }
    return NULL;
}

uint32_t virtio_vsock_conn_alloc_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_VSOCK_MAX_CONNS;
    }
    for(uint32_t i = 0; i < dev->max_conns && i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        if(dev->conns[i].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
        {
            uint32_t gen = virtio_vsock_conn_gen_bump(dev->conns[i].generation);
            memset(&dev->conns[i], 0, sizeof(dev->conns[i]));
            dev->conns[i].generation = gen;
            dev->conns[i].dev_buf_alloc = dev->buf_alloc;
            dev->conns[i].state = HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING;
            return i;
        }
    }
    return HS_COMMON_VIRTIO_VSOCK_MAX_CONNS;
}

void virtio_vsock_conn_release_locked(hs_common_virtio_vsock_t *dev, uint32_t slot,
        bool notify_closed)
{
    if(dev == NULL || slot >= dev->max_conns ||
       slot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return;
    }
    hs_common_virtio_vsock_conn_t *c = &dev->conns[slot];
    if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
    {
        return;
    }
    uint32_t gen = virtio_vsock_conn_gen_bump(c->generation);
    uint32_t bid = c->backend_id;
    uint32_t closed_notified = c->closed_notified;
    if(notify_closed && !closed_notified && dev->backend_copy.closed != NULL)
    {
        dev->backend_copy.closed(dev->backend_copy.usr, bid);
    }
    memset(c, 0, sizeof(*c));
    c->generation = gen;
    c->state = HS_COMMON_VIRTIO_VSOCK_CONN_FREE;
}

void virtio_vsock_conn_notify_peer_rst_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn)
{
    if(dev == NULL || conn == NULL)
    {
        return;
    }
    if(!conn->peer_rst_notified)
    {
        conn->peer_rst_notified = 1;
        if(dev->backend_copy.peer_rst != NULL)
        {
            dev->backend_copy.peer_rst(dev->backend_copy.usr, conn->backend_id);
        }
    }
    if(!conn->closed_notified)
    {
        conn->closed_notified = 1;
        if(dev->backend_copy.closed != NULL)
        {
            dev->backend_copy.closed(dev->backend_copy.usr, conn->backend_id);
        }
    }
}

void virtio_vsock_conn_notify_connected_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn)
{
    if(dev == NULL || conn == NULL)
    {
        return;
    }
    if(!conn->connected_notified)
    {
        conn->connected_notified = 1;
        if(dev->backend_copy.connected != NULL)
        {
            dev->backend_copy.connected(dev->backend_copy.usr, conn->backend_id);
        }
    }
}

void virtio_vsock_conn_notify_credit_changed_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn, uint32_t alloc, uint32_t fwd)
{
    if(dev == NULL || conn == NULL)
    {
        return;
    }
    if(dev->backend_copy.credit_changed != NULL)
    {
        dev->backend_copy.credit_changed(dev->backend_copy.usr, conn->backend_id,
                alloc, fwd);
    }
}

bool virtio_vsock_ctrl_out_can_push_locked(const hs_common_virtio_vsock_t *dev)
{
    return dev != NULL && dev->ctrl_count < HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT;
}

bool virtio_vsock_ctrl_out_push_locked(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_ctrl_out_t *item)
{
    if(dev == NULL || item == NULL || !virtio_vsock_ctrl_out_can_push_locked(dev))
    {
        return false;
    }
    uint32_t idx = (dev->ctrl_head + dev->ctrl_count) %
            HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT;
    dev->ctrl_out[idx] = *item;
    dev->ctrl_count++;
    return true;
}

void virtio_vsock_ctrl_out_pop_front_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL || dev->ctrl_count == 0)
    {
        return;
    }
    dev->ctrl_head = (dev->ctrl_head + 1u) % HS_COMMON_VIRTIO_VSOCK_MAX_CTRL_OUT;
    dev->ctrl_count--;
}

void virtio_vsock_ctrl_out_clear_locked(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->ctrl_out, 0, sizeof(dev->ctrl_out));
    dev->ctrl_head = 0;
    dev->ctrl_count = 0;
}

static bool virtio_vsock_ctrl_out_push_conn_ex_locked(hs_common_virtio_vsock_t *dev,
        int32_t slot, hs_common_virtio_vsock_conn_t *conn, uint16_t op, uint32_t flags,
        bool release_on_send)
{
    if(dev == NULL || conn == NULL || slot < 0)
    {
        return false;
    }
    hs_common_virtio_vsock_ctrl_out_t item;
    memset(&item, 0, sizeof(item));
    item.type = conn->type;
    item.op = op;
    item.flags = flags;
    item.len = 0;
    item.conn_slot = slot;
    item.conn_generation = conn->generation;
    item.use_conn = 1;
    item.fill_credit = 1;
    item.release_on_send = release_on_send ? 1u : 0u;
    return virtio_vsock_ctrl_out_push_locked(dev, &item);
}

bool virtio_vsock_ctrl_out_push_conn_locked(hs_common_virtio_vsock_t *dev,
        int32_t slot, hs_common_virtio_vsock_conn_t *conn, uint16_t op, uint32_t flags)
{
    return virtio_vsock_ctrl_out_push_conn_ex_locked(dev, slot, conn, op, flags, false);
}

bool virtio_vsock_ctrl_out_push_rst_snapshot_locked(hs_common_virtio_vsock_t *dev,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port,
        uint16_t type, uint32_t flags)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_vsock_ctrl_out_t item;
    memset(&item, 0, sizeof(item));
    item.src_cid = src_cid;
    item.src_port = src_port;
    item.dst_cid = dst_cid;
    item.dst_port = dst_port;
    item.type = type;
    item.op = HS_COMMON_VIRTIO_VSOCK_OP_RST;
    item.flags = flags;
    item.len = 0;
    item.conn_slot = -1;
    item.conn_generation = 0;
    item.use_conn = 0;
    item.fill_credit = 0;
    item.release_on_send = 0;
    return virtio_vsock_ctrl_out_push_locked(dev, &item);
}

void virtio_vsock_conn_queue_rst_locked(hs_common_virtio_vsock_t *dev, uint32_t slot)
{
    if(dev == NULL || slot >= dev->max_conns ||
       slot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return;
    }
    hs_common_virtio_vsock_conn_t *c = &dev->conns[slot];
    if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
    {
        return;
    }
    bool was_rst = c->state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED;
    c->state = HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED;
    c->rst_pending = 1;
    virtio_vsock_conn_notify_peer_rst_locked(dev, c);
    if(!was_rst ||
       (c->rst_pending && virtio_vsock_ctrl_out_can_push_locked(dev)))
    {
        if(virtio_vsock_ctrl_out_can_push_locked(dev) &&
           virtio_vsock_ctrl_out_push_conn_ex_locked(dev, (int32_t)slot, c,
                   HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, true))
        {
            c->rst_pending = 0;
        }
    }
}

hs_common_virtio_error_t virtio_vsock_send_ctrl_out_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_queue_t *q)
{
    if(dev == NULL || q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t guard = 0;
    while(dev->ctrl_count > 0 && dev->rx_count > 0 && guard++ < 64u)
    {
        hs_common_virtio_vsock_ctrl_out_t *item =
                &dev->ctrl_out[dev->ctrl_head];
        hs_common_virtio_vsock_conn_t *conn = NULL;
        int32_t slot = item->conn_slot;
        uint32_t want_gen = item->conn_generation;
        if(item->use_conn)
        {
            if(slot < 0 || (uint32_t)slot >= dev->max_conns ||
               (uint32_t)slot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
            {
                virtio_vsock_ctrl_out_pop_front_locked(dev);
                continue;
            }
            conn = &dev->conns[slot];
            if(conn->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE ||
               conn->generation != want_gen)
            {
                virtio_vsock_ctrl_out_pop_front_locked(dev);
                continue;
            }
        }
        hs_common_virtio_chain_t *chain = &dev->rx_pool[0];
        if(chain->writable_len < HS_COMMON_VIRTIO_VSOCK_HDR_SIZE)
        {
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
            for(uint32_t i = 0; i + 1u < dev->rx_count; i++)
            {
                dev->rx_pool[i] = dev->rx_pool[i + 1u];
            }
            dev->rx_count--;
            continue;
        }
        uint8_t hdr[HS_COMMON_VIRTIO_VSOCK_HDR_SIZE];
        memset(hdr, 0, sizeof(hdr));
        uint64_t src_cid, dst_cid;
        uint32_t src_port, dst_port;
        uint16_t type, op, len;
        uint32_t flags, alloc = 0, fwd = 0;
        if(item->use_conn && conn != NULL)
        {
            src_cid = conn->remote_cid;
            src_port = conn->remote_port;
            dst_cid = dev->guest_cid;
            dst_port = conn->guest_port;
            type = conn->type;
            op = item->op;
            len = (uint16_t)item->len;
            flags = item->flags;
            if(item->fill_credit)
            {
                alloc = conn->dev_buf_alloc;
                fwd = conn->dev_fwd_cnt;
            }
        }
        else
        {
            src_cid = item->src_cid;
            src_port = item->src_port;
            dst_cid = item->dst_cid;
            dst_port = item->dst_port;
            type = item->type;
            op = item->op;
            len = (uint16_t)item->len;
            flags = item->flags;
        }
        hs_common_virtio_encode_u64(hdr + 0, src_cid, false);
        hs_common_virtio_encode_u64(hdr + 8, dst_cid, false);
        hs_common_virtio_encode_u32(hdr + 16, src_port, false);
        hs_common_virtio_encode_u32(hdr + 20, dst_port, false);
        hs_common_virtio_encode_u32(hdr + 24, len, false);
        hs_common_virtio_encode_u16(hdr + 28, type, false);
        hs_common_virtio_encode_u16(hdr + 30, op, false);
        hs_common_virtio_encode_u32(hdr + 32, flags, false);
        hs_common_virtio_encode_u32(hdr + 36, alloc, false);
        hs_common_virtio_encode_u32(hdr + 40, fwd, false);
        if(hs_common_virtio_chain_write(chain, &dev->base.mem, 0, hdr,
                sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain->id;
        c.ndescs = chain->ndescs;
        c.seq = chain->seq;
        c.len = HS_COMMON_VIRTIO_VSOCK_HDR_SIZE;
        c.has_write = 1;
        bool notified = false;
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        for(uint32_t i = 0; i + 1u < dev->rx_count; i++)
        {
            dev->rx_pool[i] = dev->rx_pool[i + 1u];
        }
        dev->rx_count--;
        bool release = item->release_on_send != 0;
        int32_t release_slot = item->use_conn ? item->conn_slot : -1;
        uint32_t release_gen = item->conn_generation;
        virtio_vsock_ctrl_out_pop_front_locked(dev);
        if(release && release_slot >= 0 && (uint32_t)release_slot < dev->max_conns &&
           dev->conns[release_slot].state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE &&
           dev->conns[release_slot].generation == release_gen)
        {
            virtio_vsock_conn_release_locked(dev, (uint32_t)release_slot, true);
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_vsock_transport_reset_cleanup_locked(hs_common_virtio_vsock_t *dev)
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
            dev->backend_copy.cancel(dev->backend_copy.usr, s->token, s);
        }
        s->token = 0;
        s->generation = 0;
        s->canceled = 1;
        s->state = VIRTIO_VSOCK_TX_SLOT_COMPLETE;
    }
    virtio_vsock_ctrl_out_clear_locked(dev);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
        {
            uint32_t gen = virtio_vsock_conn_gen_bump(c->generation);
            memset(c, 0, sizeof(*c));
            c->generation = gen;
            c->state = HS_COMMON_VIRTIO_VSOCK_CONN_FREE;
        }
    }
}

void virtio_vsock_event_shutdown_locked(hs_common_virtio_vsock_t *dev,
        uint32_t slot, uint32_t flags_mask)
{
    if(dev == NULL || slot >= dev->max_conns ||
       slot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return;
    }
    hs_common_virtio_vsock_conn_t *c = &dev->conns[slot];
    if(c->state != HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED &&
       c->state != HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING)
    {
        return;
    }
    c->dev_shutdown_flags |= (flags_mask & 3u);
    if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED)
    {
        c->state = HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING;
        c->closing_start_us = dev->backend_copy.time_us != NULL ?
                dev->backend_copy.time_us(dev->backend_copy.usr) : 0;
        c->closing_start_valid = 1;
        c->closing_loop_count = 0;
    }
    bool pushed = false;
    if(virtio_vsock_ctrl_out_can_push_locked(dev))
    {
        pushed = virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)slot, c,
                HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN, c->dev_shutdown_flags & 3u);
    }
    c->shutdown_pending = pushed ? 0u : 1u;
}

bool virtio_vsock_event_reset_locked(hs_common_virtio_vsock_t *dev, uint32_t slot)
{
    if(dev == NULL || slot >= dev->max_conns ||
       slot >= HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return false;
    }
    hs_common_virtio_vsock_conn_t *c = &dev->conns[slot];
    if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
    {
        return false;
    }
    if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED)
    {
        return true;
    }
    virtio_vsock_conn_queue_rst_locked(dev, slot);
    return true;
}

hs_common_virtio_error_t virtio_vsock_pending_events_apply_locked(
        hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base) ||
       !hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->pending_transport_reset_valid)
    {
        uint64_t newcid = dev->pending_transport_reset_cid;
        hs_common_virtio_error_t err = virtio_vsock_update_cid_locked(dev, newcid);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->pending_transport_reset_valid = 0;
        dev->pending_cid_set_valid = 0;
        virtio_vsock_transport_reset_cleanup_locked(dev);
        if(dev->backend_copy.reset != NULL)
        {
            dev->backend_copy.reset(dev->backend_copy.usr);
        }
        dev->transport_reset_pending = 1;
    }
    else if(dev->pending_cid_set_valid)
    {
        hs_common_virtio_error_t err =
                virtio_vsock_update_cid_locked(dev, dev->pending_cid_set_value);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        dev->pending_cid_set_valid = 0;
    }
    for(uint32_t i = 0; i < dev->max_conns &&
            i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
    {
        hs_common_virtio_vsock_conn_t *c = &dev->conns[i];
        if(c->state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
        {
            continue;
        }
        if(c->pend_rx_event)
        {
            c->rx_pending = 1;
            c->pend_rx_event = 0;
        }
        if(c->pend_tx_writable_event)
        {
            c->tx_writable = 1;
            c->pend_tx_writable_event = 0;
        }
        if(c->pend_credit_update)
        {
            c->credit_update_pending = 1;
            c->pend_credit_update = 0;
        }
        if(c->pend_shutdown_valid)
        {
            virtio_vsock_event_shutdown_locked(dev, i, c->pend_shutdown_flags);
            c->pend_shutdown_valid = 0;
        }
        if(c->pend_reset_valid)
        {
            (void)virtio_vsock_event_reset_locked(dev, i);
            c->pend_reset_valid = 0;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_vsock_host_connect(hs_common_virtio_vsock_t *dev,
        uint64_t remote_cid, uint32_t remote_port, uint32_t guest_port,
        uint16_t type, uint32_t *backend_id)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if((remote_cid >> 32) == 0 && remote_cid >= 2u && remote_cid <= 0xfffffffeull &&
       hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        bool type_ok = (type == HS_COMMON_VIRTIO_VSOCK_TYPE_STREAM &&
                        virtio_vsock_stream_enabled_locked(dev)) ||
                       (type == HS_COMMON_VIRTIO_VSOCK_TYPE_SEQPACKET &&
                        virtio_vsock_seqpacket_enabled_locked(dev));
        if(type_ok &&
           virtio_vsock_conn_find_tuple_locked(dev, remote_cid, remote_port,
                   guest_port, type, NULL) == NULL &&
           virtio_vsock_ctrl_out_can_push_locked(dev))
        {
            uint32_t slot = virtio_vsock_conn_alloc_locked(dev);
            if(slot < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
            {
                hs_common_virtio_vsock_conn_t *c = &dev->conns[slot];
                c->state = HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING;
                c->remote_cid = remote_cid;
                c->remote_port = remote_port;
                c->guest_port = guest_port;
                c->type = type;
                c->backend_id = virtio_vsock_next_backend_id_locked(dev);
                c->dev_buf_alloc = dev->buf_alloc;
                c->dev_fwd_cnt = 0;
                c->dev_tx_cnt = 0;
                c->guest_tx_cnt = 0;
                c->guest_buf_alloc = 0;
                c->guest_fwd_cnt = 0;
                c->connect_start_us = dev->backend_copy.time_us != NULL ?
                        dev->backend_copy.time_us(dev->backend_copy.usr) : 0;
                c->connect_loop_count = 0;
                if(virtio_vsock_ctrl_out_push_conn_locked(dev, (int32_t)slot, c,
                        HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0))
                {
                    if(backend_id != NULL) *backend_id = c->backend_id;
                    ok = true;
                }
                else
                {
                    virtio_vsock_conn_release_locked(dev, slot, false);
                }
            }
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_vsock_rx_event(hs_common_virtio_vsock_t *dev, uint32_t backend_id)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_vsock_conn_t *c =
            virtio_vsock_conn_find_backend_locked(dev, backend_id, NULL);
    if(c != NULL)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            c->pend_rx_event = 1;
        }
        else
        {
            c->rx_pending = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_vsock_tx_writable(hs_common_virtio_vsock_t *dev, uint32_t backend_id)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_vsock_conn_t *c =
            virtio_vsock_conn_find_backend_locked(dev, backend_id, NULL);
    if(c != NULL)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            c->pend_tx_writable_event = 1;
        }
        else
        {
            c->tx_writable = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

bool hs_common_virtio_vsock_shutdown_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id, uint32_t flags_mask)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    int32_t slot = -1;
    hs_common_virtio_vsock_conn_t *c =
            virtio_vsock_conn_find_backend_locked(dev, backend_id, &slot);
    bool ok = false;
    if(c != NULL &&
       (c->state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED ||
        c->state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING))
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            c->pend_shutdown_valid = 1;
            c->pend_shutdown_flags |= (flags_mask & 3u);
            ok = true;
        }
        else
        {
            virtio_vsock_event_shutdown_locked(dev, (uint32_t)slot, flags_mask);
            ok = true;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_vsock_reset_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    int32_t slot = -1;
    hs_common_virtio_vsock_conn_t *c =
            virtio_vsock_conn_find_backend_locked(dev, backend_id, &slot);
    bool ok = false;
    if(c != NULL && c->state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            c->pend_reset_valid = 1;
            ok = true;
        }
        else
        {
            ok = virtio_vsock_event_reset_locked(dev, (uint32_t)slot);
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_vsock_credit_update_event(hs_common_virtio_vsock_t *dev,
        uint32_t backend_id)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_vsock_conn_t *c =
            virtio_vsock_conn_find_backend_locked(dev, backend_id, NULL);
    if(c != NULL)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            c->pend_credit_update = 1;
        }
        else
        {
            c->credit_update_pending = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

bool hs_common_virtio_vsock_transport_reset_event(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid)
{
    if(dev == NULL || !virtio_vsock_cid_valid(new_guest_cid))
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = true;
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_transport_reset_valid = 1;
        dev->pending_transport_reset_cid = new_guest_cid;
    }
    else
    {
        hs_common_virtio_error_t err =
                virtio_vsock_update_cid_locked(dev, new_guest_cid);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            dev->pending_transport_reset_valid = 1;
            dev->pending_transport_reset_cid = new_guest_cid;
        }
        else
        {
            dev->pending_transport_reset_valid = 0;
            dev->pending_cid_set_valid = 0;
            virtio_vsock_transport_reset_cleanup_locked(dev);
            if(dev->backend_copy.reset != NULL)
            {
                dev->backend_copy.reset(dev->backend_copy.usr);
            }
            dev->transport_reset_pending = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_vsock_cid_set(hs_common_virtio_vsock_t *dev,
        uint64_t new_guest_cid)
{
    if(dev == NULL || !virtio_vsock_cid_valid(new_guest_cid))
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = true;
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_cid_set_valid = 1;
        dev->pending_cid_set_value = new_guest_cid;
    }
    else
    {
        hs_common_virtio_error_t err =
                virtio_vsock_update_cid_locked(dev, new_guest_cid);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            dev->pending_cid_set_valid = 1;
            dev->pending_cid_set_value = new_guest_cid;
        }
        else
        {
            dev->pending_cid_set_valid = 0;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}
