
#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hf != NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_MEM_F_ACPI_PXM));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_MEM_F_PERSISTENT_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_EVENT_IDX));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_IN_ORDER));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    /* 未选择 UNPLUGGED_INACCESSIBLE 且 require=1 -> FEATURES_OK 拒绝 */
    hs_common_virtio_mem_deinit(&g_dev);
    hs_common_virtio_mem_backend_config_t cfg;
    hs_mem_default_config(&cfg);
    cfg.require_unplugged_inaccessible = 1;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, i,
                guest.word[i]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, 0,
            guest.word[0]) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mem_deinit(&g_dev);
    /* node_id 无效不提供 ACPI_PXM，读 0 */
    hs_mem_default_config(&cfg);
    cfg.node_id_valid = 0; cfg.node_id = 7;
    cfg.unplugged_inaccessible = 0; cfg.supports_persistent_suspend = 0;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hf = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_MEM_F_ACPI_PXM));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE));
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u32(&g_dev, 8) == 0);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
