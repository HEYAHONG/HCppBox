#ifndef __HS_VIRTIO_DEVICE_TEST_COMMON_H__
#define __HS_VIRTIO_DEVICE_TEST_COMMON_H__
#include "hs_virtio_test_common.h"
#include <initializer_list>

static inline hs_common_virtio_guest_mem_t hs_vt_mem_get(hs_virtio_test_mem_t *m)
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_guest_mem_init(&mem);
    hs_common_virtio_guest_mem_set_callbacks(&mem,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, m);
    return mem;
}

static inline hs_common_virtio_lock_t hs_vt_lock_get(hs_virtio_test_lock_t *l)
{
    hs_common_virtio_lock_t lock;
    hs_common_virtio_lock_init(&lock);
    hs_common_virtio_lock_set_callbacks(&lock,
            hs_virtio_test_lock_cb, hs_virtio_test_unlock_cb, l);
    return lock;
}

typedef struct hs_vt_env
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
} hs_vt_env_t;

#define HS_VT_ENV_RUNTIME_INIT(rt, env, ver) \
    do { \
        memset(&(rt), 0, sizeof(rt)); \
        (rt).mem = hs_vt_mem_get(&(env).mem); \
        (rt).lock = hs_vt_lock_get(&(env).lock); \
        (rt).irq = hs_virtio_test_irq_cb; \
        (rt).irq_usr = &(env).irq; \
        (rt).transport_version = (ver); \
    } while(0)

static inline void hs_vt_env_init(hs_vt_env_t *env)
{
    hs_virtio_test_mem_init(&env->mem);
    hs_virtio_test_lock_init(&env->lock);
    hs_virtio_test_irq_init(&env->irq, &env->lock);
}

static inline uint32_t hs_vt_mmio_read(hs_common_virtio_mmio_t *mmio, uint32_t off)
{
    return hs_common_virtio_mmio_bus_read(mmio, off, 4);
}

static inline void hs_vt_mmio_write(hs_common_virtio_mmio_t *mmio, uint32_t off,
        uint32_t data)
{
    hs_common_virtio_mmio_bus_write(mmio, off, 4, data);
}

static inline hs_common_virtio_features_t hs_vt_features(
        std::initializer_list<uint32_t> bits)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    for(uint32_t bit : bits)
    {
        hs_common_virtio_feature_set(&f, bit);
    }
    return f;
}

static inline hs_common_virtio_error_t hs_vt_negotiate_modern(
        hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest_in)
{
    hs_common_virtio_features_t guest;
    if(guest_in != NULL)
    {
        guest = *guest_in;
    }
    else
    {
        hs_common_virtio_features_zero(&guest);
    }
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_error_t err;
    err = hs_common_virtio_device_status_write(dev, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    err = hs_common_virtio_device_status_write(dev, HS_COMMON_VIRTIO_STATUS_DRIVER);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        err = hs_common_virtio_device_driver_features_write(dev, i, guest.word[i]);
        if(err != HS_COMMON_VIRTIO_OK) return err;
    }
    err = hs_common_virtio_device_status_write(dev, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    if(err != HS_COMMON_VIRTIO_OK) return err;
    return hs_common_virtio_device_status_write(dev, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
}

static inline hs_common_virtio_error_t hs_vt_negotiate_host(
        hs_common_virtio_device_t *dev)
{
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(dev);
    hs_common_virtio_features_t guest;
    if(hf != NULL) guest = *hf; else hs_common_virtio_features_zero(&guest);
    return hs_vt_negotiate_modern(dev, &guest);
}

static inline hs_common_virtio_error_t hs_vt_negotiate_split(
        hs_common_virtio_device_t *dev, std::initializer_list<uint32_t> extra)
{
    hs_common_virtio_features_t guest = hs_vt_features(extra);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    return hs_vt_negotiate_modern(dev, &guest);
}

static inline void hs_vt_legacy_guest_features(hs_common_virtio_device_t *dev,
        uint32_t word0)
{
    hs_common_virtio_device_lock(dev);
    dev->guest_features.word[0] = word0 & dev->host_features.word[0];
    for(uint32_t i = 1; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        dev->guest_features.word[i] = 0;
    }
    if(dev->ops != NULL && dev->ops->features_commit != NULL)
    {
        dev->ops->features_commit(dev, true);
    }
    hs_common_virtio_device_queues_refresh_locked(dev);
    hs_common_virtio_device_unlock_and_flush(dev);
}

static inline hs_common_virtio_error_t hs_vt_queue_setup_split_err(
        hs_common_virtio_device_t *dev, uint32_t index, uint32_t size,
        uint64_t desc, uint64_t avail, uint64_t used)
{
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(dev, index);
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_ERR_QUEUE;
    if(q != NULL)
    {
        err = hs_common_virtio_queue_set_size_locked(q, size);
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_desc_addr_locked(q, desc);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_driver_addr_locked(q, avail);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_device_addr_locked(q, used);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_enable_locked(q);
        }
    }
    hs_common_virtio_device_unlock_and_flush(dev);
    return err;
}

static inline hs_common_virtio_queue_t *hs_vt_queue_setup_split(
        hs_common_virtio_device_t *dev, uint32_t index, uint32_t size,
        uint64_t desc, uint64_t avail, uint64_t used)
{
    return hs_vt_queue_setup_split_err(dev, index, size, desc, avail, used) ==
            HS_COMMON_VIRTIO_OK ?
            hs_common_virtio_device_queue_get(dev, index) : NULL;
}

static inline hs_common_virtio_queue_t *hs_vt_queue_setup_packed(
        hs_common_virtio_device_t *dev, uint32_t index, uint32_t size,
        uint64_t desc, uint64_t driver, uint64_t device)
{
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(dev, index);
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_ERR_QUEUE;
    if(q != NULL)
    {
        err = hs_common_virtio_queue_set_size_locked(q, size);
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_desc_addr_locked(q, desc);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_driver_addr_locked(q, driver);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_set_device_addr_locked(q, device);
        }
        if(err == HS_COMMON_VIRTIO_OK)
        {
            err = hs_common_virtio_queue_enable_locked(q);
        }
    }
    hs_common_virtio_device_unlock_and_flush(dev);
    return err == HS_COMMON_VIRTIO_OK ?
            hs_common_virtio_device_queue_get(dev, index) : NULL;
}

static inline hs_common_virtio_queue_t *hs_vt_queue_setup_legacy(
        hs_common_virtio_device_t *dev, uint32_t index, uint32_t size,
        uint32_t pfn, uint32_t align, uint32_t page_size)
{
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queue_refresh_locked(dev, index);
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(dev, index);
    hs_common_virtio_error_t err = HS_COMMON_VIRTIO_ERR_QUEUE;
    if(q != NULL)
    {
        q->size = size;
        q->legacy_align = align;
        q->flags.legacy = 1;
        q->flags.packed = 0;
        err = hs_common_virtio_queue_legacy_activate_locked(q, pfn, page_size);
    }
    hs_common_virtio_device_unlock_and_flush(dev);
    return err == HS_COMMON_VIRTIO_OK ?
            hs_common_virtio_device_queue_get(dev, index) : NULL;
}

static inline void hs_vt_split_publish(hs_virtio_test_mem_t *m, uint64_t avail_base,
        uint64_t used_base, uint32_t slot, uint16_t head, uint16_t new_idx);
static inline uint16_t hs_vt_split_used_idx(const hs_virtio_test_mem_t *m,
        uint64_t used_base);
static inline uint32_t hs_vt_split_used_id(const hs_virtio_test_mem_t *m,
        uint64_t used_base, uint32_t slot);
static inline uint32_t hs_vt_split_used_len(const hs_virtio_test_mem_t *m,
        uint64_t used_base, uint32_t slot);

#define HS_VT_Q0_DESC 0x1000u
#define HS_VT_Q0_AVAIL 0x2000u
#define HS_VT_Q0_USED 0x3000u
#define HS_VT_Q1_DESC 0x4000u
#define HS_VT_Q1_AVAIL 0x5000u
#define HS_VT_Q1_USED 0x6000u
#define HS_VT_Q2_DESC 0x7000u
#define HS_VT_Q2_AVAIL 0x8000u
#define HS_VT_Q2_USED 0x9000u
#define HS_VT_Q3_DESC 0xa000u
#define HS_VT_Q3_AVAIL 0xb000u
#define HS_VT_Q3_USED 0xc000u
#define HS_VT_Q4_DESC 0xd000u
#define HS_VT_Q4_AVAIL 0xe000u
#define HS_VT_Q4_USED 0xf000u

static inline uint64_t hs_vt_q_base(uint32_t index, uint32_t kind)
{
    static const uint64_t bases[5][3] = {
        { HS_VT_Q0_DESC, HS_VT_Q0_AVAIL, HS_VT_Q0_USED },
        { HS_VT_Q1_DESC, HS_VT_Q1_AVAIL, HS_VT_Q1_USED },
        { HS_VT_Q2_DESC, HS_VT_Q2_AVAIL, HS_VT_Q2_USED },
        { HS_VT_Q3_DESC, HS_VT_Q3_AVAIL, HS_VT_Q3_USED },
        { HS_VT_Q4_DESC, HS_VT_Q4_AVAIL, HS_VT_Q4_USED },
    };
    return index < 5 ? bases[index][kind] : 0;
}

static inline hs_common_virtio_queue_t *hs_vt_q_setup_split(
        hs_common_virtio_device_t *dev, uint32_t index, uint32_t size)
{
    return hs_vt_queue_setup_split(dev, index, size, hs_vt_q_base(index, 0),
            hs_vt_q_base(index, 1), hs_vt_q_base(index, 2));
}

static inline void hs_vt_q_split_publish(hs_virtio_test_mem_t *m, uint32_t index,
        uint32_t slot, uint16_t head, uint16_t new_idx)
{
    hs_vt_split_publish(m, hs_vt_q_base(index, 1), hs_vt_q_base(index, 2),
            slot, head, new_idx);
}

static inline uint16_t hs_vt_q_used_idx(const hs_virtio_test_mem_t *m, uint32_t index)
{
    return hs_vt_split_used_idx(m, hs_vt_q_base(index, 2));
}

static inline uint32_t hs_vt_q_used_id(const hs_virtio_test_mem_t *m, uint32_t index,
        uint32_t slot)
{
    return hs_vt_split_used_id(m, hs_vt_q_base(index, 2), slot);
}

static inline uint32_t hs_vt_q_used_len(const hs_virtio_test_mem_t *m, uint32_t index,
        uint32_t slot)
{
    return hs_vt_split_used_len(m, hs_vt_q_base(index, 2), slot);
}

static inline void hs_vt_notify_raw(hs_common_virtio_device_t *dev, uint32_t raw)
{
    hs_common_virtio_device_lock(dev);
    hs_common_virtio_device_queue_notify_locked(dev, raw);
    hs_common_virtio_device_unlock_and_flush(dev);
}

static inline void hs_vt_notify(hs_common_virtio_device_t *dev, uint32_t vq_index)
{
    hs_vt_notify_raw(dev, vq_index & 0xffffu);
}

static inline hs_common_virtio_error_t hs_vt_loop(hs_common_virtio_device_t *dev)
{
    return hs_common_virtio_device_loop(dev);
}

static inline void hs_vt_mmio_queue_reset(hs_common_virtio_mmio_t *mmio, uint32_t index)
{
    hs_vt_mmio_write(mmio, 0x030u, index);
    hs_vt_mmio_write(mmio, 0x0c0u, 1u);
    (void)hs_common_virtio_mmio_loop(mmio);
}

static inline void hs_vt_split_desc(hs_virtio_test_mem_t *m, uint64_t desc_base,
        uint32_t idx, uint64_t addr, uint32_t len, uint16_t flags, uint16_t next)
{
    hs_virtio_test_split_desc(m, desc_base, idx, addr, len, flags, next);
}

static inline void hs_vt_split_publish(hs_virtio_test_mem_t *m, uint64_t avail_base,
        uint64_t used_base, uint32_t slot, uint16_t head, uint16_t new_idx)
{
    hs_virtio_test_mem_store_u16(m, avail_base + 4u + 2u * slot, head);
    hs_virtio_test_mem_store_u16(m, avail_base + 2u, new_idx);
    (void)used_base;
}

static inline uint16_t hs_vt_split_used_idx(const hs_virtio_test_mem_t *m,
        uint64_t used_base)
{
    return hs_virtio_test_mem_load_u16((hs_virtio_test_mem_t *)m, used_base + 2u);
}

static inline uint32_t hs_vt_split_used_id(const hs_virtio_test_mem_t *m,
        uint64_t used_base, uint32_t slot)
{
    return hs_virtio_test_mem_load_u32((hs_virtio_test_mem_t *)m,
            used_base + 4u + 8u * slot);
}

static inline uint32_t hs_vt_split_used_len(const hs_virtio_test_mem_t *m,
        uint64_t used_base, uint32_t slot)
{
    return hs_virtio_test_mem_load_u32((hs_virtio_test_mem_t *)m,
            used_base + 8u + 8u * slot);
}

static inline void hs_vt_packed_avail(hs_virtio_test_mem_t *m, uint64_t desc_base,
        uint32_t idx, uint64_t addr, uint32_t len, uint16_t id, uint16_t flags,
        bool wrap)
{
    uint16_t f = flags & (uint16_t)~(HS_COMMON_VIRTIO_DESC_F_AVAIL |
            HS_COMMON_VIRTIO_DESC_F_USED);
    if(wrap)
    {
        f |= HS_COMMON_VIRTIO_DESC_F_AVAIL;
    }
    else
    {
        f |= HS_COMMON_VIRTIO_DESC_F_USED;
    }
    hs_virtio_test_packed_desc(m, desc_base, idx, addr, len, id, f);
}

static inline uint16_t hs_vt_packed_flags(const hs_virtio_test_mem_t *m,
        uint64_t desc_base, uint32_t idx)
{
    return hs_virtio_test_mem_load_u16((hs_virtio_test_mem_t *)m,
            desc_base + 16u * idx + 14u);
}

static inline uint32_t hs_vt_packed_len(const hs_virtio_test_mem_t *m,
        uint64_t desc_base, uint32_t idx)
{
    return hs_virtio_test_mem_load_u32((hs_virtio_test_mem_t *)m,
            desc_base + 16u * idx + 8u);
}

static inline uint16_t hs_vt_packed_id(const hs_virtio_test_mem_t *m,
        uint64_t desc_base, uint32_t idx)
{
    return hs_virtio_test_mem_load_u16((hs_virtio_test_mem_t *)m,
        desc_base + 16u * idx + 12u);
}

#endif // __HS_VIRTIO_DEVICE_TEST_COMMON_H__
