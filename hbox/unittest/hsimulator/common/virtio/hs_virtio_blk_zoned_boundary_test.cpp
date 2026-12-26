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
static bool setup_default(void) { return setup_blk(NULL, 2); }
static void build_zoned_cfg(hs_common_virtio_blk_backend_config_t *cfg,
        uint8_t model, uint16_t capacity)
{
    hs_blk_default_config(cfg);
    cfg->capacity_sectors = capacity;
    cfg->zoned_model = model;
    cfg->zone_sectors = 8;
    cfg->write_granularity = 512;
    cfg->max_append_sectors = 0;
    cfg->supports_discard = 0;
    cfg->supports_secure_erase = 0;
}
static uint8_t submit_cmd(uint32_t type, uint64_t sector)
{
    hs_blk_build_hdr(&g_env.mem, 0x8000, type, 0, sector);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 1);
    return hs_blk_last_status(&g_env.mem, 0x10000, 1);
}

static bool run(void)
{
    /* legacy 下不提供 ZONED */
    hs_common_virtio_blk_backend_config_t cfg;
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_BLK_F_ZONED));
    uint8_t zb[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 72, zb, 4, true) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(zb, true) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* HA 配置字段/模型读取 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x40);
    cfg.max_open_zones = 2; cfg.max_active_zones = 3;
    cfg.max_append_sectors = 2; cfg.write_granularity = 1024;
    cfg.max_secure_erase_sectors = 8; cfg.max_secure_erase_seg = 2;
    cfg.supports_secure_erase = 1; cfg.secure_erase_sector_alignment = 8;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 72) == 8);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 76) == 2);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 80) == 3);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 84) == 2);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 88) == 1024);
    uint8_t model = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 92, &model, 1, false) ==
            HS_COMMON_VIRTIO_OK && model == HS_COMMON_VIRTIO_BLK_Z_HA);
    hs_common_virtio_blk_deinit(&g_dev);
    /* HM 不提供 DISCARD（配置非法拒绝） */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.supports_discard = 1;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* max_append_sectors > seg_max*size_max 拒绝 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.seg_max = 2; cfg.size_max = 100;
    cfg.max_append_sectors = 201;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* seg/size 缺失时要求 max_append=0 */
    cfg.seg_max = 0; cfg.size_max = 0; cfg.max_append_sectors = 1;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    cfg.max_append_sectors = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_blk_deinit(&g_dev);
    /* secure erase 与 zone_sectors 对齐校验 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.supports_secure_erase = 1; cfg.max_secure_erase_sectors = 8;
    cfg.max_secure_erase_seg = 2; cfg.secure_erase_sector_alignment = 7;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* HM 未协商 ZONED FEATURES_OK 拒绝 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) ==
            HS_COMMON_VIRTIO_ERR_BAD_FEATURES);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 无 zone_type 回调：仍按 HM→SWR / HA→SWP 默认建表并提供 F_ZONED */
    const uint8_t models[2] = { HS_COMMON_VIRTIO_BLK_Z_HM, HS_COMMON_VIRTIO_BLK_Z_HA };
    const uint8_t exp_types[2] = { HS_COMMON_VIRTIO_BLK_ZT_SWR,
            HS_COMMON_VIRTIO_BLK_ZT_SWP };
    for(uint32_t k = 0; k < 2; k++)
    {
        build_zoned_cfg(&cfg, models[k], 0x40);
        HS_VIRTIO_TEST_CHECK(hs_blk_setup_no_zone_type(&g_dev, &g_env, &g_mock,
                &g_backend, HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) ==
                HS_COMMON_VIRTIO_OK);
        const hs_common_virtio_features_t *hf2 =
                hs_common_virtio_device_host_features_get(&g_dev.base);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf2,
                HS_COMMON_VIRTIO_BLK_F_ZONED));
        HS_VIRTIO_TEST_CHECK(g_dev.zone_count > 0 &&
                g_dev.zones[0].z_type == exp_types[k] &&
                g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
        hs_common_virtio_blk_deinit(&g_dev);
    }
    /* zone_init ceil 公式不得因 capacity 接近 UINT64_MAX 回绕为上界内 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.capacity_sectors = ~(uint64_t)0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void) { return run() ? 0 : 1; }
