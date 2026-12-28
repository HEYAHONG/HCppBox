/***************************************************************
 * Name:      virtio_fs_req.c
 * Purpose:   实现virtio-fs请求解析与完成
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_fs_internal.h"
#include <string.h>

#define VIRTIO_FS_FUSE_IN_HEADER_SIZE 40u
#define VIRTIO_FS_FUSE_OUT_HEADER_SIZE 16u

static uint64_t hs_common_virtio_fs_next_token(hs_common_virtio_fs_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

void virtio_fs_slot_reset(hs_common_virtio_fs_slot_t *slot)
{
    if(slot != NULL)
    {
        memset(slot, 0, sizeof(*slot));
        slot->state = VIRTIO_FS_SLOT_IDLE;
    }
}

static hs_common_virtio_fs_slot_t *hs_common_virtio_fs_find_slot_by_token(
        hs_common_virtio_fs_t *dev, uint64_t token)
{
    if(dev == NULL || token == 0)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
    {
        hs_common_virtio_fs_slot_t *s = &dev->hiprio_slots[i];
        if(s->state == VIRTIO_FS_SLOT_ACTIVE && s->token == token)
        {
            return s;
        }
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
        {
            hs_common_virtio_fs_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_FS_SLOT_ACTIVE && s->token == token)
            {
                return s;
            }
        }
    }
    return NULL;
}

static uint32_t hs_common_virtio_fs_req_pool_index(hs_common_virtio_fs_t *dev, uint32_t queue_index)
{
    bool notify = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_FS_F_NOTIFICATION);
    if(notify)
    {
        if(queue_index < 2)
        {
            return 0xffffffffu;
        }
        uint32_t idx = queue_index - 2u;
        return idx < dev->config.num_request_queues ? idx : 0xffffffffu;
    }
    if(queue_index < 1)
    {
        return 0xffffffffu;
    }
    uint32_t idx = queue_index - 1u;
    return idx < dev->config.num_request_queues ? idx : 0xffffffffu;
}

hs_common_virtio_error_t virtio_fs_complete_chain_locked(hs_common_virtio_fs_t *dev,
        uint32_t queue_index, const hs_common_virtio_chain_t *chain,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, queue_index);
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

hs_common_virtio_error_t virtio_fs_complete_slot_locked(hs_common_virtio_fs_t *dev,
        hs_common_virtio_fs_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_FS_SLOT_ACTIVE)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_chain_t chain = slot->chain;
    uint32_t used_len = 0;
    bool has_write = false;
    bool no_reply = slot->no_reply != 0 ||
            slot->opcode == HS_COMMON_VIRTIO_FS_FUSE_FORGET ||
            slot->opcode == HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET ||
            slot->writable_len < VIRTIO_FS_FUSE_OUT_HEADER_SIZE;
    if(!no_reply)
    {
        int32_t error = slot->error;
        uint32_t payload_len = slot->payload_len;
        if(payload_len > slot->payload_capacity)
        {
            error = -5;
            payload_len = 0;
        }
        uint8_t hdr[VIRTIO_FS_FUSE_OUT_HEADER_SIZE];
        memset(hdr, 0, sizeof(hdr));
        virtio_fs_encode_u32_endian(hdr, 16u + payload_len, slot->big_endian);
        virtio_fs_encode_u32_endian(hdr + 4, (uint32_t)error, slot->big_endian);
        virtio_fs_encode_u64_endian(hdr + 8, slot->unique, slot->big_endian);
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
                &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 16u + payload_len;
        has_write = true;
    }
    uint32_t qidx = slot->queue_index;
    hs_common_virtio_error_t err = virtio_fs_complete_chain_locked(dev, qidx, &chain,
            used_len, has_write);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_fs_slot_reset(slot);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_fs_write_error_reply_locked(
        hs_common_virtio_fs_t *dev, uint32_t qidx, const hs_common_virtio_chain_t *chain,
        uint32_t big_endian, uint64_t unique, int32_t error)
{
    uint32_t used_len = 0;
    bool has_write = false;
    if(chain->writable_len >= 16)
    {
        uint8_t hdr[VIRTIO_FS_FUSE_OUT_HEADER_SIZE];
        memset(hdr, 0, sizeof(hdr));
        virtio_fs_encode_u32_endian(hdr, 16u, big_endian);
        virtio_fs_encode_u32_endian(hdr + 4, (uint32_t)error, big_endian);
        virtio_fs_encode_u64_endian(hdr + 8, unique, big_endian);
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        used_len = 16;
        has_write = true;
    }
    return virtio_fs_complete_chain_locked(dev, qidx, chain, used_len, has_write);
}

static bool hs_common_virtio_fs_hiprio_opcode_allowed(uint32_t opcode)
{
    return opcode == HS_COMMON_VIRTIO_FS_FUSE_INTERRUPT ||
           opcode == HS_COMMON_VIRTIO_FS_FUSE_FORGET ||
           opcode == HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET;
}

static hs_common_virtio_fs_slot_t *hs_common_virtio_fs_alloc_slot(hs_common_virtio_fs_t *dev,
        uint32_t qidx, uint32_t role)
{
    if(role == HS_COMMON_VIRTIO_FS_ROLE_HIPRIO)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
        {
            if(dev->hiprio_slots[i].state == VIRTIO_FS_SLOT_IDLE)
            {
                return &dev->hiprio_slots[i];
            }
        }
        return NULL;
    }
    if(role == HS_COMMON_VIRTIO_FS_ROLE_REQUEST)
    {
        uint32_t pool = hs_common_virtio_fs_req_pool_index(dev, qidx);
        if(pool >= HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES)
        {
            return NULL;
        }
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
        {
            if(dev->req_slots[pool][i].state == VIRTIO_FS_SLOT_IDLE)
            {
                return &dev->req_slots[pool][i];
            }
        }
    }
    return NULL;
}

static hs_common_virtio_fs_slot_t *hs_common_virtio_fs_oldest_active_on_queue(
        hs_common_virtio_fs_t *dev, uint32_t qidx, uint32_t role);

static hs_common_virtio_error_t hs_common_virtio_fs_try_complete_slot_locked(
        hs_common_virtio_fs_t *dev, hs_common_virtio_fs_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_FS_SLOT_ACTIVE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_fs_slot_t *oldest = hs_common_virtio_fs_oldest_active_on_queue(dev,
            slot->queue_index, slot->queue_role);
    if(oldest != slot)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!slot->done)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_fs_complete_slot_locked(dev, slot);
}

static hs_common_virtio_error_t hs_common_virtio_fs_handle_chain_locked(
        hs_common_virtio_fs_t *dev, uint32_t qidx, uint32_t role,
        const hs_common_virtio_chain_t *chain)
{
    uint64_t rlen = chain->readable_len;
    uint64_t wlen = chain->writable_len;
    if(rlen > 0xffffffffULL || wlen > 0xffffffffULL)
    {
        /* u32 协议长度/used.len 无法表示超大链，安全丢弃不截断。 */
        return virtio_fs_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    if(rlen < VIRTIO_FS_FUSE_IN_HEADER_SIZE)
    {
        return virtio_fs_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    uint8_t opcode_raw[4];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain, &dev->base.mem,
            4, opcode_raw, sizeof(opcode_raw), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    bool is_le_init = opcode_raw[0] == 0x1au && opcode_raw[1] == 0 &&
                      opcode_raw[2] == 0 && opcode_raw[3] == 0;
    bool is_be_init = opcode_raw[0] == 0 && opcode_raw[1] == 0 &&
                      opcode_raw[2] == 0 && opcode_raw[3] == 0x1au;
    bool is_init = is_le_init || is_be_init;
    if(!dev->flags.session_valid && !is_init)
    {
        return virtio_fs_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    uint32_t big_endian = 0;
    if(is_init)
    {
        big_endian = (is_be_init && !is_le_init) ? 1u : 0u;
    }
    else
    {
        big_endian = dev->flags.session_big_endian ? 1u : 0u;
    }
    uint8_t hdr[VIRTIO_FS_FUSE_IN_HEADER_SIZE];
    err = hs_common_virtio_chain_read(chain, &dev->base.mem, 0, hdr,
            sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t in_len = virtio_fs_decode_u32_big(hdr, big_endian);
    uint32_t opcode = virtio_fs_decode_u32_big(hdr + 4, big_endian);
    uint64_t unique = virtio_fs_decode_u64_big(hdr + 8, big_endian);
    uint64_t nodeid = virtio_fs_decode_u64_big(hdr + 16, big_endian);
    uint32_t uid = virtio_fs_decode_u32_big(hdr + 24, big_endian);
    uint32_t gid = virtio_fs_decode_u32_big(hdr + 28, big_endian);
    uint32_t pid = virtio_fs_decode_u32_big(hdr + 32, big_endian);
    uint16_t total_extlen = virtio_fs_decode_u16_big(hdr + 36, big_endian);
    if(is_init && wlen < 16)
    {
        return virtio_fs_complete_chain_locked(dev, qidx, chain, 0, false);
    }
    if(in_len < VIRTIO_FS_FUSE_IN_HEADER_SIZE || (uint64_t)in_len != rlen)
    {
        return hs_common_virtio_fs_write_error_reply_locked(dev, qidx, chain, big_endian,
                unique, -22);
    }
    if(role == HS_COMMON_VIRTIO_FS_ROLE_HIPRIO &&
       !hs_common_virtio_fs_hiprio_opcode_allowed(opcode))
    {
        return hs_common_virtio_fs_write_error_reply_locked(dev, qidx, chain, big_endian,
                unique, -22);
    }
    if(is_init)
    {
        dev->flags.session_valid = 1;
        dev->flags.session_big_endian = big_endian ? 1u : 0u;
        dev->backend_copy.session_reset(dev, true,
                big_endian != 0);
    }
    hs_common_virtio_fs_slot_t *slot = hs_common_virtio_fs_alloc_slot(dev, qidx, role);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_fs_slot_reset(slot);
    slot->state = VIRTIO_FS_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = hs_common_virtio_fs_next_token(dev);
    slot->queue_index = qidx;
    slot->queue_role = role;
    slot->order = ++dev->next_order;
    slot->big_endian = big_endian;
    slot->opcode = opcode;
    slot->unique = unique;
    slot->writable_len = (uint32_t)wlen;
    slot->payload_capacity = wlen >= 16 ? (uint32_t)(wlen - 16u) : 0u;
    slot->is_init = is_init ? 1u : 0u;
    slot->from_hiprio = role == HS_COMMON_VIRTIO_FS_ROLE_HIPRIO ? 1u : 0u;
    slot->no_reply = (opcode == HS_COMMON_VIRTIO_FS_FUSE_FORGET ||
                      opcode == HS_COMMON_VIRTIO_FS_FUSE_BATCH_FORGET ||
                      wlen < 16) ? 1u : 0u;
    hs_common_virtio_fs_req_view_t view;
    memset(&view, 0, sizeof(view));
    view.opcode = opcode;
    view.unique = unique;
    view.nodeid = nodeid;
    view.uid = uid;
    view.gid = gid;
    view.pid = pid;
    view.total_extlen = total_extlen;
    view.in_len = in_len;
    view.datain_len = (uint32_t)(rlen - VIRTIO_FS_FUSE_IN_HEADER_SIZE);
    view.writable_len = slot->writable_len;
    view.payload_capacity = slot->payload_capacity;
    view.big_endian = big_endian;
    view.is_init = slot->is_init;
    view.from_hiprio = slot->from_hiprio;
    view.legacy = hs_common_virtio_device_is_legacy_locked(&dev->base) ? 1u : 0u;
    view.queue_index = qidx;
    view.queue_role = role;
    hs_common_virtio_fs_backend_status_t st = dev->backend_copy.submit(
            dev, &view, slot->token, slot);
    if(st == HS_COMMON_VIRTIO_FS_BACKEND_PENDING)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(st == HS_COMMON_VIRTIO_FS_BACKEND_ERROR)
    {
        slot->error = -5;
        slot->payload_len = 0;
        slot->done = 1;
    }
    else if(st == HS_COMMON_VIRTIO_FS_BACKEND_DONE)
    {
        if(!slot->done)
        {
            slot->error = 0;
            slot->payload_len = 0;
            slot->done = 1;
        }
    }
    else
    {
        slot->error = -5;
        slot->payload_len = 0;
        slot->done = 1;
    }
    return hs_common_virtio_fs_try_complete_slot_locked(dev, slot);
}

hs_common_virtio_error_t virtio_fs_consume_queue_step_locked(
        hs_common_virtio_fs_t *dev, uint32_t queue_index, bool *processed)
{
    if(processed != NULL)
    {
        *processed = false;
    }
    uint32_t role = hs_common_virtio_device_queue_role_locked(&dev->base, queue_index);
    if(role != HS_COMMON_VIRTIO_FS_ROLE_HIPRIO &&
       role != HS_COMMON_VIRTIO_FS_ROLE_REQUEST)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, queue_index);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(hs_common_virtio_fs_alloc_slot(dev, queue_index, role) == NULL)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t chain;
    hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
    if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_fs_handle_chain_locked(dev, queue_index, role, &chain);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(processed != NULL && !dev->base.flags.resetting)
    {
        *processed = true;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_fs_slot_t *hs_common_virtio_fs_oldest_active_on_queue(
        hs_common_virtio_fs_t *dev, uint32_t qidx, uint32_t role)
{
    hs_common_virtio_fs_slot_t *oldest = NULL;
    if(role == HS_COMMON_VIRTIO_FS_ROLE_HIPRIO)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_HIPRIO_SLOTS; i++)
        {
            hs_common_virtio_fs_slot_t *s = &dev->hiprio_slots[i];
            if(s->state == VIRTIO_FS_SLOT_ACTIVE &&
               (oldest == NULL || s->order < oldest->order))
            {
                oldest = s;
            }
        }
        return oldest;
    }
    uint32_t pool = hs_common_virtio_fs_req_pool_index(dev, qidx);
    if(pool >= HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FS_REQ_SLOTS; i++)
    {
        hs_common_virtio_fs_slot_t *s = &dev->req_slots[pool][i];
        if(s->state == VIRTIO_FS_SLOT_ACTIVE &&
           (oldest == NULL || s->order < oldest->order))
        {
            oldest = s;
        }
    }
    return oldest;
}

hs_common_virtio_error_t virtio_fs_process_done_slots_locked(hs_common_virtio_fs_t *dev)
{
    bool progress = true;
    while(progress)
    {
        progress = false;
        uint32_t count = dev->base.queue_count_max;
        for(uint32_t qidx = 0; qidx < count; qidx++)
        {
            uint32_t role = hs_common_virtio_device_queue_role_locked(&dev->base, qidx);
            if(role != HS_COMMON_VIRTIO_FS_ROLE_HIPRIO &&
               role != HS_COMMON_VIRTIO_FS_ROLE_REQUEST)
            {
                continue;
            }
            hs_common_virtio_fs_slot_t *s =
                    hs_common_virtio_fs_oldest_active_on_queue(dev, qidx, role);
            if(s != NULL && s->done)
            {
                hs_common_virtio_error_t err = virtio_fs_complete_slot_locked(dev, s);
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

static hs_common_virtio_fs_slot_t *hs_common_virtio_fs_slot_by_token_checked(
        hs_common_virtio_fs_t *dev, uint64_t token, void *ctx)
{
    hs_common_virtio_fs_slot_t *s = hs_common_virtio_fs_find_slot_by_token(dev, token);
    (void)ctx;
    return s;
}

bool hs_common_virtio_fs_req_read_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    hs_common_virtio_fs_slot_t *s = hs_common_virtio_fs_find_slot_by_token(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > s->chain.readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem, offset,
            buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_fs_req_read_datain_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    hs_common_virtio_fs_slot_t *s = hs_common_virtio_fs_find_slot_by_token(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if(s->chain.readable_len < VIRTIO_FS_FUSE_IN_HEADER_SIZE)
    {
        return false;
    }
    uint64_t data_len = s->chain.readable_len - VIRTIO_FS_FUSE_IN_HEADER_SIZE;
    if((uint64_t)offset + (uint64_t)len > data_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem,
            VIRTIO_FS_FUSE_IN_HEADER_SIZE + offset, buf, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_fs_req_write_payload_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len)
{
    hs_common_virtio_fs_slot_t *s = hs_common_virtio_fs_find_slot_by_token(dev, token);
    if(s == NULL || (buf == NULL && len != 0) || s->writable_len < 16)
    {
        return false;
    }
    uint64_t cap = (uint64_t)s->writable_len - 16u;
    if((uint64_t)offset + (uint64_t)len > cap)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem,
            VIRTIO_FS_FUSE_OUT_HEADER_SIZE + offset, buf, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_fs_req_complete_locked(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply)
{
    hs_common_virtio_fs_slot_t *s = hs_common_virtio_fs_slot_by_token_checked(dev, token, ctx);
    if(s == NULL || s->done)
    {
        return;
    }
    s->error = error;
    s->payload_len = payload_len;
    if(no_reply)
    {
        s->no_reply = 1;
    }
    s->done = 1;
}

void hs_common_virtio_fs_notify_pending_locked(hs_common_virtio_fs_t *dev)
{
    if(dev != NULL)
    {
        dev->flags.notify_pending = 1;
    }
}

bool hs_common_virtio_fs_req_read(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_fs_req_read_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_fs_req_read_datain(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_fs_req_read_datain_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_fs_req_write_payload(hs_common_virtio_fs_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_fs_req_write_payload_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_fs_req_complete(hs_common_virtio_fs_t *dev, uint64_t token,
        void *ctx, int32_t error, uint32_t payload_len, bool no_reply)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_fs_req_complete_locked(dev, token, ctx, error, payload_len, no_reply);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_fs_notify_pending(hs_common_virtio_fs_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_fs_notify_pending_locked(dev);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

void hs_common_virtio_fs_req_view_init(hs_common_virtio_fs_req_view_t *view)
{
    if(view != NULL)
    {
        memset(view, 0, sizeof(*view));
    }
}

void hs_common_virtio_fs_req_view_set_request(hs_common_virtio_fs_req_view_t *view,
        uint32_t opcode, uint64_t unique, uint64_t nodeid,
        uint32_t uid, uint32_t gid, uint32_t pid, uint16_t total_extlen)
{
    if(view == NULL)
    {
        return;
    }
    view->opcode = opcode;
    view->unique = unique;
    view->nodeid = nodeid;
    view->uid = uid;
    view->gid = gid;
    view->pid = pid;
    view->total_extlen = total_extlen;
}

void hs_common_virtio_fs_req_view_get_request(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *opcode, uint64_t *unique, uint64_t *nodeid,
        uint32_t *uid, uint32_t *gid, uint32_t *pid, uint16_t *total_extlen)
{
    if(opcode != NULL) *opcode = view != NULL ? view->opcode : 0u;
    if(unique != NULL) *unique = view != NULL ? view->unique : 0u;
    if(nodeid != NULL) *nodeid = view != NULL ? view->nodeid : 0u;
    if(uid != NULL) *uid = view != NULL ? view->uid : 0u;
    if(gid != NULL) *gid = view != NULL ? view->gid : 0u;
    if(pid != NULL) *pid = view != NULL ? view->pid : 0u;
    if(total_extlen != NULL) *total_extlen = view != NULL ? view->total_extlen : 0u;
}

void hs_common_virtio_fs_req_view_set_layout(hs_common_virtio_fs_req_view_t *view,
        uint32_t in_len, uint32_t datain_len,
        uint32_t writable_len, uint32_t payload_capacity)
{
    if(view == NULL)
    {
        return;
    }
    view->in_len = in_len;
    view->datain_len = datain_len;
    view->writable_len = writable_len;
    view->payload_capacity = payload_capacity;
}

void hs_common_virtio_fs_req_view_get_layout(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *in_len, uint32_t *datain_len,
        uint32_t *writable_len, uint32_t *payload_capacity)
{
    if(in_len != NULL) *in_len = view != NULL ? view->in_len : 0u;
    if(datain_len != NULL) *datain_len = view != NULL ? view->datain_len : 0u;
    if(writable_len != NULL) *writable_len = view != NULL ? view->writable_len : 0u;
    if(payload_capacity != NULL)
    {
        *payload_capacity = view != NULL ? view->payload_capacity : 0u;
    }
}

void hs_common_virtio_fs_req_view_set_flags(hs_common_virtio_fs_req_view_t *view,
        uint32_t big_endian, uint32_t is_init,
        uint32_t from_hiprio, uint32_t legacy)
{
    if(view == NULL)
    {
        return;
    }
    view->big_endian = big_endian;
    view->is_init = is_init;
    view->from_hiprio = from_hiprio;
    view->legacy = legacy;
}

void hs_common_virtio_fs_req_view_get_flags(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *big_endian, uint32_t *is_init,
        uint32_t *from_hiprio, uint32_t *legacy)
{
    if(big_endian != NULL) *big_endian = view != NULL ? view->big_endian : 0u;
    if(is_init != NULL) *is_init = view != NULL ? view->is_init : 0u;
    if(from_hiprio != NULL) *from_hiprio = view != NULL ? view->from_hiprio : 0u;
    if(legacy != NULL) *legacy = view != NULL ? view->legacy : 0u;
}

void hs_common_virtio_fs_req_view_set_queue(hs_common_virtio_fs_req_view_t *view,
        uint32_t queue_index, uint32_t queue_role)
{
    if(view == NULL)
    {
        return;
    }
    view->queue_index = queue_index;
    view->queue_role = queue_role;
}

void hs_common_virtio_fs_req_view_get_queue(const hs_common_virtio_fs_req_view_t *view,
        uint32_t *queue_index, uint32_t *queue_role)
{
    if(queue_index != NULL) *queue_index = view != NULL ? view->queue_index : 0u;
    if(queue_role != NULL) *queue_role = view != NULL ? view->queue_role : 0u;
}
