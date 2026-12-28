/***************************************************************
 * Name:      virtio_scsi_ctrl.c
 * Purpose:   实现virtio-scsi控制队列与TMF/AN
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scsi_internal.h"
#include <string.h>

void virtio_scsi_record_subscription_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint32_t mask)
{
    if(dev == NULL || lun == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS; i++)
    {
        hs_common_virtio_scsi_subscription_t *sub = &dev->subscriptions[i];
        if(sub->valid && memcmp(sub->lun, lun, 8) == 0)
        {
            sub->mask = mask;
            return;
        }
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS; i++)
    {
        hs_common_virtio_scsi_subscription_t *sub = &dev->subscriptions[i];
        if(!sub->valid)
        {
            memcpy(sub->lun, lun, 8);
            sub->mask = mask;
            sub->valid = 1;
            return;
        }
    }
}

bool virtio_scsi_subscription_allows_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint32_t reason)
{
    if(dev == NULL || lun == NULL)
    {
        return false;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS; i++)
    {
        hs_common_virtio_scsi_subscription_t *sub = &dev->subscriptions[i];
        if(sub->valid && memcmp(sub->lun, lun, 8) == 0)
        {
            return (reason & ~sub->mask) == 0;
        }
    }
    return false;
}

void virtio_scsi_clear_pending_events_locked(hs_common_virtio_scsi_t *dev)
{
    if(dev != NULL)
    {
        memset(dev->pending_events, 0, sizeof(dev->pending_events));
        dev->pending_event_count = 0;
    }
}

void virtio_scsi_cancel_req_slots_qidx_locked(hs_common_virtio_scsi_t *dev,
        uint32_t qidx, uint32_t pool_index)
{
    if(dev == NULL || pool_index >= HS_COMMON_VIRTIO_SCSI_MAX_QUEUES)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->req_slots[pool_index][i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE && s->queue_index == qidx)
        {
            if(s->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev, s->token, s);
            }
            virtio_scsi_slot_reset(s);
        }
    }
}

void virtio_scsi_cancel_ctrl_slots_locked(hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->ctrl_slots[i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE)
        {
            if(s->token != 0 && dev->backend_copy.cancel != NULL)
            {
                dev->backend_copy.cancel(dev, s->token, s);
            }
            virtio_scsi_slot_reset(s);
        }
    }
}

void virtio_scsi_cancel_all_req_slots_locked(hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            hs_common_virtio_scsi_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_SCSI_SLOT_ACTIVE)
            {
                if(s->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev, s->token, s);
                }
                virtio_scsi_slot_reset(s);
            }
        }
    }
}

void hs_common_virtio_scsi_ctrl_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_ctrl_slot_locked(dev, token);
    if(s == NULL || s->done)
    {
        return;
    }
    if(ctx != NULL && ctx != (void *)s)
    {
        return;
    }
    s->ctrl_response = response;
    s->event_actual = event_actual;
    s->done = 1;
}

void hs_common_virtio_scsi_ctrl_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_scsi_ctrl_complete_locked(dev, token, ctx, response, event_actual);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

static bool hs_common_virtio_scsi_tmf_response_valid(uint8_t response)
{
    switch(response)
    {
    case HS_COMMON_VIRTIO_SCSI_S_OK:
    case HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET:
    case HS_COMMON_VIRTIO_SCSI_S_BUSY:
    case HS_COMMON_VIRTIO_SCSI_S_TRANSPORT_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_TARGET_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_NEXUS_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED:
    case HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED:
    case HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN:
        return true;
    default:
        return false;
    }
}

static bool hs_common_virtio_scsi_ctrl_response_valid(uint8_t response)
{
    switch(response)
    {
    case HS_COMMON_VIRTIO_SCSI_S_OK:
    case HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET:
    case HS_COMMON_VIRTIO_SCSI_S_BUSY:
    case HS_COMMON_VIRTIO_SCSI_S_TRANSPORT_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_TARGET_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_NEXUS_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_FAILURE:
    case HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN:
        return true;
    default:
        return false;
    }
}

static bool hs_common_virtio_scsi_tmf_canceled_pending_locked(hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    for(uint32_t p = 0; p < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; p++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            hs_common_virtio_scsi_slot_t *s = &dev->req_slots[p][i];
            if(s->state == VIRTIO_SCSI_SLOT_ACTIVE && !s->is_ctrl &&
               s->tmf_canceled != 0)
            {
                return true;
            }
        }
    }
    return false;
}

static bool hs_common_virtio_scsi_ctrl_tmf_deferred_locked(hs_common_virtio_scsi_t *dev,
        hs_common_virtio_scsi_slot_t *slot)
{
    return dev != NULL && slot != NULL && slot->is_ctrl &&
           slot->ctrl_type == HS_COMMON_VIRTIO_SCSI_T_TMF &&
           hs_common_virtio_scsi_tmf_canceled_pending_locked(dev);
}

static bool hs_common_virtio_scsi_req_target_active_locked(hs_common_virtio_scsi_t *dev,
        uint8_t target)
{
    if(dev == NULL)
    {
        return false;
    }
    for(uint32_t p = 0; p < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; p++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            hs_common_virtio_scsi_slot_t *s = &dev->req_slots[p][i];
            if(s->state == VIRTIO_SCSI_SLOT_ACTIVE && !s->is_ctrl &&
               s->lun[1] == target)
            {
                return true;
            }
        }
    }
    return false;
}

hs_common_virtio_error_t virtio_scsi_complete_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev, hs_common_virtio_scsi_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_SCSI_SLOT_ACTIVE ||
       !slot->is_ctrl || !slot->done)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_chain_t chain = slot->chain;
    bool legacy_native = slot->legacy != 0;
    uint32_t used_len = 0;
    bool has_write = false;
    if(slot->ctrl_type == HS_COMMON_VIRTIO_SCSI_T_TMF)
    {
        uint8_t response = (uint8_t)slot->ctrl_response;
        if(!hs_common_virtio_scsi_tmf_response_valid(response))
        {
            response = HS_COMMON_VIRTIO_SCSI_S_FAILURE;
        }
        if(chain.writable_len >= 1)
        {
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                    &dev->base.mem, 0, &response, 1, NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = 1;
            has_write = true;
        }
    }
    else if(slot->ctrl_type == HS_COMMON_VIRTIO_SCSI_T_AN_QUERY ||
            slot->ctrl_type == HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE)
    {
        uint32_t event_actual = slot->event_actual & slot->event_requested;
        uint8_t response = (uint8_t)slot->ctrl_response;
        if(!hs_common_virtio_scsi_ctrl_response_valid(response))
        {
            response = HS_COMMON_VIRTIO_SCSI_S_FAILURE;
        }
        if(slot->ctrl_type == HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE &&
           response == HS_COMMON_VIRTIO_SCSI_S_OK)
        {
            virtio_scsi_record_subscription_locked(dev, slot->lun, event_actual);
        }
        if(chain.writable_len >= 5)
        {
            uint8_t buf[5];
            memset(buf, 0, sizeof(buf));
            hs_common_virtio_encode_u32(buf, event_actual, legacy_native);
            buf[4] = response;
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                    &dev->base.mem, 0, buf, sizeof(buf), NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = 5;
            has_write = true;
        }
    }
    hs_common_virtio_error_t err = virtio_scsi_complete_req_chain_locked(
            dev, slot->queue_index, &chain, used_len, has_write);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_scsi_slot_reset(slot);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_write_status_locked(
        hs_common_virtio_scsi_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    return virtio_scsi_complete_req_chain_locked(dev, qidx, chain, used_len, has_write);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_zero_and_fail_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t wlen, uint8_t response)
{
    uint8_t zeros[128];
    memset(zeros, 0, sizeof(zeros));
    uint32_t done = 0;
    while(done < wlen)
    {
        uint32_t chunk = wlen - done;
        if(chunk > sizeof(zeros))
        {
            chunk = sizeof(zeros);
        }
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, done, zeros, chunk, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        done += chunk;
    }
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
            &dev->base.mem, (uint64_t)wlen - 1u, &response, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, wlen, true);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_write_response_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain,
        bool legacy_native, uint8_t response)
{
    uint32_t used_len = 0;
    bool has_write = false;
    if(chain->writable_len >= 1)
    {
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, &response, 1, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 1;
        has_write = true;
    }
    (void)legacy_native;
    return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, used_len, has_write);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_write_an_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain,
        bool legacy_native, uint32_t event_actual, uint8_t response)
{
    uint32_t used_len = 0;
    bool has_write = false;
    if(chain->writable_len >= 5)
    {
        uint8_t buf[5];
        memset(buf, 0, sizeof(buf));
        hs_common_virtio_encode_u32(buf, event_actual, legacy_native);
        buf[4] = response;
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, buf, sizeof(buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 5;
        has_write = true;
    }
    return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, used_len, has_write);
}

static bool hs_common_virtio_scsi_req_slot_matches_lun(const hs_common_virtio_scsi_slot_t *s,
        const uint8_t lun[8])
{
    return memcmp(s->lun, lun, 8) == 0;
}

static bool hs_common_virtio_scsi_req_slot_matches_nexus(const hs_common_virtio_scsi_slot_t *s,
        const uint8_t lun[8])
{
    return s->lun[1] == lun[1];
}

static hs_common_virtio_error_t hs_common_virtio_scsi_tmf_cancel_matches_locked(
        hs_common_virtio_scsi_t *dev, uint32_t subtype, const uint8_t lun[8],
        uint64_t id, bool *task_found, bool *lun_found)
{
    for(uint32_t p = 0; p < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; p++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            hs_common_virtio_scsi_slot_t *s = &dev->req_slots[p][i];
            if(s->state != VIRTIO_SCSI_SLOT_ACTIVE || s->is_ctrl)
            {
                continue;
            }
            bool lun_match = hs_common_virtio_scsi_req_slot_matches_lun(s, lun);
            bool task_match = lun_match && s->id == id;
            bool nexus_match = hs_common_virtio_scsi_req_slot_matches_nexus(s, lun);
            bool match = false;
            bool cancel = false;
            uint8_t response = HS_COMMON_VIRTIO_SCSI_S_ABORTED;
            switch(subtype)
            {
            case HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK:
                match = task_match;
                cancel = true;
                if(task_match && task_found != NULL)
                {
                    *task_found = true;
                }
                break;
            case HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET:
            case HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_TASK_SET:
                match = lun_match;
                cancel = true;
                if(lun_match && lun_found != NULL)
                {
                    *lun_found = true;
                }
                break;
            case HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET:
                match = nexus_match;
                cancel = true;
                response = HS_COMMON_VIRTIO_SCSI_S_RESET;
                break;
            case HS_COMMON_VIRTIO_SCSI_TMF_LOGICAL_UNIT_RESET:
                match = lun_match;
                cancel = true;
                response = HS_COMMON_VIRTIO_SCSI_S_RESET;
                break;
            case HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK:
                if(task_match && task_found != NULL)
                {
                    *task_found = true;
                }
                break;
            case HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET:
                if(lun_match && lun_found != NULL)
                {
                    *lun_found = true;
                }
                break;
            default:
                break;
            }
            if(cancel && match)
            {
                if(s->token != 0 && dev->backend_copy.cancel != NULL)
                {
                    dev->backend_copy.cancel(dev, s->token, s);
                }
                memset(&s->result, 0, sizeof(s->result));
                s->result.response = response;
                s->result.status = 0;
                s->has_result = 1;
                s->done = 1;
                s->tmf_canceled = 1;
            }
        }
    }
    return virtio_scsi_process_done_slots_locked(dev);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_handle_tmf_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain)
{
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint64_t rlen64 = chain->readable_len;
    uint64_t wlen64 = chain->writable_len;
    if(rlen64 < 24)
    {
        return hs_common_virtio_scsi_ctrl_write_response_locked(dev, chain, legacy,
                HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    }
    if(wlen64 < 1)
    {
        return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, 0, false);
    }
    uint8_t msg[20];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain, &dev->base.mem,
            4, msg, sizeof(msg), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t subtype = hs_common_virtio_decode_u32(msg, legacy);
    uint8_t lun[8];
    memcpy(lun, msg + 4, 8);
    uint64_t id = hs_common_virtio_decode_u64(msg + 12, legacy);
    if(subtype > HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET)
    {
        return hs_common_virtio_scsi_ctrl_write_response_locked(dev, chain, legacy,
                HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED);
    }
    if(subtype == HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET)
    {
        /* I_T nexus reset 针对整个 target，忽略单级 LUN 字段，仅按 lun[1] 判定 target。 */
        bool target_exists = hs_common_virtio_scsi_req_target_active_locked(dev, lun[1]);
        if(!target_exists && dev->backend_copy.lun_info != NULL)
        {
            uint8_t target_lun[8];
            memset(target_lun, 0, sizeof(target_lun));
            target_lun[0] = 1u;
            target_lun[1] = lun[1];
            hs_common_virtio_scsi_lun_info_t info;
            memset(&info, 0, sizeof(info));
            bool ok = dev->backend_copy.lun_info(dev,
                    target_lun, &info);
            target_exists = ok && info.exists != 0;
        }
        if(!target_exists && dev->backend_copy.lun_info != NULL)
        {
            return hs_common_virtio_scsi_ctrl_write_response_locked(dev, chain, legacy,
                    HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET);
        }
    }
    else
    {
        uint8_t lun_response = HS_COMMON_VIRTIO_SCSI_S_OK;
        if(!virtio_scsi_validate_lun_for_ctrl_locked(dev, lun, &lun_response))
        {
            return hs_common_virtio_scsi_ctrl_write_response_locked(dev, chain, legacy,
                    lun_response);
        }
    }
    bool task_found = false;
    bool lun_found = false;
    err = hs_common_virtio_scsi_tmf_cancel_matches_locked(dev, subtype, lun, id,
            &task_found, &lun_found);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint8_t default_response = HS_COMMON_VIRTIO_SCSI_S_OK;
    if(subtype == HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK)
    {
        default_response = task_found ? HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED :
                HS_COMMON_VIRTIO_SCSI_S_OK;
    }
    else if(subtype == HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET)
    {
        default_response = lun_found ? HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED :
                HS_COMMON_VIRTIO_SCSI_S_OK;
    }
    hs_common_virtio_scsi_slot_t *slot = virtio_scsi_alloc_ctrl_slot_locked(dev);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_scsi_slot_reset(slot);
    slot->state = VIRTIO_SCSI_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_scsi_next_token_locked(dev);
    slot->queue_index = 0;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->is_ctrl = 1;
    slot->ctrl_type = HS_COMMON_VIRTIO_SCSI_T_TMF;
    slot->ctrl_subtype = subtype;
    memcpy(slot->lun, lun, 8);
    slot->id = id;
    slot->writable_len = wlen64 > 0xffffffffULL ?
            0xffffffffu : (uint32_t)wlen64;
    slot->done = 0;
    if(dev->backend_copy.tmf == NULL)
    {
        slot->ctrl_response = default_response;
        slot->done = 1;
        if(hs_common_virtio_scsi_ctrl_tmf_deferred_locked(dev, slot))
        {
            return HS_COMMON_VIRTIO_OK;
        }
        return virtio_scsi_complete_ctrl_slot_locked(dev, slot);
    }
    hs_common_virtio_scsi_ctrl_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = HS_COMMON_VIRTIO_SCSI_T_TMF;
    view.subtype = subtype;
    memcpy(view.lun, lun, 8);
    view.id = id;
    view.legacy = legacy ? 1u : 0u;
    uint8_t response = default_response;
    hs_common_virtio_scsi_backend_status_t st = dev->backend_copy.tmf(
            dev, &view, slot->token, slot, &response);
    if(st == HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING)
    {
        if(!slot->done)
        {
            slot->ctrl_response = response;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(!slot->done)
    {
        slot->ctrl_response = (st == HS_COMMON_VIRTIO_SCSI_BACKEND_OK) ? response :
                HS_COMMON_VIRTIO_SCSI_S_FAILURE;
        slot->done = 1;
    }
    if(hs_common_virtio_scsi_ctrl_tmf_deferred_locked(dev, slot))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_scsi_complete_ctrl_slot_locked(dev, slot);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_ctrl_handle_an_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t type)
{
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint64_t rlen64 = chain->readable_len;
    uint64_t wlen64 = chain->writable_len;
    if(rlen64 < 16)
    {
        if(wlen64 >= 5)
        {
            return hs_common_virtio_scsi_ctrl_write_an_locked(dev, chain, legacy, 0,
                    HS_COMMON_VIRTIO_SCSI_S_FAILURE);
        }
        return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, 0, false);
    }
    if(wlen64 < 5)
    {
        return hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, chain, 0, false);
    }
    uint8_t msg[12];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain, &dev->base.mem,
            4, msg, sizeof(msg), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint8_t lun[8];
    memcpy(lun, msg, 8);
    uint32_t event_requested = hs_common_virtio_decode_u32(msg + 8, legacy);
    uint8_t lun_response = HS_COMMON_VIRTIO_SCSI_S_OK;
    if(!virtio_scsi_validate_lun_for_ctrl_locked(dev, lun, &lun_response))
    {
        return hs_common_virtio_scsi_ctrl_write_an_locked(dev, chain, legacy, 0, lun_response);
    }
    hs_common_virtio_scsi_slot_t *slot = virtio_scsi_alloc_ctrl_slot_locked(dev);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_scsi_slot_reset(slot);
    slot->state = VIRTIO_SCSI_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_scsi_next_token_locked(dev);
    slot->queue_index = 0;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->is_ctrl = 1;
    slot->ctrl_type = type;
    memcpy(slot->lun, lun, 8);
    slot->event_requested = event_requested;
    slot->writable_len = wlen64 > 0xffffffffULL ?
            0xffffffffu : (uint32_t)wlen64;
    slot->done = 0;
    if(dev->backend_copy.an == NULL)
    {
        slot->ctrl_response = HS_COMMON_VIRTIO_SCSI_S_OK;
        slot->event_actual = 0;
        slot->done = 1;
        return virtio_scsi_complete_ctrl_slot_locked(dev, slot);
    }
    hs_common_virtio_scsi_ctrl_view_t view;
    memset(&view, 0, sizeof(view));
    view.type = type;
    view.lun[0] = 0;
    memcpy(view.lun, lun, 8);
    view.event_requested = event_requested;
    view.legacy = legacy ? 1u : 0u;
    uint32_t event_actual = 0;
    uint8_t response = HS_COMMON_VIRTIO_SCSI_S_OK;
    hs_common_virtio_scsi_backend_status_t st = dev->backend_copy.an(
            dev, &view, slot->token, slot,
            &event_actual, &response);
    if(st == HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING)
    {
        if(!slot->done)
        {
            slot->event_actual = event_actual;
            slot->ctrl_response = response;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    if(!slot->done)
    {
        slot->event_actual = event_actual;
        slot->ctrl_response = (st == HS_COMMON_VIRTIO_SCSI_BACKEND_OK) ? response :
                HS_COMMON_VIRTIO_SCSI_S_FAILURE;
        slot->done = 1;
    }
    return virtio_scsi_complete_ctrl_slot_locked(dev, slot);
}

hs_common_virtio_error_t virtio_scsi_process_ctrl_locked(hs_common_virtio_scsi_t *dev)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(;;)
    {
        if(virtio_scsi_alloc_ctrl_slot_locked(dev) == NULL)
        {
            break;
        }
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
        bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
        if(chain.readable_len < 4)
        {
            err = hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, &chain, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t type_buf[4];
        err = hs_common_virtio_chain_read(&chain, &dev->base.mem, 0,
                type_buf, sizeof(type_buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t type = hs_common_virtio_decode_u32(type_buf, legacy);
        if(type == HS_COMMON_VIRTIO_SCSI_T_TMF)
        {
            err = hs_common_virtio_scsi_ctrl_handle_tmf_locked(dev, &chain);
        }
        else if(type == HS_COMMON_VIRTIO_SCSI_T_AN_QUERY ||
                type == HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE)
        {
            err = hs_common_virtio_scsi_ctrl_handle_an_locked(dev, &chain, type);
        }
        else
        {
            uint64_t wlen64 = chain.writable_len;
            if(wlen64 >= 1 && wlen64 <= 0xffffffffULL)
            {
                err = hs_common_virtio_scsi_ctrl_zero_and_fail_locked(dev, &chain,
                        (uint32_t)wlen64, HS_COMMON_VIRTIO_SCSI_S_FAILURE);
            }
            else
            {
                err = hs_common_virtio_scsi_ctrl_write_status_locked(dev, 0, &chain, 0, false);
            }
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_scsi_slot_t *hs_common_virtio_scsi_oldest_done_ctrl_slot(
        hs_common_virtio_scsi_t *dev)
{
    hs_common_virtio_scsi_slot_t *oldest = NULL;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->ctrl_slots[i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE &&
           (oldest == NULL || s->order < oldest->order))
        {
            oldest = s;
        }
    }
    return oldest;
}

static hs_common_virtio_scsi_slot_t *hs_common_virtio_scsi_oldest_slot_in_pool(
        hs_common_virtio_scsi_t *dev, uint32_t pool)
{
    hs_common_virtio_scsi_slot_t *oldest = NULL;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->req_slots[pool][i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE &&
           (oldest == NULL || s->order < oldest->order))
        {
            oldest = s;
        }
    }
    return oldest;
}

hs_common_virtio_error_t virtio_scsi_process_done_slots_locked(hs_common_virtio_scsi_t *dev)
{
    bool progress = true;
    while(progress)
    {
        progress = false;
        hs_common_virtio_scsi_slot_t *c = hs_common_virtio_scsi_oldest_done_ctrl_slot(dev);
        if(c != NULL && c->done && !hs_common_virtio_scsi_ctrl_tmf_deferred_locked(dev, c))
        {
            hs_common_virtio_error_t err = virtio_scsi_complete_ctrl_slot_locked(dev, c);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            progress = true;
            continue;
        }
        for(uint32_t p = 0; p < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; p++)
        {
            hs_common_virtio_scsi_slot_t *s = hs_common_virtio_scsi_oldest_slot_in_pool(dev, p);
            if(s != NULL && s->done)
            {
                hs_common_virtio_error_t err = virtio_scsi_complete_req_slot_locked(dev, s);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                progress = true;
                break;
            }
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_scsi_ctrl_view_init(hs_common_virtio_scsi_ctrl_view_t *view)
{
    if(view != NULL)
    {
        memset(view, 0, sizeof(*view));
    }
}

void hs_common_virtio_scsi_ctrl_view_set(hs_common_virtio_scsi_ctrl_view_t *view,
        uint32_t type, uint32_t subtype, const uint8_t lun[8],
        uint64_t id, uint32_t event_requested, uint32_t legacy)
{
    if(view == NULL)
    {
        return;
    }
    view->type = type;
    view->subtype = subtype;
    if(lun != NULL) memcpy(view->lun, lun, 8u);
    else memset(view->lun, 0, sizeof(view->lun));
    view->id = id;
    view->event_requested = event_requested;
    view->legacy = legacy;
}

void hs_common_virtio_scsi_ctrl_view_get(const hs_common_virtio_scsi_ctrl_view_t *view,
        uint32_t *type, uint32_t *subtype, uint8_t lun[8],
        uint64_t *id, uint32_t *event_requested, uint32_t *legacy)
{
    if(type != NULL) *type = view != NULL ? view->type : 0u;
    if(subtype != NULL) *subtype = view != NULL ? view->subtype : 0u;
    if(lun != NULL)
    {
        if(view != NULL) memcpy(lun, view->lun, 8u);
        else memset(lun, 0, 8u);
    }
    if(id != NULL) *id = view != NULL ? view->id : 0u;
    if(event_requested != NULL)
    {
        *event_requested = view != NULL ? view->event_requested : 0u;
    }
    if(legacy != NULL) *legacy = view != NULL ? view->legacy : 0u;
}
