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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 2, 8);
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 2);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 2);
    HS_VIRTIO_TEST_CHECK(dev.base.guest_features.word[0] == 2);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 3);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 2);
    hs_common_virtio_queue_t *q0 = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    hs_common_virtio_queue_t *q1 = hs_common_virtio_device_queue_get_locked(&dev.base, 1);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 1 && q1->flags.ready == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE |
            HS_COMMON_VIRTIO_STATUS_DRIVER | HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 7);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x1);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(irq.rises == 1 && irq.level == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1 && dev.last_reset_legacy == 1);
    HS_VIRTIO_TEST_CHECK(q0->flags.ready == 0 && q0->legacy_pfn == 0 && q1->flags.ready == 0 && q1->legacy_pfn == 0);
    HS_VIRTIO_TEST_CHECK(q0->size == 0 && q0->desc_addr == 0 && q1->size == 0 && q1->desc_addr == 0);
    HS_VIRTIO_TEST_CHECK(m->guest_page_size == 0);
    HS_VIRTIO_TEST_CHECK(m->host_features_sel == 0 && m->guest_features_sel == 0 && m->queue_sel == 0);
    HS_VIRTIO_TEST_CHECK(dev.base.guest_features.word[0] == 0 && dev.base.guest_features.word[1] == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(irq.falls == 1 && irq.level == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0fc, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0ac, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0b0, 4) == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
