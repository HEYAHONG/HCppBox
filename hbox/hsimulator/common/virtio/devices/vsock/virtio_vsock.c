/***************************************************************
 * Name:      virtio_vsock.c
 * Purpose:   实现virtio-vsock设备包装与初始化
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_vsock_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_vsock_ops_init_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL || self->backend == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->backend_copy = *self->backend;
    self->backend = &self->backend_copy;
    self->params = self->backend_copy.params;
    hs_common_virtio_vsock_params_t *p = &self->params;
    if(!virtio_vsock_cid_valid(p->guest_cid))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((p->features & ~0x7u) != 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t caps = self->backend_copy.caps;
    if((p->features & (1u << HS_COMMON_VIRTIO_VSOCK_F_STREAM)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_STREAM) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if((p->features & (1u << HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_SEQPACKET) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(p->max_conns > HS_COMMON_VIRTIO_VSOCK_MAX_CONNS)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    self->guest_cid = p->guest_cid;
    self->max_conns = p->max_conns == 0 ? HS_COMMON_VIRTIO_VSOCK_MAX_CONNS : p->max_conns;
    self->buf_alloc = p->buf_alloc == 0 ? HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC : p->buf_alloc;
    self->next_token = 0;
    self->next_generation = 0;
    self->next_backend_id = 0;
    self->transport_reset_pending = 0;
    self->pending_cid_set_valid = 0;
    self->pending_transport_reset_valid = 0;
    self->pending_cid_set_value = 0;
    self->pending_transport_reset_cid = 0;
    self->drain_for_suspend = 0;
    self->suspend_failed = 0;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_vsock_ops_deinit_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_vsock_t *self = (hs_common_virtio_vsock_t *)dev;
    if(self == NULL)
    {
        return;
    }
    for(uint32_t off = 0; off < self->tx_count; off++)
    {
        uint32_t idx = (self->tx_head + off) % HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
        hs_common_virtio_vsock_tx_slot_t *s = &self->tx_pool[idx];
        if(s->token != 0 && self->backend_copy.cancel != NULL)
        {
            self->backend_copy.cancel(self, s->token, s);
        }
        s->token = 0;
    }
    if(self->backend_copy.stop != NULL)
    {
        self->backend_copy.stop(self);
    }
}

size_t hs_common_virtio_vsock_get_size(void)
{
    return sizeof(hs_common_virtio_vsock_t);
}

hs_common_virtio_error_t hs_common_virtio_vsock_init(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_VSOCK;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 8u;
    ops->queue_count_max = 3u;
    ops->queue_max_sizes = NULL;
    ops->get_features = virtio_vsock_get_features_cb;
    ops->validate_features = virtio_vsock_validate_features_cb;
    ops->features_commit = NULL;
    ops->config_size_get = virtio_vsock_config_size_cb;
    ops->config_read = virtio_vsock_config_read_cb;
    ops->config_write = virtio_vsock_config_write_cb;
    ops->queue_size_max_get = virtio_vsock_queue_size_max_get_cb;
    ops->queue_role_get = virtio_vsock_queue_role_get_cb;
    ops->queue_notify = virtio_vsock_queue_notify_cb;
    ops->queue_reset = virtio_vsock_queue_reset_cb;
    ops->suspend_ready = virtio_vsock_suspend_ready_cb;
    ops->reset = virtio_vsock_reset_cb;
    ops->loop = virtio_vsock_loop_cb;
    ops->init = virtio_vsock_ops_init_cb;
    ops->deinit = virtio_vsock_ops_deinit_cb;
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

void hs_common_virtio_vsock_deinit(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_vsock_loop(hs_common_virtio_vsock_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}

/* public struct helpers */
void hs_common_virtio_vsock_params_init(hs_common_virtio_vsock_params_t *params)
{
    if(params == NULL) return;
    memset(params, 0, sizeof(*params));
    params->guest_cid = 3u;
    params->max_conns = HS_COMMON_VIRTIO_VSOCK_MAX_CONNS;
    params->buf_alloc = HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC;
}

void hs_common_virtio_vsock_params_set_cid(hs_common_virtio_vsock_params_t *params,
        uint64_t guest_cid)
{
    if(params == NULL) return;
    params->guest_cid = guest_cid;
}

uint64_t hs_common_virtio_vsock_params_get_cid(
        const hs_common_virtio_vsock_params_t *params)
{
    return params != NULL ? params->guest_cid : 0;
}

void hs_common_virtio_vsock_params_set_features(hs_common_virtio_vsock_params_t *params,
        uint32_t features)
{
    if(params == NULL) return;
    params->features = features;
}

uint32_t hs_common_virtio_vsock_params_get_features(
        const hs_common_virtio_vsock_params_t *params)
{
    return params != NULL ? params->features : 0;
}

void hs_common_virtio_vsock_params_set_limits(hs_common_virtio_vsock_params_t *params,
        uint32_t max_conns, uint32_t buf_alloc)
{
    if(params == NULL) return;
    params->max_conns = max_conns;
    params->buf_alloc = buf_alloc;
}

void hs_common_virtio_vsock_params_get_limits(const hs_common_virtio_vsock_params_t *params,
        uint32_t *max_conns, uint32_t *buf_alloc)
{
    if(max_conns != NULL) *max_conns = params != NULL ? params->max_conns : 0;
    if(buf_alloc != NULL) *buf_alloc = params != NULL ? params->buf_alloc : 0;
}

void hs_common_virtio_vsock_connect_req_init(hs_common_virtio_vsock_connect_req_t *req)
{
    if(req == NULL) return;
    memset(req, 0, sizeof(*req));
}

void hs_common_virtio_vsock_connect_req_set_source(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t src_cid, uint32_t src_port)
{
    if(req == NULL) return;
    req->src_cid = src_cid;
    req->src_port = src_port;
}

void hs_common_virtio_vsock_connect_req_get_source(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *src_cid, uint32_t *src_port)
{
    if(src_cid != NULL) *src_cid = req != NULL ? req->src_cid : 0;
    if(src_port != NULL) *src_port = req != NULL ? req->src_port : 0;
}

void hs_common_virtio_vsock_connect_req_set_destination(
        hs_common_virtio_vsock_connect_req_t *req, uint64_t dst_cid, uint32_t dst_port)
{
    if(req == NULL) return;
    req->dst_cid = dst_cid;
    req->dst_port = dst_port;
}

void hs_common_virtio_vsock_connect_req_get_destination(
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t *dst_cid, uint32_t *dst_port)
{
    if(dst_cid != NULL) *dst_cid = req != NULL ? req->dst_cid : 0;
    if(dst_port != NULL) *dst_port = req != NULL ? req->dst_port : 0;
}

void hs_common_virtio_vsock_connect_req_set_type(hs_common_virtio_vsock_connect_req_t *req,
        uint16_t type)
{
    if(req == NULL) return;
    req->type = type;
}

uint16_t hs_common_virtio_vsock_connect_req_get_type(
        const hs_common_virtio_vsock_connect_req_t *req)
{
    return req != NULL ? req->type : 0;
}

void hs_common_virtio_vsock_completion_init(hs_common_virtio_vsock_completion_t *completion)
{
    if(completion == NULL) return;
    memset(completion, 0, sizeof(*completion));
}

void hs_common_virtio_vsock_completion_set_token(
        hs_common_virtio_vsock_completion_t *completion, uint64_t token, void *ctx)
{
    if(completion == NULL) return;
    completion->token = token;
    completion->ctx = ctx;
}

void hs_common_virtio_vsock_completion_get_token(
        const hs_common_virtio_vsock_completion_t *completion, uint64_t *token, void **ctx)
{
    if(token != NULL) *token = completion != NULL ? completion->token : 0;
    if(ctx != NULL) *ctx = completion != NULL ? completion->ctx : NULL;
}

void hs_common_virtio_vsock_completion_set_result(
        hs_common_virtio_vsock_completion_t *completion, uint32_t op, uint32_t status,
        uint32_t consumed)
{
    if(completion == NULL) return;
    completion->op = op;
    completion->status = status;
    completion->consumed = consumed;
}

void hs_common_virtio_vsock_completion_get_result(
        const hs_common_virtio_vsock_completion_t *completion, uint32_t *op, uint32_t *status,
        uint32_t *consumed)
{
    if(op != NULL) *op = completion != NULL ? completion->op : 0;
    if(status != NULL) *status = completion != NULL ? completion->status : 0;
    if(consumed != NULL) *consumed = completion != NULL ? completion->consumed : 0;
}

void hs_common_virtio_vsock_backend_init(hs_common_virtio_vsock_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
    hs_common_virtio_vsock_params_init(&backend->params);
}

void hs_common_virtio_vsock_backend_set_usr(hs_common_virtio_vsock_backend_t *backend,
        void *usr)
{
    if(backend == NULL) return;
    backend->usr = usr;
}

void *hs_common_virtio_vsock_backend_get_usr(const hs_common_virtio_vsock_backend_t *backend)
{
    return backend != NULL ? backend->usr : NULL;
}

void hs_common_virtio_vsock_backend_set_caps(hs_common_virtio_vsock_backend_t *backend,
        uint32_t caps)
{
    if(backend == NULL) return;
    backend->caps = caps;
}

uint32_t hs_common_virtio_vsock_backend_get_caps(
        const hs_common_virtio_vsock_backend_t *backend)
{
    return backend != NULL ? backend->caps : 0;
}

void hs_common_virtio_vsock_backend_set_params(hs_common_virtio_vsock_backend_t *backend,
        const hs_common_virtio_vsock_params_t *params)
{
    if(backend == NULL) return;
    if(params != NULL) backend->params = *params;
    else hs_common_virtio_vsock_params_init(&backend->params);
}

void hs_common_virtio_vsock_backend_get_params(const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_params_t *params)
{
    if(params == NULL) return;
    if(backend != NULL) *params = backend->params;
    else hs_common_virtio_vsock_params_init(params);
}

void hs_common_virtio_vsock_backend_set_connection_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (*request_connect)(hs_common_virtio_vsock_t *dev,
                const hs_common_virtio_vsock_connect_req_t *req,
                uint64_t token, void *ctx, uint32_t *backend_id),
        void (*connected)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (*shutdown)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t flags_mask),
        void (*peer_rst)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (*credit_changed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t peer_buf_alloc, uint32_t peer_fwd_cnt),
        void (*closed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id))
{
    if(backend == NULL) return;
    backend->request_connect = request_connect;
    backend->connected = connected;
    backend->shutdown = shutdown;
    backend->peer_rst = peer_rst;
    backend->credit_changed = credit_changed;
    backend->closed = closed;
}

void hs_common_virtio_vsock_backend_get_connection_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (**request_connect)(hs_common_virtio_vsock_t *dev,
                const hs_common_virtio_vsock_connect_req_t *req,
                uint64_t token, void *ctx, uint32_t *backend_id),
        void (**connected)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (**shutdown)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t flags_mask),
        void (**peer_rst)(hs_common_virtio_vsock_t *dev, uint32_t backend_id),
        void (**credit_changed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                uint32_t peer_buf_alloc, uint32_t peer_fwd_cnt),
        void (**closed)(hs_common_virtio_vsock_t *dev, uint32_t backend_id))
{
    if(request_connect != NULL) *request_connect =
            backend != NULL ? backend->request_connect : NULL;
    if(connected != NULL) *connected = backend != NULL ? backend->connected : NULL;
    if(shutdown != NULL) *shutdown = backend != NULL ? backend->shutdown : NULL;
    if(peer_rst != NULL) *peer_rst = backend != NULL ? backend->peer_rst : NULL;
    if(credit_changed != NULL) *credit_changed =
            backend != NULL ? backend->credit_changed : NULL;
    if(closed != NULL) *closed = backend != NULL ? backend->closed : NULL;
}

void hs_common_virtio_vsock_backend_set_tx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (*tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (*cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx))
{
    if(backend == NULL) return;
    backend->tx_data = tx_data;
    backend->cancel = cancel;
}

void hs_common_virtio_vsock_backend_get_tx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        hs_common_virtio_vsock_res_t (**tx_data)(hs_common_virtio_vsock_t *dev,
                uint32_t backend_id, const uint8_t *data, size_t len, uint32_t flags,
                uint64_t token, void *ctx, size_t *consumed),
        void (**cancel)(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx))
{
    if(tx_data != NULL) *tx_data = backend != NULL ? backend->tx_data : NULL;
    if(cancel != NULL) *cancel = backend != NULL ? backend->cancel : NULL;
}

void hs_common_virtio_vsock_backend_set_rx_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (*rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed))
{
    if(backend == NULL) return;
    backend->rx_poll = rx_poll;
    backend->rx_consume = rx_consume;
}

void hs_common_virtio_vsock_backend_get_rx_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                const uint8_t **data, size_t *len, uint32_t *flags),
        void (**rx_consume)(hs_common_virtio_vsock_t *dev, uint32_t backend_id,
                size_t consumed))
{
    if(rx_poll != NULL) *rx_poll = backend != NULL ? backend->rx_poll : NULL;
    if(rx_consume != NULL) *rx_consume = backend != NULL ? backend->rx_consume : NULL;
}

void hs_common_virtio_vsock_backend_set_completion_callback(
        hs_common_virtio_vsock_backend_t *backend,
        bool (*poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out))
{
    if(backend == NULL) return;
    backend->poll_completion = poll_completion;
}

void hs_common_virtio_vsock_backend_get_completion_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        bool (**poll_completion)(hs_common_virtio_vsock_t *dev,
                hs_common_virtio_vsock_completion_t *out))
{
    if(poll_completion != NULL) *poll_completion =
            backend != NULL ? backend->poll_completion : NULL;
}

void hs_common_virtio_vsock_backend_set_time_callback(
        hs_common_virtio_vsock_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_vsock_t *dev))
{
    if(backend == NULL) return;
    backend->time_us = time_us;
}

void hs_common_virtio_vsock_backend_get_time_callback(
        const hs_common_virtio_vsock_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_vsock_t *dev))
{
    if(time_us != NULL) *time_us = backend != NULL ? backend->time_us : NULL;
}

void hs_common_virtio_vsock_backend_set_lifecycle_callbacks(
        hs_common_virtio_vsock_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (*stop)(hs_common_virtio_vsock_t *dev),
        void (*reset)(hs_common_virtio_vsock_t *dev))
{
    if(backend == NULL) return;
    backend->queue_reset = queue_reset;
    backend->stop = stop;
    backend->reset = reset;
}

void hs_common_virtio_vsock_backend_get_lifecycle_callbacks(
        const hs_common_virtio_vsock_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_vsock_t *dev, uint16_t queue_index),
        void (**stop)(hs_common_virtio_vsock_t *dev),
        void (**reset)(hs_common_virtio_vsock_t *dev))
{
    if(queue_reset != NULL) *queue_reset = backend != NULL ? backend->queue_reset : NULL;
    if(stop != NULL) *stop = backend != NULL ? backend->stop : NULL;
    if(reset != NULL) *reset = backend != NULL ? backend->reset : NULL;
}

void hs_common_virtio_vsock_ctrl_out_init(hs_common_virtio_vsock_ctrl_out_t *ctrl)
{
    if(ctrl == NULL) return;
    memset(ctrl, 0, sizeof(*ctrl));
    ctrl->conn_slot = -1;
}

void hs_common_virtio_vsock_ctrl_out_set_address(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port)
{
    if(ctrl == NULL) return;
    ctrl->src_cid = src_cid;
    ctrl->dst_cid = dst_cid;
    ctrl->src_port = src_port;
    ctrl->dst_port = dst_port;
}

void hs_common_virtio_vsock_ctrl_out_get_address(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint64_t *src_cid, uint64_t *dst_cid, uint32_t *src_port, uint32_t *dst_port)
{
    if(src_cid != NULL) *src_cid = ctrl != NULL ? ctrl->src_cid : 0;
    if(dst_cid != NULL) *dst_cid = ctrl != NULL ? ctrl->dst_cid : 0;
    if(src_port != NULL) *src_port = ctrl != NULL ? ctrl->src_port : 0;
    if(dst_port != NULL) *dst_port = ctrl != NULL ? ctrl->dst_port : 0;
}

void hs_common_virtio_vsock_ctrl_out_set_packet(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t len, uint16_t type, uint16_t op, uint32_t flags)
{
    if(ctrl == NULL) return;
    ctrl->len = len;
    ctrl->type = type;
    ctrl->op = op;
    ctrl->flags = flags;
}

void hs_common_virtio_vsock_ctrl_out_get_packet(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        uint16_t *len, uint16_t *type, uint16_t *op, uint32_t *flags)
{
    if(len != NULL) *len = ctrl != NULL ? ctrl->len : 0;
    if(type != NULL) *type = ctrl != NULL ? ctrl->type : 0;
    if(op != NULL) *op = ctrl != NULL ? ctrl->op : 0;
    if(flags != NULL) *flags = ctrl != NULL ? ctrl->flags : 0;
}

void hs_common_virtio_vsock_ctrl_out_set_conn(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t conn_slot, uint32_t conn_generation)
{
    if(ctrl == NULL) return;
    ctrl->conn_slot = conn_slot;
    ctrl->conn_generation = conn_generation;
}

void hs_common_virtio_vsock_ctrl_out_get_conn(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        int32_t *conn_slot, uint32_t *conn_generation)
{
    if(conn_slot != NULL) *conn_slot = ctrl != NULL ? ctrl->conn_slot : 0;
    if(conn_generation != NULL) *conn_generation = ctrl != NULL ? ctrl->conn_generation : 0;
}

void hs_common_virtio_vsock_ctrl_out_set_flags(hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool use_conn, bool fill_credit, bool release_on_send)
{
    if(ctrl == NULL) return;
    ctrl->use_conn = use_conn ? 1u : 0u;
    ctrl->fill_credit = fill_credit ? 1u : 0u;
    ctrl->release_on_send = release_on_send ? 1u : 0u;
}

void hs_common_virtio_vsock_ctrl_out_get_flags(const hs_common_virtio_vsock_ctrl_out_t *ctrl,
        bool *use_conn, bool *fill_credit, bool *release_on_send)
{
    if(use_conn != NULL) *use_conn = ctrl != NULL ? (ctrl->use_conn != 0) : false;
    if(fill_credit != NULL) *fill_credit = ctrl != NULL ? (ctrl->fill_credit != 0) : false;
    if(release_on_send != NULL) *release_on_send =
            ctrl != NULL ? (ctrl->release_on_send != 0) : false;
}

void hs_common_virtio_vsock_runtime_init(hs_common_virtio_vsock_runtime_t *runtime)
{
    if(runtime == NULL) return;
    memset(runtime, 0, sizeof(*runtime));
    runtime->transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
}

void hs_common_virtio_vsock_runtime_set_io(hs_common_virtio_vsock_runtime_t *runtime,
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

void hs_common_virtio_vsock_runtime_set_transport_version(
        hs_common_virtio_vsock_runtime_t *runtime, uint32_t version)
{
    if(runtime == NULL) return;
    runtime->transport_version = version;
}

void hs_common_virtio_vsock_runtime_get_io(const hs_common_virtio_vsock_runtime_t *runtime,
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

uint32_t hs_common_virtio_vsock_runtime_get_transport_version(
        const hs_common_virtio_vsock_runtime_t *runtime)
{
    return runtime != NULL ? runtime->transport_version : 0;
}
