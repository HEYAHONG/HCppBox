/*
 * virtio 单元测试公共辅助(静态guest内存/锁/IRQ/dummy设备模型)
 */
#ifndef __HS_VIRTIO_TEST_COMMON_H__
#define __HS_VIRTIO_TEST_COMMON_H__
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

#define HS_VIRTIO_TEST_MEM_SIZE (256u * 1024u)
#define HS_VIRTIO_TEST_CHECK(cond) \
    do { if(!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); return false; } } while(0)

static uint8_t hs_virtio_test_mem_buf[HS_VIRTIO_TEST_MEM_SIZE];

typedef struct hs_virtio_test_mem
{
    uint8_t *buf;
    size_t size;
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t read_log_count;
    uint32_t write_log_count;
    uint64_t read_addr_log[96];
    uint32_t read_len_log[96];
    uint64_t write_addr_log[96];
    uint32_t write_len_log[96];
    uint64_t fail_read_addr;
    uint64_t fail_write_addr;
    uint32_t fail_read_at_addr : 1;
    uint32_t fail_write_at_addr : 1;
    uint32_t fail_read_all : 1;
    uint32_t fail_write_all : 1;
} hs_virtio_test_mem_t;

typedef struct hs_virtio_test_lock
{
    uint32_t lock_calls;
    uint32_t unlock_calls;
    uint32_t depth;
    uint32_t max_depth;
    uint32_t nested_lock_errors;
    uint32_t unlock_errors;
} hs_virtio_test_lock_t;

typedef struct hs_virtio_test_irq
{
    hs_virtio_test_lock_t *lock;
    uint32_t calls;
    uint32_t rises;
    uint32_t falls;
    uint32_t irq_in_lock;
    uint32_t level;
    uint32_t last_level;
} hs_virtio_test_irq_t;

static inline void hs_virtio_test_mem_init(hs_virtio_test_mem_t *m)
{
    memset(m, 0, sizeof(*m));
    memset(hs_virtio_test_mem_buf, 0, sizeof(hs_virtio_test_mem_buf));
    m->buf = hs_virtio_test_mem_buf;
    m->size = sizeof(hs_virtio_test_mem_buf);
}

static inline bool hs_virtio_test_mem_read_cb(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len)
{
    hs_virtio_test_mem_t *m = (hs_virtio_test_mem_t *)mem->usr;
    m->read_calls++;
    if(m->read_log_count < 96)
    {
        m->read_addr_log[m->read_log_count] = addr;
        m->read_len_log[m->read_log_count] = (uint32_t)len;
        m->read_log_count++;
    }
    if(m->fail_read_all || (m->fail_read_at_addr && addr == m->fail_read_addr))
    {
        return false;
    }
    if(addr > (uint64_t)m->size || (uint64_t)len > (uint64_t)m->size - addr)
    {
        return false;
    }
    if(len > 0)
    {
        memcpy(buf, m->buf + addr, len);
    }
    return true;
}

static inline bool hs_virtio_test_mem_write_cb(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    hs_virtio_test_mem_t *m = (hs_virtio_test_mem_t *)mem->usr;
    m->write_calls++;
    if(m->write_log_count < 96)
    {
        m->write_addr_log[m->write_log_count] = addr;
        m->write_len_log[m->write_log_count] = (uint32_t)len;
        m->write_log_count++;
    }
    if(m->fail_write_all || (m->fail_write_at_addr && addr == m->fail_write_addr))
    {
        return false;
    }
    if(addr > (uint64_t)m->size || (uint64_t)len > (uint64_t)m->size - addr)
    {
        return false;
    }
    if(len > 0)
    {
        memcpy(m->buf + addr, buf, len);
    }
    return true;
}

static inline void hs_virtio_test_lock_cb(hs_common_virtio_lock_t *lock)
{
    hs_virtio_test_lock_t *l = (hs_virtio_test_lock_t *)lock->usr;
    if(l->depth != 0)
    {
        l->nested_lock_errors++;
    }
    l->depth++;
    if(l->depth > l->max_depth)
    {
        l->max_depth = l->depth;
    }
    l->lock_calls++;
}

static inline void hs_virtio_test_unlock_cb(hs_common_virtio_lock_t *lock)
{
    hs_virtio_test_lock_t *l = (hs_virtio_test_lock_t *)lock->usr;
    l->unlock_calls++;
    if(l->depth == 0)
    {
        l->unlock_errors++;
        return;
    }
    l->depth--;
}

static inline void hs_virtio_test_irq_cb(hs_common_virtio_device_t *dev, bool level)
{
    if(dev == NULL)
    {
        return;
    }
    hs_virtio_test_irq_t *i = (hs_virtio_test_irq_t *)dev->irq_usr;
    i->calls++;
    if(i->lock != NULL && i->lock->depth != 0)
    {
        i->irq_in_lock++;
    }
    if(level && !i->last_level)
    {
        i->rises++;
    }
    if(!level && i->last_level)
    {
        i->falls++;
    }
    i->last_level = level ? 1u : 0u;
    i->level = level ? 1u : 0u;
}

static inline void hs_virtio_test_lock_init(hs_virtio_test_lock_t *l)
{
    memset(l, 0, sizeof(*l));
}

static inline void hs_virtio_test_irq_init(hs_virtio_test_irq_t *i, hs_virtio_test_lock_t *l)
{
    memset(i, 0, sizeof(*i));
    i->lock = l;
}

static inline void hs_virtio_test_mem_store_bytes(hs_virtio_test_mem_t *m, uint64_t addr,
        const void *data, size_t len)
{
    if(addr <= (uint64_t)m->size && (uint64_t)len <= (uint64_t)m->size - addr)
    {
        memcpy(m->buf + addr, data, len);
    }
}

static inline void hs_virtio_test_mem_load_bytes(hs_virtio_test_mem_t *m, uint64_t addr,
        void *data, size_t len)
{
    if(addr <= (uint64_t)m->size && (uint64_t)len <= (uint64_t)m->size - addr)
    {
        memcpy(data, m->buf + addr, len);
    }
}

static inline void hs_virtio_test_mem_store_u8(hs_virtio_test_mem_t *m, uint64_t addr, uint8_t v)
{
    hs_virtio_test_mem_store_bytes(m, addr, &v, 1);
}

static inline uint8_t hs_virtio_test_mem_load_u8(hs_virtio_test_mem_t *m, uint64_t addr)
{
    uint8_t v = 0;
    hs_virtio_test_mem_load_bytes(m, addr, &v, 1);
    return v;
}

static inline void hs_virtio_test_mem_store_u16(hs_virtio_test_mem_t *m, uint64_t addr, uint16_t v)
{
    uint8_t b[2];
    b[0] = (uint8_t)(v & 0xffu);
    b[1] = (uint8_t)(v >> 8);
    hs_virtio_test_mem_store_bytes(m, addr, b, 2);
}

static inline uint16_t hs_virtio_test_mem_load_u16(hs_virtio_test_mem_t *m, uint64_t addr)
{
    uint8_t b[2] = { 0, 0 };
    hs_virtio_test_mem_load_bytes(m, addr, b, 2);
    return (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
}

static inline void hs_virtio_test_mem_store_u32(hs_virtio_test_mem_t *m, uint64_t addr, uint32_t v)
{
    uint8_t b[4];
    b[0] = (uint8_t)(v & 0xffu);
    b[1] = (uint8_t)((v >> 8) & 0xffu);
    b[2] = (uint8_t)((v >> 16) & 0xffu);
    b[3] = (uint8_t)((v >> 24) & 0xffu);
    hs_virtio_test_mem_store_bytes(m, addr, b, 4);
}

static inline uint32_t hs_virtio_test_mem_load_u32(hs_virtio_test_mem_t *m, uint64_t addr)
{
    uint8_t b[4] = { 0, 0, 0, 0 };
    hs_virtio_test_mem_load_bytes(m, addr, b, 4);
    return ((uint32_t)b[0]) | (((uint32_t)b[1]) << 8) |
           (((uint32_t)b[2]) << 16) | (((uint32_t)b[3]) << 24);
}

static inline void hs_virtio_test_mem_store_u64(hs_virtio_test_mem_t *m, uint64_t addr, uint64_t v)
{
    uint8_t b[8];
    for(uint32_t i = 0; i < 8; i++)
    {
        b[i] = (uint8_t)((v >> (8u * i)) & 0xffu);
    }
    hs_virtio_test_mem_store_bytes(m, addr, b, 8);
}

static inline uint64_t hs_virtio_test_mem_load_u64(hs_virtio_test_mem_t *m, uint64_t addr)
{
    uint8_t b[8] = { 0 };
    hs_virtio_test_mem_load_bytes(m, addr, b, 8);
    uint64_t v = 0;
    for(uint32_t i = 0; i < 8; i++)
    {
        v |= ((uint64_t)b[i]) << (8u * i);
    }
    return v;
}

static inline void hs_virtio_test_split_desc(hs_virtio_test_mem_t *m, uint64_t desc_base,
        uint32_t idx, uint64_t addr, uint32_t len, uint16_t flags, uint16_t next)
{
    uint64_t p = desc_base + (uint64_t)idx * 16u;
    hs_virtio_test_mem_store_u64(m, p + 0, addr);
    hs_virtio_test_mem_store_u32(m, p + 8, len);
    hs_virtio_test_mem_store_u16(m, p + 12, flags);
    hs_virtio_test_mem_store_u16(m, p + 14, next);
}

static inline void hs_virtio_test_packed_desc(hs_virtio_test_mem_t *m, uint64_t desc_base,
        uint32_t idx, uint64_t addr, uint32_t len, uint16_t id, uint16_t flags)
{
    uint64_t p = desc_base + (uint64_t)idx * 16u;
    hs_virtio_test_mem_store_u64(m, p + 0, addr);
    hs_virtio_test_mem_store_u32(m, p + 8, len);
    hs_virtio_test_mem_store_u16(m, p + 12, id);
    hs_virtio_test_mem_store_u16(m, p + 14, flags);
}

typedef struct hs_virtio_test_device
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    hs_virtio_test_mem_t *mem;
    hs_virtio_test_lock_t *lock;
    hs_virtio_test_irq_t *irq;
    uint32_t version;
    uint32_t max_sizes[HS_COMMON_VIRTIO_QUEUE_MAX];
    uint8_t config_space[128];
    hs_common_virtio_features_t dynamic_features;
    uint32_t init_calls;
    uint32_t deinit_calls;
    uint32_t reset_calls;
    uint32_t last_reset_legacy;
    uint32_t queue_reset_calls;
    uint32_t last_queue_reset_index;
    uint32_t queue_notify_calls;
    uint32_t last_notify_index;
    hs_common_virtio_notify_data_t last_notify;
    uint32_t loop_calls;
    uint32_t config_read_calls;
    uint32_t config_write_calls;
    uint32_t last_config_read_offset;
    uint32_t last_config_read_len;
    uint32_t last_config_write_offset;
    uint32_t last_config_write_len;
    uint32_t last_config_legacy_native;
    uint32_t suspend_ready_calls;
    uint32_t last_suspend_arg;
    hs_common_virtio_suspend_result_t suspend_result;
    hs_common_virtio_error_t init_result;
    hs_common_virtio_error_t features_result;
    hs_common_virtio_error_t validate_result;
    hs_common_virtio_error_t notify_result;
    hs_common_virtio_error_t queue_reset_result;
    hs_common_virtio_error_t loop_result;
    struct
    {
        uint32_t fail_config_read : 1;
        uint32_t fail_config_write : 1;
        uint32_t use_dynamic_features : 1;
    } flags;
    void *user_ctx;
} hs_virtio_test_device_t;

static inline hs_common_virtio_error_t hs_virtio_test_dummy_init(
        hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->init_calls++;
    return m->init_result;
}

static inline void hs_virtio_test_dummy_deinit(hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_error_t hs_virtio_test_dummy_get_features(
        hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    if(m->features_result != HS_COMMON_VIRTIO_OK)
    {
        return m->features_result;
    }
    *out = m->flags.use_dynamic_features ? m->dynamic_features : m->ops.device_features;
    return HS_COMMON_VIRTIO_OK;
}

static inline hs_common_virtio_error_t hs_virtio_test_dummy_validate_features(
        hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)guest;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    return m->validate_result;
}

static inline bool hs_virtio_test_dummy_config_read(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->config_read_calls++;
    m->last_config_read_offset = offset;
    m->last_config_read_len = (uint32_t)len;
    m->last_config_legacy_native = legacy_native ? 1u : 0u;
    if(m->flags.fail_config_read)
    {
        return false;
    }
    if(offset + len <= sizeof(m->config_space))
    {
        memcpy(buf, m->config_space + offset, len);
    }
    return true;
}

static inline bool hs_virtio_test_dummy_config_write(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->config_write_calls++;
    m->last_config_write_offset = offset;
    m->last_config_write_len = (uint32_t)len;
    m->last_config_legacy_native = legacy_native ? 1u : 0u;
    if(m->flags.fail_config_write)
    {
        return false;
    }
    if(offset + len <= sizeof(m->config_space))
    {
        memcpy(m->config_space + offset, buf, len);
    }
    return true;
}

static inline hs_common_virtio_error_t hs_virtio_test_dummy_queue_notify(
        hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->queue_notify_calls++;
    m->last_notify_index = queue_index;
    if(notify != NULL)
    {
        m->last_notify = *notify;
    }
    return m->notify_result;
}

static inline hs_common_virtio_error_t hs_virtio_test_dummy_queue_reset(
        hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->queue_reset_calls++;
    m->last_queue_reset_index = queue_index;
    return m->queue_reset_result;
}

static inline hs_common_virtio_suspend_result_t hs_virtio_test_dummy_suspend_ready(
        hs_common_virtio_device_t *dev, bool suspend)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->suspend_ready_calls++;
    m->last_suspend_arg = suspend ? 1u : 0u;
    return m->suspend_result;
}

static inline void hs_virtio_test_dummy_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->reset_calls++;
    m->last_reset_legacy = legacy ? 1u : 0u;
}

static inline hs_common_virtio_error_t hs_virtio_test_dummy_loop(
        hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    m->loop_calls++;
    return m->loop_result;
}

static inline void hs_virtio_test_device_setup(hs_virtio_test_device_t *m,
        hs_virtio_test_mem_t *mem, hs_virtio_test_lock_t *lock, hs_virtio_test_irq_t *irq,
        uint32_t version, uint32_t queue_count, uint32_t max_size)
{
    memset(m, 0, sizeof(*m));
    m->mem = mem;
    m->lock = lock;
    m->irq = irq;
    m->version = version;
    if(irq != NULL)
    {
        irq->lock = lock;
    }
    hs_common_virtio_device_ops_init(&m->ops);
    hs_common_virtio_device_ops_set_identity(&m->ops,
            (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_NET,
            HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID,
            HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_QUEUE_MAX; i++)
    {
        m->max_sizes[i] = max_size;
    }
    hs_common_virtio_device_ops_set_capacity(&m->ops, 0, queue_count, m->max_sizes);
    hs_common_virtio_device_ops_set_lifecycle_callbacks(&m->ops,
            hs_virtio_test_dummy_init, hs_virtio_test_dummy_deinit,
            hs_virtio_test_dummy_reset, hs_virtio_test_dummy_loop, NULL);
    hs_common_virtio_device_ops_set_config_callbacks(&m->ops, NULL,
            hs_virtio_test_dummy_config_read, hs_virtio_test_dummy_config_write);
    hs_common_virtio_device_ops_set_queue_callbacks(&m->ops, NULL, NULL,
            hs_virtio_test_dummy_queue_notify, hs_virtio_test_dummy_queue_reset);
    m->notify_result = HS_COMMON_VIRTIO_OK;
    m->queue_reset_result = HS_COMMON_VIRTIO_OK;
    m->loop_result = HS_COMMON_VIRTIO_OK;
    m->init_result = HS_COMMON_VIRTIO_OK;
    m->features_result = HS_COMMON_VIRTIO_OK;
    m->validate_result = HS_COMMON_VIRTIO_OK;
    m->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
}

static inline hs_common_virtio_error_t hs_virtio_test_device_init(hs_virtio_test_device_t *m)
{
    hs_common_virtio_device_config_t cfg;
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_device_config_init(&cfg);
    hs_common_virtio_guest_mem_init(&mem);
    hs_common_virtio_guest_mem_set_callbacks(&mem,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, m->mem);
    hs_common_virtio_lock_init(&lock);
    if(m->lock != NULL)
    {
        hs_common_virtio_lock_set_callbacks(&lock,
                hs_virtio_test_lock_cb, hs_virtio_test_unlock_cb, m->lock);
    }
    hs_common_virtio_device_config_set_ops(&cfg, &m->ops, m);
    hs_common_virtio_device_config_set_io(&cfg, &mem, &lock,
            m->irq != NULL ? hs_virtio_test_irq_cb : NULL, m->irq);
    hs_common_virtio_device_config_set_transport_version(&cfg, m->version);
    return hs_common_virtio_device_init(&m->base, &cfg);
}

static inline hs_common_virtio_error_t hs_virtio_test_device_init_mmio(hs_virtio_test_device_t *m)
{
    return hs_common_virtio_mmio_init(&m->mmio, &m->base, m->version);
}

static inline hs_common_virtio_error_t hs_virtio_test_device_negotiate_modern(
        hs_virtio_test_device_t *m, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_error_t err;
    err = hs_common_virtio_device_status_write(&m->base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_device_status_write(&m->base, HS_COMMON_VIRTIO_STATUS_DRIVER);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(guest != NULL)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
        {
            err = hs_common_virtio_device_driver_features_write(&m->base, i, guest->word[i]);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    err = hs_common_virtio_device_status_write(&m->base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_device_status_write(&m->base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
}

static inline hs_common_virtio_queue_t *hs_virtio_test_queue_split(hs_virtio_test_device_t *m,
        uint32_t index, uint32_t size, uint64_t desc, uint64_t avail, uint64_t used)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&m->base, index);
    if(q == NULL)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_set_size_locked(q, size) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_set_desc_addr_locked(q, desc) != HS_COMMON_VIRTIO_OK ||
       hs_common_virtio_queue_set_driver_addr_locked(q, avail) != HS_COMMON_VIRTIO_OK ||
       hs_common_virtio_queue_set_device_addr_locked(q, used) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_enable_locked(q) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    return q;
}

static inline hs_common_virtio_queue_t *hs_virtio_test_queue_packed(hs_virtio_test_device_t *m,
        uint32_t index, uint32_t size, uint64_t desc, uint64_t driver, uint64_t device)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&m->base, index);
    if(q == NULL)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_set_size_locked(q, size) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_set_desc_addr_locked(q, desc) != HS_COMMON_VIRTIO_OK ||
       hs_common_virtio_queue_set_driver_addr_locked(q, driver) != HS_COMMON_VIRTIO_OK ||
       hs_common_virtio_queue_set_device_addr_locked(q, device) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    if(hs_common_virtio_queue_enable_locked(q) != HS_COMMON_VIRTIO_OK)
    {
        return NULL;
    }
    return q;
}

static inline hs_common_virtio_features_t hs_virtio_test_features(uint32_t bit_a,
        uint32_t bit_b, uint32_t bit_c, uint32_t bit_d)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    if(bit_a != 0xffffffffu) hs_common_virtio_feature_set(&f, bit_a);
    if(bit_b != 0xffffffffu) hs_common_virtio_feature_set(&f, bit_b);
    if(bit_c != 0xffffffffu) hs_common_virtio_feature_set(&f, bit_c);
    if(bit_d != 0xffffffffu) hs_common_virtio_feature_set(&f, bit_d);
    return f;
}

static inline void hs_virtio_test_mem_set_u16_native(hs_virtio_test_mem_t *m,
        uint64_t addr, uint16_t v, bool legacy_native)
{
    uint8_t b[2];
    hs_common_virtio_encode_u16(b, v, legacy_native);
    hs_virtio_test_mem_store_bytes(m, addr, b, 2);
}

static inline uint16_t hs_virtio_test_mem_get_u16_native(hs_virtio_test_mem_t *m,
        uint64_t addr, bool legacy_native)
{
    uint8_t b[2] = { 0, 0 };
    hs_virtio_test_mem_load_bytes(m, addr, b, 2);
    return hs_common_virtio_decode_u16(b, legacy_native);
}

static inline void hs_virtio_test_mem_set_u32_native(hs_virtio_test_mem_t *m,
        uint64_t addr, uint32_t v, bool legacy_native)
{
    uint8_t b[4];
    hs_common_virtio_encode_u32(b, v, legacy_native);
    hs_virtio_test_mem_store_bytes(m, addr, b, 4);
}

static inline uint32_t hs_virtio_test_mem_get_u32_native(hs_virtio_test_mem_t *m,
        uint64_t addr, bool legacy_native)
{
    uint8_t b[4] = { 0, 0, 0, 0 };
    hs_virtio_test_mem_load_bytes(m, addr, b, 4);
    return hs_common_virtio_decode_u32(b, legacy_native);
}

typedef struct hs_virtio_test_fixture
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_device_t dev;
    hs_common_virtio_queue_t *q;
} hs_virtio_test_fixture_t;

static inline bool hs_virtio_test_fixture_init_full(hs_virtio_test_fixture_t *f,
        uint32_t version, const hs_common_virtio_features_t *offer,
        const hs_common_virtio_features_t *accept, bool packed, uint32_t qsize)
{
    hs_virtio_test_mem_init(&f->mem);
    hs_virtio_test_lock_init(&f->lock);
    hs_virtio_test_irq_init(&f->irq, &f->lock);
    hs_virtio_test_device_setup(&f->dev, &f->mem, &f->lock, &f->irq,
            version, 1, qsize < 4 ? 4 : qsize);
    if(offer != NULL)
    {
        f->dev.ops.device_features = *offer;
    }
    if(hs_virtio_test_device_init(&f->dev) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    if(version != HS_COMMON_VIRTIO_MMIO_VERSION_1)
    {
        hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
        if(accept != NULL)
        {
            for(uint32_t bit = 0; bit < HS_COMMON_VIRTIO_FEATURE_BITS; bit++)
            {
                if(bit != HS_COMMON_VIRTIO_F_VERSION_1 && hs_common_virtio_feature_test(accept, bit))
                {
                    hs_common_virtio_feature_set(&guest, bit);
                }
            }
        }
        if(hs_virtio_test_device_negotiate_modern(&f->dev, &guest) != HS_COMMON_VIRTIO_OK)
        {
            return false;
        }
    }
    if(packed)
    {
        f->q = hs_virtio_test_queue_packed(&f->dev, 0, qsize, 0x1000, 0x2000, 0x3000);
    }
    else
    {
        f->q = hs_virtio_test_queue_split(&f->dev, 0, qsize, 0x1000, 0x2000, 0x3000);
    }
    return f->q != NULL;
}

static inline bool hs_virtio_test_fixture_init(hs_virtio_test_fixture_t *f,
        bool packed, uint32_t qsize)
{
    hs_common_virtio_features_t zero;
    hs_common_virtio_features_zero(&zero);
    return hs_virtio_test_fixture_init_full(f, HS_COMMON_VIRTIO_MMIO_VERSION_2,
            &zero, &zero, packed, qsize);
}

static inline void hs_virtio_test_fixture_finish(hs_virtio_test_fixture_t *f)
{
    hs_common_virtio_device_deinit(&f->dev.base);
}

static inline void hs_virtio_test_split_avail(hs_virtio_test_mem_t *m, uint16_t idx)
{
    hs_virtio_test_mem_store_u16(m, 0x2002, idx);
}

static inline void hs_virtio_test_split_ring(hs_virtio_test_mem_t *m, uint32_t slot, uint16_t head)
{
    hs_virtio_test_mem_store_u16(m, 0x2004 + 2u * slot, head);
}

static inline void hs_virtio_test_split_set_used_idx(hs_virtio_test_mem_t *m, uint16_t idx)
{
    hs_virtio_test_mem_store_u16(m, 0x3002, idx);
}

static inline uint16_t hs_virtio_test_split_get_used_idx(const hs_virtio_test_mem_t *m)
{
    return hs_virtio_test_mem_load_u16((hs_virtio_test_mem_t *)m, 0x3002);
}

#endif // __HS_VIRTIO_TEST_COMMON_H__
