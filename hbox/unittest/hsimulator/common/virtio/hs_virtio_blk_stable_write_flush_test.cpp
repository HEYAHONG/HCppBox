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
    /* 写完成后再 FLUSH；FLUSH view stable=1 */
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_FLUSH);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 2);
    /* 异步 FLUSH 成功/失败 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 0;
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_publish_next(&g_env.mem, 0, 0x8800, 16, 0x10800, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint32_t used = hs_vt_q_used_idx(&g_env.mem, 0);
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used + 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) == 0);
    g_mock.pending_token_valid = 0; g_mock.poll_ready = 0;
    build_cmd(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_publish_next(&g_env.mem, 0, 0x8c00, 16, 0x10c00, 1);
    hs_vt_notify(&g_dev.base, 0);
    used = hs_vt_q_used_idx(&g_env.mem, 0);
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_IOERR;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used + 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
