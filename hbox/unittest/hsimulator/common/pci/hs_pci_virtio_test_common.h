/*
 * virtio-pci 单元测试公共辅助（最小 dummy virtio 设备）
 */
#ifndef __HS_PCI_VIRTIO_TEST_COMMON_H__
#define __HS_PCI_VIRTIO_TEST_COMMON_H__
#include "hs_pci_test_common.h"

typedef struct hs_pci_virtio_test_state
{
    uint32_t init_calls;
    uint32_t deinit_calls;
    uint32_t loop_calls;
    uint32_t notify_calls;
    uint32_t config_read_calls;
    uint32_t config_write_calls;
    uint32_t last_notify_queue;
    uint32_t last_notify_vq_index;
    uint32_t last_notify_next_off;
    uint32_t last_notify_next_wrap;
    uint8_t config[16];
    uint32_t fill_config : 1;
    uint32_t fail_init : 1;
    uint32_t loop_raise_irq : 1;
    uint32_t reserved : 29;
} hs_pci_virtio_test_state_t;

static hs_pci_virtio_test_state_t hs_pci_virtio_test_state;
static bool hs_pci_virtio_test_vmem_read(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len)
{
    (void)mem;
    if(addr > HS_PCI_TEST_MEM_SIZE || (uint64_t)len > (uint64_t)HS_PCI_TEST_MEM_SIZE - addr)
    {
        return false;
    }
    if(len > 0)
    {
        memcpy(buf, hs_pci_test_mem_buf + addr, len);
    }
    return true;
}

static bool hs_pci_virtio_test_vmem_write(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    (void)mem;
    if(addr > HS_PCI_TEST_MEM_SIZE || (uint64_t)len > (uint64_t)HS_PCI_TEST_MEM_SIZE - addr)
    {
        return false;
    }
    if(len > 0)
    {
        memcpy(hs_pci_test_mem_buf + addr, buf, len);
    }
    return true;
}

static inline hs_common_virtio_guest_mem_t hs_pci_virtio_test_vmem(void)
{
    hs_common_virtio_guest_mem_t g;
    g.read = hs_pci_virtio_test_vmem_read;
    g.write = hs_pci_virtio_test_vmem_write;
    g.usr = NULL;
    return g;
}

static void hs_pci_virtio_test_vlock_cb(hs_common_virtio_lock_t *lock)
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

static void hs_pci_virtio_test_vunlock_cb(hs_common_virtio_lock_t *lock)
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

static hs_common_virtio_device_ops_t hs_pci_virtio_test_ops;
static uint32_t hs_pci_virtio_test_queue_sizes[1] = {8};
static uint32_t hs_pci_virtio_test_extra_features[8];
static uint32_t hs_pci_virtio_test_extra_feature_count;

static inline void hs_pci_virtio_test_add_feature(uint32_t bit)
{
    if(hs_pci_virtio_test_extra_feature_count <
       (sizeof(hs_pci_virtio_test_extra_features) /
        sizeof(hs_pci_virtio_test_extra_features[0])))
    {
        hs_pci_virtio_test_extra_features[hs_pci_virtio_test_extra_feature_count++] = bit;
    }
}

static hs_common_virtio_error_t hs_pci_virtio_test_ops_init(hs_common_virtio_device_t *dev)
{
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->init_calls++;
    return s->fail_init ? HS_COMMON_VIRTIO_ERR_IO : HS_COMMON_VIRTIO_OK;
}

static void hs_pci_virtio_test_ops_deinit(hs_common_virtio_device_t *dev)
{
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->deinit_calls++;
}

static bool hs_pci_virtio_test_ops_config_read(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->config_read_calls++;
    if(offset > sizeof(s->config) || len > sizeof(s->config) - offset)
    {
        return false;
    }
    memcpy(buf, s->config + offset, len);
    return true;
}

static bool hs_pci_virtio_test_ops_config_write(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native)
{
    (void)legacy_native;
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->config_write_calls++;
    if(offset > sizeof(s->config) || len > sizeof(s->config) - offset)
    {
        return false;
    }
    memcpy(s->config + offset, buf, len);
    return true;
}

static hs_common_virtio_error_t hs_pci_virtio_test_ops_queue_notify(
        hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->notify_calls++;
    s->last_notify_queue = queue_index;
    if(notify != NULL)
    {
        s->last_notify_vq_index = notify->vq_index;
        s->last_notify_next_off = notify->next_off;
        s->last_notify_next_wrap = notify->next_wrap;
    }
    hs_common_virtio_device_interrupt_raise_locked(dev, 1u);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_pci_virtio_test_ops_loop(hs_common_virtio_device_t *dev)
{
    hs_pci_virtio_test_state_t *s = (hs_pci_virtio_test_state_t *)dev->usr;
    s->loop_calls++;
    if(s->loop_raise_irq)
    {
        hs_common_virtio_device_interrupt_raise_locked(dev, 1u);
    }
    return HS_COMMON_VIRTIO_OK;
}

static inline hs_common_virtio_error_t hs_pci_virtio_test_device_init(
        hs_common_virtio_device_t *vdev, uint32_t version, hs_common_virtio_lock_t *lock)
{
    memset(&hs_pci_virtio_test_state, 0, sizeof(hs_pci_virtio_test_state));
    for(uint32_t i = 0; i < sizeof(hs_pci_virtio_test_state.config); i++)
    {
        hs_pci_virtio_test_state.config[i] = (uint8_t)(0x50u + i);
    }
    memset(&hs_pci_virtio_test_ops, 0, sizeof(hs_pci_virtio_test_ops));
    hs_pci_virtio_test_ops.device_id = HS_COMMON_VIRTIO_DEVICE_ID_NET;
    hs_pci_virtio_test_ops.vendor_id = 0x1af4u;
    hs_pci_virtio_test_ops.supported_versions = (1u << 1) | (1u << 2) | (1u << 3);
    hs_pci_virtio_test_ops.config_size_max = 16;
    hs_pci_virtio_test_ops.queue_count_max = 1;
    hs_pci_virtio_test_ops.queue_max_sizes = hs_pci_virtio_test_queue_sizes;
    hs_common_virtio_feature_set(&hs_pci_virtio_test_ops.device_features, 0);
    hs_common_virtio_feature_set(&hs_pci_virtio_test_ops.device_features,
            HS_COMMON_VIRTIO_F_VERSION_1);
    for(uint32_t i = 0; i < hs_pci_virtio_test_extra_feature_count; i++)
    {
        hs_common_virtio_feature_set(&hs_pci_virtio_test_ops.device_features,
                hs_pci_virtio_test_extra_features[i]);
    }
    hs_pci_virtio_test_ops.init = hs_pci_virtio_test_ops_init;
    hs_pci_virtio_test_ops.deinit = hs_pci_virtio_test_ops_deinit;
    hs_pci_virtio_test_ops.config_read = hs_pci_virtio_test_ops_config_read;
    hs_pci_virtio_test_ops.config_write = hs_pci_virtio_test_ops_config_write;
    hs_pci_virtio_test_ops.queue_notify = hs_pci_virtio_test_ops_queue_notify;
    hs_pci_virtio_test_ops.loop = hs_pci_virtio_test_ops_loop;
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = &hs_pci_virtio_test_ops;
    cfg.usr = &hs_pci_virtio_test_state;
    if(lock != NULL)
    {
        cfg.lock = *lock;
    }
    cfg.transport_version = version;
    return hs_common_virtio_device_init(vdev, &cfg);
}

#endif
