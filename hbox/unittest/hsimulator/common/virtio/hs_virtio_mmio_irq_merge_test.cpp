#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_SUSPEND);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    hs_common_virtio_device_lock(&fx.dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&fx.dev.base, 0x1);
    hs_common_virtio_device_interrupt_raise_locked(&fx.dev.base, 0x2);
    hs_common_virtio_device_unlock_and_flush(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 1 && fx.irq.rises == 1 && fx.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 3);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 1 && fx.irq.level == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 2);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 2 && fx.irq.falls == 1 && fx.irq.level == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    hs_common_virtio_device_lock(&fx.dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&fx.dev.base, 0x1);
    hs_common_virtio_device_unlock_and_flush(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 3 && fx.irq.rises == 2);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 0xffffff04u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 3);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 4 && fx.irq.falls == 2);

    uint32_t gen = hs_common_virtio_device_config_generation_get(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 5 && fx.irq.rises == 3);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 2);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 6 && fx.irq.falls == 3);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&fx.dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&fx.dev.base));
    gen = hs_common_virtio_device_config_generation_get(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&fx.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&fx.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 6);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&fx.dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&fx.dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&fx.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 7 && fx.irq.rises == 4);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
