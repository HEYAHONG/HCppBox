
#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool run(void)
{
    hs_common_virtio_mem_backend_config_t cfg;
    hs_mem_default_config(&cfg);
    cfg.require_unplugged_inaccessible = 1;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    /* legacy GuestFeatures 不接受 require 位 -> operational=0, 队列通知 ERR_STATE */
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_notify(&g_dev.base, 0, NULL) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_vt_legacy_guest_features(&g_dev.base,
            (1u << HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC) |
            (1u << HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_notify(&g_dev.base, 0, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.backend_operational == 1);
    /* v1 配置 native 编码可读 */
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 0) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.backend_operational == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_notify(&g_dev.base, 0, NULL) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
