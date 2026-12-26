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
    uint64_t secs[2] = { 4, 16 }; uint32_t nums[2] = { 2, 5 };
    uint32_t flags[2] = { 1, 0 }; /* bit0 unmap 合法 */
    hs_blk_build_segments(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            2, secs, nums, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 32, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.segment_count == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.unmap == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    /* 其他保留 flags -> UNSUPP */
    uint32_t badf[1] = { 2 };
    hs_blk_build_segments(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            1, secs, nums, badf);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    /* 超 max seg/sectors */
    uint64_t s3[3] = {1,2,3}; uint32_t n1[3] = {1,1,1}; uint32_t f0[3] = {0,0,0};
    hs_blk_build_segments(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            3, s3, n1, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 48, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint32_t big[1] = { 9 };
    hs_blk_build_segments(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            1, secs, big, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16 + 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    /* 长度错/越界 */
    hs_blk_build_hdr(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16, 0x11000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    uint64_t badsec[1] = { 0xff }; uint32_t ns[1] = { 2 };
    hs_blk_build_segments(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            1, badsec, ns, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9400, 16 + 16, 0x11400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* config write_zeroes_may_unmap 反映 */
    uint8_t b[1];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 56, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 1);
    hs_common_virtio_blk_deinit(&g_dev);
    /* RO 拒绝 / 特性未提供 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.read_only = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_segments(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            1, secs, nums, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    hs_blk_default_config(&cfg); cfg.supports_write_zeroes = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_segments(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            1, secs, nums, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
