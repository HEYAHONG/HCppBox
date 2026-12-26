#include "hs_virtio_test_common.h"

static uint32_t g_dynamic_config_size = 4;

static uint32_t test_dynamic_config_size_get(void *usr, const hs_common_virtio_device_t *dev)
{
    (void)usr;
    (void)dev;
    return g_dynamic_config_size;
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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.config_size_max = 8;
    dev.ops.config_size_get = test_dynamic_config_size_get;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    uint8_t buf[4] = { 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&dev.base) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, buf, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 4, buf, 1, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    g_dynamic_config_size = 100;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&dev.base) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 6, buf, 2, false) == HS_COMMON_VIRTIO_OK);
    g_dynamic_config_size = 8;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 6, buf, 2, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
