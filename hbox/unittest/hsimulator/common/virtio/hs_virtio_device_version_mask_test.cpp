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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    dev.ops.supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT | HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    dev.ops.supported_versions = 0;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    dev.ops.supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT;
    hs_common_virtio_feature_set(&dev.ops.device_features, 24);
    hs_common_virtio_feature_set(&dev.ops.device_features, 28);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, 24));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA));
    HS_VIRTIO_TEST_CHECK(hf->word[1] == 0 && hf->word[2] == 0 && hf->word[3] == 0);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    hs_common_virtio_feature_set(&dev.ops.device_features, 24);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_ANY_LAYOUT);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_BAD_FEATURE);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hf = hs_common_virtio_device_host_features_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, 24));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
