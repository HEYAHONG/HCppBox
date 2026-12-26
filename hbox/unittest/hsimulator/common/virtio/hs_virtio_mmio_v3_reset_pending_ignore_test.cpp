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
    dev.config_space[0] = 0x33;
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_RESET);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_RING_RESET);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 2);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 3);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 5);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(m->flags.reset_pending == 1);
    uint32_t notify_calls = dev.queue_notify_calls;
    uint8_t cfg0 = dev.config_space[0];
    hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0xdeadbeefu);
    HS_VIRTIO_TEST_CHECK(dev.config_space[0] == cfg0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == notify_calls);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x9999);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0xffffffffu);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    HS_VIRTIO_TEST_CHECK(m->device_features_sel == 2 && m->driver_features_sel == 3 &&
                         m->queue_sel == 0 && m->shm_sel == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->size == 4 && q->desc_addr == 0x1000);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == hs_common_virtio_device_host_features_get(&dev.base)->word[2]);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(m->device_features_sel == 0 && m->driver_features_sel == 0 &&
                         m->queue_sel == 0 && m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(q->size == 0 && q->flags.ready == 0);
    hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0x00000000u);
    HS_VIRTIO_TEST_CHECK(dev.config_space[0] == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
