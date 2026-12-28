#ifndef __HS_USB_TEST_COMMON_H__
#define __HS_USB_TEST_COMMON_H__
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

#define HS_USB_TEST_MEM_SIZE (256u * 1024u)
#define HS_USB_TEST_CHECK(cond) \
    do { if(!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); return false; } } while(0)

static uint8_t hs_usb_test_mem_buf[HS_USB_TEST_MEM_SIZE];

typedef struct hs_usb_test_mem
{
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t fail_read : 1;
    uint32_t fail_write : 1;
    uint32_t reserved : 30;
} hs_usb_test_mem_t;

typedef struct hs_usb_test_lock
{
    uint32_t lock_calls;
    uint32_t unlock_calls;
    uint32_t depth;
    uint32_t max_depth;
    uint32_t nested_errors;
    uint32_t unlock_errors;
} hs_usb_test_lock_t;

typedef struct hs_usb_test_irq
{
    uint32_t calls;
    uint32_t rises;
    uint32_t falls;
    uint32_t level;
} hs_usb_test_irq_t;

static inline void hs_usb_test_mem_init(hs_usb_test_mem_t *m)
{
    memset(m, 0, sizeof(*m));
    memset(hs_usb_test_mem_buf, 0, sizeof(hs_usb_test_mem_buf));
}

static inline bool hs_usb_test_mem_read_cb(void *usr, uint64_t addr, uint8_t *buf, size_t len)
{
    hs_usb_test_mem_t *m = (hs_usb_test_mem_t *)usr;
    m->read_calls++;
    if(m->fail_read)
    {
        return false;
    }
    if(addr > HS_USB_TEST_MEM_SIZE || (uint64_t)len > (uint64_t)HS_USB_TEST_MEM_SIZE - addr)
    {
        return false;
    }
    if(len != 0)
    {
        memcpy(buf, hs_usb_test_mem_buf + addr, len);
    }
    return true;
}

static inline bool hs_usb_test_mem_write_cb(void *usr, uint64_t addr, const uint8_t *buf, size_t len)
{
    hs_usb_test_mem_t *m = (hs_usb_test_mem_t *)usr;
    m->write_calls++;
    if(m->fail_write)
    {
        return false;
    }
    if(addr > HS_USB_TEST_MEM_SIZE || (uint64_t)len > (uint64_t)HS_USB_TEST_MEM_SIZE - addr)
    {
        return false;
    }
    if(len != 0)
    {
        memcpy(hs_usb_test_mem_buf + addr, buf, len);
    }
    return true;
}

static inline hs_common_usb_guest_mem_t hs_usb_test_guest_mem(hs_usb_test_mem_t *m)
{
    hs_common_usb_guest_mem_t g;
    g.read = hs_usb_test_mem_read_cb;
    g.write = hs_usb_test_mem_write_cb;
    g.usr = m;
    return g;
}

static inline void hs_usb_test_mem_write_le16(uint64_t addr, uint16_t v)
{
    hs_usb_test_mem_buf[addr] = (uint8_t)(v & 0xffu);
    hs_usb_test_mem_buf[addr + 1] = (uint8_t)((v >> 8) & 0xffu);
}

static inline void hs_usb_test_mem_write_le32(uint64_t addr, uint32_t v)
{
    hs_usb_test_mem_buf[addr] = (uint8_t)(v & 0xffu);
    hs_usb_test_mem_buf[addr + 1] = (uint8_t)((v >> 8) & 0xffu);
    hs_usb_test_mem_buf[addr + 2] = (uint8_t)((v >> 16) & 0xffu);
    hs_usb_test_mem_buf[addr + 3] = (uint8_t)((v >> 24) & 0xffu);
}

static inline void hs_usb_test_mem_write_le64(uint64_t addr, uint64_t v)
{
    hs_usb_test_mem_write_le32(addr, (uint32_t)v);
    hs_usb_test_mem_write_le32(addr + 4, (uint32_t)(v >> 32));
}

static inline void hs_usb_test_lock_init(hs_usb_test_lock_t *l)
{
    memset(l, 0, sizeof(*l));
}

static inline void hs_usb_test_lock_cb(hs_common_usb_lock_t *lock)
{
    hs_usb_test_lock_t *l = (hs_usb_test_lock_t *)lock->usr;
    if(l->depth != 0)
    {
        l->nested_errors++;
    }
    l->depth++;
    if(l->depth > l->max_depth)
    {
        l->max_depth = l->depth;
    }
    l->lock_calls++;
}

static inline void hs_usb_test_unlock_cb(hs_common_usb_lock_t *lock)
{
    hs_usb_test_lock_t *l = (hs_usb_test_lock_t *)lock->usr;
    l->unlock_calls++;
    if(l->depth == 0)
    {
        l->unlock_errors++;
        return;
    }
    l->depth--;
}

static inline void hs_usb_test_lock_get(hs_usb_test_lock_t *l, hs_common_usb_lock_t *out)
{
    out->lock = hs_usb_test_lock_cb;
    out->unlock = hs_usb_test_unlock_cb;
    out->usr = l;
}

static inline void hs_usb_test_irq_init(hs_usb_test_irq_t *irq)
{
    memset(irq, 0, sizeof(*irq));
}

static inline void hs_usb_test_irq_cb(void *usr, bool level)
{
    hs_usb_test_irq_t *irq = (hs_usb_test_irq_t *)usr;
    irq->calls++;
    irq->level = level ? 1u : 0u;
    if(level)
    {
        irq->rises++;
    }
    else
    {
        irq->falls++;
    }
}

#endif
