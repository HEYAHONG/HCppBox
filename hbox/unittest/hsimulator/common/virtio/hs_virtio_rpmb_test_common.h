#ifndef __HS_VIRTIO_RPMB_TEST_COMMON_H__
#define __HS_VIRTIO_RPMB_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_RPMB_TEST_MAX_BLOCKS 512u
static uint32_t hs_rpmb_test_slot_seq;
static uint16_t hs_rpmb_test_avail_idx;

typedef struct hs_rpmb_test_mock
{
    hs_common_virtio_rpmb_backend_config_t cfg;
    uint8_t key[32];
    uint8_t key_present;
    uint8_t key_program_fail;
    uint32_t counter;
    uint8_t mac_state[32];
    uint8_t data[HS_RPMB_TEST_MAX_BLOCKS][256];
    uint8_t read_fail;
    uint8_t write_fail;
    uint16_t fail_block;
    uint32_t key_program_calls;
    uint32_t counter_commit_calls;
    uint32_t data_read_calls;
    uint32_t data_write_calls;
    uint32_t deinit_calls;
} hs_rpmb_test_mock_t;

static inline bool hs_rpmb_mock_key_present(hs_common_virtio_rpmb_t *dev)
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    return m->key_present != 0;
}

static inline bool hs_rpmb_mock_key_program(hs_common_virtio_rpmb_t *dev,
        const uint8_t key[32])
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    m->key_program_calls++;
    if(m->key_present || m->key_program_fail)
    {
        return false;
    }
    memcpy(m->key, key, 32);
    m->key_present = 1;
    return true;
}

static inline uint32_t hs_rpmb_mock_counter_get(hs_common_virtio_rpmb_t *dev)
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    return m->counter;
}

static inline bool hs_rpmb_mock_counter_commit(hs_common_virtio_rpmb_t *dev,
        uint32_t new_counter)
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    m->counter_commit_calls++;
    m->counter = new_counter;
    return true;
}

static inline bool hs_rpmb_mock_data_read_block(hs_common_virtio_rpmb_t *dev,
        uint16_t address, uint8_t data[256])
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    m->data_read_calls++;
    if(address >= HS_RPMB_TEST_MAX_BLOCKS || m->read_fail ||
       (m->fail_block != 0 && address == m->fail_block))
    {
        return false;
    }
    memcpy(data, m->data[address], 256);
    return true;
}

static inline bool hs_rpmb_mock_data_write_block(hs_common_virtio_rpmb_t *dev,
        uint16_t address, const uint8_t data[256])
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    m->data_write_calls++;
    if(address >= HS_RPMB_TEST_MAX_BLOCKS || m->write_fail ||
       (m->fail_block != 0 && address == m->fail_block))
    {
        return false;
    }
    memcpy(m->data[address], data, 256);
    return true;
}

static inline bool hs_rpmb_mock_mac_begin(hs_common_virtio_rpmb_t *dev,
        const uint8_t key[32])
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    for(uint32_t i = 0; i < 32; i++)
    {
        m->mac_state[i] = key[i] ^ 0x5au;
    }
    return true;
}

static inline bool hs_rpmb_mock_mac_update(hs_common_virtio_rpmb_t *dev,
        const uint8_t *data, uint32_t len)
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    for(uint32_t i = 0; i < len; i++)
    {
        uint32_t idx = i % 32u;
        m->mac_state[idx] = (uint8_t)(m->mac_state[idx] * 31u + data[i] + 7u);
    }
    return true;
}

static inline bool hs_rpmb_mock_mac_final(hs_common_virtio_rpmb_t *dev,
        uint8_t out[32])
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    memcpy(out, m->mac_state, 32);
    return true;
}

static inline void hs_rpmb_mock_deinit(hs_common_virtio_rpmb_t *dev)
{
    hs_rpmb_test_mock_t *m = (hs_rpmb_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline void hs_rpmb_put16be(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

static inline void hs_rpmb_put32be(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}

static inline uint16_t hs_rpmb_get16be(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline uint32_t hs_rpmb_get32be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static inline hs_common_virtio_error_t hs_rpmb_setup(
        hs_common_virtio_rpmb_t *dev, hs_vt_env_t *env, hs_rpmb_test_mock_t *mock,
        hs_common_virtio_rpmb_backend_t *backend, uint32_t version)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->cfg.capacity = 1;
    memset(backend, 0, sizeof(*backend));
    backend->usr = mock;
    backend->config = &mock->cfg;
    backend->key_present = hs_rpmb_mock_key_present;
    backend->key_program = hs_rpmb_mock_key_program;
    backend->counter_get = hs_rpmb_mock_counter_get;
    backend->counter_commit = hs_rpmb_mock_counter_commit;
    backend->data_read_block = hs_rpmb_mock_data_read_block;
    backend->data_write_block = hs_rpmb_mock_data_write_block;
    backend->mac_begin = hs_rpmb_mock_mac_begin;
    backend->mac_update = hs_rpmb_mock_mac_update;
    backend->mac_final = hs_rpmb_mock_mac_final;
    backend->deinit = hs_rpmb_mock_deinit;
    hs_common_virtio_rpmb_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, *env, version);
    return hs_common_virtio_rpmb_init(dev, backend, &rt);
}

static inline hs_common_virtio_error_t hs_rpmb_negotiate_split_all(
        hs_common_virtio_device_t *dev);

static inline bool hs_rpmb_ready(hs_common_virtio_rpmb_t *dev, hs_vt_env_t *env)
{
    hs_rpmb_test_slot_seq = 0;
    hs_rpmb_test_avail_idx = 0;
    if(hs_rpmb_negotiate_split_all(&dev->base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&dev->base, 0, 32) == NULL) return false;
    (void)env;
    return true;
}

static inline void hs_rpmb_frame_clear(hs_virtio_test_mem_t *m, uint64_t addr)
{
    uint8_t zero[512];
    memset(zero, 0, sizeof(zero));
    hs_virtio_test_mem_store_bytes(m, addr, zero, 512);
}

static inline void hs_rpmb_frame_set(hs_virtio_test_mem_t *m, uint64_t addr,
        uint16_t req_resp, uint16_t address, uint16_t block_count,
        uint32_t write_counter, const uint8_t *data, const uint8_t *nonce)
{
    uint8_t buf[512];
    memset(buf, 0, sizeof(buf));
    if(data != NULL) memcpy(buf + 228, data, 256);
    if(nonce != NULL) memcpy(buf + 484, nonce, 16);
    hs_rpmb_put32be(buf + 500, write_counter);
    hs_rpmb_put16be(buf + 504, address);
    hs_rpmb_put16be(buf + 506, block_count);
    hs_rpmb_put16be(buf + 508, 0);
    hs_rpmb_put16be(buf + 510, req_resp);
    hs_virtio_test_mem_store_bytes(m, addr, buf, 512);
}

static inline void hs_rpmb_mac_state_begin(const uint8_t key[32], uint8_t st[32])
{
    for(uint32_t i = 0; i < 32; i++) st[i] = key[i] ^ 0x5au;
}

static inline void hs_rpmb_mac_state_update(uint8_t st[32], const uint8_t *data, uint32_t len)
{
    for(uint32_t i = 0; i < len; i++)
    {
        uint32_t idx = i % 32u;
        st[idx] = (uint8_t)(st[idx] * 31u + data[i] + 7u);
    }
}

static inline void hs_rpmb_mac_frames(hs_rpmb_test_mock_t *mock,
        const hs_virtio_test_mem_t *m, uint64_t base_addr, uint32_t frames,
        uint8_t out[32])
{
    uint8_t st[32];
    hs_rpmb_mac_state_begin(mock->key, st);
    for(uint32_t f = 0; f < frames; f++)
    {
        const uint8_t *p = m->buf + base_addr + f * 512u + 228u;
        hs_rpmb_mac_state_update(st, p, 284u);
    }
    memcpy(out, st, 32);
}

static inline void hs_rpmb_mac_one(hs_rpmb_test_mock_t *mock, const uint8_t frame[512],
        uint8_t out[32])
{
    uint8_t st[32];
    hs_rpmb_mac_state_begin(mock->key, st);
    hs_rpmb_mac_state_update(st, frame + 228u, 284u);
    memcpy(out, st, 32);
}

static inline void hs_rpmb_publish_at(hs_virtio_test_mem_t *m, uint32_t slot,
        uint16_t new_idx, uint64_t out_addr, uint32_t out_len,
        uint64_t in_addr, uint32_t in_len)
{
    uint64_t desc = hs_vt_q_base(0, 0);
    uint32_t d = slot * 2u;
    uint32_t di = d + 1u;
    uint16_t head = (uint16_t)d;
    if(out_len > 0 && in_len > 0)
    {
        hs_vt_split_desc(m, desc, d, out_addr, out_len,
                HS_COMMON_VIRTIO_DESC_F_NEXT, di);
        hs_vt_split_desc(m, desc, di, in_addr, in_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    else if(out_len > 0)
    {
        hs_vt_split_desc(m, desc, d, out_addr, out_len, 0, 0);
        hs_vt_split_desc(m, desc, di, in_addr, 0,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    else if(in_len > 0)
    {
        hs_vt_split_desc(m, desc, d, in_addr, in_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    }
    hs_vt_q_split_publish(m, 0, slot, head, new_idx);
}

static inline void hs_rpmb_publish(hs_virtio_test_mem_t *m, uint32_t slot,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    hs_rpmb_publish_at(m, slot, (uint16_t)(slot + 1u), out_addr, out_len,
            in_addr, in_len);
}

static inline void hs_rpmb_publish_next(hs_virtio_test_mem_t *m,
        uint64_t out_addr, uint32_t out_len, uint64_t in_addr, uint32_t in_len)
{
    uint32_t slot = hs_rpmb_test_slot_seq % 16u;
    hs_rpmb_test_slot_seq++;
    hs_rpmb_test_avail_idx++;
    hs_rpmb_publish_at(m, slot, hs_rpmb_test_avail_idx, out_addr, out_len,
            in_addr, in_len);
}

static inline void hs_rpmb_submit_run(hs_common_virtio_rpmb_t *dev,
        hs_virtio_test_mem_t *m, uint64_t out_addr, uint32_t out_len,
        uint64_t in_addr, uint32_t in_len)
{
    hs_rpmb_publish_next(m, out_addr, out_len, in_addr, in_len);
    hs_vt_notify(&dev->base, 0);
    (void)hs_vt_loop(&dev->base);
}

static inline void hs_rpmb_build_data_write(hs_virtio_test_mem_t *m,
        uint32_t base_frame_addr, uint16_t n, uint16_t address, uint32_t wc,
        uint8_t data_seed, bool with_rr)
{
    uint8_t data[256];
    for(uint32_t i = 0; i < n; i++)
    {
        for(uint32_t j = 0; j < 256; j++)
            data[j] = (uint8_t)(data_seed + i + j);
        hs_rpmb_frame_set(m, base_frame_addr + i * 512u,
                HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE, address, n, wc, data, NULL);
    }
    if(with_rr)
    {
        hs_rpmb_frame_set(m, base_frame_addr + n * 512u,
                HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ, 0, 1, 0, NULL, NULL);
    }
}

static inline void hs_rpmb_sign_data_write(hs_rpmb_test_mock_t *mock,
        hs_virtio_test_mem_t *m, uint64_t base_frame_addr, uint32_t n)
{
    uint8_t st[32];
    hs_rpmb_mac_state_begin(mock->key, st);
    for(uint32_t i = 0; i < n; i++)
    {
        hs_rpmb_mac_state_update(st,
                m->buf + base_frame_addr + i * 512u + 228u, 284u);
    }
    if(n > 0)
    {
        hs_virtio_test_mem_store_bytes(m,
                base_frame_addr + (n - 1u) * 512u + 196u, st, 32u);
    }
}

static inline void hs_rpmb_program_key_simple(hs_common_virtio_rpmb_t *dev,
        hs_vt_env_t *env, hs_rpmb_test_mock_t *mock, const uint8_t key[32])
{
    uint8_t zero[512];
    memset(zero, 0, sizeof(zero));
    hs_rpmb_frame_set(&env->mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&env->mem, 0x8000 + 196, key, 32);
    hs_rpmb_submit_run(dev, &env->mem, 0x8000, 512, 0x10000, 0);
    (void)mock;
    (void)zero;
}


static inline hs_common_virtio_error_t hs_rpmb_negotiate_split_all(
        hs_common_virtio_device_t *dev)
{
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(dev);
    hs_common_virtio_features_t guest;
    if(hf != NULL) guest = *hf;
    else hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_clear(&guest, HS_COMMON_VIRTIO_F_RING_PACKED);
    return hs_vt_negotiate_modern(dev, &guest);
}

#endif
