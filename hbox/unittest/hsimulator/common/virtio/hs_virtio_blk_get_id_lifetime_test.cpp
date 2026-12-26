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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* GET_ID 20B NUL 补齐 */
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_GET_ID, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 21);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10000, "TESTDISK", 8) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 8] == 0 && g_env.mem.buf[0x10000 + 19] == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 21) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 21);
    /* 可写长度非 20 -> IOERR */
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_GET_ID, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 20);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 20) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* GET_LIFETIME 6B 响应/保留值映射 */
    g_mock.lifetime_pre = 2; g_mock.lifetime_a = 11; g_mock.lifetime_b = 200;
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x10800, 7);
    uint8_t *p = g_env.mem.buf + 0x10800;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(p, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(p + 2, false) == 11);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(p + 4, false) == 0);
    HS_VIRTIO_TEST_CHECK(p[6] == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 7);
    HS_VIRTIO_TEST_CHECK(g_mock.get_lifetime_calls == 1);
    /* 长度错 -> IOERR */
    hs_blk_build_hdr(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16, 0x10c00, 6);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 6) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    hs_common_virtio_blk_deinit(&g_dev);
    /* id 恰好 20B 无 NUL */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg);
    memset(cfg.id, 'X', 20);
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_GET_ID, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 21);
    for(uint32_t i = 0; i < 20; i++)
        HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + i] == 'X');
    hs_common_virtio_blk_deinit(&g_dev);
    /* lifetime 特性未提供 -> UNSUPP */
    hs_blk_default_config(&cfg); cfg.supports_lifetime = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 7);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 7) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.get_lifetime_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 提供但未协商 lifetime -> UNSUPP */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 1));
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x10800, 7);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 7) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
