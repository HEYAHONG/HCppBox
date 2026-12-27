/***************************************************************
 * Name:      virtio_input_queue.c
 * Purpose:   实现virtio-input事件序列、状态队列与复位挂起
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_input_internal.h"
#include <string.h>

#define VIRTIO_INPUT_LOOP_LIMIT 16u

uint32_t virtio_input_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    (void)dev;
    if(index == 0u) return HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE;
    if(index == 1u) return HS_COMMON_VIRTIO_INPUT_STATUS_QUEUE_SIZE;
    return 0u;
}

uint32_t virtio_input_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    (void)dev;
    if(index == 0u) return HS_COMMON_VIRTIO_INPUT_ROLE_EVENT;
    if(index == 1u) return HS_COMMON_VIRTIO_INPUT_ROLE_STATUS;
    return 0u;
}

static void hs_common_virtio_input_active_update_locked(hs_common_virtio_input_t *dev)
{
    bool now = hs_common_virtio_device_can_process_locked(&dev->base);
    uint32_t nv = now ? 1u : 0u;
    if(dev->active_cached != nv)
    {
        dev->active_cached = nv;
        if(dev->backend_copy.active != NULL)
        {
            dev->backend_copy.active(dev, now);
        }
    }
}

static hs_common_virtio_error_t hs_common_virtio_input_complete_zero_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_chain_t *chain,
        bool *notified)
{
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.len = 0;
    c.has_write = 0;
    return hs_common_virtio_queue_complete_locked(q, &c, notified);
}

static hs_common_virtio_error_t hs_common_virtio_input_event_prefetch_locked(
        hs_common_virtio_input_t *dev)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       hs_common_virtio_queue_is_resetting_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(dev->evt_count < HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE)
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
        if(chain.writable_len < HS_COMMON_VIRTIO_INPUT_EVENT_SIZE)
        {
            bool notified = false;
            err = hs_common_virtio_input_complete_zero_locked(q, &chain, &notified);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        dev->evt_pool[dev->evt_count] = chain;
        dev->evt_count++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_input_seq_remove_front(hs_common_virtio_input_t *dev, uint32_t k)
{
    if(k > dev->seq_count)
    {
        k = dev->seq_count;
    }
    for(uint32_t i = 0; i + k < dev->seq_count; i++)
    {
        dev->seq_type[i] = dev->seq_type[i + k];
        dev->seq_code[i] = dev->seq_code[i + k];
        dev->seq_value[i] = dev->seq_value[i + k];
        dev->seq_close[i] = dev->seq_close[i + k];
    }
    for(uint32_t i = dev->seq_count - k; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        dev->seq_type[i] = 0;
        dev->seq_code[i] = 0;
        dev->seq_value[i] = 0;
        dev->seq_close[i] = 0;
    }
    dev->seq_count -= k;
}

bool virtio_input_event_push_locked(hs_common_virtio_input_t *dev,
        uint16_t type, uint16_t code, uint32_t value)
{
    if(dev == NULL)
    {
        return false;
    }
    bool suspended_cache = !hs_common_virtio_device_config_update_allowed_locked(&dev->base) &&
            (hs_common_virtio_device_suspended_locked(&dev->base) ||
             hs_common_virtio_device_suspend_pending_locked(&dev->base) ||
             hs_common_virtio_device_resume_pending_locked(&dev->base));
    if(!suspended_cache && !hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return false;
    }
    bool closes = (type == HS_COMMON_VIRTIO_INPUT_EV_SYN &&
                   code == HS_COMMON_VIRTIO_INPUT_SYN_REPORT);
    if(dev->seq_count >= HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE)
    {
        if(dev->seq_open_count > 0)
        {
            uint32_t drop = dev->seq_open_count;
            dev->seq_count -= drop;
            dev->seq_open_count = 0;
            for(uint32_t i = dev->seq_count; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
            {
                dev->seq_type[i] = 0;
                dev->seq_code[i] = 0;
                dev->seq_value[i] = 0;
                dev->seq_close[i] = 0;
            }
            dev->dropped_count += drop;
            if(dev->backend_copy.events_dropped != NULL)
            {
                dev->backend_copy.events_dropped(dev, drop);
            }
        }
        return false;
    }
    uint32_t idx = dev->seq_count;
    dev->seq_type[idx] = type;
    dev->seq_code[idx] = code;
    dev->seq_value[idx] = value;
    dev->seq_close[idx] = closes ? 1u : 0u;
    dev->seq_count++;
    if(closes)
    {
        dev->seq_open_count = 0;
    }
    else
    {
        dev->seq_open_count++;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_input_deliver_locked(hs_common_virtio_input_t *dev)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(;;)
    {
        uint32_t k = 0;
        bool found = false;
        for(uint32_t i = 0; i < dev->seq_count; i++)
        {
            if(dev->seq_close[i])
            {
                k = i + 1u;
                found = true;
                break;
            }
        }
        if(!found)
        {
            break;
        }
        if(k > HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE || dev->evt_count < k)
        {
            hs_common_virtio_input_seq_remove_front(dev, k);
            dev->dropped_count += k;
            if(dev->backend_copy.events_dropped != NULL)
            {
                dev->backend_copy.events_dropped(dev, k);
            }
            continue;
        }
        hs_common_virtio_completion_t items[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
        memset(items, 0, sizeof(items));
        for(uint32_t i = 0; i < k; i++)
        {
            uint8_t ev[HS_COMMON_VIRTIO_INPUT_EVENT_SIZE];
            memset(ev, 0, sizeof(ev));
            hs_common_virtio_encode_u16(ev + 0, dev->seq_type[0], false);
            hs_common_virtio_encode_u16(ev + 2, dev->seq_code[0], false);
            hs_common_virtio_encode_u32(ev + 4, dev->seq_value[0], false);
            if(hs_common_virtio_chain_write(&dev->evt_pool[i], &dev->base.mem, 0,
                    ev, sizeof(ev), NULL) != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            items[i].id = dev->evt_pool[i].id;
            items[i].ndescs = dev->evt_pool[i].ndescs;
            items[i].seq = dev->evt_pool[i].seq;
            items[i].len = HS_COMMON_VIRTIO_INPUT_EVENT_SIZE;
            items[i].has_write = 1;
            hs_common_virtio_input_seq_remove_front(dev, 1);
        }
        bool notified = false;
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_complete_batch_locked(q, items, k, false, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        for(uint32_t i = 0; i + k < dev->evt_count; i++)
        {
            dev->evt_pool[i] = dev->evt_pool[i + k];
        }
        dev->evt_count -= k;
        for(uint32_t i = dev->evt_count; i < HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE; i++)
        {
            memset(&dev->evt_pool[i], 0, sizeof(dev->evt_pool[i]));
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_input_status_process_locked(
        hs_common_virtio_input_t *dev, hs_common_virtio_queue_t *q)
{
    for(uint32_t limit = 0; limit < VIRTIO_INPUT_LOOP_LIMIT; limit++)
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
        if(chain.readable_len >= HS_COMMON_VIRTIO_INPUT_EVENT_SIZE)
        {
            uint8_t b[HS_COMMON_VIRTIO_INPUT_EVENT_SIZE];
            if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, b, sizeof(b), NULL) !=
               HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            hs_common_virtio_input_event_t ev;
            ev.type = hs_common_virtio_decode_u16(b + 0, false);
            ev.code = hs_common_virtio_decode_u16(b + 2, false);
            ev.value = hs_common_virtio_decode_u32(b + 4, false);
            if(dev->backend_copy.status != NULL)
            {
                dev->backend_copy.status(dev, &ev);
            }
        }
        bool notified = false;
        err = hs_common_virtio_input_complete_zero_locked(q, &chain, &notified);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_input_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_input_active_update_locked(self);
    if(queue_index == 0u)
    {
        return hs_common_virtio_input_event_prefetch_locked(self);
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&self->base, 1u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_virtio_input_status_process_locked(self, q);
}

hs_common_virtio_error_t virtio_input_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(queue_index == 0u)
    {
        memset(self->evt_pool, 0, sizeof(self->evt_pool));
        self->evt_count = 0;
        self->seq_count = 0;
        self->seq_open_count = 0;
        memset(self->seq_type, 0, sizeof(self->seq_type));
        memset(self->seq_code, 0, sizeof(self->seq_code));
        memset(self->seq_value, 0, sizeof(self->seq_value));
        memset(self->seq_close, 0, sizeof(self->seq_close));
    }
    if(self->backend_copy.queue_reset != NULL)
    {
        self->backend_copy.queue_reset(self, (uint16_t)queue_index);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_suspend_result_t virtio_input_suspend_ready_cb(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || self->suspend_failed)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(suspend)
    {
        self->drain_for_suspend = 1;
        if(self->evt_count > 0)
        {
            return HS_COMMON_VIRTIO_SUSPEND_PENDING;
        }
        return HS_COMMON_VIRTIO_SUSPEND_READY;
    }
    self->drain_for_suspend = 0;
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

void virtio_input_reset_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL)
    {
        return;
    }
    if(self->active_cached && self->backend_copy.active != NULL)
    {
        self->backend_copy.active(self, false);
    }
    self->active_cached = 0;
    if(self->backend_copy.reset != NULL)
    {
        self->backend_copy.reset(self);
    }
    memset(self->evt_pool, 0, sizeof(self->evt_pool));
    self->evt_count = 0;
    self->seq_count = 0;
    self->seq_open_count = 0;
    memset(self->seq_type, 0, sizeof(self->seq_type));
    memset(self->seq_code, 0, sizeof(self->seq_code));
    memset(self->seq_value, 0, sizeof(self->seq_value));
    memset(self->seq_close, 0, sizeof(self->seq_close));
    self->dropped_count = 0;
    self->cfg_select = HS_COMMON_VIRTIO_INPUT_CFG_UNSET;
    self->cfg_subsel = 0;
    self->drain_for_suspend = 0;
    self->suspend_failed = 0;
}

hs_common_virtio_error_t virtio_input_loop_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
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
    hs_common_virtio_input_active_update_locked(self);
    if(drain)
    {
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&self->base, 0u);
        hs_common_virtio_error_t first_err = HS_COMMON_VIRTIO_OK;
        for(uint32_t i = 0; i < self->evt_count; i++)
        {
            if(q != NULL)
            {
                bool notified = false;
                hs_common_virtio_error_t err =
                        hs_common_virtio_input_complete_zero_locked(q, &self->evt_pool[i], &notified);
                if(err != HS_COMMON_VIRTIO_OK && first_err == HS_COMMON_VIRTIO_OK)
                {
                    first_err = err;
                }
            }
        }
        memset(self->evt_pool, 0, sizeof(self->evt_pool));
        self->evt_count = 0;
        self->drain_for_suspend = 0;
        return first_err;
    }
    hs_common_virtio_error_t err = hs_common_virtio_input_event_prefetch_locked(self);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_input_deliver_locked(self);
}

bool hs_common_virtio_input_event_push(hs_common_virtio_input_t *dev,
        uint16_t type, uint16_t code, uint32_t value)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = virtio_input_event_push_locked(dev, type, code, value);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_input_event_sequence_push(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_event_t *evs, size_t count)
{
    if(dev == NULL || (count > 0 && evs == NULL))
    {
        return false;
    }
    if(count == 0)
    {
        return true;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = true;
    for(size_t i = 0; i < count; i++)
    {
        if(!virtio_input_event_push_locked(dev, evs[i].type, evs[i].code,
                evs[i].value))
        {
            ok = false;
            break;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}
