/***************************************************************
 * Name:      virtio_rtc.c
 * Purpose:   实现virtio-rtc设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rtc.h"
#include <string.h>

#define VIRTIO_RTC_STATE_IDLE 0u
#define VIRTIO_RTC_STATE_WAIT 1u

#define VIRTIO_RTC_REQ_READ 0x0001u
#define VIRTIO_RTC_REQ_READ_CROSS 0x0002u
#define VIRTIO_RTC_REQ_CFG 0x1000u
#define VIRTIO_RTC_REQ_CLOCK_CAP 0x1001u
#define VIRTIO_RTC_REQ_CROSS_CAP 0x1002u
#define VIRTIO_RTC_REQ_READ_ALARM 0x1003u
#define VIRTIO_RTC_REQ_SET_ALARM 0x1004u
#define VIRTIO_RTC_REQ_SET_ALARM_ENABLED 0x1005u
#define VIRTIO_RTC_NOTIF_ALARM 0x2000u

#define VIRTIO_RTC_ALARM_ENABLED_BIT 0x01u

static void hs_common_virtio_rtc_ctx_clear(hs_common_virtio_rtc_req_ctx_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->state = VIRTIO_RTC_STATE_IDLE;
}

static void hs_common_virtio_rtc_clock_state_clear(hs_common_virtio_rtc_clock_state_t *s)
{
    memset(s, 0, sizeof(*s));
}

static bool hs_common_virtio_rtc_active_ctx_present(const hs_common_virtio_rtc_t *dev)
{
    return dev->req_ctx[0].state != VIRTIO_RTC_STATE_IDLE ||
           dev->req_ctx[0].token != 0;
}

static uint64_t hs_common_virtio_rtc_next_token(hs_common_virtio_rtc_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool hs_common_virtio_rtc_msg_sizes(uint16_t type, uint32_t *req_size, uint32_t *resp_size)
{
    switch(type)
    {
    case VIRTIO_RTC_REQ_READ:
        *req_size = 16;
        *resp_size = 16;
        return true;
    case VIRTIO_RTC_REQ_READ_CROSS:
        *req_size = 16;
        *resp_size = 24;
        return true;
    case VIRTIO_RTC_REQ_CFG:
        *req_size = 8;
        *resp_size = 16;
        return true;
    case VIRTIO_RTC_REQ_CLOCK_CAP:
        *req_size = 16;
        *resp_size = 16;
        return true;
    case VIRTIO_RTC_REQ_CROSS_CAP:
        *req_size = 16;
        *resp_size = 16;
        return true;
    case VIRTIO_RTC_REQ_READ_ALARM:
        *req_size = 16;
        *resp_size = 24;
        return true;
    case VIRTIO_RTC_REQ_SET_ALARM:
        *req_size = 24;
        *resp_size = 8;
        return true;
    case VIRTIO_RTC_REQ_SET_ALARM_ENABLED:
        *req_size = 16;
        *resp_size = 8;
        return true;
    default:
        *req_size = 0;
        *resp_size = 8;
        return false;
    }
}

static uint8_t hs_common_virtio_rtc_backend_status(hs_common_virtio_rtc_backend_result_t res)
{
    switch(res)
    {
    case HS_COMMON_VIRTIO_RTC_BACKEND_OK:
        return HS_COMMON_VIRTIO_RTC_S_OK;
    case HS_COMMON_VIRTIO_RTC_BACKEND_EOPNOTSUPP:
        return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
    case HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV:
        return HS_COMMON_VIRTIO_RTC_S_ENODEV;
    case HS_COMMON_VIRTIO_RTC_BACKEND_EINVAL:
        return HS_COMMON_VIRTIO_RTC_S_EINVAL;
    case HS_COMMON_VIRTIO_RTC_BACKEND_EIO:
        return HS_COMMON_VIRTIO_RTC_S_EIO;
    default:
        return HS_COMMON_VIRTIO_RTC_S_EIO;
    }
}

static uint8_t hs_common_virtio_rtc_status_normalize(uint8_t status)
{
    if(status == HS_COMMON_VIRTIO_RTC_S_OK ||
       status == HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP ||
       status == HS_COMMON_VIRTIO_RTC_S_ENODEV ||
       status == HS_COMMON_VIRTIO_RTC_S_EINVAL ||
       status == HS_COMMON_VIRTIO_RTC_S_EIO)
    {
        return status;
    }
    return HS_COMMON_VIRTIO_RTC_S_EIO;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_emit_locked(hs_common_virtio_rtc_t *dev,
        const hs_common_virtio_chain_t *chain, const uint8_t *resp, uint32_t resp_size,
        uint8_t status)
{
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    uint64_t in_len = chain->writable_len;
    uint32_t used_len = 0;
    bool has_write = false;
    if(in_len >= 1 && in_len < 8)
    {
        uint8_t b = HS_COMMON_VIRTIO_RTC_S_EINVAL;
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, &b, 1, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 1;
        has_write = true;
    }
    else if(in_len >= 8)
    {
        if(status != HS_COMMON_VIRTIO_RTC_S_OK || in_len < resp_size)
        {
            uint8_t head[8];
            memset(head, 0, sizeof(head));
            head[0] = (status != HS_COMMON_VIRTIO_RTC_S_OK) ? status :
                      HS_COMMON_VIRTIO_RTC_S_EINVAL;
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                    &dev->base.mem, 0, head, sizeof(head), NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = 8;
            has_write = true;
        }
        else
        {
            if(resp == NULL || resp_size == 0)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                    &dev->base.mem, 0, resp, resp_size, NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = resp_size;
            has_write = true;
        }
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

static hs_common_virtio_error_t hs_common_virtio_rtc_read_field_locked(
        hs_common_virtio_rtc_t *dev, const hs_common_virtio_chain_t *chain,
        uint64_t offset, void *buf, size_t len)
{
    return hs_common_virtio_chain_read(chain, &dev->base.mem, offset, buf, len, NULL);
}

static bool hs_common_virtio_rtc_feature_alarm(const hs_common_virtio_rtc_t *dev)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_RTC_F_ALARM);
}

static bool hs_common_virtio_rtc_clock_type_valid(uint8_t type)
{
    return type <= HS_COMMON_VIRTIO_RTC_CLOCK_UTC_MAYBE_SMEARED || type >= 0xF0u;
}

static bool hs_common_virtio_rtc_smearing_valid(uint8_t type, uint8_t smearing)
{
    if(type == HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED)
    {
        return smearing <= 2u || smearing >= 0xF0u;
    }
    return smearing == 0;
}

static uint32_t hs_common_virtio_rtc_counter_slot(uint8_t counter)
{
    if(counter <= 1)
    {
        return counter;
    }
    return 2u + (uint32_t)(counter - 0xF0u);
}

static void hs_common_virtio_rtc_apply_reading_constraints(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id, uint64_t *reading)
{
    hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_id];
    uint64_t val = *reading;
    if(s->last_notified_valid && val < s->last_notified_time)
    {
        bool backward = s->last_sampling_valid &&
                s->last_sampling >= s->last_notified_time &&
                val < s->last_notified_time;
        if(!backward)
        {
            val = s->last_notified_time;
        }
    }
    const hs_common_virtio_rtc_clock_info_t *info = &dev->backend_copy.clocks[clock_id];
    if(info->type == HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC)
    {
        if(s->last_monotonic_valid && val < s->last_mono_reading)
        {
            val = s->last_mono_reading;
        }
        s->last_mono_reading = val;
        s->last_monotonic_valid = 1;
    }
    s->last_sampling = val;
    s->last_sampling_valid = 1;
    *reading = val;
}

static void hs_common_virtio_rtc_apply_counter_constraints(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id, uint8_t hw_counter, uint64_t *counter)
{
    if(hw_counter != 0 && hw_counter != 1 && (hw_counter < 0xF0u || hw_counter > 0xFEu))
    {
        return;
    }
    hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_id];
    uint32_t slot = hs_common_virtio_rtc_counter_slot(hw_counter);
    if(slot < 17)
    {
        uint32_t mask = 1u << slot;
        uint64_t val = *counter;
        if((s->counter_valid & mask) && val < s->counter_last[slot])
        {
            val = s->counter_last[slot];
        }
        s->counter_last[slot] = val;
        s->counter_valid |= mask;
        *counter = val;
    }
}

static hs_common_virtio_error_t hs_common_virtio_rtc_cross_query(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id, uint8_t hw_counter, bool for_read, uint8_t *supported)
{
    if(supported != NULL)
    {
        *supported = 0;
    }
    if(hw_counter == 0xFFu)
    {
        return HS_COMMON_VIRTIO_RTC_S_EINVAL;
    }
    if(hw_counter >= 2u && hw_counter <= 0xEFu)
    {
        return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
    }
    hs_common_virtio_rtc_backend_result_t (*cross_cap)(
            hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint8_t hw_counter,
            uint8_t *supported) = dev->backend_copy.cross_cap;
    if(dev->backend_copy.read_cross == NULL)
    {
        if(!for_read && hw_counter <= 1)
        {
            if(supported != NULL)
            {
                *supported = 0;
            }
            return HS_COMMON_VIRTIO_RTC_S_OK;
        }
        return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
    }
    if(hw_counter <= 1)
    {
        bool sup = false;
        if(cross_cap != NULL)
        {
            uint8_t cb_sup = 0;
            hs_common_virtio_rtc_backend_result_t res =
                    cross_cap(dev, clock_id, hw_counter, &cb_sup);
            if(res != HS_COMMON_VIRTIO_RTC_BACKEND_OK)
            {
                return hs_common_virtio_rtc_backend_status(res);
            }
            sup = cb_sup != 0;
        }
        else
        {
            uint32_t mask = dev->backend_copy.clocks[clock_id].cross_counter_mask;
            sup = (mask & (1u << hw_counter)) != 0;
        }
        if(for_read && !sup)
        {
            return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
        }
        if(supported != NULL)
        {
            *supported = sup ? 1u : 0u;
        }
        return HS_COMMON_VIRTIO_RTC_S_OK;
    }
    if(cross_cap == NULL)
    {
        return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
    }
    uint8_t cb_sup = 0;
    hs_common_virtio_rtc_backend_result_t res =
            cross_cap(dev, clock_id, hw_counter, &cb_sup);
    if(res != HS_COMMON_VIRTIO_RTC_BACKEND_OK)
    {
        return hs_common_virtio_rtc_backend_status(res);
    }
    if(cb_sup == 0)
    {
        return HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP;
    }
    if(supported != NULL)
    {
        *supported = 1;
    }
    return HS_COMMON_VIRTIO_RTC_S_OK;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_finish_active_locked(
        hs_common_virtio_rtc_t *dev)
{
    hs_common_virtio_rtc_req_ctx_t *ctx = &dev->req_ctx[0];
    if(ctx->state != VIRTIO_RTC_STATE_WAIT || !ctx->done)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint8_t resp[24];
    memset(resp, 0, sizeof(resp));
    uint32_t resp_size = ctx->response_size;
    if(resp_size > sizeof(resp))
    {
        resp_size = sizeof(resp);
    }
    uint8_t status = ctx->result_status;
    if(status == HS_COMMON_VIRTIO_RTC_S_OK)
    {
        if(ctx->msg_type == VIRTIO_RTC_REQ_READ)
        {
            uint64_t reading = ctx->reading_ns;
            hs_common_virtio_rtc_apply_reading_constraints(dev, ctx->clock_id, &reading);
            hs_common_virtio_encode_u64(resp + 8, reading, false);
            resp_size = 16;
        }
        else if(ctx->msg_type == VIRTIO_RTC_REQ_READ_CROSS)
        {
            uint64_t reading = ctx->reading_ns;
            uint64_t counter = ctx->counter_cycles;
            hs_common_virtio_rtc_apply_reading_constraints(dev, ctx->clock_id, &reading);
            hs_common_virtio_rtc_apply_counter_constraints(dev, ctx->clock_id,
                    ctx->hw_counter, &counter);
            hs_common_virtio_encode_u64(resp + 8, reading, false);
            hs_common_virtio_encode_u64(resp + 16, counter, false);
            resp_size = 24;
        }
    }
    hs_common_virtio_chain_t chain = ctx->chain;
    hs_common_virtio_error_t err = hs_common_virtio_rtc_emit_locked(dev, &chain, resp,
            resp_size, status);
    hs_common_virtio_rtc_ctx_clear(ctx);
    return err;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_start_active_locked(
        hs_common_virtio_rtc_t *dev, const hs_common_virtio_chain_t *chain,
        uint16_t msg_type, uint16_t clock_id, uint8_t hw_counter,
        uint32_t response_size)
{
    uint64_t token = hs_common_virtio_rtc_next_token(dev);
    hs_common_virtio_rtc_ctx_clear(&dev->req_ctx[0]);
    hs_common_virtio_rtc_req_ctx_t *ctx = &dev->req_ctx[0];
    ctx->chain = *chain;
    ctx->token = token;
    ctx->generation = dev->priv_generation;
    ctx->msg_type = msg_type;
    ctx->clock_id = clock_id;
    ctx->hw_counter = hw_counter;
    ctx->state = VIRTIO_RTC_STATE_WAIT;
    ctx->result_status = HS_COMMON_VIRTIO_RTC_S_OK;
    ctx->response_size = response_size;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_alarm_sample_locked(
        hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint64_t *now)
{
    if(dev->backend_copy.read_clock_snapshot == NULL)
    {
        return HS_COMMON_VIRTIO_RTC_S_EIO;
    }
    uint64_t reading = 0;
    hs_common_virtio_rtc_backend_result_t res =
            dev->backend_copy.read_clock_snapshot(dev,
                    clock_id, &reading);
    if(res != HS_COMMON_VIRTIO_RTC_BACKEND_OK)
    {
        return hs_common_virtio_rtc_backend_status(res);
    }
    *now = reading;
    return HS_COMMON_VIRTIO_RTC_S_OK;
}

static void hs_common_virtio_rtc_alarm_set_enabled_locked(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id, bool enabled)
{
    hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_id];
    s->alarm_event_pending = 0;
    s->alarm_enabled = enabled ? 1u : 0u;
    if(enabled)
    {
        uint64_t now = 0;
        if(hs_common_virtio_rtc_alarm_sample_locked(dev, clock_id, &now) ==
           HS_COMMON_VIRTIO_RTC_S_OK)
        {
            s->alarm_armed_above = (now >= s->alarm_time) ? 1u : 0u;
            if(now >= s->alarm_time)
            {
                s->alarm_event_pending = 1;
            }
        }
        else
        {
            s->alarm_armed_above = 0;
        }
    }
    else
    {
        s->alarm_armed_above = 0;
    }
}

static hs_common_virtio_error_t hs_common_virtio_rtc_handle_chain_locked(
        hs_common_virtio_rtc_t *dev, const hs_common_virtio_chain_t *chain)
{
    uint64_t out_len = chain->readable_len;
    uint64_t in_len = chain->writable_len;
    if(in_len == 0)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, 0, HS_COMMON_VIRTIO_RTC_S_EINVAL);
    }
    if(in_len < 8)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, 0, HS_COMMON_VIRTIO_RTC_S_EINVAL);
    }
    if(out_len < 8)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, 8, HS_COMMON_VIRTIO_RTC_S_EINVAL);
    }
    uint8_t head[8];
    hs_common_virtio_error_t err = hs_common_virtio_rtc_read_field_locked(dev, chain, 0,
            head, sizeof(head));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t msg_type = hs_common_virtio_decode_u16(head, false);
    uint32_t req_size = 0;
    uint32_t resp_size = 0;
    if(!hs_common_virtio_rtc_msg_sizes(msg_type, &req_size, &resp_size))
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, 8,
                HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP);
    }
    if(out_len < req_size)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                HS_COMMON_VIRTIO_RTC_S_EINVAL);
    }
    uint8_t body[24];
    memset(body, 0, sizeof(body));
    err = hs_common_virtio_rtc_read_field_locked(dev, chain, 8, body, req_size - 8);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint16_t clock_id = 0;
    bool has_clock = true;
    if(msg_type == VIRTIO_RTC_REQ_SET_ALARM)
    {
        clock_id = hs_common_virtio_decode_u16(body + 8, false);
    }
    else if(msg_type == VIRTIO_RTC_REQ_CFG)
    {
        has_clock = false;
    }
    else
    {
        clock_id = hs_common_virtio_decode_u16(body, false);
    }
    if(has_clock && clock_id >= dev->backend_copy.num_clocks)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                HS_COMMON_VIRTIO_RTC_S_ENODEV);
    }
    bool is_alarm_req = msg_type == VIRTIO_RTC_REQ_READ_ALARM ||
                        msg_type == VIRTIO_RTC_REQ_SET_ALARM ||
                        msg_type == VIRTIO_RTC_REQ_SET_ALARM_ENABLED;
    if(is_alarm_req)
    {
        if(!hs_common_virtio_rtc_feature_alarm(dev) ||
           dev->backend_copy.clocks[clock_id].alarm_capable == 0)
        {
            return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                    HS_COMMON_VIRTIO_RTC_S_ENODEV);
        }
    }
    uint8_t hw_counter = 0xFFu;
    if(msg_type == VIRTIO_RTC_REQ_CROSS_CAP ||
       msg_type == VIRTIO_RTC_REQ_READ_CROSS)
    {
        hw_counter = body[2];
        uint8_t supported = 0;
        uint8_t st = hs_common_virtio_rtc_cross_query(dev, clock_id, hw_counter,
                msg_type == VIRTIO_RTC_REQ_READ_CROSS, &supported);
        if(st != HS_COMMON_VIRTIO_RTC_S_OK)
        {
            return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size, st);
        }
        if(msg_type == VIRTIO_RTC_REQ_CROSS_CAP)
        {
            if(in_len < resp_size)
            {
                return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                        HS_COMMON_VIRTIO_RTC_S_EINVAL);
            }
            uint8_t resp[16];
            memset(resp, 0, sizeof(resp));
            resp[8] = supported ? 0x01u : 0u;
            return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 16,
                    HS_COMMON_VIRTIO_RTC_S_OK);
        }
    }
    if(msg_type == VIRTIO_RTC_REQ_SET_ALARM)
    {
        uint8_t flags = body[10];
        if((flags & ~VIRTIO_RTC_ALARM_ENABLED_BIT) != 0)
        {
            return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                    HS_COMMON_VIRTIO_RTC_S_EINVAL);
        }
    }
    if(msg_type == VIRTIO_RTC_REQ_SET_ALARM_ENABLED)
    {
        uint8_t flags = body[2];
        if((flags & ~VIRTIO_RTC_ALARM_ENABLED_BIT) != 0)
        {
            return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                    HS_COMMON_VIRTIO_RTC_S_EINVAL);
        }
    }
    if(in_len < resp_size)
    {
        return hs_common_virtio_rtc_emit_locked(dev, chain, NULL, resp_size,
                HS_COMMON_VIRTIO_RTC_S_EINVAL);
    }
    switch(msg_type)
    {
    case VIRTIO_RTC_REQ_CFG:
    {
        uint8_t resp[16];
        memset(resp, 0, sizeof(resp));
        hs_common_virtio_encode_u16(resp + 8, dev->backend_copy.num_clocks, false);
        return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 16,
                HS_COMMON_VIRTIO_RTC_S_OK);
    }
    case VIRTIO_RTC_REQ_CLOCK_CAP:
    {
        const hs_common_virtio_rtc_clock_info_t *info =
                &dev->backend_copy.clocks[clock_id];
        uint8_t resp[16];
        memset(resp, 0, sizeof(resp));
        resp[8] = info->type;
        resp[9] = info->leap_second_smearing;
        if(hs_common_virtio_rtc_feature_alarm(dev) && info->alarm_capable)
        {
            resp[10] = 0x01u;
        }
        return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 16,
                HS_COMMON_VIRTIO_RTC_S_OK);
    }
    case VIRTIO_RTC_REQ_READ_ALARM:
    {
        hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_id];
        uint8_t resp[24];
        memset(resp, 0, sizeof(resp));
        hs_common_virtio_encode_u64(resp + 8, s->alarm_time, false);
        resp[16] = s->alarm_enabled ? 0x01u : 0u;
        return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 24,
                HS_COMMON_VIRTIO_RTC_S_OK);
    }
    case VIRTIO_RTC_REQ_SET_ALARM:
    {
        uint64_t alarm_time = hs_common_virtio_decode_u64(body, false);
        uint8_t flags = body[10];
        hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_id];
        s->alarm_time = alarm_time;
        hs_common_virtio_rtc_alarm_set_enabled_locked(dev, clock_id,
                (flags & VIRTIO_RTC_ALARM_ENABLED_BIT) != 0);
        uint8_t resp[8];
        memset(resp, 0, sizeof(resp));
        return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 8,
                HS_COMMON_VIRTIO_RTC_S_OK);
    }
    case VIRTIO_RTC_REQ_SET_ALARM_ENABLED:
    {
        uint8_t flags = body[2];
        hs_common_virtio_rtc_alarm_set_enabled_locked(dev, clock_id,
                (flags & VIRTIO_RTC_ALARM_ENABLED_BIT) != 0);
        uint8_t resp[8];
        memset(resp, 0, sizeof(resp));
        return hs_common_virtio_rtc_emit_locked(dev, chain, resp, 8,
                HS_COMMON_VIRTIO_RTC_S_OK);
    }
    case VIRTIO_RTC_REQ_READ:
    case VIRTIO_RTC_REQ_READ_CROSS:
    {
        err = hs_common_virtio_rtc_start_active_locked(dev, chain, msg_type, clock_id,
                hw_counter, resp_size);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_rtc_req_ctx_t *ctx = &dev->req_ctx[0];
        uint64_t reading = 0;
        uint64_t counter = 0;
        hs_common_virtio_rtc_backend_result_t res = HS_COMMON_VIRTIO_RTC_BACKEND_OK;
        if(msg_type == VIRTIO_RTC_REQ_READ)
        {
            res = dev->backend_copy.read_clock(dev, ctx->token,
                    ctx, clock_id, &reading);
        }
        else
        {
            res = dev->backend_copy.read_cross(dev, ctx->token,
                    ctx, clock_id, hw_counter, &reading, &counter);
        }
        if(res == HS_COMMON_VIRTIO_RTC_BACKEND_PENDING)
        {
            ctx->async_pending = 1;
            ctx->done = 0;
            return HS_COMMON_VIRTIO_OK;
        }
        ctx->result_status = hs_common_virtio_rtc_backend_status(res);
        if(res == HS_COMMON_VIRTIO_RTC_BACKEND_OK)
        {
            ctx->reading_ns = reading;
            ctx->counter_cycles = counter;
        }
        ctx->done = 1;
        ctx->async_pending = 0;
        return hs_common_virtio_rtc_finish_active_locked(dev);
    }
    default:
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
}

static hs_common_virtio_error_t hs_common_virtio_rtc_process_requests_locked(
        hs_common_virtio_rtc_t *dev)
{
    hs_common_virtio_error_t err = hs_common_virtio_rtc_finish_active_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(hs_common_virtio_rtc_active_ctx_present(dev))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(!hs_common_virtio_rtc_active_ctx_present(dev))
    {
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_rtc_handle_chain_locked(dev, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->req_ctx[0].state == VIRTIO_RTC_STATE_WAIT &&
           dev->req_ctx[0].token != 0)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_rtc_poll_alarms_locked(hs_common_virtio_rtc_t *dev)
{
    if(dev->backend_copy.read_clock_snapshot == NULL)
    {
        return;
    }
    for(uint16_t i = 0; i < dev->backend_copy.num_clocks; i++)
    {
        const hs_common_virtio_rtc_clock_info_t *info = &dev->backend_copy.clocks[i];
        hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[i];
        if(!s->alarm_enabled || !info->alarm_capable)
        {
            continue;
        }
        uint64_t now = 0;
        hs_common_virtio_rtc_backend_result_t res =
                dev->backend_copy.read_clock_snapshot(dev, i, &now);
        if(res != HS_COMMON_VIRTIO_RTC_BACKEND_OK)
        {
            continue;
        }
        if(s->alarm_armed_above && now < s->alarm_time)
        {
            s->alarm_armed_above = 0;
            s->alarm_event_pending = 0;
        }
        else
        {
            if(!s->alarm_armed_above && now >= s->alarm_time)
            {
                s->alarm_event_pending = 1;
            }
            s->alarm_armed_above = (now >= s->alarm_time) ? 1u : 0u;
        }
    }
}

static hs_common_virtio_error_t hs_common_virtio_rtc_deliver_alarms_locked(
        hs_common_virtio_rtc_t *dev)
{
    if(!hs_common_virtio_rtc_feature_alarm(dev) ||
       (dev->base.status & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_device_queue_refresh_locked(&dev->base, 1);
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL || q->size_max == 0 || q->role == 0 || !q->flags.ready)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(true)
    {
        uint16_t clock_idx = 0;
        bool found = false;
        for(uint16_t i = 0; i < dev->backend_copy.num_clocks; i++)
        {
            if(dev->clock_state[i].alarm_event_pending &&
               dev->backend_copy.clocks[i].alarm_capable)
            {
                clock_idx = i;
                found = true;
                break;
            }
        }
        if(!found)
        {
            break;
        }
        bool has = false;
        hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(q, &has);
        if(err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(!has)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        uint32_t used_len = 0;
        bool has_write = false;
        if(chain.writable_len >= 16)
        {
            uint8_t notif[16];
            memset(notif, 0, sizeof(notif));
            hs_common_virtio_encode_u16(notif, VIRTIO_RTC_NOTIF_ALARM, false);
            hs_common_virtio_encode_u16(notif + 8, clock_idx, false);
            err = hs_common_virtio_chain_write(&chain, &dev->base.mem, 0,
                    notif, sizeof(notif), NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            used_len = 16;
            has_write = true;
            hs_common_virtio_rtc_clock_state_t *s = &dev->clock_state[clock_idx];
            s->alarm_event_pending = 0;
            s->last_notified_time = s->alarm_time;
            s->last_notified_valid = 1;
        }
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = chain.id;
        c.len = used_len;
        c.ndescs = chain.ndescs;
        c.seq = chain.seq;
        c.has_write = has_write ? 1u : 0u;
        err = hs_common_virtio_queue_complete_locked(q, &c, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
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
    bool alarm_offer = d->backend_copy.read_clock_snapshot != NULL;
    if(alarm_offer)
    {
        alarm_offer = false;
        for(uint16_t i = 0; i < d->backend_copy.num_clocks; i++)
        {
            if(d->backend_copy.clocks[i].alarm_capable)
            {
                alarm_offer = true;
                break;
            }
        }
    }
    if(alarm_offer)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_RTC_F_ALARM);
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_rtc_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return 0;
    }
    if(index == 0)
    {
        return HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX;
    }
    if(index == 1)
    {
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                HS_COMMON_VIRTIO_RTC_F_ALARM) ? HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX : 0u;
    }
    return 0;
}

static uint32_t hs_common_virtio_rtc_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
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
                HS_COMMON_VIRTIO_RTC_F_ALARM) ? 2u : 0u;
    }
    return 0;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        d->request_work_pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1)
    {
        d->alarm_work_pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

static void hs_common_virtio_rtc_cancel_active_locked(hs_common_virtio_rtc_t *dev)
{
    hs_common_virtio_rtc_req_ctx_t *ctx = &dev->req_ctx[0];
    if(ctx->token != 0 && ctx->state == VIRTIO_RTC_STATE_WAIT &&
       ctx->async_pending && dev->backend_copy.cancel != NULL)
    {
        dev->backend_copy.cancel(dev, ctx->token, ctx);
    }
    hs_common_virtio_rtc_ctx_clear(ctx);
}

static hs_common_virtio_error_t hs_common_virtio_rtc_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index == 0)
    {
        hs_common_virtio_rtc_cancel_active_locked(d);
        d->priv_generation++;
        d->request_work_pending = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    if(queue_index == 1)
    {
        d->alarm_work_pending = 0;
        for(uint16_t i = 0; i < HS_COMMON_VIRTIO_RTC_MAX_CLOCKS; i++)
        {
            d->clock_state[i].alarm_event_pending = 0;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    return HS_COMMON_VIRTIO_ERR_QUEUE;
}

static void hs_common_virtio_rtc_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL)
    {
        return;
    }
    hs_common_virtio_rtc_cancel_active_locked(d);
    d->priv_generation++;
    d->request_work_pending = 0;
    d->alarm_work_pending = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_RTC_MAX_CLOCKS; i++)
    {
        hs_common_virtio_rtc_clock_state_clear(&d->clock_state[i]);
    }
}

static hs_common_virtio_error_t hs_common_virtio_rtc_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    if(active)
    {
        hs_common_virtio_error_t err = hs_common_virtio_rtc_process_requests_locked(d);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_rtc_poll_alarms_locked(d);
        return hs_common_virtio_rtc_deliver_alarms_locked(d);
    }
    return hs_common_virtio_rtc_finish_active_locked(d);
}

static hs_common_virtio_suspend_result_t hs_common_virtio_rtc_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(hs_common_virtio_rtc_active_ctx_present(d))
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_rtc_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL || d->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_rtc_backend_t *b = d->backend;
    if(b->num_clocks > HS_COMMON_VIRTIO_RTC_MAX_CLOCKS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->num_clocks > 0 && (b->clocks == NULL || b->read_clock == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    for(uint16_t i = 0; i < b->num_clocks; i++)
    {
        const hs_common_virtio_rtc_clock_info_t *c = &b->clocks[i];
        if(!hs_common_virtio_rtc_clock_type_valid(c->type) ||
           !hs_common_virtio_rtc_smearing_valid(c->type, c->leap_second_smearing) ||
           c->alarm_capable > 1)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(c->alarm_capable && b->read_clock_snapshot == NULL)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        if(b->read_cross == NULL && c->cross_counter_mask != 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *b;
    d->backend = &d->backend_copy;
    d->next_token = 0;
    d->priv_generation = 0;
    d->request_work_pending = 0;
    d->alarm_work_pending = 0;
    d->reserved_flags = 0;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX; i++)
    {
        hs_common_virtio_rtc_ctx_clear(&d->req_ctx[i]);
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_RTC_MAX_CLOCKS; i++)
    {
        hs_common_virtio_rtc_clock_state_clear(&d->clock_state[i]);
    }
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_rtc_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_rtc_t *d = (hs_common_virtio_rtc_t *)dev;
    if(d == NULL)
    {
        return;
    }
    hs_common_virtio_rtc_cancel_active_locked(d);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX; i++)
    {
        hs_common_virtio_rtc_ctx_clear(&d->req_ctx[i]);
    }
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

static bool hs_common_virtio_rtc_complete_match_locked(hs_common_virtio_rtc_t *dev, void *ctxp,
        uint64_t token)
{
    if(dev == NULL || ctxp == NULL || token == 0)
    {
        return false;
    }
    hs_common_virtio_rtc_req_ctx_t *ctx = &dev->req_ctx[0];
    return ctxp == (void *)ctx && ctx->token == token && token != 0 &&
           ctx->generation == dev->priv_generation &&
           ctx->state == VIRTIO_RTC_STATE_WAIT && ctx->async_pending && !ctx->done;
}

void hs_common_virtio_rtc_complete_read_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns)
{
    if(!hs_common_virtio_rtc_complete_match_locked(dev, ctx, token))
    {
        return;
    }
    hs_common_virtio_rtc_req_ctx_t *act = &dev->req_ctx[0];
    if(act->msg_type != VIRTIO_RTC_REQ_READ)
    {
        return;
    }
    act->reading_ns = reading_ns;
    act->result_status = HS_COMMON_VIRTIO_RTC_S_OK;
    act->done = 1;
    act->async_pending = 0;
}

void hs_common_virtio_rtc_complete_read(hs_common_virtio_rtc_t *dev, void *ctx,
        uint64_t token, uint64_t reading_ns)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_rtc_complete_read_locked(dev, ctx, token, reading_ns);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

void hs_common_virtio_rtc_complete_read_cross_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles)
{
    if(!hs_common_virtio_rtc_complete_match_locked(dev, ctx, token))
    {
        return;
    }
    hs_common_virtio_rtc_req_ctx_t *act = &dev->req_ctx[0];
    if(act->msg_type != VIRTIO_RTC_REQ_READ_CROSS)
    {
        return;
    }
    act->reading_ns = reading_ns;
    act->counter_cycles = counter_cycles;
    act->result_status = HS_COMMON_VIRTIO_RTC_S_OK;
    act->done = 1;
    act->async_pending = 0;
}

void hs_common_virtio_rtc_complete_read_cross(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_rtc_complete_read_cross_locked(dev, ctx, token, reading_ns,
            counter_cycles);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

void hs_common_virtio_rtc_complete_error_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint8_t status)
{
    if(!hs_common_virtio_rtc_complete_match_locked(dev, ctx, token))
    {
        return;
    }
    hs_common_virtio_rtc_req_ctx_t *act = &dev->req_ctx[0];
    act->result_status = hs_common_virtio_rtc_status_normalize(status);
    act->done = 1;
    act->async_pending = 0;
}

void hs_common_virtio_rtc_complete_error(hs_common_virtio_rtc_t *dev, void *ctx,
        uint64_t token, uint8_t status)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_rtc_complete_error_locked(dev, ctx, token, status);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

void hs_common_virtio_rtc_notify_alarm_locked(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id)
{
    if(dev == NULL || clock_id >= dev->backend_copy.num_clocks)
    {
        return;
    }
    if(dev->backend_copy.clocks[clock_id].alarm_capable == 0 ||
       !hs_common_virtio_rtc_feature_alarm(dev))
    {
        return;
    }
    dev->clock_state[clock_id].alarm_event_pending = 1;
}

void hs_common_virtio_rtc_notify_alarm(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_rtc_notify_alarm_locked(dev, clock_id);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_rtc_get_size(void)
{
    return sizeof(hs_common_virtio_rtc_t);
}

hs_common_virtio_error_t hs_common_virtio_rtc_init(hs_common_virtio_rtc_t *dev,
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_RTC;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 0;
    ops->queue_count_max = 2;
    ops->get_features = hs_common_virtio_rtc_get_features;
    ops->validate_features = hs_common_virtio_rtc_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = NULL;
    ops->config_read = NULL;
    ops->config_write = NULL;
    ops->queue_size_max_get = hs_common_virtio_rtc_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_rtc_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_rtc_queue_notify;
    ops->queue_reset = hs_common_virtio_rtc_queue_reset;
    ops->suspend_ready = hs_common_virtio_rtc_suspend_ready;
    ops->reset = hs_common_virtio_rtc_reset;
    ops->loop = hs_common_virtio_rtc_loop_internal;
    ops->init = hs_common_virtio_rtc_ops_init;
    ops->deinit = hs_common_virtio_rtc_ops_deinit;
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

void hs_common_virtio_rtc_deinit(hs_common_virtio_rtc_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_rtc_loop(hs_common_virtio_rtc_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void hs_common_virtio_rtc_runtime_init(hs_common_virtio_rtc_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_rtc_runtime_set_io(hs_common_virtio_rtc_runtime_t *runtime,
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

void hs_common_virtio_rtc_runtime_get_io(const hs_common_virtio_rtc_runtime_t *runtime,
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

void hs_common_virtio_rtc_runtime_set_transport_version(hs_common_virtio_rtc_runtime_t *runtime,
        uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_rtc_runtime_get_transport_version(const hs_common_virtio_rtc_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_rtc_clock_info_init(
        hs_common_virtio_rtc_clock_info_t *clock_info)
{
    if(clock_info == NULL)
    {
        return;
    }
    memset(clock_info, 0, sizeof(*clock_info));
}

void hs_common_virtio_rtc_clock_info_set_type(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t type,
        uint8_t leap_second_smearing)
{
    if(clock_info == NULL)
    {
        return;
    }
    clock_info->type = type;
    clock_info->leap_second_smearing = leap_second_smearing;
}

void hs_common_virtio_rtc_clock_info_get_type(
        const hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t *type,
        uint8_t *leap_second_smearing)
{
    if(type != NULL)
    {
        *type = clock_info != NULL ? clock_info->type : 0u;
    }
    if(leap_second_smearing != NULL)
    {
        *leap_second_smearing = clock_info != NULL ?
                clock_info->leap_second_smearing : 0u;
    }
}

void hs_common_virtio_rtc_clock_info_set_alarm_capable(
        hs_common_virtio_rtc_clock_info_t *clock_info, bool alarm_capable)
{
    if(clock_info == NULL)
    {
        return;
    }
    clock_info->alarm_capable = alarm_capable ? 1u : 0u;
}

bool hs_common_virtio_rtc_clock_info_get_alarm_capable(
        const hs_common_virtio_rtc_clock_info_t *clock_info)
{
    return clock_info != NULL && clock_info->alarm_capable != 0;
}

void hs_common_virtio_rtc_clock_info_set_cross_counter_mask(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint32_t mask)
{
    if(clock_info == NULL)
    {
        return;
    }
    clock_info->cross_counter_mask = mask;
}

uint32_t hs_common_virtio_rtc_clock_info_get_cross_counter_mask(
        const hs_common_virtio_rtc_clock_info_t *clock_info)
{
    return clock_info != NULL ? clock_info->cross_counter_mask : 0u;
}

void hs_common_virtio_rtc_backend_init(hs_common_virtio_rtc_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_rtc_backend_set_usr(hs_common_virtio_rtc_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_rtc_backend_get_usr(const hs_common_virtio_rtc_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_rtc_backend_set_clocks(hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t *clocks, uint16_t num_clocks)
{
    if(backend == NULL)
    {
        return;
    }
    backend->clocks = clocks;
    backend->num_clocks = num_clocks;
}

void hs_common_virtio_rtc_backend_get_clocks(
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t **clocks, uint16_t *num_clocks)
{
    if(clocks != NULL)
    {
        *clocks = backend != NULL ? backend->clocks : NULL;
    }
    if(num_clocks != NULL)
    {
        *num_clocks = backend != NULL ? backend->num_clocks : 0u;
    }
}

void hs_common_virtio_rtc_backend_set_clock_callbacks(
        hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (*read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (*cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported))
{
    if(backend == NULL)
    {
        return;
    }
    backend->read_clock_snapshot = read_clock_snapshot;
    backend->read_clock = read_clock;
    backend->read_cross = read_cross;
    backend->cross_cap = cross_cap;
}

void hs_common_virtio_rtc_backend_get_clock_callbacks(
        const hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (**read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (**cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported))
{
    if(read_clock_snapshot != NULL)
    {
        *read_clock_snapshot = backend != NULL ? backend->read_clock_snapshot : NULL;
    }
    if(read_clock != NULL)
    {
        *read_clock = backend != NULL ? backend->read_clock : NULL;
    }
    if(read_cross != NULL)
    {
        *read_cross = backend != NULL ? backend->read_cross : NULL;
    }
    if(cross_cap != NULL)
    {
        *cross_cap = backend != NULL ? backend->cross_cap : NULL;
    }
}

void hs_common_virtio_rtc_backend_set_lifecycle(
        hs_common_virtio_rtc_backend_t *backend,
        void (*cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_rtc_t *dev))
{
    if(backend == NULL)
    {
        return;
    }
    backend->cancel = cancel;
    backend->suspend = suspend;
    backend->deinit = deinit;
}

void hs_common_virtio_rtc_backend_get_lifecycle(
        const hs_common_virtio_rtc_backend_t *backend,
        void (**cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_rtc_t *dev))
{
    if(cancel != NULL)
    {
        *cancel = backend != NULL ? backend->cancel : NULL;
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

