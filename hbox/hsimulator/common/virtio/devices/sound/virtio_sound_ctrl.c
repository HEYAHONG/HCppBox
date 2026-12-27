/***************************************************************
 * Name:      virtio_sound_ctrl.c
 * Purpose:   实现virtio-sound控制队列与消息处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_sound_internal.h"
#include <string.h>

#define VIRTIO_SOUND_CTRL_LOOP_LIMIT 8u
#define VIRTIO_SOUND_CTL_EINVAL 22
#define VIRTIO_SOUND_CTL_ENOSPC 28

static uint32_t hs_common_sc_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static void hs_common_sc_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static void hs_common_sc_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

static int hs_common_sc_map_backend_error(int status)
{
    if(status == 0)
    {
        return (int)VIRTIO_SND_S_OK;
    }
    if(status == -95 || status == -38 || status == (int)VIRTIO_SND_S_NOT_SUPP)
    {
        return (int)VIRTIO_SND_S_NOT_SUPP;
    }
    if(status == -22 || status == (int)VIRTIO_SND_S_BAD_MSG)
    {
        return (int)VIRTIO_SND_S_BAD_MSG;
    }
    return (int)VIRTIO_SND_S_IO_ERR;
}

void virtio_sound_ctrl_clear_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(&dev->ctrl, 0, sizeof(dev->ctrl));
    dev->ctrl.dev = dev;
}

void virtio_sound_ctrl_cancel_locked(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->ctrl.active && dev->ctrl.token != 0 && dev->backend != NULL &&
       dev->backend->cancel != NULL)
    {
        dev->backend->cancel(dev, dev->ctrl.token, &dev->ctrl);
    }
    dev->ctrl.token = 0;
    virtio_sound_ctrl_clear_locked(dev);
}

static hs_common_virtio_error_t hs_common_sc_complete_locked(hs_common_virtio_sound_t *dev,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, 0u);
    if(q == NULL)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t comp;
    memset(&comp, 0, sizeof(comp));
    comp.id = c->chain.id;
    comp.ndescs = c->chain.ndescs;
    comp.seq = c->chain.seq;
    comp.len = used_len;
    comp.has_write = has_write ? 1u : 0u;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &comp, &notified);
    virtio_sound_ctrl_clear_locked(dev);
    return err;
}

static hs_common_virtio_error_t hs_common_sc_write_status_locked(hs_common_virtio_sound_t *dev,
        uint32_t status)
{
    uint8_t buf[4];
    hs_common_sc_wr32(buf, status);
    if(hs_common_virtio_chain_write(&dev->ctrl.chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_ctrl_respond_status_locked(
        hs_common_virtio_sound_t *dev, uint32_t status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(dev->ctrl.chain.writable_len < 4u)
    {
        return hs_common_sc_complete_locked(dev, 0, false);
    }
    hs_common_virtio_error_t err = hs_common_sc_write_status_locked(dev, status);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_sc_complete_locked(dev, 4u, true);
}

static void hs_common_sc_build_item(const hs_common_virtio_sound_t *dev, uint32_t code,
        uint32_t item_index, uint8_t *out, uint32_t out_size)
{
    memset(out, 0, 96);
    if(code == VIRTIO_SND_R_JACK_INFO)
    {
        const hs_common_virtio_sound_jack_state_t *j = &dev->jacks[item_index];
        hs_common_sc_wr32(out + 0, j->cfg.hda_fn_nid);
        hs_common_sc_wr32(out + 4, j->cfg.features & 1u);
        hs_common_sc_wr32(out + 8, j->cfg.hda_reg_defconf);
        hs_common_sc_wr32(out + 12, j->cfg.hda_reg_caps);
        out[16] = j->connected ? 1u : 0u;
    }
    else if(code == VIRTIO_SND_R_PCM_INFO)
    {
        const hs_common_virtio_sound_stream_state_t *s = &dev->streams[item_index];
        hs_common_sc_wr32(out + 0, s->cfg.hda_fn_nid);
        hs_common_sc_wr32(out + 4, s->cfg.features & ((1u << 2) | (1u << 4)));
        hs_common_sc_wr64(out + 8, s->cfg.formats);
        hs_common_sc_wr64(out + 16, s->cfg.rates);
        out[24] = s->cfg.direction;
        out[25] = s->cfg.channels_min;
        out[26] = s->cfg.channels_max;
    }
    else if(code == VIRTIO_SND_R_CHMAP_INFO)
    {
        const hs_common_virtio_sound_chmap_cfg_t *m = &dev->chmaps[item_index];
        hs_common_sc_wr32(out + 0, m->hda_fn_nid);
        out[4] = m->direction;
        out[5] = m->channels;
        memcpy(out + 6, m->positions, VIRTIO_SND_CHMAP_MAX_SIZE);
    }
    else if(code == VIRTIO_SND_R_CTL_INFO)
    {
        const hs_common_virtio_sound_ctl_cfg_t *c = &dev->controls[item_index];
        hs_common_sc_wr32(out + 0, c->hda_fn_nid);
        hs_common_sc_wr32(out + 4, c->role);
        hs_common_sc_wr32(out + 8, c->type);
        hs_common_sc_wr32(out + 12, c->access & 0x7fu);
        hs_common_sc_wr32(out + 16, c->count);
        hs_common_sc_wr32(out + 20, c->index);
        memcpy(out + 24, c->name, 44);
        if(c->type == VIRTIO_SND_CTL_TYPE_BOOLEAN)
        {
            hs_common_sc_wr32(out + 72, 0);
            hs_common_sc_wr32(out + 76, 1);
            hs_common_sc_wr32(out + 80, 1);
        }
        else if(c->type == VIRTIO_SND_CTL_TYPE_INTEGER)
        {
            hs_common_sc_wr32(out + 72, c->value.integer.min);
            hs_common_sc_wr32(out + 76, c->value.integer.max);
            hs_common_sc_wr32(out + 80, c->value.integer.step);
        }
        else if(c->type == VIRTIO_SND_CTL_TYPE_INTEGER64)
        {
            hs_common_sc_wr64(out + 72, c->value.integer64.min);
            hs_common_sc_wr64(out + 80, c->value.integer64.max);
            hs_common_sc_wr64(out + 88, c->value.integer64.step);
        }
        else if(c->type == VIRTIO_SND_CTL_TYPE_ENUMERATED)
        {
            hs_common_sc_wr32(out + 72, c->value.enumerated.items);
        }
    }
    (void)out_size;
}

static hs_common_virtio_error_t hs_common_sc_handle_query_locked(
        hs_common_virtio_sound_t *dev, uint32_t code)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 16u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t qbuf[16];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, qbuf,
            sizeof(qbuf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t start = hs_common_sc_rd32(qbuf, 4);
    uint32_t count = hs_common_sc_rd32(qbuf, 8);
    uint32_t size = hs_common_sc_rd32(qbuf, 12);
    uint32_t total = 0;
    uint32_t item_size = 0;
    switch(code)
    {
    case VIRTIO_SND_R_JACK_INFO:
        total = dev->jack_count;
        item_size = 24u;
        break;
    case VIRTIO_SND_R_PCM_INFO:
        total = dev->stream_count;
        item_size = 32u;
        break;
    case VIRTIO_SND_R_CHMAP_INFO:
        total = dev->chmap_count;
        item_size = 24u;
        break;
    case VIRTIO_SND_R_CTL_INFO:
        if(!virtio_sound_neg_locked(dev, VIRTIO_SND_F_CTLS))
        {
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
        }
        total = dev->control_count;
        item_size = 96u;
        break;
    default:
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(start > total || count > total - start)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(count == 0)
    {
        if(hs_common_sc_write_status_locked(dev, VIRTIO_SND_S_OK) != HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        return hs_common_sc_complete_locked(dev, 4u, true);
    }
    if(size < 4u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint64_t need = 4u + (uint64_t)count * size;
    if(need > c->chain.writable_len)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(hs_common_sc_write_status_locked(dev, VIRTIO_SND_S_OK) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint8_t item[96];
    static const uint8_t zeros[256] = { 0 };
    for(uint32_t i = 0; i < count; i++)
    {
        hs_common_sc_build_item(dev, code, start + i, item, item_size);
        uint32_t n = size < item_size ? size : item_size;
        uint64_t off = 4u + (uint64_t)i * size;
        if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem, off, item, n,
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_sound_ctrl_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t zero_left = size > item_size ? size - item_size : 0;
        uint64_t zoff = off + n;
        while(zero_left > 0)
        {
            uint32_t chunk = zero_left > sizeof(zeros) ? (uint32_t)sizeof(zeros) : zero_left;
            if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem, zoff,
                    zeros, chunk, NULL) != HS_COMMON_VIRTIO_OK)
            {
                virtio_sound_ctrl_clear_locked(dev);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            zoff += chunk;
            zero_left -= chunk;
        }
    }
    return hs_common_sc_complete_locked(dev, (uint32_t)need, true);
}

static int hs_common_sc_map_pcm_state_error(void)
{
    return (int)VIRTIO_SND_S_BAD_MSG;
}

static int hs_common_sc_validate_pcm_params(const hs_common_virtio_sound_t *dev,
        uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p)
{
    const hs_common_virtio_sound_stream_state_t *s = &dev->streams[stream_id];
    if(p->buffer_bytes == 0 || p->period_bytes == 0 ||
       (p->buffer_bytes % p->period_bytes) != 0)
    {
        return (int)VIRTIO_SND_S_BAD_MSG;
    }
    uint32_t maxbuf = s->cfg.max_buffer_bytes != 0 ? s->cfg.max_buffer_bytes :
            HS_COMMON_VIRTIO_SND_MAX_BUFFER_BYTES;
    if(p->buffer_bytes > maxbuf)
    {
        return (int)VIRTIO_SND_S_NOT_SUPP;
    }
    if(p->channels < s->cfg.channels_min || p->channels > s->cfg.channels_max)
    {
        return (int)VIRTIO_SND_S_NOT_SUPP;
    }
    if(p->format >= 25u || (s->cfg.formats & (1ULL << p->format)) == 0)
    {
        return (int)VIRTIO_SND_S_NOT_SUPP;
    }
    if(p->rate >= 16u || (s->cfg.rates & (1ULL << p->rate)) == 0)
    {
        return (int)VIRTIO_SND_S_NOT_SUPP;
    }
    if((p->features & ~((1u << VIRTIO_SND_PCM_F_MSG_POLLING) |
                        (1u << VIRTIO_SND_PCM_F_EVT_XRUNS))) != 0)
    {
        return (int)VIRTIO_SND_S_BAD_MSG;
    }
    if((p->features & (1u << VIRTIO_SND_PCM_F_MSG_POLLING)) != 0 &&
       (dev->backend == NULL || (dev->backend->flags & 1u) == 0))
    {
        return (int)VIRTIO_SND_S_BAD_MSG;
    }
    if((p->features & s->cfg.features) != p->features)
    {
        return (int)VIRTIO_SND_S_BAD_MSG;
    }
    return (int)VIRTIO_SND_S_OK;
}

static hs_common_virtio_error_t hs_common_sc_finish_status_locked(hs_common_virtio_sound_t *dev,
        int status)
{
    if(status == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    return virtio_sound_ctrl_respond_status_locked(dev,
            (uint32_t)hs_common_sc_map_backend_error(status));
}

static hs_common_virtio_error_t hs_common_sc_start_set_params_locked(hs_common_virtio_sound_t *dev,
        bool release_first);

static hs_common_virtio_error_t hs_common_sc_handle_set_params_locked(
        hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 24u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[24];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t stream_id = hs_common_sc_rd32(buf, 4);
    if(stream_id >= dev->stream_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    hs_common_virtio_sound_stream_state_t *s = &dev->streams[stream_id];
    if(s->state == VIRTIO_SOUND_STATE_STARTED ||
       s->state == VIRTIO_SOUND_STATE_STOPPED ||
       s->releasing)
    {
        return virtio_sound_ctrl_respond_status_locked(dev,
                (uint32_t)hs_common_sc_map_pcm_state_error());
    }
    hs_common_virtio_sound_pcm_params_t p;
    memset(&p, 0, sizeof(p));
    p.buffer_bytes = hs_common_sc_rd32(buf, 8);
    p.period_bytes = hs_common_sc_rd32(buf, 12);
    p.features = hs_common_sc_rd32(buf, 16);
    p.channels = buf[20];
    p.format = buf[21];
    p.rate = buf[22];
    int vst = hs_common_sc_validate_pcm_params(dev, stream_id, &p);
    if(vst != (int)VIRTIO_SND_S_OK)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, (uint32_t)vst);
    }
    c->stream_id = stream_id;
    c->params = p;
    c->opcode = VIRTIO_SND_R_PCM_SET_PARAMS;
    if(s->state == VIRTIO_SOUND_STATE_PREPARED)
    {
        s->releasing = 1;
        c->release_owned = 1;
        hs_common_virtio_error_t err =
                virtio_sound_pcm_drain_stream_io_locked(dev, stream_id);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            s->releasing = 0;
            c->release_owned = 0;
            virtio_sound_ctrl_clear_locked(dev);
            return err;
        }
        c->token = virtio_sound_next_token_locked(dev);
        c->pending = 0;
        if(dev->backend->pcm_release == NULL)
        {
            s->releasing = 0;
            c->release_owned = 0;
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_IO_ERR);
        }
        int rst = dev->backend->pcm_release(dev, c->token, c,
                stream_id);
        if(rst == HS_COMMON_VIRTIO_SND_PENDING)
        {
            c->phase = 1;
            c->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        if(rst != 0)
        {
            s->releasing = 0;
            c->release_owned = 0;
            return virtio_sound_ctrl_respond_status_locked(dev,
                    (uint32_t)hs_common_sc_map_backend_error(rst));
        }
    }
    return hs_common_sc_start_set_params_locked(dev, false);
}

static hs_common_virtio_error_t hs_common_sc_finish_set_params_locked(
        hs_common_virtio_sound_t *dev, int status)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    uint32_t sid = c->stream_id;
    if(status == 0)
    {
        dev->streams[sid].state = VIRTIO_SOUND_STATE_PARAMS_SET;
        dev->streams[sid].params = c->params;
        dev->streams[sid].latency_bytes = 0;
        dev->streams[sid].releasing = 0;
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    dev->streams[sid].releasing = 0;
    c->release_owned = 0;
    return virtio_sound_ctrl_respond_status_locked(dev,
            (uint32_t)hs_common_sc_map_backend_error(status));
}

static hs_common_virtio_error_t hs_common_sc_start_set_params_locked(hs_common_virtio_sound_t *dev,
        bool release_first)
{
    (void)release_first;
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    c->phase = 0;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    if(dev->backend->pcm_set_params == NULL)
    {
        return hs_common_sc_finish_set_params_locked(dev, -1);
    }
    int st = dev->backend->pcm_set_params(dev, c->token, c, c->stream_id,
            &c->params);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_set_params_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_handle_simple_pcm_locked(hs_common_virtio_sound_t *dev,
        uint32_t opcode)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 8u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[8];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t stream_id = hs_common_sc_rd32(buf, 4);
    if(stream_id >= dev->stream_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    hs_common_virtio_sound_stream_state_t *s = &dev->streams[stream_id];
    bool allowed = false;
    switch(opcode)
    {
    case VIRTIO_SND_R_PCM_PREPARE:
        allowed = s->state == VIRTIO_SOUND_STATE_PARAMS_SET ||
                  s->state == VIRTIO_SOUND_STATE_PREPARED ||
                  s->state == VIRTIO_SOUND_STATE_RELEASED;
        break;
    case VIRTIO_SND_R_PCM_START:
        allowed = s->state == VIRTIO_SOUND_STATE_PREPARED ||
                  s->state == VIRTIO_SOUND_STATE_STOPPED;
        break;
    case VIRTIO_SND_R_PCM_STOP:
        allowed = s->state == VIRTIO_SOUND_STATE_STARTED;
        break;
    case VIRTIO_SND_R_PCM_RELEASE:
        allowed = s->state == VIRTIO_SOUND_STATE_PREPARED ||
                  s->state == VIRTIO_SOUND_STATE_STOPPED;
        break;
    default:
        allowed = false;
        break;
    }
    if(!allowed || s->releasing)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    c->stream_id = stream_id;
    c->opcode = opcode;
    if(opcode == VIRTIO_SND_R_PCM_RELEASE)
    {
        s->releasing = 1;
        c->release_owned = 1;
        hs_common_virtio_error_t err =
                virtio_sound_pcm_drain_stream_io_locked(dev, stream_id);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            s->releasing = 0;
            c->release_owned = 0;
            virtio_sound_ctrl_clear_locked(dev);
            return err;
        }
    }
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int st = -1;
    switch(opcode)
    {
    case VIRTIO_SND_R_PCM_PREPARE:
        if(dev->backend->pcm_prepare != NULL)
        {
            st = dev->backend->pcm_prepare(dev, c->token, c, stream_id);
        }
        break;
    case VIRTIO_SND_R_PCM_START:
        if(dev->backend->pcm_start != NULL)
        {
            st = dev->backend->pcm_start(dev, c->token, c, stream_id);
        }
        break;
    case VIRTIO_SND_R_PCM_STOP:
        if(dev->backend->pcm_stop != NULL)
        {
            st = dev->backend->pcm_stop(dev, c->token, c, stream_id);
        }
        break;
    case VIRTIO_SND_R_PCM_RELEASE:
        if(dev->backend->pcm_release != NULL)
        {
            st = dev->backend->pcm_release(dev, c->token, c, stream_id);
        }
        break;
    default:
        break;
    }
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    if(st == 0)
    {
        switch(opcode)
        {
        case VIRTIO_SND_R_PCM_PREPARE:
            s->state = VIRTIO_SOUND_STATE_PREPARED;
            break;
        case VIRTIO_SND_R_PCM_START:
            s->state = VIRTIO_SOUND_STATE_STARTED;
            break;
        case VIRTIO_SND_R_PCM_STOP:
            s->state = VIRTIO_SOUND_STATE_STOPPED;
            break;
        case VIRTIO_SND_R_PCM_RELEASE:
            s->state = VIRTIO_SOUND_STATE_RELEASED;
            s->releasing = 0;
            break;
        default:
            break;
        }
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    if(opcode == VIRTIO_SND_R_PCM_RELEASE)
    {
        s->releasing = 0;
    }
    return virtio_sound_ctrl_respond_status_locked(dev,
            (uint32_t)hs_common_sc_map_backend_error(st));
}

static hs_common_virtio_error_t hs_common_sc_handle_jack_remap_locked(
        hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 16u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[16];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t jack_id = hs_common_sc_rd32(buf, 4);
    uint32_t assoc = hs_common_sc_rd32(buf, 8);
    uint32_t seq = hs_common_sc_rd32(buf, 12);
    if(jack_id >= dev->jack_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if((dev->jacks[jack_id].cfg.features & (1u << VIRTIO_SND_JACK_F_REMAP)) == 0 ||
       dev->backend->jack_remap == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    c->jack_id = jack_id;
    c->association = assoc;
    c->sequence = seq;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int st = dev->backend->jack_remap(dev, c->token, c, jack_id,
            assoc, seq);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    if(st == 0)
    {
        dev->jacks[jack_id].association = assoc;
        dev->jacks[jack_id].sequence = seq;
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    return virtio_sound_ctrl_respond_status_locked(dev,
            (uint32_t)hs_common_sc_map_backend_error(st));
}

static hs_common_virtio_error_t hs_common_sc_finish_ctl_read_locked(hs_common_virtio_sound_t *dev,
        int status)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(status != 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev,
                (uint32_t)hs_common_sc_map_backend_error(status));
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[c->control_id];
    uint32_t keep = 0;
    switch(cfg->type)
    {
    case VIRTIO_SND_CTL_TYPE_BOOLEAN:
    case VIRTIO_SND_CTL_TYPE_INTEGER:
        keep = 12u;
        break;
    case VIRTIO_SND_CTL_TYPE_INTEGER64:
        keep = 24u;
        break;
    case VIRTIO_SND_CTL_TYPE_ENUMERATED:
    {
        uint32_t items = cfg->value.enumerated.items;
        if(items > 128u)
        {
            items = 128u;
        }
        keep = items * 4u;
        break;
    }
    case VIRTIO_SND_CTL_TYPE_BYTES:
        keep = cfg->count > 512u ? 512u : cfg->count;
        break;
    case VIRTIO_SND_CTL_TYPE_IEC958:
        keep = 176u;
        break;
    default:
        keep = 0;
        break;
    }
    if(keep < 512u)
    {
        memset(c->ctl_value + keep, 0, 512u - keep);
    }
    if(c->chain.writable_len < 516u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(hs_common_sc_write_status_locked(dev, VIRTIO_SND_S_OK) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem, 4, c->ctl_value,
            512u, NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return hs_common_sc_complete_locked(dev, 516u, true);
}

static hs_common_virtio_error_t hs_common_sc_handle_ctl_read_locked(hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 8u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[8];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t control_id = hs_common_sc_rd32(buf, 4);
    if(control_id >= dev->control_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[control_id];
    if((cfg->access & (1u << VIRTIO_SND_CTL_ACCESS_READ)) == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    if(c->chain.writable_len < 516u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(dev->backend->ctl_read == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    c->control_id = control_id;
    memset(c->ctl_value, 0, sizeof(c->ctl_value));
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int st = dev->backend->ctl_read(dev, c->token, c, control_id,
            c->ctl_value);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_ctl_read_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_handle_ctl_write_locked(hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 520u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[8];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t control_id = hs_common_sc_rd32(buf, 4);
    if(control_id >= dev->control_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[control_id];
    if((cfg->access & (1u << VIRTIO_SND_CTL_ACCESS_WRITE)) == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 8, c->ctl_value,
            512u, NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(dev->backend->ctl_write == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    c->control_id = control_id;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int st = dev->backend->ctl_write(dev, c->token, c, control_id,
            c->ctl_value);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_status_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_finish_ctl_enum_locked(
        hs_common_virtio_sound_t *dev, int status)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    for(;;)
    {
        if(status != 0)
        {
            return virtio_sound_ctrl_respond_status_locked(dev,
                    (uint32_t)hs_common_sc_map_backend_error(status));
        }
        /* normalize item */
        bool has_nul = false;
        for(uint32_t i = 0; i < 64u; i++)
        {
            if(c->ctl_item[i] == 0)
            {
                has_nul = true;
                memset(c->ctl_item + i, 0, 64u - i);
                break;
            }
        }
        if(!has_nul)
        {
            c->ctl_item[63] = 0;
        }
        uint64_t off = 4u + (uint64_t)c->enum_index * 64u;
        if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem, off,
                c->ctl_item, 64u, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_sound_ctrl_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        c->enum_index++;
        if(c->enum_index >= c->enum_total)
        {
            if(c->chain.writable_len < 4u + (uint64_t)c->enum_total * 64u)
            {
                return virtio_sound_ctrl_respond_status_locked(dev,
                        VIRTIO_SND_S_BAD_MSG);
            }
            if(hs_common_sc_write_status_locked(dev, VIRTIO_SND_S_OK) != HS_COMMON_VIRTIO_OK)
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            return hs_common_sc_complete_locked(dev, 4u + c->enum_total * 64u, true);
        }
        memset(c->ctl_item, 0, sizeof(c->ctl_item));
        c->token = virtio_sound_next_token_locked(dev);
        c->pending = 0;
        if(dev->backend->ctl_enum_item == NULL)
        {
            return virtio_sound_ctrl_respond_status_locked(dev,
                    VIRTIO_SND_S_NOT_SUPP);
        }
        status = dev->backend->ctl_enum_item(dev, c->token, c,
                c->control_id, c->enum_index, c->ctl_item);
        if(status == HS_COMMON_VIRTIO_SND_PENDING)
        {
            c->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
    }
}

static hs_common_virtio_error_t hs_common_sc_handle_ctl_enum_locked(hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 8u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[8];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t control_id = hs_common_sc_rd32(buf, 4);
    if(control_id >= dev->control_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[control_id];
    if(cfg->type != VIRTIO_SND_CTL_TYPE_ENUMERATED)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint32_t items = cfg->value.enumerated.items;
    uint64_t need = 4u + (uint64_t)items * 64u;
    if(need > c->chain.writable_len)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(items == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    c->control_id = control_id;
    c->enum_total = items;
    c->enum_index = 0;
    memset(c->ctl_item, 0, sizeof(c->ctl_item));
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    if(dev->backend->ctl_enum_item == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    int st = dev->backend->ctl_enum_item(dev, c->token, c,
            control_id, 0, c->ctl_item);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_ctl_enum_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_tlv_read_finish_chunk_locked(
        hs_common_virtio_sound_t *dev, int status)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    for(;;)
    {
        if(status != 0)
        {
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_IO_ERR);
        }
        if(c->tlv_offset >= c->tlv_write_len)
        {
            return hs_common_sc_complete_locked(dev, 12u + c->tlv_write_len, true);
        }
        uint32_t chunk = c->tlv_write_len - c->tlv_offset;
        if(chunk > HS_COMMON_VIRTIO_SND_CHUNK_SIZE)
        {
            chunk = HS_COMMON_VIRTIO_SND_CHUNK_SIZE;
        }
        if(c->tlv_copied == 0 || c->tlv_copied > chunk)
        {
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_IO_ERR);
        }
        if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem,
                12u + (uint64_t)c->tlv_offset, dev->tlv_buf, c->tlv_copied,
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_sound_ctrl_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        c->tlv_offset += c->tlv_copied;
        if(c->tlv_offset >= c->tlv_write_len)
        {
            return hs_common_sc_complete_locked(dev, 12u + c->tlv_write_len, true);
        }
        chunk = c->tlv_write_len - c->tlv_offset;
        if(chunk > HS_COMMON_VIRTIO_SND_CHUNK_SIZE)
        {
            chunk = HS_COMMON_VIRTIO_SND_CHUNK_SIZE;
        }
        c->tlv_copied = 0;
        c->token = virtio_sound_next_token_locked(dev);
        c->pending = 0;
        if(dev->backend->tlv_read == NULL)
        {
            return virtio_sound_ctrl_respond_status_locked(dev,
                    VIRTIO_SND_S_NOT_SUPP);
        }
        status = dev->backend->tlv_read(dev, c->token, c,
                c->control_id, c->tlv_offset, dev->tlv_buf, chunk, &c->tlv_copied);
        if(status == HS_COMMON_VIRTIO_SND_PENDING)
        {
            c->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
    }
}

static hs_common_virtio_error_t hs_common_sc_finish_tlv_info_locked(
        hs_common_virtio_sound_t *dev, int status)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(status != 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev,
                (uint32_t)hs_common_sc_map_backend_error(status));
    }
    if(c->tlv_total_len > 65536u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_IO_ERR);
    }
    uint64_t avail = c->chain.writable_len - 4u;
    if(avail < 8u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
    }
    uint64_t max_payload = avail - 8u;
    uint64_t cap_len = c->tlv_total_len < max_payload ? c->tlv_total_len : max_payload;
    uint32_t aligned = (uint32_t)((cap_len / 4u) * 4u);
    c->tlv_write_len = aligned;
    c->tlv_offset = 0;
    c->phase = 1;
    uint8_t tlvhdr[8];
    hs_common_sc_wr32(tlvhdr + 0, c->tlv_type);
    hs_common_sc_wr32(tlvhdr + 4, aligned);
    if(hs_common_sc_write_status_locked(dev, VIRTIO_SND_S_OK) != HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(hs_common_virtio_chain_write(&c->chain, &dev->base.mem, 4, tlvhdr,
            sizeof(tlvhdr), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    if(aligned == 0)
    {
        return hs_common_sc_complete_locked(dev, 12u, true);
    }
    uint32_t chunk = aligned > HS_COMMON_VIRTIO_SND_CHUNK_SIZE ?
            HS_COMMON_VIRTIO_SND_CHUNK_SIZE : aligned;
    c->tlv_copied = 0;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    if(dev->backend->tlv_read == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    int st = dev->backend->tlv_read(dev, c->token, c,
            c->control_id, 0, dev->tlv_buf, chunk, &c->tlv_copied);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_tlv_read_finish_chunk_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_handle_tlv_read_locked(hs_common_virtio_sound_t *dev)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 8u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[8];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t control_id = hs_common_sc_rd32(buf, 4);
    if(control_id >= dev->control_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[control_id];
    if((cfg->access & (1u << VIRTIO_SND_CTL_ACCESS_TLV_READ)) == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    if(dev->backend->tlv_info == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    c->control_id = control_id;
    c->phase = 0;
    c->tlv_type = 0;
    c->tlv_total_len = 0;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int st = dev->backend->tlv_info(dev, c->token, c,
            control_id, &c->tlv_type, &c->tlv_total_len);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_tlv_info_locked(dev, st);
}

static hs_common_virtio_error_t hs_common_sc_handle_tlv_write_cmd_locked(
        hs_common_virtio_sound_t *dev, bool command)
{
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->chain.readable_len < 16u)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    uint8_t buf[16];
    if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 0, buf,
            sizeof(buf), NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_sound_ctrl_clear_locked(dev);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t control_id = hs_common_sc_rd32(buf, 4);
    uint32_t type = hs_common_sc_rd32(buf, 8);
    uint32_t length = hs_common_sc_rd32(buf, 12);
    if(control_id >= dev->control_count)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    const hs_common_virtio_sound_ctl_cfg_t *cfg = &dev->controls[control_id];
    uint32_t access_bit = command ? VIRTIO_SND_CTL_ACCESS_TLV_COMMAND :
            VIRTIO_SND_CTL_ACCESS_TLV_WRITE;
    if((cfg->access & (1u << access_bit)) == 0)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    if(length > 65536u || (length & 3u) != 0 ||
       (uint64_t)length + 16u > c->chain.readable_len)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
    }
    if(length > 0)
    {
        if(hs_common_virtio_chain_read(&c->chain, &dev->base.mem, 16, dev->tlv_buf,
                length, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_sound_ctrl_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
    }
    c->control_id = control_id;
    c->tlv_type = type;
    c->tlv_write_len = length;
    c->token = virtio_sound_next_token_locked(dev);
    c->pending = 0;
    int (*cb)(hs_common_virtio_sound_t *, uint64_t, void *, uint32_t, uint32_t, const uint8_t *,
              uint32_t) = command ? dev->backend->tlv_command :
                        dev->backend->tlv_write;
    if(cb == NULL)
    {
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_NOT_SUPP);
    }
    int st = cb(dev, c->token, c, control_id, type, dev->tlv_buf,
            length);
    if(st == HS_COMMON_VIRTIO_SND_PENDING)
    {
        c->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return hs_common_sc_finish_status_locked(dev, st);
}

hs_common_virtio_error_t virtio_sound_ctrl_handle_completion_locked(
        hs_common_virtio_sound_t *dev, int status)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    c->pending = 0;
    c->completion_ready = 0;
    if(c->opcode == VIRTIO_SND_R_PCM_SET_PARAMS && c->phase == 1u)
    {
        if(status != 0)
        {
            dev->streams[c->stream_id].releasing = 0;
            c->release_owned = 0;
            return virtio_sound_ctrl_respond_status_locked(dev,
                    (uint32_t)hs_common_sc_map_backend_error(status));
        }
        return hs_common_sc_start_set_params_locked(dev, false);
    }
    switch(c->opcode)
    {
    case VIRTIO_SND_R_JACK_REMAP:
        if(status == 0)
        {
            dev->jacks[c->jack_id].association = c->association;
            dev->jacks[c->jack_id].sequence = c->sequence;
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
        }
        return virtio_sound_ctrl_respond_status_locked(dev,
                (uint32_t)hs_common_sc_map_backend_error(status));
    case VIRTIO_SND_R_PCM_SET_PARAMS:
        return hs_common_sc_finish_set_params_locked(dev, status);
    case VIRTIO_SND_R_PCM_PREPARE:
    case VIRTIO_SND_R_PCM_START:
    case VIRTIO_SND_R_PCM_STOP:
    case VIRTIO_SND_R_PCM_RELEASE:
    {
        uint32_t sid = c->stream_id;
        hs_common_virtio_sound_stream_state_t *s = &dev->streams[sid];
        if(status == 0)
        {
            if(c->opcode == VIRTIO_SND_R_PCM_PREPARE)
            {
                s->state = VIRTIO_SOUND_STATE_PREPARED;
            }
            else if(c->opcode == VIRTIO_SND_R_PCM_START)
            {
                s->state = VIRTIO_SOUND_STATE_STARTED;
            }
            else if(c->opcode == VIRTIO_SND_R_PCM_STOP)
            {
                s->state = VIRTIO_SOUND_STATE_STOPPED;
            }
            else
            {
                s->state = VIRTIO_SOUND_STATE_RELEASED;
                s->releasing = 0;
                c->release_owned = 0;
            }
            return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_OK);
        }
        if(c->opcode == VIRTIO_SND_R_PCM_RELEASE)
        {
            s->releasing = 0;
            c->release_owned = 0;
        }
        return virtio_sound_ctrl_respond_status_locked(dev,
                (uint32_t)hs_common_sc_map_backend_error(status));
    }
    case VIRTIO_SND_R_CTL_READ:
        return hs_common_sc_finish_ctl_read_locked(dev, status);
    case VIRTIO_SND_R_CTL_WRITE:
        return hs_common_sc_finish_status_locked(dev, status);
    case VIRTIO_SND_R_CTL_ENUM_ITEMS:
        return hs_common_sc_finish_ctl_enum_locked(dev, status);
    case VIRTIO_SND_R_CTL_TLV_READ:
        if(c->phase == 0)
        {
            return hs_common_sc_finish_tlv_info_locked(dev, status);
        }
        return hs_common_sc_tlv_read_finish_chunk_locked(dev, status);
    case VIRTIO_SND_R_CTL_TLV_WRITE:
    case VIRTIO_SND_R_CTL_TLV_COMMAND:
        return hs_common_sc_finish_status_locked(dev, status);
    default:
        return virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_IO_ERR);
    }
}

hs_common_virtio_error_t virtio_sound_ctrl_process_locked(hs_common_virtio_sound_t *dev)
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
    for(uint32_t limit = 0; limit < VIRTIO_SOUND_CTRL_LOOP_LIMIT; limit++)
    {
        if(dev->ctrl.active)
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
        hs_common_virtio_sound_t *dcopy = dev;
        hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
        memset(c, 0, sizeof(*c));
        c->dev = dcopy;
        c->active = 1;
        c->chain = chain;
        if(chain.readable_len < 4u || chain.writable_len < 4u)
        {
            err = hs_common_sc_complete_locked(dev, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdr[4];
        if(hs_common_virtio_chain_read(&chain, &dev->base.mem, 0, hdr,
                sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_sound_ctrl_clear_locked(dev);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t code = hs_common_sc_rd32(hdr, 0);
        c->opcode = code;
        if(code >= VIRTIO_SND_R_CTL_INFO && code <= VIRTIO_SND_R_CTL_TLV_COMMAND)
        {
            if(!virtio_sound_neg_locked(dev, VIRTIO_SND_F_CTLS))
            {
                err = virtio_sound_ctrl_respond_status_locked(dev,
                        VIRTIO_SND_S_NOT_SUPP);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
                continue;
            }
        }
        if(code == VIRTIO_SND_R_JACK_INFO || code == VIRTIO_SND_R_PCM_INFO ||
           code == VIRTIO_SND_R_CHMAP_INFO || code == VIRTIO_SND_R_CTL_INFO)
        {
            err = hs_common_sc_handle_query_locked(dev, code);
        }
        else if(code == VIRTIO_SND_R_JACK_REMAP)
        {
            err = hs_common_sc_handle_jack_remap_locked(dev);
        }
        else if(code == VIRTIO_SND_R_PCM_SET_PARAMS)
        {
            err = hs_common_sc_handle_set_params_locked(dev);
        }
        else if(code == VIRTIO_SND_R_PCM_PREPARE ||
                code == VIRTIO_SND_R_PCM_START ||
                code == VIRTIO_SND_R_PCM_STOP ||
                code == VIRTIO_SND_R_PCM_RELEASE)
        {
            err = hs_common_sc_handle_simple_pcm_locked(dev, code);
        }
        else if(code == VIRTIO_SND_R_CTL_ENUM_ITEMS)
        {
            err = hs_common_sc_handle_ctl_enum_locked(dev);
        }
        else if(code == VIRTIO_SND_R_CTL_READ)
        {
            err = hs_common_sc_handle_ctl_read_locked(dev);
        }
        else if(code == VIRTIO_SND_R_CTL_WRITE)
        {
            err = hs_common_sc_handle_ctl_write_locked(dev);
        }
        else if(code == VIRTIO_SND_R_CTL_TLV_READ)
        {
            err = hs_common_sc_handle_tlv_read_locked(dev);
        }
        else if(code == VIRTIO_SND_R_CTL_TLV_WRITE)
        {
            err = hs_common_sc_handle_tlv_write_cmd_locked(dev, false);
        }
        else if(code == VIRTIO_SND_R_CTL_TLV_COMMAND)
        {
            err = hs_common_sc_handle_tlv_write_cmd_locked(dev, true);
        }
        else
        {
            err = virtio_sound_ctrl_respond_status_locked(dev, VIRTIO_SND_S_BAD_MSG);
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->ctrl.active)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
