#ifndef __HS_VIRTIO_M5_TEST_COMMON_H__
#define __HS_VIRTIO_M5_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_m5_q
{
    uint32_t qidx;
    uint32_t qsize;
    uint64_t desc_base;
    uint64_t avail_base;
    uint64_t used_base;
    uint16_t avail_idx;
    uint16_t used_slot;
    uint16_t next_desc;
} hs_m5_q_t;

static inline void hs_m5_q_init(hs_m5_q_t *q, hs_common_virtio_device_t *dev,
        hs_vt_env_t *env, uint32_t qidx, uint32_t qsize)
{
    memset(q, 0, sizeof(*q));
    q->qidx = qidx;
    q->qsize = qsize;
    q->desc_base = hs_vt_q_base(qidx, 0);
    q->avail_base = hs_vt_q_base(qidx, 1);
    q->used_base = hs_vt_q_base(qidx, 2);
    (void)env;
    (void)hs_vt_queue_setup_split(dev, qidx, qsize, q->desc_base, q->avail_base,
            q->used_base);
}

static inline uint16_t hs_m5_publish_desc(hs_m5_q_t *q, hs_vt_env_t *env,
        uint64_t read_addr, uint32_t read_len, uint64_t write_addr, uint32_t write_len)
{
    uint16_t head = 0;
    if(read_len > 0 && write_len > 0)
    {
        uint16_t d0 = q->next_desc % (uint16_t)q->qsize;
        q->next_desc++;
        uint16_t d1 = q->next_desc % (uint16_t)q->qsize;
        q->next_desc++;
        hs_vt_split_desc(&env->mem, q->desc_base, d0, read_addr, read_len,
                HS_COMMON_VIRTIO_DESC_F_NEXT, d1);
        hs_vt_split_desc(&env->mem, q->desc_base, d1, write_addr, write_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        head = d0;
    }
    else if(write_len > 0)
    {
        uint16_t d0 = q->next_desc % (uint16_t)q->qsize;
        q->next_desc++;
        hs_vt_split_desc(&env->mem, q->desc_base, d0, write_addr, write_len,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        head = d0;
    }
    else
    {
        uint16_t d0 = q->next_desc % (uint16_t)q->qsize;
        q->next_desc++;
        hs_vt_split_desc(&env->mem, q->desc_base, d0, read_addr, read_len, 0, 0);
        head = d0;
    }
    uint16_t slot = q->avail_idx % (uint16_t)q->qsize;
    q->used_slot = q->avail_idx % (uint16_t)q->qsize;
    hs_vt_split_publish(&env->mem, q->avail_base, q->used_base, slot, head,
            (uint16_t)(q->avail_idx + 1u));
    q->avail_idx++;
    return head;
}

static inline uint32_t hs_m5_used_len(hs_m5_q_t *q, hs_vt_env_t *env)
{
    return hs_vt_split_used_len(&env->mem, q->used_base, q->used_slot);
}

static inline uint16_t hs_m5_used_idx(hs_m5_q_t *q, hs_vt_env_t *env)
{
    return hs_vt_split_used_idx(&env->mem, q->used_base);
}

static inline void hs_m5_mem_wr32(hs_vt_env_t *env, uint64_t addr, uint32_t v)
{
    hs_virtio_test_mem_store_u32(&env->mem, addr, v);
}

static inline void hs_m5_mem_wr64(hs_vt_env_t *env, uint64_t addr, uint64_t v)
{
    hs_virtio_test_mem_store_u64(&env->mem, addr, v);
}

static inline uint16_t hs_m5_mem_rd16(hs_vt_env_t *env, uint64_t addr)
{
    return hs_virtio_test_mem_load_u16(&env->mem, addr);
}

static inline uint32_t hs_m5_mem_rd32(hs_vt_env_t *env, uint64_t addr)
{
    return hs_virtio_test_mem_load_u32(&env->mem, addr);
}

static inline uint64_t hs_m5_mem_rd64(hs_vt_env_t *env, uint64_t addr)
{
    return hs_virtio_test_mem_load_u64(&env->mem, addr);
}

static inline uint8_t hs_m5_mem_rd8(hs_vt_env_t *env, uint64_t addr)
{
    return hs_virtio_test_mem_load_u8(&env->mem, addr);
}

static inline bool hs_m5_version_rejected(hs_common_virtio_device_t *base,
        uint32_t version)
{
    return hs_common_virtio_device_transport_version_get(base) != version &&
           version == HS_COMMON_VIRTIO_MMIO_VERSION_1;
}

#define HS_M5_TEST_CHECK HS_VIRTIO_TEST_CHECK

#endif // __HS_VIRTIO_M5_TEST_COMMON_H__
