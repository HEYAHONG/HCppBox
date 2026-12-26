#include "hs_virtio_blk_test_common.h"

static hs_common_virtio_blk_t g_dev;
static hs_vt_env_t g_env;
static hs_blk_test_mock_t g_mock;
static hs_common_virtio_blk_backend_t g_backend;

static bool setup_blk(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t nqueues)
{
    if(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_blk_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return hs_blk_queues(&g_dev, nqueues);
}
static bool setup_default(void)
{
    return setup_blk(NULL, 2);
}

static bool run(void)
{
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg);
    cfg.zoned_model = HS_COMMON_VIRTIO_BLK_Z_HM;
    cfg.zone_sectors = 8; cfg.write_granularity = 512;
    cfg.max_append_sectors = 0; cfg.supports_discard = 0; cfg.supports_secure_erase = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_BLK_F_ZONED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_BLK_F_BARRIER));
    /* v1 配置 legacy_native 可读，writeback 初始 1 */
    uint8_t wb[1];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 32, wb, 1, true) ==
            HS_COMMON_VIRTIO_OK && wb[0] == 1);
    /* legacy GuestFeatures 提交 CONFIG_WCE 无 FLUSH 不得改 cache/writeback */
    uint32_t caches = g_mock.set_cache_calls;
    hs_vt_legacy_guest_features(&g_dev.base, (1u << HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE));
    HS_VIRTIO_TEST_CHECK(g_mock.set_cache_calls == caches);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 32, wb, 1, true) ==
            HS_COMMON_VIRTIO_OK && wb[0] == 1);
    /* legacy reset(...,legacy=true) 恢复 writeback 清私有位 */
    g_dev.writeback = 0; g_dev.zoned_hidden = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1 && g_dev.zoned_hidden == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_cache_calls == caches);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
