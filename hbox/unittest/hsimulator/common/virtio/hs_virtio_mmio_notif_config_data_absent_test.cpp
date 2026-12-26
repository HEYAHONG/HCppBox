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
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_ADMIN_VQ);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_SR_IOV);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    for(uint32_t sel = 0; sel < 4; sel++)
    {
        hs_common_virtio_mmio_bus_write(m, 0x014, 4, sel);
        uint32_t word = hs_common_virtio_mmio_bus_read(m, 0x010, 4);
        HS_VIRTIO_TEST_CHECK((word & (1u << (HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA % 32))) == 0);
        HS_VIRTIO_TEST_CHECK((word & (1u << (HS_COMMON_VIRTIO_F_ADMIN_VQ % 32))) == 0);
        HS_VIRTIO_TEST_CHECK((word & (1u << (HS_COMMON_VIRTIO_F_SR_IOV % 32))) == 0);
    }
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_host_features_get(&dev.base)->word[1] &
            (1u << (HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA - 32))) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0x81u);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_mmio_bus_read(m, 0x070, 4) & HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0x1u);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_ok(&dev.base));
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0x80050000u);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1 && dev.last_notify_index == 0);
    HS_VIRTIO_TEST_CHECK(dev.last_notify.vq_index == 0 && dev.last_notify.next_off == 0 && dev.last_notify.next_wrap == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
