/***************************************************************
 * Name:      virtio_gpio.c
 * Purpose:   实现virtio-gpio设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_gpio.h"
#include <string.h>

#define VIRTIO_GPIO_NO_SLOT 0xffffu

void hs_common_virtio_gpio_backend_set_irq_supported(
        hs_common_virtio_gpio_backend_t *backend, bool supported)
{
    if(backend != NULL)
    {
        backend->irq_supported = supported ? 1u : 0u;
    }
}

bool hs_common_virtio_gpio_backend_get_irq_supported(
        const hs_common_virtio_gpio_backend_t *backend)
{
    return backend != NULL && backend->irq_supported != 0;
}

static bool hs_common_virtio_gpio_names_valid(uint16_t ngpio, const uint8_t *names, uint32_t size)
{
    if(size == 0)
    {
        return names == NULL;
    }
    if(names == NULL || names[size - 1] != 0)
    {
        return false;
    }
    uint32_t nul_count = 0;
    for(uint32_t i = 0; i < size; i++)
    {
        if(names[i] == 0)
        {
            nul_count++;
        }
        else if(names[i] < 0x20u || names[i] > 0x7eu)
        {
            return false;
        }
    }
    if(nul_count != ngpio)
    {
        return false;
    }
    uint32_t start = 0;
    for(uint32_t i = 0; i < size; i++)
    {
        if(names[i] != 0)
        {
            continue;
        }
        uint32_t cur_len = i - start;
        if(cur_len > 0)
        {
            uint32_t prev_start = 0;
            for(uint32_t j = 0; j < start; j++)
            {
                if(names[j] != 0)
                {
                    continue;
                }
                uint32_t prev_len = j - prev_start;
                if(prev_len == cur_len &&
                   memcmp(names + prev_start, names + start, cur_len) == 0)
                {
                    return false;
                }
                prev_start = j + 1;
            }
        }
        start = i + 1;
    }
    return true;
}

static void hs_common_virtio_gpio_line_init(hs_common_virtio_gpio_line_t *line)
{
    memset(line, 0, sizeof(*line));
    line->direction = HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE;
    line->irq_type = HS_COMMON_VIRTIO_GPIO_IRQ_NONE;
    line->eventq_slot = VIRTIO_GPIO_NO_SLOT;
    line->irq_masked = 1;
}

static void hs_common_virtio_gpio_slots_clear(hs_common_virtio_gpio_t *dev)
{
    memset(dev->event_slots, 0, sizeof(dev->event_slots));
}

static hs_common_virtio_error_t hs_common_virtio_gpio_complete_chain_locked(
        hs_common_virtio_gpio_t *dev, uint32_t queue_index,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_device_queue_refresh_locked(&dev->base, queue_index);
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, queue_index);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.len = used_len;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.has_write = has_write ? 1u : 0u;
    return hs_common_virtio_queue_complete_locked(q, &c, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_gpio_write_byte_locked(
        hs_common_virtio_gpio_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t offset, uint8_t b)
{
    return hs_common_virtio_chain_write(chain, &dev->base.mem, offset, &b, 1, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_gpio_finish_normal_locked(
        hs_common_virtio_gpio_t *dev, const hs_common_virtio_chain_t *chain,
        uint8_t status, uint8_t value)
{
    uint64_t in_len = chain->writable_len;
    uint32_t used_len = 0;
    bool has_write = false;
    if(in_len >= 2)
    {
        uint8_t buf[2];
        buf[0] = status;
        buf[1] = value;
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, buf, sizeof(buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 2;
        has_write = true;
    }
    else if(in_len == 1)
    {
        hs_common_virtio_error_t err = hs_common_virtio_gpio_write_byte_locked(dev, chain, 0,
                HS_COMMON_VIRTIO_GPIO_ERR);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 1;
        has_write = true;
    }
    return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain, used_len, has_write);
}

static hs_common_virtio_error_t hs_common_virtio_gpio_finish_status_only_locked(
        hs_common_virtio_gpio_t *dev, const hs_common_virtio_chain_t *chain,
        uint8_t status)
{
    if(chain->writable_len >= 1)
    {
        hs_common_virtio_error_t err =
                hs_common_virtio_gpio_write_byte_locked(dev, chain, 0, status);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain, 1, true);
    }
    return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain, 0, false);
}

static void hs_common_virtio_gpio_abort_line_binding(hs_common_virtio_gpio_t *dev,
        uint32_t line_idx, uint8_t status)
{
    hs_common_virtio_gpio_line_t *line = &dev->lines[line_idx];
    uint16_t slot_idx = line->eventq_slot;
    if(slot_idx != VIRTIO_GPIO_NO_SLOT && slot_idx < HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX)
    {
        hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[slot_idx];
        if(slot->in_use)
        {
            slot->status = status;
            slot->done = 1;
            slot->bound = 0;
        }
    }
    line->eventq_slot = VIRTIO_GPIO_NO_SLOT;
    line->irq_masked = 1;
}

static bool hs_common_virtio_gpio_set_direction_backend(hs_common_virtio_gpio_t *dev,
        uint32_t line_idx, uint8_t new_direction)
{
    hs_common_virtio_gpio_line_t *line = &dev->lines[line_idx];
    hs_common_virtio_gpio_backend_t *b = &dev->backend_copy;
    uint8_t old_dir = line->direction;
    uint8_t old_out = line->output_value;
    uint8_t old_irq = line->irq_type;
    if(new_direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE)
    {
        if(!b->set_direction(dev, (uint16_t)line_idx,
                HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE))
        {
            return false;
        }
        if(old_irq != HS_COMMON_VIRTIO_GPIO_IRQ_NONE)
        {
            if(b->set_irq_type == NULL ||
               !b->set_irq_type(dev, (uint16_t)line_idx,
                       HS_COMMON_VIRTIO_GPIO_IRQ_NONE))
            {
                (void)b->set_direction(dev, (uint16_t)line_idx, old_dir);
                return false;
            }
        }
        line->direction = HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE;
        line->output_value = 0;
        line->irq_type = HS_COMMON_VIRTIO_GPIO_IRQ_NONE;
        line->irq_enabled = 0;
        line->irq_latched = 0;
        line->last_level = 0;
        line->pending_level_valid = 0;
        line->pending_level = 0;
        line->event_done = 0;
        hs_common_virtio_gpio_abort_line_binding(dev, line_idx,
                HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
        line->irq_masked = 1;
        return true;
    }
    if(new_direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT)
    {
        if(!b->set_direction(dev, (uint16_t)line_idx,
                HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT))
        {
            return false;
        }
        if(!b->set_value(dev, (uint16_t)line_idx, old_out))
        {
            (void)b->set_direction(dev, (uint16_t)line_idx, old_dir);
            return false;
        }
        if(old_irq != HS_COMMON_VIRTIO_GPIO_IRQ_NONE)
        {
            if(b->set_irq_type == NULL ||
               !b->set_irq_type(dev, (uint16_t)line_idx,
                       HS_COMMON_VIRTIO_GPIO_IRQ_NONE))
            {
                (void)b->set_value(dev, (uint16_t)line_idx, old_out);
                (void)b->set_direction(dev, (uint16_t)line_idx, old_dir);
                return false;
            }
        }
        line->direction = HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT;
        if(old_irq != HS_COMMON_VIRTIO_GPIO_IRQ_NONE ||
           line->eventq_slot != VIRTIO_GPIO_NO_SLOT)
        {
            hs_common_virtio_gpio_abort_line_binding(dev, line_idx,
                    HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
        }
        line->irq_type = HS_COMMON_VIRTIO_GPIO_IRQ_NONE;
        line->irq_enabled = 0;
        line->irq_latched = 0;
        line->irq_masked = 1;
        return true;
    }
    if(new_direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_IN)
    {
        if(!b->set_direction(dev, (uint16_t)line_idx,
                HS_COMMON_VIRTIO_GPIO_DIRECTION_IN))
        {
            return false;
        }
        if(old_dir == HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT &&
           old_irq != HS_COMMON_VIRTIO_GPIO_IRQ_NONE)
        {
            if(b->set_irq_type == NULL ||
               !b->set_irq_type(dev, (uint16_t)line_idx,
                       HS_COMMON_VIRTIO_GPIO_IRQ_NONE))
            {
                (void)b->set_direction(dev, (uint16_t)line_idx, old_dir);
                return false;
            }
            hs_common_virtio_gpio_abort_line_binding(dev, line_idx,
                    HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
            line->irq_type = HS_COMMON_VIRTIO_GPIO_IRQ_NONE;
            line->irq_enabled = 0;
            line->irq_latched = 0;
            line->irq_masked = 1;
        }
        line->direction = HS_COMMON_VIRTIO_GPIO_DIRECTION_IN;
        uint8_t lvl = 0;
        if(b->get_value(dev, (uint16_t)line_idx, &lvl))
        {
            line->last_level = lvl ? 1u : 0u;
        }
        return true;
    }
    return false;
}

static bool hs_common_virtio_gpio_irq_type_valid(uint32_t type)
{
    return type == HS_COMMON_VIRTIO_GPIO_IRQ_NONE ||
           type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING ||
           type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_FALLING ||
           type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_BOTH ||
           type == HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_HIGH ||
           type == HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_LOW;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_handle_request_locked(
        hs_common_virtio_gpio_t *dev, const hs_common_virtio_chain_t *chain)
{
    uint64_t out_len = chain->readable_len;
    uint64_t in_len = chain->writable_len;
    if(out_len < 8)
    {
        if(in_len >= 1)
        {
            return hs_common_virtio_gpio_finish_status_only_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR);
        }
        return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain, 0, false);
    }
    if(in_len == 0)
    {
        return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain, 0, false);
    }
    uint8_t req[8];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, req, sizeof(req), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t type = hs_common_virtio_decode_u16(req, false);
    uint16_t gpio = hs_common_virtio_decode_u16(req + 2, false);
    uint32_t value = hs_common_virtio_decode_u32(req + 4, false);
    if(type != HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES && in_len < 2)
    {
        return hs_common_virtio_gpio_finish_status_only_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_ERR);
    }
    if(type == HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES)
    {
        uint32_t names_size = dev->backend_copy.names_size;
        if(gpio != 0 || value != 0 || names_size == 0 ||
           in_len < (uint64_t)names_size + 1u)
        {
            return hs_common_virtio_gpio_finish_status_only_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR);
        }
        err = hs_common_virtio_gpio_write_byte_locked(dev, chain, 0, HS_COMMON_VIRTIO_GPIO_OK);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_chain_write(chain, &dev->base.mem, 1,
                dev->backend_copy.names, names_size, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_gpio_complete_chain_locked(dev, 0, chain,
                names_size + 1u, true);
    }
    if(gpio >= dev->backend_copy.ngpio)
    {
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_ERR, 0);
    }
    hs_common_virtio_gpio_line_t *line = &dev->lines[gpio];
    hs_common_virtio_gpio_backend_t *b = &dev->backend_copy;
    switch(type)
    {
    case HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION:
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_OK, line->direction);
    case HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION:
    {
        if(value > HS_COMMON_VIRTIO_GPIO_DIRECTION_IN)
        {
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR, 0);
        }
        bool ok = hs_common_virtio_gpio_set_direction_backend(dev, gpio, (uint8_t)value);
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                ok ? HS_COMMON_VIRTIO_GPIO_OK : HS_COMMON_VIRTIO_GPIO_ERR, 0);
    }
    case HS_COMMON_VIRTIO_GPIO_MSG_GET_VALUE:
    {
        uint8_t lvl = 0;
        if(!b->get_value(dev, gpio, &lvl))
        {
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR, 0);
        }
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_OK, lvl ? 1u : 0u);
    }
    case HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE:
    {
        if(value > 1)
        {
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR, 0);
        }
        uint8_t lvl = (uint8_t)value;
        if(line->direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT)
        {
            if(!b->set_value(dev, gpio, lvl))
            {
                return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                        HS_COMMON_VIRTIO_GPIO_ERR, 0);
            }
        }
        line->output_value = lvl;
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_OK, 0);
    }
    case HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE:
    {
        if(!hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                HS_COMMON_VIRTIO_GPIO_F_IRQ) ||
           !hs_common_virtio_gpio_irq_type_valid(value) ||
           line->direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT)
        {
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR, 0);
        }
        uint8_t type8 = (uint8_t)value; /* 已按完整 uint32_t 校验合法类型 */
        if(type8 == HS_COMMON_VIRTIO_GPIO_IRQ_NONE)
        {
            if(b->set_irq_type == NULL ||
               !b->set_irq_type(dev, gpio, HS_COMMON_VIRTIO_GPIO_IRQ_NONE))
            {
                return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                        HS_COMMON_VIRTIO_GPIO_ERR, 0);
            }
            line->irq_type = HS_COMMON_VIRTIO_GPIO_IRQ_NONE;
            line->irq_enabled = 0;
            line->irq_latched = 0;
            hs_common_virtio_gpio_abort_line_binding(dev, gpio,
                    HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
            line->irq_masked = 1;
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_OK, 0);
        }
        if(line->irq_type != HS_COMMON_VIRTIO_GPIO_IRQ_NONE)
        {
            if(line->irq_type != type8)
            {
                return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                        HS_COMMON_VIRTIO_GPIO_ERR, 0);
            }
            line->irq_latched = 0;
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_OK, 0);
        }
        if(b->set_irq_type == NULL ||
           !b->set_irq_type(dev, gpio, type8))
        {
            return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                    HS_COMMON_VIRTIO_GPIO_ERR, 0);
        }
        line->irq_type = type8;
        line->irq_enabled = 1;
        line->irq_latched = 0;
        line->irq_masked = 1;
        if(line->eventq_slot != VIRTIO_GPIO_NO_SLOT)
        {
            hs_common_virtio_gpio_abort_line_binding(dev, gpio,
                    HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
        }
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_OK, 0);
    }
    default:
        return hs_common_virtio_gpio_finish_normal_locked(dev, chain,
                HS_COMMON_VIRTIO_GPIO_ERR, 0);
    }
}

static int32_t hs_common_virtio_gpio_find_free_event_slot(hs_common_virtio_gpio_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX; i++)
    {
        if(!dev->event_slots[i].in_use)
        {
            return (int32_t)i;
        }
    }
    return -1;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_release_done_slots_locked(
        hs_common_virtio_gpio_t *dev)
{
    bool in_order = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_F_IN_ORDER);
    while(true)
    {
        int32_t min_idx = -1;
        uint32_t min_seq = 0;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX; i++)
        {
            hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[i];
            if(!slot->in_use)
            {
                continue;
            }
            if(min_idx < 0 || slot->seq < min_seq)
            {
                min_idx = (int32_t)i;
                min_seq = slot->seq;
            }
        }
        if(min_idx < 0)
        {
            break;
        }
        if(in_order)
        {
            if(!dev->event_slots[min_idx].done)
            {
                break;
            }
        }
        else
        {
            int32_t done_idx = -1;
            uint32_t done_seq = 0;
            for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX; i++)
            {
                hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[i];
                if(!slot->in_use || !slot->done)
                {
                    continue;
                }
                if(done_idx < 0 || slot->seq < done_seq)
                {
                    done_idx = (int32_t)i;
                    done_seq = slot->seq;
                }
            }
            if(done_idx < 0)
            {
                break;
            }
            min_idx = done_idx;
        }
        hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[min_idx];
        hs_common_virtio_chain_t chain = slot->chain;
        uint8_t status = slot->status;
        uint64_t in_len = chain.writable_len;
        uint32_t used_len = 0;
        bool has_write = false;
        if(in_len >= 1)
        {
            hs_common_virtio_error_t err =
                    hs_common_virtio_gpio_write_byte_locked(dev, &chain, 0, status);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = 1;
            has_write = true;
        }
        hs_common_virtio_error_t err = hs_common_virtio_gpio_complete_chain_locked(dev, 1,
                &chain, used_len, has_write);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        memset(slot, 0, sizeof(*slot));
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_process_eventq_locked(
        hs_common_virtio_gpio_t *dev, bool active)
{
    if(active)
    {
        hs_common_virtio_device_queue_refresh_locked(&dev->base, 1);
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, 1);
        if(q != NULL && q->size_max > 0 && q->role != 0 && q->flags.ready &&
           hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                   HS_COMMON_VIRTIO_GPIO_F_IRQ))
        {
            while(true)
            {
                int32_t si = hs_common_virtio_gpio_find_free_event_slot(dev);
                if(si < 0)
                {
                    break;
                }
                hs_common_virtio_chain_t chain;
                hs_common_virtio_error_t err =
                        hs_common_virtio_queue_pop_locked(q, &chain);
                if(err == HS_COMMON_VIRTIO_ERR_EMPTY ||
                   err == HS_COMMON_VIRTIO_ERR_STATE)
                {
                    break;
                }
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[si];
                memset(slot, 0, sizeof(*slot));
                slot->chain = chain;
                slot->seq = dev->event_seq_next++;
                slot->in_use = 1;
                slot->status = HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID;
                bool valid = chain.readable_len >= 2 && chain.writable_len >= 1;
                uint16_t gpio = 0;
                if(valid)
                {
                    uint8_t gbuf[2];
                    err = hs_common_virtio_chain_read(&chain, &dev->base.mem, 0,
                            gbuf, sizeof(gbuf), NULL);
                    if(err != HS_COMMON_VIRTIO_OK)
                    {
                        memset(slot, 0, sizeof(*slot));
                        return err;
                    }
                    gpio = hs_common_virtio_decode_u16(gbuf, false);
                    if(gpio >= dev->backend_copy.ngpio)
                    {
                        valid = false;
                    }
                }
                hs_common_virtio_gpio_line_t *line = NULL;
                if(valid)
                {
                    line = &dev->lines[gpio];
                    if(line->eventq_slot != VIRTIO_GPIO_NO_SLOT)
                    {
                        valid = false;
                    }
                }
                if(!valid)
                {
                    slot->status = HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID;
                    slot->done = 1;
                    continue;
                }
                slot->gpio = gpio;
                if(line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_NONE ||
                   line->direction == HS_COMMON_VIRTIO_GPIO_DIRECTION_OUT ||
                   !line->irq_enabled)
                {
                    line->irq_masked = 1;
                    slot->status = HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID;
                    slot->done = 1;
                    continue;
                }
                line->eventq_slot = (uint16_t)si;
                line->irq_masked = 0;
                slot->bound = 1;
                slot->done = 0;
            }
        }
        for(uint32_t i = 0; i < dev->backend_copy.ngpio; i++)
        {
            hs_common_virtio_gpio_line_t *line = &dev->lines[i];
            bool have_now = false;
            uint8_t now = line->last_level;
            if(line->pending_level_valid)
            {
                now = line->pending_level ? 1u : 0u;
                line->pending_level_valid = 0;
                have_now = true;
            }
            else if(dev->backend_copy.get_value != NULL)
            {
                uint8_t lvl = 0;
                if(dev->backend_copy.get_value(dev,
                        (uint16_t)i, &lvl))
                {
                    now = lvl ? 1u : 0u;
                    have_now = true;
                }
            }
            if(have_now && now != line->last_level)
            {
                bool rising = line->last_level == 0 && now == 1;
                bool falling = line->last_level == 1 && now == 0;
                if(line->irq_enabled)
                {
                    if((line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING && rising) ||
                       (line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_FALLING && falling) ||
                       (line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_BOTH &&
                        (rising || falling)))
                    {
                        line->irq_latched = 1;
                    }
                }
                line->last_level = now;
            }
        }
        for(uint32_t i = 0; i < dev->backend_copy.ngpio; i++)
        {
            hs_common_virtio_gpio_line_t *line = &dev->lines[i];
            if(line->eventq_slot == VIRTIO_GPIO_NO_SLOT || !line->irq_enabled)
            {
                continue;
            }
            uint16_t si = line->eventq_slot;
            if(si >= HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX ||
               !dev->event_slots[si].in_use || !dev->event_slots[si].bound)
            {
                line->eventq_slot = VIRTIO_GPIO_NO_SLOT;
                line->irq_masked = 1;
                continue;
            }
            bool deliver = false;
            if((line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING ||
                line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_FALLING ||
                line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_BOTH) &&
               line->irq_latched)
            {
                deliver = true;
            }
            else if(line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_HIGH &&
                    line->last_level == 1)
            {
                deliver = true;
            }
            else if(line->irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_LEVEL_LOW &&
                    line->last_level == 0)
            {
                deliver = true;
            }
            if(deliver)
            {
                hs_common_virtio_gpio_event_slot_t *slot = &dev->event_slots[si];
                slot->status = HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_VALID;
                slot->done = 1;
                slot->bound = 0;
                line->eventq_slot = VIRTIO_GPIO_NO_SLOT;
                line->irq_masked = 1;
                line->irq_latched = 0;
            }
        }
    }
    else
    {
        for(uint32_t i = 0; i < dev->backend_copy.ngpio; i++)
        {
            hs_common_virtio_gpio_line_t *line = &dev->lines[i];
            if(line->eventq_slot != VIRTIO_GPIO_NO_SLOT)
            {
                hs_common_virtio_gpio_abort_line_binding(dev, i,
                        HS_COMMON_VIRTIO_GPIO_IRQ_STATUS_INVALID);
            }
        }
    }
    return hs_common_virtio_gpio_release_done_slots_locked(dev);
}

static hs_common_virtio_error_t hs_common_virtio_gpio_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    if(d->backend_copy.irq_supported &&
       d->backend_copy.set_irq_type != NULL)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_GPIO_F_IRQ);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_gpio_config_size_get(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return 8u;
}

static bool hs_common_virtio_gpio_config_read(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || buf == NULL || offset > 8u || len > 8u - offset)
    {
        return false;
    }
    uint8_t snap[8];
    memset(snap, 0, sizeof(snap));
    hs_common_virtio_encode_u16(snap, d->backend_copy.ngpio, legacy_native);
    hs_common_virtio_encode_u32(snap + 4, d->backend_copy.names_size, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool hs_common_virtio_gpio_config_write(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

static uint32_t hs_common_virtio_gpio_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return 0;
    }
    if(index == 0)
    {
        return HS_COMMON_VIRTIO_GPIO_REQUESTQ_SIZE_MAX;
    }
    if(index == 1)
    {
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_GPIO_F_IRQ) ?
                HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX : 0u;
    }
    return 0;
}

static uint32_t hs_common_virtio_gpio_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return 0;
    }
    if(index == 0)
    {
        return 1;
    }
    if(index == 1)
    {
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_GPIO_F_IRQ) ? 2u : 0u;
    }
    return 0;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 1)
    {
        if(!hs_common_virtio_device_feature_negotiated_locked(&d->base,
                HS_COMMON_VIRTIO_GPIO_F_IRQ))
        {
            return HS_COMMON_VIRTIO_ERR_QUEUE;
        }
        d->event_work_pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_device_queue_refresh_locked(&d->base, 0);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&d->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(true)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err =
                hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY ||
           err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_gpio_handle_request_locked(d, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1)
    {
        for(uint32_t i = 0; i < d->backend_copy.ngpio; i++)
        {
            hs_common_virtio_gpio_line_t *line = &d->lines[i];
            line->eventq_slot = VIRTIO_GPIO_NO_SLOT;
            line->irq_masked = 1;
            line->pending_level_valid = 0;
            line->pending_level = 0;
            line->irq_latched = 0;
            line->event_done = 0;
            line->irq_enabled = (line->irq_type != HS_COMMON_VIRTIO_GPIO_IRQ_NONE) ? 1u : 0u;
        }
        hs_common_virtio_gpio_slots_clear(d);
        d->event_work_pending = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

static void hs_common_virtio_gpio_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < d->backend_copy.ngpio; i++)
    {
        hs_common_virtio_gpio_line_t *line = &d->lines[i];
        if(line->irq_type != HS_COMMON_VIRTIO_GPIO_IRQ_NONE &&
           d->backend_copy.set_irq_type != NULL)
        {
            (void)d->backend_copy.set_irq_type(d,
                    (uint16_t)i, HS_COMMON_VIRTIO_GPIO_IRQ_NONE);
        }
        if(line->direction != HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE)
        {
            (void)d->backend_copy.set_direction(d,
                    (uint16_t)i, HS_COMMON_VIRTIO_GPIO_DIRECTION_NONE);
        }
        hs_common_virtio_gpio_line_init(line);
    }
    if(d->backend_copy.reset != NULL)
    {
        d->backend_copy.reset(d);
    }
    hs_common_virtio_gpio_slots_clear(d);
    d->event_seq_next = 0;
    d->event_work_pending = 0;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    return hs_common_virtio_gpio_process_eventq_locked(d, active);
}

static hs_common_virtio_suspend_result_t hs_common_virtio_gpio_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_EVENTQ_SIZE_MAX; i++)
    {
        if(d->event_slots[i].in_use)
        {
            return HS_COMMON_VIRTIO_SUSPEND_PENDING;
        }
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_gpio_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL || d->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_gpio_backend_t *b = d->backend;
    if(b->ngpio == 0 || b->ngpio > HS_COMMON_VIRTIO_GPIO_MAX_LINES ||
       b->get_value == NULL || b->set_value == NULL ||
       b->set_direction == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->irq_supported && b->set_irq_type == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_gpio_names_valid(b->ngpio, b->names, b->names_size))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *b;
    d->backend = &d->backend_copy;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_MAX_LINES; i++)
    {
        hs_common_virtio_gpio_line_init(&d->lines[i]);
    }
    hs_common_virtio_gpio_slots_clear(d);
    d->event_seq_next = 0;
    d->event_work_pending = 0;
    d->reserved_flags = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_gpio_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_gpio_t *d = (hs_common_virtio_gpio_t *)dev;
    if(d == NULL)
    {
        return;
    }
    hs_common_virtio_gpio_slots_clear(d);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_GPIO_MAX_LINES; i++)
    {
        hs_common_virtio_gpio_line_init(&d->lines[i]);
    }
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_gpio_notify_level_locked(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level)
{
    if(dev == NULL || gpio >= dev->backend_copy.ngpio)
    {
        return;
    }
    hs_common_virtio_gpio_line_t *line = &dev->lines[gpio];
    line->pending_level = level ? 1u : 0u;
    line->pending_level_valid = 1;
}

void hs_common_virtio_gpio_notify_level(hs_common_virtio_gpio_t *dev,
        uint16_t gpio, uint8_t level)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_gpio_notify_level_locked(dev, gpio, level);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_gpio_get_size(void)
{
    return sizeof(hs_common_virtio_gpio_t);
}

hs_common_virtio_error_t hs_common_virtio_gpio_init(hs_common_virtio_gpio_t *dev,
        const hs_common_virtio_gpio_backend_t *backend,
        const hs_common_virtio_gpio_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_GPIO;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 8;
    ops->queue_count_max = 2;
    ops->get_features = hs_common_virtio_gpio_get_features;
    ops->validate_features = hs_common_virtio_gpio_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = hs_common_virtio_gpio_config_size_get;
    ops->config_read = hs_common_virtio_gpio_config_read;
    ops->config_write = hs_common_virtio_gpio_config_write;
    ops->queue_size_max_get = hs_common_virtio_gpio_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_gpio_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_gpio_queue_notify;
    ops->queue_reset = hs_common_virtio_gpio_queue_reset;
    ops->suspend_ready = hs_common_virtio_gpio_suspend_ready;
    ops->reset = hs_common_virtio_gpio_reset;
    ops->loop = hs_common_virtio_gpio_loop_internal;
    ops->init = hs_common_virtio_gpio_ops_init;
    ops->deinit = hs_common_virtio_gpio_ops_deinit;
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

void hs_common_virtio_gpio_deinit(hs_common_virtio_gpio_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_gpio_loop(hs_common_virtio_gpio_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_gpio_runtime_init(hs_common_virtio_gpio_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_gpio_runtime_set_io(hs_common_virtio_gpio_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL)
    {
        return;
    }
    if(mem != NULL)
    {
        runtime->mem = *mem;
    }
    else
    {
        hs_common_virtio_guest_mem_init(&runtime->mem);
    }
    if(lock != NULL)
    {
        runtime->lock = *lock;
    }
    else
    {
        hs_common_virtio_lock_init(&runtime->lock);
    }
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_gpio_runtime_get_io(const hs_common_virtio_gpio_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL)
        {
            *mem = runtime->mem;
        }
        else
        {
            hs_common_virtio_guest_mem_init(mem);
        }
    }
    if(lock != NULL)
    {
        if(runtime != NULL)
        {
            *lock = runtime->lock;
        }
        else
        {
            hs_common_virtio_lock_init(lock);
        }
    }
    if(irq != NULL)
    {
        *irq = runtime != NULL ? runtime->irq : NULL;
    }
    if(irq_usr != NULL)
    {
        *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
    }
}

void hs_common_virtio_gpio_runtime_set_transport_version(hs_common_virtio_gpio_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_gpio_runtime_get_transport_version(const hs_common_virtio_gpio_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_gpio_backend_init(hs_common_virtio_gpio_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_gpio_backend_set_usr(hs_common_virtio_gpio_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_gpio_backend_get_usr(
        const hs_common_virtio_gpio_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_gpio_backend_set_config(hs_common_virtio_gpio_backend_t *backend,
        uint16_t ngpio, const uint8_t *names, uint32_t names_size)
{
    if(backend == NULL)
    {
        return;
    }
    backend->ngpio = ngpio;
    backend->names = names;
    backend->names_size = names_size;
}

void hs_common_virtio_gpio_backend_get_config(
        const hs_common_virtio_gpio_backend_t *backend, uint16_t *ngpio,
        const uint8_t **names, uint32_t *names_size)
{
    if(ngpio != NULL)
    {
        *ngpio = backend != NULL ? backend->ngpio : 0u;
    }
    if(names != NULL)
    {
        *names = backend != NULL ? backend->names : NULL;
    }
    if(names_size != NULL)
    {
        *names_size = backend != NULL ? backend->names_size : 0u;
    }
}

void hs_common_virtio_gpio_backend_set_io_callbacks(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (*set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (*set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction))
{
    if(backend == NULL)
    {
        return;
    }
    backend->get_value = get_value;
    backend->set_value = set_value;
    backend->set_direction = set_direction;
}

void hs_common_virtio_gpio_backend_get_io_callbacks(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**get_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level),
        bool (**set_value)(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level),
        bool (**set_direction)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t direction))
{
    if(get_value != NULL)
    {
        *get_value = backend != NULL ? backend->get_value : NULL;
    }
    if(set_value != NULL)
    {
        *set_value = backend != NULL ? backend->set_value : NULL;
    }
    if(set_direction != NULL)
    {
        *set_direction = backend != NULL ? backend->set_direction : NULL;
    }
}

void hs_common_virtio_gpio_backend_set_irq_callback(
        hs_common_virtio_gpio_backend_t *backend,
        bool (*set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type))
{
    if(backend == NULL)
    {
        return;
    }
    backend->set_irq_type = set_irq_type;
}

void hs_common_virtio_gpio_backend_get_irq_callback(
        const hs_common_virtio_gpio_backend_t *backend,
        bool (**set_irq_type)(hs_common_virtio_gpio_t *dev, uint16_t gpio,
                uint8_t irq_type))
{
    if(set_irq_type != NULL)
    {
        *set_irq_type = backend != NULL ? backend->set_irq_type : NULL;
    }
}

void hs_common_virtio_gpio_backend_set_lifecycle(
        hs_common_virtio_gpio_backend_t *backend,
        void (*reset)(hs_common_virtio_gpio_t *dev),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_gpio_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_gpio_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->reset = reset;
    backend->suspend = suspend;
    backend->deinit = deinit;
}

void hs_common_virtio_gpio_backend_get_lifecycle(
        const hs_common_virtio_gpio_backend_t *backend,
        void (**reset)(hs_common_virtio_gpio_t *dev),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_gpio_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_gpio_t *dev))
{
    if(reset != NULL)
    {
        *reset = backend != NULL ? backend->reset : NULL;
    }
    if(suspend != NULL)
    {
        *suspend = backend != NULL ? backend->suspend : NULL;
    }
    if(deinit != NULL)
    {
        *deinit = backend != NULL ? backend->deinit : NULL;
    }
}

