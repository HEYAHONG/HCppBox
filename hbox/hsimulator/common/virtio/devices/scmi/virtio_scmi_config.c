/***************************************************************
 * Name:      virtio_scmi_config.c
 * Purpose:   实现virtio-scmi特性、动态队列与共享内存
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scmi_internal.h"
#include <string.h>

bool virtio_scmi_neg_locked(const hs_common_virtio_scmi_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

hs_common_virtio_error_t virtio_scmi_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_scmi_t *d = (hs_common_virtio_scmi_t *)dev;
    if(d == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    if(d->caps.p2a_channels != 0)
    {
        hs_common_virtio_feature_set(out, VIRTIO_SCMI_F_P2A_CHANNELS);
    }
    if(d->caps.shared_memory != 0 && d->caps.shm_count > 0)
    {
        hs_common_virtio_feature_set(out, VIRTIO_SCMI_F_SHARED_MEMORY);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scmi_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_scmi_features_commit_cb(hs_common_virtio_device_t *dev, 
        bool legacy)
{
    (void)legacy;
    if(dev != NULL)
    {
        hs_common_virtio_device_queues_refresh_locked(dev);
    }
}

uint32_t virtio_scmi_queue_size_max_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_scmi_t *d = (hs_common_virtio_scmi_t *)dev;
    if(d == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return d->cmdq_size;
    }
    if(index == 1u)
    {
        return hs_common_virtio_device_feature_negotiated_locked(dev,
                VIRTIO_SCMI_F_P2A_CHANNELS) ? d->eventq_size : 0;
    }
    return 0;
}

uint32_t virtio_scmi_queue_role_get_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    hs_common_virtio_scmi_t *d = (hs_common_virtio_scmi_t *)dev;
    if(d == NULL)
    {
        return 0;
    }
    if(index == 0u)
    {
        return HS_COMMON_VIRTIO_SCMI_ROLE_CMD;
    }
    if(index == 1u &&
       hs_common_virtio_device_feature_negotiated_locked(dev,
               VIRTIO_SCMI_F_P2A_CHANNELS))
    {
        return HS_COMMON_VIRTIO_SCMI_ROLE_EVENT;
    }
    return 0;
}

bool virtio_scmi_get_shm_region_cb(hs_common_virtio_device_t *dev, 
        uint32_t shmid, uint64_t *base_out, uint64_t *length_out)
{
    hs_common_virtio_scmi_t *d = (hs_common_virtio_scmi_t *)dev;
    if(d == NULL)
    {
        return false;
    }
    uint32_t count = d->caps.shm_count;
    if(count > HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS)
    {
        count = HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS;
    }
    for(uint32_t i = 0; i < count; i++)
    {
        if(d->caps.shm[i].shmid == shmid)
        {
            if(d->caps.shm[i].size == 0)
            {
                return false;
            }
            if(base_out != NULL)
            {
                *base_out = d->caps.shm[i].base;
            }
            if(length_out != NULL)
            {
                *length_out = d->caps.shm[i].size;
            }
            return true;
        }
    }
    return false;
}


void hs_common_virtio_scmi_runtime_init(hs_common_virtio_scmi_runtime_t *runtime)
{
    if(runtime == NULL)
    {
        return;
    }
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_scmi_runtime_set_io(hs_common_virtio_scmi_runtime_t *runtime,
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

void hs_common_virtio_scmi_runtime_get_io(const hs_common_virtio_scmi_runtime_t *runtime,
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

void hs_common_virtio_scmi_runtime_set_transport_version(
        hs_common_virtio_scmi_runtime_t *runtime, uint32_t transport_version)
{
    if(runtime == NULL)
    {
        return;
    }
    runtime->transport_version = transport_version;
}

uint32_t hs_common_virtio_scmi_runtime_get_transport_version(
        const hs_common_virtio_scmi_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0u;
}

void hs_common_virtio_scmi_backend_init(hs_common_virtio_scmi_backend_t *backend)
{
    if(backend == NULL)
    {
        return;
    }
    memset(backend, 0, sizeof(*backend));
}

void hs_common_virtio_scmi_backend_set_usr(hs_common_virtio_scmi_backend_t *backend,
        void *usr)
{
    if(backend == NULL)
    {
        return;
    }
    backend->usr = usr;
}

void *hs_common_virtio_scmi_backend_get_usr(
        const hs_common_virtio_scmi_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}


void hs_common_virtio_scmi_shm_cfg_init(hs_common_virtio_scmi_shm_cfg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_scmi_caps_init(hs_common_virtio_scmi_caps_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_scmi_p2a_msg_init(hs_common_virtio_scmi_p2a_msg_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_scmi_p2a_entry_init(hs_common_virtio_scmi_p2a_entry_t *obj)
{
    if(obj == NULL) { return; }
    memset(obj, 0, sizeof(*obj));
}

void hs_common_virtio_scmi_shm_cfg_set(hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t shmid, uint64_t base, uint64_t size)
{
    if(obj == NULL) { return; }
    obj->shmid = shmid; obj->reserved = 0u; obj->base = base; obj->size = size;
}
void hs_common_virtio_scmi_shm_cfg_get(const hs_common_virtio_scmi_shm_cfg_t *obj,
        uint32_t *shmid, uint64_t *base, uint64_t *size)
{
    if(shmid != NULL) { *shmid = obj != NULL ? obj->shmid : 0u; }
    if(base != NULL) { *base = obj != NULL ? obj->base : 0u; }
    if(size != NULL) { *size = obj != NULL ? obj->size : 0u; }
}

void hs_common_virtio_scmi_caps_set_features(hs_common_virtio_scmi_caps_t *obj,
        bool p2a_channels, bool shared_memory)
{
    if(obj == NULL) { return; }
    obj->p2a_channels = p2a_channels ? 1u : 0u;
    obj->shared_memory = shared_memory ? 1u : 0u;
    obj->reserved = 0u;
}
void hs_common_virtio_scmi_caps_get_features(const hs_common_virtio_scmi_caps_t *obj,
        bool *p2a_channels, bool *shared_memory)
{
    if(p2a_channels != NULL) { *p2a_channels = obj != NULL && obj->p2a_channels != 0; }
    if(shared_memory != NULL) { *shared_memory = obj != NULL && obj->shared_memory != 0; }
}
void hs_common_virtio_scmi_caps_set_shm(hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t *shm, uint32_t shm_count)
{
    if(obj == NULL) { return; }
    memset(obj->shm, 0, sizeof(obj->shm));
    if(shm_count > HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS) { shm_count = HS_COMMON_VIRTIO_SCMI_MAX_SHM_REGIONS; }
    if(shm == NULL) { shm_count = 0u; }
    else if(shm_count > 0u) { memcpy(obj->shm, shm, shm_count * sizeof(obj->shm[0])); }
    obj->shm_count = shm_count;
}
void hs_common_virtio_scmi_caps_get_shm(const hs_common_virtio_scmi_caps_t *obj,
        const hs_common_virtio_scmi_shm_cfg_t **shm, uint32_t *shm_count)
{
    if(shm != NULL) { *shm = obj != NULL ? obj->shm : NULL; }
    if(shm_count != NULL) { *shm_count = obj != NULL ? obj->shm_count : 0u; }
}

void hs_common_virtio_scmi_p2a_msg_set_header(hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t kind, uint32_t hdr)
{
    if(obj == NULL) { return; }
    obj->kind = kind;
    memset(obj->reserved, 0, sizeof(obj->reserved));
    obj->hdr = hdr;
}
void hs_common_virtio_scmi_p2a_msg_get_header(const hs_common_virtio_scmi_p2a_msg_t *obj,
        uint8_t *kind, uint32_t *hdr)
{
    if(kind != NULL) { *kind = obj != NULL ? obj->kind : 0u; }
    if(hdr != NULL) { *hdr = obj != NULL ? obj->hdr : 0u; }
}
void hs_common_virtio_scmi_p2a_msg_set_payload(hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t *payload, uint32_t payload_len)
{
    if(obj == NULL) { return; }
    obj->payload = payload;
    obj->payload_len = payload != NULL ? payload_len : 0u;
}
void hs_common_virtio_scmi_p2a_msg_get_payload(const hs_common_virtio_scmi_p2a_msg_t *obj,
        const uint8_t **payload, uint32_t *payload_len)
{
    if(payload != NULL) { *payload = obj != NULL ? obj->payload : NULL; }
    if(payload_len != NULL) { *payload_len = obj != NULL ? obj->payload_len : 0u; }
}

void hs_common_virtio_scmi_p2a_entry_set_header(hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t kind, uint32_t hdr, uint32_t payload_len)
{
    if(obj == NULL) { return; }
    if(payload_len > HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE) { payload_len = HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE; }
    obj->kind = kind;
    memset(obj->reserved, 0, sizeof(obj->reserved));
    obj->hdr = hdr;
    obj->payload_len = payload_len;
}
void hs_common_virtio_scmi_p2a_entry_get_header(const hs_common_virtio_scmi_p2a_entry_t *obj,
        uint8_t *kind, uint32_t *hdr, uint32_t *payload_len)
{
    if(kind != NULL) { *kind = obj != NULL ? obj->kind : 0u; }
    if(hdr != NULL) { *hdr = obj != NULL ? obj->hdr : 0u; }
    if(payload_len != NULL) { *payload_len = obj != NULL ? obj->payload_len : 0u; }
}
void hs_common_virtio_scmi_p2a_entry_set_payload(hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t *payload, uint32_t payload_len)
{
    if(obj == NULL) { return; }
    if(payload_len > HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE) { payload_len = HS_COMMON_VIRTIO_SCMI_MAX_MSG_SIZE; }
    memset(obj->payload, 0, sizeof(obj->payload));
    if(payload != NULL && payload_len > 0u) { memcpy(obj->payload, payload, payload_len); }
    obj->payload_len = payload != NULL ? payload_len : 0u;
}
void hs_common_virtio_scmi_p2a_entry_get_payload(const hs_common_virtio_scmi_p2a_entry_t *obj,
        const uint8_t **payload, uint32_t *payload_len)
{
    if(payload != NULL) { *payload = obj != NULL ? obj->payload : NULL; }
    if(payload_len != NULL) { *payload_len = obj != NULL ? obj->payload_len : 0u; }
}

void hs_common_virtio_scmi_backend_set_caps(hs_common_virtio_scmi_backend_t *backend,
        uint32_t cmdq_size, uint32_t eventq_size,
        const hs_common_virtio_scmi_caps_t *caps,
        int (*get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps))
{
    if(backend == NULL) { return; }
    backend->cmdq_size = cmdq_size;
    backend->eventq_size = eventq_size;
    if(caps != NULL) { backend->caps = *caps; } else { hs_common_virtio_scmi_caps_init(&backend->caps); }
    backend->get_caps = get_caps;
}
void hs_common_virtio_scmi_backend_get_caps(const hs_common_virtio_scmi_backend_t *backend,
        uint32_t *cmdq_size, uint32_t *eventq_size,
        hs_common_virtio_scmi_caps_t *caps,
        int (**get_caps)(hs_common_virtio_scmi_t *dev, hs_common_virtio_scmi_caps_t *caps))
{
    if(cmdq_size != NULL) { *cmdq_size = backend != NULL ? backend->cmdq_size : 0u; }
    if(eventq_size != NULL) { *eventq_size = backend != NULL ? backend->eventq_size : 0u; }
    if(caps != NULL) {
        if(backend != NULL) { *caps = backend->caps; } else { hs_common_virtio_scmi_caps_init(caps); }
    }
    if(get_caps != NULL) { *get_caps = backend != NULL ? backend->get_caps : NULL; }
}
void hs_common_virtio_scmi_backend_set_command_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (*poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->command = command;
    backend->poll_completions = poll_completions;
}
void hs_common_virtio_scmi_backend_get_command_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**command)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx, uint32_t in_hdr, const uint8_t *in_params, uint32_t in_len, bool p2a_enabled, uint32_t *out_hdr, uint32_t *out_hdr_valid, int32_t *out_status, uint8_t *out_payload, uint32_t out_cap, uint32_t *out_len, uint32_t *wants_delayed, uint32_t *wants_notification),
        int (**poll_completions)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_scmi_t *poll_ctx, uint32_t max))
{
    if(command != NULL) { *command = backend != NULL ? backend->command : NULL; }
    if(poll_completions != NULL) { *poll_completions = backend != NULL ? backend->poll_completions : NULL; }
}
void hs_common_virtio_scmi_backend_set_event_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        int (*poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max))
{
    if(backend == NULL) { return; }
    backend->poll_events = poll_events;
}
void hs_common_virtio_scmi_backend_get_event_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        int (**poll_events)(hs_common_virtio_scmi_t *dev, void (*cb)(hs_common_virtio_scmi_t *dev, const hs_common_virtio_scmi_p2a_msg_t *m), hs_common_virtio_scmi_t *poll_ctx, uint32_t max))
{
    if(poll_events != NULL) { *poll_events = backend != NULL ? backend->poll_events : NULL; }
}
void hs_common_virtio_scmi_backend_set_lifecycle_callbacks(
        hs_common_virtio_scmi_backend_t *backend,
        void (*cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_scmi_t *dev))
{
    if(backend == NULL) { return; }
    backend->cancel = cancel;
    backend->reset = reset;
}
void hs_common_virtio_scmi_backend_get_lifecycle_callbacks(
        const hs_common_virtio_scmi_backend_t *backend,
        void (**cancel)(hs_common_virtio_scmi_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_scmi_t *dev))
{
    if(cancel != NULL) { *cancel = backend != NULL ? backend->cancel : NULL; }
    if(reset != NULL) { *reset = backend != NULL ? backend->reset : NULL; }
}
