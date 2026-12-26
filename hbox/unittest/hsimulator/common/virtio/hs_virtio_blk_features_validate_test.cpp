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
    /* validate_features 非 NULL 且拒绝 OUT_FUA 无 REQ_FLAGS */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit != NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.validate_features != NULL);
    hs_common_virtio_features_t guest = hs_vt_features({ HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 现代 CONFIG_WCE 无 FLUSH -> features_commit 置 writeback0 + set_cache_mode(false) */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({ HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.set_cache_calls == 1 && g_mock.last_cache_mode == 0);
    uint8_t wb[1];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 32, wb, 1, false) ==
            HS_COMMON_VIRTIO_OK && wb[0] == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* HA 未协商 ZONED: 允许 + features_commit 隐藏 zoned + 静默 bump */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg);
    cfg.zoned_model = HS_COMMON_VIRTIO_BLK_Z_HA;
    cfg.zone_sectors = 8; cfg.write_granularity = 512;
    cfg.max_append_sectors = 0; cfg.supports_discard = 0;
    cfg.supports_secure_erase = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_BLK_F_ZONED));
    guest = hs_vt_features({});
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zoned_hidden == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    uint8_t zb[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 72, zb, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(zb, false) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* HM 未协商 ZONED -> FEATURES_OK 拒绝 */
    hs_blk_default_config(&cfg);
    cfg.zoned_model = HS_COMMON_VIRTIO_BLK_Z_HM;
    cfg.zone_sectors = 8; cfg.write_granularity = 512;
    cfg.max_append_sectors = 0; cfg.supports_discard = 0;
    cfg.supports_secure_erase = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 未提供位被核心拒绝 */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    guest = hs_vt_features({ HS_COMMON_VIRTIO_BLK_F_BARRIER });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
