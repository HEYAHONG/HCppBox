#ifndef __HS_VIRTIO_SOUND_TEST_COMMON_H__
#define __HS_VIRTIO_SOUND_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_SOUND_TEST_REQ 0x10000u
#define HS_SOUND_TEST_RESP 0x20000u
#define HS_SOUND_TEST_DATA 0x30000u

typedef struct hs_sound_test_mock
{
    uint32_t pending_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    int events_pending;
    hs_common_virtio_sound_event_rec_t next_event;
    uint32_t calls_set_params;
    uint32_t calls_prepare;
    uint32_t calls_release;
    uint32_t calls_start;
    uint32_t calls_stop;
    uint32_t calls_remap;
    uint32_t calls_write;
    uint32_t calls_read;
    uint32_t calls_ctl_read;
    uint32_t calls_ctl_write;
    uint32_t calls_enum_item;
    uint32_t calls_tlv_info;
    uint32_t calls_tlv_read;
    uint32_t calls_tlv_write;
    uint32_t calls_tlv_command;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll_completions;
    uint32_t calls_poll_events;
    uint32_t fail_control;
    uint32_t write_partial;
    uint32_t read_partial;
    uint32_t latency;
    uint32_t tlv_type;
    uint32_t tlv_len;
    uint32_t written_total;
    uint32_t read_total;
    uint32_t pcm_params_calls_limit;
    uint64_t last_token;
    void *last_ctx;
    uint32_t last_stream;
    uint32_t last_jack;
    uint32_t last_assoc;
    uint32_t last_seq;
    uint32_t last_ctl_id;
    uint32_t last_tlv_type;
    uint32_t last_tlv_len;
    uint8_t last_ctl_value[512];
    uint8_t tlv_data[256];
} hs_sound_test_mock_t;

static inline int hs_sound_mock_ret(hs_sound_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_SND_PENDING;
    }
    if(m->fail_control)
    {
        return -1;
    }
    return 0;
}

static inline void hs_sound_test_backend_defaults(hs_sound_test_mock_t *m,
        hs_common_virtio_sound_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->queue_size = 8;
    b->flags = 1;
    b->jack_count = 1;
    b->jacks[0].hda_fn_nid = 0x11;
    b->jacks[0].features = 1;
    b->jacks[0].hda_reg_defconf = 0x2222;
    b->jacks[0].hda_reg_caps = 0x3333;
    b->jacks[0].connected = 0;
    b->stream_count = 2;
    b->streams[0].hda_fn_nid = 0x21;
    b->streams[0].features = (1u << VIRTIO_SND_PCM_F_MSG_POLLING) |
            (1u << VIRTIO_SND_PCM_F_EVT_XRUNS);
    b->streams[0].formats = (1ULL << VIRTIO_SND_PCM_FMT_S16);
    b->streams[0].rates = (1ULL << VIRTIO_SND_PCM_RATE_48000);
    b->streams[0].direction = VIRTIO_SND_D_OUTPUT;
    b->streams[0].channels_min = 2;
    b->streams[0].channels_max = 2;
    b->streams[0].max_buffer_bytes = 65536;
    b->streams[1].hda_fn_nid = 0x22;
    b->streams[1].features = (1u << VIRTIO_SND_PCM_F_MSG_POLLING) |
            (1u << VIRTIO_SND_PCM_F_EVT_XRUNS);
    b->streams[1].formats = (1ULL << VIRTIO_SND_PCM_FMT_S16);
    b->streams[1].rates = (1ULL << VIRTIO_SND_PCM_RATE_48000);
    b->streams[1].direction = VIRTIO_SND_D_INPUT;
    b->streams[1].channels_min = 2;
    b->streams[1].channels_max = 2;
    b->streams[1].max_buffer_bytes = 65536;
    b->chmap_count = 1;
    b->chmaps[0].hda_fn_nid = 0x31;
    b->chmaps[0].direction = VIRTIO_SND_D_OUTPUT;
    b->chmaps[0].channels = 2;
    b->chmaps[0].positions[0] = VIRTIO_SND_CHMAP_FL;
    b->chmaps[0].positions[1] = VIRTIO_SND_CHMAP_FR;
    b->control_count = 1;
    b->controls[0].hda_fn_nid = 0x41;
    b->controls[0].role = 2;
    b->controls[0].type = VIRTIO_SND_CTL_TYPE_INTEGER;
    b->controls[0].access = (1u << VIRTIO_SND_CTL_ACCESS_READ) |
            (1u << VIRTIO_SND_CTL_ACCESS_WRITE) |
            (1u << VIRTIO_SND_CTL_ACCESS_TLV_READ) |
            (1u << VIRTIO_SND_CTL_ACCESS_TLV_WRITE) |
            (1u << VIRTIO_SND_CTL_ACCESS_TLV_COMMAND);
    b->controls[0].count = 1;
    b->controls[0].index = 0;
    memcpy(b->controls[0].name, "Volume", 7);
    b->controls[0].value.integer.min = 0;
    b->controls[0].value.integer.max = 100;
    b->controls[0].value.integer.step = 1;
    m->latency = 42;
    m->tlv_type = 1;
    m->tlv_len = 16;
    for(uint32_t i = 0; i < sizeof(m->tlv_data); i++)
    {
        m->tlv_data[i] = (uint8_t)(i + 1);
    }
}

static inline int hs_sound_mock_set_params(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_set_params++;
    m->last_stream = stream_id;
    (void)p;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_simple(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->last_stream = stream_id;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_prepare(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id)
{
    ((hs_sound_test_mock_t *)dev->backend->usr)->calls_prepare++;
    return hs_sound_mock_simple(dev, token, ctx, stream_id);
}

static inline int hs_sound_mock_release(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id)
{
    ((hs_sound_test_mock_t *)dev->backend->usr)->calls_release++;
    return hs_sound_mock_simple(dev, token, ctx, stream_id);
}

static inline int hs_sound_mock_start(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id)
{
    ((hs_sound_test_mock_t *)dev->backend->usr)->calls_start++;
    return hs_sound_mock_simple(dev, token, ctx, stream_id);
}

static inline int hs_sound_mock_stop(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id)
{
    ((hs_sound_test_mock_t *)dev->backend->usr)->calls_stop++;
    return hs_sound_mock_simple(dev, token, ctx, stream_id);
}

static inline int hs_sound_mock_remap(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t jack_id, uint32_t association, uint32_t sequence)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_remap++;
    m->last_jack = jack_id;
    m->last_assoc = association;
    m->last_seq = sequence;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_write(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id, const uint8_t *data, uint32_t len,
        uint32_t *written, uint32_t *latency_bytes)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_write++;
    m->last_stream = stream_id;
    (void)token;
    (void)ctx;
    (void)data;
    uint32_t w = len;
    if(m->write_partial && m->write_partial < w)
    {
        w = m->write_partial;
    }
    m->written_total += w;
    *written = w;
    *latency_bytes = m->latency;
    return m->fail_control ? -1 : 0;
}

static inline int hs_sound_mock_read(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t stream_id, uint8_t *buf, uint32_t max_len,
        uint32_t *read_len, uint32_t *latency_bytes)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_read++;
    m->last_stream = stream_id;
    (void)token;
    (void)ctx;
    uint32_t got = max_len;
    if(m->read_partial && m->read_partial < got)
    {
        got = m->read_partial;
    }
    for(uint32_t i = 0; i < got; i++)
    {
        buf[i] = (uint8_t)(m->read_total + i);
    }
    m->read_total += got;
    *read_len = got;
    *latency_bytes = m->latency;
    return m->fail_control ? -1 : 0;
}

static inline int hs_sound_mock_ctl_read(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint8_t value[512])
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_ctl_read++;
    m->last_ctl_id = control_id;
    memset(value, 0, 512);
    value[0] = 55;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_ctl_write(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, const uint8_t value[512])
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_ctl_write++;
    m->last_ctl_id = control_id;
    memcpy(m->last_ctl_value, value, 512);
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_enum_item(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint32_t item_index, uint8_t item[64])
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_enum_item++;
    m->last_ctl_id = control_id;
    memset(item, 0, 64);
    item[0] = (uint8_t)('A' + item_index);
    item[1] = (uint8_t)('0' + item_index);
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_tlv_info(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint32_t *type, uint32_t *length)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_tlv_info++;
    m->last_ctl_id = control_id;
    *type = m->tlv_type;
    *length = m->tlv_len;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_tlv_read(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint32_t offset, uint8_t *buf, uint32_t len,
        uint32_t *copied)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_tlv_read++;
    m->last_ctl_id = control_id;
    uint32_t copy = len;
    if(offset >= m->tlv_len)
    {
        copy = 0;
    }
    else if(offset + copy > m->tlv_len)
    {
        copy = m->tlv_len - offset;
    }
    for(uint32_t i = 0; i < copy; i++)
    {
        buf[i] = m->tlv_data[(offset + i) % sizeof(m->tlv_data)];
    }
    *copied = copy;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_tlv_write(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_tlv_write++;
    m->last_ctl_id = control_id;
    m->last_tlv_type = type;
    m->last_tlv_len = length;
    (void)value;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_tlv_command(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_tlv_command++;
    m->last_ctl_id = control_id;
    m->last_tlv_type = type;
    m->last_tlv_len = length;
    (void)value;
    return hs_sound_mock_ret(m, token, ctx);
}

static inline int hs_sound_mock_poll_completions(hs_common_virtio_sound_t *dev,
        void (*cb)(hs_common_virtio_sound_t *dev, uint64_t, void *, int), hs_common_virtio_sound_t *poll_ctx, uint32_t max)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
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

static inline int hs_sound_mock_poll_events(hs_common_virtio_sound_t *dev,
        void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *),
        hs_common_virtio_sound_t *poll_ctx, uint32_t max)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    (void)max;
    m->calls_poll_events++;
    if(m->events_pending && cb != NULL)
    {
        m->events_pending = 0;
        cb(poll_ctx, &m->next_event);
        return 1;
    }
    return 0;
}

static inline void hs_sound_mock_cancel(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_sound_mock_reset(hs_common_virtio_sound_t *dev)
{
    hs_sound_test_mock_t *m = (hs_sound_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_sound_test_ctx
{
    hs_common_virtio_sound_t dev;
    hs_common_virtio_sound_runtime_t rt;
    hs_common_virtio_sound_backend_t backend;
    hs_sound_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t q[4];
} hs_sound_test_ctx_t;

static inline void hs_sound_test_prepare(hs_sound_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_sound_test_backend_defaults(&c->mock, &c->backend);
    c->backend.pcm_set_params = hs_sound_mock_set_params;
    c->backend.pcm_prepare = hs_sound_mock_prepare;
    c->backend.pcm_release = hs_sound_mock_release;
    c->backend.pcm_start = hs_sound_mock_start;
    c->backend.pcm_stop = hs_sound_mock_stop;
    c->backend.jack_remap = hs_sound_mock_remap;
    c->backend.pcm_write = hs_sound_mock_write;
    c->backend.pcm_read = hs_sound_mock_read;
    c->backend.ctl_read = hs_sound_mock_ctl_read;
    c->backend.ctl_write = hs_sound_mock_ctl_write;
    c->backend.ctl_enum_item = hs_sound_mock_enum_item;
    c->backend.tlv_info = hs_sound_mock_tlv_info;
    c->backend.tlv_read = hs_sound_mock_tlv_read;
    c->backend.tlv_write = hs_sound_mock_tlv_write;
    c->backend.tlv_command = hs_sound_mock_tlv_command;
    c->backend.poll_completions = hs_sound_mock_poll_completions;
    c->backend.poll_events = hs_sound_mock_poll_events;
    c->backend.cancel = hs_sound_mock_cancel;
    c->backend.reset = hs_sound_mock_reset;
}

static inline bool hs_sound_test_start_prepared(hs_sound_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    if(hs_common_virtio_sound_init(&c->dev, &c->backend, &c->rt) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    if(hs_vt_negotiate_modern(&c->dev.base, &guest) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_m5_q_init(&c->q[i], &c->dev.base, &c->env, i, 8);
    }
    return true;
}

static inline bool hs_sound_test_start(hs_sound_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_sound_test_prepare(c);
    return hs_sound_test_start_prepared(c, bits);
}

static inline uint16_t hs_sound_test_publish_ctrl(hs_sound_test_ctx_t *c,
        uint32_t rlen, uint32_t wlen)
{
    return hs_m5_publish_desc(&c->q[0], &c->env, HS_SOUND_TEST_REQ, rlen,
            HS_SOUND_TEST_RESP, wlen);
}

static inline uint32_t hs_sound_test_ctrl_simple(hs_sound_test_ctx_t *c,
        uint32_t code, uint32_t extra_read, uint32_t extra_write)
{
    memset(c->env.mem.buf + HS_SOUND_TEST_REQ, 0, 1024);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 0, code);
    hs_sound_test_publish_ctrl(c, 4 + extra_read, 4 + extra_write);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_mem_rd32(&c->env, HS_SOUND_TEST_RESP);
}

static inline bool hs_sound_test_set_params_and_prepare(hs_sound_test_ctx_t *c,
        uint32_t stream_id)
{
    memset(c->env.mem.buf + HS_SOUND_TEST_REQ, 0, 64);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 0, VIRTIO_SND_R_PCM_SET_PARAMS);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 4, stream_id);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 8, 4096);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 12, 1024);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 16, 0);
    c->env.mem.buf[HS_SOUND_TEST_REQ + 20] = 2;
    c->env.mem.buf[HS_SOUND_TEST_REQ + 21] = VIRTIO_SND_PCM_FMT_S16;
    c->env.mem.buf[HS_SOUND_TEST_REQ + 22] = VIRTIO_SND_PCM_RATE_48000;
    hs_sound_test_publish_ctrl(c, 24, 4);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    if(hs_m5_mem_rd32(&c->env, HS_SOUND_TEST_RESP) != VIRTIO_SND_S_OK)
    {
        return false;
    }
    memset(c->env.mem.buf + HS_SOUND_TEST_REQ, 0, 16);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 0, VIRTIO_SND_R_PCM_PREPARE);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 4, stream_id);
    hs_sound_test_publish_ctrl(c, 8, 4);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
    return hs_m5_mem_rd32(&c->env, HS_SOUND_TEST_RESP) == VIRTIO_SND_S_OK;
}

static inline void hs_sound_test_start_stream(hs_sound_test_ctx_t *c, uint32_t stream_id)
{
    memset(c->env.mem.buf + HS_SOUND_TEST_REQ, 0, 16);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 0, VIRTIO_SND_R_PCM_START);
    hs_m5_mem_wr32(&c->env, HS_SOUND_TEST_REQ + 4, stream_id);
    hs_sound_test_publish_ctrl(c, 8, 4);
    hs_vt_notify(&c->dev.base, 0);
    hs_vt_loop(&c->dev.base);
}

#endif // __HS_VIRTIO_SOUND_TEST_COMMON_H__
