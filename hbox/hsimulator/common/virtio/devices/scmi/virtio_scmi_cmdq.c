/***************************************************************
 * Name:      virtio_scmi_cmdq.c
 * Purpose:   实现virtio-scmi命令队列处理与响应
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scmi_internal.h"
#include <string.h>

#define VIRTIO_SCMI_CMD_LOOP_LIMIT 16u

static uint32_t hs_common_scmi_rd32(const uint8_t *buf)
{
    return hs_common_virtio_decode_u32(buf, false);
}

static void hs_common_scmi_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static uint32_t hs_common_scmi_norm_hdr(uint32_t hdr)
{
    /* 保留 message_id(0..7), protocol_id(10..17), token_id(18..27) */
    return hdr & 0x0ffffcffu;
}

void virtio_scmi_cmd_clear_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(&dev->cmd, 0, sizeof(dev->cmd));
    dev->cmd.dev = dev;
}

void virtio_scmi_cmd_cancel_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->cmd.active && dev->cmd.token != 0 && dev->backend != NULL &&
       dev->backend->cancel != NULL)
    {
        dev->backend->cancel(dev, dev->cmd.token, &dev->cmd);
    }
    dev->cmd.token = 0;
    virtio_scmi_cmd_clear_locked(dev);
}

static hs_common_virtio_error_t hs_common_scmi_cmd_complete_locked(
        hs_common_virtio_scmi_t *dev, uint32_t used_len, bool has_write)
{
    hs_common_virtio_scmi_cmd_slot_t *slot = &dev->cmd;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        virtio_scmi_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = used_len;
    c.has_write = has_write ? 1u : 0u;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    virtio_scmi_cmd_clear_locked(dev);
    return err;
}

static hs_common_virtio_error_t hs_common_scmi_cmd_complete_zero_locked(
        hs_common_virtio_scmi_t *dev)
{
    return hs_common_scmi_cmd_complete_locked(dev, 0, false);
}

static hs_common_virtio_error_t hs_common_scmi_cmd_respond_status_locked(
        hs_common_virtio_scmi_t *dev, uint32_t req_hdr, int32_t status)
{
    hs_common_virtio_scmi_cmd_slot_t *slot = &dev->cmd;
    if(slot->chain.writable_len < 8u)
    {
        return hs_common_scmi_cmd_complete_zero_locked(dev);
    }
    uint8_t buf[8];
    hs_common_scmi_wr32(buf + 0, hs_common_scmi_norm_hdr(req_hdr));
    hs_common_scmi_wr32(buf + 4, (uint32_t)status);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_scmi_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return hs_common_scmi_cmd_complete_locked(dev, 8u, true);
}

static hs_common_virtio_error_t hs_common_scmi_cmd_finish_locked(
        hs_common_virtio_scmi_t *dev, int transport_status)
{
    hs_common_virtio_scmi_cmd_slot_t *slot = &dev->cmd;
    if(transport_status != 0)
    {
        if(transport_status >= SCMI_ERR_PROTOCOL && transport_status <= SCMI_ERR_SUPPORT)
        {
            slot->out_status = transport_status;
        }
        else
        {
            slot->out_status = SCMI_ERR_GENERIC;
        }
        slot->out_len = 0;
    }
    bool p2a = virtio_scmi_neg_locked(dev, VIRTIO_SCMI_F_P2A_CHANNELS);
    if(!p2a && (slot->wants_delayed != 0 || slot->wants_notification != 0))
    {
        slot->out_status = SCMI_ERR_SUPPORT;
        slot->out_len = 0;
    }
    if(slot->out_status != SCMI_SUCCESS)
    {
        slot->out_len = 0;
    }
    if(slot->out_len > slot->out_cap ||
       slot->out_len > HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE - 8u)
    {
        slot->out_status = SCMI_ERR_PARAMS;
        slot->out_len = 0;
    }
    uint32_t hdr_src = slot->out_hdr_valid != 0 ? slot->out_hdr : slot->req_hdr;
    uint32_t hdr = hs_common_scmi_norm_hdr(hdr_src);
    if(slot->out_status == SCMI_SUCCESS &&
       (uint64_t)8u + slot->out_len > slot->chain.writable_len)
    {
        slot->out_status = SCMI_ERR_PARAMS;
        slot->out_len = 0;
    }
    if(slot->out_status != SCMI_SUCCESS)
    {
        slot->out_len = 0;
    }
    uint8_t buf[8];
    hs_common_scmi_wr32(buf + 0, hdr);
    hs_common_scmi_wr32(buf + 4, (uint32_t)slot->out_status);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_scmi_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(slot->out_len > 0)
    {
        if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 8,
                slot->out_payload, slot->out_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_scmi_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    return hs_common_scmi_cmd_complete_locked(dev, 8u + slot->out_len, true);
}

hs_common_virtio_error_t virtio_scmi_cmd_handle_completion_locked(
        hs_common_virtio_scmi_t *dev, int status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    dev->cmd.pending = 0;
    dev->cmd.completion_ready = 0;
    return hs_common_scmi_cmd_finish_locked(dev, status);
}

hs_common_virtio_error_t virtio_scmi_cmd_process_locked(hs_common_virtio_scmi_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_SCMI_CMD_LOOP_LIMIT; limit++)
    {
        hs_common_virtio_scmi_cmd_slot_t *slot = &dev->cmd;
        if(slot->active)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        virtio_scmi_cmd_clear_locked(dev);
        slot = &dev->cmd;
        slot->active = 1;
        slot->chain = chain;
        if(chain.readable_len < 4u || chain.writable_len < 8u)
        {
            err = hs_common_scmi_cmd_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdrbuf[4];
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, hdrbuf,
                sizeof(hdrbuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_scmi_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t hdr = hs_common_scmi_rd32(hdrbuf);
        slot->req_hdr = hdr;
        if(((hdr >> 8) & 0x3u) != 0u)
        {
            err = hs_common_scmi_cmd_respond_status_locked(dev, hdr, SCMI_ERR_PROTOCOL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint64_t params_len64 = chain.readable_len - 4u;
        if(params_len64 > HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE - 4u)
        {
            err = hs_common_scmi_cmd_respond_status_locked(dev, hdr, SCMI_ERR_PARAMS);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint32_t params_len = (uint32_t)params_len64;
        if(params_len > 0)
        {
            memset(slot->req_params, 0, sizeof(slot->req_params));
            if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 4,
                    slot->req_params, params_len, NULL) != HS_COMMON_VIRTIO_OK)
            {
                virtio_scmi_cmd_clear_locked(dev);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        slot->req_params_len = params_len;
        slot->out_hdr = hdr;
        slot->out_hdr_valid = 0;
        slot->out_status = SCMI_SUCCESS;
        slot->out_len = 0;
        slot->out_cap = HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE - 8u;
        slot->wants_delayed = 0;
        slot->wants_notification = 0;
        memset(slot->out_payload, 0, sizeof(slot->out_payload));
        slot->token = virtio_scmi_next_token_locked(dev);
        slot->pending = 0;
        if(dev->backend->command == NULL)
        {
            err = hs_common_scmi_cmd_finish_locked(dev, SCMI_ERR_GENERIC);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        bool p2a_enabled = virtio_scmi_neg_locked(dev, VIRTIO_SCMI_F_P2A_CHANNELS);
        int st = dev->backend->command(dev, slot->token, slot,
                hdr, slot->req_params, params_len, p2a_enabled,
                &slot->out_hdr, &slot->out_hdr_valid, &slot->out_status,
                slot->out_payload, slot->out_cap, &slot->out_len,
                &slot->wants_delayed, &slot->wants_notification);
        if(st == HS_COMMON_VIRTIO_SCMI_PENDING)
        {
            slot->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        err = hs_common_scmi_cmd_finish_locked(dev, st);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(slot->active)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
