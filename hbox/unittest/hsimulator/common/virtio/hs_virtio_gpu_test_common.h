#ifndef __HS_VIRTIO_GPU_TEST_COMMON_H__
#define __HS_VIRTIO_GPU_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_GPU_TEST_REQ 0x10000u
#define HS_GPU_TEST_RESP 0x20000u
#define HS_GPU_TEST_DATA 0x30000u

typedef struct hs_gpu_test_mock
{
    uint32_t pending_next;
    int fail_status;
    uint32_t fail_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    int events_pending;
    uint32_t events_mask;
    uint32_t calls_display;
    uint32_t calls_edid;
    uint32_t calls_scanout;
    uint32_t calls_flush;
    uint32_t calls_cursor_update;
    uint32_t calls_cursor_move;
    uint32_t calls_create_2d;
    uint32_t calls_unref;
    uint32_t calls_attach;
    uint32_t calls_detach;
    uint32_t calls_write;
    uint32_t calls_read;
    uint32_t calls_create_blob;
    uint32_t calls_uuid;
    uint32_t calls_map_blob;
    uint32_t calls_unmap_blob;
    uint32_t calls_capset_info;
    uint32_t calls_read_capset;
    uint32_t calls_ctx_create;
    uint32_t calls_ctx_destroy;
    uint32_t calls_ctx_attach;
    uint32_t calls_ctx_detach;
    uint32_t calls_create_3d;
    uint32_t calls_transfer_3d;
    uint32_t calls_submit_3d;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll_completions;
    uint32_t calls_poll_events;
    uint32_t write_status;
    uint32_t read_status;
    uint32_t map_info_value;
    uint32_t edid_size;
    uint8_t edid_data[1024];
    uint8_t uuid_value[16];
    uint32_t capset_ids[8];
    uint32_t capset_vers[8];
    uint32_t capset_sizes[8];
    uint32_t last_scanout;
    uint32_t last_resource;
    uint32_t last_format;
    uint32_t last_to_host;
    uint64_t last_offset;
    uint64_t last_token;
    void *last_ctx;
    uint32_t last_write_off;
    uint32_t last_write_len;
    uint8_t last_write_data[256];
    uint32_t last_transfer_cmd_size;
    uint8_t last_transfer_cmd[64];
    uint32_t last_debug_name_valid;
    char last_debug_name[65];
    hs_common_virtio_gpu_scanout_cfg_t display_info[16];
} hs_gpu_test_mock_t;

static inline int hs_gpu_mock_ret(hs_gpu_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->fail_next)
    {
        m->fail_next--;
        return m->fail_status != 0 ? m->fail_status : (int)HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER;
    }
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_GPU_PENDING;
    }
    return 0;
}

static inline void hs_gpu_test_backend_defaults(hs_gpu_test_mock_t *m,
        hs_common_virtio_gpu_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->caps.virgl = 1;
    b->caps.edid = 1;
    b->caps.resource_uuid = 1;
    b->caps.resource_blob = 1;
    b->caps.context_init = 1;
    b->caps.blob_alignment_valid = 1;
    b->caps.has_host_visible_shm = 1;
    b->caps.num_scanouts = 2;
    b->caps.num_capsets = 1;
    b->caps.blob_alignment = 4096;
    b->caps.max_capset_size = 1024;
    b->caps.host_visible_shm_size = 1024 * 1024;
    b->queue_size = 16;
    b->max_resources = 0;
    b->max_backing_entries = 0;
    b->max_contexts = 0;
    m->map_info_value = 0xfffffff1u;
    m->edid_size = 16;
    for(uint32_t i = 0; i < 1024; i++)
    {
        m->edid_data[i] = (uint8_t)i;
    }
    for(uint32_t i = 0; i < 16; i++)
    {
        m->uuid_value[i] = (uint8_t)(0xa0 + i);
    }
    m->capset_ids[0] = VIRTIO_GPU_CAPSET_VIRGL;
    m->capset_vers[0] = 1;
    m->capset_sizes[0] = 64;
    for(uint32_t i = 0; i < 2; i++)
    {
        m->display_info[i].width = 640 + i;
        m->display_info[i].height = 480;
        m->display_info[i].enabled = 1;
    }
}

static inline int hs_gpu_mock_display(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t scanout_id, hs_common_virtio_gpu_scanout_cfg_t *info)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_display++;
    if(scanout_id < 16)
    {
        *info = m->display_info[scanout_id];
    }
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_edid(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t scanout_id, uint8_t edid[1024], uint32_t *size)
{
    (void)scanout_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_edid++;
    memset(edid, 0, 1024);
    memcpy(edid, m->edid_data, m->edid_size <= 1024 ? m->edid_size : 1024);
    *size = m->edid_size;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_scanout(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t scanout_id, const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t format, const uint32_t strides[4], const uint32_t offsets[4],
        uint64_t blob_size)
{
    (void)strides;
    (void)offsets;
    (void)blob_size;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_scanout++;
    m->last_scanout = scanout_id;
    m->last_resource = cfg->resource_id;
    m->last_format = format;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_flush(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, const hs_common_virtio_gpu_rect_t *rect)
{
    (void)rect;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_flush++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_cursor_update(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_gpu_cursor_pos_t *pos, uint32_t resource_id,
        uint32_t hot_x, uint32_t hot_y)
{
    (void)pos;
    (void)hot_x;
    (void)hot_y;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_cursor_update++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_cursor_move(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_gpu_cursor_pos_t *pos)
{
    (void)pos;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_cursor_move++;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_create_2d(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint32_t format, uint32_t width, uint32_t height)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_create_2d++;
    m->last_resource = resource_id;
    m->last_format = format;
    (void)width;
    (void)height;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_unref(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, int is_blob, int is_3d)
{
    (void)is_blob;
    (void)is_3d;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_unref++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_attach(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, const hs_common_virtio_gpu_mem_entry_t *entries,
        uint32_t nr_entries)
{
    (void)entries;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_attach++;
    m->last_resource = resource_id;
    (void)nr_entries;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_detach(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_detach++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_write(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint64_t offset, const uint8_t *data, uint32_t len)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_write++;
    m->last_write_off = (uint32_t)offset;
    m->last_write_len = len;
    if(len <= sizeof(m->last_write_data))
    {
        memcpy(m->last_write_data, data, len);
    }
    m->last_resource = resource_id;
    (void)token;
    (void)ctx;
    return (int)m->write_status;
}

static inline int hs_gpu_mock_read(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint64_t offset, uint8_t *data, uint32_t len)
{
    (void)token;
    (void)ctx;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_read++;
    m->last_resource = resource_id;
    for(uint32_t i = 0; i < len; i++)
    {
        data[i] = (uint8_t)(offset + i);
    }
    return (int)m->read_status;
}

static inline int hs_gpu_mock_create_blob(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint32_t blob_mem, uint32_t blob_flags,
        uint64_t blob_id, uint64_t size)
{
    (void)blob_mem;
    (void)blob_flags;
    (void)blob_id;
    (void)size;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_create_blob++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_uuid(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint8_t uuid[16])
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_uuid++;
    m->last_resource = resource_id;
    memcpy(uuid, m->uuid_value, 16);
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_map_blob(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, uint64_t offset, uint32_t *map_info)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_map_blob++;
    m->last_resource = resource_id;
    m->last_offset = offset;
    *map_info = m->map_info_value;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_unmap_blob(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_unmap_blob++;
    m->last_resource = resource_id;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_capset_info(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t index, uint32_t *capset_id, uint32_t *max_version,
        uint32_t *max_size)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_capset_info++;
    if(index < 8)
    {
        *capset_id = m->capset_ids[index];
        *max_version = m->capset_vers[index];
        *max_size = m->capset_sizes[index];
    }
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_read_capset(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t capset_id, uint32_t version, uint32_t offset, uint8_t *buf,
        uint32_t len, uint32_t *copied)
{
    (void)token;
    (void)ctx;
    (void)capset_id;
    (void)version;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_read_capset++;
    for(uint32_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)(offset + i);
    }
    *copied = len;
    return 0;
}

static inline int hs_gpu_mock_ctx_create(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t ctx_id, uint32_t context_init, const char *debug_name)
{
    (void)ctx_id;
    (void)context_init;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_ctx_create++;
    memset(m->last_debug_name, 0, sizeof(m->last_debug_name));
    if(debug_name != NULL)
    {
        strncpy(m->last_debug_name, debug_name, 64);
        m->last_debug_name_valid = 1;
    }
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_ctx_destroy(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t ctx_id)
{
    (void)ctx_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_ctx_destroy++;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_ctx_attach(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t ctx_id, uint32_t resource_id)
{
    (void)ctx_id;
    (void)resource_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_ctx_attach++;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_ctx_detach(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t ctx_id, uint32_t resource_id)
{
    (void)ctx_id;
    (void)resource_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_ctx_detach++;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_create_3d(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t resource_id, const hs_common_virtio_gpu_resource_create_3d_t *args)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_create_3d++;
    m->last_resource = resource_id;
    (void)args;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_transfer_3d(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_guest_mem_t *mem, uint32_t ctx_id,
        uint32_t resource_id, const hs_common_virtio_gpu_transfer_host_3d_t *args,
        int to_host)
{
    (void)mem;
    (void)ctx_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_transfer_3d++;
    m->last_resource = resource_id;
    m->last_to_host = (uint32_t)to_host;
    m->last_offset = args->offset;
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_submit_3d(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint32_t ctx_id, const uint8_t *cmd, uint32_t size)
{
    (void)ctx_id;
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_submit_3d++;
    m->last_transfer_cmd_size = size;
    if(size <= sizeof(m->last_transfer_cmd))
    {
        memcpy(m->last_transfer_cmd, cmd, size);
    }
    return hs_gpu_mock_ret(m, token, ctx);
}

static inline int hs_gpu_mock_poll_completions(hs_common_virtio_gpu_t *dev,
        void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t, void *, int), hs_common_virtio_gpu_t *poll_ctx, uint32_t max)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    (void)max;
    m->calls_poll_completions++;
    if(m->pending_valid && cb != NULL)
    {
        m->pending_valid = 0;
        cb(poll_ctx, m->pending_token, m->pending_ctx, m->completion_status);
        return 1;
    }
    return 0;
}

static inline int hs_gpu_mock_poll_events(hs_common_virtio_gpu_t *dev,
        void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t), hs_common_virtio_gpu_t *poll_ctx)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_poll_events++;
    if(m->events_pending && event_cb != NULL)
    {
        m->events_pending = 0;
        event_cb(poll_ctx, m->events_mask);
    }
    return 0;
}

static inline void hs_gpu_mock_cancel(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_gpu_mock_reset(hs_common_virtio_gpu_t *dev)
{
    hs_gpu_test_mock_t *m = (hs_gpu_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_gpu_test_ctx
{
    hs_common_virtio_gpu_t dev;
    hs_common_virtio_gpu_runtime_t rt;
    hs_common_virtio_gpu_backend_t backend;
    hs_gpu_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t q[2];
} hs_gpu_test_ctx_t;

static inline void hs_gpu_test_prepare(hs_gpu_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_gpu_test_backend_defaults(&c->mock, &c->backend);
    c->backend.get_display_info = hs_gpu_mock_display;
    c->backend.get_edid = hs_gpu_mock_edid;
    c->backend.set_scanout = hs_gpu_mock_scanout;
    c->backend.flush = hs_gpu_mock_flush;
    c->backend.cursor_update = hs_gpu_mock_cursor_update;
    c->backend.cursor_move = hs_gpu_mock_cursor_move;
    c->backend.resource_create_2d = hs_gpu_mock_create_2d;
    c->backend.resource_unref = hs_gpu_mock_unref;
    c->backend.resource_attach_backing = hs_gpu_mock_attach;
    c->backend.resource_detach_backing = hs_gpu_mock_detach;
    c->backend.resource_write = hs_gpu_mock_write;
    c->backend.resource_read = hs_gpu_mock_read;
    c->backend.resource_create_blob = hs_gpu_mock_create_blob;
    c->backend.resource_uuid = hs_gpu_mock_uuid;
    c->backend.map_blob = hs_gpu_mock_map_blob;
    c->backend.unmap_blob = hs_gpu_mock_unmap_blob;
    c->backend.get_capset_info = hs_gpu_mock_capset_info;
    c->backend.read_capset = hs_gpu_mock_read_capset;
    c->backend.ctx_create = hs_gpu_mock_ctx_create;
    c->backend.ctx_destroy = hs_gpu_mock_ctx_destroy;
    c->backend.ctx_attach_resource = hs_gpu_mock_ctx_attach;
    c->backend.ctx_detach_resource = hs_gpu_mock_ctx_detach;
    c->backend.resource_create_3d = hs_gpu_mock_create_3d;
    c->backend.transfer_3d = hs_gpu_mock_transfer_3d;
    c->backend.submit_3d = hs_gpu_mock_submit_3d;
    c->backend.poll_completions = hs_gpu_mock_poll_completions;
    c->backend.poll_events = hs_gpu_mock_poll_events;
    c->backend.cancel = hs_gpu_mock_cancel;
    c->backend.reset = hs_gpu_mock_reset;
}

static inline hs_common_virtio_error_t hs_gpu_test_init(hs_gpu_test_ctx_t *c,
        uint32_t version)
{
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, version);
    return hs_common_virtio_gpu_init(&c->dev, &c->backend, &c->rt);
}

static inline bool hs_gpu_test_start(hs_gpu_test_ctx_t *c, uint32_t version,
        std::initializer_list<uint32_t> bits)
{
    hs_gpu_test_prepare(c);
    if(hs_gpu_test_init(c, version) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    if(hs_vt_negotiate_modern(&c->dev.base, &guest) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_m5_q_init(&c->q[0], &c->dev.base, &c->env, 0, 16);
    hs_m5_q_init(&c->q[1], &c->dev.base, &c->env, 1, 16);
    return true;
}

static inline void hs_gpu_test_hdr(hs_gpu_test_ctx_t *c, uint32_t type,
        uint32_t flags, uint64_t fence, uint32_t ctx_id, uint8_t ring_idx)
{
    uint8_t *p = c->env.mem.buf + HS_GPU_TEST_REQ;
    memset(p, 0, 96);
    hs_m5_mem_wr32(&c->env, HS_GPU_TEST_REQ + 0, type);
    hs_m5_mem_wr32(&c->env, HS_GPU_TEST_REQ + 4, flags);
    hs_m5_mem_wr64(&c->env, HS_GPU_TEST_REQ + 8, fence);
    hs_m5_mem_wr32(&c->env, HS_GPU_TEST_REQ + 16, ctx_id);
    p[20] = ring_idx;
}

static inline uint16_t hs_gpu_test_send(hs_gpu_test_ctx_t *c, uint32_t qidx,
        uint32_t read_len, uint32_t write_len)
{
    return hs_m5_publish_desc(&c->q[qidx], &c->env, HS_GPU_TEST_REQ, read_len,
            HS_GPU_TEST_RESP, write_len);
}

static inline uint32_t hs_gpu_test_resp_type(hs_gpu_test_ctx_t *c)
{
    return hs_m5_mem_rd32(&c->env, HS_GPU_TEST_RESP);
}

#endif // __HS_VIRTIO_GPU_TEST_COMMON_H__
