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
    uint64_t secs[2] = { 10, 20 }; uint32_t nums[2] = { 4, 2 };
    uint32_t flags[2] = { 0, 0 };
    hs_blk_build_segments(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs, nums, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_DISCARD);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.segment_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.data_len == 16);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    /* 多段 */
    hs_blk_build_segments(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            2, secs, nums, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 32, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.segment_count == 2);
    hs_common_virtio_blk_discard_write_zeroes_t seg;
    uint8_t buf[4];
    /* helper 在 pending 槽上分段读取 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_segments(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            2, secs, nums, flags);
    hs_blk_publish_next(&g_env.mem, 0, 0x8800, 16 + 32, 0x10800, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_segment(&g_dev, token, 0, &seg));
    HS_VIRTIO_TEST_CHECK(seg.sector == 10 && seg.num_sectors == 4 && seg.flags.unmap == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_segment(&g_dev, token, 1, &seg));
    HS_VIRTIO_TEST_CHECK(seg.sector == 20 && seg.num_sectors == 2);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment(&g_dev, token, 2, &seg));
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) == 0);
    g_mock.submit_mode = 0;
    /* N 超限 / 每段超限 -> UNSUPP */
    uint64_t s3[3] = {1,2,3}; uint32_t n3[3] = {1,1,1};
    uint32_t flags3[3] = {0,0,0};
    hs_blk_build_segments(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            3, s3, n3, flags3);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16 + 48, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint32_t big[1] = { 9 };
    hs_blk_build_segments(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs, big, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16 + 16, 0x11000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    /* 长度非 16 倍数/0 段 -> IOERR */
    hs_blk_build_hdr(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_BLK_T_DISCARD, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9400, 16 + 8, 0x11400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* flags 非0/unmap -> UNSUPP */
    uint32_t f1[1] = { 1 };
    hs_blk_build_segments(&g_env.mem, 0x9800, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs, nums, f1);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9800, 16 + 16, 0x11800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint32_t f2[1] = { 2 };
    hs_blk_build_segments(&g_env.mem, 0x9c00, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs, nums, f2);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9c00, 16 + 16, 0x11c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    /* 越界 -> IOERR；后端调用次数未增 */
    uint64_t badsec[1] = { 0x100 }; uint32_t one[1] = { 1 };
    hs_blk_build_segments(&g_env.mem, 0xa000, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, badsec, one, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0xa000, 16 + 16, 0x12000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x12000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* 后端状态透传+异步 */
    uint64_t s1[1] = { 5 }; uint32_t n1[1] = { 1 };
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_segments(&g_env.mem, 0xa400, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, s1, n1, flags);
    hs_blk_publish_next(&g_env.mem, 0, 0xa400, 16 + 16, 0x12400, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t t2 = g_mock.pending_token;
    void *c2 = g_mock.pending_ctx;
    hs_common_virtio_blk_req_complete(&g_dev, t2, c2,
            HS_COMMON_VIRTIO_BLK_BACKEND_IOERR, 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x12400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 特性未提供 -> UNSUPP; RO -> IOERR */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.supports_discard = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_segments(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, s1, n1, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    hs_blk_default_config(&cfg); cfg.read_only = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_segments(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, s1, n1, flags);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    /* B9：RO 与段限额/非法 flags 固定优先级：非法 flags UNSUPP 优先；否则 RO IOERR 先于段限额 UNSUPP */
    uint64_t secs_ro[2] = { 0, 1 }; uint32_t nums_ro[2] = { 1, 1 };
    uint32_t flags_ro[2] = { 0, 0 };
    hs_blk_build_segments(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            2, secs_ro, nums_ro, flags_ro);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 32, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    uint32_t nbig_ro[1] = { 9 };
    hs_blk_build_segments(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs_ro, nbig_ro, flags_ro);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16 + 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    uint32_t f1_ro[1] = { 1 }; uint32_t f2_ro[1] = { 2 };
    hs_blk_build_segments(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs_ro, nums_ro, f1_ro);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16 + 16, 0x11000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_blk_build_segments(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_BLK_T_DISCARD,
            1, secs_ro, nums_ro, f2_ro);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9400, 16 + 16, 0x11400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_blk_build_segments(&g_env.mem, 0x9800, HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES,
            2, secs_ro, nums_ro, flags_ro);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9800, 16 + 32, 0x11800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    (void)buf;
    return true;
}
int main(void) { return run() ? 0 : 1; }
