#include "hs_virtio_test_common.h"

static uint32_t test_qsize(void *usr, const hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)usr;
    if(index == 0) return 8;
    if(index == 1) return hs_common_virtio_device_feature_negotiated_locked(dev, 1) ? 16 : 0;
    return 0;
}

static uint32_t test_qrole(void *usr, const hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)usr;
    if(index == 0) return 1;
    if(index == 1) return hs_common_virtio_device_feature_negotiated_locked(dev, 1) ? 2 : 0;
    return 0;
}

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 2, 8);
    dev.ops.queue_size_max_get = test_qsize;
    dev.ops.queue_role_get = test_qrole;
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 1) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 1);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 0);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 16);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
    hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x1000);
    hs_common_virtio_mmio_bus_write(m, 0x090, 4, 0x2000);
    hs_common_virtio_mmio_bus_write(m, 0x0a0, 4, 0x3000);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 0) == 1);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
