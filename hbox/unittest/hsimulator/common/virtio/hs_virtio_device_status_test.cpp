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
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == (HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&dev.base, i, guest.word[i]) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FAILED) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1 && dev.last_reset_legacy == 0);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_is_legacy(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.reset_calls == 1 && dev.last_reset_legacy == 1);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
