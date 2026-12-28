/***************************************************************
 * Name:      virtio_input.c
 * Purpose:   实现virtio-input设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_input_internal.h"
#include <string.h>

static bool hs_common_virtio_input_cfg_select_valid(uint8_t select)
{
    switch(select)
    {
    case HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME:
    case HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL:
    case HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS:
    case HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS:
    case HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS:
    case HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO:
        return true;
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_input_ops_init_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL || self->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->backend_copy = *self->backend;
    self->backend = &self->backend_copy;
    self->params = self->backend_copy.params;
    hs_common_virtio_input_params_t *p = &self->params;
    if(p->entry_count > HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES ||
       (p->entry_count > 0 && p->entries == NULL))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    for(uint32_t i = 0; i < p->entry_count; i++)
    {
        const hs_common_virtio_input_cfg_entry_t *e = &p->entries[i];
        if(!hs_common_virtio_input_cfg_select_valid(e->select))
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        switch(e->select)
        {
        case HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME:
        case HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL:
            if(e->subsel != 0 || e->size > 128u)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            break;
        case HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS:
            if(e->subsel != 0 || e->size != 8u)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            break;
        case HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS:
            if(e->subsel != 0 || e->size > 128u)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            break;
        case HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS:
            if(e->size > 128u)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            break;
        case HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO:
            if(e->size != 20u)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
            break;
        default:
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        for(uint32_t j = 0; j < i; j++)
        {
            if(self->cfg_entries[j].select == e->select &&
               self->cfg_entries[j].subsel == e->subsel)
            {
                return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
            }
        }
        memset(&self->cfg_entries[i], 0, sizeof(self->cfg_entries[i]));
        self->cfg_entries[i].select = e->select;
        self->cfg_entries[i].subsel = e->subsel;
        self->cfg_entries[i].size = e->size;
        if(e->size > 0)
        {
            memcpy(self->cfg_entries[i].data, e->data, e->size);
        }
    }
    self->cfg_entry_count = p->entry_count;
    p->entries = NULL;
    self->backend_copy.params.entries = NULL;
    self->cfg_select = HS_COMMON_VIRTIO_INPUT_CFG_UNSET;
    self->cfg_subsel = 0;
    self->seq_count = 0;
    self->seq_open_count = 0;
    self->dropped_count = 0;
    self->evt_count = 0;
    self->active_cached = 0;
    self->drain_for_suspend = 0;
    self->suspend_failed = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_input_ops_deinit_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_input_t *self = (hs_common_virtio_input_t *)dev;
    if(self == NULL)
    {
        return;
    }
    if(self->backend_copy.stop != NULL)
    {
        self->backend_copy.stop(self);
    }
    else if(self->backend_copy.reset != NULL)
    {
        self->backend_copy.reset(self);
    }
}

size_t hs_common_virtio_input_get_size(void)
{
    return sizeof(hs_common_virtio_input_t);
}

hs_common_virtio_error_t hs_common_virtio_input_init(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_INPUT;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE;
    ops->queue_count_max = 2u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_input_get_features_cb;
    ops->validate_features = virtio_input_validate_features_cb;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_input_config_size_cb;
    ops->config_read = virtio_input_config_read_cb;
    ops->config_write = virtio_input_config_write_cb;
    ops->queue_size_max_get = virtio_input_queue_size_max_get_cb;
    ops->queue_role_get = virtio_input_queue_role_get_cb;
    ops->queue_notify = virtio_input_queue_notify_cb;
    ops->queue_reset = virtio_input_queue_reset_cb;
    ops->suspend_ready = virtio_input_suspend_ready_cb;
    ops->reset = virtio_input_reset_cb;
    ops->loop = virtio_input_loop_cb;
    ops->init = virtio_input_ops_init_cb;
    ops->deinit = virtio_input_ops_deinit_cb;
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

void hs_common_virtio_input_deinit(hs_common_virtio_input_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_input_loop(hs_common_virtio_input_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

/* public struct helpers */
void hs_common_virtio_input_event_init(hs_common_virtio_input_event_t *ev)
{
    if(ev == NULL) return;
    memset(ev, 0, sizeof(*ev));
}

void hs_common_virtio_input_event_set_type_code(hs_common_virtio_input_event_t *ev,
        uint16_t type, uint16_t code)
{
    if(ev == NULL) return;
    ev->type = type;
    ev->code = code;
}

void hs_common_virtio_input_event_get_type_code(const hs_common_virtio_input_event_t *ev,
        uint16_t *type, uint16_t *code)
{
    if(type != NULL) *type = ev != NULL ? ev->type : 0;
    if(code != NULL) *code = ev != NULL ? ev->code : 0;
}

void hs_common_virtio_input_event_set_value(hs_common_virtio_input_event_t *ev,
        uint32_t value)
{
    if(ev == NULL) return;
    ev->value = value;
}

uint32_t hs_common_virtio_input_event_get_value(const hs_common_virtio_input_event_t *ev)
{
    return ev != NULL ? ev->value : 0;
}

void hs_common_virtio_input_cfg_entry_init(hs_common_virtio_input_cfg_entry_t *entry)
{
    if(entry == NULL) return;
    memset(entry, 0, sizeof(*entry));
}

void hs_common_virtio_input_cfg_entry_set_key(hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t select, uint8_t subsel)
{
    if(entry == NULL) return;
    entry->select = select;
    entry->subsel = subsel;
}

void hs_common_virtio_input_cfg_entry_get_key(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t *select, uint8_t *subsel)
{
    if(select != NULL) *select = entry != NULL ? entry->select : 0;
    if(subsel != NULL) *subsel = entry != NULL ? entry->subsel : 0;
}

void hs_common_virtio_input_cfg_entry_set_data(hs_common_virtio_input_cfg_entry_t *entry,
        const uint8_t *data, uint8_t size)
{
    if(entry == NULL) return;
    memset(entry->data, 0, sizeof(entry->data));
    if(data == NULL || size == 0)
    {
        entry->size = 0;
        return;
    }
    if(size > sizeof(entry->data)) size = (uint8_t)sizeof(entry->data);
    memcpy(entry->data, data, size);
    entry->size = size;
}

void hs_common_virtio_input_cfg_entry_get_data(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t data[128], uint8_t *size)
{
    uint8_t n = entry != NULL ? entry->size : 0;
    if(n > 128u) n = 128u;
    if(data != NULL)
    {
        memset(data, 0, 128u);
        if(entry != NULL) memcpy(data, entry->data, n);
    }
    if(size != NULL) *size = n;
}

void hs_common_virtio_input_params_init(hs_common_virtio_input_params_t *params)
{
    if(params == NULL) return;
    memset(params, 0, sizeof(*params));
}

void hs_common_virtio_input_params_set_entries(hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t *entries, uint32_t entry_count)
{
    if(params == NULL) return;
    if(entries == NULL)
    {
        params->entries = NULL;
        params->entry_count = 0;
        return;
    }
    params->entries = entries;
    params->entry_count = entry_count;
}

void hs_common_virtio_input_params_get_entries(const hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t **entries, uint32_t *entry_count)
{
    if(entries != NULL) *entries = params != NULL ? params->entries : NULL;
    if(entry_count != NULL) *entry_count = params != NULL ? params->entry_count : 0;
}

void hs_common_virtio_input_backend_init(hs_common_virtio_input_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
    hs_common_virtio_input_params_init(&backend->params);
}

void hs_common_virtio_input_backend_set_usr(hs_common_virtio_input_backend_t *backend,
        void *usr)
{
    if(backend == NULL) return;
    backend->usr = usr;
}

void *hs_common_virtio_input_backend_get_usr(const hs_common_virtio_input_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_input_backend_set_params(hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_params_t *params)
{
    if(backend == NULL) return;
    if(params != NULL) backend->params = *params;
    else hs_common_virtio_input_params_init(&backend->params);
}

void hs_common_virtio_input_backend_get_params(const hs_common_virtio_input_backend_t *backend,
        hs_common_virtio_input_params_t *params)
{
    if(params == NULL) return;
    if(backend != NULL) *params = backend->params;
    else hs_common_virtio_input_params_init(params);
}

void hs_common_virtio_input_backend_set_event_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (*events_dropped)(hs_common_virtio_input_t *dev, uint32_t count))
{
    if(backend == NULL) return;
    backend->status = status;
    backend->events_dropped = events_dropped;
}

void hs_common_virtio_input_backend_get_event_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (**events_dropped)(hs_common_virtio_input_t *dev, uint32_t count))
{
    if(status != NULL) *status = backend != NULL ? backend->status : NULL;
    if(events_dropped != NULL) *events_dropped = backend != NULL ? backend->events_dropped : NULL;
}

void hs_common_virtio_input_backend_set_active_callback(
        hs_common_virtio_input_backend_t *backend,
        void (*active)(hs_common_virtio_input_t *dev, bool active))
{
    if(backend == NULL) return;
    backend->active = active;
}

void hs_common_virtio_input_backend_get_active_callback(
        const hs_common_virtio_input_backend_t *backend,
        void (**active)(hs_common_virtio_input_t *dev, bool active))
{
    if(active != NULL) *active = backend != NULL ? backend->active : NULL;
}

void hs_common_virtio_input_backend_set_lifecycle_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_input_t *dev),
        void (*stop)(hs_common_virtio_input_t *dev))
{
    if(backend == NULL) return;
    backend->queue_reset = queue_reset;
    backend->reset = reset;
    backend->stop = stop;
}

void hs_common_virtio_input_backend_get_lifecycle_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_input_t *dev),
        void (**stop)(hs_common_virtio_input_t *dev))
{
    if(queue_reset != NULL) *queue_reset = backend != NULL ? backend->queue_reset : NULL;
    if(reset != NULL) *reset = backend != NULL ? backend->reset : NULL;
    if(stop != NULL) *stop = backend != NULL ? backend->stop : NULL;
}

void hs_common_virtio_input_runtime_init(hs_common_virtio_input_runtime_t *runtime)
{
    if(runtime == NULL) return;
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_input_runtime_set_io(hs_common_virtio_input_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr)
{
    if(runtime == NULL) return;
    if(mem != NULL) runtime->mem = *mem;
    else hs_common_virtio_guest_mem_init(&runtime->mem);
    if(lock != NULL) runtime->lock = *lock;
    else hs_common_virtio_lock_init(&runtime->lock);
    runtime->irq = irq;
    runtime->irq_usr = irq_usr;
}

void hs_common_virtio_input_runtime_set_transport_version(
        hs_common_virtio_input_runtime_t *runtime, uint32_t version)
{
    if(runtime == NULL) return;
    runtime->transport_version = version;
}

void hs_common_virtio_input_runtime_get_io(const hs_common_virtio_input_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr)
{
    if(mem != NULL)
    {
        if(runtime != NULL) *mem = runtime->mem;
        else hs_common_virtio_guest_mem_init(mem);
    }
    if(lock != NULL)
    {
        if(runtime != NULL) *lock = runtime->lock;
        else hs_common_virtio_lock_init(lock);
    }
    if(irq != NULL) *irq = runtime != NULL ? runtime->irq : NULL;
    if(irq_usr != NULL) *irq_usr = runtime != NULL ? runtime->irq_usr : NULL;
}

uint32_t hs_common_virtio_input_runtime_get_transport_version(
        const hs_common_virtio_input_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0;
}
