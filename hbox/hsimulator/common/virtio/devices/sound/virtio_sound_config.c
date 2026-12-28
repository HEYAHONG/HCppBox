/***************************************************************
 * Name:      virtio_sound_config.c
 * Purpose:   实现virtio-sound特性、配置与队列属性
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_sound_internal.h"
#include <string.h>

#define VIRTIO_SOUND_CONFIG_SIZE 16u

bool virtio_sound_neg_locked(const hs_common_virtio_sound_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_sound_feature_offered(const hs_common_virtio_sound_t *dev, uint32_t bit)
{
    if(dev == NULL)
    {
        return false;
    }
    if(bit == VIRTIO_SND_F_CTLS)
    {
        return dev->control_count > 0 &&
               dev->backend != NULL &&
               dev->backend->ctl_read != NULL &&
               dev->backend->ctl_write != NULL &&
               dev->backend->ctl_enum_item != NULL &&
               dev->backend->tlv_info != NULL &&
               dev->backend->tlv_read != NULL &&
               dev->backend->tlv_write != NULL &&
               dev->backend->tlv_command != NULL;
    }
    return false;
}

hs_common_virtio_error_t virtio_sound_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(virtio_sound_feature_offered(d, VIRTIO_SND_F_CTLS))
    {
        hs_common_virtio_feature_set(out, VIRTIO_SND_F_CTLS);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_sound_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_sound_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy)
{
    (void)legacy;
    if(dev != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}

uint32_t virtio_sound_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return VIRTIO_SOUND_CONFIG_SIZE;
}

bool virtio_sound_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_SOUND_CONFIG_SIZE)
    {
        return false;
    }
    uint8_t image[VIRTIO_SOUND_CONFIG_SIZE];
    memset(image, 0, sizeof(image));
    uint32_t controls = virtio_sound_feature_offered(d, VIRTIO_SND_F_CTLS) ?
            d->control_count : 0;
    hs_common_virtio_encode_u32(image + 0, d->jack_count, legacy_native);
    hs_common_virtio_encode_u32(image + 4, d->stream_count, legacy_native);
    hs_common_virtio_encode_u32(image + 8, d->chmap_count, legacy_native);
    hs_common_virtio_encode_u32(image + 12, controls, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_sound_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > VIRTIO_SOUND_CONFIG_SIZE)
    {
        return false;
    }
    return true;
}

uint32_t virtio_sound_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_sound_t *d = (hs_common_virtio_sound_t *)dev;
    if(d == NULL || index > 3u)
    {
        return 0;
    }
    return d->queue_size;
}

uint32_t virtio_sound_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    switch(index)
    {
    case 0u:
        return HS_COMMON_VIRTIO_SND_ROLE_CONTROL;
    case 1u:
        return HS_COMMON_VIRTIO_SND_ROLE_EVENT;
    case 2u:
        return HS_COMMON_VIRTIO_SND_ROLE_TX;
    case 3u:
        return HS_COMMON_VIRTIO_SND_ROLE_RX;
    default:
        return 0;
    }
}


void hs_common_virtio_sound_runtime_init(hs_common_virtio_sound_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_sound_runtime_set_io(hs_common_virtio_sound_runtime_t *runtime,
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

void hs_common_virtio_sound_runtime_get_io(const hs_common_virtio_sound_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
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

void hs_common_virtio_sound_runtime_set_transport_version(
        hs_common_virtio_sound_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_sound_runtime_get_transport_version(
        const hs_common_virtio_sound_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_sound_backend_init(hs_common_virtio_sound_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_sound_backend_set_usr(hs_common_virtio_sound_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_sound_backend_get_usr(
        const hs_common_virtio_sound_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_sound_virtio_snd_hdr_init(struct virtio_snd_hdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_event_init(struct virtio_snd_event *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_info_init(struct virtio_snd_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_query_info_init(struct virtio_snd_query_info *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_jack_hdr_init(struct virtio_snd_jack_hdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_jack_remap_init(struct virtio_snd_jack_remap *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_pcm_hdr_init(struct virtio_snd_pcm_hdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_pcm_set_params_init(struct virtio_snd_pcm_set_params *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_pcm_xfer_init(struct virtio_snd_pcm_xfer *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_pcm_status_init(struct virtio_snd_pcm_status *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_ctl_hdr_init(struct virtio_snd_ctl_hdr *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_ctl_iec958_init(struct virtio_snd_ctl_iec958 *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_ctl_value_init(struct virtio_snd_ctl_value *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_ctl_tlv_init(struct virtio_snd_ctl_tlv *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}

void hs_common_virtio_sound_virtio_snd_ctl_event_init(struct virtio_snd_ctl_event *msg)
{
    if(msg == NULL)
    {
        return;
    }
    memset(msg, 0, sizeof(*msg));
}


void hs_common_virtio_sound_jack_cfg_init(hs_common_virtio_sound_jack_cfg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_stream_cfg_init(hs_common_virtio_sound_stream_cfg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_chmap_cfg_init(hs_common_virtio_sound_chmap_cfg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_ctl_cfg_init(hs_common_virtio_sound_ctl_cfg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_event_rec_init(hs_common_virtio_sound_event_rec_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_pcm_params_init(hs_common_virtio_sound_pcm_params_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_sound_jack_cfg_set_identity(hs_common_virtio_sound_jack_cfg_t *obj, uint32_t hda_fn_nid, uint32_t features, uint32_t hda_reg_defconf, uint32_t hda_reg_caps)
{
    if(obj == NULL) { return; }
    obj->hda_fn_nid = hda_fn_nid;
    obj->features = features;
    obj->hda_reg_defconf = hda_reg_defconf;
    obj->hda_reg_caps = hda_reg_caps;
}
void hs_common_virtio_sound_jack_cfg_get_identity(const hs_common_virtio_sound_jack_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * features, uint32_t * hda_reg_defconf, uint32_t * hda_reg_caps)
{
    if(hda_fn_nid != NULL) { *hda_fn_nid = obj != NULL ? obj->hda_fn_nid : 0; }
    if(features != NULL) { *features = obj != NULL ? obj->features : 0; }
    if(hda_reg_defconf != NULL) { *hda_reg_defconf = obj != NULL ? obj->hda_reg_defconf : 0; }
    if(hda_reg_caps != NULL) { *hda_reg_caps = obj != NULL ? obj->hda_reg_caps : 0; }
}

void hs_common_virtio_sound_jack_cfg_set_connected(hs_common_virtio_sound_jack_cfg_t *obj,
        bool connected)
{
    if(obj == NULL) { return; }
    obj->connected = connected ? 1u : 0u;
}
bool hs_common_virtio_sound_jack_cfg_get_connected(
        const hs_common_virtio_sound_jack_cfg_t *obj)
{
    return obj != NULL && obj->connected != 0;
}

void hs_common_virtio_sound_stream_cfg_set_header(hs_common_virtio_sound_stream_cfg_t *obj, uint32_t hda_fn_nid, uint32_t features, uint64_t formats, uint64_t rates)
{
    if(obj == NULL) { return; }
    obj->hda_fn_nid = hda_fn_nid;
    obj->features = features;
    obj->formats = formats;
    obj->rates = rates;
}
void hs_common_virtio_sound_stream_cfg_get_header(const hs_common_virtio_sound_stream_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * features, uint64_t * formats, uint64_t * rates)
{
    if(hda_fn_nid != NULL) { *hda_fn_nid = obj != NULL ? obj->hda_fn_nid : 0; }
    if(features != NULL) { *features = obj != NULL ? obj->features : 0; }
    if(formats != NULL) { *formats = obj != NULL ? obj->formats : 0; }
    if(rates != NULL) { *rates = obj != NULL ? obj->rates : 0; }
}

void hs_common_virtio_sound_stream_cfg_set_format(hs_common_virtio_sound_stream_cfg_t *obj, uint8_t direction, uint8_t channels_min, uint8_t channels_max, uint32_t max_buffer_bytes)
{
    if(obj == NULL) { return; }
    obj->direction = direction;
    obj->channels_min = channels_min;
    obj->channels_max = channels_max;
    obj->max_buffer_bytes = max_buffer_bytes;
}
void hs_common_virtio_sound_stream_cfg_get_format(const hs_common_virtio_sound_stream_cfg_t *obj, uint8_t * direction, uint8_t * channels_min, uint8_t * channels_max, uint32_t * max_buffer_bytes)
{
    if(direction != NULL) { *direction = obj != NULL ? obj->direction : 0; }
    if(channels_min != NULL) { *channels_min = obj != NULL ? obj->channels_min : 0; }
    if(channels_max != NULL) { *channels_max = obj != NULL ? obj->channels_max : 0; }
    if(max_buffer_bytes != NULL) { *max_buffer_bytes = obj != NULL ? obj->max_buffer_bytes : 0; }
}

void hs_common_virtio_sound_chmap_cfg_set_header(hs_common_virtio_sound_chmap_cfg_t *obj, uint32_t hda_fn_nid, uint8_t direction, uint8_t channels)
{
    if(obj == NULL) { return; }
    obj->hda_fn_nid = hda_fn_nid;
    obj->direction = direction;
    obj->channels = channels;
}
void hs_common_virtio_sound_chmap_cfg_get_header(const hs_common_virtio_sound_chmap_cfg_t *obj, uint32_t * hda_fn_nid, uint8_t * direction, uint8_t * channels)
{
    if(hda_fn_nid != NULL) { *hda_fn_nid = obj != NULL ? obj->hda_fn_nid : 0; }
    if(direction != NULL) { *direction = obj != NULL ? obj->direction : 0; }
    if(channels != NULL) { *channels = obj != NULL ? obj->channels : 0; }
}

void hs_common_virtio_sound_chmap_cfg_set_positions(
        hs_common_virtio_sound_chmap_cfg_t *obj,
        const uint8_t positions[VIRTIO_SND_CHMAP_MAX_SIZE])
{
    if(obj == NULL) { return; }
    if(positions != NULL) { memcpy(obj->positions, positions, VIRTIO_SND_CHMAP_MAX_SIZE); }
    else { memset(obj->positions, 0, sizeof(obj->positions)); }
}
void hs_common_virtio_sound_chmap_cfg_get_positions(
        const hs_common_virtio_sound_chmap_cfg_t *obj,
        uint8_t positions[VIRTIO_SND_CHMAP_MAX_SIZE])
{
    if(positions == NULL) { return; }
    if(obj != NULL) { memcpy(positions, obj->positions, VIRTIO_SND_CHMAP_MAX_SIZE); }
    else { memset(positions, 0, VIRTIO_SND_CHMAP_MAX_SIZE); }
}

void hs_common_virtio_sound_ctl_cfg_set_header(hs_common_virtio_sound_ctl_cfg_t *obj, uint32_t hda_fn_nid, uint32_t role, uint32_t type, uint32_t access, uint32_t count, uint32_t index)
{
    if(obj == NULL) { return; }
    obj->hda_fn_nid = hda_fn_nid;
    obj->role = role;
    obj->type = type;
    obj->access = access;
    obj->count = count;
    obj->index = index;
}
void hs_common_virtio_sound_ctl_cfg_get_header(const hs_common_virtio_sound_ctl_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * role, uint32_t * type, uint32_t * access, uint32_t * count, uint32_t * index)
{
    if(hda_fn_nid != NULL) { *hda_fn_nid = obj != NULL ? obj->hda_fn_nid : 0; }
    if(role != NULL) { *role = obj != NULL ? obj->role : 0; }
    if(type != NULL) { *type = obj != NULL ? obj->type : 0; }
    if(access != NULL) { *access = obj != NULL ? obj->access : 0; }
    if(count != NULL) { *count = obj != NULL ? obj->count : 0; }
    if(index != NULL) { *index = obj != NULL ? obj->index : 0; }
}

void hs_common_virtio_sound_ctl_cfg_set_name(hs_common_virtio_sound_ctl_cfg_t *obj,
        const char *name)
{
    if(obj == NULL) { return; }
    memset(obj->name, 0, sizeof(obj->name));
    if(name != NULL)
    {
        size_t len = strlen(name);
        if(len >= sizeof(obj->name)) { len = sizeof(obj->name) - 1u; }
        memcpy(obj->name, name, len);
    }
}
void hs_common_virtio_sound_ctl_cfg_get_name(const hs_common_virtio_sound_ctl_cfg_t *obj,
        char name[44])
{
    if(name == NULL) { return; }
    if(obj != NULL) { memcpy(name, obj->name, 44); } else { memset(name, 0, 44); }
}
void hs_common_virtio_sound_ctl_cfg_set_integer(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t min, uint32_t max, uint32_t step)
{
    if(obj == NULL) { return; }
    obj->value.integer.min = min; obj->value.integer.max = max; obj->value.integer.step = step;
}
void hs_common_virtio_sound_ctl_cfg_get_integer(const hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t *min, uint32_t *max, uint32_t *step)
{
    if(min != NULL) { *min = obj != NULL ? obj->value.integer.min : 0u; }
    if(max != NULL) { *max = obj != NULL ? obj->value.integer.max : 0u; }
    if(step != NULL) { *step = obj != NULL ? obj->value.integer.step : 0u; }
}
void hs_common_virtio_sound_ctl_cfg_set_integer64(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint64_t min, uint64_t max, uint64_t step)
{
    if(obj == NULL) { return; }
    obj->value.integer64.min = min; obj->value.integer64.max = max; obj->value.integer64.step = step;
}
void hs_common_virtio_sound_ctl_cfg_get_integer64(const hs_common_virtio_sound_ctl_cfg_t *obj,
        uint64_t *min, uint64_t *max, uint64_t *step)
{
    if(min != NULL) { *min = obj != NULL ? obj->value.integer64.min : 0u; }
    if(max != NULL) { *max = obj != NULL ? obj->value.integer64.max : 0u; }
    if(step != NULL) { *step = obj != NULL ? obj->value.integer64.step : 0u; }
}
void hs_common_virtio_sound_ctl_cfg_set_enumerated(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t items)
{
    if(obj == NULL) { return; }
    obj->value.enumerated.items = items;
}
uint32_t hs_common_virtio_sound_ctl_cfg_get_enumerated(
        const hs_common_virtio_sound_ctl_cfg_t *obj)
{
    return obj != NULL ? obj->value.enumerated.items : 0u;
}

void hs_common_virtio_sound_event_rec_set_all(hs_common_virtio_sound_event_rec_t *obj, uint32_t type, uint32_t arg0, uint32_t arg1)
{
    if(obj == NULL) { return; }
    obj->type = type;
    obj->arg0 = arg0;
    obj->arg1 = arg1;
}
void hs_common_virtio_sound_event_rec_get_all(const hs_common_virtio_sound_event_rec_t *obj, uint32_t * type, uint32_t * arg0, uint32_t * arg1)
{
    if(type != NULL) { *type = obj != NULL ? obj->type : 0; }
    if(arg0 != NULL) { *arg0 = obj != NULL ? obj->arg0 : 0; }
    if(arg1 != NULL) { *arg1 = obj != NULL ? obj->arg1 : 0; }
}

void hs_common_virtio_sound_pcm_params_set_buffer(hs_common_virtio_sound_pcm_params_t *obj, uint32_t buffer_bytes, uint32_t period_bytes, uint32_t features)
{
    if(obj == NULL) { return; }
    obj->buffer_bytes = buffer_bytes;
    obj->period_bytes = period_bytes;
    obj->features = features;
}
void hs_common_virtio_sound_pcm_params_get_buffer(const hs_common_virtio_sound_pcm_params_t *obj, uint32_t * buffer_bytes, uint32_t * period_bytes, uint32_t * features)
{
    if(buffer_bytes != NULL) { *buffer_bytes = obj != NULL ? obj->buffer_bytes : 0; }
    if(period_bytes != NULL) { *period_bytes = obj != NULL ? obj->period_bytes : 0; }
    if(features != NULL) { *features = obj != NULL ? obj->features : 0; }
}

void hs_common_virtio_sound_pcm_params_set_format(hs_common_virtio_sound_pcm_params_t *obj, uint8_t channels, uint8_t format, uint8_t rate)
{
    if(obj == NULL) { return; }
    obj->channels = channels;
    obj->format = format;
    obj->rate = rate;
}
void hs_common_virtio_sound_pcm_params_get_format(const hs_common_virtio_sound_pcm_params_t *obj, uint8_t * channels, uint8_t * format, uint8_t * rate)
{
    if(channels != NULL) { *channels = obj != NULL ? obj->channels : 0; }
    if(format != NULL) { *format = obj != NULL ? obj->format : 0; }
    if(rate != NULL) { *rate = obj != NULL ? obj->rate : 0; }
}

void hs_common_virtio_sound_backend_set_config(hs_common_virtio_sound_backend_t *backend,
        uint32_t queue_size, uint32_t flags)
{
    if(backend == NULL) { return; }
    backend->queue_size = queue_size;
    backend->flags = flags;
}
void hs_common_virtio_sound_backend_get_config(const hs_common_virtio_sound_backend_t *backend,
        uint32_t *queue_size, uint32_t *flags)
{
    if(queue_size != NULL) { *queue_size = backend != NULL ? backend->queue_size : 0u; }
    if(flags != NULL) { *flags = backend != NULL ? backend->flags : 0u; }
}
void hs_common_virtio_sound_backend_set_jacks(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_jack_cfg_t *jacks, uint32_t jack_count,
        int (*jack_remap)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t jack_id, uint32_t association, uint32_t sequence))
{
    if(backend == NULL) { return; }
    memset(backend->jacks, 0, sizeof(backend->jacks));
    if(jack_count > HS_COMMON_VIRTIO_SND_MAX_JACKS) { jack_count = HS_COMMON_VIRTIO_SND_MAX_JACKS; }
    if(jacks == NULL) { jack_count = 0u; }
    else if(jack_count > 0u) { memcpy(backend->jacks, jacks, jack_count * sizeof(backend->jacks[0])); }
    backend->jack_count = jack_count;
    backend->jack_remap = jack_remap;
}
void hs_common_virtio_sound_backend_get_jacks(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_jack_cfg_t **jacks, uint32_t *jack_count,
        int (**jack_remap)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t jack_id, uint32_t association, uint32_t sequence))
{
    if(jacks != NULL) { *jacks = backend != NULL ? backend->jacks : NULL; }
    if(jack_count != NULL) { *jack_count = backend != NULL ? backend->jack_count : 0u; }
    if(jack_remap != NULL) { *jack_remap = backend != NULL ? backend->jack_remap : NULL; }
}
void hs_common_virtio_sound_backend_set_streams(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_stream_cfg_t *streams, uint32_t stream_count,
        int (*pcm_set_params)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p),
        int (*pcm_prepare)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_release)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_start)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_stop)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id))
{
    if(backend == NULL) { return; }
    memset(backend->streams, 0, sizeof(backend->streams));
    if(stream_count > HS_COMMON_VIRTIO_SND_MAX_STREAMS) { stream_count = HS_COMMON_VIRTIO_SND_MAX_STREAMS; }
    if(streams == NULL) { stream_count = 0u; }
    else if(stream_count > 0u) { memcpy(backend->streams, streams, stream_count * sizeof(backend->streams[0])); }
    backend->stream_count = stream_count;
    backend->pcm_set_params = pcm_set_params;
    backend->pcm_prepare = pcm_prepare;
    backend->pcm_release = pcm_release;
    backend->pcm_start = pcm_start;
    backend->pcm_stop = pcm_stop;
}
void hs_common_virtio_sound_backend_get_streams(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_stream_cfg_t **streams, uint32_t *stream_count,
        int (**pcm_set_params)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p),
        int (**pcm_prepare)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_release)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_start)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_stop)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id))
{
    if(streams != NULL) { *streams = backend != NULL ? backend->streams : NULL; }
    if(stream_count != NULL) { *stream_count = backend != NULL ? backend->stream_count : 0u; }
    if(pcm_set_params != NULL) { *pcm_set_params = backend != NULL ? backend->pcm_set_params : NULL; }
    if(pcm_prepare != NULL) { *pcm_prepare = backend != NULL ? backend->pcm_prepare : NULL; }
    if(pcm_release != NULL) { *pcm_release = backend != NULL ? backend->pcm_release : NULL; }
    if(pcm_start != NULL) { *pcm_start = backend != NULL ? backend->pcm_start : NULL; }
    if(pcm_stop != NULL) { *pcm_stop = backend != NULL ? backend->pcm_stop : NULL; }
}
void hs_common_virtio_sound_backend_set_pcm_io_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        int (*pcm_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, const uint8_t *data, uint32_t len, uint32_t *written, uint32_t *latency_bytes),
        int (*pcm_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, uint8_t *buf, uint32_t max_len, uint32_t *read_len, uint32_t *latency_bytes))
{
    if(backend == NULL) { return; }
    backend->pcm_write = pcm_write;
    backend->pcm_read = pcm_read;
}
void hs_common_virtio_sound_backend_get_pcm_io_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        int (**pcm_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, const uint8_t *data, uint32_t len, uint32_t *written, uint32_t *latency_bytes),
        int (**pcm_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, uint8_t *buf, uint32_t max_len, uint32_t *read_len, uint32_t *latency_bytes))
{
    if(pcm_write != NULL) { *pcm_write = backend != NULL ? backend->pcm_write : NULL; }
    if(pcm_read != NULL) { *pcm_read = backend != NULL ? backend->pcm_read : NULL; }
}
void hs_common_virtio_sound_backend_set_chmaps(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_chmap_cfg_t *chmaps, uint32_t chmap_count)
{
    if(backend == NULL) { return; }
    memset(backend->chmaps, 0, sizeof(backend->chmaps));
    if(chmap_count > HS_COMMON_VIRTIO_SND_MAX_CHMAPS) { chmap_count = HS_COMMON_VIRTIO_SND_MAX_CHMAPS; }
    if(chmaps == NULL) { chmap_count = 0u; }
    else if(chmap_count > 0u) { memcpy(backend->chmaps, chmaps, chmap_count * sizeof(backend->chmaps[0])); }
    backend->chmap_count = chmap_count;
}
void hs_common_virtio_sound_backend_get_chmaps(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_chmap_cfg_t **chmaps, uint32_t *chmap_count)
{
    if(chmaps != NULL) { *chmaps = backend != NULL ? backend->chmaps : NULL; }
    if(chmap_count != NULL) { *chmap_count = backend != NULL ? backend->chmap_count : 0u; }
}
void hs_common_virtio_sound_backend_set_controls(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_ctl_cfg_t *controls, uint32_t control_count,
        int (*ctl_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint8_t value[512]),
        int (*ctl_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, const uint8_t value[512]),
        int (*ctl_enum_item)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t item_index, uint8_t item[64]),
        int (*tlv_info)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t *type, uint32_t *length),
        int (*tlv_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t offset, uint8_t *buf, uint32_t len,
                uint32_t *copied),
        int (*tlv_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length),
        int (*tlv_command)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length))
{
    if(backend == NULL) { return; }
    memset(backend->controls, 0, sizeof(backend->controls));
    if(control_count > HS_COMMON_VIRTIO_SND_MAX_CONTROLS) { control_count = HS_COMMON_VIRTIO_SND_MAX_CONTROLS; }
    if(controls == NULL) { control_count = 0u; }
    else if(control_count > 0u) { memcpy(backend->controls, controls, control_count * sizeof(backend->controls[0])); }
    backend->control_count = control_count;
    backend->ctl_read = ctl_read;
    backend->ctl_write = ctl_write;
    backend->ctl_enum_item = ctl_enum_item;
    backend->tlv_info = tlv_info;
    backend->tlv_read = tlv_read;
    backend->tlv_write = tlv_write;
    backend->tlv_command = tlv_command;
}
void hs_common_virtio_sound_backend_get_controls(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_ctl_cfg_t **controls, uint32_t *control_count,
        int (**ctl_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint8_t value[512]),
        int (**ctl_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, const uint8_t value[512]),
        int (**ctl_enum_item)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t item_index, uint8_t item[64]),
        int (**tlv_info)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t *type, uint32_t *length),
        int (**tlv_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t offset, uint8_t *buf, uint32_t len,
                uint32_t *copied),
        int (**tlv_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length),
        int (**tlv_command)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length))
{
    if(controls != NULL) { *controls = backend != NULL ? backend->controls : NULL; }
    if(control_count != NULL) { *control_count = backend != NULL ? backend->control_count : 0u; }
    if(ctl_read != NULL) { *ctl_read = backend != NULL ? backend->ctl_read : NULL; }
    if(ctl_write != NULL) { *ctl_write = backend != NULL ? backend->ctl_write : NULL; }
    if(ctl_enum_item != NULL) { *ctl_enum_item = backend != NULL ? backend->ctl_enum_item : NULL; }
    if(tlv_info != NULL) { *tlv_info = backend != NULL ? backend->tlv_info : NULL; }
    if(tlv_read != NULL) { *tlv_read = backend != NULL ? backend->tlv_read : NULL; }
    if(tlv_write != NULL) { *tlv_write = backend != NULL ? backend->tlv_write : NULL; }
    if(tlv_command != NULL) { *tlv_command = backend != NULL ? backend->tlv_command : NULL; }
}
void hs_common_virtio_sound_backend_set_event_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_sound_t *poll_ctx, uint32_t max),
        int (*poll_events)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev), hs_common_virtio_sound_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->poll_completions = poll_completions;
    backend->poll_events = poll_events;
}
void hs_common_virtio_sound_backend_get_event_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_sound_t *poll_ctx, uint32_t max),
        int (**poll_events)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev), hs_common_virtio_sound_t *poll_ctx, uint32_t max))
{
    if(poll_completions != NULL) { *poll_completions = backend != NULL ? backend->poll_completions : NULL; }
    if(poll_events != NULL) { *poll_events = backend != NULL ? backend->poll_events : NULL; }
}
void hs_common_virtio_sound_backend_set_lifecycle_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        void (*cancel)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_sound_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_sound_backend_get_lifecycle_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        void (**cancel)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_sound_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
