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
    dev.config_space[0] = 0x12;
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x004, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x03);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == hs_common_virtio_device_host_features_get(&dev.base)->word[0]);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == hs_common_virtio_device_host_features_get(&dev.base)->word[1]);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0x2);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0x1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_mmio_bus_read(m, 0x070, 4) & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) != 0);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_guest_features_get(&dev.base)->word[1] == 1);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 8);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x1000);
    hs_common_virtio_mmio_bus_write(m, 0x084, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x090, 4, 0x2000);
    hs_common_virtio_mmio_bus_write(m, 0x094, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x0a0, 4, 0x3000);
    hs_common_virtio_mmio_bus_write(m, 0x0a4, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0F);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    HS_VIRTIO_TEST_CHECK(q != NULL && q->flags.ready == 1 && q->flags.desc_set && q->flags.driver_set && q->flags.device_set);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_split_avail(&mem, 1);
    hs_virtio_test_split_ring(&mem, 0, 0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1 && dev.last_notify_index == 0);
    HS_VIRTIO_TEST_CHECK(dev.last_notify.next_off == 0 && dev.last_notify.next_wrap == 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 2; c.ndescs = chain.ndescs; c.seq = chain.seq;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 1);
    HS_VIRTIO_TEST_CHECK(irq.rises == 1 && irq.level == 1 && irq.irq_in_lock == 0);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    HS_VIRTIO_TEST_CHECK(irq.falls == 1 && irq.level == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x12);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
