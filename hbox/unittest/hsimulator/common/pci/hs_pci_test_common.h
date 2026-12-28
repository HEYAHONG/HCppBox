/*
 * PCI 单元测试公共辅助(静态guest内存/锁/中断/测试设备模型)
 */
#ifndef __HS_PCI_TEST_COMMON_H__
#define __HS_PCI_TEST_COMMON_H__
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

#define HS_PCI_TEST_MEM_SIZE (256u * 1024u)
#define HS_PCI_TEST_CHECK(cond) \
    do { if(!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); return false; } } while(0)

static uint8_t hs_pci_test_mem_buf[HS_PCI_TEST_MEM_SIZE];

typedef struct hs_pci_test_mem
{
    uint8_t *buf;
    size_t size;
    uint32_t read_calls;
    uint32_t write_calls;
    uint64_t last_read_addr;
    uint64_t last_write_addr;
    uint64_t fail_read_addr;
    uint64_t fail_write_addr;
    uint32_t last_write_value;
    uint32_t last_read_len;
    uint32_t last_write_len;
    uint32_t fail_read : 1;
    uint32_t fail_write : 1;
    uint32_t fail_read_at_addr : 1;
    uint32_t fail_write_at_addr : 1;
    uint32_t reserved : 28;
} hs_pci_test_mem_t;

typedef struct hs_pci_test_lock
{
    uint32_t lock_calls;
    uint32_t unlock_calls;
    uint32_t depth;
    uint32_t max_depth;
    uint32_t nested_lock_errors;
    uint32_t unlock_errors;
} hs_pci_test_lock_t;

typedef struct hs_pci_test_intx
{
    hs_pci_test_lock_t *lock;
    uint32_t calls;
    uint32_t rises;
    uint32_t falls;
    uint32_t in_lock_calls;
    uint32_t pin;
    uint32_t level;
    uint32_t last_level;
} hs_pci_test_intx_t;

typedef struct hs_pci_test_msi
{
    uint32_t calls;
    uint64_t last_addr;
    uint32_t last_data;
    uint32_t fail : 1;
    uint32_t reserved : 31;
} hs_pci_test_msi_t;

typedef struct hs_pci_test_host_irq
{
    uint32_t calls;
    uint32_t line;
    uint32_t level;
    uint32_t last_level;
    uint32_t rises[4];
    uint32_t falls[4];
    uint32_t in_lock_calls;
    hs_pci_test_lock_t *lock;
} hs_pci_test_host_irq_t;

typedef struct hs_pci_test_ops_state
{
    uint32_t init_calls;
    uint32_t deinit_calls;
    uint32_t reset_calls;
    uint32_t loop_calls;
    uint32_t config_read_calls;
    uint32_t config_write_calls;
    uint32_t bar_read_calls;
    uint32_t bar_write_calls;
    uint32_t last_config_offset;
    uint32_t last_config_width;
    uint32_t last_config_write_data;
    uint64_t last_bar_offset;
    uint64_t last_bar_write_data;
    uint8_t last_bar_index;
    uint8_t last_bar_width;
    uint64_t bar_read_value;
    uint32_t override_read_value;
    uint32_t fail_init : 1;
    uint32_t override_read : 1;
    uint32_t fail_loop : 1;
    uint32_t fail_reset : 1;
    uint32_t reserved : 28;
} hs_pci_test_ops_state_t;

static inline void hs_pci_test_mem_init(hs_pci_test_mem_t *m)
{
    memset(m, 0, sizeof(*m));
    memset(hs_pci_test_mem_buf, 0, sizeof(hs_pci_test_mem_buf));
    m->buf = hs_pci_test_mem_buf;
    m->size = sizeof(hs_pci_test_mem_buf);
}

static inline bool hs_pci_test_mem_read_cb(hs_common_pci_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len)
{
    hs_pci_test_mem_t *m = (hs_pci_test_mem_t *)mem->usr;
    m->read_calls++;
    m->last_read_addr = addr;
    m->last_read_len = (uint32_t)len;
    if(m->fail_read || (m->fail_read_at_addr && addr == m->fail_read_addr))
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

static inline bool hs_pci_test_mem_write_cb(hs_common_pci_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    hs_pci_test_mem_t *m = (hs_pci_test_mem_t *)mem->usr;
    m->write_calls++;
    m->last_write_addr = addr;
    m->last_write_len = (uint32_t)len;
    if(len >= 4)
    {
        m->last_write_value = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
                              ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    }
    if(m->fail_write || (m->fail_write_at_addr && addr == m->fail_write_addr))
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

static inline hs_common_pci_guest_mem_t hs_pci_test_mem_guest(hs_pci_test_mem_t *m)
{
    hs_common_pci_guest_mem_t g;
    g.read = hs_pci_test_mem_read_cb;
    g.write = hs_pci_test_mem_write_cb;
    g.usr = m;
    return g;
}

static inline void hs_pci_test_lock_cb(hs_common_pci_lock_t *lock)
{
    hs_pci_test_lock_t *l = (hs_pci_test_lock_t *)lock->usr;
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

static inline void hs_pci_test_unlock_cb(hs_common_pci_lock_t *lock)
{
    hs_pci_test_lock_t *l = (hs_pci_test_lock_t *)lock->usr;
    l->unlock_calls++;
    if(l->depth == 0)
    {
        l->unlock_errors++;
        return;
    }
    l->depth--;
}

static inline void hs_pci_test_lock_init(hs_pci_test_lock_t *l)
{
    memset(l, 0, sizeof(*l));
}

static inline hs_common_pci_lock_t hs_pci_test_lock_get(hs_pci_test_lock_t *l)
{
    hs_common_pci_lock_t lock;
    lock.lock = hs_pci_test_lock_cb;
    lock.unlock = hs_pci_test_unlock_cb;
    lock.usr = l;
    return lock;
}

static inline void hs_pci_test_intx_cb(void *usr, hs_common_pci_device_t *dev,
        uint8_t pin, bool level)
{
    (void)dev;
    hs_pci_test_intx_t *i = (hs_pci_test_intx_t *)usr;
    i->calls++;
    if(i->lock != NULL && i->lock->depth != 0)
    {
        i->in_lock_calls++;
    }
    if(level && !i->last_level)
    {
        i->rises++;
    }
    if(!level && i->last_level)
    {
        i->falls++;
    }
    i->pin = pin;
    i->level = level ? 1u : 0u;
    i->last_level = i->level;
}

static inline void hs_pci_test_intx_init(hs_pci_test_intx_t *i, hs_pci_test_lock_t *l)
{
    memset(i, 0, sizeof(*i));
    i->lock = l;
}

static inline bool hs_pci_test_msi_cb(void *usr, hs_common_pci_device_t *dev,
        uint64_t addr, uint32_t data)
{
    (void)dev;
    hs_pci_test_msi_t *m = (hs_pci_test_msi_t *)usr;
    m->calls++;
    m->last_addr = addr;
    m->last_data = data;
    return !m->fail;
}

static inline void hs_pci_test_msi_init(hs_pci_test_msi_t *m)
{
    memset(m, 0, sizeof(*m));
}

static inline void hs_pci_test_host_irq_cb(void *usr, uint8_t line, bool level)
{
    hs_pci_test_host_irq_t *i = (hs_pci_test_host_irq_t *)usr;
    i->calls++;
    if(i->lock != NULL && i->lock->depth != 0)
    {
        i->in_lock_calls++;
    }
    if(level && !i->last_level)
    {
        i->rises[line & 3u]++;
    }
    if(!level && i->last_level)
    {
        i->falls[line & 3u]++;
    }
    i->line = line;
    i->level = level ? 1u : 0u;
    i->last_level = i->level;
}

static inline void hs_pci_test_host_irq_init(hs_pci_test_host_irq_t *i,
        hs_pci_test_lock_t *l)
{
    memset(i, 0, sizeof(*i));
    i->lock = l;
}

static inline hs_common_pci_error_t hs_pci_test_ops_init(hs_common_pci_device_t *dev)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->init_calls++;
    return s->fail_init ? HS_COMMON_PCI_ERR_IO : HS_COMMON_PCI_OK;
}

static inline void hs_pci_test_ops_deinit(hs_common_pci_device_t *dev)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->deinit_calls++;
}

static inline bool hs_pci_test_ops_config_read(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t *value)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->config_read_calls++;
    s->last_config_offset = offset;
    s->last_config_width = width;
    if(s->override_read)
    {
        *value = s->override_read_value;
        return true;
    }
    return false;
}

static inline void hs_pci_test_ops_config_write(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->config_write_calls++;
    s->last_config_offset = offset;
    s->last_config_width = width;
    s->last_config_write_data = data;
}

static inline uint64_t hs_pci_test_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->bar_read_calls++;
    s->last_bar_index = bar;
    s->last_bar_offset = offset;
    s->last_bar_width = width;
    return s->bar_read_value + offset;
}

static inline void hs_pci_test_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->bar_write_calls++;
    s->last_bar_index = bar;
    s->last_bar_offset = offset;
    s->last_bar_width = width;
    s->last_bar_write_data = data;
}

static inline hs_common_pci_error_t hs_pci_test_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->reset_calls++;
    return s->fail_reset ? HS_COMMON_PCI_ERR_IO : HS_COMMON_PCI_OK;
}

static inline hs_common_pci_error_t hs_pci_test_ops_loop(hs_common_pci_device_t *dev)
{
    hs_pci_test_ops_state_t *s = (hs_pci_test_ops_state_t *)dev->usr;
    s->loop_calls++;
    return s->fail_loop ? HS_COMMON_PCI_ERR_IO : HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_pci_test_device_ops =
{
    hs_pci_test_ops_init,
    hs_pci_test_ops_deinit,
    hs_pci_test_ops_config_read,
    hs_pci_test_ops_config_write,
    hs_pci_test_ops_bar_read,
    hs_pci_test_ops_bar_write,
    NULL,
    hs_pci_test_ops_reset,
    hs_pci_test_ops_loop
};

static inline void hs_pci_test_device_cfg_init(hs_common_pci_device_config_t *cfg,
        hs_pci_test_ops_state_t *st, hs_pci_test_mem_t *mem, hs_pci_test_lock_t *lock,
        hs_pci_test_msi_t *msi, hs_pci_test_intx_t *intx)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->ops = &hs_pci_test_device_ops;
    cfg->usr = st;
    if(mem != NULL)
    {
        cfg->mem = hs_pci_test_mem_guest(mem);
    }
    if(lock != NULL)
    {
        cfg->lock = hs_pci_test_lock_get(lock);
    }
    if(msi != NULL)
    {
        cfg->msi_send = hs_pci_test_msi_cb;
        cfg->msi_usr = msi;
    }
    if(intx != NULL)
    {
        cfg->intx = hs_pci_test_intx_cb;
        cfg->intx_usr = intx;
    }
    cfg->config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    cfg->vendor_id = 0x1234;
    cfg->device_id = 0x5678;
    cfg->subsystem_vendor_id = 0x1234;
    cfg->subsystem_id = 0x9abc;
    cfg->revision = 0x01;
    cfg->prog_if = 0;
    cfg->subclass = 0;
    cfg->class_code = 0x0c;
    cfg->header_type = HS_COMMON_PCI_HEADER_TYPE_0;
    cfg->interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
}

static inline uint32_t hs_pci_test_mem_read_u32(uint64_t addr)
{
    return (uint32_t)hs_pci_test_mem_buf[addr] |
           ((uint32_t)hs_pci_test_mem_buf[addr + 1u] << 8) |
           ((uint32_t)hs_pci_test_mem_buf[addr + 2u] << 16) |
           ((uint32_t)hs_pci_test_mem_buf[addr + 3u] << 24);
}

static inline uint64_t hs_pci_test_mem_read_u64(uint64_t addr)
{
    return (uint64_t)hs_pci_test_mem_read_u32(addr) |
           ((uint64_t)hs_pci_test_mem_read_u32(addr + 4u) << 32);
}

static inline void hs_pci_test_mem_write_u32(uint64_t addr, uint32_t v)
{
    hs_pci_test_mem_buf[addr] = (uint8_t)(v & 0xffu);
    hs_pci_test_mem_buf[addr + 1u] = (uint8_t)((v >> 8) & 0xffu);
    hs_pci_test_mem_buf[addr + 2u] = (uint8_t)((v >> 16) & 0xffu);
    hs_pci_test_mem_buf[addr + 3u] = (uint8_t)((v >> 24) & 0xffu);
}

static inline void hs_pci_test_mem_write_u64(uint64_t addr, uint64_t v)
{
    hs_pci_test_mem_write_u32(addr, (uint32_t)(v & 0xffffffffu));
    hs_pci_test_mem_write_u32(addr + 4u, (uint32_t)(v >> 32));
}

static inline hs_common_pci_error_t hs_pci_test_cmd_enable(
        hs_common_pci_device_t *dev, uint16_t bits)
{
    return hs_common_pci_device_config_write(dev, 0x04, 2, bits);
}

static inline hs_common_pci_error_t hs_pci_test_bar_map32(
        hs_common_pci_device_t *dev, uint8_t bar, uint32_t addr)
{
    return hs_common_pci_device_config_write(dev, 0x10u + (uint32_t)bar * 4u, 4, addr);
}

static inline hs_common_pci_error_t hs_pci_test_bar_map64(
        hs_common_pci_device_t *dev, uint8_t bar, uint64_t addr)
{
    hs_common_pci_error_t err = hs_common_pci_device_config_write(dev,
            0x10u + (uint32_t)bar * 4u, 4, (uint32_t)(addr & 0xffffffffu));
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    return hs_common_pci_device_config_write(dev,
            0x10u + (uint32_t)bar * 4u + 4u, 4, (uint32_t)(addr >> 32));
}

#endif
