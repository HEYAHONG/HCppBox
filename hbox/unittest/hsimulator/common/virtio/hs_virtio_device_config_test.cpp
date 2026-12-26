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
    dev.ops.config_size_max = 8;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    for(uint32_t i = 0; i < 8; i++)
    {
        dev.config_space[i] = (uint8_t)(0x10 + i);
    }
    uint8_t b1 = 0;
    uint8_t b2[2] = { 0, 0 };
    uint8_t b4[4] = { 0, 0, 0, 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&dev.base) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, &b1, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b1 == 0x10);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 2, b2, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b2[0] == 0x12 && b2[1] == 0x13);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 4, b4, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b4[0] == 0x14 && b4[3] == 0x17);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, b4, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 1, b2, 2, false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 8, &b1, 1, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 8, b4, 4, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    uint8_t w2[2] = { 0xaa, 0xbb };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 2, w2, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.config_space[2] == 0xaa && dev.config_space[3] == 0xbb);
    dev.flags.fail_config_read = 1;
    memset(b4, 0xff, sizeof(b4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 4, b4, 4, false) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    HS_VIRTIO_TEST_CHECK(b4[0] == 0 && b4[3] == 0);
    dev.flags.fail_config_read = 0;
    dev.flags.fail_config_write = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 2, w2, 2, false) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    dev.flags.fail_config_write = 0;
    dev.ops.config_read = NULL;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, &b1, 1, false) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    HS_VIRTIO_TEST_CHECK(b1 == 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
