/***************************************************************
 * Name:      virtio_can.c
 * Purpose:   实现virtio-can设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_can.h"
#include <string.h>

void hs_common_virtio_can_backend_set_supports_classic(
        hs_common_virtio_can_backend_t *backend, bool supported)
{
    if(backend != NULL) backend->supports_classic = supported ? 1u : 0u;
}
void hs_common_virtio_can_backend_set_supports_fd(
        hs_common_virtio_can_backend_t *backend, bool supported)
{
    if(backend != NULL) backend->supports_fd = supported ? 1u : 0u;
}
void hs_common_virtio_can_backend_set_supports_rtr(
        hs_common_virtio_can_backend_t *backend, bool supported)
{
    if(backend != NULL) backend->supports_rtr_frames = supported ? 1u : 0u;
}
void hs_common_virtio_can_backend_set_supports_late_tx_ack(
        hs_common_virtio_can_backend_t *backend, bool supported)
{
    if(backend != NULL) backend->supports_late_tx_ack = supported ? 1u : 0u;
}
bool hs_common_virtio_can_backend_get_supports_classic(
        const hs_common_virtio_can_backend_t *backend)
{
    return backend != NULL && backend->supports_classic != 0;
}
bool hs_common_virtio_can_backend_get_supports_fd(
        const hs_common_virtio_can_backend_t *backend)
{
    return backend != NULL && backend->supports_fd != 0;
}
bool hs_common_virtio_can_backend_get_supports_rtr(
        const hs_common_virtio_can_backend_t *backend)
{
    return backend != NULL && backend->supports_rtr_frames != 0;
}
bool hs_common_virtio_can_backend_get_supports_late_tx_ack(
        const hs_common_virtio_can_backend_t *backend)
{
    return backend != NULL && backend->supports_late_tx_ack != 0;
}

static uint64_t virtio_can_next_token(hs_common_virtio_can_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static void virtio_can_clear_tx_slots(hs_common_virtio_can_t *dev)
{
    memset(dev->tx_slots, 0, sizeof(dev->tx_slots));
    dev->tx_head = dev->tx_tail = dev->tx_count = 0;
    dev->tx_wait = 0;
}

static void virtio_can_clear_rx_slots(hs_common_virtio_can_t *dev)
{
    memset(dev->rx_slots, 0, sizeof(dev->rx_slots));
    dev->rx_head = dev->rx_tail = dev->rx_count = 0;
}

static void virtio_can_clear_control_slots(hs_common_virtio_can_t *dev)
{
    memset(dev->control_slots, 0, sizeof(dev->control_slots));
    dev->control_head = dev->control_tail = dev->control_count = 0;
    dev->ctrl_wait = 0;
}

static bool virtio_can_operational_locked(const hs_common_virtio_can_t *dev)
{
    bool classic = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    bool fd = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_CAN_FD);
    bool rtr = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES);
    return (classic || fd) && (!rtr || classic);
}

static bool virtio_can_frame_valid(const hs_common_virtio_can_t *dev,
        const hs_common_virtio_can_frame_t *frame)
{
    uint32_t flags = frame->flags;
    if((flags & ~(HS_COMMON_VIRTIO_CAN_FLAGS_RTR |
                  HS_COMMON_VIRTIO_CAN_FLAGS_FD |
                  HS_COMMON_VIRTIO_CAN_FLAGS_EXTENDED)) != 0)
    {
        return false;
    }
    if((frame->can_id & 0xE0000000u) != 0)
    {
        return false;
    }
    bool extended = (flags & HS_COMMON_VIRTIO_CAN_FLAGS_EXTENDED) != 0;
    if(!extended && frame->can_id > 0x7FFu)
    {
        return false;
    }
    bool rtr = (flags & HS_COMMON_VIRTIO_CAN_FLAGS_RTR) != 0;
    bool fd_flag = (flags & HS_COMMON_VIRTIO_CAN_FLAGS_FD) != 0;
    uint16_t len = frame->length;
    bool classic = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    bool fd = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_CAN_FD);
    bool rtr_f = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES);
    if(rtr)
    {
        if(!rtr_f || !classic || fd_flag || len > 8)
        {
            return false;
        }
    }
    else if(fd_flag)
    {
        if(!fd || len > 64)
        {
            return false;
        }
    }
    else
    {
        if(!classic || len > 8)
        {
            return false;
        }
    }
    uint8_t dlc = frame->reserved_classic_dlc;
    if(rtr || !fd_flag)
    {
        if(len == 8)
        {
            if(!(dlc == 0 || (dlc >= 8 && dlc <= 15)))
            {
                return false;
            }
        }
        else if(dlc != 0)
        {
            return false;
        }
    }
    else if(dlc != 0)
    {
        return false;
    }
    return true;
}

static hs_common_virtio_error_t virtio_can_tx_finish_head_locked(
        hs_common_virtio_can_t *dev, uint8_t result)
{
    if(dev->tx_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[dev->tx_head];
    hs_common_virtio_chain_t chain = slot->chain;
    uint64_t in_len = chain.writable_len;
    uint32_t used_len = 0;
    bool has_write = false;
    if(in_len >= 1)
    {
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                &dev->base.mem, 0, &result, 1, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 1;
        has_write = true;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id;
    c.len = used_len;
    c.ndescs = chain.ndescs;
    c.seq = chain.seq;
    c.has_write = has_write ? 1u : 0u;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(slot, 0, sizeof(*slot));
    dev->tx_head = (dev->tx_head + 1u) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
    dev->tx_count--;
    dev->tx_wait = 0;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_control_finish_head_locked(
        hs_common_virtio_can_t *dev, uint8_t result, bool write_result)
{
    if(dev->control_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_can_control_slot_t *slot = &dev->control_slots[dev->control_head];
    hs_common_virtio_chain_t chain = slot->chain;
    uint64_t in_len = chain.writable_len;
    uint32_t used_len = 0;
    bool has_write = false;
    if(write_result && in_len >= 1)
    {
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                &dev->base.mem, 0, &result, 1, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 1;
        has_write = true;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 2);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id;
    c.len = used_len;
    c.ndescs = chain.ndescs;
    c.seq = chain.seq;
    c.has_write = has_write ? 1u : 0u;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(slot, 0, sizeof(*slot));
    dev->control_head = (dev->control_head + 1u) %
            HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
    dev->control_count--;
    dev->ctrl_wait = 0;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_rx_finish_head_locked(
        hs_common_virtio_can_t *dev, uint32_t used_len, bool has_write)
{
    if(dev->rx_count == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_can_rx_slot_t *slot = &dev->rx_slots[dev->rx_head];
    hs_common_virtio_chain_t chain = slot->chain;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id;
    c.len = used_len;
    c.ndescs = chain.ndescs;
    c.seq = chain.seq;
    c.has_write = has_write ? 1u : 0u;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(slot, 0, sizeof(*slot));
    dev->rx_head = (dev->rx_head + 1u) % HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX;
    dev->rx_count--;
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_can_status_busoff_set_locked(hs_common_virtio_can_t *dev)
{
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->status_busoff = 1;
        dev->pending_status_busoff_set = 0;
        dev->pending_status_busoff_clear = 0;
        (void)hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    else
    {
        dev->pending_status_busoff_set = 1;
        dev->pending_status_busoff_clear = 0;
    }
}

static void virtio_can_status_busoff_clear_locked(hs_common_virtio_can_t *dev)
{
    if(!dev->status_busoff)
    {
        return;
    }
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->status_busoff = 0;
        dev->pending_status_busoff_set = 0;
        dev->pending_status_busoff_clear = 0;
        (void)hs_common_virtio_device_config_changed_locked(&dev->base, false);
    }
    else
    {
        dev->pending_status_busoff_clear = 1;
        dev->pending_status_busoff_set = 0;
    }
}

static void virtio_can_apply_pending_status_locked(hs_common_virtio_can_t *dev)
{
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return;
    }
    if(dev->pending_status_busoff_set)
    {
        dev->pending_status_busoff_set = 0;
        dev->pending_status_busoff_clear = 0;
        dev->status_busoff = 1;
        (void)hs_common_virtio_device_config_changed_locked(&dev->base, true);
    }
    else if(dev->pending_status_busoff_clear)
    {
        dev->pending_status_busoff_clear = 0;
        if(dev->status_busoff)
        {
            dev->status_busoff = 0;
            (void)hs_common_virtio_device_config_changed_locked(&dev->base, false);
        }
    }
}

static void virtio_can_cancel_pending_tx_locked(hs_common_virtio_can_t *dev)
{
    for(uint32_t i = 0; i < dev->tx_count; i++)
    {
        uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
        hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[idx];
        if(slot->token != 0 &&
           (slot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED ||
            slot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK))
        {
            if(dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
            }
            slot->token = 0;
        }
        slot->cancelled = 1;
        slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
        slot->done = 1;
    }
}

static hs_common_virtio_error_t virtio_can_tx_parse_locked(
        hs_common_virtio_can_t *dev, const hs_common_virtio_chain_t *chain,
        hs_common_virtio_can_frame_t *frame, uint8_t sdu[64], bool *valid)
{
    *valid = false;
    memset(frame, 0, sizeof(*frame));
    memset(sdu, 0, 64);
    uint64_t out_len = chain->readable_len;
    if(out_len < 16)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint8_t hdr[16];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t msg_type = hs_common_virtio_decode_u16(hdr, false);
    uint16_t length = hs_common_virtio_decode_u16(hdr + 2, false);
    uint8_t dlc = hdr[4];
    uint8_t padding = hdr[5];
    uint16_t xl_priority = hs_common_virtio_decode_u16(hdr + 6, false);
    uint32_t flags = hs_common_virtio_decode_u32(hdr + 8, false);
    uint32_t can_id = hs_common_virtio_decode_u32(hdr + 12, false);
    if(msg_type != HS_COMMON_VIRTIO_CAN_MSG_TX)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    frame->length = length;
    frame->reserved_classic_dlc = dlc;
    frame->padding = padding;
    frame->reserved_xl_priority = xl_priority;
    frame->flags = flags;
    frame->can_id = can_id;
    if(!virtio_can_frame_valid(dev, frame))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(out_len < (uint64_t)16u + (uint64_t)length)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(length > 0)
    {
        err = hs_common_virtio_chain_read(chain, &dev->base.mem, 16,
                sdu, length, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    *valid = true;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_process_tx_locked(hs_common_virtio_can_t *dev,
        bool active)
{
    while(dev->tx_count > 0)
    {
        hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[dev->tx_head];
        if(slot->done || slot->cancelled)
        {
            uint8_t result = slot->cancelled ? HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK :
                    slot->result;
            hs_common_virtio_error_t err =
                    virtio_can_tx_finish_head_locked(dev, result);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(slot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED ||
           slot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK)
        {
            dev->tx_wait = 1;
            break;
        }
        if(!active)
        {
            slot->cancelled = 1;
            slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
            continue;
        }
        if(slot->reject_at_submit ||
           dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED ||
           dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTING)
        {
            hs_common_virtio_error_t err = virtio_can_tx_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING)
        {
            dev->tx_wait = 1;
            break;
        }
        if(dev->state != HS_COMMON_VIRTIO_CAN_STATE_STARTED)
        {
            hs_common_virtio_error_t err = virtio_can_tx_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(slot->chain.writable_len == 0)
        {
            hs_common_virtio_error_t err = virtio_can_tx_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        hs_common_virtio_can_frame_t frame;
        uint8_t sdu[64];
        bool valid = false;
        hs_common_virtio_error_t err =
                virtio_can_tx_parse_locked(dev, &slot->chain, &frame, sdu, &valid);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(!valid)
        {
            err = virtio_can_tx_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint64_t token = virtio_can_next_token(dev);
        slot->token = token;
        slot->generation = dev->priv_generation;
        slot->state = HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED;
        slot->done = 0;
        slot->cancelled = 0;
        slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
        slot->frame = frame;
        memcpy(slot->sdu, sdu, sizeof(slot->sdu));
        dev->tx_wait = 1;
        hs_common_virtio_can_backend_result_t res = dev->backend_copy.transmit(
                dev->backend_copy.usr, token, slot, &slot->frame, slot->sdu);
        if(res == HS_COMMON_VIRTIO_CAN_BACKEND_PENDING)
        {
            dev->tx_wait = 1;
            break;
        }
        if(res == HS_COMMON_VIRTIO_CAN_BACKEND_OK)
        {
            if(hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                    HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK))
            {
                slot->state = HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK;
                dev->tx_wait = 1;
                break;
            }
            err = virtio_can_tx_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_OK);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        err = virtio_can_tx_finish_head_locked(dev,
                HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        continue;
    }
    if(dev->tx_count == 0)
    {
        dev->tx_wait = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_process_control_locked(
        hs_common_virtio_can_t *dev, bool active)
{
    while(dev->control_count > 0)
    {
        hs_common_virtio_can_control_slot_t *slot =
                &dev->control_slots[dev->control_head];
        if(slot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL)
        {
            if(!slot->done)
            {
                dev->ctrl_wait = 1;
                break;
            }
            if(!slot->forced)
            {
                if(slot->msg_type == HS_COMMON_VIRTIO_CAN_CTRL_START)
                {
                    if(slot->result == HS_COMMON_VIRTIO_CAN_RESULT_OK)
                    {
                        dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTED;
                        virtio_can_status_busoff_clear_locked(dev);
                    }
                    else
                    {
                        dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
                    }
                }
                else if(slot->msg_type == HS_COMMON_VIRTIO_CAN_CTRL_STOP)
                {
                    if(slot->result == HS_COMMON_VIRTIO_CAN_RESULT_OK)
                    {
                        dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
                        virtio_can_cancel_pending_tx_locked(dev);
                    }
                    else
                    {
                        dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTED;
                    }
                }
            }
            uint8_t result = slot->result;
            hs_common_virtio_error_t err =
                    virtio_can_control_finish_head_locked(dev, result, true);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(!active)
        {
            hs_common_virtio_error_t err =
                    virtio_can_control_finish_head_locked(dev,
                            HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, true);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint64_t out_len = slot->chain.readable_len;
        uint64_t in_len = slot->chain.writable_len;
        if(in_len == 0)
        {
            hs_common_virtio_error_t err =
                    virtio_can_control_finish_head_locked(dev,
                            HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(out_len < 2)
        {
            hs_common_virtio_error_t err =
                    virtio_can_control_finish_head_locked(dev,
                            HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, true);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t mbuf[2];
        hs_common_virtio_error_t err = hs_common_virtio_chain_read(&slot->chain,
                &dev->base.mem, 0, mbuf, sizeof(mbuf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        slot->msg_type = hs_common_virtio_decode_u16(mbuf, false);
        if(slot->msg_type != HS_COMMON_VIRTIO_CAN_CTRL_START &&
           slot->msg_type != HS_COMMON_VIRTIO_CAN_CTRL_STOP)
        {
            err = virtio_can_control_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, true);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(slot->msg_type == HS_COMMON_VIRTIO_CAN_CTRL_START)
        {
            if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTED)
            {
                err = virtio_can_control_finish_head_locked(dev,
                        HS_COMMON_VIRTIO_CAN_RESULT_OK, true);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                continue;
            }
            if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED)
            {
                uint64_t token = virtio_can_next_token(dev);
                slot->token = token;
                slot->generation = dev->priv_generation;
                slot->state = HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL;
                slot->done = 0;
                slot->forced = 0;
                slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
                dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTING;
                dev->ctrl_wait = 1;
                hs_common_virtio_can_backend_result_t res =
                        dev->backend_copy.start(dev->backend_copy.usr, token, slot);
                if(res == HS_COMMON_VIRTIO_CAN_BACKEND_PENDING)
                {
                    break;
                }
                if(res == HS_COMMON_VIRTIO_CAN_BACKEND_OK)
                {
                    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTED;
                    virtio_can_status_busoff_clear_locked(dev);
                    slot->result = HS_COMMON_VIRTIO_CAN_RESULT_OK;
                }
                else
                {
                    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
                    slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
                }
                slot->done = 1;
                slot->forced = 1;
                err = virtio_can_control_finish_head_locked(dev, slot->result, true);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                continue;
            }
            err = virtio_can_control_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, true);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        if(slot->msg_type == HS_COMMON_VIRTIO_CAN_CTRL_STOP)
        {
            if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED)
            {
                err = virtio_can_control_finish_head_locked(dev,
                        HS_COMMON_VIRTIO_CAN_RESULT_OK, true);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                continue;
            }
            if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTED)
            {
                uint64_t token = virtio_can_next_token(dev);
                slot->token = token;
                slot->generation = dev->priv_generation;
                slot->state = HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL;
                slot->done = 0;
                slot->forced = 0;
                slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
                dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPING;
                dev->ctrl_wait = 1;
                hs_common_virtio_can_backend_result_t res =
                        dev->backend_copy.stop(dev->backend_copy.usr, token, slot);
                if(res == HS_COMMON_VIRTIO_CAN_BACKEND_PENDING)
                {
                    break;
                }
                if(res == HS_COMMON_VIRTIO_CAN_BACKEND_OK)
                {
                    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
                    virtio_can_cancel_pending_tx_locked(dev);
                    slot->result = HS_COMMON_VIRTIO_CAN_RESULT_OK;
                }
                else
                {
                    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTED;
                    slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
                }
                slot->done = 1;
                slot->forced = 1;
                err = virtio_can_control_finish_head_locked(dev, slot->result, true);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                continue;
            }
            err = virtio_can_control_finish_head_locked(dev,
                    HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK, true);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_process_rx_locked(hs_common_virtio_can_t *dev,
        bool active)
{
    if(!active)
    {
        while(dev->rx_count > 0)
        {
            hs_common_virtio_error_t err = virtio_can_rx_finish_head_locked(dev, 0, false);
            if(err != HS_COMMON_VIRTIO_OK) return err;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->state != HS_COMMON_VIRTIO_CAN_STATE_STARTED)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t attempts = 0;
    while(dev->rx_count > 0)
    {
        hs_common_virtio_can_rx_slot_t *slot = &dev->rx_slots[dev->rx_head];
        uint64_t in_len = slot->chain.writable_len;
        if(in_len < 16)
        {
            hs_common_virtio_error_t err =
                    virtio_can_rx_finish_head_locked(dev, 0, false);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            continue;
        }
        if(dev->rx_pending_valid)
        {
            uint32_t need = (uint32_t)16u + dev->rx_pending.length;
            if(in_len < (uint64_t)need)
            {
                hs_common_virtio_error_t err =
                        virtio_can_rx_finish_head_locked(dev, 0, false);
                if(err != HS_COMMON_VIRTIO_OK) return err;
                continue;
            }
            uint8_t hdr[16];
            memset(hdr, 0, sizeof(hdr));
            hs_common_virtio_encode_u16(hdr, HS_COMMON_VIRTIO_CAN_MSG_RX, false);
            hs_common_virtio_encode_u16(hdr + 2, dev->rx_pending.length, false);
            hdr[4] = dev->rx_pending.reserved_classic_dlc;
            hdr[5] = 0;
            hs_common_virtio_encode_u16(hdr + 6, 0, false);
            hs_common_virtio_encode_u32(hdr + 8, dev->rx_pending.flags, false);
            hs_common_virtio_encode_u32(hdr + 12, dev->rx_pending.can_id, false);
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(&slot->chain,
                    &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            if(dev->rx_pending.length > 0)
            {
                err = hs_common_virtio_chain_write(&slot->chain, &dev->base.mem,
                        16, dev->rx_pending_data, dev->rx_pending.length, NULL);
                if(err != HS_COMMON_VIRTIO_OK) return err;
            }
            err = virtio_can_rx_finish_head_locked(dev, need, true);
            if(err != HS_COMMON_VIRTIO_OK) return err;
            dev->rx_pending_valid = 0;
            dev->rx_pending_len = 0;
            continue;
        }
        hs_common_virtio_can_frame_t frame;
        memset(&frame, 0, sizeof(frame));
        uint8_t data[64];
        memset(data, 0, sizeof(data));
        size_t len = 0;
        bool got = dev->backend_copy.receive(dev->backend_copy.usr, slot,
                &frame, data, sizeof(data), &len);
        if(!got)
        {
            break;
        }
        if(len == 0 && frame.length > 0)
        {
            len = frame.length;
        }
        if(len > 64 || frame.length > 64)
        {
            attempts++;
            if(attempts >= 8) break;
            continue;
        }
        if(frame.length == 0 && len > 0)
        {
            frame.length = (uint16_t)len;
        }
        if(frame.length > len || !virtio_can_frame_valid(dev, &frame))
        {
            attempts++;
            if(attempts >= 8) break;
            continue;
        }
        dev->rx_pending = frame;
        dev->rx_pending_len = frame.length;
        if(frame.length > 0)
        {
            memcpy(dev->rx_pending_data, data, frame.length);
        }
        dev->rx_pending_valid = 1;
    }
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_can_handle_busoff_locked(hs_common_virtio_can_t *dev, bool active)
{
    if(!dev->busoff_pending)
    {
        return;
    }
    dev->busoff_pending = 0;
    if(dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTED ||
       dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTING ||
       dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING)
    {
        dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
        virtio_can_cancel_pending_tx_locked(dev);
        if(dev->control_count > 0)
        {
            hs_common_virtio_can_control_slot_t *cslot =
                    &dev->control_slots[dev->control_head];
            if(cslot->state == HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL && !cslot->done)
            {
                if(cslot->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev->backend_copy.usr, cslot->token, cslot);
                }
                cslot->token = 0;
                cslot->result = (cslot->msg_type == HS_COMMON_VIRTIO_CAN_CTRL_STOP) ?
                        HS_COMMON_VIRTIO_CAN_RESULT_OK : HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
                cslot->done = 1;
                cslot->forced = 1;
                dev->ctrl_wait = 0;
            }
        }
        if(active && hs_common_virtio_device_config_update_allowed_locked(&dev->base))
        {
            virtio_can_status_busoff_set_locked(dev);
        }
        else
        {
            dev->pending_status_busoff_set = 1;
            dev->pending_status_busoff_clear = 0;
        }
    }
}

static hs_common_virtio_error_t virtio_can_refresh_generations_locked(
        hs_common_virtio_can_t *dev)
{
    (void)dev;
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_can_update_other_generations_locked(hs_common_virtio_can_t *dev)
{
    for(uint32_t i = 0; i < dev->tx_count; i++)
    {
        uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
        dev->tx_slots[idx].generation = dev->priv_generation;
    }
    for(uint32_t i = 0; i < dev->control_count; i++)
    {
        uint32_t idx = (dev->control_head + i) % HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
        dev->control_slots[idx].generation = dev->priv_generation;
    }
    (void)virtio_can_refresh_generations_locked(dev);
}

static bool virtio_can_tx_slot_active(hs_common_virtio_can_t *dev, uint32_t index)
{
    for(uint32_t i = 0; i < dev->tx_count; i++)
    {
        uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
        if(idx == index)
        {
            return true;
        }
    }
    return false;
}

static bool virtio_can_control_slot_active(hs_common_virtio_can_t *dev, uint32_t index)
{
    for(uint32_t i = 0; i < dev->control_count; i++)
    {
        uint32_t idx = (dev->control_head + i) %
                HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
        if(idx == index)
        {
            return true;
        }
    }
    return false;
}

static hs_common_virtio_error_t virtio_can_get_features(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    (void)base;
    if(dev == NULL || out == NULL)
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
    if(dev->backend_copy.supports_classic)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    }
    if(dev->backend_copy.supports_fd)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_CAN_F_CAN_FD);
    }
    if(dev->backend_copy.supports_classic &&
       dev->backend_copy.supports_rtr_frames)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES);
    }
    if(dev->backend_copy.supports_late_tx_ack)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_validate_features(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    if(guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool classic = hs_common_virtio_feature_test(guest,
            HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC);
    bool fd = hs_common_virtio_feature_test(guest, HS_COMMON_VIRTIO_CAN_F_CAN_FD);
    bool rtr = hs_common_virtio_feature_test(guest,
            HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES);
    if(!classic && !fd)
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(rtr && !classic)
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t virtio_can_config_size_get(void *usr,
        const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return 2u;
}

static bool virtio_can_config_read(void *usr, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL || buf == NULL || offset > 2u || len > 2u - offset)
    {
        return false;
    }
    uint8_t snap[2];
    uint16_t status = dev->status_busoff ?
            HS_COMMON_VIRTIO_CAN_S_CTRL_BUSOFF : 0u;
    hs_common_virtio_encode_u16(snap, status, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool virtio_can_config_write(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)usr;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

static uint32_t virtio_can_queue_size_max_get(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)usr;
    (void)base;
    switch(index)
    {
    case 0: return HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
    case 1: return HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX;
    case 2: return HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
    default: return 0;
    }
}

static uint32_t virtio_can_queue_role_get(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)usr;
    (void)base;
    switch(index)
    {
    case 0: return 1;
    case 1: return 2;
    case 2: return 3;
    default: return 0;
    }
}

static hs_common_virtio_error_t virtio_can_queue_notify(void *usr,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index > 2)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(!virtio_can_operational_locked(dev))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_device_queue_refresh_locked(&dev->base, queue_index);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, queue_index);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 0)
    {
        while(dev->tx_count < HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX)
        {
            hs_common_virtio_chain_t chain;
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_pop_locked(q, &chain);
            if(err == HS_COMMON_VIRTIO_ERR_EMPTY ||
               err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                break;
            }
            if(err != HS_COMMON_VIRTIO_OK) return err;
            hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[dev->tx_tail];
            memset(slot, 0, sizeof(*slot));
            slot->chain = chain;
            slot->state = HS_COMMON_VIRTIO_CAN_SLOT_QUEUED;
            slot->generation = dev->priv_generation;
            slot->reject_at_submit =
                    (dev->state != HS_COMMON_VIRTIO_CAN_STATE_STARTED) ? 1u : 0u;
            slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
            dev->tx_tail = (dev->tx_tail + 1u) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
            dev->tx_count++;
        }
    }
    else if(queue_index == 1)
    {
        while(dev->rx_count < HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX)
        {
            hs_common_virtio_chain_t chain;
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_pop_locked(q, &chain);
            if(err == HS_COMMON_VIRTIO_ERR_EMPTY ||
               err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                break;
            }
            if(err != HS_COMMON_VIRTIO_OK) return err;
            hs_common_virtio_can_rx_slot_t *slot = &dev->rx_slots[dev->rx_tail];
            memset(slot, 0, sizeof(*slot));
            slot->chain = chain;
            dev->rx_tail = (dev->rx_tail + 1u) % HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX;
            dev->rx_count++;
        }
    }
    else
    {
        while(dev->control_count < HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX)
        {
            hs_common_virtio_chain_t chain;
            hs_common_virtio_error_t err =
                    hs_common_virtio_queue_pop_locked(q, &chain);
            if(err == HS_COMMON_VIRTIO_ERR_EMPTY ||
               err == HS_COMMON_VIRTIO_ERR_STATE)
            {
                break;
            }
            if(err != HS_COMMON_VIRTIO_OK) return err;
            hs_common_virtio_can_control_slot_t *slot =
                    &dev->control_slots[dev->control_tail];
            memset(slot, 0, sizeof(*slot));
            slot->chain = chain;
            slot->state = HS_COMMON_VIRTIO_CAN_SLOT_QUEUED;
            slot->generation = dev->priv_generation;
            slot->result = HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
            dev->control_tail = (dev->control_tail + 1u) %
                    HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
            dev->control_count++;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t virtio_can_queue_reset(void *usr, uint32_t queue_index)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        for(uint32_t i = 0; i < dev->tx_count; i++)
        {
            uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
            hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[idx];
            if(slot->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
            }
        }
        virtio_can_clear_tx_slots(dev);
        dev->priv_generation++;
        virtio_can_update_other_generations_locked(dev);
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1)
    {
        virtio_can_clear_rx_slots(dev);
        dev->rx_pending_valid = 0;
        dev->rx_pending_len = 0;
        memset(&dev->rx_pending, 0, sizeof(dev->rx_pending));
        memset(dev->rx_pending_data, 0, sizeof(dev->rx_pending_data));
        dev->priv_generation++;
        virtio_can_update_other_generations_locked(dev);
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 2)
    {
        bool was_starting = dev->state == HS_COMMON_VIRTIO_CAN_STATE_STARTING;
        bool was_stopping = dev->state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING;
        for(uint32_t i = 0; i < dev->control_count; i++)
        {
            uint32_t idx = (dev->control_head + i) %
                    HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
            hs_common_virtio_can_control_slot_t *slot = &dev->control_slots[idx];
            if(slot->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
            }
        }
        virtio_can_clear_control_slots(dev);
        if(was_starting)
        {
            dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
        }
        else if(was_stopping)
        {
            dev->state = HS_COMMON_VIRTIO_CAN_STATE_STARTED;
        }
        dev->pending_status_busoff_clear = 0;
        dev->priv_generation++;
        virtio_can_update_other_generations_locked(dev);
        return HS_COMMON_VIRTIO_OK;
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

static void virtio_can_reset(void *usr, const hs_common_virtio_device_t *base,
        bool legacy)
{
    (void)base;
    (void)legacy;
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < dev->tx_count; i++)
    {
        uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
        hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[idx];
        if(slot->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
        }
    }
    for(uint32_t i = 0; i < dev->control_count; i++)
    {
        uint32_t idx = (dev->control_head + i) %
                HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
        hs_common_virtio_can_control_slot_t *slot = &dev->control_slots[idx];
        if(slot->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
        }
    }
    virtio_can_clear_tx_slots(dev);
    virtio_can_clear_rx_slots(dev);
    virtio_can_clear_control_slots(dev);
    dev->rx_pending_valid = 0;
    dev->rx_pending_len = 0;
    memset(&dev->rx_pending, 0, sizeof(dev->rx_pending));
    memset(dev->rx_pending_data, 0, sizeof(dev->rx_pending_data));
    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
    dev->status_busoff = 0;
    dev->busoff_pending = 0;
    dev->pending_status_busoff_set = 0;
    dev->pending_status_busoff_clear = 0;
    dev->tx_wait = 0;
    dev->ctrl_wait = 0;
    dev->priv_generation++;
    if(dev->backend_copy.reset != NULL)
    {
        dev->backend_copy.reset(dev->backend_copy.usr);
    }
}

static hs_common_virtio_error_t virtio_can_loop_internal(void *usr,
        const hs_common_virtio_device_t *base)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(active)
    {
        virtio_can_apply_pending_status_locked(dev);
        virtio_can_handle_busoff_locked(dev, true);
        hs_common_virtio_error_t err = virtio_can_process_control_locked(dev, true);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        err = virtio_can_process_tx_locked(dev, true);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        return virtio_can_process_rx_locked(dev, true);
    }
    if(drain)
    {
        virtio_can_handle_busoff_locked(dev, false);
        hs_common_virtio_error_t err = virtio_can_process_control_locked(dev, false);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        err = virtio_can_process_tx_locked(dev, false);
        if(err != HS_COMMON_VIRTIO_OK) return err;
        return virtio_can_process_rx_locked(dev, false);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_suspend_result_t virtio_can_suspend_ready(void *usr,
        const hs_common_virtio_device_t *base, bool suspend)
{
    (void)base;
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(dev->tx_count > 0 || dev->rx_count > 0 || dev->control_count > 0)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(dev->backend_copy.suspend != NULL)
    {
        return dev->backend_copy.suspend(dev->backend_copy.usr, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t virtio_can_ops_init(void *usr)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL || dev->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_can_backend_t *b = dev->backend;
    if(b->start == NULL || b->stop == NULL || b->transmit == NULL ||
       b->receive == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!b->supports_classic && !b->supports_fd)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->supports_rtr_frames && !b->supports_classic)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&dev->backend_copy, 0, sizeof(dev->backend_copy));
    dev->backend_copy = *b;
    dev->backend = &dev->backend_copy;
    virtio_can_clear_tx_slots(dev);
    virtio_can_clear_rx_slots(dev);
    virtio_can_clear_control_slots(dev);
    dev->rx_pending_valid = 0;
    dev->rx_pending_len = 0;
    memset(&dev->rx_pending, 0, sizeof(dev->rx_pending));
    memset(dev->rx_pending_data, 0, sizeof(dev->rx_pending_data));
    dev->next_token = 0;
    dev->priv_generation = 0;
    dev->state = HS_COMMON_VIRTIO_CAN_STATE_STOPPED;
    dev->status_busoff = 0;
    dev->busoff_pending = 0;
    dev->pending_status_busoff_set = 0;
    dev->pending_status_busoff_clear = 0;
    dev->tx_wait = 0;
    dev->ctrl_wait = 0;
    dev->reserved_bits = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void virtio_can_ops_deinit(void *usr)
{
    hs_common_virtio_can_t *dev = (hs_common_virtio_can_t *)usr;
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < dev->tx_count; i++)
    {
        uint32_t idx = (dev->tx_head + i) % HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX;
        hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[idx];
        if(slot->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
        }
    }
    for(uint32_t i = 0; i < dev->control_count; i++)
    {
        uint32_t idx = (dev->control_head + i) %
                HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX;
        hs_common_virtio_can_control_slot_t *slot = &dev->control_slots[idx];
        if(slot->token != 0 && dev->backend_copy.cancel != NULL)
        {
            dev->backend_copy.cancel(dev->backend_copy.usr, slot->token, slot);
        }
    }
    virtio_can_clear_tx_slots(dev);
    virtio_can_clear_rx_slots(dev);
    virtio_can_clear_control_slots(dev);
    if(dev->backend != NULL && dev->backend->deinit != NULL)
    {
        dev->backend->deinit(dev->backend->usr);
    }
}

void hs_common_virtio_can_control_complete_locked(hs_common_virtio_can_t *dev,
        void *ctxp, uint64_t token, uint8_t result)
{
    if(dev == NULL || ctxp == NULL || token == 0)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX; i++)
    {
        if(ctxp != (void *)&dev->control_slots[i] ||
           !virtio_can_control_slot_active(dev, i))
        {
            continue;
        }
        hs_common_virtio_can_control_slot_t *slot = &dev->control_slots[i];
        if(slot->state != HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL ||
           slot->token != token || token == 0 ||
           slot->generation != dev->priv_generation || slot->done)
        {
            return;
        }
        slot->result = (result == HS_COMMON_VIRTIO_CAN_RESULT_OK) ?
                HS_COMMON_VIRTIO_CAN_RESULT_OK : HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
        slot->done = 1;
        return;
    }
}

void hs_common_virtio_can_control_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result)
{
    if(dev == NULL) return;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_can_control_complete_locked(dev, ctx, token, result);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

void hs_common_virtio_can_tx_complete_locked(hs_common_virtio_can_t *dev,
        void *ctxp, uint64_t token, uint8_t result)
{
    if(dev == NULL || ctxp == NULL || token == 0)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX; i++)
    {
        if(ctxp != (void *)&dev->tx_slots[i] || !virtio_can_tx_slot_active(dev, i))
        {
            continue;
        }
        hs_common_virtio_can_tx_slot_t *slot = &dev->tx_slots[i];
        if((slot->state != HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED &&
            slot->state != HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK) ||
           slot->token != token || token == 0 ||
           slot->generation != dev->priv_generation ||
           slot->done || slot->cancelled)
        {
            return;
        }
        slot->result = (result == HS_COMMON_VIRTIO_CAN_RESULT_OK) ?
                HS_COMMON_VIRTIO_CAN_RESULT_OK : HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK;
        slot->done = 1;
        return;
    }
}

void hs_common_virtio_can_tx_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result)
{
    if(dev == NULL) return;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_can_tx_complete_locked(dev, ctx, token, result);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

void hs_common_virtio_can_notify_busoff_locked(hs_common_virtio_can_t *dev)
{
    if(dev == NULL) return;
    dev->busoff_pending = 1;
}

void hs_common_virtio_can_notify_busoff(hs_common_virtio_can_t *dev)
{
    if(dev == NULL) return;
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_can_notify_busoff_locked(dev);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_can_get_size(void)
{
    return sizeof(hs_common_virtio_can_t);
}

hs_common_virtio_error_t hs_common_virtio_can_init(hs_common_virtio_can_t *dev,
        const hs_common_virtio_can_backend_t *backend,
        const hs_common_virtio_can_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_CAN;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 2;
    ops->queue_count_max = 3;
    ops->get_features = virtio_can_get_features;
    ops->validate_features = virtio_can_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_can_config_size_get;
    ops->config_read = virtio_can_config_read;
    ops->config_write = virtio_can_config_write;
    ops->queue_size_max_get = virtio_can_queue_size_max_get;
    ops->queue_role_get = virtio_can_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = virtio_can_queue_notify;
    ops->queue_reset = virtio_can_queue_reset;
    ops->suspend_ready = virtio_can_suspend_ready;
    ops->reset = virtio_can_reset;
    ops->loop = virtio_can_loop_internal;
    ops->init = virtio_can_ops_init;
    ops->deinit = virtio_can_ops_deinit;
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

void hs_common_virtio_can_deinit(hs_common_virtio_can_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_can_loop(hs_common_virtio_can_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
