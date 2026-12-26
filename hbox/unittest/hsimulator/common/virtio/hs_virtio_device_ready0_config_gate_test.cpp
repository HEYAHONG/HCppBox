#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.config_size_max = 4;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x2002, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x2004, 0);
    hs_common_virtio_chain_t c;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t comp;
    memset(&comp, 0, sizeof(comp));
    comp.id = c.id; comp.len = 0; comp.ndescs = c.ndescs; comp.seq = c.seq;
    bool notified = true;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!notified && q->flags.notify_pending == 1);
    hs_common_virtio_queue_disable_locked(q);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.notify_pending == 0 &&
                         q->flags.notify_wrap_toggled == 0);
    uint32_t reads = mem.read_calls;
    uint32_t irq_calls = irq.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    HS_VIRTIO_TEST_CHECK(mem.read_calls == reads);
    HS_VIRTIO_TEST_CHECK(irq.calls == irq_calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
    hs_common_virtio_device_lock(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_begin_reset_locked(&dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&dev.base));
    uint8_t buf[4] = { 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 0, buf, 4, false) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, buf, 4, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
