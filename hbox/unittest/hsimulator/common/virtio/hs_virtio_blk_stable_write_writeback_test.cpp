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
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg);
    cfg.supports_flush = 1; cfg.supports_config_wce = 1;
    cfg.initial_writeback = 0; cfg.num_queues = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* 协商 CONFIG_WCE 且 writeback=0 -> stable1 */
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writeback_snapshot == 0);
    /* 驱动写 writeback=1 -> set_cache_mode 成功, 后续 stable=0 */
    uint8_t one = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &one, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cache_mode == 1);
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 2);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 512, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writeback_snapshot == 1);
    /* 写回 writeback=0 -> stable1 */
    uint8_t zero = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &zero, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 4);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 512, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writeback_snapshot == 0);
    /* 异步 pending 期间 writeback 变更安全：快照保持提交时值 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 6);
    hs_blk_publish_next(&g_env.mem, 0, 0x8c00, 16 + 512, 0x10c00, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.writeback_snapshot == 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &one, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) == 0);
    /* set_cache_mode 失败保持旧值 */
    g_mock.set_cache_fail = 1;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &zero, 1, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
