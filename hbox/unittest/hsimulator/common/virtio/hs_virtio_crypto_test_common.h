#ifndef __HS_VIRTIO_CRYPTO_TEST_COMMON_H__
#define __HS_VIRTIO_CRYPTO_TEST_COMMON_H__
#include "hs_virtio_m5_test_common.h"

#define HS_CRYPTO_TEST_REQ 0x10000u
#define HS_CRYPTO_TEST_RESP 0x20000u

typedef struct hs_crypto_test_mock
{
    uint32_t pending_next;
    uint32_t pending_valid;
    uint64_t pending_token;
    void *pending_ctx;
    int completion_status;
    uint32_t calls_session_create;
    uint32_t calls_session_destroy;
    uint32_t calls_data;
    uint32_t calls_cancel;
    uint32_t calls_reset;
    uint32_t calls_poll;
    uint32_t fail_create;
    uint32_t fail_destroy;
    uint32_t fail_data;
    uint32_t aead_badmsg;
    uint32_t akcipher_reject;
    uint32_t akcipher_short;
    uintptr_t next_handle;
    uintptr_t last_handle;
    uint64_t last_token;
    void *last_ctx;
    uint32_t last_key_len;
    uint32_t last_auth_len;
    uint8_t last_key[64];
    uint8_t last_auth[64];
    hs_common_virtio_crypto_session_params_t last_params;
    hs_common_virtio_crypto_cipher_args_t last_cipher_args;
    hs_common_virtio_crypto_aead_args_t last_aead_args;
    hs_common_virtio_crypto_akcipher_args_t last_ak_args;
    hs_common_virtio_crypto_hash_args_t last_hash_args;
    uint8_t last_src[256];
    uint32_t last_src_len;
} hs_crypto_test_mock_t;

static inline int hs_crypto_mock_ret(hs_crypto_test_mock_t *m, uint64_t token, void *ctx)
{
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_next)
    {
        m->pending_next--;
        m->pending_valid = 1;
        m->pending_token = token;
        m->pending_ctx = ctx;
        return HS_COMMON_VIRTIO_CRYPTO_PENDING;
    }
    return 0;
}

static inline void hs_crypto_test_backend_defaults(hs_crypto_test_mock_t *m,
        hs_common_virtio_crypto_backend_t *b)
{
    memset(m, 0, sizeof(*m));
    memset(b, 0, sizeof(*b));
    b->usr = m;
    b->caps.services = 0x1fu;
    b->caps.cipher_algo_l = 0x00007ffeu;
    b->caps.cipher_algo_h = 0;
    b->caps.hash_algo = 0x00001ffeu;
    b->caps.mac_algo_l = 0x1e00007eu;
    b->caps.mac_algo_h = 0x00660600u;
    b->caps.aead_algo = 0x0000000eu;
    b->caps.akcipher_algo = 0x00000006u;
    b->caps.max_dataqueues = 2;
    b->caps.max_cipher_key_len = 64;
    b->caps.max_auth_key_len = 64;
    b->caps.max_size = 2048;
    b->caps.revision_1 = 1;
    b->caps.stateless_cipher = 1;
    b->caps.stateless_hash = 1;
    b->caps.stateless_mac = 1;
    b->caps.stateless_aead = 1;
    b->caps.stateless_akcipher = 1;
    b->caps.hw_ready = 1;
    b->queue_size = 8;
    m->next_handle = 0x100;
}

static inline int hs_crypto_mock_session_create(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_crypto_session_params_t *p,
        const uint8_t *key, uint32_t key_len,
        const uint8_t *auth_key, uint32_t auth_key_len, uintptr_t *handle)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_session_create++;
    m->last_params = *p;
    m->last_key_len = key_len;
    m->last_auth_len = auth_key_len;
    if(key != NULL && key_len > 0 && key_len <= sizeof(m->last_key))
    {
        memcpy(m->last_key, key, key_len);
    }
    if(auth_key != NULL && auth_key_len > 0 && auth_key_len <= sizeof(m->last_auth))
    {
        memcpy(m->last_auth, auth_key, auth_key_len);
    }
    if(m->fail_create)
    {
        return (int)m->fail_create;
    }
    *handle = m->next_handle++;
    m->last_handle = *handle;
    return hs_crypto_mock_ret(m, token, ctx);
}

static inline int hs_crypto_mock_session_destroy(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx,
        uintptr_t handle)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_session_destroy++;
    m->last_handle = handle;
    if(m->fail_destroy)
    {
        return (int)m->fail_destroy;
    }
    return hs_crypto_mock_ret(m, token, ctx);
}

static inline int hs_crypto_mock_hash(hs_common_virtio_crypto_t *dev, uintptr_t handle,
        hs_common_virtio_crypto_hash_args_t *a)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_data++;
    m->last_handle = handle;
    m->last_hash_args = *a;
    m->last_src_len = a->src_len;
    if(a->src != NULL && a->src_len <= sizeof(m->last_src))
    {
        memcpy(m->last_src, a->src, a->src_len);
    }
    if(m->fail_data)
    {
        return (int)m->fail_data;
    }
    if(a->out != NULL && a->out_cap > 0)
    {
        for(uint32_t i = 0; i < a->out_cap; i++)
        {
            a->out[i] = (uint8_t)(0x30 + i);
        }
        a->out_len = a->out_cap;
    }
    return hs_crypto_mock_ret(m, a->token, a->ctx);
}

static inline int hs_crypto_mock_mac(hs_common_virtio_crypto_t *dev, uintptr_t handle,
        hs_common_virtio_crypto_mac_args_t *a)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_data++;
    m->last_handle = handle;
    if(a->auth_key != NULL && a->auth_key_len <= sizeof(m->last_auth))
    {
        memcpy(m->last_auth, a->auth_key, a->auth_key_len);
    }
    m->last_auth_len = a->auth_key_len;
    m->last_src_len = a->src_len;
    if(m->fail_data)
    {
        return (int)m->fail_data;
    }
    if(a->out != NULL && a->out_cap > 0)
    {
        for(uint32_t i = 0; i < a->out_cap; i++)
        {
            a->out[i] = (uint8_t)(0x40 + i);
        }
        a->out_len = a->out_cap;
    }
    return hs_crypto_mock_ret(m, a->token, a->ctx);
}

static inline int hs_crypto_mock_cipher(hs_common_virtio_crypto_t *dev, uintptr_t handle,
        hs_common_virtio_crypto_cipher_args_t *a)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_data++;
    m->last_handle = handle;
    m->last_cipher_args = *a;
    if(m->fail_data)
    {
        return (int)m->fail_data;
    }
    if(a->dst != NULL && a->dst_cap > 0)
    {
        for(uint32_t i = 0; i < a->dst_cap; i++)
        {
            a->dst[i] = (uint8_t)(0x50 + i);
        }
        a->dst_len = a->dst_cap;
    }
    if(a->hash_out != NULL && a->hash_cap > 0)
    {
        for(uint32_t i = 0; i < a->hash_cap; i++)
        {
            a->hash_out[i] = (uint8_t)(0x60 + i);
        }
        a->hash_len = a->hash_cap;
    }
    return hs_crypto_mock_ret(m, a->token, a->ctx);
}

static inline int hs_crypto_mock_aead(hs_common_virtio_crypto_t *dev, uintptr_t handle,
        hs_common_virtio_crypto_aead_args_t *a)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_data++;
    m->last_handle = handle;
    m->last_aead_args = *a;
    if(m->aead_badmsg)
    {
        return VIRTIO_CRYPTO_BADMSG;
    }
    if(m->fail_data)
    {
        return (int)m->fail_data;
    }
    uint32_t out = 0;
    if(a->op == VIRTIO_CRYPTO_OP_ENCRYPT)
    {
        out = a->src_len + a->tag_len;
    }
    else if(a->src_len >= a->tag_len)
    {
        out = a->src_len - a->tag_len;
    }
    if(a->dst != NULL && out <= a->dst_cap)
    {
        for(uint32_t i = 0; i < out; i++)
        {
            a->dst[i] = (uint8_t)(0x70 + i);
        }
        a->dst_len = out;
    }
    return hs_crypto_mock_ret(m, a->token, a->ctx);
}

static inline int hs_crypto_mock_akcipher(hs_common_virtio_crypto_t *dev, uintptr_t handle,
        hs_common_virtio_crypto_akcipher_args_t *a)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_data++;
    m->last_handle = handle;
    m->last_ak_args = *a;
    if(a->opcode == VIRTIO_CRYPTO_AKCIPHER_VERIFY && m->akcipher_reject)
    {
        return VIRTIO_CRYPTO_KEY_REJECTED;
    }
    if(m->fail_data)
    {
        return (int)m->fail_data;
    }
    if(a->opcode != VIRTIO_CRYPTO_AKCIPHER_VERIFY)
    {
        uint32_t out = a->dst_cap;
        if(m->akcipher_short && out > 2)
        {
            out = 2;
        }
        if(a->dst != NULL && out <= a->dst_cap)
        {
            for(uint32_t i = 0; i < out; i++)
            {
                a->dst[i] = (uint8_t)(0x80 + i);
            }
            a->dst_len = out;
        }
    }
    return hs_crypto_mock_ret(m, a->token, a->ctx);
}

static inline int hs_crypto_mock_poll_completions(hs_common_virtio_crypto_t *dev,
        void (*cb)(hs_common_virtio_crypto_t *dev, uint64_t, void *, int), hs_common_virtio_crypto_t *poll_ctx, uint32_t max)
{
    (void)max;
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_poll++;
    if(m->pending_valid && cb != NULL)
    {
        m->pending_valid = 0;
        cb(poll_ctx, m->pending_token, m->pending_ctx, m->completion_status);
        return 1;
    }
    return 0;
}

static inline int hs_crypto_mock_is_ready(hs_common_virtio_crypto_t *dev, uint32_t *ready)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    (void)m;
    (void)ready;
    return 0;
}

static inline void hs_crypto_mock_cancel(hs_common_virtio_crypto_t *dev, uint64_t token, void *ctx)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_cancel++;
    m->last_token = token;
    m->last_ctx = ctx;
    if(m->pending_valid && m->pending_token == token)
    {
        m->pending_valid = 0;
    }
}

static inline void hs_crypto_mock_reset(hs_common_virtio_crypto_t *dev)
{
    hs_crypto_test_mock_t *m = (hs_crypto_test_mock_t *)dev->backend->usr;
    m->calls_reset++;
    m->pending_valid = 0;
}

typedef struct hs_crypto_test_ctx
{
    hs_common_virtio_crypto_t dev;
    hs_common_virtio_crypto_runtime_t rt;
    hs_common_virtio_crypto_backend_t backend;
    hs_crypto_test_mock_t mock;
    hs_vt_env_t env;
    hs_m5_q_t ctrlq;
    hs_m5_q_t dataq[2];
    uint32_t nq;
} hs_crypto_test_ctx_t;

static inline void hs_crypto_test_prepare(hs_crypto_test_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    hs_crypto_test_backend_defaults(&c->mock, &c->backend);
    c->backend.session_create = hs_crypto_mock_session_create;
    c->backend.session_destroy = hs_crypto_mock_session_destroy;
    c->backend.hash = hs_crypto_mock_hash;
    c->backend.mac = hs_crypto_mock_mac;
    c->backend.cipher = hs_crypto_mock_cipher;
    c->backend.aead = hs_crypto_mock_aead;
    c->backend.akcipher = hs_crypto_mock_akcipher;
    c->backend.poll_completions = hs_crypto_mock_poll_completions;
    c->backend.cancel = hs_crypto_mock_cancel;
    c->backend.reset = hs_crypto_mock_reset;
}

static inline bool hs_crypto_test_start(hs_crypto_test_ctx_t *c,
        std::initializer_list<uint32_t> bits)
{
    hs_crypto_test_prepare(c);
    hs_vt_env_init(&c->env);
    HS_VT_ENV_RUNTIME_INIT(c->rt, c->env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    if(hs_common_virtio_crypto_init(&c->dev, &c->backend, &c->rt) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest = hs_vt_features(bits);
    if(hs_vt_negotiate_modern(&c->dev.base, &guest) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    c->nq = c->dev.max_dataqueues;
    for(uint32_t i = 0; i < c->nq; i++)
    {
        hs_m5_q_init(&c->dataq[i], &c->dev.base, &c->env, i, 8);
    }
    hs_m5_q_init(&c->ctrlq, &c->dev.base, &c->env, c->nq, 8);
    return true;
}

static inline void hs_crypto_test_ctrl_hdr(hs_crypto_test_ctx_t *c,
        uint32_t opcode, uint32_t algo, uint32_t flag)
{
    memset(c->env.mem.buf + HS_CRYPTO_TEST_REQ, 0, 512);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 0, opcode);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 4, algo);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 8, flag);
}

static inline void hs_crypto_test_data_hdr(hs_crypto_test_ctx_t *c,
        uint32_t opcode, uint32_t algo, uint64_t session_id, uint32_t flag)
{
    memset(c->env.mem.buf + HS_CRYPTO_TEST_REQ, 0, 1024);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 0, opcode);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 4, algo);
    hs_m5_mem_wr64(&c->env, HS_CRYPTO_TEST_REQ + 8, session_id);
    hs_m5_mem_wr32(&c->env, HS_CRYPTO_TEST_REQ + 16, flag);
}

static inline uint16_t hs_crypto_test_publish_ctrl(hs_crypto_test_ctx_t *c,
        uint32_t rlen, uint32_t wlen)
{
    return hs_m5_publish_desc(&c->ctrlq, &c->env, HS_CRYPTO_TEST_REQ, rlen,
            HS_CRYPTO_TEST_RESP, wlen);
}

static inline uint16_t hs_crypto_test_publish_data(hs_crypto_test_ctx_t *c,
        uint32_t qidx, uint32_t rlen, uint32_t wlen)
{
    return hs_m5_publish_desc(&c->dataq[qidx], &c->env, HS_CRYPTO_TEST_REQ, rlen,
            HS_CRYPTO_TEST_RESP, wlen);
}

static inline uint32_t hs_crypto_test_create_session(hs_crypto_test_ctx_t *c,
        uint32_t opcode, uint32_t algo, const uint8_t *flf, uint32_t flf_len,
        const uint8_t *key, uint32_t key_len, uint32_t legacy)
{
    hs_crypto_test_ctrl_hdr(c, opcode, algo, 0);
    uint32_t real_flf = legacy ? 56u : flf_len;
    uint8_t *req = c->env.mem.buf + HS_CRYPTO_TEST_REQ;
    memcpy(req + 16, flf, flf_len);
    if(key != NULL && key_len > 0)
    {
        memcpy(req + 16 + real_flf, key, key_len);
    }
    hs_crypto_test_publish_ctrl(c, 16 + real_flf + key_len, 16);
    hs_vt_notify(&c->dev.base, c->nq);
    hs_vt_loop(&c->dev.base);
    uint32_t status = hs_m5_mem_rd32(&c->env, HS_CRYPTO_TEST_RESP + 8);
    return status == VIRTIO_CRYPTO_OK ?
            hs_m5_mem_rd32(&c->env, HS_CRYPTO_TEST_RESP + 0) : 0;
}

#endif // __HS_VIRTIO_CRYPTO_TEST_COMMON_H__
