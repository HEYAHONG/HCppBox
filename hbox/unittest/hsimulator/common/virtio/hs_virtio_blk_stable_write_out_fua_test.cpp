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
static void build_cmd(hs_virtio_test_mem_t *m, uint64_t addr, uint32_t type,
        uint32_t flags, uint64_t sector)
{
    hs_blk_build_hdr(m, addr, type, flags, sector);
}
static void build_out(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t flags, uint32_t in_len)
{
    (void)cfg;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, flags, 0);
    memset(g_env.mem.buf + 0x8000 + 16, 0x55, 512);
    uint32_t out_len = 16 + 512;
    (void)in_len;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* OUT_FUA bit0=1 -> stable1，即使 writeback=1 */
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 1, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.fua == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writeback_snapshot == 1);
    /* flags=0 -> stable0 */
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 2);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 512, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 0);
    /* 非法 flags -> UNSUPP 不调用后端 */
    uint32_t calls = g_mock.submit_calls;
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_OUT, 2, 4);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 512, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    build_cmd(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_FLUSH, 1, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 只协商 REQ_FLAGS 未协商 OUT_FUA，OUT flags bit0 未授权 -> UNSUPP */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({ HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 1));
    calls = g_mock.submit_calls;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 1, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 未提供/未协商 REQ_FLAGS：flags 忽略，stable 不置 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg);
    cfg.supports_req_flags = 0; cfg.supports_req_flags_fua = 0; cfg.num_queues = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0x80000000u, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 512, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
