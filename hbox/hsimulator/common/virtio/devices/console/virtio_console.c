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
