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
    hs_common_virtio_features_zero(&dev.ops.device_features);
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_ADMIN_VQ);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_SR_IOV);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hf != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_SR_IOV));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&dev.base, 0) == hf->word[0]);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&dev.base, 1) == hf->word[1]);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&dev.base, 4) == 0);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_ok(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated(&dev.base, 2));
    HS_VIRTIO_TEST_CHECK(dev.base.config_generation == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&dev.base, 0, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
