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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_3, 1, 8);
    dev.ops.config_size_max = 4;
    dev.config_space[0] = 0x12;
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_RESET);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_RESET);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 3);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 2);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x1);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(irq.rises == 1 && irq.level == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(m->flags.reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.resetting == 0);
    HS_VIRTIO_TEST_CHECK(q->size == 4 && q->desc_addr == 0x1000);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.resetting == 1);
    HS_VIRTIO_TEST_CHECK(irq.falls == 1 && irq.level == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x12);
    uint32_t calls_before_loop = irq.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(m->flags.reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1 && dev.last_reset_legacy == 0 && dev.queue_reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->size == 0 && q->desc_addr == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_guest_features_get(&dev.base)->word[0] == 0 &&
                         hs_common_virtio_device_guest_features_get(&dev.base)->word[1] == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK(m->device_features_sel == 0 && m->driver_features_sel == 0 && m->queue_sel == 0 &&
                         m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(irq.calls == calls_before_loop);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(m->flags.reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 2);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
