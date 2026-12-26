/***************************************************************
 * Name:      virtio_console_queue.c
 * Purpose:   实现virtio-console队列、端口数据路径、复位与挂起
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_console_internal.h"
#include <string.h>

#define VIRTIO_CONSOLE_LOOP_LIMIT 16u

static uint64_t virtio_console_next_token_locked(hs_common_virtio_console_t *dev)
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

static uint32_t virtio_console_port_tx_qidx(uint32_t port)
{
    return port == 0 ? 1u : (2u * port + 3u);
}

static uint32_t virtio_console_port_rx_qidx(uint32_t port)
{
    return port == 0 ? 0u : (2u * port + 2u);
}

static void virtio_console_port_remove_rx_front(hs_common_virtio_console_t *dev,
        uint32_t port, uint32_t count)
{
    hs_common_virtio_console_port_t *p = &dev->ports[port];
    if(count > p->rx_count)
    {
        count = p->rx_count;
    }
    for(uint32_t i = 0; i + count < p->rx_count; i++)
    {
        p->rx_pool[i] = p->rx_pool[i + count];
    }
    p->rx_head = 0;
    p->rx_count -= count;
}

hs_common_virtio_error_t virtio_console_port_prefetch_rx_locked(
        hs_common_virtio_console_t *dev, uint32_t port)
{
    if(dev == NULL || port >= dev->max_nr_ports ||
       port >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[port];
    uint32_t qidx = virtio_console_port_rx_qidx(port);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(p->rx_count < HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE)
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
        if(chain.writable_len == 0)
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
        p->rx_pool[p->rx_count] = chain;
        p->rx_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_ctrl_prefetch_rx_locked(
        hs_common_virtio_console_t *dev)
{
    if(dev == NULL ||
       !virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(dev->ctrl_rx_count < HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE)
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
        if(chain.writable_len < 8u)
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
        dev->ctrl_rx_pool[dev->ctrl_rx_count] = chain;
        dev->ctrl_rx_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_console_port_stop_data_locked(hs_common_virtio_console_t *dev, uint32_t port,
        bool complete)
{
    if(dev == NULL || port >= dev->max_nr_ports ||
       port >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[port];
    uint32_t txq = virtio_console_port_tx_qidx(port);
    uint32_t rxq = virtio_console_port_rx_qidx(port);
    hs_common_virtio_queue_t *qtx = hs_common_virtio_device_queue_get_locked(&dev->base, txq);
    hs_common_virtio_queue_t *qrx = hs_common_virtio_device_queue_get_locked(&dev->base, rxq);
    while(p->tx_count > 0)
    {
        hs_common_virtio_console_tx_slot_t *s = &p->tx_slots[p->tx_head];
        if(s->token != 0 && dev->backend_copy.port_tx_cancel != NULL)
        {
            dev->backend_copy.port_tx_cancel(dev->backend_copy.usr, s->token, s);
        }
        s->token = 0;
        s->generation = 0;
        s->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
        if(complete && qtx != NULL)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = s->chain.id;
            c.ndescs = s->chain.ndescs;
            c.seq = s->chain.seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            (void)hs_common_virtio_queue_complete_locked(qtx, &c, &notified);
        }
        memset(&s->chain, 0, sizeof(s->chain));
        p->tx_head = (p->tx_head + 1u) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
        p->tx_count--;
    }
    p->tx_head = 0;
    p->tx_tail = 0;
    p->tx_chunk_len = 0;
    p->tx_chunk_pos = 0;
    p->tx_blocked = 0;
    for(uint32_t i = 0; i < p->rx_count; i++)
    {
        if(complete && qrx != NULL)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = p->rx_pool[i].id;
            c.ndescs = p->rx_pool[i].ndescs;
            c.seq = p->rx_pool[i].seq;
            c.len = 0;
            c.has_write = 0;
            bool notified = false;
            (void)hs_common_virtio_queue_complete_locked(qrx, &c, &notified);
        }
    }
    memset(p->rx_pool, 0, sizeof(p->rx_pool));
    p->rx_head = 0;
    p->rx_count = 0;
}

hs_common_virtio_error_t virtio_console_port_tx_kick_locked(hs_common_virtio_console_t *dev,
        uint32_t port)
{
    if(dev == NULL || port >= dev->max_nr_ports ||
       port >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!virtio_console_port_usable_locked(dev, port))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[port];
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base,
            virtio_console_port_tx_qidx(port));
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t guard = 0;
    while(p->tx_count > 0 && guard++ < VIRTIO_CONSOLE_LOOP_LIMIT * 16u)
    {
        hs_common_virtio_console_tx_slot_t *slot = &p->tx_slots[p->tx_head];
        if(slot->token == 0)
        {
            slot->token = virtio_console_next_token_locked(dev);
            dev->next_generation++;
            if(dev->next_generation == 0)
            {
                dev->next_generation = 1;
            }
            slot->generation = dev->next_generation;
        }
        if(p->tx_chunk_len == 0)
        {
            if(slot->offset >= slot->chain.readable_len)
            {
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
                slot->token = 0;
                slot->generation = 0;
                slot->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
                memset(&slot->chain, 0, sizeof(slot->chain));
                p->tx_head = (p->tx_head + 1u) %
                        HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
                p->tx_count--;
                p->tx_blocked = 0;
                continue;
            }
            uint64_t rem = slot->chain.readable_len - slot->offset;
            uint32_t clen = rem > HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK ?
                    HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK : (uint32_t)rem;
            if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem,
                    slot->offset, p->tx_chunk, clen, NULL) != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            p->tx_chunk_len = clen;
            p->tx_chunk_pos = 0;
        }
        size_t avail = p->tx_chunk_len - p->tx_chunk_pos;
        const uint8_t *data = p->tx_chunk + p->tx_chunk_pos;
        size_t accepted = avail;
        if(dev->backend_copy.port_tx != NULL)
        {
            accepted = dev->backend_copy.port_tx(dev->backend_copy.usr, port,
                    data, avail, slot->token, slot);
        }
        if(accepted > avail)
        {
            accepted = avail;
        }
        if(accepted == 0)
        {
            slot->state = VIRTIO_CONSOLE_TX_SLOT_BLOCKED;
            p->tx_blocked = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        p->tx_chunk_pos += (uint32_t)accepted;
        slot->offset += (uint32_t)accepted;
        if(p->tx_chunk_pos < p->tx_chunk_len)
        {
            slot->state = VIRTIO_CONSOLE_TX_SLOT_BLOCKED;
            p->tx_blocked = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        p->tx_chunk_len = 0;
        p->tx_chunk_pos = 0;
        slot->state = VIRTIO_CONSOLE_TX_SLOT_HELD;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_rx_process_locked(hs_common_virtio_console_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->backend_copy.rx_poll == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(uint32_t port = 0; port < dev->max_nr_ports; port++)
    {
        if(!virtio_console_port_usable_locked(dev, port))
        {
            continue;
        }
        hs_common_virtio_console_port_t *p = &dev->ports[port];
        uint32_t qidx = virtio_console_port_rx_qidx(port);
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
        if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
           hs_common_virtio_queue_is_resetting_locked(q))
        {
            continue;
        }
        for(uint32_t fair = 0; fair < VIRTIO_CONSOLE_LOOP_LIMIT; fair++)
        {
            if(p->rx_count == 0)
            {
                break;
            }
            const uint8_t *data = NULL;
            size_t len = 0;
            int r = dev->backend_copy.rx_poll(dev->backend_copy.usr, port, &data, &len);
            if(r == 0)
            {
                break;
            }
            if(r < 0)
            {
                dev->backend_failed = 1;
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            if(data == NULL || len == 0)
            {
                if(dev->backend_copy.rx_consume != NULL)
                {
                    dev->backend_copy.rx_consume(dev->backend_copy.usr, port, 0);
                }
                break;
            }
            size_t consumed = 0;
            while(len > 0 && p->rx_count > 0)
            {
                hs_common_virtio_chain_t *chain = &p->rx_pool[0];
                size_t cap = chain->writable_len;
                if(cap == 0)
                {
                    virtio_console_port_remove_rx_front(dev, port, 1);
                    continue;
                }
                size_t take = len < cap ? len : cap;
                if(hs_common_virtio_chain_write(chain, &dev->base.mem, 0,
                        data + consumed, take, NULL) != HS_COMMON_VIRTIO_OK)
                {
                    if(consumed > 0 && dev->backend_copy.rx_consume != NULL)
                    {
                        dev->backend_copy.rx_consume(dev->backend_copy.usr, port, consumed);
                    }
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = chain->id;
                c.ndescs = chain->ndescs;
                c.seq = chain->seq;
                c.len = (uint32_t)take;
                c.has_write = take > 0 ? 1u : 0u;
                bool notified = false;
                hs_common_virtio_error_t err =
                        hs_common_virtio_queue_complete_locked(q, &c, &notified);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    if(consumed > 0 && dev->backend_copy.rx_consume != NULL)
                    {
                        dev->backend_copy.rx_consume(dev->backend_copy.usr, port, consumed);
                    }
                    return err;
                }
                virtio_console_port_remove_rx_front(dev, port, 1);
                consumed += take;
                len -= take;
            }
            if(consumed > 0 && dev->backend_copy.rx_consume != NULL)
            {
                dev->backend_copy.rx_consume(dev->backend_copy.usr, port, consumed);
            }
            if(len > 0 && p->rx_count == 0)
            {
                break;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || queue_index >= HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t port = 0;
    bool ctrl = false;
    uint32_t role = virtio_console_queue_role_locked(dev, queue_index, &port, &ctrl);
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_RX)
    {
        if(virtio_console_port_usable_locked(dev, port))
        {
            return virtio_console_port_prefetch_rx_locked(dev, port);
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_TX)
    {
        if(!virtio_console_port_usable_locked(dev, port))
        {
            return HS_COMMON_VIRTIO_OK;
        }
        hs_common_virtio_console_port_t *p = &dev->ports[port];
        hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base,
                queue_index);
        if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
        {
            return HS_COMMON_VIRTIO_OK;
        }
        while(p->tx_count < HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE)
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
            if(chain.readable_len == 0)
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
            hs_common_virtio_console_tx_slot_t *slot = &p->tx_slots[p->tx_tail];
            memset(slot, 0, sizeof(*slot));
            slot->chain = chain;
            slot->state = VIRTIO_CONSOLE_TX_SLOT_HELD;
            p->tx_tail = (p->tx_tail + 1u) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
            p->tx_count++;
        }
        return virtio_console_port_tx_kick_locked(dev, port);
    }
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX)
    {
        return virtio_console_ctrl_prefetch_rx_locked(dev);
    }
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX)
    {
        hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base,
                queue_index);
        if(q == NULL)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        return virtio_console_ctrl_tx_process_locked(dev, q);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_queue_reset_cb(void *usr, uint32_t queue_index)
{
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || queue_index >= HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    uint32_t port = 0;
    bool ctrl = false;
    uint32_t role = virtio_console_queue_role_locked(dev, queue_index, &port, &ctrl);
    if(role == 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_TX)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[port];
        for(uint32_t off = 0; off < p->tx_count; off++)
        {
            uint32_t idx = (p->tx_head + off) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
            hs_common_virtio_console_tx_slot_t *s = &p->tx_slots[idx];
            if(s->token != 0 && dev->backend_copy.port_tx_cancel != NULL)
            {
                dev->backend_copy.port_tx_cancel(dev->backend_copy.usr, s->token, s);
            }
            s->token = 0;
            s->generation = 0;
            s->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
            memset(&s->chain, 0, sizeof(s->chain));
        }
        p->tx_head = 0;
        p->tx_tail = 0;
        p->tx_count = 0;
        p->tx_chunk_len = 0;
        p->tx_chunk_pos = 0;
        p->tx_blocked = 0;
        p->tx_writable = 0;
        p->pend_writable = 0;
    }
    else if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_RX)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[port];
        memset(p->rx_pool, 0, sizeof(p->rx_pool));
        p->rx_head = 0;
        p->rx_count = 0;
        p->rx_pending = 0;
        p->pend_input = 0;
    }
    else if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX)
    {
        memset(dev->ctrl_rx_pool, 0, sizeof(dev->ctrl_rx_pool));
        dev->ctrl_rx_count = 0;
    }
    if(dev->backend_copy.queue_reset != NULL)
    {
        dev->backend_copy.queue_reset(dev->backend_copy.usr, (uint16_t)queue_index);
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_console_reset_state_locked(hs_common_virtio_console_t *dev, bool full_reset)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t pid = 0; pid < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS; pid++)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[pid];
        for(uint32_t off = 0; off < p->tx_count; off++)
        {
            uint32_t idx = (p->tx_head + off) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
            hs_common_virtio_console_tx_slot_t *s = &p->tx_slots[idx];
            if(s->token != 0 && dev->backend_copy.port_tx_cancel != NULL)
            {
                dev->backend_copy.port_tx_cancel(dev->backend_copy.usr, s->token, s);
            }
            s->token = 0;
            s->generation = 0;
            s->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
            memset(&s->chain, 0, sizeof(s->chain));
        }
        memset(p->tx_slots, 0, sizeof(p->tx_slots));
        p->tx_head = 0;
        p->tx_tail = 0;
        p->tx_count = 0;
        p->tx_chunk_len = 0;
        p->tx_chunk_pos = 0;
        p->tx_blocked = 0;
        p->tx_writable = 0;
        memset(p->rx_pool, 0, sizeof(p->rx_pool));
        p->rx_head = 0;
        p->rx_count = 0;
        p->rx_pending = 0;
        p->added = 0;
        p->add_pending = 0;
        p->remove_pending = 0;
        p->guest_ready = 0;
        p->guest_open = 0;
        p->name_sent = 0;
        p->console_sent = 0;
        p->open_sent = 0;
        p->pend_input = 0;
        p->pend_writable = 0;
        p->pend_add = 0;
        p->pend_remove = 0;
        p->pend_open = 0;
        p->pend_resize = 0;
        p->pend_add_name_len = 0;
        memset(p->pend_add_name, 0, sizeof(p->pend_add_name));
        if(full_reset && pid < dev->max_nr_ports)
        {
            p->exists = p->initial_exists;
            p->is_console = p->initial_is_console;
            memcpy(p->name, p->initial_name, sizeof(p->name));
            p->name_len = p->initial_name_len;
        }
    }
    memset(dev->ctrl_rx_pool, 0, sizeof(dev->ctrl_rx_pool));
    dev->ctrl_rx_count = 0;
    memset(dev->events, 0, sizeof(dev->events));
    dev->events_head = 0;
    dev->events_count = 0;
    dev->driver_device_ready = 0;
    dev->drain_for_suspend = 0;
    dev->backend_failed = 0;
    dev->suspend_failed = 0;
}

void virtio_console_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    virtio_console_reset_state_locked(dev, true);
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev->backend_copy.usr);
    }
}

hs_common_virtio_suspend_result_t virtio_console_suspend_ready_cb(void *usr,
        const hs_common_virtio_device_t *base, bool suspend)
{
    (void)base;
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(dev->suspend_failed || dev->backend_failed)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(suspend)
    {
        dev->drain_for_suspend = 1;
        for(uint32_t pid = 0; pid < dev->max_nr_ports; pid++)
        {
            hs_common_virtio_console_port_t *p = &dev->ports[pid];
            if(p->tx_count > 0 || p->rx_count > 0 || p->tx_blocked)
            {
                return HS_COMMON_VIRTIO_SUSPEND_PENDING;
            }
        }
        if(dev->ctrl_rx_count > 0)
        {
            return HS_COMMON_VIRTIO_SUSPEND_PENDING;
        }
        return HS_COMMON_VIRTIO_SUSPEND_READY;
    }
    dev->drain_for_suspend = 0;
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t virtio_console_drain_all_locked(
        hs_common_virtio_console_t *dev)
{
    hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
    for(uint32_t pid = 0; pid < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS; pid++)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[pid];
        uint32_t txq = virtio_console_port_tx_qidx(pid);
        uint32_t rxq = virtio_console_port_rx_qidx(pid);
        hs_common_virtio_queue_t *qtx =
                hs_common_virtio_device_queue_get_locked(&dev->base, txq);
        hs_common_virtio_queue_t *qrx =
                hs_common_virtio_device_queue_get_locked(&dev->base, rxq);
        while(p->tx_count > 0)
        {
            hs_common_virtio_console_tx_slot_t *s = &p->tx_slots[p->tx_head];
            if(s->token != 0 && dev->backend_copy.port_tx_cancel != NULL)
            {
                dev->backend_copy.port_tx_cancel(dev->backend_copy.usr, s->token, s);
            }
            s->token = 0;
            s->generation = 0;
            s->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
            if(qtx != NULL)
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
                        hs_common_virtio_queue_complete_locked(qtx, &c, &notified);
                if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
            }
            memset(&s->chain, 0, sizeof(s->chain));
            p->tx_head = (p->tx_head + 1u) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
            p->tx_count--;
        }
        p->tx_head = 0;
        p->tx_tail = 0;
        p->tx_chunk_len = 0;
        p->tx_chunk_pos = 0;
        p->tx_blocked = 0;
        for(uint32_t i = 0; i < p->rx_count; i++)
        {
            if(qrx != NULL)
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = p->rx_pool[i].id;
                c.ndescs = p->rx_pool[i].ndescs;
                c.seq = p->rx_pool[i].seq;
                c.len = 0;
                c.has_write = 0;
                bool notified = false;
                hs_common_virtio_error_t err =
                        hs_common_virtio_queue_complete_locked(qrx, &c, &notified);
                if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
            }
        }
        memset(p->rx_pool, 0, sizeof(p->rx_pool));
        p->rx_head = 0;
        p->rx_count = 0;
    }
    if(dev->ctrl_rx_count > 0)
    {
        hs_common_virtio_queue_t *qc =
                hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
        if(qc != NULL)
        {
            for(uint32_t i = 0; i < dev->ctrl_rx_count; i++)
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = dev->ctrl_rx_pool[i].id;
                c.ndescs = dev->ctrl_rx_pool[i].ndescs;
                c.seq = dev->ctrl_rx_pool[i].seq;
                c.len = 0;
                c.has_write = 0;
                bool notified = false;
                hs_common_virtio_error_t err =
                        hs_common_virtio_queue_complete_locked(qc, &c, &notified);
                if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
            }
        }
    }
    memset(dev->ctrl_rx_pool, 0, sizeof(dev->ctrl_rx_pool));
    dev->ctrl_rx_count = 0;
    dev->drain_for_suspend = 0;
    return first_err;
}

hs_common_virtio_error_t virtio_console_loop_cb(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_console_t *dev = (hs_common_virtio_console_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(!active && !drain)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(drain)
    {
        return virtio_console_drain_all_locked(dev);
    }
    hs_common_virtio_error_t err = virtio_console_pending_events_apply_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK && err != HS_COMMON_VIRTIO_ERR_STATE)
    {
        return err;
    }
    for(uint32_t pid = 0; pid < dev->max_nr_ports; pid++)
    {
        if(!virtio_console_port_usable_locked(dev, pid))
        {
            continue;
        }
        hs_common_virtio_console_port_t *p = &dev->ports[pid];
        bool kick = false;
        if(p->tx_writable)
        {
            p->tx_writable = 0;
            if(p->tx_count > 0)
            {
                kick = true;
            }
        }
        if(p->tx_count > 0 && !p->tx_blocked)
        {
            kick = true;
        }
        if(kick)
        {
            err = virtio_console_port_tx_kick_locked(dev, pid);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
        err = virtio_console_port_prefetch_rx_locked(dev, pid);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    err = virtio_console_rx_process_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        err = virtio_console_ctrl_prefetch_rx_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        virtio_console_pending_control_enqueue_locked(dev);
        if(dev->events_count > 0)
        {
            hs_common_virtio_queue_t *q =
                    hs_common_virtio_device_queue_get_locked(&dev->base, 2u);
            if(q != NULL && hs_common_virtio_queue_is_ready_locked(q))
            {
                err = virtio_console_send_ctrl_event_locked(dev, q);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
