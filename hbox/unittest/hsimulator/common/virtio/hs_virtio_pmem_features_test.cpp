#include "hs_virtio_pmem_test_common.h"

static hs_common_virtio_pmem_t g_dev;
static hs_vt_env_t g_env;
static hs_pmem_test_mock_t g_mock;
static hs_common_virtio_pmem_backend_t g_backend;

static bool check_forbidden(const hs_common_virtio_features_t *f)
{
    const uint32_t forb[] = { HS_COMMON_VIRTIO_F_ACCESS_PLATFORM,
        HS_COMMON_VIRTIO_F_ORDER_PLATFORM, HS_COMMON_VIRTIO_F_SR_IOV,
        HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA, HS_COMMON_VIRTIO_F_ADMIN_VQ,
        HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY };
    for(uint32_t b : forb)
    {
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(f, b));
    }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, false, 0x1000, 0x2000) ==
            HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(host != NULL);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(check_forbidden(host));
    hs_common_virtio_pmem_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_3, true, 0x1000, 0x2000) ==
            HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION));
    hs_common_virtio_features_t guest = hs_vt_features({ HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION });
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features(&g_dev, &g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_pmem_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, true, 0x1000, 0x2000) ==
            HS_COMMON_VIRTIO_OK);
    host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    hs_common_virtio_pmem_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
