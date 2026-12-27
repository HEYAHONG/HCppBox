/***************************************************************
 * Name:      virtio_sound.c
 * Purpose:   实现virtio-sound设备包装、初始化与调度
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_sound_internal.h"
#include <string.h>

uint64_t virtio_sound_next_token_locked(hs_common_virtio_sound_t *dev)
{
    do
    {
        dev->next_token++;
        if(dev->next_token == 0)
        {
            dev->next_token = 1;
        }
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool hs_common_sc_ctl_name_valid(const uint8_t name[44], uint8_t out[44])
{
    memset(out, 0, 44);
    bool found_nul = false;
    uint32_t len = 0;
    for(uint32_t i = 0; i < 44u; i++)
    {
        if(name[i] == 0)
        {
            found_nul = true;
            len = i;
            break;
        }
        if(name[i] >= 0x80u)
        {
            return false;
        }
    }
    if(!found_nul || len == 0)
    {
        return false;
    }
    memcpy(out, name, len);
    return true;
}

static bool hs_common_sc_ctl_validate(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_ctl_cfg_t *cfg, uint8_t name_norm[44])
{
    (void)dev;
    if(cfg->role != 0 && (cfg->role < 2u || cfg->role > 7u))
    {
        return false;
    }
    if(cfg->type > VIRTIO_SND_CTL_TYPE_IEC958)
    {
        return false;
    }
    if(cfg->count == 0)
    {
        return false;
    }
    uint32_t max_count = 0;
    switch(cfg->type)
    {
    case VIRTIO_SND_CTL_TYPE_BOOLEAN:
    case VIRTIO_SND_CTL_TYPE_INTEGER:
    case VIRTIO_SND_CTL_TYPE_ENUMERATED:
        max_count = 128u;
        break;
    case VIRTIO_SND_CTL_TYPE_INTEGER64:
        max_count = 64u;
        break;
    case VIRTIO_SND_CTL_TYPE_BYTES:
        max_count = 512u;
        break;
    case VIRTIO_SND_CTL_TYPE_IEC958:
        max_count = 1u;
        break;
    default:
        return false;
    }
    if(cfg->count > max_count)
    {
        return false;
    }
    if((cfg->access & ~0x7fu) != 0)
    {
        return false;
    }
    if(!hs_common_sc_ctl_name_valid(cfg->name, name_norm))
    {
        return false;
    }
    return true;
}

hs_common_virtio_error_t virtio_sound_ops_init_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || d->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_sound_backend_t *b = d->backend;
    if(b->queue_size < 1u ||
       b->queue_size > HS_COMMON_VIRTIO_SND_MAX_QUEUE_SIZE ||
       b->queue_size > HS_COMMON_VIRTIO_QUEUE_SIZE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((b->flags & ~1u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(b->jack_count > HS_COMMON_VIRTIO_SND_MAX_JACKS ||
       b->stream_count > HS_COMMON_VIRTIO_SND_MAX_STREAMS ||
       b->chmap_count > HS_COMMON_VIRTIO_SND_MAX_CHMAPS ||
       b->control_count > HS_COMMON_VIRTIO_SND_MAX_CONTROLS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    d->queue_size = b->queue_size;
    d->jack_count = b->jack_count;
    d->stream_count = b->stream_count;
    d->chmap_count = b->chmap_count;
    d->control_count = b->control_count;
    memset(d->jacks, 0, sizeof(d->jacks));
    for(uint32_t i = 0; i < b->jack_count; i++)
    {
        const hs_common_virtio_sound_jack_cfg_t *jc = &b->jacks[i];
        if((jc->features & ~1u) != 0 || jc->connected > 1u)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        d->jacks[i].cfg = *jc;
        d->jacks[i].initial_connected = jc->connected ? 1u : 0u;
        d->jacks[i].connected = d->jacks[i].initial_connected;
        d->jacks[i].association = 0;
        d->jacks[i].sequence = 0;
    }
    memset(d->streams, 0, sizeof(d->streams));
    for(uint32_t i = 0; i < b->stream_count; i++)
    {
        const hs_common_virtio_sound_stream_cfg_t *sc = &b->streams[i];
        if(sc->direction > VIRTIO_SND_D_INPUT ||
           sc->channels_min < 1u || sc->channels_max < sc->channels_min ||
           sc->channels_max > 32u ||
           (sc->formats & ~((1ULL << 25) - 1ULL)) != 0 ||
           (sc->rates & ~0xffffULL) != 0 ||
           (sc->features & ~((1u << VIRTIO_SND_PCM_F_MSG_POLLING) |
                             (1u << VIRTIO_SND_PCM_F_EVT_XRUNS))) != 0)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        d->streams[i].cfg = *sc;
        if((b->flags & 1u) == 0)
        {
            d->streams[i].cfg.features &= ~(1u << VIRTIO_SND_PCM_F_MSG_POLLING);
        }
        if(d->streams[i].cfg.max_buffer_bytes == 0)
        {
            d->streams[i].cfg.max_buffer_bytes = HS_COMMON_VIRTIO_SND_MAX_BUFFER_BYTES;
        }
        d->streams[i].state = VIRTIO_SOUND_STATE_UNINIT;
        d->streams[i].releasing = 0;
        memset(&d->streams[i].params, 0, sizeof(d->streams[i].params));
        d->streams[i].latency_bytes = 0;
    }
    memset(d->chmaps, 0, sizeof(d->chmaps));
    for(uint32_t i = 0; i < b->chmap_count; i++)
    {
        const hs_common_virtio_sound_chmap_cfg_t *mc = &b->chmaps[i];
        if(mc->direction > VIRTIO_SND_D_INPUT ||
           mc->channels < 1u || mc->channels > VIRTIO_SND_CHMAP_MAX_SIZE)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        for(uint32_t p = 0; p < mc->channels; p++)
        {
            if(mc->positions[p] > VIRTIO_SND_CHMAP_BRC)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
        d->chmaps[i] = *mc;
        for(uint32_t p = mc->channels; p < VIRTIO_SND_CHMAP_MAX_SIZE; p++)
        {
            d->chmaps[i].positions[p] = 0;
        }
    }
    memset(d->controls, 0, sizeof(d->controls));
    if(b->control_count > 0)
    {
        if(b->ctl_read == NULL || b->ctl_write == NULL ||
           b->ctl_enum_item == NULL || b->tlv_info == NULL ||
           b->tlv_read == NULL || b->tlv_write == NULL ||
           b->tlv_command == NULL)
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
    }
    for(uint32_t i = 0; i < b->control_count; i++)
    {
        const hs_common_virtio_sound_ctl_cfg_t *cc = &b->controls[i];
        uint8_t name_norm[44];
        if(!hs_common_sc_ctl_validate(d, cc, name_norm))
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        for(uint32_t j = 0; j < i; j++)
        {
            if(d->controls[j].index == cc->index &&
               memcmp(d->controls[j].name, name_norm, 44) == 0)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
        d->controls[i] = *cc;
        memcpy(d->controls[i].name, name_norm, 44);
    }
    memset(d->tx_slots, 0, sizeof(d->tx_slots));
    memset(d->rx_slots, 0, sizeof(d->rx_slots));
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SND_MAX_PENDING_IO; i++)
    {
        d->tx_slots[i].dev = d;
        d->rx_slots[i].dev = d;
    }
    d->tx_seq = 0;
    d->rx_seq = 0;
    virtio_sound_ctrl_clear_locked(d);
    memset(d->events, 0, sizeof(d->events));
    d->events_head = 0;
    d->events_count = 0;
    d->pending_jack_valid_mask = 0;
    d->pending_jack_connected_mask = 0;
    d->next_token = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_ops_deinit_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->ctrl.active && d->ctrl.token != 0 && d->backend != NULL &&
       d->backend->cancel != NULL)
    {
        d->backend->cancel(d, d->ctrl.token, &d->ctrl);
    }
    virtio_sound_ctrl_clear_locked(d);
    virtio_sound_pcm_clear_slots_locked(d, true, true);
    virtio_sound_events_clear_locked(d);
    if(d->backend != NULL && d->backend->reset != NULL)
    {
        d->backend->reset(d);
    }
}

size_t hs_common_virtio_sound_get_size(void)
{
    return sizeof(hs_common_virtio_sound_t);
}

hs_common_virtio_error_t hs_common_virtio_sound_init(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_SOUND;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 16u;
    ops->queue_count_max = 4u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_sound_get_features_cb;
    ops->validate_features = virtio_sound_validate_features_cb;
    ops->features_commit = virtio_sound_features_commit_cb;
    ops->config_size_get = virtio_sound_config_size_cb;
    ops->config_read = virtio_sound_config_read_cb;
    ops->config_write = virtio_sound_config_write_cb;
    ops->queue_size_max_get = virtio_sound_queue_size_max_get_cb;
    ops->queue_role_get = virtio_sound_queue_role_get_cb;
    ops->queue_notify = virtio_sound_queue_notify_cb;
    ops->queue_reset = virtio_sound_queue_reset_cb;
    ops->reset = virtio_sound_reset_cb;
    ops->loop = virtio_sound_loop_cb;
    ops->init = virtio_sound_ops_init_cb;
    ops->deinit = virtio_sound_ops_deinit_cb;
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

void hs_common_virtio_sound_deinit(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_sound_loop(hs_common_virtio_sound_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

void virtio_sound_reset_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)legacy;
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL)
    {
        return;
    }
    virtio_sound_ctrl_cancel_locked(d);
    virtio_sound_pcm_clear_slots_locked(d, true, true);
    virtio_sound_events_clear_locked(d);
    virtio_sound_pcm_reset_all_streams_locked(d);
    for(uint32_t i = 0; i < d->jack_count; i++)
    {
        d->jacks[i].connected = d->jacks[i].initial_connected;
        d->jacks[i].association = 0;
        d->jacks[i].sequence = 0;
    }
    if(d->backend != NULL && d->backend->reset != NULL)
    {
        d->backend->reset(d);
    }
    d->tx_seq = 0;
    d->rx_seq = 0;
}

hs_common_virtio_error_t virtio_sound_queue_reset_cb(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || queue_index > 3u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    switch(queue_index)
    {
    case 0u:
        if(d->ctrl.active && d->ctrl.release_owned &&
           d->ctrl.stream_id < d->stream_count)
        {
            d->streams[d->ctrl.stream_id].releasing = 0;
            d->ctrl.release_owned = 0;
        }
        virtio_sound_ctrl_cancel_locked(d);
        break;
    case 1u:
        virtio_sound_events_clear_locked(d);
        break;
    case 2u:
        virtio_sound_pcm_clear_slots_locked(d, true, false);
        break;
    case 3u:
        virtio_sound_pcm_clear_slots_locked(d, false, true);
        break;
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || queue_index > 3u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    switch(queue_index)
    {
    case 0u:
        return virtio_sound_ctrl_process_locked(d);
    case 1u:
        virtio_sound_apply_pending_jacks_locked(d);
        return virtio_sound_event_try_send_locked(d);
    case 2u: {
        hs_common_virtio_error_t err = virtio_sound_pcm_process_tx_locked(d);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    case 3u:
        return virtio_sound_pcm_process_rx_locked(d);
    default:
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
}

static void hs_common_virtio_sound_completion_cb(hs_common_virtio_sound_t *dev, uint64_t token,
        void *req_ctx, int status)
{
    if(dev == NULL || token == 0)
    {
        return;
    }
    hs_common_virtio_sound_ctrl_slot_t *c = &dev->ctrl;
    if(c->active && c->pending && c->token == token &&
       req_ctx == (void *)c && !c->completion_ready)
    {
        c->completion_status = status;
        c->completion_ready = 1;
    }
}

hs_common_virtio_error_t virtio_sound_loop_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(&d->base) &&
                  hs_common_virtio_device_config_update_allowed_locked(&d->base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(&d->base);
    if(d->ctrl.active && d->ctrl.pending &&
       (active || drain) && d->backend != NULL &&
       d->backend->poll_completions != NULL)
    {
        hs_common_virtio_queue_t *q0 =
                hs_common_virtio_device_queue_get_locked(&d->base, 0u);
        if(q0 != NULL && hs_common_virtio_queue_is_ready_locked(q0) &&
           !hs_common_virtio_queue_is_resetting_locked(q0))
        {
            (void)d->backend->poll_completions(d,
                    hs_common_virtio_sound_completion_cb, d, 1u);
        }
    }
    if(d->ctrl.active && d->ctrl.pending && d->ctrl.completion_ready)
    {
        int status = d->ctrl.completion_status;
        d->ctrl.completion_ready = 0;
        hs_common_virtio_error_t err =
                virtio_sound_ctrl_handle_completion_locked(d, status);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    virtio_sound_apply_pending_jacks_locked(d);
    virtio_sound_events_poll_locked(d);
    hs_common_virtio_error_t err = virtio_sound_pcm_process_tx_locked(d);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_sound_pcm_process_rx_locked(d);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_sound_event_try_send_locked(d);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = virtio_sound_ctrl_process_locked(d);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}
