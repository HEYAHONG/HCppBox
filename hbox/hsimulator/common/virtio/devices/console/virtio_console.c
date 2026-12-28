/***************************************************************
 * Name:      virtio_console.c
 * Purpose:   实现virtio-console设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_console_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_console_ops_init_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_console_t *self = (hs_common_virtio_console_t *)dev;
    if(self == NULL || self->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->backend_copy = *self->backend;
    self->backend = &self->backend_copy;
    self->params = self->backend_copy.params;
    hs_common_virtio_console_params_t *p = &self->params;
    if((p->features & (uint16_t)~0x7u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->features_requested = p->features;
    if(p->max_nr_ports < 1u ||
       p->max_nr_ports > HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((2u + 2u * p->max_nr_ports) > HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((p->features & (1u << HS_COMMON_VIRTIO_CONSOLE_F_SIZE)) != 0 &&
       !p->cols_rows_valid)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(p->ports == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->max_nr_ports = p->max_nr_ports;
    self->cols = p->cols;
    self->rows = p->rows;
    for(uint32_t i = 0; i < self->max_nr_ports; i++)
    {
        const hs_common_virtio_console_port_cfg_t *cfg = &p->ports[i];
        if(cfg->name_len > HS_COMMON_VIRTIO_CONSOLE_MAX_NAME ||
           (cfg->name_len > 0 && cfg->name == NULL))
        {
            return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
        }
        hs_common_virtio_console_port_t *port = &self->ports[i];
        memset(port, 0, sizeof(*port));
        if(cfg->name_len > 0)
        {
            memcpy(port->name, cfg->name, cfg->name_len);
            memcpy(port->initial_name, cfg->name, cfg->name_len);
        }
        port->name_len = cfg->name_len;
        port->initial_name_len = cfg->name_len;
        port->exists = i == 0 ? 1u : (cfg->exists ? 1u : 0u);
        port->initial_exists = port->exists;
        port->is_console = cfg->is_console ? 1u : 0u;
        port->initial_is_console = port->is_console;
        port->host_open = cfg->host_open ? 1u : 0u;
        port->cols = cfg->cols;
        port->rows = cfg->rows;
    }
    if(self->max_nr_ports > 0)
    {
        if(p->cols_rows_valid)
        {
            self->ports[0].cols = p->cols;
            self->ports[0].rows = p->rows;
        }
        else
        {
            self->cols = self->ports[0].cols;
            self->rows = self->ports[0].rows;
        }
    }
    p->ports = NULL;
    self->backend_copy.params.ports = NULL;
    self->next_token = 0;
    self->next_generation = 0;
    self->driver_device_ready = 0;
    self->drain_for_suspend = 0;
    self->backend_failed = 0;
    self->suspend_failed = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_console_ops_deinit_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_console_t *self = (hs_common_virtio_console_t *)dev;
    if(self == NULL)
    {
        return;
    }
    for(uint32_t pid = 0; pid < HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS; pid++)
    {
        hs_common_virtio_console_port_t *p = &self->ports[pid];
        for(uint32_t off = 0; off < p->tx_count; off++)
        {
            uint32_t idx = (p->tx_head + off) % HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE;
            hs_common_virtio_console_tx_slot_t *s = &p->tx_slots[idx];
            if(s->token != 0 && self->backend_copy.port_tx_cancel != NULL)
            {
                self->backend_copy.port_tx_cancel(self, s->token, s);
            }
            s->token = 0;
            s->state = VIRTIO_CONSOLE_TX_SLOT_IDLE;
        }
    }
    if(self->backend_copy.stop != NULL)
    {
        self->backend_copy.stop(self);
    }
}

size_t hs_common_virtio_console_get_size(void)
{
    return sizeof(hs_common_virtio_console_t);
}

hs_common_virtio_error_t hs_common_virtio_console_init(hs_common_virtio_console_t *dev,
        const hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    uint32_t max_ports = backend->params.max_nr_ports;
    if(max_ports < 1u || max_ports > HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)
    {
        max_ports = HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS;
    }
    uint32_t qcount = 2u + 2u * max_ports;
    if(qcount > HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_CONSOLE;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 12u;
    ops->queue_count_max = qcount;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_console_get_features_cb;
    ops->validate_features = virtio_console_validate_features_cb;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_console_config_size_cb;
    ops->config_read = virtio_console_config_read_cb;
    ops->config_write = virtio_console_config_write_cb;
    ops->queue_size_max_get = virtio_console_queue_size_max_get_cb;
    ops->queue_role_get = virtio_console_queue_role_get_cb;
    ops->queue_notify = virtio_console_queue_notify_cb;
    ops->queue_reset = virtio_console_queue_reset_cb;
    ops->suspend_ready = virtio_console_suspend_ready_cb;
    ops->reset = virtio_console_reset_cb;
    ops->loop = virtio_console_loop_cb;
    ops->init = virtio_console_ops_init_cb;
    ops->deinit = virtio_console_ops_deinit_cb;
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

void hs_common_virtio_console_deinit(hs_common_virtio_console_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_console_loop(hs_common_virtio_console_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

/* public struct helpers */
void hs_common_virtio_console_port_cfg_init(hs_common_virtio_console_port_cfg_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_virtio_console_port_cfg_set_size(hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t cols, uint16_t rows)
{
    if(cfg == NULL) return;
    cfg->cols = cols;
    cfg->rows = rows;
}

void hs_common_virtio_console_port_cfg_get_size(const hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t *cols, uint16_t *rows)
{
    if(cols != NULL) *cols = cfg != NULL ? cfg->cols : 0;
    if(rows != NULL) *rows = cfg != NULL ? cfg->rows : 0;
}

void hs_common_virtio_console_port_cfg_set_name(hs_common_virtio_console_port_cfg_t *cfg,
        const char *name, uint8_t name_len)
{
    if(cfg == NULL) return;
    if(name == NULL || name_len > HS_COMMON_VIRTIO_CONSOLE_MAX_NAME)
    {
        cfg->name = NULL;
        cfg->name_len = 0;
        return;
    }
    cfg->name = name;
    cfg->name_len = name_len;
}

void hs_common_virtio_console_port_cfg_get_name(const hs_common_virtio_console_port_cfg_t *cfg,
        const char **name, uint8_t *name_len)
{
    if(name != NULL) *name = cfg != NULL ? cfg->name : NULL;
    if(name_len != NULL) *name_len = cfg != NULL ? cfg->name_len : 0;
}

void hs_common_virtio_console_port_cfg_set_flags(hs_common_virtio_console_port_cfg_t *cfg,
        bool is_console, bool exists, bool host_open)
{
    if(cfg == NULL) return;
    cfg->is_console = is_console ? 1u : 0u;
    cfg->exists = exists ? 1u : 0u;
    cfg->host_open = host_open ? 1u : 0u;
}

void hs_common_virtio_console_port_cfg_get_flags(const hs_common_virtio_console_port_cfg_t *cfg,
        bool *is_console, bool *exists, bool *host_open)
{
    if(is_console != NULL) *is_console = cfg != NULL ? (cfg->is_console != 0) : false;
    if(exists != NULL) *exists = cfg != NULL ? (cfg->exists != 0) : false;
    if(host_open != NULL) *host_open = cfg != NULL ? (cfg->host_open != 0) : false;
}

void hs_common_virtio_console_params_init(hs_common_virtio_console_params_t *params)
{
    if(params == NULL) return;
    memset(params, 0, sizeof(*params));
    params->cols = 80;
    params->rows = 24;
    params->max_nr_ports = 1;
    params->cols_rows_valid = 1;
    params->ports = NULL;
}

void hs_common_virtio_console_params_set_features(hs_common_virtio_console_params_t *params,
        uint16_t features)
{
    if(params == NULL) return;
    params->features = features;
}

void hs_common_virtio_console_params_get_features(const hs_common_virtio_console_params_t *params,
        uint16_t *features)
{
    if(features != NULL) *features = params != NULL ? params->features : 0;
}

void hs_common_virtio_console_params_set_size(hs_common_virtio_console_params_t *params,
        uint16_t cols, uint16_t rows)
{
    if(params == NULL) return;
    params->cols = cols;
    params->rows = rows;
    params->cols_rows_valid = 1;
}

void hs_common_virtio_console_params_get_size(const hs_common_virtio_console_params_t *params,
        uint16_t *cols, uint16_t *rows, bool *cols_rows_valid)
{
    if(cols != NULL) *cols = params != NULL ? params->cols : 0;
    if(rows != NULL) *rows = params != NULL ? params->rows : 0;
    if(cols_rows_valid != NULL) *cols_rows_valid =
            params != NULL ? (params->cols_rows_valid != 0) : false;
}

void hs_common_virtio_console_params_set_ports(hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t *ports, uint32_t max_nr_ports)
{
    if(params == NULL) return;
    if(ports == NULL)
    {
        params->ports = NULL;
        params->max_nr_ports = 0;
        return;
    }
    params->ports = ports;
    params->max_nr_ports = max_nr_ports;
}

void hs_common_virtio_console_params_get_ports(const hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t **ports, uint32_t *max_nr_ports)
{
    if(ports != NULL) *ports = params != NULL ? params->ports : NULL;
    if(max_nr_ports != NULL) *max_nr_ports = params != NULL ? params->max_nr_ports : 0;
}

void hs_common_virtio_console_backend_init(hs_common_virtio_console_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
    hs_common_virtio_console_params_init(&backend->params);
}

void hs_common_virtio_console_backend_set_usr(hs_common_virtio_console_backend_t *backend,
        void *usr)
{
    if(backend == NULL) return;
    backend->usr = usr;
}

void *hs_common_virtio_console_backend_get_usr(const hs_common_virtio_console_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_console_backend_set_params(hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_params_t *params)
{
    if(backend == NULL) return;
    if(params != NULL) backend->params = *params;
    else hs_common_virtio_console_params_init(&backend->params);
}

void hs_common_virtio_console_backend_get_params(const hs_common_virtio_console_backend_t *backend,
        hs_common_virtio_console_params_t *params)
{
    if(params == NULL) return;
    if(backend != NULL) *params = backend->params;
    else hs_common_virtio_console_params_init(params);
}

void hs_common_virtio_console_backend_set_event_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (*port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (*port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (*port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id))
{
    if(backend == NULL) return;
    backend->emerg_write = emerg_write;
    backend->port_open = port_open;
    backend->port_ready = port_ready;
    backend->port_removed = port_removed;
}

void hs_common_virtio_console_backend_get_event_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (**port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (**port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (**port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id))
{
    if(emerg_write != NULL) *emerg_write = backend != NULL ? backend->emerg_write : NULL;
    if(port_open != NULL) *port_open = backend != NULL ? backend->port_open : NULL;
    if(port_ready != NULL) *port_ready = backend != NULL ? backend->port_ready : NULL;
    if(port_removed != NULL) *port_removed = backend != NULL ? backend->port_removed : NULL;
}

void hs_common_virtio_console_backend_set_tx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        size_t (*port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (*port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx))
{
    if(backend == NULL) return;
    backend->port_tx = port_tx;
    backend->port_tx_cancel = port_tx_cancel;
}

void hs_common_virtio_console_backend_get_tx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        size_t (**port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (**port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx))
{
    if(port_tx != NULL) *port_tx = backend != NULL ? backend->port_tx : NULL;
    if(port_tx_cancel != NULL) *port_tx_cancel =
            backend != NULL ? backend->port_tx_cancel : NULL;
}

void hs_common_virtio_console_backend_set_rx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (*rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed))
{
    if(backend == NULL) return;
    backend->rx_poll = rx_poll;
    backend->rx_consume = rx_consume;
}

void hs_common_virtio_console_backend_get_rx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (**rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed))
{
    if(rx_poll != NULL) *rx_poll = backend != NULL ? backend->rx_poll : NULL;
    if(rx_consume != NULL) *rx_consume = backend != NULL ? backend->rx_consume : NULL;
}

void hs_common_virtio_console_backend_set_lifecycle_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_console_t *dev),
        void (*stop)(hs_common_virtio_console_t *dev))
{
    if(backend == NULL) return;
    backend->queue_reset = queue_reset;
    backend->reset = reset;
    backend->stop = stop;
}

void hs_common_virtio_console_backend_get_lifecycle_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_console_t *dev),
        void (**stop)(hs_common_virtio_console_t *dev))
{
    if(queue_reset != NULL) *queue_reset = backend != NULL ? backend->queue_reset : NULL;
    if(reset != NULL) *reset = backend != NULL ? backend->reset : NULL;
    if(stop != NULL) *stop = backend != NULL ? backend->stop : NULL;
}

void hs_common_virtio_console_runtime_init(hs_common_virtio_console_runtime_t *runtime)
{
    if(runtime == NULL) return;
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_console_runtime_set_io(hs_common_virtio_console_runtime_t *runtime,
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

void hs_common_virtio_console_runtime_set_transport_version(
        hs_common_virtio_console_runtime_t *runtime, uint32_t version)
{
    if(runtime == NULL) return;
    runtime->transport_version = version;
}

void hs_common_virtio_console_runtime_get_io(const hs_common_virtio_console_runtime_t *runtime,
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

uint32_t hs_common_virtio_console_runtime_get_transport_version(
        const hs_common_virtio_console_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0;
}
