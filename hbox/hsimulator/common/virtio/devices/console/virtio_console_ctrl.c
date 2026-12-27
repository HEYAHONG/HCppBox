/***************************************************************
 * Name:      virtio_console_ctrl.c
 * Purpose:   实现virtio-console控制协议与端口事件
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_console_internal.h"
#include <string.h>

uint32_t virtio_console_queue_role_locked(const hs_common_virtio_console_t *dev,
        uint32_t index, uint32_t *port_out, bool *ctrl_out)
{
    if(port_out != NULL)
    {
        *port_out = 0;
    }
    if(ctrl_out != NULL)
    {
        *ctrl_out = false;
    }
    if(dev == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        if(port_out != NULL) *port_out = 0;
        return HS_COMMON_VIRTIO_CONSOLE_ROLE_RX;
    }
    if(index == 1u)
    {
        if(port_out != NULL) *port_out = 0;
        return HS_COMMON_VIRTIO_CONSOLE_ROLE_TX;
    }
    if(!virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        return 0;
    }
    if(index == 2u)
    {
        if(ctrl_out != NULL) *ctrl_out = true;
        return HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX;
    }
    if(index == 3u)
    {
        if(ctrl_out != NULL) *ctrl_out = true;
        return HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX;
    }
    if(index >= 2u + 2u * dev->max_nr_ports)
    {
        return 0;
    }
    uint32_t port = (index - 2u) / 2u;
    if(port < 1u || port >= dev->max_nr_ports)
    {
        return 0;
    }
    if(port_out != NULL)
    {
        *port_out = port;
    }
    return (index & 1u) == 0u ? HS_COMMON_VIRTIO_CONSOLE_ROLE_RX
                               : HS_COMMON_VIRTIO_CONSOLE_ROLE_TX;
}

uint32_t virtio_console_queue_size_locked(const hs_common_virtio_console_t *dev,
        uint32_t index)
{
    uint32_t role = virtio_console_queue_role_locked(dev, index, NULL, NULL);
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX ||
       role == HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX)
    {
        return HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE;
    }
    if(role == HS_COMMON_VIRTIO_CONSOLE_ROLE_RX ||
       role == HS_COMMON_VIRTIO_CONSOLE_ROLE_TX)
    {
        return HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
    }
    return 0;
}

uint32_t virtio_console_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_console_t *self = (hs_common_virtio_console_t *)dev;
    if(self == NULL || index >= HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES)
    {
        return 0;
    }
    return virtio_console_queue_size_locked(self, index);
}

uint32_t virtio_console_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_console_t *self = (hs_common_virtio_console_t *)dev;
    if(self == NULL || index >= HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES)
    {
        return 0;
    }
    return virtio_console_queue_role_locked(self, index, NULL, NULL);
}

bool virtio_console_port_usable_locked(const hs_common_virtio_console_t *dev,
        uint32_t port)
{
    if(dev == NULL || port >= dev->max_nr_ports ||
       port >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return false;
    }
    const hs_common_virtio_console_port_t *p = &dev->ports[port];
    if(!p->exists)
    {
        return false;
    }
    if(virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        return p->added != 0;
    }
    return port == 0;
}

static hs_common_virtio_console_event_t *hs_common_virtio_console_event_find_locked(
        hs_common_virtio_console_t *dev, uint16_t id, uint16_t event)
{
    for(uint32_t i = 0; i < dev->events_count; i++)
    {
        uint32_t idx = (dev->events_head + i) % HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
        hs_common_virtio_console_event_t *ev = &dev->events[idx];
        if(ev->id == id && ev->event == event)
        {
            return ev;
        }
    }
    return NULL;
}

static bool hs_common_virtio_console_event_mergeable(uint16_t event)
{
    return event == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN ||
           event == HS_COMMON_VIRTIO_CONSOLE_RESIZE;
}

bool virtio_console_event_can_push_locked(hs_common_virtio_console_t *dev,
        uint16_t id, uint16_t event)
{
    if(dev == NULL)
    {
        return false;
    }
    if(hs_common_virtio_console_event_mergeable(event) &&
       hs_common_virtio_console_event_find_locked(dev, id, event) != NULL)
    {
        return true;
    }
    return dev->events_count < HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
}

bool virtio_console_event_push_locked(hs_common_virtio_console_t *dev,
        uint16_t id, uint16_t event, uint16_t value, uint16_t cols, uint16_t rows,
        const uint8_t *name, uint8_t name_len, bool merge)
{
    if(dev == NULL || name_len > HS_COMMON_VIRTIO_CONSOLE_MAX_NAME)
    {
        return false;
    }
    if(merge && hs_common_virtio_console_event_mergeable(event))
    {
        hs_common_virtio_console_event_t *ev =
                hs_common_virtio_console_event_find_locked(dev, id, event);
        if(ev != NULL)
        {
            ev->value = value;
            ev->cols = cols;
            ev->rows = rows;
            ev->name_len = name_len;
            memset(ev->name, 0, sizeof(ev->name));
            if(name_len > 0 && name != NULL)
            {
                memcpy(ev->name, name, name_len);
            }
            return true;
        }
    }
    if(dev->events_count >= HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN)
    {
        return false;
    }
    uint32_t idx = (dev->events_head + dev->events_count) %
            HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
    hs_common_virtio_console_event_t *ev = &dev->events[idx];
    memset(ev, 0, sizeof(*ev));
    ev->id = id;
    ev->event = event;
    ev->value = value;
    ev->cols = cols;
    ev->rows = rows;
    ev->name_len = name_len;
    if(name_len > 0 && name != NULL)
    {
        memcpy(ev->name, name, name_len);
    }
    dev->events_count++;
    return true;
}

bool virtio_console_event_pop_locked(hs_common_virtio_console_t *dev,
        hs_common_virtio_console_event_t *out)
{
    if(dev == NULL || out == NULL || dev->events_count == 0)
    {
        return false;
    }
    *out = dev->events[dev->events_head];
    dev->events_head = (dev->events_head + 1u) % HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
    dev->events_count--;
    return true;
}

static bool hs_common_virtio_console_event_remove_locked(hs_common_virtio_console_t *dev,
        uint16_t id, uint16_t event)
{
    if(dev == NULL)
    {
        return false;
    }
    for(uint32_t pos = 0; pos < dev->events_count; pos++)
    {
        uint32_t idx = (dev->events_head + pos) % HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
        hs_common_virtio_console_event_t *ev = &dev->events[idx];
        if(ev->id != id || ev->event != event)
        {
            continue;
        }
        for(uint32_t k = pos; k + 1u < dev->events_count; k++)
        {
            uint32_t src = (dev->events_head + k + 1u) %
                    HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
            uint32_t dst = (dev->events_head + k) %
                    HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
            dev->events[dst] = dev->events[src];
        }
        uint32_t last = (dev->events_head + dev->events_count - 1u) %
                HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
        memset(&dev->events[last], 0, sizeof(dev->events[last]));
        dev->events_count--;
        return true;
    }
    return false;
}

static bool hs_common_virtio_console_active_add_locked(hs_common_virtio_console_t *dev,
        uint32_t id, bool is_console, const uint8_t *name, uint8_t name_len)
{
    if(dev == NULL || id >= dev->max_nr_ports ||
       id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS ||
       name_len > HS_COMMON_VIRTIO_CONSOLE_MAX_NAME)
    {
        return false;
    }
    if(id != 0 && !virtio_console_host_has_cb(dev,
            HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        return false;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[id];
    if(p->exists)
    {
        return false;
    }
    bool preserve_added = p->added != 0;
    bool preserve_remove = p->remove_pending != 0;
    bool need_add = dev->driver_device_ready &&
            virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT) &&
            !preserve_added;
    if(need_add && !virtio_console_event_can_push_locked(dev, (uint16_t)id,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD))
    {
        return false;
    }
    memset(p->name, 0, sizeof(p->name));
    if(name_len > 0 && name != NULL)
    {
        memcpy(p->name, name, name_len);
    }
    p->name_len = name_len;
    p->exists = 1;
    p->is_console = is_console ? 1u : 0u;
    p->added = preserve_added ? 1u : 0u;
    p->add_pending = 0;
    p->remove_pending = preserve_remove ? 1u : 0u;
    p->guest_ready = 0;
    p->guest_open = 0;
    p->name_sent = 0;
    p->console_sent = 0;
    p->open_sent = 0;
    p->host_open = 0;
    p->cols = 0;
    p->rows = 0;
    p->tx_blocked = 0;
    p->tx_writable = 0;
    p->rx_pending = 0;
    p->pend_add = 0;
    p->pend_remove = 0;
    p->pend_open = 0;
    p->pend_resize = 0;
    p->pend_input = 0;
    p->pend_writable = 0;
    if(need_add)
    {
        if(!virtio_console_event_push_locked(dev, (uint16_t)id,
                HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD, 0, 0, 0, NULL, 0, false))
        {
            p->exists = 0;
            p->added = 0;
            return false;
        }
        p->add_pending = 1;
    }
    return true;
}

static bool hs_common_virtio_console_active_remove_locked(hs_common_virtio_console_t *dev,
        uint32_t id)
{
    if(dev == NULL || id == 0 || id >= dev->max_nr_ports ||
       id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return false;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[id];
    if(!p->exists)
    {
        return false;
    }
    if(p->added && !virtio_console_event_can_push_locked(dev, (uint16_t)id,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE))
    {
        return false;
    }
    virtio_console_port_stop_data_locked(dev, id, true);
    if(p->added)
    {
        if(!virtio_console_event_push_locked(dev, (uint16_t)id,
                HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE, 0, 0, 0, NULL, 0, false))
        {
            return false;
        }
        p->remove_pending = 1;
    }
    else
    {
        (void)hs_common_virtio_console_event_remove_locked(dev, (uint16_t)id,
                HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
        p->add_pending = 0;
    }
    p->exists = 0;
    p->guest_ready = 0;
    p->guest_open = 0;
    p->name_sent = 0;
    p->console_sent = 0;
    p->open_sent = 0;
    p->host_open = 0;
    p->tx_blocked = 0;
    p->tx_writable = 0;
    p->rx_pending = 0;
    if(dev->backend_copy.port_removed != NULL)
    {
        dev->backend_copy.port_removed(dev, id);
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_console_active_open_locked(
        hs_common_virtio_console_t *dev, uint32_t id, bool open)
{
    if(dev == NULL || id >= dev->max_nr_ports ||
       id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[id];
    if(!p->exists)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint8_t nv = open ? 1u : 0u;
    if(p->host_open == nv)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    bool need_msg = virtio_console_neg_locked(dev,
            HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT) &&
            dev->driver_device_ready && p->added && p->guest_ready;
    if(need_msg && !virtio_console_event_can_push_locked(dev, (uint16_t)id,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN))
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    p->host_open = nv;
    if(need_msg)
    {
        (void)virtio_console_event_push_locked(dev, (uint16_t)id,
                HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, nv, 0, 0, NULL, 0, true);
        p->open_sent = nv;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_console_active_resize_locked(
        hs_common_virtio_console_t *dev, uint32_t id, uint16_t cols, uint16_t rows)
{
    if(dev == NULL || id >= dev->max_nr_ports ||
       id >= HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_console_port_t *p = &dev->ports[id];
    if(!p->exists)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool need_msg = virtio_console_neg_locked(dev,
            HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT) &&
            dev->driver_device_ready && p->added && p->guest_ready;
    if(need_msg && !virtio_console_event_can_push_locked(dev, (uint16_t)id,
            HS_COMMON_VIRTIO_CONSOLE_RESIZE))
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    if(id == 0 && virtio_console_host_has_cb(dev, HS_COMMON_VIRTIO_CONSOLE_F_SIZE))
    {
        if(dev->cols != cols || dev->rows != rows)
        {
            uint16_t old_cols = dev->cols;
            uint16_t old_rows = dev->rows;
            uint16_t old_pc = p->cols;
            uint16_t old_pr = p->rows;
            dev->cols = cols;
            dev->rows = rows;
            p->cols = cols;
            p->rows = rows;
            if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
            {
                if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
                   HS_COMMON_VIRTIO_OK)
                {
                    dev->cols = old_cols;
                    dev->rows = old_rows;
                    p->cols = old_pc;
                    p->rows = old_pr;
                    return HS_COMMON_VIRTIO_ERR_STATE;
                }
            }
            else
            {
                dev->cols = old_cols;
                dev->rows = old_rows;
                p->cols = old_pc;
                p->rows = old_pr;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
    }
    p->cols = cols;
    p->rows = rows;
    if(need_msg)
    {
        if(!virtio_console_event_push_locked(dev, (uint16_t)id,
                HS_COMMON_VIRTIO_CONSOLE_RESIZE, 0, cols, rows, NULL, 0, true))
        {
            return HS_COMMON_VIRTIO_ERR_FULL;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_console_pending_control_enqueue_locked(hs_common_virtio_console_t *dev)
{
    if(dev == NULL || !dev->driver_device_ready ||
       !virtio_console_neg_locked(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        return;
    }
    for(uint32_t pid = 0; pid < dev->max_nr_ports &&
            pid < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS; pid++)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[pid];
        if(p->exists && !p->added && !p->add_pending)
        {
            if(virtio_console_event_can_push_locked(dev, (uint16_t)pid,
                    HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD) &&
               virtio_console_event_push_locked(dev, (uint16_t)pid,
                    HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD, 0, 0, 0, NULL, 0, false))
            {
                p->add_pending = 1;
            }
        }
        if(p->exists && p->added && p->guest_ready)
        {
            if(p->is_console && !p->console_sent)
            {
                if(virtio_console_event_can_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT) &&
                   virtio_console_event_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT, 0, 0, 0, NULL, 0, false))
                {
                    p->console_sent = 1;
                }
            }
            if(p->name_len > 0 && !p->name_sent)
            {
                if(virtio_console_event_can_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_PORT_NAME) &&
                   virtio_console_event_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_PORT_NAME, 0, 0, 0, p->name,
                        p->name_len, false))
                {
                    p->name_sent = 1;
                }
            }
            if(p->host_open && !p->open_sent)
            {
                if(virtio_console_event_can_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN) &&
                   virtio_console_event_push_locked(dev, (uint16_t)pid,
                        HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, 0, 0, NULL, 0, true))
                {
                    p->open_sent = 1;
                }
            }
        }
    }
}

static hs_common_virtio_error_t hs_common_virtio_console_send_one_event_locked(
        hs_common_virtio_console_t *dev, hs_common_virtio_queue_t *q)
{
    while(dev->events_count > 0 && dev->ctrl_rx_count > 0)
    {
        hs_common_virtio_console_event_t *ev = &dev->events[dev->events_head];
        bool valid = false;
        if(ev->id < dev->max_nr_ports &&
           ev->id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
        {
            hs_common_virtio_console_port_t *vp = &dev->ports[ev->id];
            if(ev->event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD)
            {
                valid = vp->exists && !vp->added;
            }
            else if(ev->event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE)
            {
                valid = vp->added != 0;
            }
            else if(ev->event == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT ||
                    ev->event == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME ||
                    ev->event == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN ||
                    ev->event == HS_COMMON_VIRTIO_CONSOLE_RESIZE)
            {
                valid = vp->exists && vp->added && vp->guest_ready;
            }
        }
        if(!valid)
        {
            uint16_t stale_id = ev->id;
            uint16_t stale_event = ev->event;
            if(stale_id < dev->max_nr_ports &&
               stale_id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
            {
                if(stale_event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD)
                {
                    dev->ports[stale_id].add_pending = 0;
                }
                else if(stale_event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE &&
                        !dev->ports[stale_id].added)
                {
                    dev->ports[stale_id].remove_pending = 0;
                }
            }
            hs_common_virtio_console_event_t stale;
            (void)virtio_console_event_pop_locked(dev, &stale);
            continue;
        }
        uint32_t payload_len = 0;
        if(ev->event == HS_COMMON_VIRTIO_CONSOLE_RESIZE)
        {
            payload_len = 4u;
        }
        else if(ev->event == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME)
        {
            payload_len = ev->name_len;
        }
        uint32_t msg_len = 8u + payload_len;
        hs_common_virtio_chain_t *chain = &dev->ctrl_rx_pool[0];
        if(chain->writable_len < msg_len)
        {
            /* 容量不足缓冲直接提交 used0 跳过 */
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
            for(uint32_t i = 0; i + 1u < dev->ctrl_rx_count; i++)
            {
                dev->ctrl_rx_pool[i] = dev->ctrl_rx_pool[i + 1u];
            }
            dev->ctrl_rx_count--;
            continue;
        }
        bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
        uint8_t hdr[8];
        memset(hdr, 0, sizeof(hdr));
        hs_common_virtio_encode_u32(hdr + 0, ev->id, legacy_native);
        hs_common_virtio_encode_u16(hdr + 4, ev->event, legacy_native);
        hs_common_virtio_encode_u16(hdr + 6, ev->value, legacy_native);
        if(hs_common_virtio_chain_write(chain, &dev->base.mem, 0, hdr,
                sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(payload_len > 0)
        {
            if(ev->event == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME)
            {
                if(hs_common_virtio_chain_write(chain, &dev->base.mem, 8,
                        ev->name, payload_len, NULL) != HS_COMMON_VIRTIO_OK)
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
            }
            else
            {
                uint8_t payload[4];
                memset(payload, 0, sizeof(payload));
                hs_common_virtio_encode_u16(payload + 0, ev->cols, legacy_native);
                hs_common_virtio_encode_u16(payload + 2, ev->rows, legacy_native);
                if(hs_common_virtio_chain_write(chain, &dev->base.mem, 8,
                        payload, payload_len, NULL) != HS_COMMON_VIRTIO_OK)
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
            }
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain->id;
        c.ndescs = chain->ndescs;
        c.seq = chain->seq;
        c.len = msg_len;
        c.has_write = 1;
        bool notified = false;
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_complete_locked(q, &c, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(ev->event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD &&
           ev->id < dev->max_nr_ports &&
           ev->id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
        {
            if(dev->ports[ev->id].exists)
            {
                dev->ports[ev->id].added = 1;
            }
            dev->ports[ev->id].add_pending = 0;
        }
        else if(ev->event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE &&
                ev->id < dev->max_nr_ports &&
                ev->id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
        {
            dev->ports[ev->id].added = 0;
            dev->ports[ev->id].remove_pending = 0;
        }
        hs_common_virtio_console_event_t popped;
        (void)virtio_console_event_pop_locked(dev, &popped);
        for(uint32_t i = 0; i + 1u < dev->ctrl_rx_count; i++)
        {
            dev->ctrl_rx_pool[i] = dev->ctrl_rx_pool[i + 1u];
        }
        dev->ctrl_rx_count--;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_send_ctrl_event_locked(
        hs_common_virtio_console_t *dev, hs_common_virtio_queue_t *q)
{
    if(dev == NULL || q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_console_send_one_event_locked(dev, q);
}

hs_common_virtio_error_t virtio_console_ctrl_tx_process_locked(
        hs_common_virtio_console_t *dev, hs_common_virtio_queue_t *q)
{
    if(dev == NULL || q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    for(uint32_t limit = 0; limit < 16u; limit++)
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
        if(chain.readable_len >= 8u)
        {
            uint8_t b[8];
            if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, b, 8, NULL) !=
               HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            {
                uint32_t id = hs_common_virtio_decode_u32(b, legacy_native);
                uint16_t event = hs_common_virtio_decode_u16(b + 4, legacy_native);
                uint16_t value = hs_common_virtio_decode_u16(b + 6, legacy_native);
                if(event == HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY)
                {
                    if(value != 0)
                    {
                        dev->driver_device_ready = 1;
                        virtio_console_pending_control_enqueue_locked(dev);
                    }
                    else
                    {
                        dev->driver_device_ready = 0;
                    }
                }
                else if(event == HS_COMMON_VIRTIO_CONSOLE_PORT_READY)
                {
                    if(id < dev->max_nr_ports && id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
                    {
                        hs_common_virtio_console_port_t *p = &dev->ports[id];
                        if(p->exists && p->added)
                        {
                            if(value != 0)
                            {
                                p->guest_ready = 1;
                                virtio_console_pending_control_enqueue_locked(dev);
                                if(dev->backend_copy.port_ready != NULL)
                                {
                                    dev->backend_copy.port_ready(dev, id);
                                }
                            }
                            else
                            {
                                p->guest_ready = 0;
                            }
                        }
                    }
                }
                else if(event == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN)
                {
                    if(id < dev->max_nr_ports && id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
                    {
                        hs_common_virtio_console_port_t *p = &dev->ports[id];
                        if(p->exists && p->added)
                        {
                            bool open = value != 0;
                            p->guest_open = open ? 1u : 0u;
                            if(dev->backend_copy.port_open != NULL)
                            {
                                dev->backend_copy.port_open(dev, id, open);
                            }
                        }
                    }
                }
            }
        }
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
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_console_pending_events_apply_locked(
        hs_common_virtio_console_t *dev)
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
    for(uint32_t pid = 0; pid < dev->max_nr_ports; pid++)
    {
        hs_common_virtio_console_port_t *p = &dev->ports[pid];
        if(p->pend_add)
        {
            if(hs_common_virtio_console_active_add_locked(dev, pid, p->pend_add_is_console != 0,
                    p->pend_add_name, p->pend_add_name_len))
            {
                p->pend_add = 0;
            }
        }
        if(p->pend_open)
        {
            hs_common_virtio_error_t err = hs_common_virtio_console_active_open_locked(dev, pid,
                    p->pend_open_value != 0);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                p->pend_open = 0;
            }
        }
        if(p->pend_input)
        {
            p->rx_pending = 1;
            p->pend_input = 0;
        }
        if(p->pend_writable)
        {
            p->tx_writable = 1;
            p->pend_writable = 0;
        }
        if(p->pend_resize)
        {
            hs_common_virtio_error_t err = hs_common_virtio_console_active_resize_locked(dev, pid,
                    p->pend_resize_cols, p->pend_resize_rows);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                p->pend_resize = 0;
            }
            else if(err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        if(p->pend_remove)
        {
            if(hs_common_virtio_console_active_remove_locked(dev, pid))
            {
                p->pend_remove = 0;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_console_input_event(hs_common_virtio_console_t *dev, uint32_t port)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(port < dev->max_nr_ports && port < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       dev->ports[port].exists)
    {
        ok = true;
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->ports[port].pend_input = 1;
        }
        else
        {
            dev->ports[port].rx_pending = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_console_port_writable(hs_common_virtio_console_t *dev, uint32_t port)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(port < dev->max_nr_ports && port < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       dev->ports[port].exists)
    {
        ok = true;
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->ports[port].pend_writable = 1;
        }
        else
        {
            dev->ports[port].tx_writable = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_console_port_open_event(hs_common_virtio_console_t *dev,
        uint32_t port, bool open)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(port < dev->max_nr_ports && port < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       dev->ports[port].exists)
    {
        ok = true;
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->ports[port].pend_open = 1;
            dev->ports[port].pend_open_value = open ? 1u : 0u;
        }
        else
        {
            ok = hs_common_virtio_console_active_open_locked(dev, port, open) ==
                    HS_COMMON_VIRTIO_OK;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_console_port_add_event(hs_common_virtio_console_t *dev,
        uint32_t id, bool is_console, const char *name, uint8_t name_len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(id < dev->max_nr_ports && id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       name_len <= HS_COMMON_VIRTIO_CONSOLE_MAX_NAME &&
       (name_len == 0 || name != NULL) &&
       (id == 0 || virtio_console_host_has_cb(dev,
               HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT)) &&
       !dev->ports[id].exists)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            hs_common_virtio_console_port_t *p = &dev->ports[id];
            p->pend_add = 1;
            p->pend_add_is_console = is_console ? 1u : 0u;
            p->pend_add_name_len = name_len;
            memset(p->pend_add_name, 0, sizeof(p->pend_add_name));
            if(name_len > 0)
            {
                memcpy(p->pend_add_name, name, name_len);
            }
            ok = true;
        }
        else
        {
            const uint8_t *nptr = (const uint8_t *)name;
            ok = hs_common_virtio_console_active_add_locked(dev, id, is_console, nptr, name_len);
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_console_port_remove_event(hs_common_virtio_console_t *dev,
        uint32_t id)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(id != 0 && id < dev->max_nr_ports &&
       id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       dev->ports[id].exists &&
       virtio_console_host_has_cb(dev, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT))
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->ports[id].pend_remove = 1;
            ok = true;
        }
        else
        {
            ok = hs_common_virtio_console_active_remove_locked(dev, id);
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_console_resize_event(hs_common_virtio_console_t *dev,
        uint32_t id, uint16_t cols, uint16_t rows)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    if(id < dev->max_nr_ports && id < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS &&
       dev->ports[id].exists)
    {
        if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            dev->ports[id].pend_resize = 1;
            dev->ports[id].pend_resize_cols = cols;
            dev->ports[id].pend_resize_rows = rows;
            ok = true;
        }
        else
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_console_active_resize_locked(dev, id, cols, rows);
            if(err == HS_COMMON_VIRTIO_OK)
            {
                ok = true;
            }
            else if(err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                dev->ports[id].pend_resize = 1;
                dev->ports[id].pend_resize_cols = cols;
                dev->ports[id].pend_resize_rows = rows;
                ok = true;
            }
            else
            {
                ok = false;
            }
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}
