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
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_transport_version_get(&dev.base) == 2);
    hs_common_virtio_mmio_t m1, m2;
    memset(&m1, 0, sizeof(m1));
    memset(&m2, 0, sizeof(m2));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(NULL, &dev.base, 2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, NULL, 2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &dev.base, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &dev.base, 3) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &dev.base, 0) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &dev.base, 4) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &dev.base, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 1);
    HS_VIRTIO_TEST_CHECK(m1.flags.initialized == 1 && m1.flags.legacy == 0 && m1.version == 2);
    HS_VIRTIO_TEST_CHECK(m1.shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_get_size() >= sizeof(hs_common_virtio_mmio_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m2, &dev.base, 2) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_mmio_deinit(&m1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m2, &dev.base, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 1);
    uint8_t b = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, &b, 1, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_deinit(&m2);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 0);

    hs_virtio_test_device_t uninit;
    hs_virtio_test_device_setup(&uninit, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_init(&m1, &uninit.base, 2) == HS_COMMON_VIRTIO_ERR_STATE);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
