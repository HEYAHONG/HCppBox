/***************************************************************
 * Name:      virtio_media_cmd.c
 * Purpose:   实现virtio-media命令队列、会话与映射处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>
#include <stddef.h>

#define VIRTIO_MEDIA_CMD_LOOP_LIMIT 16u

static uint32_t hs_common_mc_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static uint64_t hs_common_mc_rd64(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u64(buf + off, false);
}

static void hs_common_mc_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static void hs_common_mc_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

static uint32_t hs_common_mc_errno(int status)
{
    if(status == 0)
    {
        return (uint32_t)HS_COMMON_VIRTIO_MEDIA_OK;
    }
    if(status < 0)
    {
        return (uint32_t)(-status);
    }
    return (uint32_t)status;
}

void virtio_media_cmd_clear_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_media_cmd_slot_t *s = &dev->cmd;
    hs_common_virtio_media_t *d = s->dev != NULL ? s->dev : dev;
    memset(s, 0, sizeof(*s));
    s->dev = d;
}

void virtio_media_cmd_cancel_locked(hs_common_virtio_media_t *dev)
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
    virtio_media_cmd_clear_locked(dev);
}

static hs_common_virtio_error_t hs_common_mc_complete_locked(hs_common_virtio_media_t *dev,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        virtio_media_cmd_clear_locked(dev);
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
    virtio_media_cmd_clear_locked(dev);
    return err;
}

static hs_common_virtio_error_t hs_common_mc_complete_zero_locked(hs_common_virtio_media_t *dev)
{
    return hs_common_mc_complete_locked(dev, 0, false);
}

static hs_common_virtio_error_t hs_common_mc_write_resp_raw_locked(hs_common_virtio_media_t *dev,
        uint32_t status, const uint8_t *payload, uint32_t payload_len,
        uint32_t used_len)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(slot->chain.writable_len < 8u)
    {
        return hs_common_mc_complete_zero_locked(dev);
    }
    uint8_t hdr[8];
    hs_common_mc_wr32(hdr + 0, status);
    hs_common_mc_wr32(hdr + 4, 0);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, hdr,
            sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_media_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(payload != NULL && payload_len > 0)
    {
        if((uint64_t)8u + payload_len > slot->chain.writable_len)
        {
            return hs_common_mc_complete_locked(dev, 8, true);
        }
        if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 8,
                payload, payload_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_media_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    return hs_common_mc_complete_locked(dev, used_len, true);
}

static hs_common_virtio_error_t hs_common_mc_respond_status_locked(hs_common_virtio_media_t *dev,
        uint32_t status, uint32_t used_len)
{
    return hs_common_mc_write_resp_raw_locked(dev, status, NULL, 0, used_len);
}

static hs_common_virtio_error_t hs_common_mc_respond_open_locked(hs_common_virtio_media_t *dev,
        uint32_t status, uint32_t session_id)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(slot->chain.writable_len < 16u)
    {
        return hs_common_mc_complete_zero_locked(dev);
    }
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    hs_common_mc_wr32(buf + 0, status);
    hs_common_mc_wr32(buf + 4, 0);
    hs_common_mc_wr32(buf + 8, session_id);
    hs_common_mc_wr32(buf + 12, 0);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_media_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return hs_common_mc_complete_locked(dev, 16u, true);
}

static int hs_common_mc_find_mapping_locked(hs_common_virtio_media_t *dev, uint64_t driver_addr)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS; i++)
    {
        if(dev->mappings[i].used != 0 &&
           dev->mappings[i].driver_addr == driver_addr)
        {
            return (int)i;
        }
    }
    return -1;
}

static int hs_common_mc_alloc_mapping_locked(hs_common_virtio_media_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS; i++)
    {
        if(dev->mappings[i].used == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

static bool hs_common_mc_mapping_overlap_locked(hs_common_virtio_media_t *dev,
        uint64_t addr, uint64_t len)
{
    if(len == 0 || addr > UINT64_MAX - len)
    {
        return true;
    }
    uint64_t end = addr + len;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_MEDIA_MAX_MAPPINGS; i++)
    {
        hs_common_virtio_media_mapping_t *m = &dev->mappings[i];
        if(m->used == 0)
        {
            continue;
        }
        uint64_t mend = m->driver_addr + m->len;
        if(!(end <= m->driver_addr || mend <= addr))
        {
            return true;
        }
    }
    return false;
}

static bool hs_common_mc_get_shm0_locked(hs_common_virtio_media_t *dev, uint64_t *length)
{
    uint64_t base = 0, len = 0;
    if(!virtio_media_get_shm_region_cb(&dev->base, 0, &base, &len))
    {
        return false;
    }
    if(length != NULL)
    {
        *length = len;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_mc_handle_open_locked(hs_common_virtio_media_t *dev)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(slot->chain.writable_len < 16u)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOSPC, 8u);
    }
    int sidx = virtio_media_session_alloc_locked(dev);
    if(sidx < 0)
    {
        return hs_common_mc_respond_open_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOMEM, 0);
    }
    uint32_t session_id = virtio_media_session_alloc_id_locked(dev);
    slot->session_index = (uint32_t)sidx;
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    slot->handle = 0;
    slot->token = virtio_media_next_token_locked(dev);
    slot->pending = 0;
    if(dev->backend->session_open == NULL)
    {
        return hs_common_mc_respond_open_locked(dev, HS_COMMON_VIRTIO_MEDIA_EIO, 0);
    }
    int st = dev->backend->session_open(dev, slot->token, slot,
            session_id, &slot->handle);
    if(st == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_media_cmd_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_mc_handle_close_locked(hs_common_virtio_media_t *dev,
        uint32_t session_id)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    hs_common_virtio_media_session_t *sess =
            virtio_media_session_find_locked(dev, session_id);
    if(sess == NULL || sess->state == VIRTIO_MEDIA_SESSION_FREE)
    {
        return hs_common_mc_complete_zero_locked(dev);
    }
    slot->session_index = (uint32_t)(sess - dev->sessions);
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    slot->handle = sess->handle;
    slot->token = virtio_media_next_token_locked(dev);
    slot->pending = 0;
    if(dev->backend->session_close == NULL)
    {
        virtio_media_session_clear_locked(sess);
        return hs_common_mc_complete_zero_locked(dev);
    }
    int st = dev->backend->session_close(dev, slot->token, slot,
            sess->handle);
    if(st == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    (void)st;
    virtio_media_session_clear_locked(sess);
    return hs_common_mc_complete_zero_locked(dev);
}

static hs_common_virtio_error_t hs_common_mc_handle_ioctl_locked(hs_common_virtio_media_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    uint32_t session_id = hs_common_mc_rd32(buf, 8);
    uint32_t code = hs_common_mc_rd32(buf, 12);
    hs_common_virtio_media_session_t *sess =
            virtio_media_session_find_locked(dev, session_id);
    if(sess == NULL || sess->state == VIRTIO_MEDIA_SESSION_FREE)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EBADF, 8u);
    }
    if(sess->state == VIRTIO_MEDIA_SESSION_ERRORED)
    {
        return hs_common_mc_respond_status_locked(dev, sess->err_errno, 8u);
    }
    uint8_t dir = 0;
    uint32_t main_size = 0;
    if(!virtio_media_ioctl_lookup(code, &dir, &main_size))
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOTTY, 8u);
    }
    uint32_t in_len = 0;
    if(dir == 1u || dir == 3u)
    {
        uint64_t rem = slot->chain.readable_len - 16u;
        if(rem > HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES)
        {
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_E2BIG, 8u);
        }
        in_len = (uint32_t)rem;
        if(in_len < main_size)
        {
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
        }
    }
    uint64_t wp64 = slot->chain.writable_len - 8u;
    uint32_t writable_payload = wp64 > 0xffffffffu ? 0xffffffffu : (uint32_t)wp64;
    if((dir == 2u || dir == 3u) && writable_payload < main_size)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
    }
    uint32_t out_cap = 0;
    if(dir == 2u || dir == 3u)
    {
        out_cap = writable_payload;
        if(out_cap > HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES)
        {
            out_cap = HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES;
        }
    }
    if(in_len > 0)
    {
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 16,
                slot->ioctl_in, in_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_media_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    if(dir == 2u || dir == 3u)
    {
        memset(slot->ioctl_out, 0, out_cap);
        if(dir == 3u && in_len > 0)
        {
            uint32_t prefill = in_len < out_cap ? in_len : out_cap;
            if(prefill > 0)
            {
                memcpy(slot->ioctl_out, slot->ioctl_in, prefill);
            }
        }
    }
    slot->session_index = (uint32_t)(sess - dev->sessions);
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    slot->handle = sess->handle;
    slot->code = code;
    slot->dir = dir;
    slot->main_size = main_size;
    slot->ioctl_in_len = in_len;
    slot->ioctl_out_cap = out_cap;
    slot->ioctl_out_len = 0;
    slot->ioctl_writable_payload = writable_payload;
    slot->token = virtio_media_next_token_locked(dev);
    slot->pending = 0;
    if(dev->backend->ioctl == NULL)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOTTY, 8u);
    }
    int st = dev->backend->ioctl(dev, slot->token, slot,
            sess->handle, session_id, code, dir, slot->ioctl_in, in_len,
            slot->ioctl_out, out_cap, &slot->ioctl_out_len);
    if(st == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_media_cmd_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_mc_handle_mmap_locked(hs_common_virtio_media_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(slot->chain.readable_len < 20u)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
    }
    uint32_t session_id = hs_common_mc_rd32(buf, 8);
    uint32_t flags = hs_common_mc_rd32(buf, 12);
    uint32_t offset = hs_common_mc_rd32(buf, 16);
    hs_common_virtio_media_session_t *sess =
            virtio_media_session_find_locked(dev, session_id);
    if(sess == NULL || sess->state == VIRTIO_MEDIA_SESSION_FREE)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EBADF, 8u);
    }
    if(sess->state == VIRTIO_MEDIA_SESSION_ERRORED)
    {
        return hs_common_mc_respond_status_locked(dev, sess->err_errno, 8u);
    }
    if((flags & ~VIRTIO_MEDIA_MMAP_FLAG_RW) != 0)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
    }
    uint64_t shm_len = 0;
    if(!hs_common_mc_get_shm0_locked(dev, &shm_len))
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENODEV, 8u);
    }
    if(hs_common_mc_alloc_mapping_locked(dev) < 0)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOMEM, 8u);
    }
    slot->session_index = (uint32_t)(sess - dev->sessions);
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    slot->handle = sess->handle;
    slot->mmap_offset = offset;
    slot->mmap_flags = flags;
    slot->mmap_driver_addr = 0;
    slot->mmap_len = 0;
    slot->token = virtio_media_next_token_locked(dev);
    slot->pending = 0;
    if(dev->backend->mmap == NULL)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EIO, 8u);
    }
    int st = dev->backend->mmap(dev, slot->token, slot,
            sess->handle, offset, flags, &slot->mmap_driver_addr, &slot->mmap_len);
    if(st == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_media_cmd_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_mc_handle_munmap_locked(hs_common_virtio_media_t *dev,
        const uint8_t *buf)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    uint64_t addr = hs_common_mc_rd64(buf, 8);
    if(hs_common_mc_find_mapping_locked(dev, addr) < 0)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
    }
    slot->munmap_addr = addr;
    slot->token = virtio_media_next_token_locked(dev);
    slot->pending = 0;
    if(dev->backend->munmap == NULL)
    {
        int idx = hs_common_mc_find_mapping_locked(dev, addr);
        if(idx >= 0)
        {
            memset(&dev->mappings[idx], 0, sizeof(dev->mappings[idx]));
        }
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_OK, 8u);
    }
    int st = dev->backend->munmap(dev, slot->token, slot, addr);
    if(st == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_media_cmd_handle_completion_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_mc_finish_ioctl_locked(hs_common_virtio_media_t *dev,
        int status)
{
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(status != 0)
    {
        return hs_common_mc_respond_status_locked(dev, hs_common_mc_errno(status), 8u);
    }
    uint32_t actual_out = 0;
    bool needs_out = (slot->dir == 2u || slot->dir == 3u);
    if(needs_out)
    {
        if(slot->ioctl_out_len > HS_COMMON_VIRTIO_MEDIA_MAX_IOCTL_BYTES)
        {
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_E2BIG, 8u);
        }
        if(slot->ioctl_out_len < slot->main_size)
        {
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EIO, 8u);
        }
        if(slot->ioctl_out_len > slot->ioctl_writable_payload)
        {
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOSPC, 8u);
        }
        actual_out = slot->ioctl_out_len;
    }
    virtio_media_ioctl_apply_pointer_rules_locked(dev);
    if((uint64_t)8u + actual_out > slot->chain.writable_len)
    {
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOSPC, 8u);
    }
    uint8_t hdr[8];
    hs_common_mc_wr32(hdr + 0, HS_COMMON_VIRTIO_MEDIA_OK);
    hs_common_mc_wr32(hdr + 4, 0);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, hdr,
            sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_media_cmd_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(actual_out > 0)
    {
        if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 8,
                slot->ioctl_out, actual_out, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_media_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    return hs_common_mc_complete_locked(dev, 8u + actual_out, true);
}

hs_common_virtio_error_t virtio_media_cmd_handle_completion_locked(
        hs_common_virtio_media_t *dev, int status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
    if(status == HS_COMMON_VIRTIO_MEDIA_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->pending = 0;
    slot->completion_ready = 0;
    switch(slot->opcode)
    {
    case VIRTIO_MEDIA_CMD_OPEN:
        if(status == 0 && slot->session_index_valid != 0 &&
           slot->session_index < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS)
        {
            hs_common_virtio_media_session_t *sess =
                    &dev->sessions[slot->session_index];
            memset(sess, 0, sizeof(*sess));
            sess->state = VIRTIO_MEDIA_SESSION_ACTIVE;
            sess->session_id = slot->session_id;
            sess->handle = slot->handle;
            return hs_common_mc_respond_open_locked(dev, HS_COMMON_VIRTIO_MEDIA_OK,
                    slot->session_id);
        }
        else
        {
            return hs_common_mc_respond_open_locked(dev, hs_common_mc_errno(status), 0);
        }
    case VIRTIO_MEDIA_CMD_CLOSE:
        if(slot->session_index_valid != 0 &&
           slot->session_index < HS_COMMON_VIRTIO_MEDIA_MAX_SESSIONS)
        {
            virtio_media_session_clear_locked(&dev->sessions[slot->session_index]);
        }
        return hs_common_mc_complete_locked(dev, 0, false);
    case VIRTIO_MEDIA_CMD_IOCTL:
        return hs_common_mc_finish_ioctl_locked(dev, status);
    case VIRTIO_MEDIA_CMD_MMAP:
        if(status != 0)
        {
            return hs_common_mc_respond_status_locked(dev, hs_common_mc_errno(status), 8u);
        }
        else
        {
            uint64_t shm_len = 0;
            if(!hs_common_mc_get_shm0_locked(dev, &shm_len) ||
               slot->mmap_len == 0 ||
               !hs_common_virtio_range_valid(slot->mmap_driver_addr, slot->mmap_len) ||
               slot->mmap_driver_addr + slot->mmap_len > shm_len ||
               hs_common_mc_mapping_overlap_locked(dev, slot->mmap_driver_addr, slot->mmap_len))
            {
                return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
            }
            int sidx = hs_common_mc_alloc_mapping_locked(dev);
            if(sidx < 0)
            {
                return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_ENOMEM, 8u);
            }
            memset(&dev->mappings[sidx], 0, sizeof(dev->mappings[sidx]));
            dev->mappings[sidx].used = 1;
            dev->mappings[sidx].driver_addr = slot->mmap_driver_addr;
            dev->mappings[sidx].len = slot->mmap_len;
            uint8_t payload[16];
            hs_common_mc_wr64(payload + 0, slot->mmap_driver_addr);
            hs_common_mc_wr64(payload + 8, slot->mmap_len);
            return hs_common_mc_write_resp_raw_locked(dev, HS_COMMON_VIRTIO_MEDIA_OK,
                    payload, sizeof(payload), 24u);
        }
    case VIRTIO_MEDIA_CMD_MUNMAP:
        if(status != 0)
        {
            return hs_common_mc_respond_status_locked(dev, hs_common_mc_errno(status), 8u);
        }
        else
        {
            int idx = hs_common_mc_find_mapping_locked(dev, slot->munmap_addr);
            if(idx >= 0)
            {
                memset(&dev->mappings[idx], 0, sizeof(dev->mappings[idx]));
            }
            return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_OK, 8u);
        }
    default:
        return hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EIO, 8u);
    }
}

hs_common_virtio_error_t virtio_media_cmd_process_locked(hs_common_virtio_media_t *dev)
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
    for(uint32_t limit = 0; limit < VIRTIO_MEDIA_CMD_LOOP_LIMIT; limit++)
    {
        hs_common_virtio_media_cmd_slot_t *slot = &dev->cmd;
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
        virtio_media_cmd_clear_locked(dev);
        slot = &dev->cmd;
        slot->active = 1;
        slot->chain = chain;
        if(chain.readable_len < 8u)
        {
            err = hs_common_mc_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t buf[20];
        memset(buf, 0, sizeof(buf));
        uint32_t read_len = 8u;
        if(chain.readable_len >= 16u)
        {
            read_len = 16u;
        }
        if(chain.readable_len >= 20u)
        {
            read_len = 20u;
        }
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf,
                read_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_media_cmd_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t cmd = hs_common_mc_rd32(buf, 0);
        slot->opcode = cmd;
        if(cmd == VIRTIO_MEDIA_CMD_CLOSE)
        {
            if(chain.readable_len < 16u)
            {
                err = hs_common_mc_complete_zero_locked(dev);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
            uint32_t session_id = hs_common_mc_rd32(buf, 8);
            err = hs_common_mc_handle_close_locked(dev, session_id);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            if(slot->active)
            {
                break;
            }
            continue;
        }
        if(chain.writable_len < 8u)
        {
            err = hs_common_mc_complete_zero_locked(dev);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(cmd == VIRTIO_MEDIA_CMD_OPEN)
        {
            err = hs_common_mc_handle_open_locked(dev);
        }
        else if(cmd == VIRTIO_MEDIA_CMD_IOCTL)
        {
            if(chain.readable_len < 16u)
            {
                err = hs_common_mc_complete_zero_locked(dev);
            }
            else
            {
                err = hs_common_mc_handle_ioctl_locked(dev, buf);
            }
        }
        else if(cmd == VIRTIO_MEDIA_CMD_MMAP)
        {
            if(chain.readable_len < 20u)
            {
                err = hs_common_mc_respond_status_locked(dev,
                        HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
            }
            else if(chain.writable_len < 24u)
            {
                err = hs_common_mc_respond_status_locked(dev,
                        HS_COMMON_VIRTIO_MEDIA_ENOSPC, 8u);
            }
            else
            {
                err = hs_common_mc_handle_mmap_locked(dev, buf);
            }
        }
        else if(cmd == VIRTIO_MEDIA_CMD_MUNMAP)
        {
            if(chain.readable_len < 16u)
            {
                err = hs_common_mc_respond_status_locked(dev,
                        HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
            }
            else
            {
                err = hs_common_mc_handle_munmap_locked(dev, buf);
            }
        }
        else
        {
            err = hs_common_mc_respond_status_locked(dev, HS_COMMON_VIRTIO_MEDIA_EINVAL, 8u);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->cmd.active)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
