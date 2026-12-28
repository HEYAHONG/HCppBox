/***************************************************************
 * Name:      virtio_util.c
 * Purpose:   实现virtio工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_util.h"
#include <string.h>

static bool hs_common_virtio_util_host_is_little_endian(void)
{
    uint16_t v = 0x0001u;
    const uint8_t *p = (const uint8_t *)&v;
    return p[0] == 0x01u;
}

uint16_t hs_common_virtio_le16_to_cpu(uint16_t v)
{
    uint8_t b[2];
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)(v >> 8);
    if(hs_common_virtio_util_host_is_little_endian())
    {
        uint16_t r;
        memcpy(&r, b, sizeof(r));
        return r;
    }
    return (uint16_t)(((uint16_t)b[0]) | (((uint16_t)b[1]) << 8));
}

uint32_t hs_common_virtio_le32_to_cpu(uint32_t v)
{
    uint8_t b[4];
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)((v >> 8) & 0xFFu);
    b[2] = (uint8_t)((v >> 16) & 0xFFu);
    b[3] = (uint8_t)((v >> 24) & 0xFFu);
    if(hs_common_virtio_util_host_is_little_endian())
    {
        uint32_t r;
        memcpy(&r, b, sizeof(r));
        return r;
    }
    return ((uint32_t)b[0]) | (((uint32_t)b[1]) << 8) |
           (((uint32_t)b[2]) << 16) | (((uint32_t)b[3]) << 24);
}

uint64_t hs_common_virtio_le64_to_cpu(uint64_t v)
{
    uint8_t b[8];
    for(uint32_t i = 0; i < 8; i++)
    {
        b[i] = (uint8_t)((v >> (8u * i)) & 0xFFu);
    }
    if(hs_common_virtio_util_host_is_little_endian())
    {
        uint64_t r;
        memcpy(&r, b, sizeof(r));
        return r;
    }
    uint64_t r = 0;
    for(uint32_t i = 0; i < 8; i++)
    {
        r |= ((uint64_t)b[i]) << (8u * i);
    }
    return r;
}

uint16_t hs_common_virtio_cpu_to_le16(uint16_t v)
{
    return hs_common_virtio_le16_to_cpu(v);
}

uint32_t hs_common_virtio_cpu_to_le32(uint32_t v)
{
    return hs_common_virtio_le32_to_cpu(v);
}

uint64_t hs_common_virtio_cpu_to_le64(uint64_t v)
{
    return hs_common_virtio_le64_to_cpu(v);
}

void hs_common_virtio_encode_u16(uint8_t *buf, uint16_t v, bool legacy_native)
{
    if(buf == NULL)
    {
        return;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        memcpy(buf, &v, sizeof(v));
        return;
    }
    buf[0] = (uint8_t)(v & 0xFFu);
    buf[1] = (uint8_t)(v >> 8);
}

void hs_common_virtio_encode_u32(uint8_t *buf, uint32_t v, bool legacy_native)
{
    if(buf == NULL)
    {
        return;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        memcpy(buf, &v, sizeof(v));
        return;
    }
    buf[0] = (uint8_t)(v & 0xFFu);
    buf[1] = (uint8_t)((v >> 8) & 0xFFu);
    buf[2] = (uint8_t)((v >> 16) & 0xFFu);
    buf[3] = (uint8_t)((v >> 24) & 0xFFu);
}

void hs_common_virtio_encode_u64(uint8_t *buf, uint64_t v, bool legacy_native)
{
    if(buf == NULL)
    {
        return;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        memcpy(buf, &v, sizeof(v));
        return;
    }
    for(uint32_t i = 0; i < 8; i++)
    {
        buf[i] = (uint8_t)((v >> (8u * i)) & 0xFFu);
    }
}

uint16_t hs_common_virtio_decode_u16(const uint8_t *buf, bool legacy_native)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        uint16_t v;
        memcpy(&v, buf, sizeof(v));
        return v;
    }
    return (uint16_t)(((uint16_t)buf[0]) | (((uint16_t)buf[1]) << 8));
}

uint32_t hs_common_virtio_decode_u32(const uint8_t *buf, bool legacy_native)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        uint32_t v;
        memcpy(&v, buf, sizeof(v));
        return v;
    }
    return ((uint32_t)buf[0]) | (((uint32_t)buf[1]) << 8) |
           (((uint32_t)buf[2]) << 16) | (((uint32_t)buf[3]) << 24);
}

uint64_t hs_common_virtio_decode_u64(const uint8_t *buf, bool legacy_native)
{
    if(buf == NULL)
    {
        return 0;
    }
    if(legacy_native && hs_common_virtio_util_host_is_little_endian())
    {
        uint64_t v;
        memcpy(&v, buf, sizeof(v));
        return v;
    }
    uint64_t v = 0;
    for(uint32_t i = 0; i < 8; i++)
    {
        v |= ((uint64_t)buf[i]) << (8u * i);
    }
    return v;
}

bool hs_common_virtio_is_power_of_two(uint32_t x)
{
    return x != 0 && (x & (x - 1u)) == 0;
}

uint32_t hs_common_virtio_align_up_u32(uint32_t x, uint32_t align)
{
    if(align == 0)
    {
        return x;
    }
    uint32_t rem = x % align;
    if(rem == 0)
    {
        return x;
    }
    return x + (align - rem);
}

uint64_t hs_common_virtio_align_up_u64(uint64_t x, uint64_t align)
{
    if(align == 0)
    {
        return x;
    }
    uint64_t rem = x % align;
    if(rem == 0)
    {
        return x;
    }
    return x + (align - rem);
}

bool hs_common_virtio_range_valid(uint64_t addr, uint64_t len)
{
    if(len == 0)
    {
        return true;
    }
    return len <= (UINT64_MAX - addr);
}

bool hs_common_virtio_need_event(uint16_t event_idx, uint16_t new_idx, uint16_t old_idx)
{
    return (uint16_t)(new_idx - event_idx - 1u) < (uint16_t)(new_idx - old_idx);
}

void hs_common_virtio_barrier(void)
{
#if defined(__GNUC__) || defined(__clang__)
    __sync_synchronize();
#else
    volatile int fence = 0;
    (void)fence;
#endif
}

void hs_common_virtio_read_barrier(void)
{
    hs_common_virtio_barrier();
}

void hs_common_virtio_write_barrier(void)
{
    hs_common_virtio_barrier();
}

uint32_t hs_common_virtio_notify_data_encode(const hs_common_virtio_notify_data_t *d)
{
    if(d == NULL)
    {
        return 0;
    }
    uint32_t raw = (uint32_t)d->vq_index;
    raw |= ((uint32_t)(d->next_off & 0x7FFFu)) << 16;
    if(d->next_wrap != 0)
    {
        raw |= 0x80000000u;
    }
    return raw;
}

void hs_common_virtio_notify_data_decode(uint32_t raw, hs_common_virtio_notify_data_t *d)
{
    if(d == NULL)
    {
        return;
    }
    d->vq_index = (uint16_t)(raw & 0xFFFFu);
    d->next_off = (uint16_t)((raw >> 16) & 0x7FFFu);
    d->next_wrap = (raw >> 31) & 0x1u;
}

void hs_common_virtio_features_zero(hs_common_virtio_features_t *f)
{
    if(f == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        f->word[i] = 0;
    }
}

bool hs_common_virtio_feature_test(const hs_common_virtio_features_t *f, uint32_t bit)
{
    if(f == NULL || bit >= HS_COMMON_VIRTIO_FEATURE_BITS)
    {
        return false;
    }
    return (f->word[bit / 32u] & (1u << (bit % 32u))) != 0;
}

void hs_common_virtio_feature_set(hs_common_virtio_features_t *f, uint32_t bit)
{
    if(f == NULL || bit >= HS_COMMON_VIRTIO_FEATURE_BITS)
    {
        return;
    }
    f->word[bit / 32u] |= (1u << (bit % 32u));
}

void hs_common_virtio_feature_clear(hs_common_virtio_features_t *f, uint32_t bit)
{
    if(f == NULL || bit >= HS_COMMON_VIRTIO_FEATURE_BITS)
    {
        return;
    }
    f->word[bit / 32u] &= ~(1u << (bit % 32u));
}

bool hs_common_virtio_features_subset(const hs_common_virtio_features_t *a,
                                      const hs_common_virtio_features_t *b)
{
    if(a == NULL || b == NULL)
    {
        return false;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        if((a->word[i] & ~b->word[i]) != 0)
        {
            return false;
        }
    }
    return true;
}

bool hs_common_virtio_features_equal(const hs_common_virtio_features_t *a,
                                     const hs_common_virtio_features_t *b)
{
    if(a == NULL || b == NULL)
    {
        return false;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        if(a->word[i] != b->word[i])
        {
            return false;
        }
    }
    return true;
}

void hs_common_virtio_features_and(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b)
{
    if(out == NULL || a == NULL || b == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        out->word[i] = a->word[i] & b->word[i];
    }
}

void hs_common_virtio_features_or(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b)
{
    if(out == NULL || a == NULL || b == NULL)
    {
        return;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        out->word[i] = a->word[i] | b->word[i];
    }
}

void hs_common_virtio_notify_data_init(hs_common_virtio_notify_data_t *d)
{
    if(d == NULL)
    {
        return;
    }
    memset(d, 0, sizeof(*d));
}

void hs_common_virtio_notify_data_set(hs_common_virtio_notify_data_t *d,
        uint16_t vq_index, uint16_t next_off, bool next_wrap)
{
    if(d == NULL)
    {
        return;
    }
    memset(d, 0, sizeof(*d));
    d->vq_index = vq_index;
    d->next_off = next_off;
    d->next_wrap = next_wrap ? 1u : 0u;
}

void hs_common_virtio_notify_data_get(const hs_common_virtio_notify_data_t *d,
        uint16_t *vq_index, uint16_t *next_off, bool *next_wrap)
{
    if(vq_index != NULL)
    {
        *vq_index = d != NULL ? d->vq_index : 0;
    }
    if(next_off != NULL)
    {
        *next_off = d != NULL ? d->next_off : 0;
    }
    if(next_wrap != NULL)
    {
        *next_wrap = d != NULL ? (d->next_wrap != 0) : false;
    }
}

void hs_common_virtio_seg_init(hs_common_virtio_seg_t *seg)
{
    if(seg == NULL)
    {
        return;
    }
    memset(seg, 0, sizeof(*seg));
}

void hs_common_virtio_seg_set(hs_common_virtio_seg_t *seg, uint64_t addr,
        uint32_t len, bool write)
{
    if(seg == NULL)
    {
        return;
    }
    memset(seg, 0, sizeof(*seg));
    seg->addr = addr;
    seg->len = len;
    seg->write = write ? 1u : 0u;
}

void hs_common_virtio_seg_get(const hs_common_virtio_seg_t *seg,
        uint64_t *addr, uint32_t *len, bool *write)
{
    if(addr != NULL)
    {
        *addr = seg != NULL ? seg->addr : 0;
    }
    if(len != NULL)
    {
        *len = seg != NULL ? seg->len : 0;
    }
    if(write != NULL)
    {
        *write = seg != NULL ? (seg->write != 0) : false;
    }
}

void hs_common_virtio_chain_init(hs_common_virtio_chain_t *chain)
{
    if(chain == NULL)
    {
        return;
    }
    memset(chain, 0, sizeof(*chain));
}

void hs_common_virtio_completion_init(hs_common_virtio_completion_t *completion)
{
    if(completion == NULL)
    {
        return;
    }
    memset(completion, 0, sizeof(*completion));
}

void hs_common_virtio_completion_set(hs_common_virtio_completion_t *completion,
        uint32_t id, uint32_t len, uint32_t ndescs, uint32_t seq, bool has_write)
{
    if(completion == NULL)
    {
        return;
    }
    memset(completion, 0, sizeof(*completion));
    completion->id = id;
    completion->len = len;
    completion->ndescs = ndescs;
    completion->seq = seq;
    completion->has_write = has_write ? 1u : 0u;
}

void hs_common_virtio_completion_get(const hs_common_virtio_completion_t *completion,
        uint32_t *id, uint32_t *len, uint32_t *ndescs, uint32_t *seq, bool *has_write)
{
    if(id != NULL)
    {
        *id = completion != NULL ? completion->id : 0;
    }
    if(len != NULL)
    {
        *len = completion != NULL ? completion->len : 0;
    }
    if(ndescs != NULL)
    {
        *ndescs = completion != NULL ? completion->ndescs : 0;
    }
    if(seq != NULL)
    {
        *seq = completion != NULL ? completion->seq : 0;
    }
    if(has_write != NULL)
    {
        *has_write = completion != NULL ? (completion->has_write != 0) : false;
    }
}

void hs_common_virtio_features_init(hs_common_virtio_features_t *f)
{
    hs_common_virtio_features_zero(f);
}
