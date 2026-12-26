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
    dev.ops.suspend_ready = hs_virtio_test_dummy_suspend_ready;
    dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 2);
    HS_VIRTIO_TEST_CHECK(irq.rises == 1);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    dev.ops.suspend_ready = hs_virtio_test_dummy_suspend_ready;
    dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    gen = hs_common_virtio_device_config_generation_get(&dev.base);
    uint32_t irq_before = hs_common_virtio_device_interrupt_status_get(&dev.base);
    dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == irq_before);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
