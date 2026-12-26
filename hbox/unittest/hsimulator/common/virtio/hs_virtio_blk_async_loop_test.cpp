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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8000 + 16, 0x11, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8000, 16 + 512, 0x10000, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    uint32_t writes = g_env.mem.write_calls;
    uint32_t isr = hs_common_virtio_device_interrupt_status_get(&g_dev.base);
    /* complete 只记录，不写 guest/used/IRQ */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_blk_req_complete_locked(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == isr);
    /* 重复/非法/旧 token 忽略 */
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_IOERR, 0);
    hs_common_virtio_blk_req_complete(&g_dev, token ^ 1, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_common_virtio_blk_req_complete(&g_dev, 0, NULL,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    /* 槽满背压：第二请求同步完成但等待第一请求 FIFO */
    g_mock.submit_mode = 0; g_mock.result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 2);
    memset(g_env.mem.buf + 0x8400 + 16, 0x22, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8400, 16 + 512, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 4);
    memset(g_env.mem.buf + 0x8800 + 16, 0x33, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8800, 16 + 512, 0x10800, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    /* 活跃 loop poll 完成 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0; g_mock.poll_ready = 1;
    g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    build_cmd(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 6);
    memset(g_env.mem.buf + 0x8c00 + 16, 0x44, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8c00, 16 + 512, 0x10c00, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) >= 4);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
